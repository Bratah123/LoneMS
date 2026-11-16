#include "script/binding/declarations.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "game/shop/shop.h"
#include "script/binding/binding.h"
#include "script/script_type.h"

namespace lonems::script {

namespace {

struct ScriptGlobal {
  ScriptType type;
  std::string_view name;
  std::string_view class_name;
};

constexpr std::array kScriptGlobals = {
    ScriptGlobal{.type = ScriptType::kNpc, .name = "npc", .class_name = "Npc"},
    ScriptGlobal{
        .type = ScriptType::kNpc, .name = "user", .class_name = "User"},
    ScriptGlobal{
        .type = ScriptType::kQuest, .name = "npc", .class_name = "Npc"},
    ScriptGlobal{
        .type = ScriptType::kQuest, .name = "user", .class_name = "User"},
    ScriptGlobal{
        .type = ScriptType::kQuest, .name = "quest", .class_name = "Quest"},
    ScriptGlobal{
        .type = ScriptType::kPortal, .name = "user", .class_name = "User"},
    ScriptGlobal{
        .type = ScriptType::kPortal, .name = "portal", .class_name = "Portal"},
    ScriptGlobal{.type = ScriptType::kItem, .name = "npc", .class_name = "Npc"},
    ScriptGlobal{
        .type = ScriptType::kItem, .name = "user", .class_name = "User"},
    ScriptGlobal{
        .type = ScriptType::kItem, .name = "item", .class_name = "Item"},
    ScriptGlobal{
        .type = ScriptType::kReactor, .name = "user", .class_name = "User"},
    ScriptGlobal{.type = ScriptType::kReactor,
                 .name = "reactor",
                 .class_name = "Reactor"},
    ScriptGlobal{
        .type = ScriptType::kField, .name = "user", .class_name = "User"},
    ScriptGlobal{
        .type = ScriptType::kField, .name = "field", .class_name = "Field"},
    ScriptGlobal{
        .type = ScriptType::kMob, .name = "user", .class_name = "User"},
    ScriptGlobal{
        .type = ScriptType::kMob, .name = "field", .class_name = "Field"},
};

constexpr std::string_view kDialogOptionsType =
    "type DialogOptions = {\n"
    "    noEsc: boolean?,\n"
    "    playerSpeaks: boolean?,\n"
    "    flip: boolean?,\n"
    "    boxChat: boolean?,\n"
    "    color: number?,\n"
    "}\n";

constexpr std::string_view kReturnArrow = ") -> ";

std::string DeclarationSignature(const std::string_view signature) {
  const size_t arrow = signature.rfind(kReturnArrow);
  if (arrow == std::string_view::npos) {
    throw std::invalid_argument("script signature has no return type: " +
                                std::string(signature));
  }
  std::string declaration(signature.substr(0, arrow + 1));
  declaration += ": ";
  declaration += signature.substr(arrow + kReturnArrow.size());
  return declaration;
}

std::vector<ScriptMember> SortedMembers(std::vector<ScriptMember> members) {
  std::ranges::sort(members, {}, &ScriptMember::name);
  return members;
}

}  // namespace

void EmitDeclarations(std::ostream& out) {
  out << kDialogOptionsType;
  out << "\n-- Shop file [[tab]] names (data/shop), from "
         "game::shop::kShopTabNames\n"
      << "type ShopTabName =";
  for (const game::shop::ShopTabName& tab : game::shop::kShopTabNames) {
    out << (&tab == game::shop::kShopTabNames.data() ? " " : " | ") << '"'
        << tab.name << '"';
  }
  out << '\n';
  std::vector<const ScriptClass*> classes(ScriptClasses().begin(),
                                          ScriptClasses().end());
  std::ranges::sort(classes, {}, &ScriptClass::name);
  for (const ScriptClass* script_class : classes) {
    out << "\ndeclare class " << script_class->name << '\n';
    for (const ScriptMember& property :
         SortedMembers(script_class->properties)) {
      out << "    " << property.name << ": " << property.signature << '\n';
    }
    for (const ScriptMember& method : SortedMembers(script_class->methods)) {
      out << "    function " << method.name
          << DeclarationSignature(method.signature) << '\n';
    }
    out << "end\n";
  }
  const std::vector<ScriptMember> functions =
      SortedMembers(ScriptGlobalFunctions());
  if (!functions.empty()) {
    out << '\n';
  }
  for (const ScriptMember& function : functions) {
    out << "declare function " << function.name
        << DeclarationSignature(function.signature) << '\n';
  }
}

void EmitScriptGlobals(const ScriptType type, std::ostream& out) {
  for (const ScriptGlobal& global : kScriptGlobals) {
    if (global.type == type) {
      out << "declare " << global.name << ": " << global.class_name << '\n';
    }
  }
}

void WriteDeclarationFiles(const std::filesystem::path& types_folder) {
  std::filesystem::create_directories(types_folder);
  std::ofstream declarations(types_folder / "lonems.d.luau", std::ios::binary);
  EmitDeclarations(declarations);
  for (const ScriptType type : kScriptTypes) {
    std::ofstream globals(
        types_folder / (std::string(ScriptTypeFolder(type)) + ".d.luau"),
        std::ios::binary);
    EmitScriptGlobals(type, globals);
  }
}

}  // namespace lonems::script
