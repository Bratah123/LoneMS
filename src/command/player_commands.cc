#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "command/command.h"
#include "user/user.h"

namespace lonems::command {

namespace {

// The client splits a chat log line mid-word past 546 px less the scrollbar
constexpr size_t kHelpLineLength = 80;
constexpr std::string_view kHelpIndent = "    ";
constexpr std::string_view kHelpSeparator = "  ";
constexpr size_t kHelpPageSize = 8;
// Keeps the unknown name reply inside kHelpLineLength
constexpr size_t kHelpEchoLength = 24;

struct HelpGroup {
  CommandGrade grade = CommandGrade::kPlayer;
  std::string_view name;
  std::string_view title;
};

constexpr std::array kHelpGroups = {
    HelpGroup{
        .grade = CommandGrade::kPlayer, .name = "player", .title = "Player"},
    HelpGroup{
        .grade = CommandGrade::kTester, .name = "tester", .title = "Tester"},
    HelpGroup{.grade = CommandGrade::kAdmin, .name = "admin", .title = "Admin"},
};

std::string_view TrimLeft(const std::string_view text) {
  const size_t start = text.find_first_not_of(' ');
  return start == std::string_view::npos ? std::string_view()
                                         : text.substr(start);
}

std::string_view TrimRight(const std::string_view text) {
  const size_t end = text.find_last_not_of(' ');
  return end == std::string_view::npos ? std::string_view()
                                       : text.substr(0, end + 1);
}

// Breaks at the last space that fits, indenting every line after the first
std::vector<std::string> WrapLine(const std::string_view text) {
  std::vector<std::string> lines;
  std::string_view rest = TrimRight(text);
  while (!rest.empty()) {
    const std::string_view indent = lines.empty() ? "" : kHelpIndent;
    const size_t budget = kHelpLineLength - indent.size();
    if (rest.size() <= budget) {
      lines.push_back(std::string(indent).append(rest));
      break;
    }
    size_t cut = rest.rfind(' ', budget);
    if (cut == std::string_view::npos || cut == 0) {
      cut = budget;
    }
    lines.push_back(std::string(indent).append(TrimRight(rest.substr(0, cut))));
    rest = TrimLeft(rest.substr(cut));
  }
  return lines;
}

void ReplyWrapped(const CommandContext& context, const ReplyStyle style,
                  const std::string_view text) {
  for (const std::string& line : WrapLine(text)) {
    context.Reply(style, line);
  }
}

std::string UsageLine(const Command& command) {
  std::string line(1, CommandPrefixFor(command.grade));
  line += command.name;
  if (!command.usage.empty()) {
    line += ' ';
    line += command.usage;
  }
  return line;
}

std::vector<const Command*> GroupCommands(const CommandGrade grade) {
  std::vector<const Command*> commands;
  for (const Command& command : CommandRegistry::Instance().commands()) {
    if (command.grade == grade) {
      commands.push_back(&command);
    }
  }
  return commands;
}

const HelpGroup* FindGroup(const std::string_view name,
                           const CommandGrade view) {
  for (const HelpGroup& group : kHelpGroups) {
    if (group.name == name && group.grade <= view) {
      return &group;
    }
  }
  return nullptr;
}

const Command* FindVisibleCommand(std::string_view name,
                                  const CommandGrade view) {
  if (name.starts_with(kCommandPrefix) ||
      name.starts_with(kPlayerCommandPrefix)) {
    name.remove_prefix(1);
  }
  const Command* command = CommandRegistry::Instance().Find(name);
  return command != nullptr && command->grade <= view ? command : nullptr;
}

void ShowIndex(const CommandContext& context) {
  const CommandGrade view = context.grade();
  const char prefix = CommandPrefixFor(view);
  if (view == CommandGrade::kPlayer) {
    context.Reply(ReplyStyle::kTitle,
                  "Commands: {}help <command> shows how to use one", prefix);
  } else {
    context.Reply(ReplyStyle::kTitle,
                  "Commands: {}help <command> for one, {}help <group> for a "
                  "list",
                  prefix, prefix);
  }
  for (const HelpGroup& group : kHelpGroups) {
    if (group.grade > view) {
      continue;
    }
    const std::vector<const Command*> commands = GroupCommands(group.grade);
    if (commands.empty()) {
      continue;
    }
    std::string line(group.title);
    line += ':';
    for (const Command* command : commands) {
      line += kHelpSeparator;
      line += CommandPrefixFor(command->grade);
      line += command->name;
    }
    ReplyWrapped(context, ReplyStyle::kText, line);
  }
  const CommandGrade account = GetCommandGrade(context.user().account());
  if (account > view) {
    context.Reply(ReplyStyle::kNote, "Your staff commands: {}help",
                  CommandPrefixFor(account));
  }
}

void ShowGroup(const CommandContext& context, const HelpGroup& group,
               const uint32_t page) {
  const char prefix = CommandPrefixFor(context.grade());
  const std::vector<const Command*> commands = GroupCommands(group.grade);
  if (commands.empty()) {
    context.Reply("There are no {} commands.", group.name);
    return;
  }
  const size_t pages = (commands.size() + kHelpPageSize - 1) / kHelpPageSize;
  if (page < 1 || page > pages) {
    context.Reply("{} commands have pages 1 to {}.", group.title, pages);
    return;
  }
  if (pages == 1) {
    context.Reply(ReplyStyle::kTitle, "{} commands", group.title);
  } else {
    context.Reply(ReplyStyle::kTitle, "{} commands, page {} of {}", group.title,
                  page, pages);
  }
  const size_t first = (page - 1) * kHelpPageSize;
  const size_t count = std::min(kHelpPageSize, commands.size() - first);
  for (const Command* command :
       std::span<const Command* const>(commands).subspan(first, count)) {
    ReplyWrapped(context, ReplyStyle::kText, UsageLine(*command));
  }
  if (page < pages) {
    context.Reply(ReplyStyle::kNote, "Next page: {}help {} {}", prefix,
                  group.name, page + 1);
  } else {
    context.Reply(ReplyStyle::kNote, "{}help <command> shows what one does",
                  prefix);
  }
}

void ShowCommand(const CommandContext& context, const Command& command) {
  ReplyWrapped(context, ReplyStyle::kTitle, UsageLine(command));
  ReplyWrapped(context, ReplyStyle::kText, command.description);
}

}  // namespace

LONEMS_COMMAND("help", kPlayer, "[command | group] [page]",
               "Lists the commands you can use, or shows how to use one.") {
  const std::span<const std::string_view> args = context.args();
  const CommandGrade view = context.grade();
  const char prefix = CommandPrefixFor(view);
  if (args.empty()) {
    ShowIndex(context);
    return;
  }
  if (args.size() > 2) {
    context.Reply("Usage: {}help [command | group] [page]", prefix);
    return;
  }
  if (const HelpGroup* group = FindGroup(args[0], view); group != nullptr) {
    const std::optional<uint32_t> page = args.size() == 2
                                             ? ParseNumber<uint32_t>(args[1])
                                             : std::optional<uint32_t>(1);
    if (!page) {
      context.Reply("Usage: {}help {} [page]", prefix, group->name);
      return;
    }
    ShowGroup(context, *group, *page);
    return;
  }
  if (const Command* command = FindVisibleCommand(args[0], view);
      command != nullptr) {
    if (args.size() == 2) {
      context.Reply("Usage: {}help {}", prefix, command->name);
      return;
    }
    ShowCommand(context, *command);
    return;
  }
  context.Reply("No command or group named {}. Type {}help for the list.",
                args[0].substr(0, kHelpEchoLength), prefix);
}

}  // namespace lonems::command
