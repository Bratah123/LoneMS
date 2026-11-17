#ifndef LONEMS_SCRIPT_PARTY_QUEST_CONFIG_H_
#define LONEMS_SCRIPT_PARTY_QUEST_CONFIG_H_

#include <lua.h>

#include <optional>
#include <string>

#include "game/field/field_instance.h"

namespace lonems::script {

// The event table's partyQuest and stages, or why they are not valid
[[nodiscard]] std::optional<std::string> ReadPartyQuestConfig(
    lua_State* thread, int table,
    const game::field::FieldInstanceConfig& config,
    game::field::PartyQuestDefinition& definition);

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_PARTY_QUEST_CONFIG_H_
