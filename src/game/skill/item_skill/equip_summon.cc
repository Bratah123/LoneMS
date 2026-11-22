#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>

#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

struct EquipSummonBuff {
  SkillId summon;
  SkillId buff;
};

// get_equipped_skill_buff 0xC706B0 per summon of an equipped ring
constexpr auto kEquipSummonBuffs = std::to_array<EquipSummonBuff>({
    {.summon = SkillId::kCommonWhiteAngel,
     .buff = SkillId::kCommonWhiteAngelicBlessing},
    {.summon = SkillId::kCommonLightningGodBlessing1262,
     .buff = SkillId::kCommonLightningGodBlessing86},
    {.summon = SkillId::kCommon2LightningGodBlessing1178,
     .buff = SkillId::kCommon2LightningGodBlessing65},
});

// The White Angel of each novice root Skill.wz holds the angel summons in
constexpr auto kWhiteAngelSkills = std::to_array<SkillId>({
    SkillId::kNoviceWhiteAngel,
    SkillId::kNoblesseWhiteAngel,
    SkillId::kLegendWhiteAngel,
    SkillId::kEvanJrWhiteAngel,
    SkillId::kMercedesJrWhiteAngel,
    SkillId::kPhantomJrWhiteAngel,
    SkillId::kLuminousJrWhiteAngel,
    SkillId::kHiddenJrWhiteAngel,
    SkillId::kCitizenWhiteAngel,
    SkillId::kDSlayerJrWhiteAngel,
    SkillId::kResHybridJrWhiteAngel,
    SkillId::kHayatoJrWhiteAngel,
    SkillId::kKannaJrWhiteAngel,
    SkillId::kMichael0WhiteAngel,
    SkillId::kKaiserJrWhiteAngel,
    SkillId::kABursterJrWhiteAngel,
    SkillId::kZeroJrWhiteAngel,
    SkillId::kBeastTamerJrWhiteAngel,
});

// Roots with only the White Angel in Skill.wz, no 1085, 1087 or 1090
constexpr auto kWhiteAngelOnlySkills = std::to_array<SkillId>({
    SkillId::kHayatoJrWhiteAngel,
    SkillId::kKannaJrWhiteAngel,
});

// get_equipped_skill_buff 0xC706B0 on get_novice_skill_from_race of a summon
constexpr auto kAngelSummonBuffs = std::to_array<EquipSummonBuff>({
    {.summon = SkillId::kNoviceArchangel1085,
     .buff = SkillId::kNoviceArchangelicBlessing86},
    {.summon = SkillId::kNoviceDarkAngel,
     .buff = SkillId::kNoviceDarkAngelicBlessing},
    {.summon = SkillId::kNoviceArchangel1090,
     .buff = SkillId::kNoviceArchangelicBlessing91},
    {.summon = SkillId::kNoviceWhiteAngel,
     .buff = SkillId::kNoviceWhiteAngelicBlessing},
});

// CSummoned::Update 0xD63A60 runs TryDoingGiveBuff only for assist type 2
constexpr summoned::SummonedType kEquipSummonType{
    .move_ability = summoned::MoveAbility::kWalk,
    .assist_type = summoned::AssistType::kHeal};

// TryDoingGiveBuff 0xD5D050 asks at once, then every x seconds
constexpr std::chrono::milliseconds kEquipSummonFirstBuffDelay{0};

// Its text: indiePad and indieMad for the level's time
bool GiveEquipSummonBuff(user::User& user, summoned::Summoned& summoned,
                         const wz::SkillEntry& skill, const int32_t level,
                         const summoned::SummonedSkillRequest&,
                         const summoned::SummonedClock::time_point now) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (user.dead() || summoned.owner_id() != user.character_id() ||
      !summoned.TryUseSkill(skill.skill_id(), std::chrono::seconds(data.x()),
                            now)) {
    return false;
  }
  const stat::TemporaryStatClock::time_point stat_now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             data.indie_pad(), skill, level, stat_now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMAD,
                             data.indie_mad(), skill, level, stat_now),
  };
  user.buffs().SetTemporaryStat(entries);
  return true;
}

void RegisterEquipSummon(const int32_t summon, const SkillId buff) {
  summoned::RegisterSummonedType(summon, kEquipSummonType);
  summoned::RegisterSummonedFirstSkillDelay(summon, kEquipSummonFirstBuffDelay);
  summoned::RegisterSummonedSkillHandler(summon, SkillIdValue(buff),
                                         &GiveEquipSummonBuff);
}

[[maybe_unused]] const bool kEquipSummonsRegistered = [] {
  for (const EquipSummonBuff& entry : kEquipSummonBuffs) {
    RegisterEquipSummon(SkillIdValue(entry.summon), entry.buff);
  }
  const int32_t white_angel = SkillIdValue(SkillId::kNoviceWhiteAngel);
  for (const SkillId root_angel : kWhiteAngelSkills) {
    const int32_t root_offset = SkillIdValue(root_angel) - white_angel;
    const bool white_only =
        std::ranges::contains(kWhiteAngelOnlySkills, root_angel);
    for (const EquipSummonBuff& angel : kAngelSummonBuffs) {
      if (white_only && angel.summon != SkillId::kNoviceWhiteAngel) {
        continue;
      }
      RegisterEquipSummon(root_offset + SkillIdValue(angel.summon), angel.buff);
    }
  }
  return true;
}();

}  // namespace

}  // namespace lonems::game::skill
