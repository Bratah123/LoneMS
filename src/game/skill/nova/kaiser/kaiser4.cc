#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>

#include "game/character/character_data.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/nova/kaiser/kaiser.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "world/party/party.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// A hyper skill's cooltime Kaiser's Majesty keeps, to put back after
struct KeptCooltime {
  int32_t skill_id = 0;
  int32_t seconds = 0;
};
constexpr size_t kMaxKeptCooltimes = 16;

void SlowGigasWaveTargets(const user::User& user,
                          const combat::AttackResult& result,
                          const int32_t skill_id,
                          const wz::SkillLevelData& skill) {
  SlowKaiserTargets(
      user, result, skill_id, skill.x(),
      skill.time() + LearnedValue(user, SkillId::kKaiser4GigasWaveBurden,
                                  &wz::SkillLevelData::time),
      skill.prop(), true);
}

// MakeLayer_Fog_OneTile 0x4BE3B0 draws one tile on a rect, so a patch a hit
void CreateInfernoBreathAreas(user::User& user,
                              const combat::AttackRequest& request,
                              const wz::SkillLevelData& skill,
                              const combat::AttackResult& result) {
  field::Field* field = user.field();
  if (field == nullptr || user.dead()) {
    return;
  }
  const std::optional<field::AffectedAreaRect> breath = field::MakeSkillRect(
      skill, {.x = user.position().x, .y = user.position().y}, request.left);
  if (!breath) {
    util::LogWarn("[Skill] {} Inferno Breath {} has no rect",
                  user.character_id(), request.skill_id);
    return;
  }
  const auto level = static_cast<uint8_t>(
      user.skills().GetLearnedSkill(request.skill_id).level);
  const field::AffectedAreaClock::time_point now =
      field::AffectedAreaClock::now();
  // MakeAffectedAreaLayer 0x4C16E0 ends the tiles at time plus 61120047's
  const field::AffectedAreaClock::time_point expires =
      now +
      std::chrono::seconds(
          skill.time() + LearnedValue(user, SkillId::kKaiser4InfernoBreathBurn,
                                      &wz::SkillLevelData::time));
  for (const combat::AttackTargetResult& hit : result.target_list()) {
    const std::span<const combat::AttackTarget> targets = request.target_list();
    const auto target =
        std::ranges::find(targets, hit.mob_id, &combat::AttackTarget::mob_id);
    if (target == targets.end()) {
      continue;
    }
    const field::FieldPoint point{.x = target->x, .y = target->y};
    if (!breath->Contains(point, constants::kAreaDotRectSlack)) {
      continue;
    }
    const std::optional<field::AffectedAreaRect> patch =
        field::MakeSkillSecondRect(skill, point, request.left);
    if (!patch) {
      util::LogWarn("[Skill] {} Inferno Breath {} has no lt2 / rb2",
                    user.character_id(), request.skill_id);
      return;
    }
    field::AffectedArea area;
    area.type = field::AffectedAreaType::kUserSkill;
    area.owner_id = user.character_id();
    area.skill_id = request.skill_id;
    area.level = level;
    area.rect = *patch;
    area.x = static_cast<int16_t>(point.x);
    area.y = static_cast<int16_t>(point.y);
    area.flip = !request.left;
    area.created = now;
    area.expires = expires;
    std::ignore = field->affected_area_pool().Create(area, field->user_pool());
  }
}

}  // namespace

LONEMS_SKILL_USE_GATE(SkillId::kKaiser4FinalForm) {
  return CheckKaiserFinalForm(user);
}

LONEMS_SKILL_HANDLER(SkillId::kKaiser4FinalForm) {
  ApplyKaiserDragonForm(user, skill, level);
}

// The form at once with no gauge, its own cr and indieDamR
LONEMS_SKILL_HANDLER(SkillId::kKaiser4FinalTrance) {
  ApplyKaiserDragonForm(user, skill, level);
}

// Skill.wz v on the caster, w on the party members it reaches
LONEMS_SKILL_HANDLER(SkillId::kKaiser4GrandArmor) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry own = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kDamageReduce, data.v(), skill, level, now);
  own.caster_only = true;
  user.buffs().SetTemporaryStat(std::span(&own, 1));
  if (!request.affected_member_bits || data.w() <= 0) {
    return;
  }
  std::array<user::User*, world::party::kMaxPartyMembers> members{};
  const size_t count = user.skills().FindAffectedMembers(
      data, *request.affected_member_bits, false, members);
  const stat::TemporaryStatEntry shared = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kDamageReduce, data.w(), skill, level, now);
  field::Field* field = user.field();
  for (user::User* member : std::span(members).first(count)) {
    if (member == nullptr || member == &user || field == nullptr ||
        !CanReceivePartySkill(skill.skill_id(),
                              member->character_data().character_stat().job)) {
      continue;
    }
    member->buffs().SetTemporaryStat(std::span(&shared, 1));
    member->socket().SendPacket(
        net::packets::user::UserEffectLocalSkillAffected(skill.skill_id(),
                                                         level));
    field->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillAffected(
            member->character_id(), skill.skill_id(), level),
        member);
  }
}

LONEMS_SKILL_HANDLER(SkillId::kKaiser4NovaWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kKaiser4NovaTemperance1015) {
  CureMobDiseases(user);
}

LONEMS_SKILL_HANDLER(SkillId::kKaiser4NovaTemperance1220) {
  CureMobDiseases(user);
}

// Its text: resets every cooltime but the hyper skills'
LONEMS_SKILL_HANDLER(SkillId::kKaiser4KaiserMajesty) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point stat_now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieBooster,
                             data.indie_booster(), skill, level, stat_now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             data.indie_pad(), skill, level, stat_now),
  };
  user.buffs().SetTemporaryStat(entries);
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  std::array<KeptCooltime, kMaxKeptCooltimes> kept{};
  size_t kept_count = 0;
  const wz::SkillInfo& skills = wz::SkillInfo::Get();
  for (const character::SkillRecord& record :
       user.character_data().skill_records()) {
    const wz::SkillEntry* entry = skills.GetSkill(record.skill_id);
    if (kept_count == kept.size() || entry == nullptr || entry->hyper() == 0 ||
        record.skill_id == skill.skill_id() ||
        !user.skills().IsSkillCoolingDown(record.skill_id, now)) {
      continue;
    }
    const auto left = std::chrono::ceil<std::chrono::seconds>(
        user.skills().SkillCooltimeLeft(record.skill_id, now));
    kept[kept_count++] = {.skill_id = record.skill_id,
                          .seconds = static_cast<int32_t>(left.count())};
  }
  std::ignore = user.skills().ResetSkillCooltimes(now, skill.skill_id());
  for (const KeptCooltime& cooltime : std::span(kept).first(kept_count)) {
    user.skills().SetSkillCooltime(cooltime.skill_id, cooltime.seconds, now);
  }
}

LONEMS_ATTACK_HANDLER(SkillId::kKaiser4GigasWave) {
  SlowGigasWaveTargets(user, result, request.skill_id, skill);
}

LONEMS_ATTACK_HANDLER(SkillId::kKaiser4GigasWaveTransfiguration) {
  SlowGigasWaveTargets(user, result, request.skill_id, skill);
}

LONEMS_ATTACK_HANDLER(SkillId::kKaiser4InfernoBreath1105) {
  CreateInfernoBreathAreas(user, request, skill, result);
}

LONEMS_ATTACK_HANDLER(SkillId::kKaiser4InfernoBreath1222) {
  CreateInfernoBreathAreas(user, request, skill, result);
}

}  // namespace lonems::game::skill
