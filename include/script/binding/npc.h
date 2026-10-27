#ifndef LONEMS_SCRIPT_BINDING_NPC_H_
#define LONEMS_SCRIPT_BINDING_NPC_H_

#include <string_view>

#include "script/binding/binding.h"
#include "script/script_message.h"

namespace lonems::script {

struct Npc {
  static constexpr std::string_view kScriptClass = "Npc";
  static constexpr ScriptObjectTag kScriptTag = ScriptObjectTag::kNpc;

  ScriptSpeaker speaker;
};

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_BINDING_NPC_H_
