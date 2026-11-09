#include "account/account.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <vector>

#include "db/account_repository.h"

namespace lonems::account {

Account::Account(const db::Account& row)
    : id_(row.id),
      name_(row.name.view()),
      password_hash_(row.password_hash.view()),
      pic_hash_(row.pic_hash.view()),
      pin_hash_(row.pin_hash.view()),
      gender_(row.gender),
      grade_code_(row.grade_code),
      sub_grade_code_(row.sub_grade_code),
      vip_grade_(row.vip_grade),
      country_id_(row.country_id),
      purchase_exp_(row.purchase_exp),
      reg_stat_id_(row.reg_stat_id),
      use_day_(row.use_day),
      is_begining_user_(row.is_begining_user),
      character_slots_(row.character_slots),
      buy_char_count_(row.buy_char_count),
      rename_count_(row.rename_count),
      nx_credit_(row.nx_credit),
      nx_prepaid_(row.nx_prepaid),
      maple_point_(row.maple_point),
      reward_point_(row.reward_point),
      block_reason_(row.block_reason),
      block_expire_(row.block_expire),
      chat_block_reason_(row.chat_block_reason),
      chat_unblock_at_(row.chat_unblock_at),
      last_login_at_(row.last_login_at),
      last_logout_at_(row.last_logout_at),
      created_at_(row.created_at) {}

void Account::set_cash_balance(const CashBalance& balance) {
  nx_credit_ = balance.nx_credit;
  reward_point_ = balance.reward_point;
  nx_prepaid_ = balance.nx_prepaid;
  int64_t maple_point = balance.maple_point;
  for (const db::CashCharge& charge : sealed_cash_charges_) {
    maple_point += charge.amount;
  }
  if (open_cash_charge_) {
    maple_point += open_cash_charge_->amount;
  }
  maple_point_ = static_cast<int32_t>(
      std::clamp<int64_t>(maple_point, 0, std::numeric_limits<int32_t>::max()));
}

void Account::AddMaplePoint(const int32_t amount, const int64_t request_id) {
  if (!open_cash_charge_) {
    open_cash_charge_ =
        db::CashCharge{.account_id = id_,
                       .currency = db::CashCurrency::kMaplePoint,
                       .amount = 0,
                       .source = db::kGameChargeSource,
                       .request_id = request_id};
  }
  open_cash_charge_->amount += amount;
  maple_point_ += amount;
}

std::vector<db::CashCharge> Account::SealCashCharges() {
  if (open_cash_charge_) {
    if (open_cash_charge_->amount != 0) {
      sealed_cash_charges_.push_back(*open_cash_charge_);
    }
    open_cash_charge_.reset();
  }
  return sealed_cash_charges_;
}

std::vector<db::CashCharge> Account::SnapshotCashCharges(
    const int64_t next_request_id) {
  if (next_request_id != 0) {
    std::vector<db::CashCharge> charges = SealCashCharges();
    AddMaplePoint(0, next_request_id);
    return charges;
  }
  return sealed_cash_charges_;
}

void Account::ForgetCashCharges(const std::span<const db::CashCharge> saved) {
  std::erase_if(sealed_cash_charges_, [&](const db::CashCharge& charge) {
    return std::ranges::any_of(saved, [&](const db::CashCharge& written) {
      return written.request_id == charge.request_id;
    });
  });
}

}  // namespace lonems::account
