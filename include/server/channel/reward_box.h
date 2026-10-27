#ifndef LONEMS_SERVER_CHANNEL_REWARD_BOX_H_
#define LONEMS_SERVER_CHANNEL_REWARD_BOX_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "game/reward_box/reward_box.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::server {

class ChannelServer;

// Why a reward cannot go in the box, nullopt when it can
[[nodiscard]] std::optional<std::string_view> CheckRewardBoxItem(
    const game::reward_box::RewardBoxItem& item);

// Loads the rows the user may claim and sends LP 353 when there are any
void LoadRewardBox(ChannelServer& server, user::User& user);

// Stores a checked reward for the user and shows it once it is saved
void GiveRewardBox(ChannelServer& server, user::User& user,
                   game::reward_box::RewardBoxItem item);

// CP 919. An accept always answers LP 353, a decline is only logged
void OnRewardRequest(ChannelServer& server, user::User& user, uint32_t sn,
                     game::reward_box::RewardRequestMode mode);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_REWARD_BOX_H_
