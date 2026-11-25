#include "account/account.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <vector>

#include "db/account_repository.h"

namespace lonems::account {

int64_t Account::ServiceExpiry(const uint16_t scope,
                               const std::string_view key) const {
  const auto found =
      std::ranges::find_if(services_, [&](const db::AccountService& service) {
        return service.scope == scope && service.key.view() == key;
      });
  return found == services_.end() ? 0 : found->expires_at;
}

void Account::SetServiceExpiry(const uint16_t scope, const std::string_view key,
                               const int64_t value) {
  const db::AccountService service{.scope = scope,
                                   .key = util::MakeFixedString<32>(key),
                                   .expires_at = value};
  for (auto* rows : {&services_, &changed_services_}) {
    const auto found =
        std::ranges::find_if(*rows, [&](const db::AccountService& row) {
          return row.scope == scope && row.key == service.key;
        });
    if (found == rows->end()) {
      rows->push_back(service);
    } else {
      found->expires_at = value;
    }
  }
}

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
      balance_{.nx_credit = row.nx_credit,
               .maple_point = row.maple_point,
               .reward_point = row.reward_point,
               .nx_prepaid = row.nx_prepaid},
      block_reason_(row.block_reason),
      block_expire_(row.block_expire),
      chat_block_reason_(row.chat_block_reason),
      chat_unblock_at_(row.chat_unblock_at),
      last_login_at_(row.last_login_at),
      last_logout_at_(row.last_logout_at),
      created_at_(row.created_at) {}

void Account::set_cash_balance(const CashBalance& balance) {
  balance_ = balance;
  const auto apply = [this](const db::CashCharge& charge) {
    int32_t& points = db::BalanceOf(balance_, charge.currency, charge.world_id);
    points = static_cast<int32_t>(
        std::clamp<int64_t>(int64_t{points} + charge.amount, 0,
                            std::numeric_limits<int32_t>::max()));
  };
  for (const db::CashCharge& charge : sealed_cash_charges_) {
    apply(charge);
  }
  if (open_cash_charge_) {
    apply(*open_cash_charge_);
  }
  for (const db::CashCharge& charge : open_point_charges_) {
    apply(charge);
  }
}

void Account::AddMaplePoint(const int32_t amount, const int64_t request_id) {
  if (request_id != 0 && open_cash_charge_) {
    sealed_cash_charges_.push_back(*open_cash_charge_);
    ++cash_save_generation_;
    open_cash_charge_.reset();
  }
  if (!open_cash_charge_) {
    open_cash_charge_ =
        db::CashCharge{.account_id = id_,
                       .currency = db::CashCurrency::kMaplePoint,
                       .amount = 0,
                       .source = db::kGameChargeSource,
                       .request_id = request_id};
  }
  open_cash_charge_->amount += amount;
  balance_.maple_point += amount;
}

bool Account::CanAppendCharge(const CashCurrency currency,
                              const uint8_t world_id,
                              const int32_t amount) const {
  const auto fits = [amount](const db::CashCharge& charge) {
    return std::in_range<int32_t>(int64_t{charge.amount} + amount);
  };
  if (currency == CashCurrency::kMaplePoint) {
    return open_cash_charge_ && fits(*open_cash_charge_);
  }
  return std::ranges::any_of(
      open_point_charges_, [&](const db::CashCharge& charge) {
        return charge.currency == currency && charge.world_id == world_id &&
               fits(charge);
      });
}

void Account::AddPoints(const CashCurrency currency, const uint8_t world_id,
                        const int32_t amount, const int64_t request_id) {
  if (currency == CashCurrency::kMaplePoint) {
    AddMaplePoint(amount, request_id);
    return;
  }
  const auto it = std::ranges::find_if(
      open_point_charges_, [&](const db::CashCharge& charge) {
        return charge.currency == currency && charge.world_id == world_id;
      });
  if (it == open_point_charges_.end()) {
    open_point_charges_.push_back({.account_id = id_,
                                   .currency = currency,
                                   .amount = amount,
                                   .source = db::kGameChargeSource,
                                   .request_id = request_id,
                                   .world_id = world_id});
  } else if (request_id != 0) {
    sealed_cash_charges_.push_back(*it);
    ++cash_save_generation_;
    it->amount = amount;
    it->request_id = request_id;
  } else {
    it->amount += amount;
  }
  db::BalanceOf(balance_, currency, world_id) += amount;
}

void Account::AddRewardPoint(const int32_t amount, const int64_t request_id) {
  AddPoints(CashCurrency::kRewardPoint, kRewardPointChargeWorld, amount,
            request_id);
}

std::vector<db::CashCharge> Account::SealCashCharges() {
  if (open_cash_charge_) {
    if (open_cash_charge_->amount != 0) {
      sealed_cash_charges_.push_back(*open_cash_charge_);
      ++cash_save_generation_;
    }
    open_cash_charge_.reset();
  }
  for (const db::CashCharge& charge : open_point_charges_) {
    if (charge.amount != 0) {
      sealed_cash_charges_.push_back(charge);
      ++cash_save_generation_;
    }
  }
  open_point_charges_.clear();
  return sealed_cash_charges_;
}

std::vector<db::CashCharge> Account::SnapshotCashCharges(
    const int64_t next_request_id) {
  const int64_t successor = open_cash_charge_ && open_cash_charge_->amount == 0
                                ? open_cash_charge_->request_id
                                : next_request_id;
  std::vector<db::CashCharge> charges = SealCashCharges();
  if (successor != 0) {
    AddMaplePoint(0, successor);
  }
  return charges;
}

void Account::ForgetCashCharges(const std::span<const db::CashCharge> saved) {
  const auto removed =
      std::erase_if(sealed_cash_charges_, [&](const db::CashCharge& charge) {
        return std::ranges::any_of(saved, [&](const db::CashCharge& written) {
          return written.request_id == charge.request_id;
        });
      });
  if (removed != 0) {
    ++cash_save_generation_;
  }
}

}  // namespace lonems::account
