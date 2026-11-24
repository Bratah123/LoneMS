#ifndef LONEMS_SERVER_CHANNEL_USER_RENAME_H_
#define LONEMS_SERVER_CHANNEL_USER_RENAME_H_

#include <cstdint>
#include <string_view>

#include "user/user_fwd.h"

namespace lonems::server {

class ChannelServer;

void RequestCharacterRename(ChannelServer& server, user::User& user,
                            std::string_view name, int32_t donation_cost);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_USER_RENAME_H_
