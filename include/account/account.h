#ifndef LONEMS_ACCOUNT_ACCOUNT_H_
#define LONEMS_ACCOUNT_ACCOUNT_H_

#include <bitset>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "db/account_repository.h"
#include "db/star_planet_repository.h"

namespace lonems::account {

inline constexpr uint8_t kGenderMale = 0;
inline constexpr uint8_t kGenderFemale = 1;
inline constexpr uint8_t kGenderUnset = 10;
// nGradeCode bit 0x1, KMST CWvsContext::IsAdminAccount 0x6CC930
inline constexpr uint8_t kGradeCodeAdmin = 0x01;
// nSubGradeCode bit 0x100, the tester flag CheckPasswordResult 0x9DD2B0 sends
inline constexpr uint32_t kSubGradeCodeTester = 0x100;

// OnCheckPasswordResult 0x9DD2B0 reads Etc/BlockReason.img/<reason>/msg
enum class BlockReason : uint8_t {
  kNone = 0,
  kHack = 1,
  kBot = 2,
  kAd = 3,
  kHarass = 4,
  kCurse = 5,
  kScam = 6,
  kMisconduct = 7,
  kSell = 8,
  kIcash = 9,
  kTemp = 10,
  kGm = 11,
  kIProgram = 12,
  kMegaphone = 13,
  kSolicitation = 14,
  kBugExploitation = 15,
  kManualTemporaryBlock = 16,
  kFiveFailedLoginAttempts = 99,
  kTenFailedLoginAttempts = 199,
};

// 0x9DD2B0 shows SP 3598 "permanently blocked" for an expiry year from 2079
inline constexpr int64_t kPermanentBlockExpire = 3439843200000;
// Reward Points are one balance per account, so their charges use world 0
inline constexpr uint8_t kRewardPointChargeWorld = 0;

using db::CashBalance;
using db::CashCurrency;

class Account {
 public:
  static constexpr uint16_t kAllWorlds = 256;
  [[nodiscard]] int64_t ServiceExpiry(uint16_t scope,
                                      std::string_view key) const;
  void SetServiceExpiry(uint16_t scope, std::string_view key, int64_t value);
  void LoadServices(std::vector<db::AccountService> services) {
    services_ = std::move(services);
    changed_services_.clear();
  }
  [[nodiscard]] const std::vector<db::AccountService>& changed_services()
      const {
    return changed_services_;
  }
  explicit Account(const db::Account& row);

  [[nodiscard]] uint32_t id() const { return id_; }
  [[nodiscard]] const std::string& name() const { return name_; }
  [[nodiscard]] const std::string& password_hash() const {
    return password_hash_;
  }
  [[nodiscard]] const std::string& pic_hash() const { return pic_hash_; }
  [[nodiscard]] const std::string& pin_hash() const { return pin_hash_; }
  [[nodiscard]] uint8_t gender() const { return gender_; }
  [[nodiscard]] uint8_t grade_code() const { return grade_code_; }
  [[nodiscard]] uint32_t sub_grade_code() const { return sub_grade_code_; }
  [[nodiscard]] int32_t vip_grade() const { return vip_grade_; }
  [[nodiscard]] uint8_t country_id() const { return country_id_; }
  [[nodiscard]] uint8_t purchase_exp() const { return purchase_exp_; }
  [[nodiscard]] uint8_t reg_stat_id() const { return reg_stat_id_; }
  [[nodiscard]] int32_t use_day() const { return use_day_; }
  [[nodiscard]] uint8_t is_begining_user() const { return is_begining_user_; }
  [[nodiscard]] uint8_t character_slots() const { return character_slots_; }
  [[nodiscard]] int32_t buy_char_count() const { return buy_char_count_; }
  [[nodiscard]] uint8_t rename_count() const { return rename_count_; }
  [[nodiscard]] int32_t nx_credit() const { return balance_.nx_credit; }
  [[nodiscard]] int32_t nx_prepaid() const { return balance_.nx_prepaid; }
  [[nodiscard]] int32_t maple_point() const { return balance_.maple_point; }
  [[nodiscard]] int32_t reward_point() const { return balance_.reward_point; }
  [[nodiscard]] int32_t vote_point() const { return balance_.vote_point; }
  [[nodiscard]] int32_t donation_point(const uint8_t world_id) const {
    return balance_.donation_points.at(world_id);
  }
  [[nodiscard]] const CashBalance& cash_balance() const { return balance_; }
  [[nodiscard]] bool has_character_in_world(const uint8_t world_id) const {
    return world_id < character_worlds_.size() && character_worlds_[world_id];
  }
  void set_character_worlds(std::bitset<db::kPointWorldCount> worlds) {
    character_worlds_ = worlds;
  }
  [[nodiscard]] uint8_t block_reason() const { return block_reason_; }
  [[nodiscard]] int64_t block_expire() const { return block_expire_; }
  [[nodiscard]] uint8_t chat_block_reason() const { return chat_block_reason_; }
  [[nodiscard]] int64_t chat_unblock_at() const { return chat_unblock_at_; }
  [[nodiscard]] int64_t last_login_at() const { return last_login_at_; }
  [[nodiscard]] int64_t last_logout_at() const { return last_logout_at_; }
  [[nodiscard]] int64_t created_at() const { return created_at_; }

  [[nodiscard]] bool has_gender() const { return gender_ != kGenderUnset; }
  [[nodiscard]] bool has_pin() const { return !pin_hash_.empty(); }
  [[nodiscard]] bool has_pic() const { return !pic_hash_.empty(); }
  [[nodiscard]] bool IsAdminAccount() const {
    return (grade_code_ & kGradeCodeAdmin) != 0;
  }
  [[nodiscard]] bool IsTesterAccount() const {
    return (sub_grade_code_ & kSubGradeCodeTester) != 0;
  }
  [[nodiscard]] bool IsChatBlocked(int64_t now_unix_millis) const {
    return chat_block_reason_ != 0 && chat_unblock_at_ > now_unix_millis;
  }
  [[nodiscard]] bool IsBlocked(int64_t now_unix_millis) const {
    return block_reason_ != 0 && block_expire_ > now_unix_millis;
  }

  void set_gender(uint8_t gender) { gender_ = gender; }
  void set_pin_hash(std::string pin_hash) { pin_hash_ = std::move(pin_hash); }
  void set_pic_hash(std::string pic_hash) { pic_hash_ = std::move(pic_hash); }
  void set_character_slots(const uint8_t count) { character_slots_ = count; }
  void set_cash_balance(const CashBalance& balance);
  [[nodiscard]] uint64_t cash_save_generation() const {
    return cash_save_generation_;
  }
  [[nodiscard]] const std::vector<db::CashCharge>& sealed_cash_charges() const {
    return sealed_cash_charges_;
  }
  [[nodiscard]] bool CanAppendCharge(CashCurrency currency, uint8_t world_id,
                                     int32_t amount) const;
  void AddPoints(CashCurrency currency, uint8_t world_id, int32_t amount,
                 int64_t request_id);

  [[nodiscard]] bool has_open_cash_charge() const {
    return open_cash_charge_.has_value();
  }
  [[nodiscard]] int32_t open_cash_charge_amount() const {
    return open_cash_charge_ ? open_cash_charge_->amount : 0;
  }
  // Earned Maple Points. A new charge needs a request_id, the others ignore it
  void AddMaplePoint(int32_t amount, int64_t request_id);
  // Earned Reward Points. A new charge needs a request_id, the others ignore it
  void AddRewardPoint(int32_t amount, int64_t request_id);
  // account_star_planet of the world played: the Reward Points given today
  [[nodiscard]] const db::AccountStarPlanetRow& star_planet_rewards() const {
    return star_planet_rewards_;
  }
  void LoadStarPlanetRewards(const db::AccountStarPlanetRow& row) {
    star_planet_rewards_ = row;
    star_planet_rewards_changed_ = false;
  }
  void set_star_planet_rewards(const db::AccountStarPlanetRow& row) {
    star_planet_rewards_ = row;
    star_planet_rewards_changed_ = true;
  }
  // Once changed, every later save writes it again
  [[nodiscard]] std::optional<db::AccountStarPlanetRow>
  changed_star_planet_rewards() const {
    return star_planet_rewards_changed_
               ? std::optional<db::AccountStarPlanetRow>(star_planet_rewards_)
               : std::nullopt;
  }
  // Closes the open charge, so its amount is fixed before any save writes it
  [[nodiscard]] std::vector<db::CashCharge> SealCashCharges();
  [[nodiscard]] std::vector<db::CashCharge> SnapshotCashCharges(
      int64_t next_request_id);
  void ForgetCashCharges(std::span<const db::CashCharge> saved);

 private:
  std::vector<db::AccountService> services_;
  std::vector<db::AccountService> changed_services_;
  uint32_t id_;
  std::string name_;
  std::string password_hash_;
  std::string pic_hash_;
  std::string pin_hash_;
  uint8_t gender_;
  uint8_t grade_code_;
  uint32_t sub_grade_code_;
  int32_t vip_grade_;
  uint8_t country_id_;
  uint8_t purchase_exp_;
  uint8_t reg_stat_id_;
  int32_t use_day_;
  uint8_t is_begining_user_;
  uint8_t character_slots_;
  int32_t buy_char_count_;
  uint8_t rename_count_;
  CashBalance balance_;
  std::bitset<db::kPointWorldCount> character_worlds_;
  uint8_t block_reason_;
  int64_t block_expire_;
  uint8_t chat_block_reason_;
  int64_t chat_unblock_at_;
  int64_t last_login_at_;
  int64_t last_logout_at_;
  int64_t created_at_;
  std::vector<db::CashCharge> sealed_cash_charges_;
  std::vector<db::CashCharge> open_point_charges_;
  uint64_t cash_save_generation_ = 0;
  // The charge AddMaplePoint still adds to, sealed by the next save
  std::optional<db::CashCharge> open_cash_charge_;
  db::AccountStarPlanetRow star_planet_rewards_;
  bool star_planet_rewards_changed_ = false;
};

}  // namespace lonems::account

#endif  // LONEMS_ACCOUNT_ACCOUNT_H_
