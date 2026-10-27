#ifndef LONEMS_SCRIPT_BINDING_FIELD_H_
#define LONEMS_SCRIPT_BINDING_FIELD_H_

#include <cstdint>
#include <string_view>

#include "script/binding/binding.h"

namespace lonems::script {

struct Field {
  static constexpr std::string_view kScriptClass = "Field";
  static constexpr ScriptObjectTag kScriptTag = ScriptObjectTag::kField;

  int32_t field_id = 0;
};

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_BINDING_FIELD_H_
