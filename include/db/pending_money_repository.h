#ifndef LONEMS_DB_PENDING_MONEY_REPOSITORY_H_
#define LONEMS_DB_PENDING_MONEY_REPOSITORY_H_

#include <cstdint>

#include "db/connection.h"

namespace lonems::db {

// Why mesos are owed to a character
enum class PendingMoneySource : uint8_t {
  kGuildCreate = 1,
  kGuildMaxMembers = 2,
  kGuildMark = 3,
  kAllianceCreate = 4,
  kAllianceMaxMembers = 5,
};

// Mesos owed back to a character for a fee whose purchase failed. request_id
// is the save_seq of the snapshot that took the fee
struct PendingMoneyRow {
  uint32_t character_id = 0;
  uint64_t request_id = 0;
  PendingMoneySource source = PendingMoneySource::kGuildCreate;
  int64_t money = 0;
  int64_t created_at = 0;
};

// Stores the debt once. A rerun with the same request id changes nothing
[[nodiscard]] Status InsertPendingMoney(Connection& connection,
                                        const PendingMoneyRow& row);
// True while the debt is neither paid at a load nor claimed by a save
[[nodiscard]] Result<bool> HasPendingMoney(Connection& connection,
                                           uint32_t character_id,
                                           uint64_t request_id);
// Before a load, in one transaction: pays every debt the stored save took the
// fee for, drops those whose fee was never saved, and keeps one that would
// pass max_money
[[nodiscard]] Status ApplyPendingMoney(Connection& connection,
                                       uint32_t character_id,
                                       int64_t max_money);
// A save that holds the claim: the online character was paid
[[nodiscard]] Status DeletePendingMoney(Connection& connection,
                                        uint32_t character_id,
                                        uint64_t request_id);

}  // namespace lonems::db

#endif  // LONEMS_DB_PENDING_MONEY_REPOSITORY_H_
