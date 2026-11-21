#include "game/skill/explorer/pirate/pirate.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>

#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;
using stat::DiceInfoSlot;

constexpr int32_t kDiceFaces = 6;
constexpr int32_t kFirstEnhancedDiceFace = 4;
constexpr int32_t kLuckyDiceFace = 7;
// Double Down's SkillValues slot, set after Saving Grace waived a cooltime
constexpr size_t kForcedDoubleValue = 0;
// SetToolTip_Skill 0x1390892 reads two dice as n / 10 and n % 10
constexpr int32_t kTwoDiceFirstFaceScale = 10;

using DiceFaceWeights = std::array<int32_t, kDiceFaces>;

// u, v, w and x read as a percent per face, which no client code reads
[[nodiscard]] DiceFaceWeights GetDiceFaceWeights(const wz::SkillLevelData& data,
                                                 const DiceCount dice) {
  const DiceFaceWeights weights =
      dice == DiceCount::kOne ? DiceFaceWeights{data.u(), data.u(), data.u(),
                                                data.v(), data.v(), data.w()}
                              : DiceFaceWeights{data.u(), data.v(), data.v(),
                                                data.w(), data.w(), data.x()};
  int32_t total = 0;
  for (const int32_t weight : weights) {
    total += std::max(weight, 0);
  }
  if (total == util::kPercent32 &&
      std::ranges::none_of(weights, [](int32_t w) { return w < 0; })) {
    return weights;
  }
  static std::atomic_flag logged;
  if (!logged.test_and_set()) {
    util::LogWarn("[Skill] dice weights sum to {}, faces rolled evenly", total);
  }
  DiceFaceWeights even{};
  even.fill(1);
  return even;
}

// One of the faces first to 6, each by its weight
[[nodiscard]] int32_t RollWeightedFace(util::Rng& rng,
                                       const DiceFaceWeights& weights,
                                       const int32_t first) {
  int32_t total = 0;
  for (int32_t face = first; face <= kDiceFaces; ++face) {
    total += weights[static_cast<size_t>(face - 1)];
  }
  if (total <= 0) {
    return rng.NextInt(first, kDiceFaces);
  }
  int32_t roll = rng.NextInt(1, total);
  for (int32_t face = first; face < kDiceFaces; ++face) {
    roll -= weights[static_cast<size_t>(face - 1)];
    if (roll <= 0) {
      return face;
    }
  }
  return kDiceFaces;
}

enum class DiceFace : int32_t {
  kPdd = 2,
  kMaxHpMp = 3,
  kCritical = 4,
  kDamage = 5,
  kExp = 6,
  kIgnoreDefense = 7,
};

// The UpdatePassiveSkillData slots each face's tooltip reads (0x1390892)
void AddDiceFace(stat::DiceInfo& info, const wz::SkillLevelData& data,
                 const int32_t face, const int32_t bonus) {
  const auto add = [&info, bonus](const DiceInfoSlot slot,
                                  const int32_t value) {
    info.Set(slot, info.Get(slot) + value + bonus);
  };
  switch (static_cast<DiceFace>(face)) {
    case DiceFace::kPdd:
      add(DiceInfoSlot::kPddR, data.pdd_r());
      break;
    case DiceFace::kMaxHpMp:
      add(DiceInfoSlot::kMhpR, data.mhp_r());
      add(DiceInfoSlot::kMmpR, data.mmp_r());
      break;
    case DiceFace::kCritical:
      add(DiceInfoSlot::kCr, data.cr());
      break;
    case DiceFace::kDamage:
      add(DiceInfoSlot::kDipR, data.dam_r());
      break;
    case DiceFace::kExp:
      add(DiceInfoSlot::kExpR, data.exp_r());
      break;
    case DiceFace::kIgnoreDefense:
      add(DiceInfoSlot::kImpR, data.ignore_mobpdp_r() > 0
                                   ? data.ignore_mobpdp_r()
                                   : constants::kUnknownDiceFaceSevenValue);
      break;
  }
}

[[nodiscard]] int32_t LearnedProp(const user::User& user, const SkillId id) {
  const stat::LearnedSkill learned = user.GetLearnedSkill(SkillIdValue(id));
  return learned.learned() ? learned.data().prop() : 0;
}

[[nodiscard]] int32_t RollOtherFace(const field::Field& field,
                                    const int32_t face) {
  util::Rng* rng = field.rng();
  if (face > kDiceFaces) {
    return rng != nullptr ? rng->NextInt(1, kDiceFaces) : 1;
  }
  int32_t other = rng != nullptr ? rng->NextInt(1, kDiceFaces - 1) : 1;
  if (other >= face) {
    ++other;
  }
  return other;
}

}  // namespace

void ApplySpeedInfusion(user::User& user, const wz::SkillEntry& skill,
                        const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatEntry booster = stat::MakeTwoStateTemporaryStat(
      CharacterTemporaryStat::kPartyBooster, data.x(), skill.skill_id(),
      data.time() * stat::kTwoStateTermUnitMs, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&booster, 1));
}

void ShowSkillAffectedSelect(
    user::User& user, const net::packets::user::SkillAffectedSelect& effect) {
  user.socket().SendPacket(
      net::packets::user::UserEffectLocalSkillAffectedSelect(effect));
  if (const field::Field* field = user.field()) {
    field->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillAffectedSelect(
            user.character_id(), effect),
        &user);
  }
}

int32_t RollDiceFace(const field::Field& field, const wz::SkillLevelData& data,
                     const DiceCount dice, const int32_t enhance_prop) {
  util::Rng* rng = field.rng();
  if (rng == nullptr) {
    return 1;
  }
  const DiceFaceWeights weights = GetDiceFaceWeights(data, dice);
  const bool enhanced = enhance_prop > 0 && RollSkillProp(field, enhance_prop);
  return RollWeightedFace(*rng, weights, enhanced ? kFirstEnhancedDiceFace : 1);
}

void CastDice(user::User& user, const wz::SkillEntry& skill,
              const int32_t level, const DiceRoll& roll) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const bool two_dice = roll.second > 0;
  const bool doubled = two_dice && roll.first == roll.second;
  stat::DiceInfo info;
  if (doubled) {
    AddDiceFace(info, data, roll.first, constants::kDoubleDiceBonus);
  } else {
    AddDiceFace(info, data, roll.first, 0);
    if (two_dice) {
      AddDiceFace(info, data, roll.second, 0);
    }
  }
  const int32_t value =
      two_dice ? (roll.first * kTwoDiceFirstFaceScale) + roll.second
               : roll.first;
  user.SetDice(
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDice, value, skill, level,
                             stat::TemporaryStatClock::now()),
      info);
  ShowSkillAffectedSelect(user,
                          {.select = roll.first,
                           .suffix = net::packets::user::kSkillAffectedNoSuffix,
                           .skill_id = skill.skill_id(),
                           .level = level,
                           .special = false});
  if (two_dice) {
    // specialAffected's frames sit right of affected's, the second die
    ShowSkillAffectedSelect(
        user, {.select = roll.second,
               .suffix = net::packets::user::kSkillAffectedNoSuffix,
               .skill_id = skill.skill_id(),
               .level = level,
               .special = true});
  }
}

namespace {

// Its text: Addition adds a 7, Enhance makes 4-6 likelier
[[nodiscard]] int32_t RollDoubleDownFace(const field::Field& field,
                                         const wz::SkillLevelData& data,
                                         const int32_t addition_prop,
                                         const int32_t enhance_prop) {
  if (addition_prop > 0 && RollSkillProp(field, addition_prop)) {
    return kLuckyDiceFace;
  }
  return RollDiceFace(field, data, DiceCount::kTwo, enhance_prop);
}

void RollDoubleDown(user::User& user, const wz::SkillEntry& skill,
                    const int32_t level,
                    const std::optional<DoubleDownHypers>& hypers) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const int32_t addition = hypers ? LearnedProp(user, hypers->addition) : 0;
  const int32_t enhance = hypers ? LearnedProp(user, hypers->enhance) : 0;
  const int32_t saving_grace =
      hypers ? LearnedProp(user, hypers->saving_grace) : 0;
  const bool forced =
      user.skill_values().Get(skill.skill_id(), kForcedDoubleValue) != 0;
  const wz::SkillLevelData data = skill.GetLevelData(level);
  DiceRoll roll{.first = RollDoubleDownFace(*field, data, addition, enhance)};
  if (forced) {
    std::ignore =
        user.SetSkillValue(skill.skill_id(), kForcedDoubleValue, int64_t{0});
    if (roll.first < kFirstEnhancedDiceFace) {
      roll.first =
          RollDiceFace(*field, data, DiceCount::kTwo, kSkillPropAlways);
    }
    roll.second = roll.first;
  } else if (RollSkillProp(*field, data.prop())) {
    roll.second = roll.first;
  } else {
    roll.second = RollDoubleDownFace(*field, data, addition, enhance);
    if (roll.second == roll.first) {
      roll.second = RollOtherFace(*field, roll.first);
    }
  }
  if (roll.first != roll.second && RollSkillProp(*field, saving_grace)) {
    user.SetSkillCooltime(skill.skill_id(), 0,
                          std::chrono::steady_clock::now());
    std::ignore =
        user.SetSkillValue(skill.skill_id(), kForcedDoubleValue, int64_t{1});
  }
  CastDice(user, skill, level, roll);
}

}  // namespace

void CastDoubleDown(user::User& user, const wz::SkillEntry& skill,
                    const int32_t level, const DoubleDownHypers& hypers) {
  RollDoubleDown(user, skill, level, hypers);
}

void CastDoubleDown(user::User& user, const wz::SkillEntry& skill,
                    const int32_t level) {
  RollDoubleDown(user, skill, level, std::nullopt);
}

// DashSpeed and DashJump, the two-state pair IsDashing 0x14884D0 reads
LONEMS_SKILL_HANDLER(SkillId::kPirateDash) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const int32_t duration_ms = data.time() * stat::kTwoStateTermUnitMs;
  const std::array entries = {
      stat::MakeTwoStateTemporaryStat(CharacterTemporaryStat::kDashSpeed,
                                      data.x(), skill.skill_id(), duration_ms,
                                      now),
      stat::MakeTwoStateTemporaryStat(CharacterTemporaryStat::kDashJump,
                                      data.y(), skill.skill_id(), duration_ms,
                                      now),
  };
  user.SetTemporaryStat(entries);
}

// DoActiveSkill_BoundJump 0x1548520 sends it once per jump chain
LONEMS_SKILL_HANDLER(SkillId::kPirateOctopush) {}

void SetWhalerPotion(user::User& user, const wz::SkillEntry& skill,
                     const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMHPR, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAsrR, data.y(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kTerR, data.v(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDamageReduce, data.w(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

void StunHitMobsOnHcProp(const user::User& user,
                         const combat::AttackResult& result,
                         const int32_t skill_id,
                         const wz::SkillLevelData& data) {
  if (data.hc_time() <= 0 || data.hc_prop() <= 0) {
    return;
  }
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = skill_id,
      .expire =
          field::FieldClock::now() + std::chrono::seconds(data.hc_time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), data.hc_prop(), false);
}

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

}  // namespace lonems::game::skill
