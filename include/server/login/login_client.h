#ifndef LONEMS_SERVER_LOGIN_LOGIN_CLIENT_H_
#define LONEMS_SERVER_LOGIN_LOGIN_CLIENT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>

#include "account/account.h"
#include "client/client_environment.h"
#include "net/client_socket.h"
#include "net/packets/login_packet.h"
#include "server/migration/account_sessions.h"
#include "world/world_id.h"

namespace lonems::server {

struct LoginConnected {};

struct LoginAuthenticated {
  account::Account account;
  bool pin_change_allowed = false;
};

inline constexpr size_t kSelectWorldAddressLength = 4;

struct SelectWorldInfo {
  uint8_t select_type = 0;
  world::WorldId world_id{};
  uint8_t channel_id = 0;
  std::array<uint8_t, kSelectWorldAddressLength> local_address{};
};

struct LoginPinAccepted {
  account::Account account;
  std::optional<SelectWorldInfo> select_world = std::nullopt;
};

struct LoginMigrating {
  uint32_t account_id = 0;
  uint32_t character_id = 0;
};

using LoginState = std::variant<LoginConnected, LoginAuthenticated,
                                LoginPinAccepted, LoginMigrating>;

inline constexpr size_t kMachineIdLength = 16;
using MachineId = std::array<uint8_t, kMachineIdLength>;

struct CheckPasswordInfo {
  MachineId machine_id{};
  uint32_t game_room_client = 0;
  uint8_t start_mode = 0;
  int32_t ui_wnd_z0 = 0;
};

// CLogin::SendSelectCharPacket 0x9DA9B0: sub_9D2820 and sub_9D2A00 strings.
struct SelectCharacterInfo {
  uint32_t character_id = 0;
  std::string mac_addresses;
  std::string hardware_id;
};

class LoginClient : public std::enable_shared_from_this<LoginClient> {
 public:
  explicit LoginClient(std::shared_ptr<net::ClientSocket> socket)
      : socket_(std::move(socket)) {}

  [[nodiscard]] net::ClientSocket& socket() const { return *socket_; }

  [[nodiscard]] LoginState& state() { return state_; }
  [[nodiscard]] const LoginState& state() const { return state_; }
  [[nodiscard]] account::Account* account();
  [[nodiscard]] const account::Account* account() const;

  [[nodiscard]] std::optional<SessionId> session() const { return session_; }
  void set_session(const std::optional<SessionId> session) {
    session_ = session;
  }

  [[nodiscard]] bool request_pending() const { return request_pending_; }
  void set_request_pending(bool pending) { request_pending_ = pending; }

  [[nodiscard]] const net::packets::login::ClientKey& client_key() const {
    return client_key_;
  }
  void set_client_key(const net::packets::login::ClientKey& key) {
    client_key_ = key;
  }

  [[nodiscard]] const CheckPasswordInfo& check_password_info() const {
    return check_password_info_;
  }
  void set_check_password_info(const CheckPasswordInfo& info) {
    check_password_info_ = info;
  }

  [[nodiscard]] const SelectCharacterInfo& select_character_info() const {
    return select_character_info_;
  }
  void set_select_character_info(SelectCharacterInfo info) {
    select_character_info_ = std::move(info);
  }

  [[nodiscard]] const client::ClientEnvironment& client_environment() const {
    return client_environment_;
  }
  void set_client_environment(client::ClientEnvironment environment) {
    client_environment_ = std::move(environment);
  }

 private:
  std::shared_ptr<net::ClientSocket> socket_;
  LoginState state_;
  std::optional<SessionId> session_;
  bool request_pending_ = false;
  net::packets::login::ClientKey client_key_{};
  CheckPasswordInfo check_password_info_;
  SelectCharacterInfo select_character_info_;
  client::ClientEnvironment client_environment_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_LOGIN_LOGIN_CLIENT_H_
