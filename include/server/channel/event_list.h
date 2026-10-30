#ifndef LONEMS_SERVER_CHANNEL_EVENT_LIST_H_
#define LONEMS_SERVER_CHANNEL_EVENT_LIST_H_

#include <cstdint>

#include "net/client_socket.h"

namespace lonems::server {

// LP 279 then LP 213 from game::event::kEventList. Must arrive before SetField
void SendEventList(net::ClientSocket& socket, int64_t now_unix_millis);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_EVENT_LIST_H_
