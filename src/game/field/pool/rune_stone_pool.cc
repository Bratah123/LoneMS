#include "game/field/pool/rune_stone_pool.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <span>

#include "game/constants/field/rune_stone_constants.h"
#include "game/field/field_state.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/rune_stone/rune_stone.h"
#include "net/packets/field/rune_stone_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/field_info.h"

namespace lonems::game::field {

void RuneStonePool::Init(const wz::FieldTemplate& field_template,
                         const MobPool& mobs, const bool instance) {
  field_template_ = &field_template;
  field_ = rune_stone::CheckRuneStoneField(field_template, mobs, instance);
}

void RuneStonePool::Place(const rune_stone::RuneStone& stone,
                          const UserPool& users) {
  // OnRuneStoneAppear 0xC3B730 keeps the old type's sprite shown
  if (stone_) {
    users.Broadcast(net::packets::rune_stone::RuneStoneDisappear(
        rune_stone::kRuneStoneSlot, rune_stone::kNoRuneStoneLiberator));
  }
  stone_ = stone;
  prompt_.reset();
  next_spawn_.reset();
  users.Broadcast(net::packets::rune_stone::RuneStoneAppear(
      rune_stone::kRuneStoneSlot, stone));
  users.Broadcast(net::packets::wvs_context::ProgressMessageFont(
      {.font_name_type = rune_stone::kRuneStoneAppearFontNameType,
       .font_size = rune_stone::kRuneStoneAppearFontSize,
       .font_color_type = rune_stone::kRuneStoneAppearFontColorType,
       .fade_out_delay = rune_stone::kRuneStoneMessageFadeOutDelay},
      rune_stone::kRuneStoneAppearMessage));
}

bool RuneStonePool::Remove(const uint32_t character_id,
                           const RuneStoneClock::time_point now,
                           const UserPool& users, util::Rng* rng) {
  if (!stone_) {
    return false;
  }
  stone_.reset();
  prompt_.reset();
  users.Broadcast(net::packets::rune_stone::RuneStoneDisappear(
      rune_stone::kRuneStoneSlot, character_id));
  ArmSpawn(now, rng);
  return true;
}

void RuneStonePool::SendEnterField(const user::User& user) const {
  if (stone_) {
    user.socket().SendPacket(
        net::packets::rune_stone::RuneStoneClearAndAllRegister(
            std::span(&*stone_, 1)));
  }
}

std::optional<uint32_t> RuneStonePool::Update(
    const RuneStoneClock::time_point now, const UserPool& users,
    util::Rng* rng) {
  std::optional<uint32_t> expired;
  if (prompt_ && now >= prompt_->deadline) {
    expired = prompt_->character_id;
    prompt_.reset();
  }
  if (!field_.enabled || stone_ || field_template_ == nullptr ||
      rng == nullptr) {
    return expired;
  }
  if (!next_spawn_) {
    ArmSpawn(now, rng);
    return expired;
  }
  if (now < *next_spawn_) {
    return expired;
  }
  if (!Spawn(users, *rng)) {
    ArmSpawn(now, rng);
  }
  return expired;
}

void RuneStonePool::SpawnIfMissing(const UserPool& users, util::Rng* rng) {
  if (!field_.enabled || stone_ || field_template_ == nullptr ||
      rng == nullptr) {
    return;
  }
  Spawn(users, *rng);
}

void RuneStonePool::HoldPrompt(const uint32_t character_id,
                               const RuneStoneClock::time_point now) {
  prompt_ = rune_stone::RuneStonePrompt{
      .character_id = character_id,
      .started = now,
      .deadline = now + constants::kRuneStonePromptTime};
}

bool RuneStonePool::ReleasePrompt(const uint32_t character_id) {
  if (!prompt_ || prompt_->character_id != character_id) {
    return false;
  }
  prompt_.reset();
  return true;
}

void RuneStonePool::ArmSpawn(const RuneStoneClock::time_point now,
                             util::Rng* rng) {
  if (!field_.enabled) {
    next_spawn_.reset();
    return;
  }
  const auto low = std::chrono::duration_cast<std::chrono::seconds>(
                       constants::kRuneStoneSpawnDelayMin)
                       .count();
  const auto high = std::chrono::duration_cast<std::chrono::seconds>(
                        constants::kRuneStoneSpawnDelayMax)
                        .count();
  const int64_t delay =
      rng != nullptr
          ? rng->NextInt(static_cast<int32_t>(low), static_cast<int32_t>(high))
          : low;
  next_spawn_ = now + std::chrono::seconds(delay);
}

bool RuneStonePool::Spawn(const UserPool& users, util::Rng& rng) {
  const std::optional<FieldPoint> point =
      rune_stone::PickRuneStonePoint(*field_template_, rng);
  if (!point) {
    return false;
  }
  const rune_stone::RuneStone stone{
      .type = static_cast<rune_stone::RuneStoneType>(
          rng.NextInt(0, rune_stone::kRuneStoneTypeCount - 1)),
      .x = point->x,
      .y = point->y,
      .flip = rng.NextInt(0, 1) != 0};
  Place(stone, users);
  util::LogInfo("[Rune] field {} spawned {} at ({}, {})",
                field_template_->field_id(),
                rune_stone::RuneStoneTypeName(stone.type), stone.x, stone.y);
  return true;
}

}  // namespace lonems::game::field
