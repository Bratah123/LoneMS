#ifndef LONEMS_SERVER_CLIENT_TABLE_H_
#define LONEMS_SERVER_CLIENT_TABLE_H_

#include <cstddef>
#include <memory>
#include <unordered_map>
#include <utility>

#include "net/client_socket.h"

namespace lonems::server {

template <typename Client>
class ClientTable {
 public:
  Client& Attach(net::ClientSocket& socket, std::shared_ptr<Client> client) {
    Client& attached = *client;
    socket.set_context(&attached);
    clients_.insert_or_assign(&socket, std::move(client));
    return attached;
  }

  std::shared_ptr<Client> Detach(net::ClientSocket& socket) {
    socket.set_context<Client>(nullptr);
    const auto node = clients_.extract(&socket);
    return node.empty() ? nullptr : std::move(node.mapped());
  }

  [[nodiscard]] size_t size() const { return clients_.size(); }

  template <typename Visit>
  void ForEach(const Visit& visit) const {
    for (const auto& [socket, client] : clients_) {
      visit(*client);
    }
  }

 private:
  std::unordered_map<const net::ClientSocket*, std::shared_ptr<Client>>
      clients_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CLIENT_TABLE_H_
