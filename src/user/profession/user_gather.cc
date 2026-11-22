#include <chrono>
#include <cstdint>
#include <utility>

#include "game/field/field.h"
#include "game/profession/gather.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "net/packets/user/gather_packet.h"
#include "user/profession/user_profession.h"
#include "user/stat/user_buffs.h"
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
void UserProfession::OnGatherRequest(
    const uint32_t reactor_object_id,
    const std::chrono::steady_clock::time_point now) {
  using net::packets::gather::GatherResult;
  GatherResult result = GatherResult::kSilent;
  if (user_.field() != nullptr && !profession_state_.gather && !user_.dead() &&
      !user_.Busy(kGatherRequestBlockers)) {
    result = user_.field()->StartGather(user_, reactor_object_id, now);
  }
  user_.socket().SendPacket(
      net::packets::gather::GatherRequestResult(reactor_object_id, result));
  if (result != GatherResult::kStart || !profession_state_.gather) {
    util::LogInfo("[Gather] {} request for reactor {} answered {}",
                  user_.character_id(), reactor_object_id,
                  std::to_underlying(result));
    return;
  }
  user_.field()->user_pool().Broadcast(
      net::packets::gather::GatherActionSetStart(
          user_.character_id(), profession_state_.gather->tool_item_id,
          GatherVehicleId(user_.buffs().mutable_temporary_stats())),
      &user_);
}

void UserProfession::OnGatherEnd(
    const uint32_t reactor_object_id,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || !profession_state_.gather ||
      profession_state_.gather->reactor_object_id != reactor_object_id) {
    return;
  }
  user_.field()->EndGather(user_, reactor_object_id, now);
}

}  // namespace lonems::user
