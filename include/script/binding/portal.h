#ifndef LONEMS_SCRIPT_BINDING_PORTAL_H_
#define LONEMS_SCRIPT_BINDING_PORTAL_H_

#include <cstdint>
#include <string_view>

#include "script/binding/binding.h"

namespace lonems::wz {
struct Portal;
}  // namespace lonems::wz

namespace lonems::script {

struct Portal {
  static constexpr std::string_view kScriptClass = "Portal";
  static constexpr ScriptObjectTag kScriptTag = ScriptObjectTag::kPortal;

  const wz::Portal* portal = nullptr;
  int32_t field_id = 0;
};

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_BINDING_PORTAL_H_
