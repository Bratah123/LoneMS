#include "script/binding/binding.h"
#include "util/log.h"

namespace lonems::script {

LONEMS_SCRIPT_FUNCTION(log, "(message: string) -> ()") {
  util::LogInfo("[Script] {}", args.CheckString(1));
  return ScriptArgs::Return();
}

}  // namespace lonems::script
