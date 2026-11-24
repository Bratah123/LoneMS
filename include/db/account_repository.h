#ifndef LONEMS_DB_ACCOUNT_REPOSITORY_H_
#define LONEMS_DB_ACCOUNT_REPOSITORY_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "client/client_identity.h"
#include "db/connection.h"
#include "world/world_id.h"

namespace lonems::db {

inline constexpr size_t kAccountNameLength = 32;
inline constexpr size_t kPasswordHashLength = 128;

struct AccountService {
  uint16_t scope = 0;
  FixedString<32> key;
  int64_t expires_at = 0;

  LONEMS_COLUMNS(scope, key, expires_at)
};

[[nodiscard]] Result<std::vector<AccountService>> LoadAccountServices(
    Connection& connection, uint32_t account_id);

inline constexpr size_t kPointWorldCount =
    std::to_underlying(world::WorldId::kRenegades) + 1;

struct CashBalance {
  int32_t nx_credit = 0;
  int32_t maple_point = 0;
  int32_t reward_point = 0;
  int32_t nx_prepaid = 0;
  int32_t vote_point = 0;
  std::array<int32_t, kPointWorldCount> donation_points{};

  bool operator==(const CashBalance&) const = default;
};

// CCashShop::SendBuyRequest 0x5C9770 u32 pay type, also BuyFailed reason 126
enum class CashCurrency : uint8_t {
  kNxCredit = 1,
  kMaplePoint = 2,
  kNxPrepaid = 4,
  // No pay type, the value cash_charges uses for reward points
  kRewardPoint = 8,
  kVotePoint = 16,
  kDonationPoint = 32,
};

struct CashCharge {
  uint32_t account_id = 0;
  CashCurrency currency = CashCurrency::kNxCredit;
  int32_t amount = 0;
  // (source, request_id) is unique, so a retried insert writes nothing
  std::string_view source;
  int64_t request_id = 0;
  uint8_t world_id = 0;
};

inline constexpr std::string_view kGameChargeSource = "game";

[[nodiscard]] constexpr bool IsCashCurrency(const uint8_t value) {
  return value == std::to_underlying(CashCurrency::kNxCredit) ||
         value == std::to_underlying(CashCurrency::kMaplePoint) ||
         value == std::to_underlying(CashCurrency::kNxPrepaid) ||
         value == std::to_underlying(CashCurrency::kRewardPoint);
}

[[nodiscard]] constexpr auto& BalanceOf(auto& balance,
                                        const CashCurrency currency,
                                        const uint8_t world_id = 0) {
  switch (currency) {
    case CashCurrency::kMaplePoint:
      return balance.maple_point;
    case CashCurrency::kNxPrepaid:
      return balance.nx_prepaid;
    case CashCurrency::kRewardPoint:
      return balance.reward_point;
    case CashCurrency::kVotePoint:
      return balance.vote_point;
    case CashCurrency::kDonationPoint:
      return balance.donation_points[world_id];
    case CashCurrency::kNxCredit:
      break;
  }
  return balance.nx_credit;
}

struct Account {
  uint32_t id = 0;
  FixedString<kAccountNameLength> name;
  FixedString<kPasswordHashLength> password_hash;
  FixedString<kPasswordHashLength> pic_hash;
  FixedString<kPasswordHashLength> pin_hash;
  uint8_t gender = 0;
  uint8_t grade_code = 0;
  uint32_t sub_grade_code = 0;
  int32_t vip_grade = 0;
  uint8_t country_id = 0;
  uint8_t purchase_exp = 0;
  uint8_t reg_stat_id = 0;
  int32_t use_day = 0;
  uint8_t is_begining_user = 0;
  uint8_t character_slots = 0;
  int32_t buy_char_count = 0;
  uint8_t rename_count = 0;
  int32_t nx_credit = 0;
  int32_t nx_prepaid = 0;
  int32_t maple_point = 0;
  int32_t reward_point = 0;
  uint8_t block_reason = 0;
  int64_t block_expire = 0;
  uint8_t chat_block_reason = 0;
  int64_t chat_unblock_at = 0;
  int64_t last_login_at = 0;
  int64_t last_logout_at = 0;
  int64_t created_at = 0;

  auto Columns() {
    return std::tie(id, name, password_hash, pic_hash, pin_hash, gender,
                    grade_code, sub_grade_code, vip_grade, country_id,
                    purchase_exp, reg_stat_id, use_day, is_begining_user,
                    character_slots, buy_char_count, rename_count, nx_credit,
                    nx_prepaid, maple_point, reward_point, block_reason,
                    block_expire, chat_block_reason, chat_unblock_at,
                    last_login_at, last_logout_at, created_at);
  }
};

[[nodiscard]] Result<std::optional<Account>> FindAccountByName(
    Connection& connection, std::string_view name);

[[nodiscard]] Result<uint32_t> CreateAccount(Connection& connection,
                                             std::string_view name,
                                             std::string_view password_hash,
                                             int64_t created_at);

[[nodiscard]] Status UpdateAccountLastLogin(
    Connection& connection, uint32_t account_id, std::string_view ip,
    int64_t login_at, const client::MachineId& machine_id);

[[nodiscard]] Status UpdateAccountGender(Connection& connection,
                                         uint32_t account_id, uint8_t gender);

[[nodiscard]] Status UpdateAccountPinHash(Connection& connection,
                                          uint32_t account_id,
                                          std::string_view pin_hash);

[[nodiscard]] Status UpdateAccountPicHash(Connection& connection,
                                          uint32_t account_id,
                                          std::string_view pic_hash);

// A ban or an unban, written at once. Reason 0 lifts the block
[[nodiscard]] Status UpdateAccountBlock(Connection& connection,
                                        uint32_t account_id,
                                        uint8_t block_reason,
                                        int64_t block_expire);

struct MachineBlock {
  uint8_t block_reason = 0;
  int64_t block_expire = 0;

  LONEMS_COLUMNS(block_reason, block_expire)
};

// Null until a login of the account has recorded one
[[nodiscard]] Result<std::optional<client::MachineId>> FindAccountLastMachineId(
    Connection& connection, uint32_t account_id);

[[nodiscard]] Result<std::vector<uint32_t>> FindAccountsByLastMachineId(
    Connection& connection, const client::MachineId& machine_id,
    uint32_t limit);

[[nodiscard]] Result<std::optional<MachineBlock>> FindActiveMachineBlock(
    Connection& connection, const client::MachineId& machine_id, int64_t now);

[[nodiscard]] Status UpsertMachineBlock(Connection& connection,
                                        const client::MachineId& machine_id,
                                        const MachineBlock& block,
                                        uint32_t account_id,
                                        int64_t blocked_at);

// Covers blocks written through the account and the one on its last machine
[[nodiscard]] Result<uint64_t> DeleteMachineBlocksOfAccount(
    Connection& connection, uint32_t account_id);

[[nodiscard]] Result<uint64_t> CountActiveMachineBlocksOfAccount(
    Connection& connection, uint32_t account_id, int64_t now);

}  // namespace lonems::db

#endif  // LONEMS_DB_ACCOUNT_REPOSITORY_H_
