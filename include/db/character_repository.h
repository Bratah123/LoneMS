#ifndef LONEMS_DB_CHARACTER_REPOSITORY_H_
#define LONEMS_DB_CHARACTER_REPOSITORY_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "db/character_rows.h"
#include "db/connection.h"

namespace lonems::db {

[[nodiscard]] Result<CharacterLookRows> LoadCharacterLooks(
    Connection& connection, uint32_t account_id, uint8_t world_id);

[[nodiscard]] Result<std::optional<CharacterRows>> LoadCharacter(
    Connection& connection, uint32_t character_id);

[[nodiscard]] Result<uint32_t> CreateCharacter(Connection& connection,
                                               CharacterRows rows);

[[nodiscard]] Result<bool> SaveCharacter(Connection& connection,
                                         const CharacterRows& rows);

// Run inside one Transaction. Saves in id order, a stale one writes nothing
[[nodiscard]] Status SaveCharacters(
    Connection& connection, std::span<const CharacterRows> rows,
    std::vector<const CharacterRows*>* written = nullptr);

void ConfirmCharacterRecordMask(const CharacterRows& rows);

[[nodiscard]] Result<int64_t> AllocateItemSnBlock(Connection& connection);

[[nodiscard]] Result<std::optional<uint32_t>> FindCharacterIdByName(
    Connection& connection, std::string_view name);

[[nodiscard]] Result<std::optional<BlackListTargetRow>> FindBlackListTarget(
    Connection& connection, std::string_view name, uint8_t world_id);

[[nodiscard]] Result<uint32_t> CountCharacters(Connection& connection,
                                               uint32_t account_id,
                                               uint8_t world_id);

// Over every world. 0 when the account has no character
[[nodiscard]] Result<uint8_t> SelectAccountMaxCharacterLevel(
    Connection& connection, uint32_t account_id);

[[nodiscard]] Result<bool> DeleteCharacter(Connection& connection,
                                           uint32_t character_id,
                                           CharacterOwner owner);

[[nodiscard]] Result<bool> DeleteReservedCharacter(Connection& connection,
                                                   uint32_t character_id,
                                                   CharacterOwner owner,
                                                   int64_t reserved_before);

[[nodiscard]] Result<bool> CancelReservedDeleteCharacter(Connection& connection,
                                                         uint32_t character_id,
                                                         CharacterOwner owner);

[[nodiscard]] Result<bool> IsCharacterOwnedBy(Connection& connection,
                                              uint32_t character_id,
                                              CharacterOwner owner);

[[nodiscard]] Result<std::vector<CharacterCardSlot>> LoadCharacterCardDeck(
    Connection& connection, uint32_t account_id, uint8_t world_id);

[[nodiscard]] Result<std::vector<CharacterCardCandidateRow>>
LoadCharacterCardCandidates(Connection& connection, uint32_t account_id,
                            uint8_t world_id);

// Run inside Connection::Transaction, 0 marks an empty slot
[[nodiscard]] Status ReplaceCharacterCardDeck(
    Connection& connection, uint32_t account_id, uint8_t world_id,
    std::span<const uint32_t> character_ids);

}  // namespace lonems::db

#endif  // LONEMS_DB_CHARACTER_REPOSITORY_H_
