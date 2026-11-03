#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/user_pool.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/pirate/infighter.h"
#include "game/skill/explorer/pirate/pirate.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "world/party/party.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int64_t kMillisPerSecond = 1000;
// Stimulate n, which no client code but GetRemainTime reads
constexpr int32_t kStimulateActive = 1;
// The 5121054 SkillValues slot, the steady ms of the next energy refill
constexpr size_t kStimulateReadyValue = 0;
// The 5121052 SkillValues slot, the steady ms of its last accepted attack
constexpr size_t kPowerUnityAttackValue = 0;
// A 5121055 CP 229 counts only this soon after an accepted 5121052 attack
constexpr std::chrono::milliseconds kPowerUnityStackWindow{1000};

void ShowSkillAffected(user::User& user, const int32_t skill_id,
                       const int32_t level) {
  user.socket().SendPacket(
      net::packets::user::UserEffectLocalSkillAffected(skill_id, level));
  if (const field::Field* field = user.field()) {
    field->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillAffected(user.character_id(),
                                                          skill_id, level),
        &user);
  }
}

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kViperMapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kViperEpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kViperHeroWill) { CureMobDiseases(user); }

LONEMS_SKILL_HANDLER(SkillId::kViperDoubleDown) {
  CastDoubleDown(user, skill, level,
                 {.saving_grace = SkillId::kViperDoubleDownSavingGrace,
                  .addition = SkillId::kViperDoubleDownAddition,
                  .enhance = SkillId::kViperDoubleDownEnhance});
}

// 0x150D2ED took the share and set dword_1E3CAD8, the buff is its text
LONEMS_SKILL_EVENT(SkillId::kViperPirateRevenge, SkillEvent::kHit) {
  if (level <= 0 || !event.hit.viper_revenge) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  std::ignore = user.SetSkillValue(
      skill.skill_id(), constants::kViperRevengeReadyValue,
      util::NowSteadyMillis() + (int64_t{data.x()} * kMillisPerSecond));
  if (event.hit.prevented) {
    return;
  }
  const stat::TemporaryStatEntry revenge = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIndieDamR, data.indie_dam_r(), skill, level,
      stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&revenge, 1));
  ShowSkillAffected(user, skill.skill_id(), level);
}

// Its text: clears the caster's and the party's cooltimes but its own
LONEMS_SKILL_HANDLER(SkillId::kViperTimeLeap) {
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const size_t cleared = user.ResetSkillCooltimes(now, skill.skill_id());
  size_t members_cleared = 0;
  if (request.affected_member_bits) {
    std::array<user::User*, world::party::kMaxPartyMembers> members{};
    const size_t count =
        user.FindAffectedMembers(skill.GetLevelData(level),
                                 *request.affected_member_bits, false, members);
    for (user::User* member : std::span(members).first(count)) {
      members_cleared += member->ResetSkillCooltimes(now, skill.skill_id());
      member->socket().SendPacket(
          net::packets::user::UserEffectLocalSkillAffected(skill.skill_id(),
                                                           level));
    }
  }
  util::LogDebug("[Skill] {} Time Leap cleared {} own and {} party cooltimes",
                 user.character_id(), cleared, members_cleared);
}

// PartyBooster is the two-state slot GetAttackSpeedDegree adds to a booster
LONEMS_SKILL_HANDLER(SkillId::kViperSpeedInfusion) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatEntry booster = stat::MakeTwoStateTemporaryStat(
      CharacterTemporaryStat::kPartyBooster, data.x(), skill.skill_id(),
      data.time() * stat::kTwoStateTermUnitMs, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&booster, 1));
}

// Its text: damage +x%
LONEMS_SKILL_HANDLER(SkillId::kViperCrossbones) {
  const stat::TemporaryStatEntry damage = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kDamR, skill.GetLevelData(level).x(), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&damage, 1));
}

// Its text: x energy every subTime seconds, damage +indieDamR
LONEMS_SKILL_HANDLER(SkillId::kViperStimulatingConversation) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kStimulate,
                             kStimulateActive, skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
  std::ignore = user.SetSkillValue(
      skill.skill_id(), kStimulateReadyValue,
      util::NowSteadyMillis() +
          (int64_t{std::max(data.sub_time(), 1)} * kMillisPerSecond));
}

LONEMS_SKILL_EVENT(SkillId::kViperStimulatingConversation,
                   SkillEvent::kFieldTick) {
  const stat::TemporaryStats& temporary = user.temporary_stats();
  if (level <= 0 || user.dead() ||
      temporary.GetReason(CharacterTemporaryStat::kStimulate) !=
          skill.skill_id()) {
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  if (now_ms <
      user.skill_values().Get(skill.skill_id(), kStimulateReadyValue)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  std::ignore = user.SetSkillValue(
      skill.skill_id(), kStimulateReadyValue,
      now_ms + (int64_t{std::max(data.sub_time(), 1)} * kMillisPerSecond));
  AddEnergy(user, data.x());
}

// The client follows each accepted attack with 5121055's CP 229
LONEMS_ATTACK_HANDLER(SkillId::kViperPowerUnity1052) {
  std::ignore = user.SetSkillValue(request.skill_id, kPowerUnityAttackValue,
                                   util::NowSteadyMillis());
}

LONEMS_SKILL_USE_GATE(SkillId::kViperPowerUnity1055) {
  const int64_t attacked = user.skill_values().Get(
      SkillIdValue(SkillId::kViperPowerUnity1052), kPowerUnityAttackValue);
  const int64_t elapsed = util::NowSteadyMillis() - attacked;
  if (attacked <= 0 || elapsed < 0 ||
      elapsed > kPowerUnityStackWindow.count()) {
    return std::string_view("no Power Unity attack just before");
  }
  return std::nullopt;
}

// The 5121052 attack before it already started the cooltime
LONEMS_SKILL_COOLTIME(SkillId::kViperPowerUnity1055) { return 0; }

// P0 0xD2F32D reads n stacks of 5121055, which its text caps at 4
LONEMS_SKILL_HANDLER(SkillId::kViperPowerUnity1055) {
  user.ClearSkillValues(SkillIdValue(SkillId::kViperPowerUnity1052));
  const stat::TemporaryStats& temporary = user.temporary_stats();
  const int32_t held =
      temporary.GetReason(CharacterTemporaryStat::kUnityOfPower) ==
              skill.skill_id()
          ? temporary.GetValue(CharacterTemporaryStat::kUnityOfPower)
          : 0;
  const stat::TemporaryStatEntry stacks = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kUnityOfPower,
      std::min(held + 1, constants::kPowerUnityMaxStacks), skill, level,
      stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&stacks, 1));
}

}  // namespace lonems::game::skill
