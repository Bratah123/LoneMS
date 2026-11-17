#ifndef LONEMS_COMMAND_COMMAND_H_
#define LONEMS_COMMAND_COMMAND_H_

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "account/account.h"

namespace lonems::server {
class ChannelServer;
}  // namespace lonems::server

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::command {

inline constexpr char kCommandPrefix = '!';
// This prefix runs only kPlayer commands, for every grade
inline constexpr char kPlayerCommandPrefix = '@';
inline constexpr size_t kMaxCommandArgs = 8;

// Who may run a command, from the account's grade codes. Ordered
enum class CommandGrade : uint8_t {
  kPlayer,
  kTester,
  kAdmin,
};

[[nodiscard]] CommandGrade GetCommandGrade(const account::Account& account);
[[nodiscard]] char CommandPrefixFor(CommandGrade grade);

// The client splits a chat log line mid-word past 546 px less the scrollbar
inline constexpr size_t kReplyLineLength = 80;

// How a reply line looks in the chat log. Every style shows on every chat tab
enum class ReplyStyle : uint8_t {
  // Light pink text, the plain Reply
  kText,
  // Dark blue text on a light blue bar
  kTitle,
  // Gray text
  kNote,
};

class CommandContext {
 public:
  CommandContext(server::ChannelServer& server, user::User& user,
                 std::span<const std::string_view> args,
                 const CommandGrade grade = CommandGrade::kPlayer)
      : server_(server), user_(user), args_(args), grade_(grade) {}

  [[nodiscard]] server::ChannelServer& server() const { return server_; }
  [[nodiscard]] user::User& user() const { return user_; }
  // The words after the command name
  [[nodiscard]] std::span<const std::string_view> args() const { return args_; }
  // The highest grade the typed prefix runs, kPlayer for @
  [[nodiscard]] CommandGrade grade() const { return grade_; }

  // One line in the user's own chat log
  void Reply(std::string_view text) const;
  template <typename... Args>
  void Reply(std::format_string<Args...> format, Args&&... args) const {
    Reply(std::string_view(std::format(format, std::forward<Args>(args)...)));
  }
  void Reply(ReplyStyle style, std::string_view text) const;
  // Breaks at spaces into kReplyLineLength lines, indenting all but the first
  void ReplyWrapped(ReplyStyle style, std::string_view text) const;
  template <typename... Args>
  void Reply(const ReplyStyle style, std::format_string<Args...> format,
             Args&&... args) const {
    Reply(style,
          std::string_view(std::format(format, std::forward<Args>(args)...)));
  }

 private:
  server::ChannelServer& server_;
  user::User& user_;
  std::span<const std::string_view> args_;
  CommandGrade grade_;
};

using CommandFunction = void (*)(const CommandContext&);

struct Command {
  std::string_view name;
  CommandGrade grade = CommandGrade::kAdmin;
  std::string_view usage;
  std::string_view description;
  CommandFunction function = nullptr;
};

class CommandRegistry {
 public:
  static CommandRegistry& Instance() {
    static CommandRegistry registry;
    return registry;
  }

  bool Register(const Command& command);
  [[nodiscard]] const Command* Find(std::string_view name) const;
  // Sorted by name
  [[nodiscard]] std::span<const Command> commands() const { return commands_; }
  void LogRegistrations() const;

 private:
  std::vector<Command> commands_;
  std::vector<std::string_view> duplicates_;
};

// True when the text was a command, so it is not shown as chat
[[nodiscard]] bool TryRun(server::ChannelServer& server, user::User& user,
                          std::string_view text);

template <typename T>
[[nodiscard]] std::optional<T> ParseNumber(const std::string_view text) {
  T value{};
  const char* begin = std::to_address(text.begin());
  const char* end = std::to_address(text.end());
  const auto [last, error] = std::from_chars(begin, end, value);
  if (error != std::errc{} || last != end) {
    return std::nullopt;
  }
  return value;
}

}  // namespace lonems::command

#define LONEMS_COMMAND_CONCAT_(a, b) a##b
#define LONEMS_COMMAND_CONCAT(a, b) LONEMS_COMMAND_CONCAT_(a, b)

#define LONEMS_COMMAND_IMPL(Name, Grade, Usage, Description, Function,    \
                            Registered)                                   \
  static void Function(const ::lonems::command::CommandContext& context); \
  [[maybe_unused]] static const bool Registered =                         \
      ::lonems::command::CommandRegistry::Instance().Register(            \
          ::lonems::command::Command{                                     \
              .name = Name,                                               \
              .grade = ::lonems::command::CommandGrade::Grade,            \
              .usage = Usage,                                             \
              .description = Description,                                 \
              .function = &Function});                                    \
  static void Function(                                                   \
      [[maybe_unused]] const ::lonems::command::CommandContext& context)

// LONEMS_COMMAND("level", kAdmin, "<level>", "Sets your level.") { ... }
#define LONEMS_COMMAND(Name, Grade, Usage, Description)                \
  LONEMS_COMMAND_IMPL(Name, Grade, Usage, Description,                 \
                      LONEMS_COMMAND_CONCAT(RunCommand_, __COUNTER__), \
                      LONEMS_COMMAND_CONCAT(kCommandRegistered_, __COUNTER__))

#endif  // LONEMS_COMMAND_COMMAND_H_
