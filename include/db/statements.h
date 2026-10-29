#ifndef LONEMS_DB_STATEMENTS_H_
#define LONEMS_DB_STATEMENTS_H_

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "db/character_record_tables.h"
#include "db/key_mapped_tables.h"

namespace lonems::db {

inline constexpr uint32_t kSchemaVersion = 24;

enum class StatementId : uint16_t {
  kSelectSchemaVersion,
  kSelectAccountByName,
  kInsertAccount,
  kUpdateAccountLastLogin,
  kUpdateAccountGender,
  kUpdateAccountPinHash,
  kUpdateAccountPicHash,
  kSelectCharactersByAccountWorld,
  kSelectLookItemsByAccountWorld,
  kSelectQuestRecordsExByAccountWorld,
  kSelectCharacterById,
  kSelectItemsByCharacter,
  kSelectSkillRecordsByCharacter,
  kSelectQuestRecordsByCharacter,
  kSelectQuestRecordsExByCharacter,
  kInsertCharacter,
  kUpdateCharacter,
  kDeleteItemsByCharacter,
  kInsertItem,
  kDeleteSkillRecordsByCharacter,
  kInsertSkillRecord,
  kDeleteQuestRecordsByCharacter,
  kInsertQuestRecord,
  kDeleteQuestRecordsExByCharacter,
  kInsertQuestRecordEx,
  kSelectNextItemSnBlock,
  kSelectCharacterIdByName,
  kCountCharactersByAccountWorld,
  kDeleteCharacter,
  kDeleteReservedCharacter,
  kCancelReservedDeleteCharacter,
  kSelectOwnedCharacterId,
  kSelectCharacterDataEx,
  kDeleteCharacterDataEx,
  kInsertCharacterDataEx,
  kSelectPartiesByWorld,
  kSelectPartyMembersByWorld,
  kUpsertParty,
  kDeleteParty,
  kUpsertPartyMember,
  kDeletePartyMember,
  kSelectGuildsByWorld,
  kSelectGuildMembersByWorld,
  kSelectGuildJoinRequestsByWorld,
  kSelectGuildSkillsByWorld,
  kUpsertGuild,
  kInsertGuild,
  kDeleteGuild,
  kUpsertGuildMember,
  kDeleteGuildMember,
  kUpsertGuildJoinRequest,
  kDeleteGuildJoinRequest,
  kUpsertGuildSkill,
  kSelectGuildMembership,
  kSelectAlliancesByWorld,
  kInsertAlliance,
  kUpsertAlliance,
  kDeleteAlliance,
  kSelectAllianceMaxMemberNum,
  kSelectGuildPaidState,
  kSelectGuildBbsRecordsByWorld,
  kSelectGuildBbsRepliesByWorld,
  kUpsertGuildBbsRecord,
  kDeleteGuildBbsRecord,
  kInsertGuildBbsReply,
  kDeleteGuildBbsReply,
  kInsertPendingMoney,
  kSelectPendingMoney,
  kSelectPendingMoneyByCharacter,
  kDeletePendingMoney,
  kSelectCharacterMoneyForUpdate,
  kUpdateCharacterMoney,
  kSelectAccountCharactersForSkills,
  kSelectLinkedSkillsByTarget,
  kSelectLinkTarget,
  kSelectLinkedSkillOwner,
  kUpsertLinkedSkill,
  kSelectCashShopAccount,
  kUpdateAccountCashBalance,
  kUpdateAccountNxCreditIf,
  kUpdateAccountMaplePointIf,
  kUpdateAccountNxPrepaidIf,
  kSelectPendingCashCharges,
  kMarkCashChargeApplied,
  kInsertCashCharge,
  kInsertCashPurchase,
  kCountCashLockerItems,
  kSelectCashLockerItems,
  kInsertCashLockerItem,
  kDeleteCashLockerItem,
  kCountCharacterCashItems,
  kSelectCharacterAccountByName,
  kSelectCashShopFavorites,
  kInsertCashShopFavorite,
  kDeleteCashShopFavorite,
  kSelectCashShopCart,
  kDeleteCashShopCart,
  kInsertCashShopCartItem,
  kSelectCashShopLikes,
  kInsertCashShopLike,
  kDeleteCashShopLike,
  kSelectCashShopLikeCounts,
  kSelectRewardBoxItems,
  kInsertRewardBoxItem,
  kRestoreRewardBoxItem,
  kDeleteRewardBoxItem,
  kSelectRewardBoxItemSn,
  kDeleteExpiredRewardBoxItems,
  kSelectCharacterCardDeck,
  kSelectCharacterCardCandidates,
  kDeleteCharacterCardDeck,
  kInsertCharacterCardSlot,
#define LONEMS_RECORD_STATEMENT_IDS(Type, ...) \
  kSelect##Type##Records, kDelete##Type##Records, kInsert##Type##Records,
  LONEMS_CHARACTER_RECORD_TABLES(LONEMS_RECORD_STATEMENT_IDS)
      LONEMS_KEY_MAPPED_TABLES(LONEMS_RECORD_STATEMENT_IDS)
#undef LONEMS_RECORD_STATEMENT_IDS
          kCount,
};

inline constexpr size_t kStatementCount =
    static_cast<size_t>(StatementId::kCount);

[[nodiscard]] std::string_view StatementSql(StatementId id);

}  // namespace lonems::db

#endif  // LONEMS_DB_STATEMENTS_H_
