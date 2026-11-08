#ifndef LONEMS_SERVER_LOGIN_LOGIN_CLIENT_H_
#define LONEMS_SERVER_LOGIN_LOGIN_CLIENT_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>

#include "account/account.h"
#include "client/client_environment.h"
#include "client/client_identity.h"
#include "net/client_socket.h"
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
  SessionId session = 0;
};

using LoginState = std::variant<LoginConnected, LoginAuthenticated,
                                LoginPinAccepted, LoginMigrating>;

// The one asynchronous request a login client waits on, by its CP
enum class LoginRequest : uint8_t {
  kCheckPassword,
  kSetGender,
  kCheckPinCode,
  kUpdatePinCode,
  kSelectWorld,
  kCheckDuplicatedId,
  kCreateNewCharacter,
  kSelectCharacter,
  kDeleteCharacter,
  kReservedDeleteCharacterConfirm,
  kReservedDeleteCharacterCancel,
};

struct CheckPasswordInfo {
  uint32_t game_room_client = 0;
  uint8_t start_mode = 0;
  int32_t ui_wnd_z0 = 0;
};

// CLogin::SendSelectCharPacket 0x9DA9B0: GetMacAddressByNetbios, AdaptersInfo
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

  [[nodiscard]] bool request_pending() const {
    return pending_request_.has_value();
  }
  [[nodiscard]] std::optional<LoginRequest> pending_request() const {
    return pending_request_;
  }
  void BeginRequest(LoginRequest request);
  // Logs a request that is not the pending one, then clears it anyway
  void EndRequest(LoginRequest request);

  [[nodiscard]] const client::ClientIdentity& client_identity() const {
    return client_identity_;
  }
  void set_client_key(const client::ClientKey& key) {
    client_identity_.client_key = key;
  }
  void set_machine_id(const client::MachineId& machine_id) {
    client_identity_.machine_id = machine_id;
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

  // CP 61 at most once per CUICharacterCard::SaveDeck interval
  [[nodiscard]] bool TryUpdateCharacterCard(
      std::chrono::steady_clock::time_point now);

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
  std::optional<LoginRequest> pending_request_;
  client::ClientIdentity client_identity_;
  CheckPasswordInfo check_password_info_;
  SelectCharacterInfo select_character_info_;
  client::ClientEnvironment client_environment_;
  std::optional<std::chrono::steady_clock::time_point>
      last_character_card_update_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_LOGIN_LOGIN_CLIENT_H_
