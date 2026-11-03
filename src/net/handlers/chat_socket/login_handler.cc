#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/chat/chat_server.h"
#include "util/log.h"

namespace lonems::server {

// CChatSocket::SendLogin 0x601810: CNP 1, answered by LNP 1
LONEMS_PACKET_HANDLER(ChatServer, opcode::ChatClient::kLoginRequest) {
  ChatLoginRequest request;
  if (!request.Decode(packet)) {
    util::LogWarn("[{}] {} sent a malformed chat login.", server.name(),
                  client.socket().address());
    server.RefuseLogin(client);
    return;
  }
  server.Login(client, request);
}

// CChatSocket::OnAliveReq 0x6031C0 answers LNP 13 with an empty CNP 14
LONEMS_PACKET_HANDLER(ChatServer, opcode::ChatClient::kAliveAck) {}

}  // namespace lonems::server
