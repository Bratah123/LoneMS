#include "game/field/instance_lives.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/constants/boss/boss_constants.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/combat/user_combat.h"
#include "user/user.h"

namespace lonems::game::field {

namespace {

constexpr std::string_view kRemainLifeTotalKey = "TotalDeathCount";
constexpr std::string_view kRemainLifeDeathsKey = "DeathCount";

}  // namespace

InstanceLives::InstanceLives(InstanceLivesConfig config)
    : config_(std::move(config)) {}

bool InstanceLives::IsLivesField(const int32_t field_id) const {
  return std::ranges::contains(config_.field_ids, field_id);
}

const InstanceLivesRow* InstanceLives::FindRow(
    const uint32_t character_id) const {
  const std::span<const InstanceLivesRow> rows =
      std::span(rows_).first(row_count_);
  const auto found =
      std::ranges::find(rows, character_id, &InstanceLivesRow::character_id);
  return found == rows.end() ? nullptr : &*found;
}

InstanceLivesRow* InstanceLives::FindOrAddRow(
    const uint32_t character_id, const std::span<const uint32_t> members) {
  const std::span<InstanceLivesRow> rows = std::span(rows_).first(row_count_);
  if (const auto found = std::ranges::find(rows, character_id,
                                           &InstanceLivesRow::character_id);
      found != rows.end()) {
    return &*found;
  }
  if (row_count_ < rows_.size()) {
    rows_[row_count_] = InstanceLivesRow{.character_id = character_id};
    return &rows_[row_count_++];
  }
  const auto former =
      std::ranges::find_if(rows, [members](const InstanceLivesRow& row) {
        return !std::ranges::contains(members, row.character_id);
      });
  if (former == rows.end()) {
    return nullptr;
  }
  *former = InstanceLivesRow{.character_id = character_id};
  return &*former;
}

int32_t InstanceLives::Deaths(const uint32_t character_id) const {
  if (config_.pool == LivesPool::kShared) {
    return shared_deaths_;
  }
  const InstanceLivesRow* row = FindRow(character_id);
  return row == nullptr ? 0 : row->deaths;
}

int32_t InstanceLives::LivesLeft(const uint32_t character_id) const {
  return std::max(config_.count - Deaths(character_id), 0);
}

bool InstanceLives::IsOutOfLives(const uint32_t character_id) const {
  return Deaths(character_id) >= config_.count;
}

bool InstanceLives::AddDeath(const uint32_t character_id,
                             const std::span<const uint32_t> members) {
  if (config_.pool == LivesPool::kShared) {
    shared_deaths_ = std::min(shared_deaths_ + 1, config_.count);
    return true;
  }
  InstanceLivesRow* row = FindOrAddRow(character_id, members);
  if (row == nullptr) {
    return false;
  }
  row->deaths = std::min(row->deaths + 1, config_.count);
  return true;
}

void InstanceLives::SendDisplay(user::User& user) const {
  if (config_.display == LivesDisplay::kNone) {
    return;
  }
  const uint32_t character_id = user.character_id();
  if (config_.display == LivesDisplay::kRemainLife) {
    const int32_t deaths = Deaths(character_id);
    user.socket().SendPacket(net::packets::field::FieldValue(
        kRemainLifeTotalKey, std::to_string(config_.count)));
    user.socket().SendPacket(net::packets::field::FieldValue(
        kRemainLifeDeathsKey, std::to_string(deaths)));
    user.combat().set_death_count_ui(user::DeathCountUi{
        .kind = user::DeathCountUiKind::kRemainLife, .value = deaths});
    return;
  }
  const int32_t lives_left = std::clamp(LivesLeft(character_id), 0,
                                        constants::kMaxDeathCountInfoValue);
  user.socket().SendPacket(net::packets::field::DeathCountInfo(lives_left));
  user.combat().set_death_count_ui(user::DeathCountUi{
      .kind = user::DeathCountUiKind::kDeathCountInfo, .value = lives_left});
}

void InstanceLives::CloseDisplay(user::User& user) {
  if (user.combat().death_count_ui().kind ==
      user::DeathCountUiKind::kDeathCountInfo) {
    user.socket().SendPacket(
        net::packets::user::UserCloseUI(constants::kDeathCountInfoUiType));
    user.combat().set_death_count_ui({});
  }
}

}  // namespace lonems::game::field
