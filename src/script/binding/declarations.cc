#include "script/binding/declarations.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "game/constants/boss/boss_constants.h"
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
    "    noEnter: boolean?,\n"
    "    playerSpeaks: boolean?,\n"
    "    flip: boolean?,\n"
    "    boxChat: boolean?,\n"
    "    color: number?,\n"
    "}\n";

constexpr std::string_view kReturnArrow = ") -> ";

struct EncounterSignal {
  std::string_view boss;
  std::string_view name;
  int32_t id = 0;
};

constexpr std::array kEncounterSignals = {
    EncounterSignal{.boss = "arkarium",
                    .name = "summon",
                    .id = game::constants::kArkariumSummonSignal},
    EncounterSignal{.boss = "arkarium",
                    .name = "prisonEnter",
                    .id = game::constants::kArkariumPrisonEnterSignal},
    EncounterSignal{.boss = "arkarium",
                    .name = "prisonExit",
                    .id = game::constants::kArkariumPrisonExitSignal},
    EncounterSignal{.boss = "crimson_queen",
                    .name = "openBox",
                    .id = game::constants::kCrimsonQueenOpenBoxSignal},
    EncounterSignal{.boss = "crimson_queen",
                    .name = "wake",
                    .id = game::constants::kCrimsonQueenWakeSignal},
    EncounterSignal{.boss = "hilla",
                    .name = "back",
                    .id = game::constants::kHillaBackSignal},
    EncounterSignal{.boss = "hilla",
                    .name = "next",
                    .id = game::constants::kHillaNextRoomSignal},
    EncounterSignal{.boss = "horntail",
                    .name = "nextRoom",
                    .id = game::constants::kHorntailNextRoomSignal},
    EncounterSignal{.boss = "horntail",
                    .name = "summon",
                    .id = game::constants::kHorntailSummonSignal},
    EncounterSignal{.boss = "horntail",
                    .name = "summonHead",
                    .id = game::constants::kHorntailSummonHeadSignal},
    EncounterSignal{.boss = "lotus",
                    .name = "cast",
                    .id = game::constants::kLotusCastSignal},
    EncounterSignal{.boss = "lotus",
                    .name = "laser",
                    .id = game::constants::kLotusLaserSignal},
    EncounterSignal{.boss = "lotus",
                    .name = "skip",
                    .id = game::constants::kLotusSkipSignal},
    EncounterSignal{.boss = "papulatus",
                    .name = "summon",
                    .id = game::constants::kPapulatusSummonSignal},
    EncounterSignal{.boss = "pierre",
                    .name = "openBox",
                    .id = game::constants::kPierreOpenBoxSignal},
    EncounterSignal{.boss = "pink_bean",
                    .name = "back",
                    .id = game::constants::kPinkBeanBackSignal},
    EncounterSignal{.boss = "pink_bean",
                    .name = "summon",
                    .id = game::constants::kPinkBeanSummonSignal},
    EncounterSignal{.boss = "ranmaru",
                    .name = "summon",
                    .id = game::constants::kRanmaruSummonSignal},
    EncounterSignal{.boss = "vellum",
                    .name = "summon",
                    .id = game::constants::kVellumSummonSignal},
    EncounterSignal{.boss = "von_bon",
                    .name = "enterRealm",
                    .id = game::constants::kVonBonEnterRealmSignal},
    EncounterSignal{.boss = "von_bon",
                    .name = "summon",
                    .id = game::constants::kVonBonSummonSignal},
    EncounterSignal{.boss = "von_leon",
                    .name = "summon",
                    .id = game::constants::kVonLeonSummonSignal},
    EncounterSignal{.boss = "zakum",
                    .name = "summon",
                    .id = game::constants::kZakumSummonSignal},
};

constexpr std::string_view kEncounterSignalsFile = "encounter_signals.luau";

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

void EmitEncounterSignals(std::ostream& out) {
  out << "--!strict\n"
      << "export type EncounterSignals = { [string]: { [string]: number } "
         "}\n\n"
      << "local signals: EncounterSignals = {\n";
  std::string_view open_boss;
  for (const EncounterSignal& signal : kEncounterSignals) {
    if (signal.boss != open_boss) {
      if (!open_boss.empty()) {
        out << "\t},\n";
      }
      out << '\t' << signal.boss << " = {\n";
      open_boss = signal.boss;
    }
    out << "\t\t" << signal.name << " = " << signal.id << ",\n";
  }
  if (!open_boss.empty()) {
    out << "\t},\n";
  }
  out << "}\n\nreturn signals\n";
}

void WriteEncounterSignals(const std::filesystem::path& generated_folder) {
  std::filesystem::create_directories(generated_folder);
  std::ofstream signals(generated_folder / kEncounterSignalsFile,
                        std::ios::binary);
  EmitEncounterSignals(signals);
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
