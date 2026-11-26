#include <cstdint>
#include <format>
#include <optional>
#include <string>

#include "game/character/character_data.h"
#include "game/field/party_quest/party_quest.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "user/combat/user_skills.h"
#include "user/user.h"

namespace lonems::game::field {
namespace {

// PQuest.img 1210 needs Soaring, which the client checks for no member
class DragonRiderRules final : public PartyQuestRules {
 public:
  [[nodiscard]] std::optional<std::string> CheckMember(
      const user::User& member) const override {
    const int32_t soaring = skill::GetNoviceSkillAsRace(
        skill::SkillIdValue(skill::SkillId::kNoviceSoaring),
        skill::JobOf(member));
    if (member.skills().GetLearnedSkill(soaring).learned()) {
      return std::nullopt;
    }
    return std::format("{} has not learned Soaring.",
                       member.character_data().character_stat().character_name);
  }
};

}  // namespace

LONEMS_PARTY_QUEST_RULES(DragonRiderRules, "dragon_rider");

}  // namespace lonems::game::field
