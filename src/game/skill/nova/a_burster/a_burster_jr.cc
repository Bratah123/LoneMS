#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

void ApplyTermsAndConditions(user::User& user, const wz::SkillEntry& skill,
                             const int32_t level) {
  const stat::TemporaryStatEntry entry =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             skill.GetLevelData(level).indie_dam_r(), skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&entry, 1));
}

}  // namespace

// Skill.wz x 85: UI_Open's byte_16B3C74[85] opens the dress-up equip tab
LONEMS_SKILL_HANDLER(SkillId::kABursterJrHyperCoordinate) {
  const int32_t ui_type = skill.GetLevelData(level).x();
  if (ui_type < 0 || !user.OpenUI(static_cast<uint16_t>(ui_type))) {
    util::LogDebug("[Skill] {} Hyper Coordinate opened no UI {}",
                   user.character_id(), ui_type);
  }
}

// DoDressChangeSkill 0x1531F90 sends no CP 229 for Dress-Up
LONEMS_SKILL_USE_GATE(SkillId::kABursterJrDressUp) {
  return std::string_view("Dress-Up is never cast");
}

// Its text is Echo of Hero's: MaxLevelBuff n is the attack percent
LONEMS_SKILL_HANDLER(SkillId::kABursterJrExclusiveSpell) {
  const stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kMaxLevelBuff, skill.GetLevelData(level).x(),
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&entry, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kABursterJrTermsAndConditions) {
  ApplyTermsAndConditions(user, skill, level);
}

// 80001155's own indieDamR is already the halved link value
LONEMS_SKILL_HANDLER(SkillId::kCommonTermsAndConditions) {
  ApplyTermsAndConditions(user, skill, level);
}

}  // namespace lonems::game::skill
