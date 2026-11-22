#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/pirate/cannon_shooter.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr size_t kMonkeyMagicStats = 7;

}  // namespace

void ApplyMonkeyMagic(user::User& user, const wz::SkillEntry& skill,
                      const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array<std::pair<CharacterTemporaryStat, int32_t>,
                   kMonkeyMagicStats>
      values = {{
          {CharacterTemporaryStat::kIndieMHP, data.indie_mhp()},
          {CharacterTemporaryStat::kIndieMMP, data.indie_mmp()},
          {CharacterTemporaryStat::kIndieAllStat, data.indie_all_stat()},
          {CharacterTemporaryStat::kIndieSpeed, data.indie_speed()},
          {CharacterTemporaryStat::kIndieJump, data.indie_jump()},
          {CharacterTemporaryStat::kIndieACC, data.indie_acc()},
          {CharacterTemporaryStat::kIndieEVA, data.indie_eva()},
      }};
  std::array<stat::TemporaryStatEntry, kMonkeyMagicStats> entries{};
  size_t count = 0;
  for (const auto& [stat, value] : values) {
    if (value != 0) {
      entries[count++] = MakeSkillTemporaryStat(stat, value, skill, level, now);
    }
  }
  if (count > 0) {
    user.buffs().SetTemporaryStat(std::span(entries).first(count));
  }
}

LONEMS_SKILL_HANDLER(SkillId::kCannonShooter2CannonBooster) {
  ApplyWeaponBooster(user, skill, level);
}

// UserSkills::ApplyPartySkill copies the indie stats to the members in range
LONEMS_SKILL_HANDLER(SkillId::kCannonShooter2MonkeyMagic) {
  ApplyMonkeyMagic(user, skill, level);
}

}  // namespace lonems::game::skill
