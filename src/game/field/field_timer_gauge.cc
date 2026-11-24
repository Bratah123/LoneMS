#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "game/field/encounter/encounter.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/field_instance.h"
#include "net/packets/field/field_packet.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::field {

namespace {

constexpr std::chrono::milliseconds kTimerGaugeMinResendLeft{1};
constexpr std::chrono::seconds kTimerGaugeEarlyTimeoutTolerance{2};
constexpr std::chrono::seconds kTimerGaugeLateTimeoutWindow{10};

}

size_t Field::ForceUserDeaths(const uint8_t effect,
                              const FieldClock::time_point now) {
  std::vector<uint32_t> victims;
  victims.reserve(user_pool_.users().size());
  for (const user::User* user : user_pool_.users()) {
    if (!user->dead()) {
      victims.push_back(user->character_id());
    }
  }
  size_t forced = 0;
  for (const uint32_t character_id : victims) {
    user::User* user = user_pool_.Find(character_id);
    if (user == nullptr || user->dead()) {
      continue;
    }
    ForceUserDeath(*user, effect, now);
    ++forced;
  }
  util::LogDebug("[Field {}] {} users forced to die (effect {})", field_id(),
                 forced, effect);
  return forced;
}

bool Field::OpenTimerGauge(const int32_t total_ms,
                           const FieldClock::time_point now) {
  if (total_ms <= 0) {
    return false;
  }
  timer_gauge_ = OpenTimerGaugeState{
      .end = now + std::chrono::milliseconds(total_ms),
      .total_ms = total_ms,
      .timed_out = {}};
  user_pool_.Broadcast(net::packets::field::TimerGauge(total_ms, total_ms));
  util::LogDebug("[Field {}] timer gauge open for {} ms", field_id(),
                 total_ms);
  return true;
}

void Field::CloseTimerGauge() {
  if (!timer_gauge_) {
    return;
  }
  timer_gauge_.reset();
  user_pool_.Broadcast(net::packets::field::DestroyTimerGauge());
  util::LogDebug("[Field {}] timer gauge closed", field_id());
}

void Field::OnTimerGaugeTimeout(const user::User& user,
                                const FieldClock::time_point now) {
  const uint32_t character_id = user.character_id();
  if (user.field() != this || !timer_gauge_ ||
      now + kTimerGaugeEarlyTimeoutTolerance < timer_gauge_->end ||
      now > timer_gauge_->end + kTimerGaugeLateTimeoutWindow ||
      std::ranges::contains(timer_gauge_->timed_out, character_id) ||
      timer_gauge_->timed_out.size() >= kMaxFieldInstanceMembers) {
    util::LogDebug("[Field {}] {} timer gauge timeout ignored", field_id(),
                   character_id);
    return;
  }
  timer_gauge_->timed_out.push_back(character_id);
  Encounter* encounter = running_encounter();
  if (encounter == nullptr) {
    return;
  }
  EncounterContext context(*instance_, now);
  encounter->OnTimerGaugeTimeout(context, character_id, field_id());
  static_cast<void>(instance_->DrainEncounterActions(now));
}

void Field::ShowInstanceClockArrow(const bool slow,
                                   const FieldClock::time_point now) {
  if (clock_end_ || instance_ == nullptr || empty()) {
    return;
  }
  const std::optional<FieldClock::time_point> end = instance_->clock_end();
  if (!end || *end <= now) {
    return;
  }
  user_pool_.Broadcast(net::packets::field::ClockWithArrow(
      slow, static_cast<int32_t>(
                std::chrono::ceil<std::chrono::seconds>(*end - now).count())));
}

void Field::SendTimerGaugeTo(user::User& user,
                             const FieldClock::time_point now) const {
  if (!timer_gauge_) {
    return;
  }
  const auto left =
      std::chrono::floor<std::chrono::milliseconds>(timer_gauge_->end - now);
  if (left < kTimerGaugeMinResendLeft) {
    return;
  }
  user.socket().SendPacket(net::packets::field::TimerGauge(
      timer_gauge_->total_ms, static_cast<int32_t>(left.count())));
}

}
