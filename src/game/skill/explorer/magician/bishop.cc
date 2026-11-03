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
#include "game/field/field.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/magician/cleric.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "world/party/party.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int64_t kPercent = 100;
// get_boss_damR 0xD0AF10 adds AdvancedBless +2720 as boss damage while n is set
constexpr size_t kAdvancedBlessBossDamageExtra = 0;
// SecondaryStat+9972 HeavensDoor n, which no client code reads
constexpr int32_t kHeavensDoorActive = 1;
// FindParty 0x1531470 adds (-range, -50)-(0, 50) for 2321007
constexpr int32_t kAngelRayPartyRectHalfHeight = 50;

// is_skill_with_vengeance_of_angel 0xC72750 without the equipped ring skills
constexpr auto kVengeanceOfAngelSkills = std::to_array<SkillId>({
    SkillId::kMagicianMagicGuard,
    SkillId::kMagicianTeleport,
    SkillId::kClericInvincible,
    SkillId::kClericBless,
    SkillId::kClericMagicBooster,
    SkillId::kPriestHolySymbol,
    SkillId::kPriestTeleportMastery,
    SkillId::kPriestHolyMagicShell,
    SkillId::kPriestDivineProtection,
    SkillId::kBishopMapleWarrior,
    SkillId::kBishopInfinity,
    SkillId::kBishopAdvancedBlessing,
    SkillId::kBishopAngelRay,
    SkillId::kBishopHeroWill,
    SkillId::kBishopRighteouslyIndignant,
});

void HealPercentOfMax(user::User& user, const int64_t percent) {
  const int64_t amount = int64_t{user.basic_stat().mhp} * percent / kPercent;
  if (amount > 0 && !user.dead()) {
    user.IncHp(util::ClampToInt32(amount));
  }
}

// Advanced Blessing's text: it stacks with every buff but Bless
void ResetBless(user::User& target, const wz::SkillEntry&, int32_t) {
  const int32_t bless = SkillIdValue(SkillId::kClericBless);
  if (target.temporary_stats().GetReason(CharacterTemporaryStat::kBless) ==
      bless) {
    target.ResetTemporaryStat(bless);
  }
}

// Angel Ray has no lt / rb, only FindParty's second rect in front
void HealAngelRayParty(user::User& caster, const wz::SkillEntry& skill,
                       const int32_t level, const uint8_t bits,
                       const int32_t percent) {
  HealPercentOfMax(caster, percent);
  std::array<user::User*, world::party::kMaxPartyMembers> targets{};
  const size_t count = FindPartySkillTargets(
      caster, skill.skill_id(),
      PartySkillRect{.left = -skill.GetLevelData(level).range(),
                     .top = -kAngelRayPartyRectHalfHeight,
                     .right = 0,
                     .bottom = kAngelRayPartyRectHalfHeight},
      bits, targets);
  const std::span<user::User* const> reached = std::span(targets).first(count);
  for (user::User* member : reached) {
    HealPercentOfMax(*member, percent);
  }
  ShareTemporaryStats(caster, skill, level, reached, {});
}

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kBishopAdvancedBlessing) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const stat::LearnedSkill boss_rush = user.GetLearnedSkill(
      SkillIdValue(SkillId::kBishopAdvancedBlessingBossRush));
  const stat::LearnedSkill extra_point = user.GetLearnedSkill(
      SkillIdValue(SkillId::kBishopAdvancedBlessingExtraPoint));
  const stat::LearnedSkill ferocity = user.GetLearnedSkill(
      SkillIdValue(SkillId::kBishopAdvancedBlessingFerocity));
  std::array<stat::TemporaryStatEntry, 5> shared{};
  size_t count = 0;
  shared[count] = MakeSkillTemporaryStat(CharacterTemporaryStat::kAdvancedBless,
                                         level, skill, level, now);
  shared[count++].extra[kAdvancedBlessBossDamageExtra] =
      boss_rush.learned() ? boss_rush.data().bd_r() : 0;
  shared[count++] = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIndieMHP,
      util::AddWrapped(data.indie_mhp(), extra_point.learned()
                                             ? extra_point.data().indie_mhp()
                                             : 0),
      skill, level, now);
  shared[count++] = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIndieMMP,
      util::AddWrapped(data.indie_mmp(), extra_point.learned()
                                             ? extra_point.data().indie_mmp()
                                             : 0),
      skill, level, now);
  if (ferocity.learned()) {
    shared[count++] =
        MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                               ferocity.data().x(), skill, level, now);
    shared[count++] =
        MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMAD,
                               ferocity.data().y(), skill, level, now);
  }
  std::ignore = ApplyPartyBuff(
      user, skill, level,
      request.affected_member_bits.value_or(kNoPartyMemberBits),
      PartyBuff{.shared = std::span(shared).first(count), .caster_only = {}},
      nullptr, ResetBless);
}

LONEMS_SKILL_HANDLER(SkillId::kBishopResurrection) {
  user.ReviveParty(skill, level,
                   request.affected_member_bits.value_or(kNoPartyMemberBits));
}

// Under VengeanceOfAngel the recovery is 2321054's hp at level n
LONEMS_SKILL_HANDLER(SkillId::kBishopAngelRay) {
  int32_t percent = skill.GetLevelData(level).hp();
  const int32_t vengeance = user.temporary_stats().GetValue(
      CharacterTemporaryStat::kVengeanceOfAngel);
  const wz::SkillEntry* indignant = wz::SkillInfo::Get().GetSkill(
      SkillIdValue(SkillId::kBishopRighteouslyIndignant));
  if (vengeance > 0 && indignant != nullptr) {
    percent =
        indignant->GetLevelData(std::min(vengeance, indignant->max_level()))
            .hp();
  }
  HealAngelRayParty(user, skill, level,
                    request.affected_member_bits.value_or(kNoPartyMemberBits),
                    percent);
  GrantAttackPermit(user, skill.skill_id(), std::chrono::steady_clock::now());
}

// CUserLocal::DoActiveSkill_Heal 0x1534EE0: CP 229, then CP 107, no LP 44 wait
LONEMS_ATTACK_GATE(SkillId::kBishopAngelRay) {
  return TakeAttackPermit(user, request.skill_id, now, kHealAttackWindow);
}

// TryDoingMagicAttack 0x15035C6 sends 2321055's CP 229 after this attack
LONEMS_ATTACK_HANDLER(SkillId::kBishopHeavenDoor1052) {
  GrantAttackPermit(user, request.skill_id, std::chrono::steady_clock::now());
}

LONEMS_SKILL_USE_GATE(SkillId::kBishopHeavenDoor1055) {
  const int64_t granted = user.skill_values().Get(
      SkillIdValue(SkillId::kBishopHeavenDoor1052), kAttackPermitValue);
  const int64_t elapsed = util::NowSteadyMillis() - granted;
  if (granted <= 0 || elapsed < 0 ||
      elapsed > kHeavensDoorBlessWindow.count()) {
    return std::string_view("no Heaven's Door attack just before");
  }
  return std::nullopt;
}

// The 2321052 attack before it already started the cooltime
LONEMS_SKILL_COOLTIME(SkillId::kBishopHeavenDoor1055) { return 0; }

// Skill.wz gives the protection no time, so it lasts until it is spent
LONEMS_SKILL_HANDLER(SkillId::kBishopHeavenDoor1055) {
  user.ClearSkillValues(SkillIdValue(SkillId::kBishopHeavenDoor1052));
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry door =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kHeavensDoor,
                             kHeavensDoorActive, skill, level, now);
  HoldUntilToggledOff(door, now);
  std::ignore = ApplyPartyBuff(
      user, skill, level,
      request.affected_member_bits.value_or(kNoPartyMemberBits),
      PartyBuff{.shared = std::span(&door, 1), .caster_only = {}}, nullptr,
      nullptr);
}

// Its text: protects from one KO. The user keeps kHeavensDoorSavedHp
LONEMS_SKILL_EVENT(SkillId::kBishopHeavenDoor1055, SkillEvent::kHit) {
  if (!event.hit.lethal ||
      user.temporary_stats().GetReason(CharacterTemporaryStat::kHeavensDoor) !=
          skill.skill_id()) {
    return;
  }
  event.hit.prevented = true;
  const int32_t hp = user.character_data().character_stat().hp;
  if (hp > kHeavensDoorSavedHp) {
    user.IncHp(kHeavensDoorSavedHp - hp);
  }
  user.ResetTemporaryStat(skill.skill_id());
  util::LogInfo("[Skill] {} Heaven's Door saved a lethal hit of {}",
                user.character_id(), event.hit.damage);
}

// A toggle: DoActiveSkill 0x154E7DF sends CP 230 for the second press
LONEMS_SKILL_HANDLER(SkillId::kBishopRighteouslyIndignant) {
  if (ToggleOffBuff(user, skill.skill_id())) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kVengeanceOfAngel, level,
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMAD,
                             data.indie_mad(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIgnoreMobpdpR,
                             data.ignore_mobpdp_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieBooster,
                             data.indie_booster(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMaxDamageOver,
                             data.indie_max_damage_over(), skill, level, now),
  };
  for (stat::TemporaryStatEntry& entry : entries) {
    HoldUntilToggledOff(entry, now);
  }
  user.SetTemporaryStat(entries);
}

// DoActiveSkill 0x154B2B0 refuses the rest with StringPool 12846
LONEMS_HELD_SKILL_USE_GATE(SkillId::kBishopRighteouslyIndignant) {
  if (std::ranges::contains(kVengeanceOfAngelSkills,
                            static_cast<SkillId>(request.skill_id)) ||
      IsRingSkill(request.skill_id)) {
    return std::nullopt;
  }
  return std::string_view("not usable under Righteously Indignant");
}

}  // namespace lonems::game::skill
