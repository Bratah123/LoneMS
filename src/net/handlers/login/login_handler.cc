#include <algorithm>
#include <array>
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
#include "db/guild_repository.h"
#include "db/reward_box_repository.h"
#include "game/alba/alba.h"
#include "game/character/character_data.h"
#include "game/character/new_character.h"
#include "game/job/job.h"
#include "game/reward_box/level_gift.h"
#include "game/reward_box/reward_box.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/login/login_packet.h"
#include "server/channel/reward_box.h"
#include "server/login/login_client.h"
#include "server/login/login_server.h"
#include "server/migration/account_sessions.h"
#include "server/migration/migration.h"
#include "server/server_config.h"
#include "server/server_settings.h"
#include "user/key_mapped/func_key_mapped_man.h"
#include "user/key_mapped/key_mapped_data.h"
#include "util/log.h"
#include "util/password_hash.h"
#include "util/time.h"
#include "world/friends/friend_service.h"
#include "world/guild/guild_service.h"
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
// CLogin::SendDeleteCharPacket 0x9D3AD5: CSoftKeyboardDlg(6, 16) PIC bounds
constexpr size_t kMinPicLength = 6;
constexpr size_t kMaxPicLength = 16;
// OnReservedDeleteCharacterResult 0x9D194B: FTAddDay(reserve time, 1)
constexpr int64_t kReservedDeleteDelayMillis = int64_t{24} * 60 * 60 * 1000;

enum class DeleteOutcome : uint8_t {
  kDone,
  kIncorrectPic,
  kNotFound,
  kGuildMaster,
};

// Whether a guild master may run the change (a deletion may not)
enum class GuildMasterRule : uint8_t {
  kAllow,
  kRefuse,
};

struct PasswordCheck {
  login::CheckPasswordResultCode code =
      login::CheckPasswordResultCode::kSystemError;
  std::optional<db::Account> account = std::nullopt;
};

bool IsValidAccountName(const std::string_view name) {
  return !name.empty() && name.size() <= db::kAccountNameLength &&
         std::ranges::all_of(name, [](char c) {
           return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
         });
}

bool IsValidPassword(const std::string_view password) {
  return password.size() >= kMinPasswordLength &&
         password.size() <= kMaxPasswordLength;
}

bool IsValidPin(const std::string_view pin) {
  return pin.size() >= kMinPinLength && pin.size() <= kMaxPinLength &&
         std::ranges::all_of(pin, [](char c) {
           return std::isdigit(static_cast<unsigned char>(c)) != 0;
         });
}

bool IsValidPic(std::string_view pic) {
  return pic.size() >= kMinPicLength && pic.size() <= kMaxPicLength;
}

struct WorldSelection {
  const account::Account& account;
  const SelectWorldInfo& world;

  [[nodiscard]] db::CharacterOwner owner() const {
    return {.account_id = account.id(),
            .world_id = std::to_underlying(world.world_id)};
  }
};

std::optional<WorldSelection> WorldSelected(const LoginClient& client) {
  const auto* accepted = std::get_if<LoginPinAccepted>(&client.state());
  if (accepted == nullptr || !accepted->select_world.has_value()) {
    return std::nullopt;
  }
  return WorldSelection{.account = accepted->account,
                        .world = accepted->select_world.value()};
}

login::DeleteCharacterResultCode DeleteResultCode(
    std::string_view action, uint32_t character_id,
    const db::Result<DeleteOutcome>& outcome) {
  if (!outcome) {
    util::LogError("[LoginServer] {} of character {} failed: {} ({})", action,
                   character_id, outcome.error().message, outcome.error().code);
    return login::DeleteCharacterResultCode::kDbFail;
  }
  switch (*outcome) {
    case DeleteOutcome::kDone:
      return login::DeleteCharacterResultCode::kSuccess;
    case DeleteOutcome::kIncorrectPic:
      return login::DeleteCharacterResultCode::kIncorrectSpw;
    case DeleteOutcome::kGuildMaster:
      return login::DeleteCharacterResultCode::
          kDeleteCharacterFailedOnGuildMaster;
    case DeleteOutcome::kNotFound:
      break;
  }
  return login::DeleteCharacterResultCode::kNonownerRequest;
}

// The client only sends a PIC for LoginOpt kEnterPic. Anything else is wrong
bool RefuseWithoutPic(LoginClient& client, const WorldSelection& selection,
                      uint32_t character_id, std::string_view pic) {
  if (selection.account.has_pic() && IsValidPic(pic)) {
    return false;
  }
  client.socket().SendPacket(login::DeleteCharacterResult(
      character_id, login::DeleteCharacterResultCode::kIncorrectSpw));
  return true;
}

void SendDeleteReply(LoginClient& client, const LoginRequest request,
                     const uint32_t character_id, const auto& reply,
                     const db::Result<DeleteOutcome>& outcome) {
  client.EndRequest(request);
  if (WorldSelected(client).has_value()) {
    client.socket().SendPacket(reply(character_id, outcome));
  }
}

// change() matches only the account's own world
template <typename Change, typename Reply>
void RunCharacterDeleteChange(LoginServer& server, LoginClient& client,
                              const LoginRequest request, uint32_t character_id,
                              const WorldSelection& selection,
                              const GuildMasterRule guild_master, Change change,
                              Reply reply) {
  server.database().Run(
      selection.account.id(), server.game_context().get_executor(),
      [character_id, owner = selection.owner(), guild_master,
       change = std::move(change)](
          db::Connection& connection) -> db::Result<DeleteOutcome> {
        if (guild_master == GuildMasterRule::kRefuse) {
          const db::Result<bool> master =
              db::IsGuildMaster(connection, character_id);
          if (!master) {
            return std::unexpected(master.error());
          }
          if (*master) {
            return DeleteOutcome::kGuildMaster;
          }
        }
        auto changed = change(connection, character_id, owner);
        if (!changed) {
          return std::unexpected(std::move(changed.error()));
        }
        return *changed ? DeleteOutcome::kDone : DeleteOutcome::kNotFound;
      },
      [weak = client.weak_from_this(), request, character_id,
       reply = std::move(reply)](const db::Result<DeleteOutcome>& outcome) {
        net::RunForClient(kServerName, weak, [&](LoginClient& locked) {
          SendDeleteReply(locked, request, character_id, reply, outcome);
        });
      });
}

// The PIC is checked first, on the password hash threads
template <typename Change, typename Reply>
void RunCharacterDeleteRequest(LoginServer& server, LoginClient& client,
                               const LoginRequest request,
                               uint32_t character_id,
                               const WorldSelection& selection,
                               std::optional<std::string> pic,
                               const GuildMasterRule guild_master,
                               Change change, Reply reply) {
  client.BeginRequest(request);
  if (!pic) {
    RunCharacterDeleteChange(server, client, request, character_id, selection,
                             guild_master, std::move(change), std::move(reply));
    return;
  }
  server.password_hasher().Run(
      server.game_context().get_executor(),
      [pic_hash = selection.account.pic_hash(), pic = std::move(*pic)] {
        return util::VerifyPassword(pic_hash, pic);
      },
      [&server, weak = client.weak_from_this(), request, character_id,
       guild_master, change = std::move(change),
       reply = std::move(reply)](const std::optional<bool> verified) mutable {
        net::RunForClient(kServerName, weak, [&](LoginClient& locked) {
          const std::optional<WorldSelection> current = WorldSelected(locked);
          if (!verified) {
            SendDeleteReply(
                locked, request, character_id, reply,
                std::unexpected(db::DbError{.message = "PIC check failed"}));
          } else if (!*verified || !current) {
            SendDeleteReply(locked, request, character_id, reply,
                            DeleteOutcome::kIncorrectPic);
          } else {
            RunCharacterDeleteChange(server, locked, request, character_id,
                                     *current, guild_master, std::move(change),
                                     std::move(reply));
          }
        });
      });
}

login::LoginOpt LoginOptFor(const account::Account& account) {
  if (!kEnablePic) {
    return login::LoginOpt::kNoPic;
  }
  return account.has_pic() ? login::LoginOpt::kEnterPic
                           : login::LoginOpt::kRegisterPic;
}

enum class SelectOutcome : uint8_t {
  kSelected,
  kIncorrectPic,
  kNotOwned,
  kAlbaPerform,
};

struct SelectedCharacter {
  SelectOutcome outcome = SelectOutcome::kNotOwned;
  std::optional<std::string> new_pic_hash = std::nullopt;
};

struct PicCheck {
  std::optional<std::string> entered_pic = std::nullopt;
  std::optional<std::string> new_pic = std::nullopt;
};

struct PicChecked {
  bool accepted = false;
  std::optional<std::string> new_pic_hash = std::nullopt;
};

PicChecked CheckPic(const std::string& pic_hash, const PicCheck& pic) {
  if (pic.entered_pic && !util::VerifyPassword(pic_hash, *pic.entered_pic)) {
    return {};
  }
  PicChecked checked{.accepted = true};
  if (pic.new_pic) {
    checked.new_pic_hash = util::HashPassword(*pic.new_pic);
  }
  return checked;
}

db::Result<SelectedCharacter> SelectCharacter(
    db::Connection& connection, const uint32_t character_id,
    const db::CharacterOwner owner,
    const std::optional<std::string>& new_pic_hash) {
  auto row = db::LoadAlbaRow(connection, character_id);
  if (!row) {
    return std::unexpected(std::move(row.error()));
  }
  if (!row->has_value() || row->value().account_id != owner.account_id ||
      row->value().world_id != owner.world_id) {
    return SelectedCharacter{.outcome = SelectOutcome::kNotOwned};
  }
  const game::alba::AlbaState alba{
      .activity_id = row->value().alba_activity_id,
      .start_time = row->value().alba_start_time,
      .duration = row->value().alba_duration,
      .special_reward = row->value().alba_special_reward != 0};
  if (game::alba::GetAlbaPhase(alba) == game::alba::AlbaPhase::kWorking) {
    return SelectedCharacter{.outcome = SelectOutcome::kAlbaPerform};
  }
  SelectedCharacter selected{.outcome = SelectOutcome::kSelected};
  if (!new_pic_hash) {
    return selected;
  }
  if (new_pic_hash->empty()) {
    return std::unexpected(db::DbError{.message = "PIC hashing failed"});
  }
  selected.new_pic_hash = new_pic_hash;
  if (auto status = db::UpdateAccountPicHash(connection, owner.account_id,
                                             *selected.new_pic_hash);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  return selected;
}

bool BeginMigration(LoginServer& server, LoginClient& client,
                    const account::Account& account,
                    const SelectWorldInfo& world_info,
                    const uint32_t character_id) {
  const std::optional<SessionId> session = client.session();
  if (!session) {
    return false;
  }
  MigrationTicket ticket{
      .account_id = account.id(),
      .character_id = character_id,
      .session = *session,
      .target = MigrationTarget{.world_id = world_info.world_id,
                                .channel_id = world_info.channel_id},
      .identity = client.client_identity(),
      .expire_at = MigrationClock::now() + kMigrationTimeout,
      .load = CharacterLoading{},
      .unsaved_save_seq = std::nullopt,
      .resume = nullptr};
  if (!server.migrations().Issue(ticket)) {
    return false;
  }
  server.sessions().Move(account.id(), *session, AccountLocation::kMigrating);
  server.migrations().BeginLoad(account, character_id, *session,
                                server.game_context().get_executor());
  return true;
}

void OnCharacterSelected(LoginServer& server, LoginClient& client,
                         const uint32_t character_id,
                         db::Result<SelectedCharacter> selected) {
  client.EndRequest(LoginRequest::kSelectCharacter);
  auto* accepted = std::get_if<LoginPinAccepted>(&client.state());
  if (accepted == nullptr || !accepted->select_world) {
    return;
  }
  net::ClientSocket& socket = client.socket();
  if (!selected) {
    util::LogError("[LoginServer] Selecting character {} failed: {} ({})",
                   character_id, selected.error().message,
                   selected.error().code);
    socket.SendPacket(login::SelectCharacterResult(
        login::SelectCharacterResultCode::kSystemError));
    return;
  }
  if (selected->outcome == SelectOutcome::kIncorrectPic) {
    socket.SendPacket(
        login::CheckSpwResult(login::CheckSpwResultCode::kIncorrectSpw));
    return;
  }
  if (selected->outcome == SelectOutcome::kAlbaPerform) {
    util::LogInfo(
        "[LoginServer] {} refused character {}: working a Part-Time Job.",
        socket.address(), character_id);
    socket.SendPacket(login::SelectCharacterResult(
        login::SelectCharacterResultCode::kAlbaPerform));
    return;
  }
  const SelectWorldInfo& world_info = *accepted->select_world;
  const auto world = std::ranges::find(server.worlds(), world_info.world_id,
                                       &world::World::world_id);
  const world::Channel* channel =
      world == server.worlds().end() ? nullptr
                                     : world->GetChannel(world_info.channel_id);
  if (selected->outcome == SelectOutcome::kNotOwned || channel == nullptr) {
    util::LogWarn("[LoginServer] {} selected character {} it cannot play.",
                  socket.address(), character_id);
    socket.SendPacket(login::SelectCharacterResult(
        login::SelectCharacterResultCode::kSystemError));
    return;
  }
  if (selected->new_pic_hash) {
    accepted->account.set_pic_hash(std::move(*selected->new_pic_hash));
  }
  const account::Account account = accepted->account;
  const SessionId session = accepted->session;
  if (!BeginMigration(server, client, account, world_info, character_id)) {
    util::LogWarn("[LoginServer] No migration ticket for {} (too many).",
                  socket.address());
    socket.SendPacket(login::SelectCharacterResult(
        login::SelectCharacterResultCode::kSystemError));
    return;
  }
  client.state() = LoginMigrating{.account_id = account.id(),
                                  .character_id = character_id,
                                  .session = session};
  util::LogInfo("[LoginServer] {} selected character {}, migrating to {}.",
                socket.address(), character_id, channel->name());
  const server::ServerSettings& settings = server::GetServerSettings();
  socket.SendPacket(login::SelectCharacterResultSuccess(
      settings.public_address, channel->port(), settings.public_address,
      settings.chat_port, character_id));
}

void RunSelectCharacterOwned(LoginServer& server, LoginClient& client,
                             const uint32_t character_id,
                             const WorldSelection& selection,
                             std::optional<std::string> new_pic_hash) {
  server.database().Run(
      selection.account.id(), server.game_context().get_executor(),
      [character_id, owner = selection.owner(),
       new_pic_hash = std::move(new_pic_hash)](db::Connection& connection) {
        return SelectCharacter(connection, character_id, owner, new_pic_hash);
      },
      [&server, weak = client.weak_from_this(),
       character_id](db::Result<SelectedCharacter> selected) {
        net::RunForClient(kServerName, weak, [&](LoginClient& locked) {
          OnCharacterSelected(server, locked, character_id,
                              std::move(selected));
        });
      });
}

void RunSelectCharacter(LoginServer& server, LoginClient& client,
                        const login::LoginOpt required_login_opt,
                        SelectCharacterInfo info, PicCheck pic) {
  const std::optional<WorldSelection> selection = WorldSelected(client);
  if (!selection || client.request_pending() ||
      LoginOptFor(selection->account) != required_login_opt) {
    return;
  }
  const uint32_t character_id = info.character_id;
  client.set_select_character_info(std::move(info));
  client.BeginRequest(LoginRequest::kSelectCharacter);
  if (!pic.entered_pic && !pic.new_pic) {
    RunSelectCharacterOwned(server, client, character_id, *selection,
                            std::nullopt);
    return;
  }
  server.password_hasher().Run(
      server.game_context().get_executor(),
      [pic_hash = selection->account.pic_hash(), pic = std::move(pic)] {
        return CheckPic(pic_hash, pic);
      },
      [&server, weak = client.weak_from_this(),
       character_id](std::optional<PicChecked> checked) {
        net::RunForClient(kServerName, weak, [&](LoginClient& locked) {
          const std::optional<WorldSelection> current = WorldSelected(locked);
          if (!checked || !current) {
            OnCharacterSelected(
                server, locked, character_id,
                std::unexpected(db::DbError{.message = "PIC check failed"}));
          } else if (!checked->accepted) {
            OnCharacterSelected(
                server, locked, character_id,
                SelectedCharacter{.outcome = SelectOutcome::kIncorrectPic});
          } else {
            RunSelectCharacterOwned(server, locked, character_id, *current,
                                    std::move(checked->new_pic_hash));
          }
        });
      });
}

client::ClientKey MakeClientKey() {
  std::random_device device;
  client::ClientKey key{};
  for (uint8_t& byte : key) {
    byte = static_cast<uint8_t>(device());
  }
  return key;
}

// Each character gets only its own equipped items, pets and QuestEx rows
std::vector<game::character::CharacterData> MakeCharacterList(
    const db::CharacterLookRows& looks, const int64_t account_last_logout) {
  std::vector<game::character::CharacterData> characters;
  characters.reserve(looks.characters.size());
  const game::character::CharacterCardDeck deck =
      game::character::CharacterCardDeckFromRows(looks.character_card_deck);
  for (const db::Character& character : looks.characters) {
    const auto items = std::ranges::equal_range(looks.items, character.id, {},
                                                &db::Item::character_id);
    const auto quests =
        std::ranges::equal_range(looks.quest_records_ex, character.id, {},
                                 &db::QuestRecordEx::character_id);
    characters.push_back(game::character::CharacterData::FromRows(
        character, items, {}, {}, quests, account_last_logout));
    characters.back().set_character_card_deck(deck);
  }
  return characters;
}

db::Result<std::optional<db::Account>> RegisterAccount(
    db::Connection& connection, const std::string_view name,
    const std::string_view password_hash) {
  auto created =
      db::CreateAccount(connection, name, password_hash, util::NowUnixMillis());
  if (!created && !created.error().IsDuplicateKey()) {
    return std::unexpected(std::move(created.error()));
  }
  return db::FindAccountByName(connection, name);
}

struct PasswordLogin {
  uint64_t shard_key = 0;
  std::string name;
  std::string password;
  std::string ip;
};

void OnPasswordChecked(LoginServer& server, LoginClient& client,
                       db::Result<PasswordCheck> result, std::string ip = {});

void FinishPasswordLogin(LoginServer& server, LoginClient& client,
                         PasswordLogin request, const db::Account& row) {
  const bool blocked =
      row.block_reason != 0 && row.block_expire > util::NowUnixMillis();
  OnPasswordChecked(
      server, client,
      PasswordCheck{.code = blocked ? login::CheckPasswordResultCode::kBlocked
                                    : login::CheckPasswordResultCode::kSuccess,
                    .account = row},
      std::move(request.ip));
}

void VerifyAccountPassword(LoginServer& server, LoginClient& client,
                           PasswordLogin request, const db::Account& row) {
  auto verify = [password_hash = std::string(row.password_hash.view()),
                 password = request.password] {
    return util::VerifyPassword(password_hash, password);
  };
  server.password_hasher().Run(
      server.game_context().get_executor(), std::move(verify),
      [&server, weak = client.weak_from_this(), request = std::move(request),
       row](const std::optional<bool> verified) mutable {
        net::RunForClient(kServerName, weak, [&](LoginClient& locked) {
          if (!verified) {
            OnPasswordChecked(server, locked,
                              std::unexpected(db::DbError{
                                  .message = "password check failed"}));
          } else if (!*verified) {
            OnPasswordChecked(
                server, locked,
                PasswordCheck{
                    .code =
                        login::CheckPasswordResultCode::kIncorrectPassword});
          } else {
            FinishPasswordLogin(server, locked, std::move(request), row);
          }
        });
      });
}

void OnAccountFound(LoginServer& server, LoginClient& client,
                    PasswordLogin request,
                    db::Result<std::optional<db::Account>> found) {
  if (!found) {
    OnPasswordChecked(server, client,
                      std::unexpected(std::move(found.error())));
    return;
  }
  if (!found->has_value()) {
    OnPasswordChecked(
        server, client,
        PasswordCheck{.code = login::CheckPasswordResultCode::kNotRegistered});
    return;
  }
  VerifyAccountPassword(server, client, std::move(request), found->value());
}

void RegisterPasswordLogin(LoginServer& server, LoginClient& client,
                           PasswordLogin request) {
  auto hash = [password = request.password] {
    return util::HashPassword(password);
  };
  server.password_hasher().Run(
      server.game_context().get_executor(), std::move(hash),
      [&server, weak = client.weak_from_this(), request = std::move(request)](
          std::optional<std::string> hashed) mutable {
        net::RunForClient(kServerName, weak, [&](LoginClient& locked) {
          if (!hashed || hashed->empty()) {
            OnPasswordChecked(server, locked,
                              std::unexpected(db::DbError{
                                  .message = "password hashing failed"}));
            return;
          }
          const uint64_t shard_key = request.shard_key;
          auto create = [name = request.name,
                         password_hash =
                             std::move(*hashed)](db::Connection& connection) {
            return RegisterAccount(connection, name, password_hash);
          };
          server.database().Run(
              shard_key, server.game_context().get_executor(),
              std::move(create),
              [&server, weak = locked.weak_from_this(),
               request = std::move(request)](
                  db::Result<std::optional<db::Account>> found) mutable {
                net::RunForClient(kServerName, weak, [&](LoginClient& again) {
                  OnAccountFound(server, again, std::move(request),
                                 std::move(found));
                });
              });
        });
      });
}

struct PasswordLookup {
  std::optional<db::MachineBlock> machine_block;
  std::optional<db::Account> account;
};

db::Result<PasswordLookup> FindPasswordLogin(
    db::Connection& connection, const std::string_view name,
    const client::MachineId& machine_id, const int64_t now) {
  PasswordLookup lookup;
  auto block = db::FindActiveMachineBlock(connection, machine_id, now);
  if (!block) {
    return std::unexpected(std::move(block.error()));
  }
  lookup.machine_block = *block;
  if (lookup.machine_block) {
    return lookup;
  }
  auto account = db::FindAccountByName(connection, name);
  if (!account) {
    return std::unexpected(std::move(account.error()));
  }
  lookup.account = *account;
  return lookup;
}

void RefuseBlockedMachine(LoginClient& client, const db::MachineBlock& block) {
  client.EndRequest(LoginRequest::kCheckPassword);
  util::LogWarn("[LoginServer] {} refused, its machine {} is blocked ({}).",
                client.socket().address(),
                util::HexDump(client.client_identity().machine_id),
                block.block_reason);
  client.socket().SendPacket(login::CheckPasswordResultMachineBlocked(
      block.block_reason, block.block_expire));
}

void RunPasswordLogin(LoginServer& server, LoginClient& client,
                      PasswordLogin request) {
  const uint64_t shard_key = request.shard_key;
  auto find = [name = request.name,
               machine_id = client.client_identity().machine_id,
               now = util::NowUnixMillis()](db::Connection& connection) {
    return FindPasswordLogin(connection, name, machine_id, now);
  };
  server.database().Run(
      shard_key, server.game_context().get_executor(), std::move(find),
      [&server, weak = client.weak_from_this(), request = std::move(request)](
          db::Result<PasswordLookup> lookup) mutable {
        net::RunForClient(kServerName, weak, [&](LoginClient& locked) {
          if (!lookup) {
            OnAccountFound(server, locked, std::move(request),
                           std::unexpected(std::move(lookup.error())));
            return;
          }
          if (lookup->machine_block) {
            RefuseBlockedMachine(locked, *lookup->machine_block);
            return;
          }
          if (!lookup->account && kAutoRegister) {
            RegisterPasswordLogin(server, locked, std::move(request));
            return;
          }
          OnAccountFound(server, locked, std::move(request), lookup->account);
        });
      });
}

void ResetLogin(LoginServer& server, LoginClient& client) {
  server.ReleaseAccount(client);
  client.state() = LoginConnected{};
}

void SendCheckPasswordResultSuccess(LoginClient& client,
                                    const account::Account& account) {
  client.socket().SendPacket(login::CheckPasswordResultSuccess(
      account,
      kEnablePin ? login::PinStep::kRequired : login::PinStep::kSkipped,
      LoginOptFor(account), client.client_identity().client_key));
}

void OnPasswordChecked(LoginServer& server, LoginClient& client,
                       db::Result<PasswordCheck> result, std::string ip) {
  net::ClientSocket& socket = client.socket();
  client.EndRequest(LoginRequest::kCheckPassword);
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
  if (result->code == login::CheckPasswordResultCode::kBlocked) {
    const account::Account blocked(*result->account);
    socket.SendPacket(login::CheckPasswordResultBlocked(blocked));
    return;
  }
  const std::optional<SessionId> session =
      server.TryClaimAccount(result->account->id);
  if (!session) {
    socket.SendPacket(login::CheckPasswordResult(
        login::CheckPasswordResultCode::kAlreadyConnected));
    return;
  }
  const int64_t now = util::NowUnixMillis();
  result->account->last_login_at = now;
  account::Account account(*result->account);
  const uint32_t account_id = account.id();
  server.database().Run(account_id,
                        [account_id, ip = std::move(ip), now,
                         machine_id = client.client_identity().machine_id](
                            db::Connection& connection) {
                          return db::UpdateAccountLastLogin(
                              connection, account_id, ip, now, machine_id);
                        });
  if (kEnablePin) {
    client.state() =
        LoginAuthenticated{.account = std::move(account), .session = *session};
  } else {
    client.state() =
        LoginPinAccepted{.account = std::move(account), .session = *session};
  }
  const account::Account& claimed = *client.account();
  util::LogInfo("[LoginServer] {} logged in as {} ({}).", socket.address(),
                claimed.name(), claimed.id());
  client.set_client_key(MakeClientKey());
  SendCheckPasswordResultSuccess(client, claimed);
}

void SendPinRequest(net::ClientSocket& socket,
                    const account::Account& account) {
  socket.SendPacket(login::CheckPinCodeResult(
      account.has_pin() ? login::PinCodeResultCode::kEnter
                        : login::PinCodeResultCode::kRegister));
}

void OnPinVerified(LoginClient& client, const bool change,
                   const db::Result<bool>& verified) {
  client.EndRequest(LoginRequest::kCheckPinCode);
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
  LoginPinAccepted accepted{.account = std::move(authenticated->account),
                            .session = authenticated->session};
  client.state() = std::move(accepted);
  socket.SendPacket(
      login::CheckPinCodeResult(login::PinCodeResultCode::kAccepted));
}

void OnPinSaved(LoginClient& client, db::Result<std::string> pin_hash) {
  client.EndRequest(LoginRequest::kUpdatePinCode);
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

login::CheckDuplicatedIdResultCode CheckDuplicatedIdCodeFor(
    const db::Result<bool>& taken) {
  if (!taken) {
    return login::CheckDuplicatedIdResultCode::kSystemError;
  }
  return *taken ? login::CheckDuplicatedIdResultCode::kInUse
                : login::CheckDuplicatedIdResultCode::kAvailable;
}

struct CreatedCharacter {
  login::CreateNewCharacterResultCode code =
      login::CreateNewCharacterResultCode::kSystemError;
  std::optional<game::character::CharacterData> character = std::nullopt;
};

db::Result<CreatedCharacter> CreateNewCharacter(
    db::Connection& connection, const game::character::NewCharacterPlan& plan,
    const uint32_t account_id, const uint8_t world_id,
    const uint32_t character_slots) {
  auto count = db::CountCharacters(connection, account_id, world_id);
  if (!count) {
    return std::unexpected(std::move(count.error()));
  }
  if (*count >= character_slots) {
    return CreatedCharacter{
        .code = login::CreateNewCharacterResultCode::kNoEmptySlot};
  }
  auto existing = db::FindCharacterIdByName(connection, plan.name);
  if (!existing) {
    return std::unexpected(std::move(existing.error()));
  }
  if (existing->has_value()) {
    return CreatedCharacter{
        .code = login::CreateNewCharacterResultCode::kInvalidName};
  }
  auto first_sn = db::AllocateItemSnBlock(connection);
  if (!first_sn) {
    return std::unexpected(std::move(first_sn.error()));
  }
  game::character::CharacterData character = game::character::MakeNewCharacter(
      plan, account_id, world_id, *first_sn, util::NowUnixMillis());
  db::CharacterRows rows = character.ToRows(1);
  user::KeyMappedData key_mapped = user::KeyMappedData::Default(
      user::ToKeySettingType(plan.key_setting_type));
  const bool beast_tamer = game::job::IsBeastTamerJob(plan.job);
  if (beast_tamer) {
    key_mapped.func_key_mapped_man.MapCritterSelect();
  }
  rows.key_mapped = key_mapped.ToRecords(beast_tamer);
  auto character_id = db::CreateCharacter(connection, std::move(rows));
  if (!character_id) {
    if (character_id.error().IsDuplicateKey()) {
      return CreatedCharacter{
          .code = login::CreateNewCharacterResultCode::kInvalidName};
    }
    return std::unexpected(std::move(character_id.error()));
  }
  character.mutable_character_stat().character_id = *character_id;
  for (const game::reward_box::RewardBoxItem& gift :
       game::reward_box::MakeNewCharacterGifts(util::NowUnixMillis())) {
    if (const std::optional<std::string_view> refused =
            server::CheckRewardBoxItem(gift);
        refused) {
      util::LogError("[LoginServer] New character gift {} is left out: {}.",
                     gift.item_id, *refused);
      continue;
    }
    if (auto sn = db::InsertRewardBoxRow(
            connection, server::ToRewardBoxRow(gift, *character_id));
        !sn) {
      return std::unexpected(std::move(sn.error()));
    }
  }
  auto deck = db::LoadCharacterCardDeck(connection, account_id, world_id);
  if (!deck) {
    return std::unexpected(std::move(deck.error()));
  }
  character.set_character_card_deck(
      game::character::CharacterCardDeckFromRows(*deck));
  return CreatedCharacter{.code = login::CreateNewCharacterResultCode::kSuccess,
                          .character = std::move(character)};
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
      packet.DecodeBuffer(client::kMachineIdLength);
  CheckPasswordInfo info;
  info.game_room_client = packet.Decode4();
  info.start_mode = packet.Decode1();
  // CLogin_SendCheckPasswordPacket 0x9DC649: two literal 0 bytes, no source
  [[maybe_unused]] const uint8_t constant_zero_1 = packet.Decode1();
  [[maybe_unused]] const uint8_t constant_zero_2 = packet.Decode1();
  info.ui_wnd_z0 = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || client.request_pending()) {
    return;
  }
  if (std::holds_alternative<LoginMigrating>(client.state())) {
    client.socket().SendPacket(login::CheckPasswordResult(
        login::CheckPasswordResultCode::kAlreadyConnected));
    return;
  }
  client::MachineId machine{};
  std::ranges::copy(machine_id, machine.begin());
  client.set_machine_id(machine);
  client.set_check_password_info(info);
  if (!IsValidAccountName(name) || !IsValidPassword(password)) {
    client.socket().SendPacket(login::CheckPasswordResult(
        login::CheckPasswordResultCode::kNotRegistered));
    return;
  }
  ResetLogin(server, client);
  client.BeginRequest(LoginRequest::kCheckPassword);
  std::string account_name(name);
  const uint64_t shard_key = std::hash<std::string>{}(account_name);
  RunPasswordLogin(server, client,
                   PasswordLogin{.shard_key = shard_key,
                                 .name = std::move(account_name),
                                 .password = std::string(password),
                                 .ip = client.socket().address()});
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
  client.BeginRequest(LoginRequest::kSetGender);
  const uint32_t account_id = account->id();
  server.database().Run(
      account_id, server.game_context().get_executor(),
      [account_id, gender](db::Connection& connection) {
        return db::UpdateAccountGender(connection, account_id, gender);
      },
      [weak = client.weak_from_this(), gender](const db::Status& status) {
        net::RunForClient(
            kServerName, weak, [gender, &status](LoginClient& locked) {
              locked.EndRequest(LoginRequest::kSetGender);
              account::Account* saved = locked.account();
              if (!status || saved == nullptr) {
                if (!status) {
                  util::LogError("[LoginServer] Saving gender failed: {} ({})",
                                 status.error().message, status.error().code);
                }
                locked.socket().SendPacket(login::SetAccountResult(
                    gender, login::SetAccountResultCode::kFailed));
                return;
              }
              saved->set_gender(gender);
              // 0x9DD2B0 reads the race table and client key only with a
              // gender
              SendCheckPasswordResultSuccess(locked, *saved);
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
  const std::optional<SessionId> session = client.session();
  if (packet.failed() || account == nullptr || !session ||
      client.request_pending() || !account->has_gender()) {
    return;
  }
  net::ClientSocket& socket = client.socket();
  if (!kEnablePin) {
    LoginPinAccepted accepted{.account = *account, .session = *session};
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
  client.BeginRequest(LoginRequest::kCheckPinCode);
  server.password_hasher().Run(
      server.game_context().get_executor(),
      [pin_hash = account->pin_hash(), pin = std::string(pin)] {
        return util::VerifyPassword(pin_hash, pin);
      },
      [weak = client.weak_from_this(), change = request == kCheckPinCodeChange](
          const std::optional<bool> verified) {
        net::RunForClient(kServerName, weak, [&](LoginClient& locked) {
          OnPinVerified(locked, change,
                        verified ? db::Result<bool>(*verified)
                                 : std::unexpected(db::DbError{
                                       .message = "PIN check failed"}));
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
  client.BeginRequest(LoginRequest::kUpdatePinCode);
  const uint32_t account_id = authenticated->account.id();
  server.password_hasher().Run(
      server.game_context().get_executor(),
      [pin = std::string(pin)] { return util::HashPassword(pin); },
      [&server, weak = client.weak_from_this(),
       account_id](std::optional<std::string> hashed) {
        net::RunForClient(kServerName, weak, [&](LoginClient& locked) {
          if (!hashed || hashed->empty()) {
            OnPinSaved(
                locked,
                std::unexpected(db::DbError{.message = "PIN hashing failed"}));
            return;
          }
          server.database().Run(
              account_id, server.game_context().get_executor(),
              [account_id, pin_hash = std::move(*hashed)](
                  db::Connection& connection) -> db::Result<std::string> {
                if (auto status = db::UpdateAccountPinHash(
                        connection, account_id, pin_hash);
                    !status) {
                  return std::unexpected(std::move(status.error()));
                }
                return pin_hash;
              },
              [weak =
                   locked.weak_from_this()](db::Result<std::string> pin_hash) {
                net::RunForClient(kServerName, weak,
                                  [&pin_hash](LoginClient& again) {
                                    OnPinSaved(again, std::move(pin_hash));
                                  });
              });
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
        return std::to_underlying(candidate.world_id()) == world_id;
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
        return std::to_underlying(candidate.world_id()) == world_id;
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
  client.BeginRequest(LoginRequest::kSelectWorld);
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
              locked.EndRequest(LoginRequest::kSelectWorld);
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

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kCheckDuplicatedID) {
  const std::string name(packet.DecodeStr());
  const auto* accepted = std::get_if<LoginPinAccepted>(&client.state());
  if (packet.failed() || accepted == nullptr || !accepted->select_world ||
      client.request_pending()) {
    return;
  }
  if (!game::character::IsValidCharacterName(name)) {
    client.socket().SendPacket(login::CheckDuplicatedIdResult(
        name, login::CheckDuplicatedIdResultCode::kInvalid));
    return;
  }
  client.BeginRequest(LoginRequest::kCheckDuplicatedId);
  server.database().Run(
      accepted->account.id(), server.game_context().get_executor(),
      [name](db::Connection& connection) -> db::Result<bool> {
        auto existing = db::FindCharacterIdByName(connection, name);
        if (!existing) {
          return std::unexpected(std::move(existing.error()));
        }
        return existing->has_value();
      },
      [weak = client.weak_from_this(), name](const db::Result<bool>& taken) {
        net::RunForClient(
            kServerName, weak, [&name, &taken](LoginClient& locked) {
              locked.EndRequest(LoginRequest::kCheckDuplicatedId);
              if (!taken) {
                util::LogError("[LoginServer] Checking name {} failed: {} ({})",
                               name, taken.error().message, taken.error().code);
              }
              locked.socket().SendPacket(login::CheckDuplicatedIdResult(
                  name, CheckDuplicatedIdCodeFor(taken)));
            });
      });
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kCreateNewCharacter) {
  game::character::NewCharacterRequest request;
  const bool decoded = request.Decode(packet);
  const auto* accepted = std::get_if<LoginPinAccepted>(&client.state());
  if (!decoded || accepted == nullptr || !accepted->select_world ||
      client.request_pending()) {
    return;
  }
  if (!game::character::IsValidCharacterName(request.name)) {
    client.socket().SendPacket(login::CreateNewCharacterResult(
        login::CreateNewCharacterResultCode::kInvalidName));
    return;
  }
  if (!std::ranges::contains(
          std::array{server::kNoEventNewCharJob, server::kEventNewCharJob},
          request.event_new_char_job)) {
    util::LogWarn("[LoginServer] {} sent new character event job {}.",
                  client.socket().address(), request.event_new_char_job);
    client.socket().SendPacket(login::CreateNewCharacterResult(
        login::CreateNewCharacterResultCode::kSystemError));
    return;
  }
  if (!server::GetServerSettings().IsRaceEnabled(request.race)) {
    util::LogWarn("[LoginServer] {} tried to create disabled race {}.",
                  client.socket().address(), request.race);
    client.socket().SendPacket(login::CreateNewCharacterResult(
        login::CreateNewCharacterResultCode::kSystemError));
    return;
  }
  auto plan = game::character::ValidateNewCharacter(request,
                                                    accepted->account.gender());
  if (!plan) {
    std::string selections = "[";
    const auto selected = request.selected();
    for (size_t i = 0; i < selected.size(); ++i) {
      if (i > 0) {
        selections += ", ";
      }
      selections += std::to_string(selected[i]);
    }
    selections += ']';
    util::LogWarn(
        "[LoginServer] {} sent an invalid new character {} (race {}, sub job "
        "{}, gender {}, skin {}, selections {}): {}.",
        client.socket().address(), request.name, request.race, request.sub_job,
        request.gender, request.skin, selections,
        game::character::NewCharacterErrorName(plan.error()));
    client.socket().SendPacket(login::CreateNewCharacterResult(
        login::CreateNewCharacterResultCode::kSystemError));
    return;
  }
  client.BeginRequest(LoginRequest::kCreateNewCharacter);
  const uint32_t account_id = accepted->account.id();
  const uint8_t world_id = std::to_underlying(accepted->select_world->world_id);
  const uint32_t character_slots = accepted->account.character_slots();
  server.database().Run(
      account_id, server.game_context().get_executor(),
      [plan = std::move(*plan), account_id, world_id,
       character_slots](db::Connection& connection) {
        return connection.Transaction([&] {
          return CreateNewCharacter(connection, plan, account_id, world_id,
                                    character_slots);
        });
      },
      [weak = client.weak_from_this()](
          const db::Result<CreatedCharacter>& created) {
        net::RunForClient(kServerName, weak, [&created](LoginClient& locked) {
          locked.EndRequest(LoginRequest::kCreateNewCharacter);
          if (!created) {
            util::LogError("[LoginServer] Creating a character failed: {} ({})",
                           created.error().message, created.error().code);
            locked.socket().SendPacket(login::CreateNewCharacterResult(
                login::CreateNewCharacterResultCode::kSystemError));
            return;
          }
          if (!created->character) {
            locked.socket().SendPacket(
                login::CreateNewCharacterResult(created->code));
            return;
          }
          const game::character::CharacterData& character = *created->character;
          util::LogInfo("[LoginServer] {} created character {} ({}), job {}.",
                        locked.socket().address(),
                        character.character_stat().character_name,
                        character.id(), character.character_stat().job);
          locked.socket().SendPacket(
              login::CreateNewCharacterResultSuccess(character));
        });
      });
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kSelectCharacter) {
  SelectCharacterInfo info;
  info.character_id = packet.Decode4();
  info.mac_addresses = packet.DecodeStr();
  info.hardware_id = packet.DecodeStr();
  if (packet.failed()) {
    return;
  }
  RunSelectCharacter(server, client, login::LoginOpt::kNoPic, std::move(info),
                     {});
}

LONEMS_PACKET_HANDLER(LoginServer,
                      opcode::Client::kSelectCharacterWithRegisterSPW) {
  // CLogin::SendSelectCharPacket 0x9DAB7E: two literal 1 bytes, no source
  [[maybe_unused]] const uint8_t constant_one_1 = packet.Decode1();
  [[maybe_unused]] const uint8_t constant_one_2 = packet.Decode1();
  SelectCharacterInfo info;
  info.character_id = packet.Decode4();
  info.mac_addresses = packet.DecodeStr();
  info.hardware_id = packet.DecodeStr();
  const std::string_view new_pic = packet.DecodeStr();
  if (packet.failed()) {
    return;
  }
  if (!IsValidPic(new_pic)) {
    client.socket().SendPacket(login::SelectCharacterResult(
        login::SelectCharacterResultCode::kSystemError));
    return;
  }
  RunSelectCharacter(server, client, login::LoginOpt::kRegisterPic,
                     std::move(info), {.new_pic = std::string(new_pic)});
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kSelectCharacterWithSPW) {
  const std::string_view pic = packet.DecodeStr();
  SelectCharacterInfo info;
  info.character_id = packet.Decode4();
  // CLogin::Update 0x9E1DC5: CLogin+824, cleared when the PIC is entered
  [[maybe_unused]] const uint8_t login_flag_824 = packet.Decode1();
  info.mac_addresses = packet.DecodeStr();
  info.hardware_id = packet.DecodeStr();
  if (packet.failed()) {
    return;
  }
  if (!IsValidPic(pic)) {
    client.socket().SendPacket(
        login::CheckSpwResult(login::CheckSpwResultCode::kIncorrectSpw));
    return;
  }
  RunSelectCharacter(server, client, login::LoginOpt::kEnterPic,
                     std::move(info), {.entered_pic = std::string(pic)});
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kDeleteCharacter) {
  const std::string_view pic = packet.DecodeStr();
  const uint32_t character_id = packet.Decode4();
  const std::optional<WorldSelection> selection = WorldSelected(client);
  if (packet.failed() || !selection || client.request_pending() ||
      RefuseWithoutPic(client, *selection, character_id, pic)) {
    return;
  }
  RunCharacterDeleteRequest(
      server, client, LoginRequest::kDeleteCharacter, character_id, *selection,
      std::string(pic), GuildMasterRule::kRefuse, &db::DeleteCharacter,
      [parties =
           server.parties().Find(std::to_underlying(selection->world.world_id)),
       guilds = server.FindGuildService(
           std::to_underlying(selection->world.world_id)),
       dojang = server.FindDojangService(
           std::to_underlying(selection->world.world_id)),
       star_planet = server.FindStarPlanetService(
           std::to_underlying(selection->world.world_id)),
       tower_rank = server.FindTowerRankService(
           std::to_underlying(selection->world.world_id)),
       friends = server.FindFriendService(
           std::to_underlying(selection->world.world_id))](
          uint32_t id, const db::Result<DeleteOutcome>& outcome) {
        const login::DeleteCharacterResultCode code =
            DeleteResultCode("Deletion", id, outcome);
        if (code == login::DeleteCharacterResultCode::kSuccess) {
          util::LogInfo("[LoginServer] Character {} deleted.", id);
          if (parties != nullptr) {
            parties->OnCharacterDeleted(id);
          }
          if (guilds != nullptr) {
            guilds->OnCharacterDeleted(id);
          }
          if (dojang != nullptr) {
            dojang->OnCharacterDeleted(id);
          }
          if (star_planet != nullptr) {
            star_planet->OnCharacterDeleted(id);
          }
          if (tower_rank != nullptr) {
            tower_rank->OnCharacterDeleted(id);
          }
          if (friends != nullptr) {
            friends->OnCharacterDeleted(id);
          }
        }
        return login::DeleteCharacterResult(id, code);
      });
}

LONEMS_PACKET_HANDLER(LoginServer,
                      opcode::Client::kReservedDeleteCharacterConfirm) {
  const std::string_view pic = packet.DecodeStr();
  const uint32_t character_id = packet.Decode4();
  const std::optional<WorldSelection> selection = WorldSelected(client);
  if (packet.failed() || !selection || client.request_pending() ||
      RefuseWithoutPic(client, *selection, character_id, pic)) {
    return;
  }
  RunCharacterDeleteRequest(
      server, client, LoginRequest::kReservedDeleteCharacterConfirm,
      character_id, *selection, std::string(pic), GuildMasterRule::kRefuse,
      [](db::Connection& connection, uint32_t id, db::CharacterOwner owner) {
        return db::DeleteReservedCharacter(
            connection, id, owner,
            util::NowUnixMillis() - kReservedDeleteDelayMillis);
      },
      [parties =
           server.parties().Find(std::to_underlying(selection->world.world_id)),
       guilds = server.FindGuildService(
           std::to_underlying(selection->world.world_id)),
       dojang = server.FindDojangService(
           std::to_underlying(selection->world.world_id)),
       star_planet = server.FindStarPlanetService(
           std::to_underlying(selection->world.world_id)),
       tower_rank = server.FindTowerRankService(
           std::to_underlying(selection->world.world_id)),
       friends = server.FindFriendService(
           std::to_underlying(selection->world.world_id))](
          uint32_t id, const db::Result<DeleteOutcome>& outcome) {
        const login::DeleteCharacterResultCode code =
            DeleteResultCode("Reserved deletion", id, outcome);
        if (code == login::DeleteCharacterResultCode::kSuccess) {
          util::LogInfo("[LoginServer] Reserved character {} deleted.", id);
          if (parties != nullptr) {
            parties->OnCharacterDeleted(id);
          }
          if (guilds != nullptr) {
            guilds->OnCharacterDeleted(id);
          }
          if (dojang != nullptr) {
            dojang->OnCharacterDeleted(id);
          }
          if (star_planet != nullptr) {
            star_planet->OnCharacterDeleted(id);
          }
          if (tower_rank != nullptr) {
            tower_rank->OnCharacterDeleted(id);
          }
          if (friends != nullptr) {
            friends->OnCharacterDeleted(id);
          }
        }
        return login::DeleteCharacterResult(id, code);
      });
}

LONEMS_PACKET_HANDLER(LoginServer,
                      opcode::Client::kReservedDeleteCharacterCancel) {
  const uint32_t character_id = packet.Decode4();
  const std::optional<WorldSelection> selection = WorldSelected(client);
  if (packet.failed() || !selection || client.request_pending()) {
    return;
  }
  RunCharacterDeleteRequest(
      server, client, LoginRequest::kReservedDeleteCharacterCancel,
      character_id, *selection, std::nullopt, GuildMasterRule::kAllow,
      &db::CancelReservedDeleteCharacter,
      [](uint32_t id, const db::Result<DeleteOutcome>& outcome) {
        if (!outcome) {
          util::LogError(
              "[LoginServer] Cancelling the deletion of character {} failed: "
              "{} ({})",
              id, outcome.error().message, outcome.error().code);
        }
        return login::ReservedDeleteCharacterCancelResult(
            id, outcome && *outcome == DeleteOutcome::kDone
                    ? login::ReservedDeleteCharacterCancelResultCode::kSuccess
                    : login::ReservedDeleteCharacterCancelResultCode::kDbFail);
      });
}

}  // namespace lonems::server
