#include "game/field/pool/affected_area_pool.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/constants/skill_constants.h"
#include "game/field/field_state.h"
#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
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

}  // namespace

bool AffectedAreaRect::Contains(const FieldPoint point,
                                const int32_t slack) const {
  return point.x >= left - slack && point.x <= right + slack &&
         point.y >= top - slack && point.y <= bottom + slack;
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

const AffectedArea* AffectedAreaPool::Create(AffectedArea area,
                                             const UserPool& users) {
  if (areas_.size() >= constants::kMaxAreasPerField) {
    util::LogWarn("[AffectedArea] {} skill {} refused: the field is full",
                  area.owner_id, area.skill_id);
    return nullptr;
  }
  area.next_tick = area.created + constants::kAreaTick;
  if (skill::FindAffectedAreaAttack(area.skill_id) != nullptr) {
    ++attack_hooked_count_;
  }
  const ObjectId id = areas_.Insert(area);
  AffectedArea* created = areas_.Find(id);
  created->id = id;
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
  areas_.Erase(id);
}

void AffectedAreaPool::RemoveOwned(const uint32_t owner_id,
                                   const UserPool& users) {
  // Erase moves the last area into the hole, which this loop already checked
  for (size_t i = areas_.size(); i > 0; --i) {
    const AffectedArea& area = areas_.objects()[i - 1];
    if (area.owner_id == owner_id) {
      Remove(area.id, false, users);
    }
  }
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
    user.socket().SendPacket(
        net::packets::affected_area::AffectedAreaCreated(area));
  }
}

size_t AffectedAreaPool::Update(
    const AffectedAreaClock::time_point now, const UserPool& users,
    const std::span<ObjectId, constants::kMaxAreasPerField> due) {
  // Erase moves the last area into the hole, which this loop already checked
  for (size_t i = areas_.size(); i > 0; --i) {
    const AffectedArea& area = areas_.objects()[i - 1];
    if (now >= area.expires) {
      Remove(area.id, false, users);
    }
  }
  size_t count = 0;
  for (AffectedArea& area : areas_.objects()) {
    if (now >= area.next_tick && count < due.size()) {
      area.next_tick = now + constants::kAreaTick;
      due[count++] = area.id;
    }
  }
  return count;
}

}  // namespace lonems::game::field
