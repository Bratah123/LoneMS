#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "command/command.h"
#include "game/character/character_stat.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "wz/field_info.h"

namespace lonems::command {

LONEMS_COMMAND("level", kAdmin, "<level>", "Sets your level, EXP to 0.") {
  const std::optional<uint8_t> level =
      context.args().size() == 1 ? ParseNumber<uint8_t>(context.args()[0])
                                 : std::nullopt;
  if (!level || !context.user().SetLevel(*level)) {
    context.Reply("Usage: {}level <1-{}>", kCommandPrefix,
                  game::character::kMaxLevel);
    return;
  }
  context.Reply("Level set to {}.", *level);
}

LONEMS_COMMAND("map", kAdmin, "<field id> [portal]",
               "Moves you to a field, at a portal if given.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> field_id = args.size() == 1 || args.size() == 2
                                              ? ParseNumber<int32_t>(args[0])
                                              : std::nullopt;
  if (!field_id) {
    context.Reply("Usage: {}map <field id> [portal]", kCommandPrefix);
    return;
  }
  const wz::FieldTemplate* field = wz::FieldInfo::Get().GetField(*field_id);
  if (field == nullptr) {
    context.Reply("Field {} does not exist.", *field_id);
    return;
  }
  game::field::TransferTarget target;
  target.field_id = *field_id;
  if (args.size() == 2) {
    const wz::Portal* portal = field->GetPortalByName(args[1]);
    if (portal == nullptr) {
      context.Reply("Field {} has no portal {}.", *field_id, args[1]);
      return;
    }
    target.portal = static_cast<uint8_t>(portal->sn);
  }
  context.server().field_manager().TransferUser(context.user(), target,
                                                game::field::FieldClock::now());
}

}  // namespace lonems::command
