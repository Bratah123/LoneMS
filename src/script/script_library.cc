#include "script/script_library.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

#include "script/compiled_script.h"
#include "script/script_compiler.h"
#include "script/script_type.h"

namespace lonems::script {

namespace fs = std::filesystem;

namespace {

struct SourceFile {
  ScriptType type = ScriptType::kNpc;
  std::string name;
  fs::path path;
};

std::optional<std::string> ReadFile(const fs::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    return std::nullopt;
  }
  return std::string(std::istreambuf_iterator<char>(file),
                     std::istreambuf_iterator<char>());
}

bool IsScriptFile(const fs::directory_entry& entry) {
  std::error_code error;
  return entry.is_regular_file(error) &&
         entry.path().extension() == kScriptExtension;
}

void CollectTypeFolder(const fs::path& folder, const ScriptType type,
                       std::vector<SourceFile>& files) {
  std::error_code error;
  for (const fs::directory_entry& entry :
       fs::directory_iterator(folder, error)) {
    if (IsScriptFile(entry)) {
      files.push_back({.type = type,
                       .name = entry.path().stem().generic_string(),
                       .path = entry.path()});
    }
  }
}

void CollectModules(const fs::path& root, std::vector<SourceFile>& files) {
  const fs::path folder = root / kModuleFolder;
  std::error_code error;
  for (const fs::directory_entry& entry :
       fs::recursive_directory_iterator(folder, error)) {
    if (IsScriptFile(entry)) {
      fs::path relative = entry.path().lexically_relative(root);
      relative.replace_extension();
      files.push_back({.type = ScriptType::kNpc,
                       .name = relative.generic_string(),
                       .path = entry.path()});
    }
  }
}

std::string ChunkName(const std::string_view relative_path) {
  std::string chunk_name = "=";
  chunk_name += relative_path;
  return chunk_name;
}

auto ScriptOrder(const CompiledScript& script) {
  return std::tie(script.type, script.name);
}

const CompiledScript* FindPrevious(const std::vector<CompiledScript>& scripts,
                                   const ScriptType type,
                                   const std::string_view name) {
  const auto found =
      std::ranges::find_if(scripts, [&](const CompiledScript& script) {
        return script.type == type && script.name == name;
      });
  return found == scripts.end() ? nullptr : &*found;
}

}  // namespace

const CompiledScript* ScriptSnapshot::Find(const ScriptKey key) const {
  const auto found = std::ranges::lower_bound(
      scripts, std::tie(key.type, key.name), {},
      [](const CompiledScript& script) {
        return std::tuple<ScriptType, std::string_view>(script.type,
                                                        script.name);
      });
  if (found == scripts.end() || found->type != key.type ||
      found->name != key.name) {
    return nullptr;
  }
  return &*found;
}

const CompiledScript* ScriptSnapshot::FindMob(
    const int32_t template_id) const {
  std::array<char, std::numeric_limits<int32_t>::digits10 + 2> name{};
  const std::to_chars_result written =
      std::to_chars(name.data(), name.data() + name.size(), template_id);
  if (written.ec != std::errc{}) {
    return nullptr;
  }
  return Find({.type = ScriptType::kMob,
               .name = std::string_view(name.data(), written.ptr)});
}

const CompiledScript* ScriptSnapshot::FindModule(
    const std::string_view name) const {
  const auto found = std::ranges::lower_bound(
      modules, name, {}, [](const CompiledScript& module) {
        return std::string_view(module.name);
      });
  if (found == modules.end() || found->name != name) {
    return nullptr;
  }
  return &*found;
}

ScriptLibrary::ScriptLibrary(fs::path root) : root_(std::move(root)) {}

ScriptLoadResult ScriptLibrary::Load() {
  ScriptLoadResult result;
  auto next = std::make_shared<ScriptSnapshot>();
  next->version = snapshot_ ? snapshot_->version + 1 : 1;
  static const ScriptSnapshot kEmpty;
  const ScriptSnapshot& previous = snapshot_ ? *snapshot_ : kEmpty;

  std::vector<SourceFile> scripts;
  for (const ScriptType type : kScriptTypes) {
    CollectTypeFolder(root_ / ScriptTypeFolder(type), type, scripts);
  }
  std::vector<SourceFile> modules;
  CollectModules(root_, modules);

  const auto compile_into = [&](const std::vector<SourceFile>& files,
                                const std::vector<CompiledScript>& old,
                                std::vector<CompiledScript>& out,
                                const bool is_module) {
    out.reserve(files.size());
    for (const SourceFile& file : files) {
      const std::string relative =
          file.path.lexically_relative(root_).generic_string();
      const CompiledScript* prior = FindPrevious(old, file.type, file.name);
      const std::optional<std::string> source = ReadFile(file.path);
      if (!source) {
        result.errors.push_back({.path = relative, .message = "unreadable"});
        if (prior != nullptr) {
          out.push_back(*prior);
        }
        continue;
      }
      const uint64_t hash = HashSource(*source);
      if (prior != nullptr && prior->source_hash == hash) {
        out.push_back(*prior);
        continue;
      }
      std::expected<std::string, std::string> bytecode = CompileScript(*source);
      if (!bytecode) {
        result.errors.push_back(
            {.path = relative, .message = std::move(bytecode.error())});
        if (prior != nullptr) {
          out.push_back(*prior);
        }
        continue;
      }
      ++result.compiled;
      out.push_back({.type = is_module ? ScriptType::kNpc : file.type,
                     .name = file.name,
                     .chunk_name = ChunkName(relative),
                     .path = relative,
                     .bytecode = std::move(*bytecode),
                     .source_hash = hash,
                     .version = next->version});
    }
  };
  compile_into(scripts, previous.scripts, next->scripts, false);
  compile_into(modules, previous.modules, next->modules, true);

  std::ranges::sort(next->scripts, {}, ScriptOrder);
  std::ranges::sort(next->modules, {}, &CompiledScript::name);
  next->scripts.shrink_to_fit();
  next->modules.shrink_to_fit();

  snapshot_ = std::move(next);
  result.snapshot = snapshot_;
  return result;
}

fs::path ScriptLibrary::RootFromEnvironment() {
  const char* value = std::getenv("LONEMS_SCRIPT_DIR");
  if (value != nullptr && *value != '\0') {
    return value;
  }
  return LONEMS_SCRIPT_DIR;
}

}  // namespace lonems::script
