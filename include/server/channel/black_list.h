#ifndef LONEMS_SERVER_CHANNEL_BLACK_LIST_H_
#define LONEMS_SERVER_CHANNEL_BLACK_LIST_H_

#include <string_view>

#include "user/user_fwd.h"

namespace lonems::server {

class ChannelServer;

// CP 480 add: looks the name up in the user's world, then answers LP 333
void RequestBlackListInsert(ChannelServer& server, user::User& user,
                            std::string_view target_ign);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_BLACK_LIST_H_
