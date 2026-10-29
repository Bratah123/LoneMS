#ifndef LONEMS_SCRIPT_BINDING_INSTANCE_H_
#define LONEMS_SCRIPT_BINDING_INSTANCE_H_

#include <cstdint>
#include <string_view>

#include "script/binding/binding.h"

namespace lonems::script {

// The field instance an event hook runs for, resolved again on every call
struct Instance {
  static constexpr std::string_view kScriptClass = "Instance";
  static constexpr ScriptObjectTag kScriptTag = ScriptObjectTag::kInstance;

  uint32_t instance_id = 0;
};

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_BINDING_INSTANCE_H_
