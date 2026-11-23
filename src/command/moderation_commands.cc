#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "account/account.h"
#include "client/client_identity.h"
#include "command/command.h"
#include "db/account_repository.h"
#include "db/cash_shop_repository.h"
#include "db/connection.h"
#include "game/anti_macro/anti_macro.h"
#include "game/constants/character/anti_macro_constants.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/anti_macro_packet.h"
#include "server/channel/channel_server.h"
#include "server/migration/account_sessions.h"
#include "user/anti_macro/user_anti_macro.h"
#include "user/user.h"
#include "util/ascii.h"
#include "util/log.h"
#include "util/time.h"

namespace lonems::command {

namespace {

using account::BlockReason;
using game::anti_macro::AntiMacroGate;
using game::anti_macro::AntiMacroStartResult;
using game::anti_macro::AntiMacroType;

struct BlockReasonName {
  std::string_view name;
  BlockReason reason;
};

// The type keys of Etc/BlockReason.img, lower case
constexpr std::array<BlockReasonName, 16> kBlockReasonNames = {{
    {.name = "hack", .reason = BlockReason::kHack},
    {.name = "bot", .reason = BlockReason::kBot},
    {.name = "ad", .reason = BlockReason::kAd},
    {.name = "harass", .reason = BlockReason::kHarass},
    {.name = "curse", .reason = BlockReason::kCurse},
    {.name = "scam", .reason = BlockReason::kScam},
    {.name = "misconduct", .reason = BlockReason::kMisconduct},
    {.name = "sell", .reason = BlockReason::kSell},
    {.name = "icash", .reason = BlockReason::kIcash},
    {.name = "temp", .reason = BlockReason::kTemp},
    {.name = "gm", .reason = BlockReason::kGm},
    {.name = "iprogram", .reason = BlockReason::kIProgram},
    {.name = "megaphone", .reason = BlockReason::kMegaphone},
    {.name = "solicitation", .reason = BlockReason::kSolicitation},
    {.name = "bugexploitation", .reason = BlockReason::kBugExploitation},
    {.name = "manualtemporaryblock",
     .reason = BlockReason::kManualTemporaryBlock},
}};

constexpr std::string_view kBanUsage = "<character> <reason> [days]";
constexpr std::string_view kLieDetectorUsage =
    "me | <character> | field | status <character> | cancel <character>";
constexpr int32_t kMaxBanDays = 36500;

std::optional<BlockReason> ParseBlockReason(const std::string_view text) {
  const auto* const found = std::ranges::find_if(
      kBlockReasonNames, [text](const BlockReasonName& entry) {
        return util::EqualsIgnoreCase(entry.name, text);
      });
  if (found == kBlockReasonNames.end()) {
    return std::nullopt;
  }
  return found->reason;
}

// A chat line to a moderator a database reply finds again by its weak pointer
void SendModerationReply(const std::weak_ptr<user::User>& weak,
                         const std::string_view text) {
  const std::shared_ptr<user::User> user = weak.lock();
  if (user == nullptr || user->state() == user::UserState::kDetached) {
    return;
  }
  user->socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, text));
}

enum class BlockScope : uint8_t {
  kAccount,
  kMachine,
};

struct BlockWrite {
  std::string name;
  uint32_t own_account_id = 0;
  BlockReason reason = BlockReason::kNone;
  int64_t expire = 0;
  BlockScope scope = BlockScope::kAccount;
  int64_t now = 0;
};

enum class BlockWriteOutcome : uint8_t {
  kWritten,
  kNoCharacter,
  kOwnAccount,
  kNoMachine,
  kOwnMachine,
};

struct BlockWriteResult {
  BlockWriteOutcome outcome = BlockWriteOutcome::kWritten;
  uint32_t account_id = 0;
  client::MachineId machine_id{};
  // A machine ban: every account whose last login came from that machine
  std::vector<uint32_t> machine_accounts;
  // An account unban: machine blocks still active. A machine unban: removed
  uint64_t machine_blocks = 0;
};

BlockWriteResult MakeBlockResult(const BlockWriteOutcome outcome,
                                 const uint32_t account_id) {
  BlockWriteResult result;
  result.outcome = outcome;
  result.account_id = account_id;
  return result;
}

constexpr uint32_t kMaxMachineAccounts = 64;

db::Result<BlockWriteResult> WriteAccountBlock(db::Connection& connection,
                                               const BlockWrite& write,
                                               const uint32_t account_id) {
  if (auto updated = db::UpdateAccountBlock(connection, account_id,
                                            std::to_underlying(write.reason),
                                            write.expire);
      !updated) {
    return std::unexpected(std::move(updated.error()));
  }
  BlockWriteResult result =
      MakeBlockResult(BlockWriteOutcome::kWritten, account_id);
  if (write.reason == BlockReason::kNone) {
    auto left = db::CountActiveMachineBlocksOfAccount(connection, account_id,
                                                      write.now);
    if (!left) {
      return std::unexpected(std::move(left.error()));
    }
    result.machine_blocks = *left;
  }
  return result;
}

db::Result<BlockWriteResult> WriteMachineBlock(db::Connection& connection,
                                               const BlockWrite& write,
                                               const uint32_t account_id) {
  auto machine = db::FindAccountLastMachineId(connection, account_id);
  if (!machine) {
    return std::unexpected(std::move(machine.error()));
  }
  if (!*machine || client::IsBlankMachineId(**machine)) {
    return MakeBlockResult(BlockWriteOutcome::kNoMachine, account_id);
  }
  auto own = db::FindAccountLastMachineId(connection, write.own_account_id);
  if (!own) {
    return std::unexpected(std::move(own.error()));
  }
  if (*own && **own == **machine) {
    return MakeBlockResult(BlockWriteOutcome::kOwnMachine, account_id);
  }
  auto written = connection.Transaction([&] -> db::Status {
    if (auto updated = db::UpdateAccountBlock(connection, account_id,
                                              std::to_underlying(write.reason),
                                              write.expire);
        !updated) {
      return updated;
    }
    return db::UpsertMachineBlock(
        connection, **machine,
        db::MachineBlock{.block_reason = std::to_underlying(write.reason),
                         .block_expire = write.expire},
        account_id, write.now);
  });
  if (!written) {
    return std::unexpected(std::move(written.error()));
  }
  auto accounts = db::FindAccountsByLastMachineId(connection, **machine,
                                                  kMaxMachineAccounts);
  if (!accounts) {
    return std::unexpected(std::move(accounts.error()));
  }
  BlockWriteResult result =
      MakeBlockResult(BlockWriteOutcome::kWritten, account_id);
  result.machine_id = **machine;
  result.machine_accounts = std::move(*accounts);
  return result;
}

db::Result<BlockWriteResult> LiftMachineBlock(db::Connection& connection,
                                              const uint32_t account_id) {
  auto lifted = connection.Transaction([&] -> db::Result<uint64_t> {
    if (auto updated = db::UpdateAccountBlock(
            connection, account_id, std::to_underlying(BlockReason::kNone), 0);
        !updated) {
      return std::unexpected(std::move(updated.error()));
    }
    return db::DeleteMachineBlocksOfAccount(connection, account_id);
  });
  if (!lifted) {
    return std::unexpected(std::move(lifted.error()));
  }
  BlockWriteResult result =
      MakeBlockResult(BlockWriteOutcome::kWritten, account_id);
  result.machine_blocks = *lifted;
  return result;
}

db::Result<BlockWriteResult> WriteBlock(db::Connection& connection,
                                        const BlockWrite& write) {
  auto found = db::FindCharacterAccountByName(connection, write.name);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  if (!*found) {
    return MakeBlockResult(BlockWriteOutcome::kNoCharacter, 0);
  }
  const uint32_t account_id = (*found)->account_id;
  if (account_id == write.own_account_id) {
    return MakeBlockResult(BlockWriteOutcome::kOwnAccount, account_id);
  }
  if (write.scope == BlockScope::kAccount) {
    return WriteAccountBlock(connection, write, account_id);
  }
  return write.reason == BlockReason::kNone
             ? LiftMachineBlock(connection, account_id)
             : WriteMachineBlock(connection, write, account_id);
}

// False after the reply that says why nothing was written
bool ReplyBlockRefusal(const std::weak_ptr<user::User>& weak,
                       const std::string_view name,
                       const BlockWriteOutcome outcome) {
  switch (outcome) {
    case BlockWriteOutcome::kNoCharacter:
      SendModerationReply(weak, std::format("No character named {}.", name));
      return false;
    case BlockWriteOutcome::kOwnAccount:
      SendModerationReply(weak, "That is your own account.");
      return false;
    case BlockWriteOutcome::kNoMachine:
      SendModerationReply(
          weak, std::format("{} has no machine id on record, {}ban blocks "
                            "the account alone.",
                            name, kCommandPrefix));
      return false;
    case BlockWriteOutcome::kOwnMachine:
      SendModerationReply(weak, "That is your own machine.");
      return false;
    case BlockWriteOutcome::kWritten:
      return true;
  }
  return true;
}

void FinishAccountBlock(server::ChannelServer& server,
                        const std::weak_ptr<user::User>& weak,
                        const std::string_view name, const uint32_t admin_id,
                        const bool ban, const BlockWriteResult& result) {
  util::LogWarn("[Moderation] {} account {} ({}) by character {}",
                ban ? "Banned" : "Unbanned", result.account_id, name, admin_id);
  if (ban) {
    server.migrations().Revoke(result.account_id);
    server.sessions().CloseEverywhere(result.account_id);
  }
  std::string reply =
      std::format("{} the account of {}.", ban ? "Banned" : "Unbanned", name);
  if (result.machine_blocks != 0) {
    reply += std::format(" Its machine is still blocked, {}unhwban lifts that.",
                         kCommandPrefix);
  }
  SendModerationReply(weak, reply);
}

void FinishMachineBlock(server::ChannelServer& server,
                        const std::weak_ptr<user::User>& weak,
                        const std::string_view name, const uint32_t admin_id,
                        const bool ban, const BlockWriteResult& result) {
  if (!ban) {
    util::LogWarn(
        "[Moderation] Unbanned account {} ({}) and {} machine blocks by "
        "character {}",
        result.account_id, name, result.machine_blocks, admin_id);
    SendModerationReply(
        weak, std::format("Unbanned the account of {} and lifted {} machine "
                          "block(s).",
                          name, result.machine_blocks));
    return;
  }
  util::LogWarn(
      "[Moderation] Banned machine {} and account {} ({}) by character {}, "
      "{} accounts last used it",
      util::HexDump(result.machine_id), result.account_id, name, admin_id,
      result.machine_accounts.size());
  for (const uint32_t account_id : result.machine_accounts) {
    server.migrations().Revoke(account_id);
    server.sessions().CloseEverywhere(account_id);
  }
  SendModerationReply(
      weak,
      std::format("Banned the account of {} and its machine, last used by "
                  "{}{} account(s).",
                  name,
                  result.machine_accounts.size() >= kMaxMachineAccounts
                      ? "at least "
                      : "",
                  result.machine_accounts.size()));
}

// Answered from done, then every role drops the accounts it closes
void RunBlockWrite(const CommandContext& context, BlockWrite write) {
  server::ChannelServer& server = context.server();
  const uint32_t admin_id = context.user().character_id();
  const bool ban = write.reason != BlockReason::kNone;
  const BlockScope scope = write.scope;
  std::string name = write.name;
  auto work = [write = std::move(write)](db::Connection& connection) {
    return WriteBlock(connection, write);
  };
  server.database().Run(
      context.user().account_id(), server.game_context().get_executor(),
      std::move(work),
      [&server, weak = context.user().weak_from_this(), name = std::move(name),
       admin_id, ban, scope](const db::Result<BlockWriteResult>& result) {
        if (!result) {
          util::LogError("[Moderation] {} of {} by {} failed: {}",
                         ban ? "Ban" : "Unban", name, admin_id,
                         result.error().message);
          SendModerationReply(
              weak, std::format("Failed: {}.", result.error().message));
          return;
        }
        if (!ReplyBlockRefusal(weak, name, result->outcome)) {
          return;
        }
        if (scope == BlockScope::kMachine) {
          FinishMachineBlock(server, weak, name, admin_id, ban, *result);
        } else {
          FinishAccountBlock(server, weak, name, admin_id, ban, *result);
        }
      });
}

void RunBanCommand(const CommandContext& context,
                   const std::string_view command, const BlockScope scope) {
  const std::span<const std::string_view> args = context.args();
  const std::optional<BlockReason> reason =
      args.size() >= 2 ? ParseBlockReason(args[1]) : std::nullopt;
  const std::optional<int32_t> days =
      args.size() == 3 ? ParseNumber<int32_t>(args[2]) : std::nullopt;
  if (!reason || args.size() > 3 ||
      (args.size() == 3 && (!days || *days < 1 || *days > kMaxBanDays))) {
    context.Reply("Usage: {}{} {}", kCommandPrefix, command, kBanUsage);
    std::string names;
    for (const BlockReasonName& entry : kBlockReasonNames) {
      names += names.empty() ? "Reasons: " : ", ";
      names += entry.name;
    }
    context.ReplyWrapped(ReplyStyle::kText, names);
    return;
  }
  const int64_t now = util::NowUnixMillis();
  const int64_t expire =
      days ? now + (int64_t{*days} *
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::days{1})
                        .count())
           : account::kPermanentBlockExpire;
  RunBlockWrite(context,
                BlockWrite{.name = std::string(args[0]),
                           .own_account_id = context.user().account_id(),
                           .reason = *reason,
                           .expire = expire,
                           .scope = scope,
                           .now = now});
}

void RunUnbanCommand(const CommandContext& context,
                     const std::string_view command, const BlockScope scope) {
  if (context.args().size() != 1) {
    context.Reply("Usage: {}{} <character>", kCommandPrefix, command);
    return;
  }
  RunBlockWrite(context,
                BlockWrite{.name = std::string(context.args()[0]),
                           .own_account_id = context.user().account_id(),
                           .reason = BlockReason::kNone,
                           .expire = 0,
                           .scope = scope,
                           .now = util::NowUnixMillis()});
}

std::string_view AntiMacroStartText(const AntiMacroStartResult result) {
  switch (result) {
    case AntiMacroStartResult::kStarted:
      return "started";
    case AntiMacroStartResult::kAlreadyOpen:
      return "already being tested";
    case AntiMacroStartResult::kNotInField:
      return "not in a field";
    case AntiMacroStartResult::kCooldown:
      return "tested too recently";
    case AntiMacroStartResult::kFieldLimit:
      return "in a field that forbids it";
    case AntiMacroStartResult::kBusy:
      return "busy (NPC, shop, trunk or trade)";
    case AntiMacroStartResult::kRenderFailed:
      return "picture failed, see the log";
  }
  return "refused";
}

bool IsAdminCharacter(const user::User& user) {
  return GetCommandGrade(user.account()) == CommandGrade::kAdmin;
}

void TestWholeField(const CommandContext& context) {
  user::User& admin = context.user();
  game::field::Field* field = admin.field();
  if (field == nullptr) {
    context.Reply("You are not in a field.");
    return;
  }
  const auto field_id = static_cast<uint32_t>(field->field_id());
  const auto channel =
      static_cast<uint32_t>(context.server().channel().channel_id() + 1);
  using net::packets::wvs_context::AntiMacroBombResultType;
  if ((static_cast<uint32_t>(field->field_template().field_limit()) &
       static_cast<uint32_t>(game::constants::kFieldOptAntiMacroLimit)) != 0) {
    admin.socket().SendPacket(net::packets::wvs_context::AntiMacroBombResult(
        AntiMacroBombResultType::kFailed, field_id, channel));
    return;
  }
  admin.socket().SendPacket(net::packets::wvs_context::AntiMacroBombResult(
      AntiMacroBombResultType::kSended, field_id, channel));
  const auto now = std::chrono::steady_clock::now();
  size_t tested = 0;
  for (user::User* user : field->user_pool().users()) {
    if (user == &admin || IsAdminCharacter(*user)) {
      continue;
    }
    if (user->anti_macro().StartAntiMacro(
            AntiMacroType::kBombRequest, admin.character_id(),
            AntiMacroGate::kChecked, now) == AntiMacroStartResult::kStarted) {
      ++tested;
    }
  }
  context.Reply("Lie Detector: {} tested in this field.", tested);
}

void ShowLieDetectorStatus(const CommandContext& context,
                           const user::User& target) {
  const game::character::CharacterDataEx& ex = target.character_data().ex();
  const std::string& name =
      target.character_data().character_stat().character_name;
  const std::optional<game::anti_macro::AntiMacroQuestion>& question =
      target.anti_macro().test().question();
  if (question) {
    const auto left = std::chrono::duration_cast<std::chrono::seconds>(
        question->deadline - std::chrono::steady_clock::now());
    context.Reply("{}: open test type {}, chance {}, refreshes {}, {} s left",
                  name, std::to_underlying(question->type),
                  question->chance + 1, question->refresh_count,
                  std::max<int64_t>(0, left.count()));
  } else {
    context.Reply("{}: no open test", name);
  }
  const std::string last =
      ex.anti_macro_last_at == 0
          ? std::string("never")
          : std::format(
                "{} min ago",
                (util::NowUnixMillis() - ex.anti_macro_last_at) /
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::minutes{1})
                        .count());
  context.Reply("Passed {}, failed {}, last test {}", ex.anti_macro_pass_count,
                ex.anti_macro_fail_count, last);
}

void RunLieDetector(const CommandContext& context) {
  const std::span<const std::string_view> args = context.args();
  if (args.size() == 1 && args[0] == "me") {
    const AntiMacroStartResult result =
        context.user().anti_macro().StartAntiMacro(
            AntiMacroType::kAutoRequest, 0, AntiMacroGate::kForced,
            std::chrono::steady_clock::now());
    context.Reply("Lie Detector on yourself: {}.", AntiMacroStartText(result));
    return;
  }
  if (context.grade() < CommandGrade::kAdmin || args.empty() ||
      args.size() > 2) {
    context.Reply("Usage: {}liedetector {}", kCommandPrefix,
                  context.grade() < CommandGrade::kAdmin
                      ? std::string_view("me")
                      : kLieDetectorUsage);
    return;
  }
  if (args.size() == 1 && args[0] == "field") {
    TestWholeField(context);
    return;
  }
  const std::string_view name = args.size() == 2 ? args[1] : args[0];
  user::User* target = context.server().FindUserByName(name);
  if (target == nullptr) {
    context.Reply("{} is not on this channel.", name);
    return;
  }
  if (args.size() == 2 && args[0] == "status") {
    ShowLieDetectorStatus(context, *target);
    return;
  }
  if (args.size() == 2 && args[0] == "cancel") {
    if (target->anti_macro().CancelAntiMacro()) {
      context.Reply("Ended the test of {}.", name);
    } else {
      context.Reply("{} has no open test.", name);
    }
    return;
  }
  if (args.size() != 1) {
    context.Reply("Usage: {}liedetector {}", kCommandPrefix, kLieDetectorUsage);
    return;
  }
  const AntiMacroStartResult result = target->anti_macro().StartAntiMacro(
      AntiMacroType::kAdminRequest, context.user().character_id(),
      AntiMacroGate::kForced, std::chrono::steady_clock::now());
  context.Reply("Lie Detector on {}: {}.", name, AntiMacroStartText(result));
}

void WarpInChannel(server::ChannelServer& server, user::User& admin,
                   const user::User& target) {
  server.field_manager().TransferUser(
      admin,
      game::field::TransferTarget{
          .field_id = target.field()->field_id(),
          .instance = game::field::kSharedInstance,
          .portal = 0,
          .spawn_position = game::field::FieldPoint{.x = target.position().x,
                                                    .y = target.position().y},
          .revive = false,
          .white_fade_in_out = false,
          .overlap_screen = false},
      game::field::FieldClock::now());
}

void WarpToLocation(server::ChannelServer& server, const uint32_t admin_id,
                    const std::string& name,
                    const std::optional<server::UserLocation>& location) {
  user::User* admin = server.FindUser(admin_id);
  if (admin == nullptr || admin->state() != user::UserState::kInField ||
      admin->field() == nullptr || admin->field()->instance() != nullptr ||
      admin->dead()) {
    return;
  }
  const auto reply = [admin](const std::string_view text) {
    admin->socket().SendPacket(net::packets::user::UserChatMsg(
        net::packets::user::ChatLogType::kSystem, text));
  };
  if (!location) {
    reply(std::format("{} is not online in this world.", name));
    return;
  }
  if (location->instanced) {
    reply(std::format("{} is in an instance of field {} on channel {}.", name,
                      location->field_id, location->channel_id + 1));
    return;
  }
  if (location->channel_id == server.channel().channel_id()) {
    const user::User* target = server.FindUser(location->character_id);
    if (target == nullptr || target->state() != user::UserState::kInField ||
        target->field() == nullptr || target->field()->instance() != nullptr) {
      reply(std::format("{} moved on, try again.", name));
      return;
    }
    WarpInChannel(server, *admin, *target);
    return;
  }
  const server::TransferChannelResult result = server.TransferChannel(
      *admin, location->channel_id, std::chrono::steady_clock::now(),
      location->field_id);
  if (result != server::TransferChannelResult::kMigrated) {
    reply(std::format("Cannot change channel now ({}).",
                      result == server::TransferChannelResult::kThrottled
                          ? "too soon"
                          : "refused"));
    return;
  }
  util::LogInfo("[Moderation] Character {} warps to {} on channel {}", admin_id,
                name, location->channel_id + 1);
}

}  // namespace

LONEMS_COMMAND("ban", kAdmin, kBanUsage,
               "Blocks a character's account, permanent without days.") {
  RunBanCommand(context, "ban", BlockScope::kAccount);
}

LONEMS_COMMAND("unban", kAdmin, "<character>",
               "Lifts the block on a character's account.") {
  RunUnbanCommand(context, "unban", BlockScope::kAccount);
}

LONEMS_COMMAND("hwban", kAdmin, kBanUsage,
               "Blocks a character's account and the machine it last used.") {
  RunBanCommand(context, "hwban", BlockScope::kMachine);
}

LONEMS_COMMAND("unhwban", kAdmin, "<character>",
               "Lifts the blocks on a character's account and its machine.") {
  RunUnbanCommand(context, "unhwban", BlockScope::kMachine);
}

LONEMS_COMMAND("kick", kAdmin, "<character>",
               "Disconnects a character's account wherever it is.") {
  if (context.args().size() != 1) {
    context.Reply("Usage: {}kick <character>", kCommandPrefix);
    return;
  }
  server::ChannelServer& server = context.server();
  const uint32_t admin_id = context.user().character_id();
  const std::string name(context.args()[0]);
  auto work = [name](db::Connection& connection) {
    return db::FindCharacterAccountByName(connection, name);
  };
  server.database().Run(
      context.user().account_id(), server.game_context().get_executor(),
      std::move(work),
      [&server, weak = context.user().weak_from_this(), name,
       admin_id](const db::Result<std::optional<db::CharacterAccount>>& found) {
        if (!found || !*found) {
          SendModerationReply(
              weak, found ? std::format("No character named {}.", name)
                          : std::format("Failed: {}.", found.error().message));
          return;
        }
        const uint32_t account_id = (*found)->account_id;
        if (!server.sessions().Find(account_id)) {
          SendModerationReply(weak, std::format("{} is not online.", name));
          return;
        }
        util::LogWarn("[Moderation] Kicked account {} ({}) by character {}",
                      account_id, name, admin_id);
        server.migrations().Revoke(account_id);
        server.sessions().CloseEverywhere(account_id);
        SendModerationReply(weak, std::format("Kicked {}.", name));
      });
}

LONEMS_COMMAND("warp", kAdmin, "<character>",
               "Takes you to a character on any channel of this world.") {
  if (context.args().size() != 1) {
    context.Reply("Usage: {}warp <character>", kCommandPrefix);
    return;
  }
  user::User& admin = context.user();
  const std::string_view name = context.args()[0];
  if (util::EqualsIgnoreCase(
          name, admin.character_data().character_stat().character_name)) {
    context.Reply("That is you.");
    return;
  }
  if (admin.field() == nullptr || admin.field()->instance() != nullptr ||
      admin.dead()) {
    context.Reply("Leave the instance (or revive) first.");
    return;
  }
  server::ChannelServer& server = context.server();
  if (const user::User* target = server.FindUserByName(name);
      target != nullptr && target->state() == user::UserState::kInField &&
      target->field() != nullptr) {
    if (target->field()->instance() != nullptr) {
      context.Reply("{} is in an instance of field {}.", name,
                    target->field()->field_id());
      return;
    }
    WarpInChannel(server, admin, *target);
    return;
  }
  server.LocateUser(
      std::string(name),
      [&server, admin_id = admin.character_id(), name = std::string(name)](
          const std::optional<server::UserLocation>& location) {
        WarpToLocation(server, admin_id, name, location);
      });
}

LONEMS_COMMAND("liedetector", kTester, kLieDetectorUsage,
               "Lie Detector test: yourself (tester) or others (admin).") {
  RunLieDetector(context);
}

LONEMS_COMMAND("ld", kTester, kLieDetectorUsage, "Short for liedetector.") {
  RunLieDetector(context);
}

}  // namespace lonems::command
