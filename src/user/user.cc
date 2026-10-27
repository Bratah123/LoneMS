#include "user/user.h"

#include <cstdint>
#include <memory>
#include <random>
#include <utility>

#include "account/account.h"
#include "game/character/character_data.h"
#include "net/client_socket.h"
#include "user/key_mapped/key_mapped_data.h"

namespace lonems::user {

namespace {

DamageSeeds MakeDamageSeeds() {
  thread_local std::mt19937 generator{std::random_device{}()};
  DamageSeeds seeds{};
  for (uint32_t& seed : seeds) {
    seed = static_cast<uint32_t>(generator());
  }
  return seeds;
}

}  // namespace

User::User(std::shared_ptr<net::ClientSocket> socket, const uint64_t session,
           account::Account account,
           std::unique_ptr<game::character::CharacterData> character_data,
           KeyMappedData key_mapped)
    : socket_(std::move(socket)),
      session_(session),
      character_id_(character_data->id()),
      account_(std::move(account)),
      character_data_(std::move(character_data)),
      key_mapped_(key_mapped),
      damage_seeds_(MakeDamageSeeds()) {}

// SetField bFieldKey as a counter that skips 0. Inferred, not traced.
uint8_t User::NextFieldKey() {
  ++field_key_;
  if (field_key_ == 0) {
    field_key_ = 1;
  }
  return field_key_;
}

void User::OnEnterField(game::field::Field& field, const uint32_t field_id,
                        const FieldPosition& position) {
  field_ = &field;
  position_ = position;
  last_shared_field_ = field_id;
  state_ = UserState::kInField;
}

void User::OnLeaveField() {
  field_ = nullptr;
  state_ = UserState::kInTransit;
}

std::unique_ptr<game::character::CharacterData> User::ReleaseCharacterData() {
  return std::move(character_data_);
}

}  // namespace lonems::user
