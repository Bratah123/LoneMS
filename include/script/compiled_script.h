#ifndef LONEMS_SCRIPT_COMPILED_SCRIPT_H_
#define LONEMS_SCRIPT_COMPILED_SCRIPT_H_

#include <cstdint>
#include <string>

#include "script/script_type.h"

namespace lonems::script {

struct CompiledScript {
  ScriptType type = ScriptType::kNpc;
  std::string name;
  std::string chunk_name;
  std::string path;
  std::string bytecode;
  uint64_t source_hash = 0;
  uint32_t version = 0;
  uint32_t id = 0;

  [[nodiscard]] ScriptKey key() const { return {.type = type, .name = name}; }
};

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_COMPILED_SCRIPT_H_
