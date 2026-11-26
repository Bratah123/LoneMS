#include "db/character_repository.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <mutex>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "db/cash_shop_repository.h"
#include "db/connection.h"
#include "db/linked_skill_repository.h"
#include "db/pending_money_repository.h"
#include "db/star_planet_repository.h"
#include "db/statements.h"
#include "db/trunk_repository.h"
#include "game/character/character_records.h"
#include "user/key_mapped/key_mapped_data.h"
#include "util/time.h"

namespace lonems::db {

namespace {

// Not a server code. Fails the transaction, so neither owner is half written
constexpr uint32_t kErrorStaleTrunk = 101;
constexpr size_t kMaxCachedPopulatedMasks = 65536;
constexpr size_t kStackOwnedBatchSize = 32;
constexpr size_t kMaxStackOwnedRecordBytes = 128;

enum class ChildTable : size_t {
  kItems,
  kSkillRecords,
  kQuestRecords,
  kQuestRecordsEx,
#define LONEMS_RECORD_ENUM(Type, ...) kRecord_##Type,
  LONEMS_CHARACTER_RECORD_TABLES(LONEMS_RECORD_ENUM)
#undef LONEMS_RECORD_ENUM
#define LONEMS_KEY_MAPPED_ENUM(Type, ...) kKeyMapped_##Type,
      LONEMS_KEY_MAPPED_TABLES(LONEMS_KEY_MAPPED_ENUM)
#undef LONEMS_KEY_MAPPED_ENUM
          kCount
};

static_assert(std::to_underlying(ChildTable::kCount) <= 64);

constexpr uint64_t TableBit(const ChildTable table) noexcept {
  return uint64_t{1} << std::to_underlying(table);
}

uint64_t ComputePopulatedMask(const CharacterRows& rows) noexcept {
  uint64_t mask = 0;
  if (!rows.items.empty()) {
    mask |= TableBit(ChildTable::kItems);
  }
  if (!rows.skill_records.empty()) {
    mask |= TableBit(ChildTable::kSkillRecords);
  }
  if (!rows.quest_records.empty()) {
    mask |= TableBit(ChildTable::kQuestRecords);
  }
  if (!rows.quest_records_ex.empty()) {
    mask |= TableBit(ChildTable::kQuestRecordsEx);
  }
#define LONEMS_MASK_RECORDS(Type, member, ...)    \
  if (!rows.records.member.empty()) {             \
    mask |= TableBit(ChildTable::kRecord_##Type); \
  }
  LONEMS_CHARACTER_RECORD_TABLES(LONEMS_MASK_RECORDS)
#undef LONEMS_MASK_RECORDS
#define LONEMS_MASK_KEY_MAPPED(Type, member, ...)    \
  if (!rows.key_mapped.member.empty()) {             \
    mask |= TableBit(ChildTable::kKeyMapped_##Type); \
  }
  LONEMS_KEY_MAPPED_TABLES(LONEMS_MASK_KEY_MAPPED)
#undef LONEMS_MASK_KEY_MAPPED
  return mask;
}

struct PopulatedMaskEntry {
  uint64_t confirmed_seq = 0;
  uint64_t max_started_seq = 0;
  uint64_t mask = ~uint64_t{0};
};

std::mutex g_populated_masks_mutex;
std::unordered_map<uint32_t, PopulatedMaskEntry> g_populated_masks;

void SetLoadedPopulatedMask(const uint32_t character_id,
                            const uint64_t save_seq, const uint64_t mask) {
  const std::scoped_lock lock(g_populated_masks_mutex);
  if (const auto found = g_populated_masks.find(character_id);
      found != g_populated_masks.end()) {
    if (save_seq < found->second.max_started_seq) {
      found->second.mask |= mask;
    } else {
      found->second = {
          .confirmed_seq = save_seq, .max_started_seq = save_seq, .mask = mask};
    }
    return;
  }
  if (g_populated_masks.size() >= kMaxCachedPopulatedMasks) {
    g_populated_masks.clear();
  }
  g_populated_masks.emplace(character_id,
                            PopulatedMaskEntry{.confirmed_seq = save_seq,
                                               .max_started_seq = save_seq,
                                               .mask = mask});
}

uint64_t TakeSaveDeleteMask(const uint32_t character_id,
                            const uint64_t save_seq, const uint64_t new_mask) {
  const std::scoped_lock lock(g_populated_masks_mutex);
  const auto found = g_populated_masks.find(character_id);
  if (found == g_populated_masks.end()) {
    if (g_populated_masks.size() < kMaxCachedPopulatedMasks) {
      g_populated_masks.emplace(character_id,
                                PopulatedMaskEntry{.confirmed_seq = 0,
                                                   .max_started_seq = save_seq,
                                                   .mask = ~uint64_t{0}});
    }
    return ~uint64_t{0};
  }
  found->second.max_started_seq =
      std::max(found->second.max_started_seq, save_seq);
  const uint64_t delete_mask = found->second.mask | new_mask;
  found->second.mask = delete_mask;
  return delete_mask;
}

void ErasePopulatedMask(const uint32_t character_id) {
  const std::scoped_lock lock(g_populated_masks_mutex);
  g_populated_masks.erase(character_id);
}

template <typename Row>
Status InsertRows(Connection& connection, const StatementId id,
                  const std::vector<Row>& rows) {
  return connection.statement(id).ExecuteRows(std::span<const Row>(rows));
}

// A record with its owner in front, so ExecuteRows can bind it as one row
template <typename Record>
struct OwnedRecord {
  uint32_t character_id = 0;
  Record record;

  [[nodiscard]] auto Columns() const {
    return std::tuple_cat(std::tie(character_id), record.Columns());
  }
};

template <typename Record>
Status InsertRecords(Connection& connection, const StatementId id,
                     const uint32_t character_id,
                     const std::vector<Record>& records) {
  if (records.empty()) {
    return {};
  }
  Statement& statement = connection.statement(id);
  if (records.size() == 1 || !statement.bulk_supported()) {
    for (const Record& record : records) {
      if (auto status = statement.ExecuteTuple(
              std::tuple_cat(std::tie(character_id), record.Columns()));
          !status) {
        return status;
      }
    }
    return {};
  }
  if constexpr (sizeof(OwnedRecord<Record>) <= kMaxStackOwnedRecordBytes) {
    if (records.size() <= kStackOwnedBatchSize) {
      std::array<OwnedRecord<Record>, kStackOwnedBatchSize> batch{};
      for (size_t i = 0; i < records.size(); ++i) {
        batch[i] = {.character_id = character_id, .record = records[i]};
      }
      return statement.ExecuteRows(
          std::span<const OwnedRecord<Record>>(batch.data(), records.size()));
    }
  }
  const size_t chunk_size = std::min(records.size(), kMaxBulkRows);
  std::vector<OwnedRecord<Record>> owned;
  owned.reserve(chunk_size);
  for (size_t first = 0; first < records.size(); first += chunk_size) {
    const size_t count = std::min(chunk_size, records.size() - first);
    owned.clear();
    for (size_t i = 0; i < count; ++i) {
      owned.push_back(
          {.character_id = character_id, .record = records[first + i]});
    }
    if (auto status =
            statement.ExecuteRows(std::span<const OwnedRecord<Record>>(owned));
        !status) {
      return status;
    }
  }
  return {};
}

Status ReplaceCharacterRecords(Connection& connection,
                               const CharacterRows& rows,
                               const uint64_t delete_mask) {
  const uint32_t id = rows.character.id;
  if (auto status =
          connection.statement(StatementId::kDeleteCharacterDataEx).Execute(id);
      !status) {
    return status;
  }
  if (auto status =
          connection.statement(StatementId::kInsertCharacterDataEx)
              .ExecuteTuple(std::tuple_cat(std::tie(id), rows.ex.Columns()));
      !status) {
    return status;
  }
#define LONEMS_REPLACE_RECORDS(Type, member, ...)                              \
  if ((delete_mask & TableBit(ChildTable::kRecord_##Type)) != 0) {             \
    if (auto status =                                                          \
            connection.statement(StatementId::kDelete##Type##Records)          \
                .Execute(id);                                                  \
        !status) {                                                             \
      return status;                                                           \
    }                                                                          \
  }                                                                            \
  if (!rows.records.member.empty()) {                                          \
    if (auto status =                                                          \
            InsertRecords(connection, StatementId::kInsert##Type##Records, id, \
                          rows.records.member);                                \
        !status) {                                                             \
      return status;                                                           \
    }                                                                          \
  }
  LONEMS_CHARACTER_RECORD_TABLES(LONEMS_REPLACE_RECORDS)
#undef LONEMS_REPLACE_RECORDS
#define LONEMS_REPLACE_KEY_MAPPED(Type, member, ...)                           \
  if ((delete_mask & TableBit(ChildTable::kKeyMapped_##Type)) != 0) {          \
    if (auto status =                                                          \
            connection.statement(StatementId::kDelete##Type##Records)          \
                .Execute(id);                                                  \
        !status) {                                                             \
      return status;                                                           \
    }                                                                          \
  }                                                                            \
  if (!rows.key_mapped.member.empty()) {                                       \
    if (auto status =                                                          \
            InsertRecords(connection, StatementId::kInsert##Type##Records, id, \
                          rows.key_mapped.member);                             \
        !status) {                                                             \
      return status;                                                           \
    }                                                                          \
  }
  LONEMS_KEY_MAPPED_TABLES(LONEMS_REPLACE_KEY_MAPPED)
#undef LONEMS_REPLACE_KEY_MAPPED
  return {};
}

Status LoadCharacterRecords(Connection& connection, const uint32_t character_id,
                            CharacterRows& rows) {
  {
    auto ex = connection.statement(StatementId::kSelectCharacterDataEx)
                  .Query(character_id);
    if (!ex) {
      return std::unexpected(std::move(ex.error()));
    }
    if (auto found = ex->NextRow(rows.ex); !found) {
      return std::unexpected(std::move(found.error()));
    }
  }
#define LONEMS_LOAD_RECORDS(Type, member, ...)                          \
  {                                                                     \
    auto loaded = QueryRows<game::character::Type>(                     \
        connection, StatementId::kSelect##Type##Records, character_id); \
    if (!loaded) {                                                      \
      return std::unexpected(std::move(loaded.error()));                \
    }                                                                   \
    rows.records.member = std::move(*loaded);                           \
  }
  LONEMS_CHARACTER_RECORD_TABLES(LONEMS_LOAD_RECORDS)
#undef LONEMS_LOAD_RECORDS
#define LONEMS_LOAD_KEY_MAPPED(Type, member, ...)                       \
  {                                                                     \
    auto loaded = QueryRows<user::Type>(                                \
        connection, StatementId::kSelect##Type##Records, character_id); \
    if (!loaded) {                                                      \
      return std::unexpected(std::move(loaded.error()));                \
    }                                                                   \
    rows.key_mapped.member = std::move(*loaded);                        \
  }
  LONEMS_KEY_MAPPED_TABLES(LONEMS_LOAD_KEY_MAPPED)
#undef LONEMS_LOAD_KEY_MAPPED
  return {};
}

Status ReplaceChildRows(Connection& connection, const CharacterRows& rows,
                        const uint64_t delete_mask) {
  const uint32_t id = rows.character.id;
  if ((delete_mask & TableBit(ChildTable::kItems)) != 0) {
    if (auto status = connection.statement(StatementId::kDeleteItemsByCharacter)
                          .Execute(id);
        !status) {
      return status;
    }
  }
  if ((delete_mask & TableBit(ChildTable::kSkillRecords)) != 0) {
    if (auto status =
            connection.statement(StatementId::kDeleteSkillRecordsByCharacter)
                .Execute(id);
        !status) {
      return status;
    }
  }
  if ((delete_mask & TableBit(ChildTable::kQuestRecords)) != 0) {
    if (auto status =
            connection.statement(StatementId::kDeleteQuestRecordsByCharacter)
                .Execute(id);
        !status) {
      return status;
    }
  }
  if ((delete_mask & TableBit(ChildTable::kQuestRecordsEx)) != 0) {
    if (auto status =
            connection.statement(StatementId::kDeleteQuestRecordsExByCharacter)
                .Execute(id);
        !status) {
      return status;
    }
  }
  if (!rows.items.empty()) {
    if (auto status =
            InsertRows(connection, StatementId::kInsertItem, rows.items);
        !status) {
      return status;
    }
  }
  if (!rows.skill_records.empty()) {
    if (auto status = InsertRows(connection, StatementId::kInsertSkillRecord,
                                 rows.skill_records);
        !status) {
      return status;
    }
  }
  if (!rows.quest_records.empty()) {
    if (auto status = InsertRows(connection, StatementId::kInsertQuestRecord,
                                 rows.quest_records);
        !status) {
      return status;
    }
  }
  if (!rows.quest_records_ex.empty()) {
    if (auto status = InsertRows(connection, StatementId::kInsertQuestRecordEx,
                                 rows.quest_records_ex);
        !status) {
      return status;
    }
  }
  return ReplaceCharacterRecords(connection, rows, delete_mask);
}

void SetOwner(CharacterRows& rows, const uint32_t character_id) {
  rows.character.id = character_id;
  for (Item& item : rows.items) {
    item.character_id = character_id;
  }
  for (SkillRecord& skill : rows.skill_records) {
    skill.character_id = character_id;
  }
  for (QuestRecord& quest : rows.quest_records) {
    quest.character_id = character_id;
  }
  for (QuestRecordEx& quest : rows.quest_records_ex) {
    quest.character_id = character_id;
  }
}

}  // namespace

Result<CharacterLookRows> LoadCharacterLooks(Connection& connection,
                                             const uint32_t account_id,
                                             const uint8_t world_id) {
  CharacterLookRows looks;
  auto characters = QueryRows<Character>(
      connection, StatementId::kSelectCharactersByAccountWorld, account_id,
      world_id);
  if (!characters) {
    return std::unexpected(std::move(characters.error()));
  }
  looks.characters = std::move(*characters);
  auto items =
      QueryRows<Item>(connection, StatementId::kSelectLookItemsByAccountWorld,
                      account_id, world_id);
  if (!items) {
    return std::unexpected(std::move(items.error()));
  }
  looks.items = std::move(*items);
  auto quests = QueryRows<QuestRecordEx>(
      connection, StatementId::kSelectQuestRecordsExByAccountWorld, account_id,
      world_id);
  if (!quests) {
    return std::unexpected(std::move(quests.error()));
  }
  looks.quest_records_ex = std::move(*quests);
  auto deck = LoadCharacterCardDeck(connection, account_id, world_id);
  if (!deck) {
    return std::unexpected(std::move(deck.error()));
  }
  looks.character_card_deck = std::move(*deck);
  return looks;
}

Result<std::optional<CharacterRows>> LoadCharacter(
    Connection& connection, const uint32_t character_id) {
  auto characters = QueryRows<Character>(
      connection, StatementId::kSelectCharacterById, character_id);
  if (!characters) {
    return std::unexpected(std::move(characters.error()));
  }
  if (characters->empty()) {
    return std::nullopt;
  }
  CharacterRows rows;
  rows.character = characters->front();
  auto items = QueryRows<Item>(connection, StatementId::kSelectItemsByCharacter,
                               character_id);
  if (!items) {
    return std::unexpected(std::move(items.error()));
  }
  rows.items = std::move(*items);
  auto skills = QueryRows<SkillRecord>(
      connection, StatementId::kSelectSkillRecordsByCharacter, character_id);
  if (!skills) {
    return std::unexpected(std::move(skills.error()));
  }
  rows.skill_records = std::move(*skills);
  auto quests = QueryRows<QuestRecord>(
      connection, StatementId::kSelectQuestRecordsByCharacter, character_id);
  if (!quests) {
    return std::unexpected(std::move(quests.error()));
  }
  rows.quest_records = std::move(*quests);
  auto quests_ex = QueryRows<QuestRecordEx>(
      connection, StatementId::kSelectQuestRecordsExByCharacter, character_id);
  if (!quests_ex) {
    return std::unexpected(std::move(quests_ex.error()));
  }
  rows.quest_records_ex = std::move(*quests_ex);
  if (auto status = LoadCharacterRecords(connection, character_id, rows);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  auto deck = LoadCharacterCardDeck(connection, rows.character.account_id,
                                    rows.character.world_id);
  if (!deck) {
    return std::unexpected(std::move(deck.error()));
  }
  rows.character_card_deck = std::move(*deck);
  auto account_characters =
      LoadAccountCharacters(connection, rows.character.account_id,
                            rows.character.world_id, character_id);
  if (!account_characters) {
    return std::unexpected(std::move(account_characters.error()));
  }
  rows.account_characters = std::move(*account_characters);
  auto linked_skills = LoadLinkedSkillsForTarget(connection, character_id);
  if (!linked_skills) {
    return std::unexpected(std::move(linked_skills.error()));
  }
  rows.linked_skills = std::move(*linked_skills);
  SetLoadedPopulatedMask(character_id, rows.character.save_seq,
                         ComputePopulatedMask(rows));
  return rows;
}

// Run inside Connection::Transaction with any other rows of the same change
Result<uint32_t> CreateCharacter(Connection& connection, CharacterRows rows) {
  Statement& insert = connection.statement(StatementId::kInsertCharacter);
  if (auto status = insert.ExecuteTuple(rows.character.InsertParams());
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  const auto character_id = static_cast<uint32_t>(insert.insert_id());
  SetOwner(rows, character_id);
  if (auto status = ReplaceChildRows(connection, rows, 0); !status) {
    return std::unexpected(std::move(status.error()));
  }
  SetLoadedPopulatedMask(character_id, rows.character.save_seq,
                         ComputePopulatedMask(rows));
  return character_id;
}

// A save older than the stored save_seq matches no row and writes nothing
Result<bool> SaveCharacter(Connection& connection, const CharacterRows& rows) {
  Statement& update = connection.statement(StatementId::kUpdateCharacter);
  if (auto status = update.ExecuteTuple(rows.character.UpdateParams());
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  if (update.affected_rows() == 0) {
    return false;
  }
  if (!rows.cash_charges.empty() || rows.rename) {
    if (auto status = ApplyCashChargesInTransaction(
            connection, rows.character.account_id, rows.cash_charges,
            util::NowUnixMillis());
        !status) {
      return std::unexpected(std::move(status.error()));
    }
  }
  for (const AccountService& service : rows.account_services) {
    if (auto status = connection.statement(StatementId::kUpsertAccountService)
                          .Execute(rows.character.account_id, service.scope,
                                   service.key, service.expires_at);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
  }
  if (rows.account_star_planet) {
    if (auto status = UpsertAccountStarPlanet(
            connection, rows.character.account_id, rows.character.world_id,
            *rows.account_star_planet);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
  }
  if (rows.rename) {
    const auto& charge = rows.rename->charge;
    Statement& rename =
        connection.statement(StatementId::kRenameDonorCharacter);
    auto renamed =
        rename.Execute(rows.rename->name, rows.character.id, charge.account_id,
                       charge.world_id, -charge.amount);
    if (!renamed && !renamed.error().IsDuplicateKey()) {
      return std::unexpected(std::move(renamed.error()));
    }
    if (renamed && rename.affected_rows() == 1) {
      if (auto paid = ApplyCashChargesInTransaction(
              connection, charge.account_id, std::span(&charge, 1),
              util::NowUnixMillis());
          !paid) {
        return std::unexpected(std::move(paid.error()));
      }
    }
  }
  // A Get moves a serial out of the trunk, so its row must go first
  if (rows.trunk) {
    auto updated = UpdateTrunk(connection, *rows.trunk);
    if (!updated) {
      return std::unexpected(std::move(updated.error()));
    }
    if (!*updated) {
      return std::unexpected(DbError{.code = kErrorStaleTrunk,
                                     .message = "the trunk row is newer"});
    }
    if (auto status = DeleteTrunkItems(connection, *rows.trunk); !status) {
      return std::unexpected(std::move(status.error()));
    }
  }
  const uint64_t delete_mask = TakeSaveDeleteMask(
      rows.character.id, rows.character.save_seq, ComputePopulatedMask(rows));
  if (auto status = ReplaceChildRows(connection, rows, delete_mask); !status) {
    return std::unexpected(std::move(status.error()));
  }
  // A Put moves a serial into the trunk, so the character's row is gone by now
  if (rows.trunk) {
    if (auto status = InsertTrunkItems(connection, *rows.trunk); !status) {
      return std::unexpected(std::move(status.error()));
    }
  }
  for (const uint64_t request_id : rows.claimed_pending_money) {
    if (auto status =
            DeletePendingMoney(connection, rows.character.id, request_id);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
  }
  return true;
}

Status SaveCharacters(Connection& connection,
                      const std::span<const CharacterRows> rows,
                      std::vector<const CharacterRows*>* const written) {
  if (written != nullptr) {
    written->clear();
  }
  std::vector<const CharacterRows*> ordered;
  ordered.reserve(rows.size());
  for (const CharacterRows& row : rows) {
    ordered.push_back(&row);
  }
  std::ranges::sort(ordered, {},
                    [](const CharacterRows* row) { return row->character.id; });
  for (const CharacterRows* row : ordered) {
    auto saved = SaveCharacter(connection, *row);
    if (!saved) {
      return std::unexpected(std::move(saved.error()));
    }
    if (*saved && written != nullptr) {
      written->push_back(row);
    }
  }
  return {};
}

void ConfirmCharacterRecordMask(const CharacterRows& rows) {
  const uint64_t mask = ComputePopulatedMask(rows);
  const std::scoped_lock lock(g_populated_masks_mutex);
  const auto found = g_populated_masks.find(rows.character.id);
  if (found != g_populated_masks.end() &&
      rows.character.save_seq >= found->second.max_started_seq &&
      rows.character.save_seq >= found->second.confirmed_seq) {
    found->second.confirmed_seq = rows.character.save_seq;
    found->second.mask = mask;
  }
}

Result<int64_t> AllocateItemSnBlock(Connection& connection) {
  return QueryScalar<int64_t>(connection, StatementId::kSelectNextItemSnBlock)
      .transform(
          [](const std::optional<int64_t> first) { return first.value_or(0); });
}

Result<std::optional<uint32_t>> FindCharacterIdByName(
    Connection& connection, const std::string_view name) {
  return QueryScalar<uint32_t>(connection,
                               StatementId::kSelectCharacterIdByName, name);
}

Result<std::optional<BlackListTargetRow>> FindBlackListTarget(
    Connection& connection, const std::string_view name,
    const uint8_t world_id) {
  return QueryOne<BlackListTargetRow>(
      connection, StatementId::kSelectBlackListTarget, name, world_id);
}

Result<uint32_t> CountCharacters(Connection& connection,
                                 const uint32_t account_id,
                                 const uint8_t world_id) {
  return QueryScalar<int64_t>(connection,
                              StatementId::kCountCharactersByAccountWorld,
                              account_id, world_id)
      .transform([](const std::optional<int64_t> count) {
        return static_cast<uint32_t>(count.value_or(0));
      });
}

Result<uint8_t> SelectAccountMaxCharacterLevel(Connection& connection,
                                               const uint32_t account_id) {
  return QueryScalar<int64_t>(connection,
                              StatementId::kSelectAccountMaxCharacterLevel,
                              account_id)
      .transform([](const std::optional<int64_t> level) {
        return static_cast<uint8_t>(level.value_or(0));
      });
}

Result<bool> DeleteCharacter(Connection& connection, uint32_t character_id,
                             CharacterOwner owner) {
  Statement& remove = connection.statement(StatementId::kDeleteCharacter);
  if (auto status =
          remove.Execute(character_id, owner.account_id, owner.world_id);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  if (remove.affected_rows() != 0) {
    ErasePopulatedMask(character_id);
    return true;
  }
  return false;
}

Result<bool> DeleteReservedCharacter(Connection& connection,
                                     uint32_t character_id,
                                     CharacterOwner owner,
                                     int64_t reserved_before) {
  Statement& remove =
      connection.statement(StatementId::kDeleteReservedCharacter);
  if (auto status = remove.Execute(character_id, owner.account_id,
                                   owner.world_id, reserved_before);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  if (remove.affected_rows() != 0) {
    ErasePopulatedMask(character_id);
    return true;
  }
  return false;
}

Result<bool> CancelReservedDeleteCharacter(Connection& connection,
                                           uint32_t character_id,
                                           CharacterOwner owner) {
  Statement& cancel =
      connection.statement(StatementId::kCancelReservedDeleteCharacter);
  if (auto status =
          cancel.Execute(character_id, owner.account_id, owner.world_id);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  return cancel.affected_rows() != 0;
}

Result<bool> IsCharacterOwnedBy(Connection& connection,
                                const uint32_t character_id,
                                const CharacterOwner owner) {
  return QueryScalar<uint32_t>(connection, StatementId::kSelectOwnedCharacterId,
                               character_id, owner.account_id, owner.world_id)
      .transform(
          [](const std::optional<uint32_t> id) { return id.has_value(); });
}

Result<std::optional<AlbaRow>> LoadAlbaRow(Connection& connection,
                                           const uint32_t character_id) {
  return QueryOne<AlbaRow>(connection, StatementId::kSelectAlbaRow,
                           character_id);
}

Result<std::optional<AlbaRow>> LoadAlbaRowForUpdate(
    Connection& connection, const uint32_t character_id) {
  return QueryOne<AlbaRow>(connection, StatementId::kSelectAlbaRowForUpdate,
                           character_id);
}

Result<uint32_t> CountWorkingAlba(Connection& connection,
                                  const CharacterOwner owner,
                                  const uint32_t excluding_character_id) {
  return QueryScalar<int64_t>(connection, StatementId::kCountWorkingAlba,
                              owner.account_id, owner.world_id,
                              excluding_character_id)
      .transform([](const std::optional<int64_t> count) {
        return static_cast<uint32_t>(count.value_or(0));
      });
}

Status UpdateAlba(Connection& connection, const uint32_t character_id,
                  const uint8_t activity_id, const int64_t start_time,
                  const int32_t duration, const bool special_reward) {
  const uint8_t special = special_reward ? 1 : 0;
  return connection.statement(StatementId::kUpdateAlba)
      .Execute(activity_id, start_time, duration, special, character_id);
}

Result<std::vector<CharacterCardSlot>> LoadCharacterCardDeck(
    Connection& connection, const uint32_t account_id, const uint8_t world_id) {
  return QueryRows<CharacterCardSlot>(
      connection, StatementId::kSelectCharacterCardDeck, account_id, world_id);
}

Result<std::vector<CharacterCardCandidateRow>> LoadCharacterCardCandidates(
    Connection& connection, const uint32_t account_id, const uint8_t world_id) {
  return QueryRows<CharacterCardCandidateRow>(
      connection, StatementId::kSelectCharacterCardCandidates, account_id,
      world_id);
}

Status ReplaceCharacterCardDeck(Connection& connection,
                                const uint32_t account_id,
                                const uint8_t world_id,
                                const std::span<const uint32_t> character_ids) {
  if (auto status = connection.statement(StatementId::kDeleteCharacterCardDeck)
                        .Execute(account_id, world_id);
      !status) {
    return status;
  }
  Statement& insert =
      connection.statement(StatementId::kInsertCharacterCardSlot);
  for (size_t slot = 0; slot < character_ids.size(); ++slot) {
    if (character_ids[slot] == 0) {
      continue;
    }
    if (auto status =
            insert.Execute(account_id, world_id, static_cast<uint8_t>(slot),
                           character_ids[slot]);
        !status) {
      return status;
    }
  }
  return {};
}

}  // namespace lonems::db
