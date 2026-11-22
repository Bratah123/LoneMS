#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "game/skill/explorer/explorer.h"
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

constexpr size_t kMilitaryMightStats = 5;

}  // namespace

// Its text: max HP x %, max MP y %, ATT padX, speed and jump for time s
LONEMS_SKILL_HANDLER(SkillId::kHayato2MilitaryMight) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array<std::pair<CharacterTemporaryStat, int32_t>,
                   kMilitaryMightStats>
      values = {{
          {CharacterTemporaryStat::kIndieMHPR, data.x()},
          {CharacterTemporaryStat::kIndieMMPR, data.y()},
          {CharacterTemporaryStat::kIndiePAD, data.pad_x()},
          {CharacterTemporaryStat::kSpeed, data.speed()},
          {CharacterTemporaryStat::kJump, data.jump()},
      }};
  std::array<stat::TemporaryStatEntry, kMilitaryMightStats> entries{};
  size_t count = 0;
  for (const auto& [temporary_stat, value] : values) {
    if (value != 0) {
      entries[count++] =
          MakeSkillTemporaryStat(temporary_stat, value, skill, level, now);
    }
  }
  user.buffs().SetTemporaryStat(std::span(entries).first(count));
}

LONEMS_SKILL_HANDLER(SkillId::kHayato2KatanaBooster) {
  ApplyWeaponBooster(user, skill, level);
}

}  // namespace lonems::game::skill
