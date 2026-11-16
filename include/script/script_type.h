#ifndef LONEMS_SCRIPT_SCRIPT_TYPE_H_
#define LONEMS_SCRIPT_SCRIPT_TYPE_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace lonems::script {

enum class ScriptType : uint8_t {
  kNpc,
  kQuest,
  kPortal,
  kItem,
  kReactor,
  kField,
  kEvent,
  kMob,
};

inline constexpr std::array kScriptTypes = {
    ScriptType::kNpc,   ScriptType::kQuest,   ScriptType::kPortal,
    ScriptType::kItem,  ScriptType::kReactor, ScriptType::kField,
    ScriptType::kEvent, ScriptType::kMob,
};

[[nodiscard]] constexpr std::string_view ScriptTypeFolder(
    const ScriptType type) {
  switch (type) {
    case ScriptType::kNpc:
      return "npc";
    case ScriptType::kQuest:
      return "quest";
    case ScriptType::kPortal:
      return "portal";
    case ScriptType::kItem:
      return "item";
    case ScriptType::kReactor:
      return "reactor";
    case ScriptType::kField:
      return "field";
    case ScriptType::kEvent:
      return "event";
    case ScriptType::kMob:
      return "mob";
  }
  return "";
}

[[nodiscard]] constexpr std::optional<ScriptType> ScriptTypeFromFolder(
    const std::string_view folder) {
  for (const ScriptType type : kScriptTypes) {
    if (ScriptTypeFolder(type) == folder) {
      return type;
    }
  }
  return std::nullopt;
}

struct ScriptKey {
  ScriptType type = ScriptType::kNpc;
  std::string_view name;

  friend constexpr bool operator==(const ScriptKey&,
                                   const ScriptKey&) = default;
};

inline constexpr std::string_view kModuleFolder = "lib";
inline constexpr std::string_view kScriptExtension = ".luau";

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_SCRIPT_TYPE_H_
