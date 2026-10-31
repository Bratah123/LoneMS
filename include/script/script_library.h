#ifndef LONEMS_SCRIPT_SCRIPT_LIBRARY_H_
#define LONEMS_SCRIPT_SCRIPT_LIBRARY_H_

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "script/compiled_script.h"
#include "script/script_type.h"

namespace lonems::script {

struct ScriptSnapshot {
  struct IndexSlot {
    uint64_t hash = 0;
    uint32_t index = 0;
    uint32_t occupied = 0;
  };

  uint32_t version = 0;
  std::vector<CompiledScript> scripts;
  std::vector<CompiledScript> modules;
  std::vector<IndexSlot> script_index;

  [[nodiscard]] const CompiledScript* Find(ScriptKey key) const;
  [[nodiscard]] const CompiledScript* FindModule(std::string_view name) const;
};

struct ScriptLoadError {
  std::string path;
  std::string message;
};

struct ScriptLoadResult {
  std::shared_ptr<const ScriptSnapshot> snapshot;
  std::vector<ScriptLoadError> errors;
  size_t compiled = 0;
};

class ScriptLibrary {
 public:
  explicit ScriptLibrary(std::filesystem::path root);

  ScriptLoadResult Load();

  [[nodiscard]] const std::filesystem::path& root() const { return root_; }
  [[nodiscard]] std::shared_ptr<const ScriptSnapshot> snapshot() const {
    return snapshot_;
  }

  [[nodiscard]] static std::filesystem::path RootFromEnvironment();

 private:
  std::filesystem::path root_;
  std::shared_ptr<const ScriptSnapshot> snapshot_;
};

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_SCRIPT_LIBRARY_H_
