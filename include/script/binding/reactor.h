#ifndef LONEMS_SCRIPT_BINDING_REACTOR_H_
#define LONEMS_SCRIPT_BINDING_REACTOR_H_

#include <cstdint>
#include <string_view>

#include "script/binding/binding.h"

namespace lonems::script {

struct Reactor {
  static constexpr std::string_view kScriptClass = "Reactor";
  static constexpr ScriptObjectTag kScriptTag = ScriptObjectTag::kReactor;

  int32_t template_id = 0;
};

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_BINDING_REACTOR_H_
