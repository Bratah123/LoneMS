#include "command/command.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>

#include "account/account.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::command {

namespace {

constexpr std::string_view kWhitespace = " \t";
constexpr std::string_view kReplyIndent = "    ";

std::string_view TrimReplyLeft(const std::string_view text) {
  const size_t start = text.find_first_not_of(' ');
  return start == std::string_view::npos ? std::string_view()
                                         : text.substr(start);
}

std::string_view TrimReplyRight(const std::string_view text) {
  const size_t end = text.find_last_not_of(' ');
  return end == std::string_view::npos ? std::string_view()
                                       : text.substr(0, end + 1);
}

// CUIStatusBar::CChatLog::IsFiltered 0x12E0900: types 12 to 26 pass every tab
constexpr net::packets::user::ChatLogType ChatLogTypeFor(
    const ReplyStyle style) {
  switch (style) {
    case ReplyStyle::kTitle:
      return net::packets::user::ChatLogType::kSpeakerChannel;
    case ReplyStyle::kNote:
      return net::packets::user::ChatLogType::kSpeakerWorldExPreview;
    case ReplyStyle::kText:
      break;
  }
  return net::packets::user::ChatLogType::kSystem;
}

std::string Join(const std::span<const std::string_view> names) {
  std::string joined;
  for (const std::string_view name : names) {
    if (!joined.empty()) {
      joined += ", ";
    }
    joined += name;
  }
  return joined;
}

}  // namespace

CommandGrade GetCommandGrade(const account::Account& account) {
  if (account.IsAdminAccount()) {
    return CommandGrade::kAdmin;
  }
  if (account.IsTesterAccount()) {
    return CommandGrade::kTester;
  }
  return CommandGrade::kPlayer;
}

void CommandContext::ReplyWrapped(const ReplyStyle style,
                                  const std::string_view text) const {
  std::string_view rest = TrimReplyRight(text);
  bool first = true;
  while (!rest.empty()) {
    const std::string_view indent = first ? "" : kReplyIndent;
    const size_t budget = kReplyLineLength - indent.size();
    if (rest.size() <= budget) {
      Reply(style, std::string(indent).append(rest));
      return;
    }
    size_t cut = rest.rfind(' ', budget);
    if (cut == std::string_view::npos || cut == 0) {
      cut = budget;
    }
    Reply(style,
          std::string(indent).append(TrimReplyRight(rest.substr(0, cut))));
    rest = TrimReplyLeft(rest.substr(cut));
    first = false;
  }
}

void CommandContext::Reply(const std::string_view text) const {
  Reply(ReplyStyle::kText, text);
}

void CommandContext::Reply(const ReplyStyle style,
                           const std::string_view text) const {
  user_.socket().SendPacket(
      net::packets::user::UserChatMsg(ChatLogTypeFor(style), text));
}

bool CommandRegistry::Register(const Command& command) {
  const auto found =
      std::ranges::lower_bound(commands_, command.name, {}, &Command::name);
  if (found != commands_.end() && found->name == command.name) {
    duplicates_.push_back(command.name);
    return false;
  }
  commands_.insert(found, command);
  return true;
}

const Command* CommandRegistry::Find(const std::string_view name) const {
  const auto found =
      std::ranges::lower_bound(commands_, name, {}, &Command::name);
  return found != commands_.end() && found->name == name ? &*found : nullptr;
}

void CommandRegistry::LogRegistrations() const {
  util::LogInfo("[Command] {} commands registered.", commands_.size());
  if (!duplicates_.empty()) {
    util::LogError("[Command] Commands registered twice: {}",
                   Join(duplicates_));
  }
}

char CommandPrefixFor(const CommandGrade grade) {
  return grade == CommandGrade::kPlayer ? kPlayerCommandPrefix : kCommandPrefix;
}

bool TryRun(server::ChannelServer& server, user::User& user,
            const std::string_view text) {
  if (text.empty() || (text.front() != kCommandPrefix &&
                       text.front() != kPlayerCommandPrefix)) {
    return false;
  }
  const char prefix = text.front();
  const CommandGrade account_grade = GetCommandGrade(user.account());
  const CommandGrade grade =
      prefix == kPlayerCommandPrefix ? CommandGrade::kPlayer : account_grade;
  const std::string_view body = text.substr(1);
  const std::string_view name =
      body.substr(0, std::min(body.find_first_of(kWhitespace), body.size()));
  const Command* command = CommandRegistry::Instance().Find(name);
  if (command == nullptr || command->grade > grade) {
    if (account_grade == CommandGrade::kPlayer) {
      return false;
    }
    const CommandContext context(server, user, {});
    context.Reply("Unknown command {}{}. Type {}help for the list.", prefix,
                  name, prefix);
    return true;
  }
  std::array<std::string_view, kMaxCommandArgs + 1> words{};
  size_t count = 0;
  std::string_view rest = body;
  while (true) {
    const size_t start = rest.find_first_not_of(kWhitespace);
    if (start == std::string_view::npos) {
      break;
    }
    rest.remove_prefix(start);
    const size_t end = std::min(rest.find_first_of(kWhitespace), rest.size());
    if (count == words.size()) {
      const CommandContext context(server, user, {});
      context.Reply("Too many arguments, a command takes at most {}.",
                    kMaxCommandArgs);
      return true;
    }
    words.at(count++) = rest.substr(0, end);
    rest.remove_prefix(end);
  }
  const CommandContext context(
      server, user,
      std::span<const std::string_view>(words).subspan(1, count - 1), grade);
  util::LogInfo("[Command] Character {} ran: {}", user.character_id(), text);
  command->function(context);
  return true;
}

}  // namespace lonems::command
