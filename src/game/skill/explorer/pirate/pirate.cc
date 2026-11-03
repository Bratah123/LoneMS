#include "game/skill/explorer/pirate/pirate.h"

#include <array>
#include <cstdint>
#include <span>

#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/user_pool.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;
using stat::DiceInfoSlot;

constexpr int32_t kDiceFaces = 6;
constexpr int32_t kFirstEnhancedDiceFace = 4;
// SetToolTip_Skill 0x1390892 reads two dice as n / 10 and n % 10
constexpr int32_t kTwoDiceFirstFaceScale = 10;
// ShowSkillAffected 0x1432250 suffix 0 draws affected0, the second die
constexpr int32_t kSecondDieEffectSuffix = 0;
constexpr int32_t kDoubledDiceFace = 2;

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
                 const int32_t face, const int32_t times) {
  const auto add = [&info, times](const DiceInfoSlot slot,
                                  const int32_t value) {
    info.Set(slot, info.Get(slot) + (value * times));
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

void ShowDiceFace(user::User& user,
                  const net::packets::user::SkillAffectedSelect& effect) {
  user.socket().SendPacket(
      net::packets::user::UserEffectLocalSkillAffectedSelect(effect));
  if (const field::Field* field = user.field()) {
    field->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillAffectedSelect(
            user.character_id(), effect),
        &user);
  }
}

}  // namespace

int32_t RollDiceFace(const field::Field& field, const int32_t enhance_prop) {
  util::Rng* rng = field.rng();
  if (rng == nullptr) {
    return 1;
  }
  if (enhance_prop > 0 && RollSkillProp(field, enhance_prop)) {
    return rng->NextInt(kFirstEnhancedDiceFace, kDiceFaces);
  }
  return rng->NextInt(1, kDiceFaces);
}

void CastDice(user::User& user, const wz::SkillEntry& skill,
              const int32_t level, const DiceRoll& roll) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const bool two_dice = roll.second > 0;
  const bool doubled = two_dice && roll.first == roll.second;
  stat::DiceInfo info;
  if (doubled) {
    AddDiceFace(info, data, roll.first, kDoubledDiceFace);
  } else {
    AddDiceFace(info, data, roll.first, 1);
    if (two_dice) {
      AddDiceFace(info, data, roll.second, 1);
    }
  }
  const int32_t value =
      two_dice ? (roll.first * kTwoDiceFirstFaceScale) + roll.second
               : roll.first;
  user.SetDice(
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDice, value, skill, level,
                             stat::TemporaryStatClock::now()),
      info);
  ShowDiceFace(user, {.select = roll.first,
                      .suffix = net::packets::user::kSkillAffectedNoSuffix,
                      .skill_id = skill.skill_id(),
                      .level = level,
                      .special = doubled});
  if (two_dice && !doubled) {
    ShowDiceFace(user, {.select = roll.second,
                        .suffix = kSecondDieEffectSuffix,
                        .skill_id = skill.skill_id(),
                        .level = level,
                        .special = false});
  }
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

}  // namespace lonems::game::skill
