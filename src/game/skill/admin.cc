#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

LONEMS_SKILL_BUFF(SkillId::kSuperGmBless,
                  {stat::CharacterTemporaryStat::kPAD, wz::SkillField::kPad},
                  {stat::CharacterTemporaryStat::kMAD, wz::SkillField::kMad},
                  {stat::CharacterTemporaryStat::kPDD, wz::SkillField::kPdd},
                  {stat::CharacterTemporaryStat::kMDD, wz::SkillField::kMdd},
                  {stat::CharacterTemporaryStat::kACC, wz::SkillField::kAcc},
                  {stat::CharacterTemporaryStat::kEVA, wz::SkillField::kEva})

LONEMS_SKILL_BUFF(SkillId::kSuperGmHyperBody,
                  {stat::CharacterTemporaryStat::kMaxHP, wz::SkillField::kX},
                  {stat::CharacterTemporaryStat::kMaxMP, wz::SkillField::kY})

}  // namespace lonems::game::skill
