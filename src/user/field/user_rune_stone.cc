#include "user/field/user_rune_stone.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <format>
#include <optional>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/constants/field/rune_stone_constants.h"
#include "game/field/field.h"
#include "game/field/pool/rune_stone_pool.h"
#include "game/stat/secondary_stat.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/user/user_remote_packet.h"
#include "user/quest/user_quests.h"
#include "user/script/user_conversation.h"
#include "user/social/user_mini_room.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/rune_stone_info.h"

namespace lonems::user {

std::chrono::milliseconds UserRuneStone::GetRuneStoneWait(
    const std::chrono::steady_clock::time_point now) const {
  std::chrono::milliseconds wait{};
  if (const int64_t used = user_.character_data().ex().rune_use_date;
      used > 0) {
    const int64_t ready =
        used + std::chrono::duration_cast<std::chrono::milliseconds>(
                   game::constants::kRuneStoneCooltime)
                   .count();
    wait = std::chrono::milliseconds(
        std::max<int64_t>(ready - util::NowUnixMillis(), 0));
  }
  if (rune_stone_use_.retry_until > now) {
    wait = std::max(wait, std::chrono::duration_cast<std::chrono::milliseconds>(
                              rune_stone_use_.retry_until - now));
  }
  return wait;
}

void UserRuneStone::ResetRuneStoneWait() {
  if (user_.character_data().ex().rune_use_date != 0) {
    user_.mutable_character_data().mutable_ex().rune_use_date = 0;
    user_.MarkDirty();
  }
  rune_stone_use_.retry_until = {};
}

game::rune_stone::RuneResultType UserRuneStone::CheckRuneStoneUse(
    const game::rune_stone::RuneStoneUseRequest& request,
    const std::chrono::steady_clock::time_point now) const {
  using game::rune_stone::RuneResultType;
  const game::field::RuneStonePool& pool = user_.field()->rune_stone_pool();
  const game::rune_stone::RuneStone* stone = pool.stone();
  if (stone == nullptr || request.index != game::rune_stone::kRuneStoneSlot ||
      request.type != std::to_underlying(stone->type)) {
    return RuneResultType::kDataMissMatch;
  }
  if (user_.dead() || user_.mini_room().mini_room_sn() != 0 ||
      user_.conversation().handle().has_value() ||
      user_.buffs().temporary_stats().GetValue(
          game::stat::CharacterTemporaryStat::kMorph) > 0 ||
      game::rune_stone::IsOnLadderOrRope(user_.field()->field_template(),
                                         user_.position().x, user_.position().y,
                                         user_.position().foothold)) {
    return RuneResultType::kCanNotUse;
  }
  if (std::abs(user_.position().x - stone->x) >
          game::constants::kRuneStoneUseRangeX ||
      std::abs(user_.position().y - stone->y) >
          game::constants::kRuneStoneUseRangeY) {
    return RuneResultType::kDataMissMatch;
  }
  const game::rune_stone::RuneStonePrompt* prompt = pool.prompt();
  if (prompt != nullptr && prompt->character_id == user_.character_id()) {
    return RuneResultType::kSuccess;
  }
  if (prompt != nullptr) {
    return RuneResultType::kPreoccupied;
  }
  if (GetRuneStoneWait(now) > std::chrono::milliseconds::zero()) {
    return RuneResultType::kWaitToUseRune;
  }
  const int32_t level = user_.character_data().character_stat().level;
  if (level < wz::RuneStoneInfo::Get().min_level() ||
      level + game::constants::kRuneStoneLevelGap < pool.mob_level()) {
    return RuneResultType::kUnderRequiredLevel;
  }
  return RuneResultType::kSuccess;
}

void UserRuneStone::OnRuneStoneUseRequest(
    const std::optional<game::rune_stone::RuneStoneUseRequest> request,
    const std::chrono::steady_clock::time_point now) const {
  using game::rune_stone::RuneResultType;
  const RuneResultType result = request && user_.field() != nullptr
                                    ? CheckRuneStoneUse(*request, now)
                                    : RuneResultType::kDataMissMatch;
  const std::chrono::milliseconds remain =
      result == RuneResultType::kWaitToUseRune
          ? GetRuneStoneWait(now)
          : std::chrono::milliseconds::zero();
  user_.socket().SendPacket(
      net::packets::user::RuneStoneUseAck(result, remain));
  if (result != RuneResultType::kSuccess) {
    util::LogDebug("[Rune] {} use refused with result {}", user_.character_id(),
                   std::to_underlying(result));
    return;
  }
  game::field::RuneStonePool& pool = user_.field()->rune_stone_pool();
  const game::rune_stone::RuneStonePrompt* prompt = pool.prompt();
  if (prompt != nullptr && prompt->character_id == user_.character_id()) {
    return;
  }
  pool.HoldPrompt(user_.character_id(), now);
  BroadcastRuneStoneAction(false);
  util::LogDebug("[Rune] {} started the prompt in field {}",
                 user_.character_id(), user_.field()->field_id());
}

void UserRuneStone::OnRuneStoneSkillRequest(
    const bool success, const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr) {
    return;
  }
  game::field::RuneStonePool& pool = user_.field()->rune_stone_pool();
  const game::rune_stone::RuneStonePrompt* prompt = pool.prompt();
  const game::rune_stone::RuneStone* stone = pool.stone();
  if (prompt == nullptr || prompt->character_id != user_.character_id() ||
      stone == nullptr) {
    util::LogDebug("[Rune] {} prompt result dropped: holds no prompt",
                   user_.character_id());
    return;
  }
  const bool too_fast = success && now - prompt->started <
                                       game::constants::kRuneStoneMinPromptTime;
  if (too_fast) {
    util::LogWarn("[Rune] {} prompt too fast", user_.character_id());
  }
  if (!success || too_fast) {
    pool.ReleasePrompt(user_.character_id());
    BroadcastRuneStoneAction(true);
    rune_stone_use_.retry_until = now + game::constants::kRuneStoneRetryDelay;
    return;
  }
  LiberateRuneStone(stone->type, now);
}

void UserRuneStone::OnRuneStonePromptExpired(
    const std::chrono::steady_clock::time_point now) {
  user_.socket().SendPacket(net::packets::user::ResetRuneStoneAction());
  BroadcastRuneStoneAction(true);
  rune_stone_use_.retry_until = now + game::constants::kRuneStoneRetryDelay;
  util::LogDebug("[Rune] {} prompt timed out", user_.character_id());
}

void UserRuneStone::CancelRuneStoneUse() {
  user_.mutable_character_data().set_liberated_rune_skill_id(0);
  rune_stone_use_.attack_until = {};
  if (user_.field() == nullptr ||
      !user_.field()->rune_stone_pool().ReleasePrompt(user_.character_id())) {
    return;
  }
  user_.socket().SendPacket(net::packets::user::ResetRuneStoneAction());
  BroadcastRuneStoneAction(true);
}

bool UserRuneStone::TakeRuneStoneAttack(
    const int32_t skill_id, const std::chrono::steady_clock::time_point now) {
  if (user_.character_data().liberated_rune_skill_id() != skill_id ||
      now > rune_stone_use_.attack_until) {
    return false;
  }
  user_.mutable_character_data().set_liberated_rune_skill_id(0);
  rune_stone_use_.attack_until = {};
  return true;
}

void UserRuneStone::LiberateRuneStone(
    const game::rune_stone::RuneStoneType type,
    const std::chrono::steady_clock::time_point now) {
  user_.field()->rune_stone_pool().Remove(user_.character_id(), now,
                                          user_.field()->user_pool(),
                                          user_.field()->rng());
  BroadcastRuneStoneAction(true);
  user_.mutable_character_data().mutable_ex().rune_use_date =
      util::NowUnixMillis();
  user_.MarkDirty();
  const game::rune_stone::RuneStoneBuff buff =
      game::rune_stone::MakeRuneStoneBuff(
          type, game::stat::TemporaryStatClock::now());
  if (buff.count > 0) {
    user_.buffs().SetTemporaryStat(buff.entries());
  }
  if (const int32_t attack = game::rune_stone::GetRuneStoneAttackSkill(type);
      attack != 0) {
    user_.mutable_character_data().set_liberated_rune_skill_id(attack);
    rune_stone_use_.attack_until =
        now + game::constants::kRuneStoneAttackWindow;
    user_.socket().SendPacket(net::packets::user::RuneStoneSkillAck(type));
  }
  util::LogInfo("[Rune] {} liberated {} in field {}", user_.character_id(),
                game::rune_stone::RuneStoneTypeName(type),
                user_.field()->field_id());
}

void UserRuneStone::BroadcastRuneStoneAction(const bool end) const {
  if (user_.field() == nullptr) {
    return;
  }
  const int32_t vehicle =
      game::stat::IsWildhunterJaguarVehicle(user_.buffs().temporary_stats()) ||
              game::stat::IsMechanicVehicle(user_.buffs().temporary_stats())
          ? user_.buffs().temporary_stats().GetValue(
                game::stat::CharacterTemporaryStat::kRideVehicle)
          : game::rune_stone::kNoRuneVehicle;
  user_.field()->user_pool().Broadcast(
      net::packets::user_remote::UserRuneStoneAction(user_.character_id(), end,
                                                     vehicle),
      &user_);
}

void UserRuneStone::OnLeaveField() { rune_stone_use_.attack_until = {}; }

UserRuneStone::UserRuneStone(User& user) : user_(user) {}

}  // namespace lonems::user
