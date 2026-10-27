#include <cstddef>
#include <string_view>

#include "script/binding/binding.h"
#include "util/log.h"

namespace lonems::script {

namespace {

constexpr size_t kMaxLogLength = 1024;

}  // namespace

LONEMS_SCRIPT_FUNCTION(log, "(message: string) -> ()") {
  const std::string_view message = args.CheckString(1);
  util::LogInfo("[Script] {}", message.substr(0, kMaxLogLength));
  return ScriptArgs::Return();
}

}  // namespace lonems::script
