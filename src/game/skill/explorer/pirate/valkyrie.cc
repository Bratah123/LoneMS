#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>
#include <utility>

#include "game/field/field.h"
#include "game/skill/explorer/pirate/gunslinger.h"
#include "game/skill/explorer/pirate/pirate.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// Its text: two different crew members
constexpr size_t kAllAboardCrewPerCast = 2;
// The 5210015 SkillValues slot, the SpiritLink bits of crew that blocked
constexpr size_t kBlockedCrewValue = 0;

}  // namespace

// DoActiveSkill_Summon 0x153E1EC removed the old crew, its text picks two
LONEMS_SUMMONED_CAST(SkillId::kValkyrieAllAboard15) {
  for (const SkillId crew : kAllAboardCrew) {
    std::ignore = user.summoned().RemoveSummoned(
        SkillIdValue(crew), summoned::SummonedLeaveType::kDefault);
  }
  std::array<int32_t, kAllAboardCrew.size()> pool{};
  for (size_t i = 0; i < kAllAboardCrew.size(); ++i) {
    pool[i] = SkillIdValue(kAllAboardCrew[i]);
  }
  const field::Field* field = user.field();
  util::Rng* rng = field != nullptr ? field->rng() : nullptr;
  summoned::SummonedCast cast;
  for (size_t picked = 0; picked < kAllAboardCrewPerCast; ++picked) {
    const auto left = static_cast<int32_t>(pool.size() - picked);
    const size_t index =
        picked +
        (rng != nullptr ? static_cast<size_t>(rng->NextInt(0, left - 1)) : 0);
    std::swap(pool[picked], pool[index]);
    cast.skill_ids[cast.count++] = pool[picked];
  }
  return cast;
}

// Runs after the cast made the crew: a fresh crew may block again
LONEMS_SKILL_HANDLER(SkillId::kValkyrieAllAboard15) {
  std::ignore = user.skills().SetSkillValue(skill.skill_id(), kBlockedCrewValue,
                                            int64_t{0});
  RebuildSpiritLink(user);
}

// Its text: a crew member blocks a status once until resummoned
LONEMS_SKILL_EVENT(SkillId::kValkyrieAllAboard15,
                   SkillEvent::kDiseaseIncoming) {
  const int32_t live = GetLiveCrewBits(user);
  const auto blocked = static_cast<int32_t>(
      user.skills().skill_values().Get(skill.skill_id(), kBlockedCrewValue));
  const int32_t ready = live & ~blocked;
  if (ready == 0) {
    return;
  }
  const int32_t blocker = ready & -ready;
  std::ignore = user.skills().SetSkillValue(skill.skill_id(), kBlockedCrewValue,
                                            int64_t{blocked | blocker});
  event.disease_incoming.prevented = true;
  util::LogDebug("[Skill] {} crew bit {} blocked mob skill {} level {}",
                 user.character_id(), blocker,
                 event.disease_incoming.mob_skill_id,
                 event.disease_incoming.mob_skill_level);
}

// 5210016-18 are never learned, so no removal hook of theirs ever runs
LONEMS_SKILL_EVENT(SkillId::kValkyrieAllAboard15, SkillEvent::kFieldTick) {
  const int32_t link = user.buffs().temporary_stats().GetValue(
      CharacterTemporaryStat::kSpiritLink);
  if (link != 0 && link != GetLiveCrewBits(user)) {
    RebuildSpiritLink(user);
  }
}

// Its text: faces 1-6, a 1 grants nothing
LONEMS_SKILL_HANDLER(SkillId::kValkyrieRollOfTheDice) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  CastDice(user, skill, level,
           {.first = RollDiceFace(*field, skill.GetLevelData(level),
                                  DiceCount::kOne, 0)});
}

// Its text: Weapon ATT +indiePad
LONEMS_SKILL_BUFF(SkillId::kValkyrieCrossCutBlast,
                  {CharacterTemporaryStat::kIndiePAD,
                   wz::SkillField::kIndiePad})

// Its summon node has a move action, but the cannon stays where it was placed
LONEMS_SUMMONED_TYPE(SkillId::kValkyrieOctoCannon, summoned::MoveAbility::kStop,
                     summoned::AssistType::kAttack);

}  // namespace lonems::game::skill
