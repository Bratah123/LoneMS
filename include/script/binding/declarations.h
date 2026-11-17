#ifndef LONEMS_SCRIPT_BINDING_DECLARATIONS_H_
#define LONEMS_SCRIPT_BINDING_DECLARATIONS_H_

#include <filesystem>
#include <ostream>

#include "script/script_type.h"

namespace lonems::script {

void EmitDeclarations(std::ostream& out);

void EmitScriptGlobals(ScriptType type, std::ostream& out);

void WriteDeclarationFiles(const std::filesystem::path& types_folder);

void EmitEncounterSignals(std::ostream& out);

void WriteEncounterSignals(const std::filesystem::path& generated_folder);

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_BINDING_DECLARATIONS_H_
