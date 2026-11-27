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
  uint32_t object_id = 0;
  // Where the reactor stood when it was destroyed, where its drops land
  int16_t x = 0;
  int16_t y = 0;
  int32_t field_id = 0;
};

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_BINDING_REACTOR_H_
