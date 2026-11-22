#include <chrono>
#include <cstdint>
#include <utility>

#include "game/field/field.h"
#include "game/profession/gather.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "net/packets/user/gather_packet.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::user {

namespace {

constexpr UserActivities kGatherRequestBlockers{
    UserActivity::kShop,          UserActivity::kTrunk,
    UserActivity::kTrunkMove,     UserActivity::kMiniRoom,
    UserActivity::kMiniRoomSave,  UserActivity::kRewardBoxClaim,
    UserActivity::kDirectionMode, UserActivity::kInGameDirectionMode,
    UserActivity::kStoreBank,     UserActivity::kGachapon};

// CUserRemote::OnGatherActionSet 0x1570B30 plays the act of a gather vehicle
int32_t GatherVehicleId(const game::stat::TemporaryStats& temporary) {
  if (!game::stat::IsMechanicVehicle(temporary) &&
      !game::stat::IsWildhunterJaguarVehicle(temporary)) {
    return 0;
  }
  return temporary.GetValue(game::stat::CharacterTemporaryStat::kRideVehicle);
}

}  // namespace

// CUserLocal::SendGatherRequest 0x149BDE0
void User::OnGatherRequest(const uint32_t reactor_object_id,
                           const std::chrono::steady_clock::time_point now) {
  using net::packets::gather::GatherResult;
  GatherResult result = GatherResult::kSilent;
  if (field_ != nullptr && !profession_state_.gather && !dead() &&
      !Busy(kGatherRequestBlockers)) {
    result = field_->StartGather(*this, reactor_object_id, now);
  }
  socket_->SendPacket(
      net::packets::gather::GatherRequestResult(reactor_object_id, result));
  if (result != GatherResult::kStart || !profession_state_.gather) {
    util::LogInfo("[Gather] {} request for reactor {} answered {}",
                  character_id(), reactor_object_id,
                  std::to_underlying(result));
    return;
  }
  field_->user_pool().Broadcast(
      net::packets::gather::GatherActionSetStart(
          character_id(), profession_state_.gather->tool_item_id,
          GatherVehicleId(temporary_stats_)),
      this);
}

void User::OnGatherEnd(const uint32_t reactor_object_id,
                       const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || !profession_state_.gather ||
      profession_state_.gather->reactor_object_id != reactor_object_id) {
    return;
  }
  field_->EndGather(*this, reactor_object_id, now);
}

}  // namespace lonems::user
