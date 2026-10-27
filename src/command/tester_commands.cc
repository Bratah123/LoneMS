#include "command/command.h"
#include "game/field/field.h"
#include "user/user.h"

namespace lonems::command {

LONEMS_COMMAND("pos", kTester, "", "Shows your field and position.") {
  const user::User& user = context.user();
  const user::FieldPosition& position = user.position();
  const game::field::Field* field = user.field();
  context.Reply("Field {} at ({}, {}), foothold {}.",
                field == nullptr ? 0 : field->field_id(), position.x,
                position.y, position.foothold);
}

}  // namespace lonems::command
