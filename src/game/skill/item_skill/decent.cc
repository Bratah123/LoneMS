#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/skill/explorer/pirate/pirate.h"
#include "game/skill/explorer/rogue/rogue.h"
#include "game/skill/item_skill/item_skill.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/skill/town_portal.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// SharpEyes n packs the rate above the max critical damage, as 3121002 does
void ApplyDecentSharpEyes(user::User& user, const wz::SkillEntry& skill,
                          const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatEntry eyes =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kSharpEyes,
                             (data.x() << combat::kCriticalPackRateShift) |
                                 (data.y() & combat::kCriticalPackMaxMask),
                             skill, level, stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&eyes, 1));
}

void ApplyDecentHyperBody(user::User& user, const wz::SkillEntry& skill,
                          const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kMaxHP, data.x(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kMaxMP, data.y(), skill,
                             level, now),
  };
  user.buffs().SetTemporaryStat(entries);
}

void ApplyDecentCombatOrders(user::User& user, const wz::SkillEntry& skill,
                             const int32_t level) {
  const stat::TemporaryStatEntry orders = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kCombatOrders, skill.GetLevelData(level).x(),
      skill, level, stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&orders, 1));
}

// SecondaryStat::GetBlessSkill 0xD04EB0 reads 8005's x, y, u, v, w at level n
void ApplyDecentAdvancedBlessing(user::User& user, const wz::SkillEntry& skill,
                                 const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kUsefulAdvancedBless,
                             level, skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMHP,
                             data.indie_mhp(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMMP,
                             data.indie_mmp(), skill, level, now),
  };
  user.buffs().SetTemporaryStat(entries);
}

// CUserLocal::DoActiveSkill 0x154B2B0: 8001 opens a door, the rest stat change
void CastDecentSkill(user::User& user, const wz::SkillEntry& skill,
                     const int32_t level, const SkillUseRequest& request) {
  const std::optional<DecentSkill> decent = GetDecentSkill(skill.skill_id());
  if (!decent) {
    return;
  }
  switch (*decent) {
    case DecentSkill::kHaste:
      ApplyHaste(user, skill, level);
      return;
    case DecentSkill::kMysticDoor:
      CastTownPortal(user, skill, level, request);
      return;
    case DecentSkill::kSharpEyes:
      ApplyDecentSharpEyes(user, skill, level);
      return;
    case DecentSkill::kHyperBody:
      ApplyDecentHyperBody(user, skill, level);
      return;
    case DecentSkill::kCombatOrders:
      ApplyDecentCombatOrders(user, skill, level);
      return;
    case DecentSkill::kAdvancedBlessing:
      ApplyDecentAdvancedBlessing(user, skill, level);
      return;
    case DecentSkill::kSpeedInfusion:
      ApplySpeedInfusion(user, skill, level);
      return;
  }
}

std::optional<std::string_view> CheckDecentMysticDoor(
    const user::User& user, const wz::SkillEntry&, int32_t,
    const SkillUseRequest& request) {
  return CheckTownPortal(user, request);
}

[[maybe_unused]] const bool kDecentSkillsRegistered = [] {
  for (const SkillId haste : DecentHasteSkills()) {
    for (size_t index = 0; index < kDecentSkillCount; ++index) {
      const int32_t skill_id =
          SkillIdValue(haste) + static_cast<int32_t>(index);
      RegisterSkillHandler(skill_id, &CastDecentSkill);
      if (static_cast<DecentSkill>(index) == DecentSkill::kMysticDoor) {
        RegisterSkillUseGate(skill_id, &CheckDecentMysticDoor);
      }
    }
  }
  return true;
}();

}  // namespace

}  // namespace lonems::game::skill
