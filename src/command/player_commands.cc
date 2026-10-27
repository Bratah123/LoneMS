#include "command/command.h"
#include "user/user.h"

namespace lonems::command {

LONEMS_COMMAND("help", kPlayer, "", "Lists the commands you can use.") {
  const CommandGrade grade = GetCommandGrade(context.user().account());
  for (const Command& command : CommandRegistry::Instance().commands()) {
    if (command.grade > grade) {
      continue;
    }
    if (command.usage.empty()) {
      context.Reply("{}{} - {}", CommandPrefixFor(command.grade), command.name,
                    command.description);
    } else {
      context.Reply("{}{} {} - {}", CommandPrefixFor(command.grade),
                    command.name, command.usage, command.description);
    }
  }
}

}  // namespace lonems::command
