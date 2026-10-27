#include "account/account.h"

#include <string>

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
      created_at_(row.created_at),
      trunk_slot_count_(row.trunk_slot_count) {}

}  // namespace lonems::account
