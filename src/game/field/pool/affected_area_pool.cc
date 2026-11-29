#include "game/field/pool/affected_area_pool.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/skill/skill_constants.h"
#include "game/field/field_state.h"
#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_geometry.h"
#include "game/skill/party_aura.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "net/packets/field/affected_area_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

// OnAffectedAreaCreated 0x4C6990 sets the z / s phases only for this skill
constexpr int32_t kAssistHuntingSkill =
    skill::SkillIdValue(skill::SkillId::kWildHunter3HuntingAssistantUnit);
// GetAr01AreaPAD 0x4BBD80 asks GetAffectAreaByPoint for this skill's areas
constexpr int32_t kAr01AreaSkill =
    skill::SkillIdValue(skill::SkillId::kMechanic4EnhancedSupportUnit);
// GetAr01AreaPAD 0x4BBD80 adds this skill's x at the level AFFECTEDAREA+0x74
constexpr int32_t kAr01AreaReinforceSkill =
    skill::SkillIdValue(skill::SkillId::kMechanic4SupportUnitHExPartyReinforce);

// GetAr01AreaPAD 0x4BBD80: z of the area's level, plus the hyper's x
int32_t GetAr01AreaValue(const uint8_t level, const uint32_t option) {
  const wz::SkillEntry* area = wz::SkillInfo::Get().GetSkill(kAr01AreaSkill);
  int32_t value = area != nullptr ? area->GetLevelData(level).z() : 0;
  if (option > 0) {
    if (const wz::SkillEntry* reinforce =
            wz::SkillInfo::Get().GetSkill(kAr01AreaReinforceSkill)) {
      value += reinforce->GetLevelData(static_cast<int32_t>(option)).x();
    }
  }
  return value;
}

// GetAffectAreaByPoint 0x4BBB20 before its rect test
bool IsAr01AreaOf(const uint32_t owner_id, const uint32_t team,
                  const Ar01AreaQuery& query) {
  return team == query.team &&
         (owner_id == query.character_id ||
          std::ranges::contains(query.party_ids, owner_id));
}

std::optional<AffectedAreaRect> MirrorRect(const AffectedAreaRect& offsets,
                                           const FieldPoint point,
                                           const bool left) {
  if (offsets.left >= offsets.right || offsets.top >= offsets.bottom) {
    return std::nullopt;
  }
  return AffectedAreaRect{
      .left = point.x + (left ? offsets.left : -offsets.right),
      .top = point.y + offsets.top,
      .right = point.x + (left ? offsets.right : -offsets.left),
      .bottom = point.y + offsets.bottom};
}

constexpr uint32_t kMobAreaIceElement = 1;
constexpr uint32_t kMobAreaFireElement = 2;
constexpr uint32_t kMobAreaLightningElement = 3;
constexpr uint32_t kMobAreaPoisonElement = 4;

}  // namespace

uint32_t GetAffectedAreaElement(const std::string_view elem_attr) {
  if (elem_attr.empty()) {
    return kNoAffectedAreaElement;
  }
  switch (elem_attr.front()) {
    case 'I':
    case 'i':
      return kMobAreaIceElement;
    case 'F':
    case 'f':
      return kMobAreaFireElement;
    case 'L':
    case 'l':
      return kMobAreaLightningElement;
    case 'S':
    case 's':
      return kMobAreaPoisonElement;
    case 'G':
    case 'g':
      return kMobAreaForceElement;
    default:
      return kNoAffectedAreaElement;
  }
}

bool AffectedAreaRect::Contains(const FieldPoint point,
                                const int32_t slack) const {
  return point.x >= left - slack && point.x <= right + slack &&
         point.y >= top - slack && point.y <= bottom + slack;
}

bool AffectedAreaRect::ContainsMob(const mob::Mob& mob,
                                   const int32_t slack) const {
  const FieldPoint center{.x = std::midpoint(left, right),
                          .y = std::midpoint(top, bottom)};
  return Contains(mob::GetMobTargetPoint(mob, center), slack);
}

std::optional<AffectedAreaRect> MakeSkillRect(const wz::SkillLevelData& data,
                                              const FieldPoint point,
                                              const bool left) {
  return MirrorRect({.left = data.lt_x(),
                     .top = data.lt_y(),
                     .right = data.rb_x(),
                     .bottom = data.rb_y()},
                    point, left);
}

std::optional<AffectedAreaRect> MakeSkillSecondRect(
    const wz::SkillLevelData& data, const FieldPoint point, const bool left) {
  return MirrorRect({.left = data.lt2_x(),
                     .top = data.lt2_y(),
                     .right = data.rb2_x(),
                     .bottom = data.rb2_y()},
                    point, left);
}

std::optional<AffectedAreaPhase> GetAffectedAreaPhase(
    const int32_t skill_id, const wz::SkillLevelData& data) {
  if (skill_id != kAssistHuntingSkill) {
    return std::nullopt;
  }
  return AffectedAreaPhase{.attack = std::chrono::seconds(data.z()),
                           .reload = std::chrono::seconds(data.s())};
}

bool AffectedArea::IsInAttackPhase(
    const AffectedAreaClock::time_point now,
    const AffectedAreaClock::duration slack) const {
  if (!phase) {
    return true;
  }
  const AffectedAreaClock::duration period = phase->attack + phase->reload;
  if (period <= AffectedAreaClock::duration::zero() || now < created) {
    return true;
  }
  return (now - created) % period < phase->attack + slack;
}

const AffectedArea* AffectedAreaPool::CreateSkillArea(
    const uint32_t owner_id, const wz::SkillEntry& skill, const int32_t level,
    const FieldPoint point, const bool left,
    const std::optional<AffectedAreaPhase> phase,
    const AffectedAreaClock::time_point now, const UserPool& users) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const std::optional<AffectedAreaRect> rect = MakeSkillRect(data, point, left);
  if (!rect) {
    util::LogWarn("[AffectedArea] {} skill {} level {} refused: no rect",
                  owner_id, skill.skill_id(), level);
    return nullptr;
  }
  AffectedArea area;
  area.type = AffectedAreaType::kUserSkill;
  area.owner_id = owner_id;
  area.skill_id = skill.skill_id();
  area.level = static_cast<uint8_t>(level);
  area.rect = *rect;
  area.x = static_cast<int16_t>(point.x);
  area.y = static_cast<int16_t>(point.y);
  area.flip = !left;
  area.created = now;
  area.expires = now + std::chrono::seconds(data.time());
  area.phase = phase;
  return Create(area, users);
}

const AffectedArea* AffectedAreaPool::CreateMobSkillArea(
    const uint32_t mob_id, const int32_t skill_id, const int32_t level,
    const wz::MobSkillLevelData& data, const FieldPoint mob_position,
    const bool facing_left, const AffectedAreaClock::time_point now,
    const UserPool& users, const uint16_t start_delay) {
  if (mob_area_count_ >= kMaxMobAffectedAreas) {
    util::LogWarn(
        "[AffectedArea] mob {} skill {} level {} refused: {} mob areas on the "
        "field",
        mob_id, skill_id, level, mob_area_count_);
    return nullptr;
  }
  const std::optional<AffectedAreaRect> rect =
      MirrorRect({.left = data.lt.x,
                  .top = data.lt.y,
                  .right = data.rb.x,
                  .bottom = data.rb.y},
                 mob_position, facing_left);
  if (!rect || data.time <= 0 || !std::in_range<uint8_t>(level)) {
    util::LogWarn("[AffectedArea] mob {} skill {} level {} refused: no rect",
                  mob_id, skill_id, level);
    return nullptr;
  }
  AffectedArea area;
  area.type = AffectedAreaType::kMob;
  area.owner_id = mob_id;
  area.skill_id = skill_id;
  area.level = static_cast<uint8_t>(level);
  area.rect = *rect;
  area.x = static_cast<int16_t>(mob_position.x);
  area.y = static_cast<int16_t>(mob_position.y);
  area.flip = !facing_left;
  area.elem_attr = GetAffectedAreaElement(data.elem_attr);
  area.start_delay = start_delay;
  area.created = now;
  area.expires = now + kAffectedAreaDelayStep * start_delay +
                 std::chrono::seconds(data.time);
  return Create(area, users);
}

const AffectedArea* AffectedAreaPool::CreateMobAreaForce(
    const uint32_t mob_id, const int32_t skill_id, const int32_t level,
    const wz::MobSkillLevelData& data, const FieldPoint mob_position,
    const bool facing_left, const AffectedAreaRect& rect_without_range,
    const uint32_t force, const AffectedAreaClock::time_point now,
    const UserPool& users) {
  if (mob_area_count_ >= kMaxMobAffectedAreas) {
    util::LogWarn(
        "[AffectedArea] mob {} skill {} level {} refused: {} mob areas on the "
        "field",
        mob_id, skill_id, level, mob_area_count_);
    return nullptr;
  }
  const bool has_range =
      data.lt.x != 0 || data.lt.y != 0 || data.rb.x != 0 || data.rb.y != 0;
  const std::optional<AffectedAreaRect> rect =
      has_range ? MirrorRect({.left = data.lt.x,
                              .top = data.lt.y,
                              .right = data.rb.x,
                              .bottom = data.rb.y},
                             mob_position, facing_left)
                : std::optional<AffectedAreaRect>(rect_without_range);
  if (!rect || rect->left >= rect->right || rect->top >= rect->bottom ||
      data.time <= 0 || !std::in_range<uint8_t>(level)) {
    util::LogWarn("[AffectedArea] mob {} skill {} level {} refused: no rect",
                  mob_id, skill_id, level);
    return nullptr;
  }
  AffectedArea area;
  area.type = AffectedAreaType::kMob;
  area.owner_id = mob_id;
  area.skill_id = skill_id;
  area.level = static_cast<uint8_t>(level);
  area.rect = *rect;
  area.x = static_cast<int16_t>(mob_position.x);
  area.y = static_cast<int16_t>(mob_position.y);
  area.flip = !facing_left;
  area.elem_attr = GetAffectedAreaElement(data.elem_attr);
  area.force = force;
  area.created = now;
  area.expires = now + std::chrono::seconds(data.time);
  return Create(area, users);
}

const AffectedArea* AffectedAreaPool::Create(AffectedArea area,
                                             const UserPool& users) {
  if (areas_.size() >= constants::kMaxAreasPerField) {
    util::LogWarn("[AffectedArea] {} skill {} refused: the field is full",
                  area.owner_id, area.skill_id);
    return nullptr;
  }
  if (area.type == AffectedAreaType::kMob) {
    ++mob_area_count_;
  }
  area.next_tick = area.created + constants::kAreaTick;
  party_area_buffs_dirty_ |= skill::IsPartyAreaBuff(area.skill_id);
  if (skill::FindAffectedAreaAttack(area.skill_id) != nullptr) {
    ++attack_hooked_count_;
  }
  const ObjectId id = areas_.Insert(area);
  AffectedArea* created = areas_.Find(id);
  created->id = id;
  next_update_ = std::min(next_update_, created->expires);
  if (created->type == AffectedAreaType::kUserSkill) {
    next_update_ = std::min(next_update_, created->next_tick);
  }
  users.Broadcast(net::packets::affected_area::AffectedAreaCreated(*created));
  util::LogDebug("[AffectedArea] {} created area {} of skill {}",
                 created->owner_id, id, created->skill_id);
  return created;
}

void AffectedAreaPool::Remove(const ObjectId id, const bool explode,
                              const UserPool& users) {
  const AffectedArea* area = areas_.Find(id);
  if (area == nullptr) {
    return;
  }
  users.Broadcast(
      net::packets::affected_area::AffectedAreaRemoved(*area, explode));
  if (area->skill_id == kAr01AreaSkill) {
    removed_ar01_areas_[next_removed_ar01_area_] =
        RemovedAr01Area{.owner_id = area->owner_id,
                        .team = area->team,
                        .level = area->level,
                        .option = area->option,
                        .rect = area->rect,
                        .removed = AffectedAreaClock::now()};
    next_removed_ar01_area_ =
        (next_removed_ar01_area_ + 1) % removed_ar01_areas_.size();
  }
  if (attack_hooked_count_ > 0 &&
      skill::FindAffectedAreaAttack(area->skill_id) != nullptr) {
    --attack_hooked_count_;
  }
  if (area->type == AffectedAreaType::kMob && mob_area_count_ > 0) {
    --mob_area_count_;
  }
  party_area_buffs_dirty_ |= skill::IsPartyAreaBuff(area->skill_id);
  areas_.Erase(id);
  if (areas_.empty()) {
    next_update_ = AffectedAreaClock::time_point::max();
  }
}

void AffectedAreaPool::RemoveOwned(const uint32_t owner_id,
                                   const UserPool& users) {
  // Erase moves the last area into the hole, which this loop already checked
  for (size_t i = areas_.size(); i > 0; --i) {
    const AffectedArea& area = areas_.objects()[i - 1];
    if (area.type == AffectedAreaType::kUserSkill &&
        area.owner_id == owner_id) {
      Remove(area.id, false, users);
    }
  }
}

void AffectedAreaPool::RemoveOwnedByMob(const uint32_t mob_id,
                                        const UserPool& users) {
  if (mob_area_count_ == 0) {
    return;
  }
  for (size_t i = areas_.size(); i > 0; --i) {
    const AffectedArea& area = areas_.objects()[i - 1];
    if (area.type == AffectedAreaType::kMob && area.owner_id == mob_id) {
      Remove(area.id, false, users);
    }
  }
}

size_t AffectedAreaPool::RemoveMobAreas(const uint32_t mob_id,
                                        const int32_t skill_id,
                                        const UserPool& users) {
  if (mob_area_count_ == 0) {
    return 0;
  }
  size_t removed = 0;
  for (size_t i = areas_.size(); i > 0; --i) {
    const AffectedArea& area = areas_.objects()[i - 1];
    if (area.type == AffectedAreaType::kMob && area.owner_id == mob_id &&
        (skill_id == 0 || area.skill_id == skill_id)) {
      Remove(area.id, false, users);
      ++removed;
    }
  }
  return removed;
}

const AffectedArea* AffectedAreaPool::FindMobAreaAt(const FieldPoint point,
                                                    const int32_t skill_id,
                                                    const int32_t level,
                                                    const int32_t slack) const {
  if (mob_area_count_ == 0) {
    return nullptr;
  }
  for (const AffectedArea& area : areas_.objects()) {
    if (area.type == AffectedAreaType::kMob && area.skill_id == skill_id &&
        std::cmp_equal(area.level, level) && area.rect.Contains(point, slack)) {
      return &area;
    }
  }
  return nullptr;
}

bool AffectedAreaPool::TakeUserTick(
    const ObjectId id, const uint32_t character_id,
    const AffectedAreaClock::duration min_interval,
    const AffectedAreaClock::time_point now) {
  return TakeDotHit(id, character_id, min_interval, now);
}

size_t AffectedAreaPool::CountOwned(const uint32_t owner_id,
                                    const int32_t skill_id) const {
  return static_cast<size_t>(
      std::ranges::count_if(areas_.objects(), [&](const AffectedArea& area) {
        return area.owner_id == owner_id && area.skill_id == skill_id;
      }));
}

std::optional<ObjectId> AffectedAreaPool::FindOldestOwned(
    const uint32_t owner_id, const int32_t skill_id) const {
  const AffectedArea* oldest = nullptr;
  for (const AffectedArea& area : areas_.objects()) {
    if (area.owner_id == owner_id && area.skill_id == skill_id &&
        (oldest == nullptr || area.created < oldest->created)) {
      oldest = &area;
    }
  }
  return oldest != nullptr ? std::optional(oldest->id) : std::nullopt;
}

Ar01AreaPad AffectedAreaPool::GetAr01AreaPad(const Ar01AreaQuery& query) const {
  const auto counted = [&query](const AffectedArea& area) {
    return area.skill_id == kAr01AreaSkill && area.created <= query.now &&
           IsAr01AreaOf(area.owner_id, area.team, query);
  };
  Ar01AreaPad result;
  for (const AffectedArea& area : areas_.objects()) {
    if (!counted(area) || !area.rect.Contains(query.point)) {
      continue;
    }
    result.pad = GetAr01AreaValue(area.level, area.option);
    if (query.now - area.created < kAr01InFlightWindow ||
        !area.rect.Contains(query.point, -kAr01EdgeSlack)) {
      result.alternative = 0;
    }
    return result;
  }
  for (const AffectedArea& area : areas_.objects()) {
    if (counted(area) && area.rect.Contains(query.point, kAr01EdgeSlack)) {
      result.alternative = GetAr01AreaValue(area.level, area.option);
      return result;
    }
  }
  for (const RemovedAr01Area& area : removed_ar01_areas_) {
    if (area.owner_id != 0 && query.now - area.removed < kAr01InFlightWindow &&
        IsAr01AreaOf(area.owner_id, area.team, query) &&
        area.rect.Contains(query.point, kAr01EdgeSlack)) {
      result.alternative = GetAr01AreaValue(area.level, area.option);
      return result;
    }
  }
  return result;
}

bool AffectedAreaPool::TakeDotHit(
    const ObjectId id, const uint32_t mob_id,
    const AffectedAreaClock::duration min_interval,
    const AffectedAreaClock::time_point now) {
  AffectedArea* area = areas_.Find(id);
  if (area == nullptr) {
    return false;
  }
  const std::span<AreaDotHit> hits =
      std::span(area->dot_hits).first(area->dot_hit_count);
  const auto found = std::ranges::find(hits, mob_id, &AreaDotHit::mob_id);
  if (found != hits.end()) {
    if (now - found->time < min_interval) {
      return false;
    }
    found->time = now;
    return true;
  }
  if (area->dot_hit_count < area->dot_hits.size()) {
    area->dot_hits[area->dot_hit_count++] = {.mob_id = mob_id, .time = now};
    return true;
  }
  *std::ranges::min_element(hits, {}, &AreaDotHit::time) = {.mob_id = mob_id,
                                                            .time = now};
  return true;
}

bool AffectedAreaPool::TakeUse(const ObjectId id, const UserPool& users) {
  AffectedArea* area = areas_.Find(id);
  if (area == nullptr || area->uses_left <= 0) {
    return false;
  }
  if (--area->uses_left == 0) {
    Remove(id, false, users);
  }
  return true;
}

void AffectedAreaPool::SendEnterField(const user::User& user) const {
  for (const AffectedArea& area : areas_.objects()) {
    if (area.force != 0) {
      continue;
    }
    if (area.start_delay == 0) {
      user.socket().SendPacket(
          net::packets::affected_area::AffectedAreaCreated(area));
      continue;
    }
    AffectedArea started = area;
    started.start_delay = 0;
    user.socket().SendPacket(
        net::packets::affected_area::AffectedAreaCreated(started));
  }
}

size_t AffectedAreaPool::Update(
    const AffectedAreaClock::time_point now, const UserPool& users,
    const std::span<ObjectId, constants::kMaxAreasPerField> due) {
  if (!NeedsUpdate(now)) {
    return 0;
  }
  // Erase moves the last area into the hole, which this loop already checked
  for (size_t i = areas_.size(); i > 0; --i) {
    const AffectedArea& area = areas_.objects()[i - 1];
    if (now >= area.expires) {
      Remove(area.id, false, users);
    }
  }
  size_t count = 0;
  auto next_update = AffectedAreaClock::time_point::max();
  for (AffectedArea& area : areas_.objects()) {
    next_update = std::min(next_update, area.expires);
    if (area.type == AffectedAreaType::kUserSkill) {
      if (now >= area.next_tick && count < due.size()) {
        area.next_tick = now + constants::kAreaTick;
        party_area_buffs_dirty_ |= skill::IsPartyAreaBuff(area.skill_id);
        due[count++] = area.id;
      }
      next_update = std::min(next_update, area.next_tick);
    }
  }
  next_update_ = next_update;
  if (std::exchange(party_area_buffs_dirty_, false)) {
    skill::SyncPartyAreaBuffs(*this, users, now);
  }
  return count;
}

}  // namespace lonems::game::field
