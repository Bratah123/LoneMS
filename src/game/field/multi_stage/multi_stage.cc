#include "game/field/multi_stage/multi_stage.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/pool/user_pool.h"
#include "net/client_socket.h"
#include "net/packets/field/multi_stage_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/item_info.h"

namespace lonems::game::field {

namespace {

using MultiStageClock = std::chrono::steady_clock;
namespace packets = net::packets::field;

std::string_view RewardWord(const MultiStageRewardType type) {
  switch (type) {
    case MultiStageRewardType::kExp:
      return packets::kMultiStageExpWord;
    case MultiStageRewardType::kItem:
      return packets::kMultiStageItemWord;
    case MultiStageRewardType::kExpItem:
      return packets::kMultiStageExpItemWord;
  }
  return packets::kMultiStageExpWord;
}

}  // namespace

std::optional<MultiStageRewardType> ParseMultiStageRewardType(
    const std::string_view word) {
  for (const MultiStageRewardType type :
       {MultiStageRewardType::kExp, MultiStageRewardType::kItem,
        MultiStageRewardType::kExpItem}) {
    if (RewardWord(type) == word) {
      return type;
    }
  }
  return std::nullopt;
}

int32_t MultiStageState::LiveCount(const Field& field) const {
  return std::min(static_cast<int32_t>(field.CountMobs(0)), gauge_max_);
}

void MultiStageState::SetStage(const Field& field, const uint16_t stage) {
  stage_ = stage;
  field.user_pool().Broadcast(
      packets::MultiStageSetStage(field.field_id(), stage_));
  util::LogInfo("[MultiStage] field {} instance {}: stage {}", field.field_id(),
                field.key().instance, stage_);
}

bool MultiStageState::SetGauge(const Field& field, const int32_t max,
                               const MultiStageClock::time_point now) {
  if (max != 0 && (max < kMultiStageMinGaugeMax ||
                   std::cmp_greater(max, kMaxSpawnedMobsPerField))) {
    return false;
  }
  gauge_max_ = max;
  full_since_.reset();
  SendGauge(field, LiveCount(field), now);
  return true;
}

MultiStageGauge MultiStageState::Gauge(
    const Field& field, const MultiStageClock::time_point now) const {
  MultiStageGauge gauge{.current = static_cast<int32_t>(field.CountMobs(0)),
                        .max = gauge_max_,
                        .full_seconds = 0};
  if (gauge_max_ > 0 && gauge.current >= gauge_max_ && full_since_) {
    gauge.full_seconds = static_cast<int32_t>(
        std::chrono::floor<std::chrono::seconds>(now - *full_since_).count());
  }
  return gauge;
}

bool MultiStageState::ShowReward(const Field& field, const user::User& user,
                                 const MultiStageRewardType type,
                                 const int64_t exp, const int32_t item_id) {
  if (user.field() != &field || exp < 0 || exp > kMultiStageMaxRewardExp ||
      item_id < 0 ||
      (item_id != 0 && wz::ItemInfo::Get().GetItem(item_id) == nullptr)) {
    return false;
  }
  auto& socket = user.socket();
  socket.SendPacket(net::packets::wvs_context::SessionValue(
      packets::kMultiStageExpKey, std::to_string(exp)));
  socket.SendPacket(net::packets::wvs_context::SessionValue(
      packets::kMultiStageItemKey, std::to_string(item_id)));
  socket.SendPacket(net::packets::wvs_context::SessionValue(
      packets::kMultiStageUiKey, RewardWord(type)));
  return true;
}

void MultiStageState::OnUserEnter(const Field& field,
                                  const user::User& user) const {
  user.socket().SendPacket(
      packets::MultiStageSetStage(field.field_id(), stage_));
  user.socket().SendPacket(
      packets::MultiStageSetMonsterGauge(gauge_max_, LiveCount(field)));
}

void MultiStageState::Update(const Field& field,
                             const MultiStageClock::time_point now) {
  if (gauge_max_ <= 0) {
    return;
  }
  if (std::cmp_greater_equal(field.CountMobs(0), gauge_max_)) {
    if (!full_since_) {
      full_since_ = now;
    }
  } else {
    full_since_.reset();
  }
  const int32_t current = LiveCount(field);
  if (current != gauge_sent_ && now - sent_at_ >= kMultiStageGaugeInterval) {
    SendGauge(field, current, now);
  }
}

void MultiStageState::SendGauge(const Field& field, const int32_t current,
                                const MultiStageClock::time_point now) {
  gauge_sent_ = current;
  sent_at_ = now;
  field.user_pool().Broadcast(
      packets::MultiStageSetMonsterGauge(gauge_max_, current));
}

}  // namespace lonems::game::field
