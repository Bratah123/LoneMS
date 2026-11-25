#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/item/body_part.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_force_atom.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// TEMPORARY_STAT 0xD7041B: Blood n / 10000, Poison (n / 100) % 100
constexpr int32_t kQuiverBloodScale = 10000;
constexpr int32_t kQuiverPoisonScale = 100;
// TEMPORARY_STAT 0xD7041B shows each count as two decimal digits
constexpr int32_t kMaxQuiverArrows = 99;
// SecondaryStat::_ZtlSecureGet_xQuiverCatridge_ 0xD6C660: shows extra 0 less 1
constexpr size_t kQuiverModeExtra = 0;

enum class QuiverMode : int32_t {
  kBlood = 1,
  kPoison = 2,
  kMagic = 3,
};
constexpr int32_t kQuiverModeCount = 3;

// FORCE_ATOM_INFO nInc of the one atom a Magic Arrow LP 411 creates
constexpr int32_t kMagicArrowInc = 1;
// Effect.wz CharacterEff.img/forceAtom/10/info firstImpact range
constexpr int32_t kMagicArrowFirstImpactMin = 10;
constexpr int32_t kMagicArrowFirstImpactMax = 15;
// Effect.wz CharacterEff.img/forceAtom/10/info secondImpact range
constexpr int32_t kMagicArrowSecondImpactMin = 8;
constexpr int32_t kMagicArrowSecondImpactMax = 10;
// FORCE_ATOM_INFO nAngle in degrees, sprayed upward at random
constexpr int32_t kMagicArrowAngleMin = 50;
constexpr int32_t kMagicArrowAngleMax = 179;
// FORCE_ATOM_INFO nStartDelay and ptStart, which no trace saw set
constexpr int32_t kUnknownMagicArrowStartDelay = 0;
constexpr int32_t kUnknownMagicArrowStartX = 0;
constexpr int32_t kUnknownMagicArrowStartY = 0;
// CForceAtom+228, the hits one arrow may land
constexpr int32_t kMagicArrowMaxHitCount = 1;

struct Quiver {
  std::array<int32_t, kQuiverModeCount> arrows{};
  QuiverMode mode = QuiverMode::kBlood;

  [[nodiscard]] int32_t& at(const QuiverMode of) {
    return arrows[static_cast<size_t>(std::to_underlying(of)) - 1];
  }
  [[nodiscard]] int32_t at(const QuiverMode of) const {
    return arrows[static_cast<size_t>(std::to_underlying(of)) - 1];
  }
};

[[nodiscard]] QuiverMode NextQuiverMode(const QuiverMode mode) {
  return static_cast<QuiverMode>((std::to_underlying(mode) % kQuiverModeCount) +
                                 1);
}

// Enchanted Quiver's level data replaces the cartridge's once learned
[[nodiscard]] wz::SkillLevelData GetQuiverData(const user::User& user,
                                               const wz::SkillEntry& cartridge,
                                               const int32_t level) {
  const stat::LearnedSkill enchanted = user.skills().GetLearnedSkill(
      SkillIdValue(SkillId::kBowMasterEnchantedQuiver1016));
  return enchanted.learned() ? enchanted.data() : cartridge.GetLevelData(level);
}

[[nodiscard]] Quiver MakeFullQuiver(const wz::SkillLevelData& data,
                                    const QuiverMode mode) {
  Quiver quiver{.arrows = {std::clamp(data.y(), 0, kMaxQuiverArrows),
                           std::clamp(data.y(), 0, kMaxQuiverArrows),
                           std::clamp(data.z(), 0, kMaxQuiverArrows)},
                .mode = mode};
  return quiver;
}

[[nodiscard]] Quiver UnpackQuiver(const stat::TemporaryStatEntry& entry) {
  const int32_t mode = entry.extra[kQuiverModeExtra];
  return Quiver{
      .arrows = {entry.value / kQuiverBloodScale,
                 entry.value / kQuiverPoisonScale % kQuiverPoisonScale,
                 entry.value % kQuiverPoisonScale},
      .mode = mode >= 1 && mode <= kQuiverModeCount
                  ? static_cast<QuiverMode>(mode)
                  : QuiverMode::kBlood};
}

[[nodiscard]] int32_t PackQuiver(const Quiver& quiver) {
  return quiver.at(QuiverMode::kBlood) * kQuiverBloodScale +
         quiver.at(QuiverMode::kPoison) * kQuiverPoisonScale +
         quiver.at(QuiverMode::kMagic);
}

void SetQuiver(user::User& user, const wz::SkillEntry& cartridge,
               const int32_t level, const Quiver& quiver) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry entry =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kQuiverCatridge,
                             PackQuiver(quiver), cartridge, level, now);
  HoldUntilToggledOff(entry, now);
  entry.extra[kQuiverModeExtra] = std::to_underlying(quiver.mode);
  entry.caster_only = true;
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
}

// The next mode from the current one that holds arrows, the current last
[[nodiscard]] bool SwitchToLoadedMode(Quiver& quiver) {
  QuiverMode mode = quiver.mode;
  for (int32_t step = 0; step < kQuiverModeCount; ++step) {
    mode = NextQuiverMode(mode);
    if (quiver.at(mode) > 0) {
      quiver.mode = mode;
      return true;
    }
  }
  return false;
}

[[nodiscard]] const stat::TemporaryStatEntry* FindQuiver(
    const user::User& user, const int32_t cartridge_id) {
  const stat::TemporaryStatEntry* held = user.buffs().temporary_stats().Get(
      CharacterTemporaryStat::kQuiverCatridge);
  return held != nullptr && held->reason == cartridge_id ? held : nullptr;
}

// The first target that took damage and still stands
[[nodiscard]] uint32_t FindMagicArrowTarget(
    field::Field& field, const combat::AttackResult& result) {
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field.mob_pool().Find(target.mob_id);
    if (!target.killed && target.damage > 0 && mob != nullptr && !mob->dead()) {
      return target.mob_id;
    }
  }
  return 0;
}

void FireMagicArrow(user::User& user, const combat::AttackResult& result) {
  field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr) {
    return;
  }
  const uint32_t target = FindMagicArrowTarget(*field, result);
  if (target == 0) {
    return;
  }
  const SkillId arrow = user.skills()
                                .GetLearnedSkill(SkillIdValue(
                                    SkillId::kBowMasterEnchantedQuiver1016))
                                .learned()
                            ? SkillId::kBowMasterEnchantedQuiver17
                            : SkillId::kUnknownHunterSkill10;
  util::Rng& rng = *field->rng();
  const combat::ForceAtomInfo atom{
      .key = 0,
      .inc = kMagicArrowInc,
      .first_impact =
          rng.NextInt(kMagicArrowFirstImpactMin, kMagicArrowFirstImpactMax),
      .second_impact =
          rng.NextInt(kMagicArrowSecondImpactMin, kMagicArrowSecondImpactMax),
      .angle = rng.NextInt(kMagicArrowAngleMin, kMagicArrowAngleMax),
      .start_delay = kUnknownMagicArrowStartDelay,
      .start_x = kUnknownMagicArrowStartX,
      .start_y = kUnknownMagicArrowStartY,
      .create_time = 0,
      .max_hit_count = kMagicArrowMaxHitCount};
  user.force_atom().IssueForceAtom(
      SkillIdValue(arrow), combat::ForceAtomType::kQuiverCartridge, target,
      atom, std::chrono::steady_clock::now());
}

void ApplyQuiverArrow(user::User& user, const QuiverMode mode,
                      const wz::SkillLevelData& data, const int32_t skill_id,
                      const combat::AttackRequest& request,
                      const combat::AttackResult& result) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  switch (mode) {
    case QuiverMode::kBlood: {
      if (!RollSkillProp(*field, data.w())) {
        return;
      }
      const int64_t heal =
          SumAttackDamage(result) * data.x() / util::kPercent32;
      if (heal > 0) {
        user.stat().IncHp(util::ClampToInt32(heal));
      }
      return;
    }
    case QuiverMode::kPoison:
      BurnHitMobs(user, result,
                  SkillBurn{.skill_id = skill_id,
                            .lines = std::max<int32_t>(request.hit_count, 1),
                            .dot = data.dot(),
                            .interval_seconds = data.dot_interval(),
                            .time_seconds = data.dot_time(),
                            .max_super_pos = data.dot_superpos()});
      return;
    case QuiverMode::kMagic:
      if (RollSkillProp(*field, data.u())) {
        FireMagicArrow(user, result);
      }
      return;
  }
}

// The Magic Arrow and the Arrow Blaster fire no arrow of the quiver
[[nodiscard]] bool SpendsQuiverArrow(
    const SkillEventData::AttackResolved& attack) {
  return attack.result != nullptr && attack.request != nullptr &&
         attack.request->type == combat::AttackType::kShoot &&
         !attack.request->box_attack &&
         !combat::IsServerForceAtomSkill(attack.skill_id) &&
         std::ranges::any_of(attack.result->target_list(),
                             [](const combat::AttackTargetResult& target) {
                               return target.damage > 0;
                             });
}

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kHunterBowBooster) {
  ApplyWeaponBooster(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kHunterSoulArrowBow) {
  ApplySoulArrow(user, skill, level);
}

LONEMS_ATTACK_HANDLER(SkillId::kHunterArrowBomb) {
  StunHitMobs(user, result, request.skill_id, skill.prop(), skill.time());
}

// Each key press moves to the next mode with arrows. Enchanted Quiver locks it
LONEMS_SKILL_HANDLER(SkillId::kHunterQuiverCartridge) {
  if (user.buffs().temporary_stats().IsSet(
          CharacterTemporaryStat::kAdvancedQuiver)) {
    util::LogDebug(
        "[Skill] {} Quiver Cartridge kept its mode: Enchanted Quiver",
        user.character_id());
    return;
  }
  const wz::SkillLevelData data = GetQuiverData(user, skill, level);
  const stat::TemporaryStatEntry* held = FindQuiver(user, skill.skill_id());
  if (held == nullptr) {
    SetQuiver(user, skill, level, MakeFullQuiver(data, QuiverMode::kBlood));
    return;
  }
  Quiver quiver = UnpackQuiver(*held);
  if (!SwitchToLoadedMode(quiver)) {
    quiver = MakeFullQuiver(data, NextQuiverMode(quiver.mode));
  }
  SetQuiver(user, skill, level, quiver);
}

LONEMS_SKILL_EVENT(SkillId::kHunterQuiverCartridge, SkillEvent::kEnterField) {
  if (level <= 0 || FindQuiver(user, skill.skill_id()) != nullptr) {
    return;
  }
  SetQuiver(
      user, skill, level,
      MakeFullQuiver(GetQuiverData(user, skill, level), QuiverMode::kBlood));
}

// A bow shot that hits uses the mode's arrow. An empty quiver fills up again
LONEMS_SKILL_EVENT(SkillId::kHunterQuiverCartridge,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (level <= 0 || user.dead() || !SpendsQuiverArrow(attack) ||
      GetWornWeaponType(user.character_data(), item::BodyPart::kWeapon) !=
          item::WeaponType::kBow) {
    return;
  }
  const stat::TemporaryStatEntry* held = FindQuiver(user, skill.skill_id());
  if (held == nullptr) {
    return;
  }
  Quiver quiver = UnpackQuiver(*held);
  const wz::SkillLevelData data = GetQuiverData(user, skill, level);
  ApplyQuiverArrow(user, quiver.mode, data, skill.skill_id(), *attack.request,
                   *attack.result);
  if (user.buffs().temporary_stats().IsSet(
          CharacterTemporaryStat::kAdvancedQuiver) ||
      FindQuiver(user, skill.skill_id()) == nullptr) {
    return;
  }
  int32_t& left = quiver.at(quiver.mode);
  left = std::max(left - 1, 0);
  if (left == 0 && !SwitchToLoadedMode(quiver)) {
    quiver = MakeFullQuiver(data, quiver.mode);
  }
  SetQuiver(user, skill, level, quiver);
}

}  // namespace lonems::game::skill
