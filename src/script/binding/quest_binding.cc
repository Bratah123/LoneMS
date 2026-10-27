#include <algorithm>
#include <cstdint>
#include <string_view>

#include "game/character/character_data.h"
#include "script/binding/binding.h"
#include "script/binding/quest.h"
#include "script/binding/user.h"
#include "user/user.h"
#include "wz/quest_info.h"

namespace lonems::script {

namespace {

using game::character::CharacterData;

const CharacterData& Character(const ScriptArgs& args) {
  return ConversationUser(args.state()).character_data();
}

}  // namespace

QuestState GetQuestState(const CharacterData& character,
                         const uint16_t quest_id) {
  if (std::ranges::contains(character.quest_complete(), quest_id,
                            &game::character::QuestComplete::quest_id)) {
    return QuestState::kCompleted;
  }
  if (std::ranges::contains(character.quest_records(), quest_id,
                            &game::character::QuestRecord::quest_id)) {
    return QuestState::kStarted;
  }
  return QuestState::kNotStarted;
}

LONEMS_SCRIPT_PROPERTY(Quest, id, "number") {
  return args.Return(static_cast<int32_t>(self.quest_id));
}

LONEMS_SCRIPT_PROPERTY(Quest, name, "string") {
  const wz::QuestTemplate* quest = wz::QuestInfo::Get().GetQuest(self.quest_id);
  return args.Return(quest != nullptr ? quest->name() : std::string_view{});
}

LONEMS_SCRIPT_PROPERTY(Quest, state, "number") {
  return args.Return(
      static_cast<int32_t>(GetQuestState(Character(args), self.quest_id)));
}

LONEMS_SCRIPT_PROPERTY(Quest, record, "string") {
  const auto records = Character(args).quest_records();
  const auto found = std::ranges::find(records, self.quest_id,
                                       &game::character::QuestRecord::quest_id);
  return args.Return(found != records.end() ? std::string_view(found->value)
                                            : std::string_view{});
}

LONEMS_SCRIPT_METHOD(Quest, getEx, "(self, key: string) -> string") {
  return args.Return(
      Character(args).GetQuestEx(self.quest_id, args.CheckString(1)));
}

}  // namespace lonems::script
