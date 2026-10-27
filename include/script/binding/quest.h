#ifndef LONEMS_SCRIPT_BINDING_QUEST_H_
#define LONEMS_SCRIPT_BINDING_QUEST_H_

#include <cstdint>
#include <string_view>

#include "script/binding/binding.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::script {

struct Quest {
  static constexpr std::string_view kScriptClass = "Quest";
  static constexpr ScriptObjectTag kScriptTag = ScriptObjectTag::kQuest;

  uint16_t quest_id = 0;
};

enum class QuestState : uint8_t {
  kNotStarted = 0,
  kStarted = 1,
  kCompleted = 2,
};

[[nodiscard]] QuestState GetQuestState(
    const game::character::CharacterData& character, uint16_t quest_id);

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_BINDING_QUEST_H_
