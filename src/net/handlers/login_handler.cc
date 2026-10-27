#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "account/account.h"
#include "db/account_repository.h"
#include "db/character_repository.h"
#include "db/connection.h"
#include "game/character/character_data.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/login_packet.h"
#include "server/login_client.h"
#include "server/login_server.h"
#include "server/server_config.h"
#include "util/log.h"
#include "util/password_hash.h"
#include "util/time.h"
#include "world/world.h"

namespace lonems::server {

namespace {

namespace login = net::packets::login;

constexpr std::string_view kServerName = "LoginServer";
constexpr size_t kMinPasswordLength = 4;
constexpr size_t kMaxPasswordLength = 64;
constexpr size_t kMinPinLength = 4;
constexpr size_t kMaxPinLength = 8;
constexpr uint8_t kCheckPinCodeCancel = 0;
constexpr uint8_t kCheckPinCodeChange = 2;
constexpr uint8_t kCheckPinCodeStatusRequest = 1;

struct PasswordCheck {
  login::CheckPasswordResultCode code =
      login::CheckPasswordResultCode::kSystemError;
  std::optional<db::Account> account = std::nullopt;
};

bool IsValidAccountName(std::string_view name) {
  return !name.empty() && name.size() <= db::kAccountNameLength &&
         std::ranges::all_of(name, [](char c) {
           return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
         });
}

bool IsValidPassword(std::string_view password) {
  return password.size() >= kMinPasswordLength &&
         password.size() <= kMaxPasswordLength;
}

bool IsValidPin(std::string_view pin) {
  return pin.size() >= kMinPinLength && pin.size() <= kMaxPinLength &&
         std::ranges::all_of(pin, [](char c) {
           return std::isdigit(static_cast<unsigned char>(c)) != 0;
         });
}

login::ClientKey MakeClientKey() {
  std::random_device device;
  login::ClientKey key{};
  for (uint8_t& byte : key) {
    byte = static_cast<uint8_t>(device());
  }
  return key;
}

// Each character gets only its own equipped items, pets and QuestEx rows.
std::vector<game::character::CharacterData> MakeCharacterList(
    const db::CharacterLookRows& looks, int64_t account_last_logout) {
  std::vector<game::character::CharacterData> characters;
  characters.reserve(looks.characters.size());
  for (const db::Character& character : looks.characters) {
    const auto items = std::ranges::equal_range(looks.items, character.id, {},
                                                &db::Item::character_id);
    const auto quests =
        std::ranges::equal_range(looks.quest_records_ex, character.id, {},
                                 &db::QuestRecordEx::character_id);
    characters.push_back(game::character::CharacterData::FromRows(
        character, items, {}, {}, quests, account_last_logout));
  }
  return characters;
}

login::LoginOpt LoginOptFor(const account::Account& account) {
  if (!kEnablePic) {
    return login::LoginOpt::kNoPic;
  }
  return account.has_pic() ? login::LoginOpt::kEnterPic
                           : login::LoginOpt::kRegisterPic;
}

db::Result<std::optional<db::Account>> FindOrRegisterAccount(
    db::Connection& connection, std::string_view name,
    std::string_view password) {
  auto found = db::FindAccountByName(connection, name);
  if (!found || found->has_value() || !kAutoRegister) {
    return found;
  }
  const std::string password_hash = util::HashPassword(password);
  if (password_hash.empty()) {
    return std::unexpected(db::DbError{.message = "password hashing failed"});
  }
  auto created =
      db::CreateAccount(connection, name, password_hash, util::NowUnixMillis());
  if (!created && !created.error().IsDuplicateKey()) {
    return std::unexpected(std::move(created.error()));
  }
  return db::FindAccountByName(connection, name);
}

db::Result<PasswordCheck> CheckPassword(db::Connection& connection,
                                        const std::string& name,
                                        const std::string& password,
                                        const std::string& ip) {
  auto found = FindOrRegisterAccount(connection, name, password);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  if (!found->has_value()) {
    return PasswordCheck{.code =
                             login::CheckPasswordResultCode::kNotRegistered};
  }
  db::Account& row = found->value();
  if (!util::VerifyPassword(row.password_hash.view(), password)) {
    return PasswordCheck{
        .code = login::CheckPasswordResultCode::kIncorrectPassword};
  }
  const int64_t now = util::NowUnixMillis();
  if (row.block_reason != 0 && row.block_expire > now) {
    return PasswordCheck{.code = login::CheckPasswordResultCode::kBlocked,
                         .account = row};
  }
  if (auto status = db::UpdateAccountLastLogin(connection, row.id, ip, now);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  row.last_login_at = now;
  return PasswordCheck{.code = login::CheckPasswordResultCode::kSuccess,
                       .account = row};
}

void ResetLogin(LoginServer& server, LoginClient& client) {
  if (const account::Account* account = client.account()) {
    server.ReleaseAccount(account->id());
  }
  client.state() = LoginConnected{};
}

void OnPasswordChecked(LoginServer& server, LoginClient& client,
                       db::Result<PasswordCheck> result) {
  net::ClientSocket& socket = client.socket();
  client.set_request_pending(false);
  if (!result) {
    util::LogError("[LoginServer] Login check for {} failed: {} ({})",
                   socket.address(), result.error().message,
                   result.error().code);
    socket.SendPacket(login::CheckPasswordResult(
        login::CheckPasswordResultCode::kSystemError));
    return;
  }
  if (!result->account) {
    socket.SendPacket(login::CheckPasswordResult(result->code));
    return;
  }
  account::Account account(*result->account);
  if (result->code == login::CheckPasswordResultCode::kBlocked) {
    socket.SendPacket(login::CheckPasswordResultBlocked(account));
    return;
  }
  if (!server.TryClaimAccount(account.id())) {
    socket.SendPacket(login::CheckPasswordResult(
        login::CheckPasswordResultCode::kAlreadyConnected));
    return;
  }
  if (kEnablePin) {
    client.state() = LoginAuthenticated{.account = std::move(account)};
  } else {
    client.state() = LoginPinAccepted{.account = std::move(account)};
  }
  const account::Account& claimed = *client.account();
  util::LogInfo("[LoginServer] {} logged in as {} ({}).", socket.address(),
                claimed.name(), claimed.id());
  client.set_client_key(MakeClientKey());
  socket.SendPacket(login::CheckPasswordResultSuccess(
      claimed,
      kEnablePin ? login::PinStep::kRequired : login::PinStep::kSkipped,
      LoginOptFor(claimed), client.client_key()));
}

void SendPinRequest(net::ClientSocket& socket,
                    const account::Account& account) {
  socket.SendPacket(login::CheckPinCodeResult(
      account.has_pin() ? login::PinCodeResultCode::kEnter
                        : login::PinCodeResultCode::kRegister));
}

void OnPinVerified(LoginClient& client, bool change,
                   const db::Result<bool>& verified) {
  client.set_request_pending(false);
  auto* authenticated = std::get_if<LoginAuthenticated>(&client.state());
  if (authenticated == nullptr) {
    return;
  }
  net::ClientSocket& socket = client.socket();
  if (!verified || !*verified) {
    socket.SendPacket(
        login::CheckPinCodeResult(login::PinCodeResultCode::kInvalid));
    return;
  }
  if (change) {
    authenticated->pin_change_allowed = true;
    socket.SendPacket(
        login::CheckPinCodeResult(login::PinCodeResultCode::kRegister));
    return;
  }
  LoginPinAccepted accepted{.account = std::move(authenticated->account)};
  client.state() = std::move(accepted);
  socket.SendPacket(
      login::CheckPinCodeResult(login::PinCodeResultCode::kAccepted));
}

void OnPinSaved(LoginClient& client, db::Result<std::string> pin_hash) {
  client.set_request_pending(false);
  auto* authenticated = std::get_if<LoginAuthenticated>(&client.state());
  if (!pin_hash) {
    util::LogError("[LoginServer] Saving PIN failed: {} ({})",
                   pin_hash.error().message, pin_hash.error().code);
  }
  if (!pin_hash || authenticated == nullptr) {
    client.socket().SendPacket(
        login::UpdatePinCodeResult(login::UpdatePinCodeResultCode::kFailed));
    return;
  }
  authenticated->account.set_pin_hash(std::move(*pin_hash));
  authenticated->pin_change_allowed = false;
  client.socket().SendPacket(
      login::UpdatePinCodeResult(login::UpdatePinCodeResultCode::kSucceeded));
}

void SendWorldInformation(const LoginServer& server, LoginClient& client) {
  if (!std::holds_alternative<LoginPinAccepted>(client.state())) {
    return;
  }
  for (const world::World& world : server.worlds()) {
    client.socket().SendPacket(
        login::WorldInformation(world.MakeWorldInformation()));
  }
  client.socket().SendPacket(
      login::WorldInformationEnd(login::WorldListResult::kSucceeded));
}

}  // namespace

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kUseAuthServer) {
  client.socket().SendPacket(login::AuthServer(false));
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kLoginInitRequest) {}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kNmcoLoginAuthFailed) {
  const uint8_t start_mode = packet.Decode1();
  const uint32_t nmco_code = packet.Decode4();
  util::LogWarn(
      "[LoginServer] {} failed NMCO LoginAuth locally (code {}, start mode "
      "{}); no CheckPassword will follow.",
      client.socket().address(), nmco_code, start_mode);
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kCheckPassword) {
  const std::string_view password = packet.DecodeStr();
  const std::string_view name = packet.DecodeStr();
  const std::span<const uint8_t> machine_id =
      packet.DecodeBuffer(kMachineIdLength);
  CheckPasswordInfo info;
  info.game_room_client = packet.Decode4();
  info.start_mode = packet.Decode1();
  // CLogin_SendCheckPasswordPacket 0x9DC649: two literal 0 bytes, no source.
  [[maybe_unused]] const uint8_t constant_zero_1 = packet.Decode1();
  [[maybe_unused]] const uint8_t constant_zero_2 = packet.Decode1();
  info.ui_wnd_z0 = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || client.request_pending()) {
    return;
  }
  std::ranges::copy(machine_id, info.machine_id.begin());
  client.set_check_password_info(info);
  if (!IsValidAccountName(name) || !IsValidPassword(password)) {
    client.socket().SendPacket(login::CheckPasswordResult(
        login::CheckPasswordResultCode::kNotRegistered));
    return;
  }
  ResetLogin(server, client);
  client.set_request_pending(true);
  std::string account_name(name);
  const uint64_t shard_key = std::hash<std::string>{}(account_name);
  server.database().Run(
      shard_key, server.game_context().get_executor(),
      [account_name = std::move(account_name), password = std::string(password),
       ip = client.socket().address()](db::Connection& connection) {
        return CheckPassword(connection, account_name, password, ip);
      },
      [&server,
       weak = client.weak_from_this()](db::Result<PasswordCheck> result) {
        net::RunForClient(
            kServerName, weak, [&server, &result](LoginClient& locked) {
              OnPasswordChecked(server, locked, std::move(result));
            });
      });
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kSetGender) {
  if (packet.Decode1() == 0) {
    return;
  }
  const uint8_t gender = packet.Decode1();
  const account::Account* account = client.account();
  if (packet.failed() || account == nullptr || client.request_pending() ||
      account->has_gender() ||
      (gender != account::kGenderMale && gender != account::kGenderFemale)) {
    return;
  }
  client.set_request_pending(true);
  const uint32_t account_id = account->id();
  server.database().Run(
      account_id, server.game_context().get_executor(),
      [account_id, gender](db::Connection& connection) {
        return db::UpdateAccountGender(connection, account_id, gender);
      },
      [weak = client.weak_from_this(), gender](const db::Status& status) {
        net::RunForClient(
            kServerName, weak, [gender, &status](LoginClient& locked) {
              locked.set_request_pending(false);
              if (!status) {
                util::LogError("[LoginServer] Saving gender failed: {} ({})",
                               status.error().message, status.error().code);
              } else if (account::Account* saved = locked.account()) {
                saved->set_gender(gender);
              }
              locked.socket().SendPacket(login::SetAccountResult(
                  gender, status ? login::SetAccountResultCode::kSucceeded
                                 : login::SetAccountResultCode::kFailed));
            });
      });
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kCheckPinCode) {
  const uint8_t request = packet.Decode1();
  if (packet.failed() || request == kCheckPinCodeCancel) {
    return;
  }
  const uint8_t status_request = packet.Decode1();
  const account::Account* account = client.account();
  if (packet.failed() || account == nullptr || client.request_pending() ||
      !account->has_gender()) {
    return;
  }
  net::ClientSocket& socket = client.socket();
  if (!kEnablePin) {
    LoginPinAccepted accepted{.account = *account};
    client.state() = std::move(accepted);
    socket.SendPacket(
        login::CheckPinCodeResult(login::PinCodeResultCode::kAccepted));
    return;
  }
  if (!std::holds_alternative<LoginAuthenticated>(client.state())) {
    return;
  }
  if (request == kCheckPinCodeStatusRequest &&
      status_request == kCheckPinCodeStatusRequest) {
    SendPinRequest(socket, *account);
    return;
  }
  const std::string_view pin = packet.DecodeStr();
  if (packet.failed()) {
    return;
  }
  if (!account->has_pin()) {
    SendPinRequest(socket, *account);
    return;
  }
  if (!IsValidPin(pin)) {
    socket.SendPacket(
        login::CheckPinCodeResult(login::PinCodeResultCode::kInvalid));
    return;
  }
  client.set_request_pending(true);
  server.database().Run(
      account->id(), server.game_context().get_executor(),
      [pin_hash = account->pin_hash(), pin = std::string(pin)](db::Connection&)
          -> db::Result<bool> { return util::VerifyPassword(pin_hash, pin); },
      [weak = client.weak_from_this(),
       change = request == kCheckPinCodeChange](db::Result<bool> verified) {
        net::RunForClient(kServerName, weak,
                          [change, &verified](LoginClient& locked) {
                            OnPinVerified(locked, change, verified);
                          });
      });
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kUpdatePinCode) {
  if (packet.Decode1() == 0) {
    return;
  }
  const std::string_view pin = packet.DecodeStr();
  const auto* authenticated = std::get_if<LoginAuthenticated>(&client.state());
  if (packet.failed() || authenticated == nullptr || client.request_pending() ||
      (authenticated->account.has_pin() &&
       !authenticated->pin_change_allowed)) {
    return;
  }
  if (!IsValidPin(pin)) {
    client.socket().SendPacket(
        login::UpdatePinCodeResult(login::UpdatePinCodeResultCode::kFailed));
    return;
  }
  client.set_request_pending(true);
  const uint32_t account_id = authenticated->account.id();
  server.database().Run(
      account_id, server.game_context().get_executor(),
      [account_id, pin = std::string(pin)](
          db::Connection& connection) -> db::Result<std::string> {
        std::string pin_hash = util::HashPassword(pin);
        if (pin_hash.empty()) {
          return std::unexpected(db::DbError{.message = "PIN hashing failed"});
        }
        if (auto status =
                db::UpdateAccountPinHash(connection, account_id, pin_hash);
            !status) {
          return std::unexpected(std::move(status.error()));
        }
        return pin_hash;
      },
      [weak = client.weak_from_this()](db::Result<std::string> pin_hash) {
        net::RunForClient(kServerName, weak, [&pin_hash](LoginClient& locked) {
          OnPinSaved(locked, std::move(pin_hash));
        });
      });
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kWorldRequest) {
  SendWorldInformation(server, client);
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kWorldSelectInfoRequest) {
  SendWorldInformation(server, client);
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kLogoutWorld) {
  if (auto* accepted = std::get_if<LoginPinAccepted>(&client.state())) {
    accepted->select_world.reset();
  }
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kCheckUserLimit) {
  const uint16_t world_id = packet.Decode2();
  if (packet.failed() ||
      !std::holds_alternative<LoginPinAccepted>(client.state())) {
    return;
  }
  const auto world = std::ranges::find_if(
      server.worlds(), [world_id](const world::World& candidate) {
        return static_cast<uint16_t>(candidate.world_id()) == world_id;
      });
  if (world == server.worlds().end()) {
    return;
  }
  client.socket().SendPacket(login::CheckUserLimitResult(
      world->user_limit_warning(), world->populate_level()));
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kSelectWorld) {
  SelectWorldInfo info;
  info.select_type = packet.Decode1();
  const uint8_t world_id = packet.Decode1();
  info.channel_id = packet.Decode1();
  const std::span<const uint8_t> local_address =
      packet.DecodeBuffer(kSelectWorldAddressLength);
  auto* accepted = std::get_if<LoginPinAccepted>(&client.state());
  if (packet.failed() || accepted == nullptr || client.request_pending()) {
    return;
  }
  const auto world = std::ranges::find_if(
      server.worlds(), [world_id](const world::World& candidate) {
        return static_cast<uint8_t>(candidate.world_id()) == world_id;
      });
  if (world == server.worlds().end() ||
      world->GetChannel(info.channel_id) == nullptr) {
    client.socket().SendPacket(
        login::SelectWorldResult(login::SelectWorldResultCode::kSystemError));
    return;
  }
  info.world_id = world->world_id();
  std::ranges::copy(local_address, info.local_address.begin());
  accepted->select_world = info;
  client.set_request_pending(true);
  const uint32_t account_id = accepted->account.id();
  const int64_t last_logout = accepted->account.last_logout_at();
  server.database().Run(
      account_id, server.game_context().get_executor(),
      [account_id, world_id, last_logout](db::Connection& connection)
          -> db::Result<std::vector<game::character::CharacterData>> {
        auto looks = db::LoadCharacterLooks(connection, account_id, world_id);
        if (!looks) {
          return std::unexpected(std::move(looks.error()));
        }
        return MakeCharacterList(*looks, last_logout);
      },
      [weak = client.weak_from_this()](
          db::Result<std::vector<game::character::CharacterData>> characters) {
        net::RunForClient(
            kServerName, weak, [&characters](LoginClient& locked) {
              locked.set_request_pending(false);
              auto* pin_accepted =
                  std::get_if<LoginPinAccepted>(&locked.state());
              if (pin_accepted == nullptr) {
                return;
              }
              if (!characters) {
                util::LogError(
                    "[LoginServer] Loading characters failed: {} ({})",
                    characters.error().message, characters.error().code);
                locked.socket().SendPacket(login::SelectWorldResult(
                    login::SelectWorldResultCode::kSystemError));
                return;
              }
              locked.socket().SendPacket(login::SelectWorldResultSuccess(
                  pin_accepted->account, LoginOptFor(pin_accepted->account),
                  *characters, util::NowUnixMillis()));
            });
      });
}

}  // namespace lonems::server
