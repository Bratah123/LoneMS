#include "user/migration/user_save.h"

#include <cassert>
#include <chrono>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "account/account.h"
#include "game/character/character_data.h"
#include "server/server_settings.h"
#include "user/character_save.h"
#include "user/combat/user_skills.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_trunk.h"
#include "user/user.h"

namespace lonems::user {

CharacterSnapshot UserSave::SnapshotCharacterData(
    const std::chrono::steady_clock::time_point now) {
  assert(user_.has_character_data());
  last_snapshot_at_ = now;
  const uint64_t save_seq = user_.mutable_character_data().TakeSaveSeq();
  auto copy =
      std::make_unique<game::character::CharacterData>(user_.character_data());
  user_.skills().StoreSkillCooltimesTo(copy->mutable_records().skill_cooltimes,
                                       now);
  std::vector<db::CashCharge> cash_charges;
  if (user_.state() == UserState::kInField &&
      server::GetServerSettings().mob_maple_points_enabled) {
    int64_t next_request_id = 0;
    if (user_.mutable_account().open_cash_charge_amount() != 0) {
      next_request_id = user_.inventory().TakeSerialNumber().value_or(0);
      if (next_request_id == 0) {
        user_.MarkDirty();
      }
    }
    cash_charges = user_.mutable_account().SnapshotCashCharges(next_request_id);
  } else {
    cash_charges = user_.mutable_account().SealCashCharges();
  }
  return CharacterSnapshot{
      .character = std::move(copy),
      .key_mapped = user_.mutable_key_mapped(),
      .save_seq = save_seq,
      .trunk = user_.trunk().SnapshotDirtyTrunk(),
      .cash_charges = std::move(cash_charges),
      .account_services = user_.account().changed_services(),
      .account_star_planet = user_.account().changed_star_planet_rewards()};
}

namespace {}  // namespace

void UserSave::FinishSave(const uint64_t edit_seq, const bool committed) {
  if (saves_in_flight_ != 0) {
    --saves_in_flight_;
  }
  if (committed) {
    user_.MarkSaved(edit_seq);
  }
}

UserSave::UserSave(User& user) : user_(user) {}

}  // namespace lonems::user
