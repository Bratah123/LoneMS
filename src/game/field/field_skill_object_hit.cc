#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_stat.h"
#include "game/combat/combat.h"
#include "game/constants/mob/mob_constants.h"
#include "game/constants/skill/combat_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/field_instance.h"
#include "game/field/field_pools.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "net/client_socket.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packets/user/user_packet.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kSkillObjectPositionSlack = constants::kPartySkillRangeSlackX;
constexpr int32_t kCastLaserStartAngleSpan = 90;
constexpr int32_t kMaxAreaLevel = std::numeric_limits<uint8_t>::max();
constexpr std::chrono::milliseconds kMaxEncounterMobAreaDuration =
    kFieldInstanceMaxLifetime;

[[nodiscard]] int32_t LaserBeamLength(const wz::MobSkillLevelData& data) {
  const int32_t length = data.rb.x - data.lt.x;
  return length > 0 ? length : constants::kMobLaserEmptyRectLength;
}

[[nodiscard]] bool WithinLaserReach(const mob::Mob& mob,
                                    const user::User& user,
                                    const int32_t length) {
  const int64_t dx = int64_t{user.position().x} - mob.x();
  const int64_t dy = int64_t{user.position().y} - mob.y();
  const int64_t reach = int64_t{length} + constants::kMobLaserReachSlack;
  return (dx * dx) + (dy * dy) <= reach * reach;
}

[[nodiscard]] bool LtrbDamageFacesLeft(const mob::Mob& mob) {
  if (mob.mob_template().forced_flip() != 0) {
    return false;
  }
  return mob.mob_template().no_flip() != 0 || mob.facing_left();
}

[[nodiscard]] SkillObjectHitCheck RefusedSkillObjectHit(
    const std::string_view source, const std::string_view refusal) {
  return {.verdict = SkillObjectHitVerdict::kRefused,
          .damage_percent = 0,
          .source = source,
          .refusal = refusal};
}

[[nodiscard]] SkillObjectHitCheck AcceptedSkillObjectHit(
    const std::string_view source, const int32_t damage_percent) {
  return {.verdict = SkillObjectHitVerdict::kAccepted,
          .damage_percent = damage_percent,
          .source = source,
          .refusal = {}};
}

}

void Field::SendEncounterPacket(const uint32_t character_id,
                                const std::span<const uint8_t> bytes) {
  uint16_t opcode = 0;
  if (bytes.size() < sizeof(opcode)) {
    return;
  }
  std::memcpy(&opcode, bytes.data(), sizeof(opcode));
  net::OutPacket packet(static_cast<net::opcode::Server>(opcode));
  packet.EncodeBuffer(bytes.subspan(sizeof(opcode)));
  if (character_id == 0) {
    user_pool_.Broadcast(packet, nullptr);
    return;
  }
  if (const user::User* user = user_pool_.Find(character_id)) {
    user->socket().SendPacket(packet);
  }
}

bool Field::CreateEncounterMobArea(const EncounterMobArea& area,
                                   const FieldClock::time_point now) {
  const mob::Mob* owner = pools_->mob_pool.Find(area.mob_id);
  if (owner == nullptr || owner->dead()) {
    util::LogWarn("[Field {}] encounter area {}/{} refused: mob {} is not live",
                  field_id(), area.skill, area.level, area.mob_id);
    return false;
  }
  if (pools_->affected_area_pool.mob_area_count() >= kMaxMobAffectedAreas) {
    util::LogWarn(
        "[Field {}] encounter area {}/{} of mob {} refused: {} mob areas live",
        field_id(), area.skill, area.level, area.mob_id,
        pools_->affected_area_pool.mob_area_count());
    return false;
  }
  if (area.left >= area.right || area.top >= area.bottom || area.level < 1 ||
      area.level > kMaxAreaLevel || area.duration.count() <= 0 ||
      area.duration > kMaxEncounterMobAreaDuration ||
      wz::SkillInfo::Get().GetMobSkillLevelData(area.skill, area.level) ==
          nullptr) {
    util::LogWarn(
        "[Field {}] encounter area {}/{} of mob {} refused: rect ({}, {})-({}, "
        "{}), {} ms",
        field_id(), area.skill, area.level, area.mob_id, area.left, area.top,
        area.right, area.bottom, area.duration.count());
    return false;
  }
  AffectedArea placed;
  placed.type = AffectedAreaType::kMob;
  placed.owner_id = area.mob_id;
  placed.skill_id = area.skill;
  placed.level = static_cast<uint8_t>(area.level);
  placed.rect = AffectedAreaRect{.left = area.left,
                                 .top = area.top,
                                 .right = area.right,
                                 .bottom = area.bottom};
  placed.x = owner->x();
  placed.y = owner->y();
  placed.flip = !owner->facing_left();
  placed.option = static_cast<uint32_t>(area.option);
  placed.option_flag = area.option_flag;
  placed.force = area.force;
  placed.elem_attr = area.elem_attr;
  placed.created = now;
  placed.expires = now + area.duration;
  return pools_->affected_area_pool.Create(placed, user_pool_) != nullptr;
}

size_t Field::RemoveEncounterMobArea(const ObjectId mob_id,
                                     const int32_t skill) {
  return pools_->affected_area_pool.RemoveMobAreas(mob_id, skill, user_pool_);
}

size_t Field::ReviveDeadUsersInPlace(
    [[maybe_unused]] const FieldClock::time_point now) {
  std::vector<uint32_t> dead;
  for (const user::User* user : user_pool_.users()) {
    if (user->dead()) {
      dead.push_back(user->character_id());
    }
  }
  size_t revived = 0;
  for (const uint32_t character_id : dead) {
    user::User* user = user_pool_.Find(character_id);
    if (user == nullptr || !user->dead()) {
      continue;
    }
    user->stat().IncHp(user->stat().basic_stat().mhp);
    user->stat().IncMp(user->stat().basic_stat().mmp);
    user->socket().SendPacket(net::packets::user::UserRespawn(
        character_id, net::packets::user::UserRespawnResult::kRevived));
    if (user->buffs().temporary_stats().Get(
            stat::CharacterTemporaryStat::kCapDebuff) != nullptr) {
      user->buffs().ResetTemporaryStatByStat(
          stat::CharacterTemporaryStat::kCapDebuff);
    }
    util::LogInfo("[Field {}] {} revived in place by the encounter",
                  field_id(), character_id);
    ++revived;
  }
  return revived;
}

bool Field::StartMobLaserFromCast(const ObjectId mob_id,
                                  const mob::MobSkillCast& cast,
                                  const wz::MobSkillLevelData& data,
                                  const FieldClock::time_point now) {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || mob->laser().has_value()) {
    return false;
  }
  const int32_t angle =
      rng() == nullptr ? 0 : rng()->NextInt(0, kCastLaserStartAngleSpan - 1);
  return StartMobLaser(mob_id, cast.slot.skill, cast.slot.level, data.x, true,
                       angle, now);
}

void Field::OnUserHitBySkillObject(user::User& user,
                                   const combat::HitRequest& hit,
                                   const FieldClock::time_point now) {
  if (hit.damage <= 0) {
    RefuseUnsourcedHit(user, hit, "no damage", now);
    return;
  }
  SkillObjectHitCheck check = CheckLaserHit(user, hit, now);
  if (check.verdict == SkillObjectHitVerdict::kUnclaimed) {
    check = CheckLtrbDamageHit(user, hit, now);
  }
  if (check.verdict == SkillObjectHitVerdict::kUnclaimed) {
    check = CheckEncounterSkillObjectHit(user, hit, now);
  }
  if (check.verdict == SkillObjectHitVerdict::kAccepted) {
    ApplySkillObjectHit(user, hit, check.damage_percent, check.source, now);
    return;
  }
  RefuseUnsourcedHit(user, hit,
                     check.verdict == SkillObjectHitVerdict::kRefused
                         ? check.refusal
                         : "no live source sent it",
                     now);
}

SkillObjectHitCheck Field::CheckLaserHit(const user::User& user,
                                         const combat::HitRequest& hit,
                                         const FieldClock::time_point now) {
  constexpr std::string_view kSource = "laser";
  if (hit.mob_skill_id != mob::MobSkillIdValue(mob::MobSkillId::kLaser)) {
    return {};
  }
  const wz::MobSkillLevelData* data = wz::SkillInfo::Get().GetMobSkillLevelData(
      hit.mob_skill_id, hit.mob_skill_level);
  if (data == nullptr) {
    return {};
  }
  bool claimed = false;
  bool in_reach = false;
  bool settled = false;
  for (const mob::Mob& mob : pools_->mob_pool.mobs()) {
    const std::optional<mob::MobLaserState>& laser = mob.laser();
    if (mob.dead() || !laser.has_value() ||
        laser->skill != hit.mob_skill_id ||
        laser->level != hit.mob_skill_level) {
      continue;
    }
    claimed = true;
    if (now - laser->started_at < constants::kMobLaserHitInterval) {
      continue;
    }
    settled = true;
    if (WithinLaserReach(mob, user, LaserBeamLength(*data))) {
      in_reach = true;
      break;
    }
  }
  if (!claimed) {
    return {};
  }
  if (hit.mob_skill_param != 0) {
    return RefusedSkillObjectHit(kSource, "a laser hit names a ball");
  }
  if (!settled) {
    return RefusedSkillObjectHit(kSource,
                                 "the laser is younger than its hit interval");
  }
  if (!in_reach) {
    return RefusedSkillObjectHit(kSource, "out of every beam's reach");
  }
  if (data->fix_dam_r <= 0) {
    return RefusedSkillObjectHit(kSource, "the laser level has no fixDamR");
  }
  auto* stamp = std::ranges::find(laser_hit_stamps_, user.character_id(),
                                  &LaserHitStamp::character_id);
  if (stamp != laser_hit_stamps_.end() &&
      now - stamp->at < constants::kMobLaserHitInterval -
                            constants::kMobLaserHitIntervalSlack) {
    return RefusedSkillObjectHit(kSource, "a laser hit within its interval");
  }
  if (stamp != laser_hit_stamps_.end()) {
    stamp->at = now;
  } else if (laser_hit_stamps_.full()) {
    *std::ranges::min_element(laser_hit_stamps_, {}, &LaserHitStamp::at) =
        LaserHitStamp{.character_id = user.character_id(), .at = now};
  } else {
    static_cast<void>(laser_hit_stamps_.TryPush(
        LaserHitStamp{.character_id = user.character_id(), .at = now}));
  }
  return AcceptedSkillObjectHit(kSource, data->fix_dam_r);
}

SkillObjectHitCheck Field::CheckLtrbDamageHit(
    const user::User& user, const combat::HitRequest& hit,
    const FieldClock::time_point now) {
  constexpr std::string_view kSource = "LP 803";
  static_cast<void>(recent_ltrb_damage_skills_.EraseIf(
      [now](const RecentLtrbDamageSkill& record) {
        return now - record.sent_at > kLtrbDamageHitWindow;
      }));
  bool claimed = false;
  bool inside = false;
  RecentLtrbDamageSkill* fresh = nullptr;
  for (RecentLtrbDamageSkill& record : recent_ltrb_damage_skills_) {
    if (record.skill != hit.mob_skill_id ||
        record.level != hit.mob_skill_level) {
      continue;
    }
    claimed = true;
    const int32_t x = user.position().x;
    const int32_t y = user.position().y;
    if (x < record.left - kSkillObjectPositionSlack ||
        x > record.right + kSkillObjectPositionSlack ||
        y < record.top - kSkillObjectPositionSlack ||
        y > record.bottom + kSkillObjectPositionSlack) {
      continue;
    }
    inside = true;
    if (!record.hit_users.Contains(user.character_id())) {
      fresh = &record;
      break;
    }
  }
  if (!claimed) {
    return {};
  }
  if (hit.mob_skill_param != 0) {
    return RefusedSkillObjectHit(kSource, "an LP 803 hit names a ball");
  }
  if (!inside) {
    return RefusedSkillObjectHit(kSource, "outside every LP 803 rect");
  }
  if (fresh == nullptr) {
    return RefusedSkillObjectHit(kSource, "already hit by that LP 803");
  }
  const wz::MobSkillLevelData* data = wz::SkillInfo::Get().GetMobSkillLevelData(
      hit.mob_skill_id, hit.mob_skill_level);
  if (data == nullptr || data->fix_dam_r <= 0) {
    return RefusedSkillObjectHit(kSource, "the LP 803 level has no fixDamR");
  }
  if (fresh->hit_users.TryPush(user.character_id()) == nullptr) {
    util::LogDebug(
        "[Field {}] LP 803 hit list of mob {} is full, {} accepted unrecorded",
        field_id(), fresh->mob_id, user.character_id());
  }
  return AcceptedSkillObjectHit(kSource, data->fix_dam_r);
}

SkillObjectHitCheck Field::CheckEncounterSkillObjectHit(
    const user::User& user, const combat::HitRequest& hit,
    const FieldClock::time_point now) {
  constexpr std::string_view kSource = "encounter";
  Encounter* encounter = running_encounter();
  if (encounter == nullptr || !instance_->IsMember(user.character_id())) {
    return {};
  }
  EncounterContext context(*instance_, now);
  const EncounterSkillObjectHitResult result =
      encounter->OnUserHitBySkillObject(
          context,
          EncounterSkillObjectHit{.field_id = field_id(),
                                  .character_id = user.character_id(),
                                  .skill = hit.mob_skill_id,
                                  .level = hit.mob_skill_level,
                                  .param = hit.mob_skill_param,
                                  .x = user.position().x,
                                  .y = user.position().y});
  if (!result.accepted) {
    return RefusedSkillObjectHit(kSource, "the encounter refused it");
  }
  return AcceptedSkillObjectHit(kSource, result.damage_percent);
}

void Field::RefuseUnsourcedHit(user::User& user, const combat::HitRequest& hit,
                               const std::string_view reason,
                               const FieldClock::time_point now) {
  if (TakeHazardRefusalLog(now)) {
    util::LogWarn(
        "[Field {}] {} hit index {} ({}/{} param {}, tick {} source {}) for {} "
        "refused: {}",
        field_id(), user.character_id(), hit.attack_index, hit.mob_skill_id,
        hit.mob_skill_level, hit.mob_skill_param, hit.tick_value,
        hit.tick_source, hit.damage, reason);
  }
  if (hit.damage > 0 && !user.dead()) {
    user.stat().SendStatChanged(character::cs::kHp);
  }
}

void Field::RecordLtrbDamageSkill(const mob::Mob& caster,
                                  const PendingMobScreenDamage& pending,
                                  const wz::MobSkillLevelData& data,
                                  const FieldClock::time_point now) {
  static_cast<void>(recent_ltrb_damage_skills_.EraseIf(
      [now](const RecentLtrbDamageSkill& record) {
        return now - record.sent_at > kLtrbDamageHitWindow;
      }));
  if (recent_ltrb_damage_skills_.full()) {
    recent_ltrb_damage_skills_.Erase(recent_ltrb_damage_skills_.begin());
  }
  const mob::MobRect rect = mob::MakeMobSkillRect(
      data, caster.x(), caster.y(), LtrbDamageFacesLeft(caster));
  static_cast<void>(recent_ltrb_damage_skills_.TryPush(
      RecentLtrbDamageSkill{.mob_id = pending.caster_id,
                            .skill = pending.skill,
                            .level = pending.level,
                            .left = rect.left,
                            .top = rect.top,
                            .right = rect.right,
                            .bottom = rect.bottom,
                            .sent_at = now,
                            .hit_users = {}}));
}

void Field::RecordSelfDestruct(const mob::Mob& mob,
                               const FieldClock::time_point now) {
  static_cast<void>(
      recent_self_destructs_.EraseIf([now](const RecentSelfDestruct& record) {
        return now - record.at > kRecentSelfDestructWindow;
      }));
  if (recent_self_destructs_.full()) {
    recent_self_destructs_.Erase(recent_self_destructs_.begin());
  }
  static_cast<void>(recent_self_destructs_.TryPush(
      RecentSelfDestruct{.mob_id = mob.object_id(),
                         .template_id = mob.template_id(),
                         .x = mob.x(),
                         .y = mob.y(),
                         .at = now,
                         .hit_users = {}}));
}

void Field::ApplyDepartedSelfDestructDisease(user::User& user,
                                             const combat::HitRequest& hit,
                                             const FieldClock::time_point now) {
  auto* record = std::ranges::find_if(
      recent_self_destructs_, [&hit, now](const RecentSelfDestruct& blast) {
        return blast.mob_id == hit.mob_id &&
               blast.template_id == hit.template_id &&
               now - blast.at <= kRecentSelfDestructWindow;
      });
  if (record == recent_self_destructs_.end() ||
      std::abs(user.position().x - record->x) > constants::kHitRangeX ||
      std::abs(user.position().y - record->y) > constants::kHitRangeY ||
      record->hit_users.Contains(user.character_id()) ||
      record->hit_users.TryPush(user.character_id()) == nullptr) {
    return;
  }
  const wz::MobTemplate* blast_template =
      wz::MobInfo::Get().GetMobTemplate(record->template_id);
  if (blast_template == nullptr) {
    return;
  }
  const std::span<const wz::MobAttackInfo> attacks = blast_template->attacks();
  if (!std::cmp_less(hit.attack_index, attacks.size())) {
    return;
  }
  const wz::MobAttackInfo& attack =
      attacks[static_cast<size_t>(hit.attack_index)];
  if (attack.disease <= 0) {
    return;
  }
  static_cast<void>(ApplyMobDisease(user, attack.disease, attack.level, now,
                                    false, hit.mob_id));
}

}
