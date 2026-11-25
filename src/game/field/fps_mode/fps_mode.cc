#include "game/field/fps_mode/fps_mode.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/party_quest/party_quest.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "net/packets/user/fps_mode_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

using FpsClock = std::chrono::steady_clock;

namespace fps_packets = net::packets::user;

void AnswerFpsShot(const user::User& user, const bool accepted) {
  user.socket().SendPacket(fps_packets::ResultShootAttackInFpsMode(accepted));
}

}  // namespace

std::string_view FpsResultName(const FpsResult result) {
  switch (result) {
    case FpsResult::kWon:
      return "won";
    case FpsResult::kOutOfAmmo:
      return "outOfAmmo";
    case FpsResult::kExit:
      return "exit";
    case FpsResult::kTimeUp:
      return "timeUp";
  }
  return "unknown";
}

bool IsInFpsShotRect(const GunRect& rect, const int32_t cursor_x,
                     const int32_t cursor_y, const int32_t mob_x,
                     const int32_t mob_y) {
  return mob_x >= cursor_x + rect.left - kFpsHitSlack &&
         mob_x <= cursor_x + rect.right + kFpsHitSlack &&
         mob_y >= cursor_y + rect.top - kFpsHitSlack &&
         mob_y <= cursor_y + rect.bottom + kFpsHitSlack + kFpsMobBodyHeight;
}

size_t FpsModeState::SetGun(Field& field, GunSpec gun, const int32_t ammo,
                            const int32_t goal,
                            const FpsClock::time_point now) {
  gun.mob_count = std::clamp(gun.mob_count, 1, kMaxFpsShotMobs);
  gun.shoot_delay_ms = std::max(gun.shoot_delay_ms, 0);
  gun_ = std::move(gun);
  goal_ = std::max(goal, 0);
  shooters_.clear();
  const int32_t time_limit = field.field_template().time_limit();
  const std::optional<FpsClock::time_point> deadline =
      time_limit > 0 ? std::optional(now + std::chrono::seconds(time_limit))
                     : std::nullopt;
  for (const user::User* user : field.user_pool().users()) {
    shooters_.push_back({.character_id = user->character_id(),
                         .ammo = std::max(ammo, 0),
                         .kills = 0,
                         .last_shot = {},
                         .deadline = deadline});
    user->socket().SendPacket(fps_packets::UserCreateGun());
    user->socket().SendPacket(fps_packets::UserSetGun(*gun_));
    user->socket().SendPacket(fps_packets::UserSetAmmo(std::max(ammo, 0)));
  }
  if (time_limit > 0) {
    field.SetClock(time_limit, now);
  }
  util::LogInfo(
      "[Fps] field {} gun {} for {} users: {} bullets, {} mobs a shot, {} ms, "
      "goal {}, {} s",
      field.field_id(), gun_->name, shooters_.size(), ammo, gun_->mob_count,
      gun_->shoot_delay_ms, goal_, time_limit);
  return shooters_.size();
}

void FpsModeState::ClearGun(Field& field) {
  for (const Shooter& shooter : shooters_) {
    if (const user::User* user = field.user_pool().Find(shooter.character_id)) {
      user->socket().SendPacket(fps_packets::UserClearGun());
    }
  }
  shooters_.clear();
  gun_.reset();
}

FpsModeState::Shooter* FpsModeState::FindShooter(const uint32_t character_id) {
  const auto found =
      std::ranges::find(shooters_, character_id, &Shooter::character_id);
  return found != shooters_.end() ? &*found : nullptr;
}

int32_t FpsModeState::KillHitMobs(Field& field, user::User& user,
                                  const FpsShot& shot,
                                  const FpsClock::time_point now) const {
  if (!gun_) {
    return 0;
  }
  // A kill runs the death hooks, and a script there may clear or swap the gun
  const GunRect rect = gun_->rect;
  std::array<uint32_t, kMaxFpsShotMobs> seen{};
  size_t seen_count = 0;
  int32_t kills = 0;
  for (const FpsShotHit& hit : shot.hits()) {
    const std::span<const uint32_t> earlier = std::span(seen).first(seen_count);
    if (std::ranges::contains(earlier, hit.mob_id)) {
      util::LogWarn("[Fps] {} hit mob {} twice in one shot",
                    user.character_id(), hit.mob_id);
      continue;
    }
    seen[seen_count++] = hit.mob_id;
    const mob::Mob* mob = field.mob_pool().Find(hit.mob_id);
    if (mob == nullptr || mob->dead() ||
        mob->mob_template().damaged_by_mob() != 0) {
      util::LogDebug("[Fps] {} hit mob {}: gone, dead or not a target",
                     user.character_id(), hit.mob_id);
      continue;
    }
    if (!IsInFpsShotRect(rect, shot.cursor_x, shot.cursor_y, mob->x(),
                         mob->y())) {
      util::LogWarn(
          "[Fps] {} hit mob {} refused: cursor ({}, {}) rect {} {} {} {}, mob "
          "at ({}, {}) by the server, ({}, {}) by the client",
          user.character_id(), hit.mob_id, shot.cursor_x, shot.cursor_y,
          rect.left, rect.top, rect.right, rect.bottom, mob->x(), mob->y(),
          hit.x, hit.y);
      continue;
    }
    if (field.KillMob(user, hit.mob_id, now)) {
      ++kills;
    }
  }
  return kills;
}

void FpsModeState::OnShootAttack(Field& field, user::User& user,
                                 const FpsShot& shot,
                                 const FpsClock::time_point now) {
  Shooter* shooter = FindShooter(user.character_id());
  if (!gun_ || shooter == nullptr) {
    util::LogWarn("[Fps] {} shot in field {} with no gun", user.character_id(),
                  field.field_id());
    AnswerFpsShot(user, false);
    return;
  }
  if (std::cmp_greater(shot.hit_count, gun_->mob_count)) {
    util::LogWarn("[Fps] {} shot {} mobs, the gun hits {}", user.character_id(),
                  shot.hit_count, gun_->mob_count);
    AnswerFpsShot(user, false);
    return;
  }
  const std::chrono::milliseconds delay(gun_->shoot_delay_ms);
  if (shooter->ammo <= 0 ||
      (shooter->last_shot != FpsClock::time_point{} &&
       now - shooter->last_shot < delay - kFpsShootDelayTolerance)) {
    util::LogDebug("[Fps] {} shot refused: {} bullets, too soon after the last",
                   user.character_id(), shooter->ammo);
    AnswerFpsShot(user, false);
    return;
  }
  --shooter->ammo;
  shooter->last_shot = now;
  const uint32_t character_id = user.character_id();
  AnswerFpsShot(user, true);
  const int32_t kills = KillHitMobs(field, user, shot, now);
  shooter = FindShooter(character_id);
  if (shooter == nullptr) {
    return;
  }
  shooter->kills += kills;
  util::LogInfo(
      "[Fps] {} shot at ({}, {}): {} hits, {} kills, {} total, {} "
      "bullets left",
      character_id, shot.cursor_x, shot.cursor_y, shot.hit_count, kills,
      shooter->kills, shooter->ammo);
  const bool won = goal_ > 0 ? shooter->kills >= goal_
                             : shooter->kills > 0 && field.CountMobs(0) == 0;
  if (won) {
    Finish(field, user, FpsResult::kWon);
  } else if (shooter->ammo <= 0) {
    Finish(field, user, FpsResult::kOutOfAmmo);
  }
}

void FpsModeState::OnExitRequest(Field& field, user::User& user) {
  if (FindShooter(user.character_id()) == nullptr) {
    util::LogWarn("[Fps] {} asked to leave field {} with no gun",
                  user.character_id(), field.field_id());
    return;
  }
  Finish(field, user, FpsResult::kExit);
}

void FpsModeState::Update(Field& field, const FpsClock::time_point now) {
  for (size_t index = 0; index < shooters_.size();) {
    const Shooter& shooter = shooters_[index];
    user::User* user = field.user_pool().Find(shooter.character_id);
    if (user == nullptr) {
      shooters_.erase(shooters_.begin() + static_cast<std::ptrdiff_t>(index));
      continue;
    }
    if (shooter.deadline && now >= *shooter.deadline) {
      Finish(field, *user, FpsResult::kTimeUp);
      continue;
    }
    ++index;
  }
}

void FpsModeState::OnUserLeave(user::User& user) {
  const auto found =
      std::ranges::find(shooters_, user.character_id(), &Shooter::character_id);
  if (found == shooters_.end()) {
    return;
  }
  shooters_.erase(found);
  user.socket().SendPacket(fps_packets::UserClearGun());
}

void FpsModeState::Finish(Field& field, user::User& user,
                          const FpsResult result) {
  const auto found =
      std::ranges::find(shooters_, user.character_id(), &Shooter::character_id);
  if (found == shooters_.end()) {
    return;
  }
  const int32_t kills = found->kills;
  shooters_.erase(found);
  user.socket().SendPacket(fps_packets::UserClearGun());
  util::LogInfo("[Fps] {} in field {}: {} with {} kills", user.character_id(),
                field.field_id(), FpsResultName(result), kills);
  FieldInstance* instance = field.instance();
  InstancePartyQuestRequest request;
  request.kind = PartyQuestRequestKind::kSignal;
  request.signal.name = std::string(kSignalName);
  request.signal.character_id = user.character_id();
  request.signal.args[0] = std::string(FpsResultName(result));
  request.signal.args[1] = int64_t{kills};
  request.signal.arg_count = 2;
  if (instance == nullptr ||
      !instance->QueuePartyQuestRequest(std::move(request))) {
    util::LogWarn("[Fps] field {} has no run to take the outcome of {}",
                  field.field_id(), user.character_id());
  }
}

}  // namespace lonems::game::field
