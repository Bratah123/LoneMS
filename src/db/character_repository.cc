#include "db/character_repository.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "db/connection.h"
#include "db/pending_money_repository.h"
#include "db/statements.h"
#include "db/trunk_repository.h"
#include "game/character/character_records.h"
#include "user/key_mapped/key_mapped_data.h"

namespace lonems::db {

namespace {

// Not a server code. Fails the transaction, so neither owner is half written
constexpr uint32_t kErrorStaleTrunk = 101;

template <typename Container, typename... Params>
Result<Container> QueryContainer(Connection& connection, const StatementId id,
                                 const Params&... params) {
  auto rows = connection.statement(id).Query(params...);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  Container result;
  if (auto status = rows->ReadAll(result); !status) {
    return std::unexpected(std::move(status.error()));
  }
  return result;
}

template <typename Row, typename... Params>
Result<std::vector<Row>> QueryRows(Connection& connection, const StatementId id,
                                   const Params&... params) {
  return QueryContainer<std::vector<Row>>(connection, id, params...);
}

template <typename Row, typename... Params>
Result<game::character::CompactVec<Row>> QueryCompactRows(
    Connection& connection, const StatementId id, const Params&... params) {
  return QueryContainer<game::character::CompactVec<Row>>(connection, id,
                                                          params...);
}

template <typename Row>
Status InsertRows(Connection& connection, const StatementId id,
                  const std::vector<Row>& rows) {
  if (rows.empty()) {
    return {};
  }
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

template <typename Record, typename Container>
Status InsertRecords(Connection& connection, const StatementId id,
                     const uint32_t character_id, const Container& records) {
  if (records.empty()) {
    return {};
  }
  thread_local std::vector<OwnedRecord<Record>> owned;
  Statement& statement = connection.statement(id);
  for (size_t first = 0; first < records.size(); first += kMaxBulkRows) {
    const size_t count = std::min(kMaxBulkRows, records.size() - first);
    owned.clear();
    if (owned.capacity() < count) {
      owned.reserve(count);
    }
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

constexpr size_t kCharacterDataExColumnCount = 102;

auto TieCharacterDataExOutput(game::character::CharacterDataEx& ex,
                              game::character::RecordText& basic_eff_name) {
  auto cols = std::tuple_cat(
      std::tie(ex.friend_max, ex.parent_character,
               ex.pet_active_skill_cool_time1, ex.pet_active_skill_cool_time2,
               ex.pet_active_skill_cool_time3, ex.equip_ext_expire,
               ex.monster_book_cover_id, ex.monster_book_selected_set_id,
               ex.honor_level, ex.honor_exp, ex.return_effect_used_item_id,
               ex.memorial_cube_item_id, ex.memorial_cube_equip_position,
               ex.farm_online, ex.monster_life_invite_reward_grade,
               ex.unknown_3832, ex.monster_battle_ladder_user),
      ex.wild_hunter_info.Columns(), ex.monster_battle_skill_slot.Columns(),
      ex.monster_battle_ladder_info.Columns(), ex.dress_up_info.Columns(),
      std::tie(ex.basic_eff_damage_skin.effect_on,
               ex.basic_eff_damage_skin.effect_serial,
               ex.basic_eff_damage_skin.unknown_effect_time, basic_eff_name,
               ex.basic_eff_damage_skin.damage_skin_id),
      ex.farm_user_info.Columns(), ex.farm_sub_info.Columns(),
      ex.like_point.Columns(), ex.voyage_vessel.Columns(),
      ex.core_aura.Columns(), ex.red_leaf_friendship.Columns(),
      ex.taming_mob_info.Columns());
  static_assert(std::tuple_size_v<decltype(cols)> ==
                kCharacterDataExColumnCount);
  return cols;
}

Status ExecuteCharacterDataEx(Connection& connection, const StatementId id,
                              const uint32_t character_id,
                              const game::character::CharacterDataEx& ex) {
  const std::string_view basic_eff_name =
      ex.basic_eff_damage_skin.effect_name.view();
  auto params = std::tuple_cat(
      std::tie(character_id, ex.friend_max, ex.parent_character,
               ex.pet_active_skill_cool_time1, ex.pet_active_skill_cool_time2,
               ex.pet_active_skill_cool_time3, ex.equip_ext_expire,
               ex.monster_book_cover_id, ex.monster_book_selected_set_id,
               ex.honor_level, ex.honor_exp, ex.return_effect_used_item_id,
               ex.memorial_cube_item_id, ex.memorial_cube_equip_position,
               ex.farm_online, ex.monster_life_invite_reward_grade,
               ex.unknown_3832, ex.monster_battle_ladder_user),
      ex.wild_hunter_info.Columns(), ex.monster_battle_skill_slot.Columns(),
      ex.monster_battle_ladder_info.Columns(), ex.dress_up_info.Columns(),
      std::tie(ex.basic_eff_damage_skin.effect_on,
               ex.basic_eff_damage_skin.effect_serial,
               ex.basic_eff_damage_skin.unknown_effect_time, basic_eff_name,
               ex.basic_eff_damage_skin.damage_skin_id),
      ex.farm_user_info.Columns(), ex.farm_sub_info.Columns(),
      ex.like_point.Columns(), ex.voyage_vessel.Columns(),
      ex.core_aura.Columns(), ex.red_leaf_friendship.Columns(),
      ex.taming_mob_info.Columns());
  static_assert(std::tuple_size_v<decltype(params)> ==
                1 + kCharacterDataExColumnCount);
  return connection.statement(id).ExecuteTuple(params);
}

Result<uint64_t> LoadCharacterChildMask(Connection& connection,
                                        const uint32_t character_id) {
  constexpr auto kCount = static_cast<size_t>(populated_bit::Index::kCount);
  std::array<int64_t, kCount> present{};
  auto rows = [&]<size_t... Is>(std::index_sequence<Is...>) {
    return connection.statement(StatementId::kSelectCharacterChildMask)
        .Query((static_cast<void>(Is), character_id)...);
  }(std::make_index_sequence<kCount>{});
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  auto found = [&]<size_t... Is>(std::index_sequence<Is...>) {
    return rows->Next(present[Is]...);
  }(std::make_index_sequence<kCount>{});
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  uint64_t mask = 0;
  for (size_t i = 0; i < kCount; ++i) {
    if (present[i] != 0) {
      mask |= uint64_t{1} << i;
    }
  }
  return mask;
}

Status InsertChildRows(Connection& connection, const CharacterRows& rows) {
  const uint32_t id = rows.character.id;
  if (auto status = ExecuteCharacterDataEx(
          connection, StatementId::kInsertCharacterDataEx, id, rows.ex);
      !status) {
    return status;
  }
  if (auto status =
          InsertRows(connection, StatementId::kInsertItem, rows.items);
      !status) {
    return status;
  }
  if (auto status = InsertRows(connection, StatementId::kInsertSkillRecord,
                               rows.skill_records);
      !status) {
    return status;
  }
  if (auto status = InsertRows(connection, StatementId::kInsertQuestRecord,
                               rows.quest_records);
      !status) {
    return status;
  }
  if (auto status = InsertRows(connection, StatementId::kInsertQuestRecordEx,
                               rows.quest_records_ex);
      !status) {
    return status;
  }
#define LONEMS_INSERT_RECORDS(Type, member, ...)                           \
  if (auto status = InsertRecords<game::character::Type>(                  \
          connection, StatementId::kInsert##Type##Records, id,             \
          rows.records.member);                                            \
      !status) {                                                           \
    return status;                                                         \
  }
  LONEMS_CHARACTER_RECORD_TABLES(LONEMS_INSERT_RECORDS)
#undef LONEMS_INSERT_RECORDS
#define LONEMS_INSERT_KEY_MAPPED(Type, member, ...)            \
  if (auto status = InsertRecords<user::Type>(                 \
          connection, StatementId::kInsert##Type##Records, id, \
          rows.key_mapped.member);                             \
      !status) {                                               \
    return status;                                             \
  }
  LONEMS_KEY_MAPPED_TABLES(LONEMS_INSERT_KEY_MAPPED)
#undef LONEMS_INSERT_KEY_MAPPED
  return {};
}

Status ReplaceChildRows(Connection& connection, const CharacterRows& rows) {
  using populated_bit::Bit;
  using populated_bit::Index;
  const uint32_t id = rows.character.id;
  const uint64_t mask = rows.db_populated_mask;
  if (auto status = ExecuteCharacterDataEx(
          connection, StatementId::kUpsertCharacterDataEx, id, rows.ex);
      !status) {
    return status;
  }
  const auto replace_rows = [&](const Index bit_index,
                                const StatementId remove_id,
                                const StatementId insert_id,
                                const auto& table_rows) -> Status {
    if ((mask & Bit(bit_index)) != 0 || !table_rows.empty()) {
      if (auto status = connection.statement(remove_id).Execute(id); !status) {
        return status;
      }
    }
    return InsertRows(connection, insert_id, table_rows);
  };
  if (auto status =
          replace_rows(Index::kItems, StatementId::kDeleteItemsByCharacter,
                       StatementId::kInsertItem, rows.items);
      !status) {
    return status;
  }
  if (auto status = replace_rows(Index::kSkillRecords,
                                 StatementId::kDeleteSkillRecordsByCharacter,
                                 StatementId::kInsertSkillRecord,
                                 rows.skill_records);
      !status) {
    return status;
  }
  if (auto status = replace_rows(Index::kQuestRecords,
                                 StatementId::kDeleteQuestRecordsByCharacter,
                                 StatementId::kInsertQuestRecord,
                                 rows.quest_records);
      !status) {
    return status;
  }
  if (auto status = replace_rows(Index::kQuestRecordsEx,
                                 StatementId::kDeleteQuestRecordsExByCharacter,
                                 StatementId::kInsertQuestRecordEx,
                                 rows.quest_records_ex);
      !status) {
    return status;
  }
#define LONEMS_REPLACE_RECORDS(Type, member, ...)                              \
  if ((mask & Bit(Index::k##Type)) != 0 || !rows.records.member.empty()) {     \
    if (auto status = connection.statement(StatementId::kDelete##Type##Records)\
                          .Execute(id);                                        \
        !status) {                                                             \
      return status;                                                           \
    }                                                                          \
  }                                                                            \
  if (auto status = InsertRecords<game::character::Type>(                      \
          connection, StatementId::kInsert##Type##Records, id,                 \
          rows.records.member);                                                \
      !status) {                                                               \
    return status;                                                             \
  }
  LONEMS_CHARACTER_RECORD_TABLES(LONEMS_REPLACE_RECORDS)
#undef LONEMS_REPLACE_RECORDS
#define LONEMS_REPLACE_KEY_MAPPED(Type, member, ...)                           \
  if ((mask & Bit(Index::k##Type)) != 0 || !rows.key_mapped.member.empty()) {  \
    if (auto status = connection.statement(StatementId::kDelete##Type##Records)\
                          .Execute(id);                                        \
        !status) {                                                             \
      return status;                                                           \
    }                                                                          \
  }                                                                            \
  if (auto status = InsertRecords<user::Type>(                                 \
          connection, StatementId::kInsert##Type##Records, id,                 \
          rows.key_mapped.member);                                             \
      !status) {                                                               \
    return status;                                                             \
  }
  LONEMS_KEY_MAPPED_TABLES(LONEMS_REPLACE_KEY_MAPPED)
#undef LONEMS_REPLACE_KEY_MAPPED
  return {};
}

Status LoadCharacterRecords(Connection& connection, const uint32_t character_id,
                            const uint64_t mask, CharacterRows& rows) {
  using populated_bit::Bit;
  using populated_bit::Index;
  {
    auto ex = connection.statement(StatementId::kSelectCharacterDataEx)
                  .Query(character_id);
    if (!ex) {
      return std::unexpected(std::move(ex.error()));
    }
    game::character::RecordText basic_eff_name;
    auto found = std::apply([&](auto&... cols) { return ex->Next(cols...); },
                            TieCharacterDataExOutput(rows.ex, basic_eff_name));
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (*found) {
      rows.ex.basic_eff_damage_skin.effect_name.assign(basic_eff_name.view());
    }
  }
#define LONEMS_LOAD_RECORDS(Type, member, ...)                            \
  if ((mask & Bit(Index::k##Type)) != 0) {                                \
    auto loaded = QueryCompactRows<game::character::Type>(                \
        connection, StatementId::kSelect##Type##Records, character_id);   \
    if (!loaded) {                                                        \
      return std::unexpected(std::move(loaded.error()));                  \
    }                                                                     \
    rows.records.member = std::move(*loaded);                             \
  }
  LONEMS_CHARACTER_RECORD_TABLES(LONEMS_LOAD_RECORDS)
#undef LONEMS_LOAD_RECORDS
#define LONEMS_LOAD_KEY_MAPPED(Type, member, ...)                         \
  if ((mask & Bit(Index::k##Type)) != 0) {                                \
    auto loaded = QueryRows<user::Type>(                                  \
        connection, StatementId::kSelect##Type##Records, character_id);   \
    if (!loaded) {                                                        \
      return std::unexpected(std::move(loaded.error()));                  \
    }                                                                     \
    rows.key_mapped.member = std::move(*loaded);                          \
  }
  LONEMS_KEY_MAPPED_TABLES(LONEMS_LOAD_KEY_MAPPED)
#undef LONEMS_LOAD_KEY_MAPPED
  return {};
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

uint64_t ComputeKeyMappedPopulatedMask(
    const user::KeyMappedRecords& records) noexcept {
  using populated_bit::Bit;
  using populated_bit::Index;
  uint64_t mask = 0;
#define LONEMS_KEY_MAPPED_RECORD_BIT(Type, member, ...) \
  if (!records.member.empty()) {                        \
    mask |= Bit(Index::k##Type);                        \
  }
  LONEMS_KEY_MAPPED_TABLES(LONEMS_KEY_MAPPED_RECORD_BIT)
#undef LONEMS_KEY_MAPPED_RECORD_BIT
  return mask;
}

uint64_t ComputeKeyMappedPopulatedMask(const user::KeyMappedData& key_mapped,
                                       const bool beast_tamer) noexcept {
  using populated_bit::Bit;
  using populated_bit::Index;
  uint64_t mask = Bit(Index::kQuickslotKeyMappedRecord);
  const user::FuncKeyMappedMan& man = key_mapped.func_key_mapped_man;
  bool has_func_key = man.func_key_mapped != user::FuncKeyMap{};
  if (!has_func_key && beast_tamer &&
      man.beast_tamer_func_key_mapped.allocated()) {
    for (size_t layout = 0; layout < user::kBeastTamerFuncKeyLayoutCount;
         ++layout) {
      if (man.beast_tamer_func_key_mapped[layout] != user::FuncKeyMap{}) {
        has_func_key = true;
        break;
      }
    }
  }
  if (has_func_key) {
    mask |= Bit(Index::kFuncKeyMappedRecord);
  }
  if (key_mapped.macro_sys_data.count != 0) {
    mask |= Bit(Index::kSingleMacroRecord);
  }
  if (man.pet_consume_item_id != 0 || man.pet_consume_mp_item_id != 0 ||
      man.pet_consume_all_cure_item_id != 0) {
    mask |= Bit(Index::kPetConsumeItemRecord);
  }
  return mask;
}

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
  using populated_bit::Bit;
  using populated_bit::Index;
  auto characters = QueryRows<Character>(
      connection, StatementId::kSelectCharacterById, character_id);
  if (!characters) {
    return std::unexpected(std::move(characters.error()));
  }
  if (characters->empty()) {
    return std::nullopt;
  }
  auto mask = LoadCharacterChildMask(connection, character_id);
  if (!mask) {
    return std::unexpected(std::move(mask.error()));
  }
  CharacterRows rows;
  rows.character = characters->front();
  rows.db_populated_mask = *mask;
  if ((*mask & Bit(Index::kItems)) != 0) {
    auto items = QueryRows<Item>(connection, StatementId::kSelectItemsByCharacter,
                                 character_id);
    if (!items) {
      return std::unexpected(std::move(items.error()));
    }
    rows.items = std::move(*items);
  }
  if ((*mask & Bit(Index::kSkillRecords)) != 0) {
    auto skills = QueryRows<SkillRecord>(
        connection, StatementId::kSelectSkillRecordsByCharacter, character_id);
    if (!skills) {
      return std::unexpected(std::move(skills.error()));
    }
    rows.skill_records = std::move(*skills);
  }
  if ((*mask & Bit(Index::kQuestRecords)) != 0) {
    auto quests = QueryRows<QuestRecord>(
        connection, StatementId::kSelectQuestRecordsByCharacter, character_id);
    if (!quests) {
      return std::unexpected(std::move(quests.error()));
    }
    rows.quest_records = std::move(*quests);
  }
  if ((*mask & Bit(Index::kQuestRecordsEx)) != 0) {
    auto quests_ex = QueryRows<QuestRecordEx>(
        connection, StatementId::kSelectQuestRecordsExByCharacter,
        character_id);
    if (!quests_ex) {
      return std::unexpected(std::move(quests_ex.error()));
    }
    rows.quest_records_ex = std::move(*quests_ex);
  }
  if (auto status = LoadCharacterRecords(connection, character_id, *mask, rows);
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
  if (auto status = InsertChildRows(connection, rows); !status) {
    return std::unexpected(std::move(status.error()));
  }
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
  if (auto status = ReplaceChildRows(connection, rows); !status) {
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

Result<int64_t> AllocateItemSnBlock(Connection& connection) {
  auto rows = connection.statement(StatementId::kSelectNextItemSnBlock).Query();
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  int64_t first = 0;
  auto found = rows->Next(first);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return first;
}

Result<std::optional<uint32_t>> FindCharacterIdByName(
    Connection& connection, const std::string_view name) {
  auto rows =
      connection.statement(StatementId::kSelectCharacterIdByName).Query(name);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  uint32_t id = 0;
  auto found = rows->Next(id);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  if (!*found) {
    return std::nullopt;
  }
  return id;
}

Result<uint32_t> CountCharacters(Connection& connection,
                                 const uint32_t account_id,
                                 const uint8_t world_id) {
  auto rows = connection.statement(StatementId::kCountCharactersByAccountWorld)
                  .Query(account_id, world_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  int64_t count = 0;
  auto found = rows->Next(count);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return static_cast<uint32_t>(count);
}

Result<bool> DeleteCharacter(Connection& connection, uint32_t character_id,
                             CharacterOwner owner) {
  Statement& remove = connection.statement(StatementId::kDeleteCharacter);
  if (auto status =
          remove.Execute(character_id, owner.account_id, owner.world_id);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  return remove.affected_rows() != 0;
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
  return remove.affected_rows() != 0;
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
  auto rows = connection.statement(StatementId::kSelectOwnedCharacterId)
                  .Query(character_id, owner.account_id, owner.world_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  uint32_t id = 0;
  return rows->Next(id);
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
