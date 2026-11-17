#ifndef LONEMS_SCRIPT_BINDING_PARTY_QUEST_H_
#define LONEMS_SCRIPT_BINDING_PARTY_QUEST_H_

#include <cstdint>
#include <string_view>

#include "script/binding/binding.h"

namespace lonems::script {

// The party quest run of the script user's field, resolved again on every call
struct PartyQuest {
  static constexpr std::string_view kScriptClass = "PartyQuest";
  static constexpr ScriptObjectTag kScriptTag = ScriptObjectTag::kPartyQuest;

  uint32_t instance_id = 0;
};

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_BINDING_PARTY_QUEST_H_
