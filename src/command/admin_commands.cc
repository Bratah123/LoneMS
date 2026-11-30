#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <limits>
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
#include "db/character_repository.h"
#include "db/connection.h"
#include "game/alba/alba.h"
#include "game/cash_shop/cash_shop_loader.h"
#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/cosmetic/cosmetic.h"
#include "game/character/level.h"
#include "game/character/new_character.h"
#include "game/constants/character/alba_constants.h"
#include "game/constants/instance/party_quest_constants.h"
#include "game/constants/item/enchant_constants.h"
#include "game/constants/mob/elite_mob_constants.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/evolving/evolving_system.h"
#include "game/field/defense/defense_game.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/field/multi_stage/multi_stage.h"
#include "game/field/party_quest/party_quest.h"
#include "game/field/pool/drop_pool.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/gachapon/gachapon.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/body_part.h"
#include "game/item/equipment_enchant.h"
#include "game/item/ex_grade_option.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "game/item/nebulite.h"
#include "game/item/potential.h"
#include "game/item/soul_weapon.h"
#include "game/item/zero_weapon.h"
#include "game/job/job.h"
#include "game/mob/elite_mob/elite_mob.h"
#include "game/mob/mob.h"
#include "game/monster_book/monster_book.h"
#include "game/reward/reward.h"
#include "game/reward_box/reward_box.h"
#include "game/shop/shop.h"
#include "game/skill/beast_tamer/beast_tamer.h"
#include "game/skill/resistance/demon/davenger.h"
#include "game/skill/resistance/wild_hunter/wild_hunter.h"
#include "game/skill/resistance/xenon/xenon.h"
#include "game/skill/skill_id.h"
#include "net/packets/user/user_packet.h"
#include "script/script_engine.h"
#include "server/alba_reward_library.h"
#include "server/cash_shop/cash_shop_library.h"
#include "server/channel/channel_server.h"
#include "server/channel/mini_room.h"
#include "server/channel/script_conversation.h"
#include "server/channel/star_planet_world_events.h"
#include "server/field_data_library.h"
#include "server/gachapon_library.h"
#include "server/migration/account_sessions.h"
#include "server/migration/migration.h"
#include "server/reward_library.h"
#include "server/script_reloader.h"
#include "server/shop_library.h"
#include "server/star_planet_library.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_familiars.h"
#include "user/companion/user_pets.h"
#include "user/inventory/user_evolving.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/inventory/user_monster_book.h"
#include "user/inventory/user_shop.h"
#include "user/look/user_look.h"
#include "user/quest/user_quests.h"
#include "user/script/user_conversation.h"
#include "user/social/user_guild.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/ascii.h"
#include "util/log.h"
#include "util/rng.h"
#include "util/time.h"
#include "world/channel.h"
#include "world/guild/guild_service.h"
#include "world/star_planet/star_planet_service.h"
#include "wz/familiar_info.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/mob_info.h"
#include "wz/monster_book_info.h"
#include "wz/npc_info.h"
#include "wz/pet_info.h"
#include "wz/quest_info.h"
#include "wz/string_info.h"

namespace lonems::command {

namespace {

std::string_view InventoryErrorReason(
    const game::inventory::InventoryError error) {
  using game::inventory::InventoryError;
  switch (error) {
    case InventoryError::kInventoryFull:
      return "the inventory is full";
    case InventoryError::kOnlyItem:
      return "you already have one";
    case InventoryError::kUnknownItem:
      return "the item does not exist";
    case InventoryError::kServerBusy:
      return "no item serial numbers are ready";
    default:
      return "the request is invalid";
  }
}

// The most kills one !droptest rolls
constexpr int32_t kMaxDropTestKills = 100;
// The most mobs one !mob spawns
constexpr int32_t kMaxMobCommandSpawns = 50;

// The most load errors a reload command lists in chat
constexpr size_t kReloadErrorReplyLines = 5;

// The user who ran a reload, when still in the game
std::shared_ptr<user::User> ReloadingUser(
    const std::weak_ptr<user::User>& weak) {
  std::shared_ptr<user::User> user = weak.lock();
  if (user == nullptr || user->state() == user::UserState::kDetached) {
    return nullptr;
  }
  return user;
}

void ReplyTo(user::User& user, const std::string& text) {
  user.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, text));
}

struct ReloadTexts {
  std::string_view log_tag;
  std::string_view library;
  std::string_view source;
  std::string_view failed;
  bool log_warnings = false;
};

// Reloads a data library, then replies with its first errors or the summary
template <typename Library, typename Summary>
void ReloadLibrary(const CommandContext& context, Library* const library,
                   const ReloadTexts& texts, Summary summary) {
  if (library == nullptr) {
    context.Reply("This channel has no {} library.", texts.library);
    return;
  }
  context.Reply("Reloading {} from {}.", texts.source,
                library->root().generic_string());
  library->Reload(
      context.server().game_context(),
      [weak = context.user().weak_from_this(), texts,
       summary = std::move(summary)](const Library::LoadResult& result) {
        for (const auto& error : result.errors) {
          util::LogError("{} {}", texts.log_tag, error.ToString());
        }
        if constexpr (requires { result.warnings; }) {
          if (texts.log_warnings) {
            for (const std::string& warning : result.warnings) {
              util::LogWarn("{} {}", texts.log_tag, warning);
            }
          }
        }
        const std::shared_ptr<user::User> user = ReloadingUser(weak);
        if (user == nullptr) {
          return;
        }
        if (!result.errors.empty()) {
          ReplyTo(*user, std::format("{} not reloaded: {} errors.",
                                     texts.failed, result.errors.size()));
          for (size_t i = 0;
               i < result.errors.size() && i < kReloadErrorReplyLines; ++i) {
            ReplyTo(*user, result.errors[i].ToString());
          }
          return;
        }
        ReplyTo(*user, summary(result));
      });
}

void ReloadScriptsCommand(const CommandContext& context) {
  server::ScriptReloader* reloader = context.server().script_reloader();
  if (reloader == nullptr) {
    context.Reply("This channel has no script reloader.");
    return;
  }
  context.Reply("Reloading scripts from {}.",
                reloader->root().generic_string());
  reloader->Reload(
      context.server().game_context(),
      [weak = context.user().weak_from_this()](
          const script::ScriptLoadResult& result) {
        for (const script::ScriptLoadError& error : result.errors) {
          util::LogError("[Script] {}: {}", error.path, error.message);
        }
        const std::shared_ptr<user::User> user = ReloadingUser(weak);
        if (user == nullptr) {
          return;
        }
        if (!result.errors.empty()) {
          ReplyTo(*user, std::format("Scripts not reloaded: {} errors.",
                                     result.errors.size()));
          for (size_t i = 0;
               i < result.errors.size() && i < kReloadErrorReplyLines; ++i) {
            ReplyTo(*user, std::format("{}: {}", result.errors[i].path,
                                       result.errors[i].message));
          }
          return;
        }
        ReplyTo(*user, std::format(
                           "Reloaded {} scripts and {} modules, {} recompiled.",
                           result.snapshot->scripts.size(),
                           result.snapshot->modules.size(), result.compiled));
      });
}

void ReloadGachaponCommand(const CommandContext& context) {
  ReloadLibrary(context, context.server().gachapon_library(),
                {.log_tag = "[Gachapon]",
                 .library = "gachapon",
                 .source = "the gachapon",
                 .failed = "Gachapon",
                 .log_warnings = true},
                [](const game::gachapon::GachaponLoadResult& result) {
                  return std::format("Reloaded {} gachapon pools ({} entries).",
                                     result.info->pools().size(),
                                     result.info->entry_count());
                });
}

void ReloadStarPlanetCommand(const CommandContext& context) {
  ReloadLibrary(context, context.server().star_planet_library(),
                {.log_tag = "[StarPlanet]",
                 .library = "Star Planet",
                 .source = "Star Planet",
                 .failed = "Star Planet",
                 .log_warnings = true},
                [](const game::star_planet::StarPlanetLoadResult& result) {
                  return std::format(
                      "Reloaded Star Planet ({} games, {} typing words).",
                      result.info->games.size(),
                      result.info->typing_words.size());
                });
}

void ReloadRewardsCommand(const CommandContext& context) {
  ReloadLibrary(context, context.server().reward_library(),
                {.log_tag = "[Reward]",
                 .library = "reward",
                 .source = "rewards",
                 .failed = "Rewards"},
                [](const game::reward::RewardLoadResult& result) {
                  return std::format("Reloaded rewards of {} mobs.",
                                     result.info->mobs().size());
                });
}

void ReloadAlbaCommand(const CommandContext& context) {
  ReloadLibrary(context, context.server().alba_reward_library(),
                {.log_tag = "[Alba]",
                 .library = "alba",
                 .source = "alba rewards",
                 .failed = "Alba rewards",
                 .log_warnings = true},
                [](const game::alba::AlbaRewardLoadResult& result) {
                  return std::format(
                      "Reloaded alba rewards ({} special equips).",
                      result.info->special_equip_count());
                });
}

// Replies to the user who ran a field data command, when still online
server::FieldDataLibrary::ReloadDone FieldDataReply(
    const CommandContext& context, std::string done_text) {
  return [weak = context.user().weak_from_this(),
          done_text = std::move(done_text)](
             const server::FieldDataReloadResult& result) {
    for (const game::field::FieldDataLoadError& error : result.load.errors) {
      util::LogError("[Field] {}", error.ToString());
    }
    for (const std::string& warning : result.load.warnings) {
      util::LogWarn("[Field] {}", warning);
    }
    const std::shared_ptr<user::User> user = ReloadingUser(weak);
    if (user == nullptr) {
      return;
    }
    if (!result.edit_error.empty()) {
      ReplyTo(*user,
              std::format("Field data not changed: {}.", result.edit_error));
      return;
    }
    if (!result.load.errors.empty()) {
      ReplyTo(*user, std::format("Field data not reloaded: {} errors.",
                                 result.load.errors.size()));
      for (size_t i = 0;
           i < result.load.errors.size() && i < kReloadErrorReplyLines; ++i) {
        ReplyTo(*user, result.load.errors[i].ToString());
      }
      return;
    }
    ReplyTo(*user, std::format("{} ({} fields, {} custom NPCs, {} warnings).",
                               done_text, result.load.info->fields().size(),
                               result.load.info->npc_count(),
                               result.load.warnings.size()));
  };
}

void ReloadFieldsCommand(const CommandContext& context) {
  server::FieldDataLibrary* library = context.server().field_data_library();
  if (library == nullptr) {
    context.Reply("This channel has no field data library.");
    return;
  }
  context.Reply("Reloading field data from {}.",
                library->root().generic_string());
  library->Reload(context.server().game_context(),
                  FieldDataReply(context, "Reloaded field data"));
}

constexpr std::string_view kPotentialUsage =
    "<equip position> <rank 0-4 | reveal | lines <id> [id] [id]> [bonus]";

// Shows the main lines at line 0's rank, or the bonus lines, as revealed
void RevealPotentialLines(game::item::ItemSlotEquip& equip, const bool bonus) {
  if (bonus) {
    equip.option.grade = static_cast<uint8_t>(
        equip.option.grade & ~game::item::kAdditionalHiddenGrade);
    return;
  }
  const auto rank = static_cast<uint8_t>(std::clamp(
      game::item::GetOptionGrade(equip.option.options[0]), 0,
      int32_t{std::to_underlying(game::item::PotentialGrade::kLegendary)}));
  equip.option.grade = static_cast<uint8_t>(
      (equip.option.grade & game::item::kAdditionalHiddenGrade) |
      game::item::kReleasedGrade | rank);
}

}  // namespace

LONEMS_COMMAND("npc", kTester, "add <npc id> | remove",
               "Places an NPC at your position in this field's file, or "
               "removes the nearest one the file placed.") {
  const std::span<const std::string_view> args = context.args();
  server::FieldDataLibrary* library = context.server().field_data_library();
  game::field::Field* field = context.user().field();
  if (library == nullptr || field == nullptr) {
    context.Reply("This channel has no field data library.");
    return;
  }
  const user::FieldPosition position = context.user().position();
  if (args.size() == 2 && args[0] == "add") {
    const std::optional<int32_t> npc_id = ParseNumber<int32_t>(args[1]);
    if (!npc_id || wz::NpcInfo::Get().GetNpcTemplate(*npc_id) == nullptr) {
      context.Reply("Npc {} does not exist.", args[1]);
      return;
    }
    if (!game::field::GetFootholdUnderneath(field->field_template(), position.x,
                                            position.y)) {
      context.Reply("There is no foothold under you.");
      return;
    }
    // The low move action bit is set while facing left, an unflipped NPC
    const game::field::FieldNpcEntry entry{
        .template_id = *npc_id,
        .x = position.x,
        .y = position.y,
        .flip = (position.move_action & 1) == 0};
    library->AddNpc(
        field->field_id(), entry, context.server().game_context(),
        FieldDataReply(context, std::format("Placed npc {} in field {}",
                                            *npc_id, field->field_id())));
    return;
  }
  if (args.size() == 1 && args[0] == "remove") {
    const game::field::FieldData* data = field->field_data();
    const game::field::FieldNpcPlacement* nearest = nullptr;
    int64_t nearest_distance = 0;
    for (const game::field::FieldNpcPlacement& npc :
         data != nullptr ? std::span(data->npcs)
                         : std::span<const game::field::FieldNpcPlacement>{}) {
      const int64_t dx = int64_t{npc.x} - position.x;
      const int64_t dy = int64_t{npc.cy} - position.y;
      const int64_t distance = (dx * dx) + (dy * dy);
      if (nearest == nullptr || distance < nearest_distance) {
        nearest = &npc;
        nearest_distance = distance;
      }
    }
    if (nearest == nullptr) {
      context.Reply("Field {} has no NPC placed by its file.",
                    field->field_id());
      return;
    }
    library->RemoveNpc(
        field->field_id(), *nearest, context.server().game_context(),
        FieldDataReply(context,
                       std::format("Removed npc {} at ({}, {}) from field {}",
                                   nearest->template_id, nearest->x, nearest->y,
                                   field->field_id())));
    return;
  }
  context.Reply("Usage: {}npc add <npc id> | remove", kCommandPrefix);
}

LONEMS_COMMAND("droptest", kTester, "<mob id> [times]",
               "Rolls a mob's drops at your position, as if you killed it.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> mob_id = args.size() == 1 || args.size() == 2
                                            ? ParseNumber<int32_t>(args[0])
                                            : std::nullopt;
  const std::optional<int32_t> times =
      args.size() == 2 ? ParseNumber<int32_t>(args[1]) : std::optional{1};
  if (!mob_id || !times || *times < 1 || *times > kMaxDropTestKills) {
    context.Reply("Usage: {}droptest <mob id> [1-{}]", kCommandPrefix,
                  kMaxDropTestKills);
    return;
  }
  const wz::MobTemplate* mob = wz::MobInfo::Get().GetMobTemplate(*mob_id);
  user::User& player = context.user();
  game::field::Field* field = player.field();
  if (mob == nullptr || field == nullptr) {
    context.Reply("Mob {} does not exist.", *mob_id);
    return;
  }
  const std::array<uint32_t, 1> killers = {player.character_id()};
  size_t dropped = 0;
  for (int32_t i = 0; i < *times; ++i) {
    dropped += field->DropRewards(
        *mob, player.position().x, player.position().y,
        game::field::kNoDropSource, killers, std::chrono::milliseconds::zero(),
        game::field::FieldClock::now());
  }
  context.Reply("Mob {} dropped {} items in {} kills.", *mob_id, dropped,
                *times);
}

LONEMS_COMMAND("mob", kTester, "<mob id> [count] | clear",
               "Spawns mobs at your position, or removes every mob here.") {
  const std::span<const std::string_view> args = context.args();
  user::User& user = context.user();
  game::field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  if (args.size() == 1 && args[0] == "clear") {
    context.Reply("Removed {} mobs.",
                  field->RemoveMobs(game::field::FieldClock::now()));
    return;
  }
  const std::optional<int32_t> mob_id = args.size() == 1 || args.size() == 2
                                            ? ParseNumber<int32_t>(args[0])
                                            : std::nullopt;
  const std::optional<int32_t> count =
      args.size() == 2 ? ParseNumber<int32_t>(args[1]) : std::optional{1};
  if (!mob_id || !count || *count < 1 || *count > kMaxMobCommandSpawns) {
    context.Reply("Usage: {}mob <mob id> [1-{}] | clear", kCommandPrefix,
                  kMaxMobCommandSpawns);
    return;
  }
  if (wz::MobInfo::Get().GetMobTemplate(*mob_id) == nullptr) {
    context.Reply("Mob {} does not exist.", *mob_id);
    return;
  }
  int32_t spawned = 0;
  while (spawned < *count &&
         field->SpawnMob(*mob_id, user.position().x, user.position().y)) {
    ++spawned;
  }
  if (spawned < *count) {
    context.Reply(
        "Spawned {} of {} mob {}: no floor under you or too many "
        "mobs here.",
        spawned, *count, *mob_id);
    return;
  }
  context.Reply("Spawned {} mob {}.", spawned, *mob_id);
}

LONEMS_COMMAND("mobzone", kTester, "<zone>",
               "Shows a zone on the nearest mob with a Mob.wz mobZone.") {
  const std::optional<int32_t> zone =
      context.args().size() == 1 ? ParseNumber<int32_t>(context.args()[0])
                                 : std::nullopt;
  user::User& user = context.user();
  game::field::Field* field = user.field();
  if (!zone || field == nullptr) {
    context.Reply("Usage: {}mobzone <zone>", kCommandPrefix);
    return;
  }
  const game::mob::Mob* nearest = nullptr;
  int64_t nearest_distance = 0;
  for (const game::mob::Mob& mob : field->mob_pool().mobs()) {
    if (mob.dead() || !mob.mob_template().has_mob_zone()) {
      continue;
    }
    const int64_t dx = mob.x() - user.position().x;
    const int64_t dy = mob.y() - user.position().y;
    const int64_t distance = (dx * dx) + (dy * dy);
    if (nearest == nullptr || distance < nearest_distance) {
      nearest = &mob;
      nearest_distance = distance;
    }
  }
  if (nearest == nullptr) {
    context.Reply("No mob here has a mobZone.");
    return;
  }
  const uint32_t mob_id = nearest->object_id();
  const int32_t template_id = nearest->template_id();
  const size_t zones = nearest->mob_template().mob_zones().size();
  if (!field->SetMobZone(mob_id, *zone)) {
    context.Reply("Mob {} ({}) has zones 0 to {}.", mob_id, template_id, zones);
    return;
  }
  context.Reply("Mob {} ({}) shows zone {}.", mob_id, template_id, *zone);
}

LONEMS_COMMAND("level", kTester, "<level>", "Sets your level, EXP to 0.") {
  const std::optional<uint8_t> level =
      context.args().size() == 1 ? ParseNumber<uint8_t>(context.args()[0])
                                 : std::nullopt;
  if (!level || !context.user().stat().SetLevel(*level)) {
    context.Reply("Usage: {}level <1-{}>", kCommandPrefix,
                  game::character::kMaxLevel);
    return;
  }
  context.Reply("Level set to {}.", *level);
}

LONEMS_COMMAND("beastmode", kTester, "<0-4>",
               "Sets your Beast Tamer mode, 0 for none, as its skill does.") {
  const std::optional<uint8_t> mode =
      context.args().size() == 1 ? ParseNumber<uint8_t>(context.args()[0])
                                 : std::nullopt;
  if (!mode || *mode >= game::skill::kBeastTamerModeCount) {
    context.Reply("Usage: {}beastmode <0-{}>", kCommandPrefix,
                  game::skill::kBeastTamerModeCount - 1);
    return;
  }
  user::User& user = context.user();
  if (!game::job::IsBeastTamerJob(user.character_data().character_stat().job)) {
    context.Reply("Only a Beast Tamer has an animal mode.");
    return;
  }
  game::skill::SetBeastTamerMode(
      user, static_cast<game::skill::BeastTamerMode>(*mode));
  context.Reply("Beast Tamer mode set to {}.", *mode);
}

LONEMS_COMMAND("soulmp", kTester, "<value>",
               "Sets the Soul Gauge of your worn Soul Weapon.") {
  const std::optional<uint16_t> value =
      context.args().size() == 1 ? ParseNumber<uint16_t>(context.args()[0])
                                 : std::nullopt;
  if (!value) {
    context.Reply("Usage: {}soulmp <value>", kCommandPrefix);
    return;
  }
  if (!context.user().item_upgrade().SetSoulMp(*value)) {
    context.Reply("Wear a Soul Weapon first.");
    return;
  }
  context.Reply("Soul Gauge set to {} / {}.",
                context.user().character_data().ex().soul_mp,
                context.user().item_upgrade().worn_soul_weapon().soul_max);
}

LONEMS_COMMAND("look", kTester, "<skin | face id | hair id>",
               "Changes your skin, face or hair by the id's range.") {
  const std::optional<int32_t> id =
      context.args().size() == 1 ? ParseNumber<int32_t>(context.args()[0])
                                 : std::nullopt;
  if (!id) {
    context.Reply("Usage: {}look <skin | face id | hair id>", kCommandPrefix);
    return;
  }
  user::User& user = context.user();
  bool changed = false;
  switch (game::character::LookKindOf(*id)) {
    case game::character::LookKind::kSkin:
      changed = std::in_range<uint8_t>(*id) &&
                user.look().SetSkin(static_cast<uint8_t>(*id));
      break;
    case game::character::LookKind::kFace:
      changed = user.look().SetFace(*id);
      break;
    case game::character::LookKind::kHair:
      changed = user.look().SetHair(*id);
      break;
  }
  if (!changed) {
    context.Reply("{} has no Character.wz art or is your current look.", *id);
    return;
  }
  context.Reply("Look set to {}.", *id);
}

LONEMS_COMMAND("enchant", kTester, "",
               "Opens the Equipment Enchant window (level 20 or above).") {
  if (!context.user().conversation().OpenUI(
          game::constants::kEquipmentEnchantUiType)) {
    context.Reply("The Equipment Enchant window needs level {}.",
                  game::constants::kEquipmentEnchantMinLevel);
  }
}

LONEMS_COMMAND("itemstate", kTester, "<equip position>",
               "Shows the upgrade counters of an equip (negative when worn).") {
  const std::optional<int16_t> position =
      context.args().size() == 1 ? ParseNumber<int16_t>(context.args()[0])
                                 : std::nullopt;
  const game::inventory::InventoryItem* slot =
      position ? context.user()
                     .character_data()
                     .inventory(game::inventory::InventoryType::kEquip)
                     .Find(*position)
               : nullptr;
  const auto* equip = slot != nullptr
                          ? std::get_if<game::item::ItemSlotEquip>(&slot->item)
                          : nullptr;
  if (equip == nullptr) {
    context.Reply("Usage: {}itemstate <equip position>", kCommandPrefix);
    return;
  }
  const game::item::ItemSlotEquipBase& item = equip->item;
  context.Reply(
      "{}: ruc {} cuc {} iuc {} stars {} attribute 0x{:X} state 0x{:X} "
      "special 0x{:X}",
      equip->base.item_id, item.ruc, item.cuc, item.iuc, equip->option.chuc,
      static_cast<uint16_t>(item.attribute), item.item_state,
      static_cast<uint16_t>(item.special_attribute));
  const game::item::ItemSlotEquipBase stats = game::item::GetEquipStats(*equip);
  context.Reply(
      "STR {} DEX {} INT {} LUK {} HP {} MP {} ATT {} M.ATT {} DEF {} "
      "M.DEF {} with stars",
      stats.str, stats.dex, stats.int_, stats.luk, stats.max_hp, stats.max_mp,
      stats.pad, stats.mad, stats.pdd, stats.mdd);
  const auto& lines = equip->option.options;
  context.Reply(
      "Potential grade 0x{:X} (rank {}, {}), lines {} {} {}; bonus rank {} "
      "({}), lines {} {} {}",
      equip->option.grade, equip->GetGrade(),
      equip->IsReleased() ? "revealed" : "hidden", lines[0], lines[1], lines[2],
      equip->GetAdditionalGrade(),
      equip->IsAdditionalReleased() ? "revealed" : "hidden", lines[3], lines[4],
      lines[5]);
}

LONEMS_COMMAND("potential", kTester, kPotentialUsage,
               "Sets or reveals the potential of an equip (negative worn).") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int16_t> parsed =
      args.size() >= 2 ? ParseNumber<int16_t>(args[0]) : std::nullopt;
  const int16_t position = parsed.value_or(0);
  const game::inventory::InventoryItem* slot =
      position != 0 ? context.user()
                          .character_data()
                          .inventory(game::inventory::InventoryType::kEquip)
                          .Find(position)
                    : nullptr;
  const auto* equip = slot != nullptr
                          ? std::get_if<game::item::ItemSlotEquip>(&slot->item)
                          : nullptr;
  const wz::ItemTemplate* item =
      equip != nullptr ? wz::ItemInfo::Get().GetItem(equip->base.item_id)
                       : nullptr;
  const game::field::Field* field = context.user().field();
  if (item == nullptr || field == nullptr || field->rng() == nullptr) {
    context.Reply("Usage: {}potential {}", kCommandPrefix, kPotentialUsage);
    return;
  }
  game::item::ItemSlotEquip updated = *equip;
  const bool bonus = args.back() == "bonus";
  if (args[1] == "reveal") {
    updated = game::item::ReleasePotential(
                  {.equip = *equip, .equip_item = *item}, *field->rng())
                  .equip;
  } else if (args[1] == "lines") {
    const size_t count = args.size() - 2 - (bonus ? 1 : 0);
    if (count < 1 || count > game::item::kMainPotentialOptionCount) {
      context.Reply("Usage: {}potential {}", kCommandPrefix, kPotentialUsage);
      return;
    }
    const size_t first = bonus ? game::item::kMainPotentialOptionCount : 0;
    for (size_t line = 0; line < game::item::kMainPotentialOptionCount;
         ++line) {
      const std::optional<uint16_t> option =
          line < count ? ParseNumber<uint16_t>(args[2 + line])
                       : std::optional<uint16_t>(0);
      if (!option || (*option != 0 && wz::ItemOptionInfo::Get().GetItemOption(
                                          *option) == nullptr)) {
        context.Reply("{} is not an ItemOption.img id.", args[2 + line]);
        return;
      }
      updated.option.options[first + line] = *option;
    }
    RevealPotentialLines(updated, bonus);
  } else {
    const std::optional<uint8_t> rank = ParseNumber<uint8_t>(args[1]);
    if (!rank ||
        *rank > std::to_underlying(game::item::PotentialGrade::kLegendary)) {
      context.Reply("Usage: {}potential {}", kCommandPrefix, kPotentialUsage);
      return;
    }
    game::item::SetHiddenPotential(
        updated, static_cast<game::item::PotentialGrade>(*rank), bonus);
  }
  if (!context.user().inventory().ReplaceEquip(position, updated)) {
    context.Reply("The equip at {} could not be changed.", position);
    return;
  }
  context.Reply("Equip {} potential grade 0x{:X}, lines {} {} {} / {} {} {}.",
                updated.base.item_id, updated.option.grade,
                updated.option.options[0], updated.option.options[1],
                updated.option.options[2], updated.option.options[3],
                updated.option.options[4], updated.option.options[5]);
}

LONEMS_COMMAND("itemlevel", kTester, "<equip position> <level>",
               "Sets the growth level of an equip (negative worn).") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int16_t> position =
      args.size() == 2 ? ParseNumber<int16_t>(args[0]) : std::nullopt;
  const std::optional<uint8_t> level =
      args.size() == 2 ? ParseNumber<uint8_t>(args[1]) : std::nullopt;
  if (!position || *position == 0 || !level) {
    context.Reply("Usage: {}itemlevel <equip position> <level 0-255>",
                  kCommandPrefix);
    return;
  }
  const game::inventory::InventoryItem* slot =
      context.user()
          .character_data()
          .inventory(game::inventory::InventoryType::kEquip)
          .Find(*position);
  const auto* equip = slot != nullptr
                          ? std::get_if<game::item::ItemSlotEquip>(&slot->item)
                          : nullptr;
  if (equip == nullptr) {
    context.Reply("There is no equip at {}.", *position);
    return;
  }
  game::item::ItemSlotEquip updated = *equip;
  updated.item.level = *level;
  if (!context.user().inventory().ReplaceEquip(*position, updated)) {
    context.Reply("The equip at {} could not be changed.", *position);
    return;
  }
  context.Reply("Equip {} at {} is now level {}.", updated.base.item_id,
                *position, *level);
}

LONEMS_COMMAND("map", kTester, "<field id> [portal]",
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

LONEMS_COMMAND("quest", kTester, "<start|complete|forfeit|reset> <quest id>",
               "Forces a quest step past demands the server cannot check "
               "yet (kills, drops), applying its WZ act.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> quest_id =
      args.size() == 2 ? ParseNumber<int32_t>(args[1]) : std::nullopt;
  const bool start = args.size() == 2 && args[0] == "start";
  const bool complete = args.size() == 2 && args[0] == "complete";
  const bool forfeit = args.size() == 2 && args[0] == "forfeit";
  const bool reset = args.size() == 2 && args[0] == "reset";
  if (!quest_id || !(start || complete || forfeit || reset)) {
    context.Reply("Usage: {}quest <start|complete|forfeit|reset> <quest id>",
                  kCommandPrefix);
    return;
  }
  const int32_t id = *quest_id;
  if (reset) {
    if (id <= 0 || !std::in_range<uint16_t>(id)) {
      context.Reply("Quest ids are 1 to 65535.");
      return;
    }
    context.user().quests().ResetQuestWithoutAct(static_cast<uint16_t>(id));
    context.Reply("Quest {} reset to not started.", id);
    return;
  }
  const wz::QuestTemplate* quest = wz::QuestInfo::Get().GetQuest(id);
  if (quest == nullptr) {
    context.Reply("Quest {} does not exist.", id);
    return;
  }
  user::User& player = context.user();
  util::LogWarn("[Command] {} {} forces quest {} {}",
                player.character_data().character_stat().character_name,
                player.character_id(), args[0], id);
  if (forfeit) {
    if (player.quests().ResignQuest(*quest)) {
      context.Reply("Quest {} forfeited.", id);
    } else {
      context.Reply("Quest {} is not in progress or cannot be forfeited.", id);
    }
    return;
  }
  const user::QuestRequest request{
      .npc_template_id =
          start ? quest->start_demand().npc() : quest->complete_demand().npc(),
      .selection = -1,
      .force = true};
  const int64_t now = util::NowUnixMillis();
  const user::QuestActOutcome outcome =
      start ? player.quests().StartQuest(*quest, request, now)
            : player.quests().CompleteQuest(*quest, request, now);
  if (outcome.result == user::QuestActResult::kDone) {
    context.Reply("Quest {} {}: done.", id, args[0]);
  } else {
    context.Reply(
        "Quest {} {}: refused (its act failed or the state does "
        "not allow it).",
        id, args[0]);
  }
}

LONEMS_COMMAND("pet", kTester, "<item id>", "Gives you a pet.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> item_id =
      args.size() == 1 ? ParseNumber<int32_t>(args[0]) : std::nullopt;
  if (!item_id) {
    context.Reply("Usage: {}pet <item id>", kCommandPrefix);
    return;
  }
  if (wz::PetInfo::Get().GetPet(*item_id) == nullptr) {
    context.Reply("Item {} is not a pet.", *item_id);
    return;
  }
  const user::ItemDelta delta{.item_id = *item_id, .count = 1};
  if (const std::optional<game::inventory::InventoryError> error =
          context.user().inventory().ExchangeItems(std::span(&delta, 1), 0,
                                                   false)) {
    context.Reply("Could not give pet {}: {}.", *item_id,
                  InventoryErrorReason(*error));
    return;
  }
  context.Reply("Gave pet {}.", *item_id);
}

LONEMS_COMMAND("petstat", kTester,
               "<slot> <level|tameness|repleteness|giant> <value>",
               "Sets a value on a pet that is out.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<uint32_t> slot =
      args.size() == 3 ? ParseNumber<uint32_t>(args[0]) : std::nullopt;
  const std::optional<int16_t> value =
      args.size() == 3 ? ParseNumber<int16_t>(args[2]) : std::nullopt;
  if (!slot || !value || *value < 0) {
    context.Reply(
        "Usage: {}petstat <slot> <level|tameness|repleteness|giant> "
        "<value>",
        kCommandPrefix);
    return;
  }
  user::PetStatEdit edit;
  if (args[1] == "level") {
    edit.level = static_cast<uint8_t>(*value);
  } else if (args[1] == "tameness") {
    edit.tameness = value;
  } else if (args[1] == "repleteness") {
    edit.repleteness = static_cast<uint8_t>(*value);
  } else if (args[1] == "giant") {
    edit.giant_rate = value;
  } else {
    context.Reply("Unknown value {}.", args[1]);
    return;
  }
  context.Reply(context.user().pets().SetPetStat(*slot, edit)
                    ? "Set."
                    : "No pet in that slot.");
}

LONEMS_COMMAND("petskill", kTester, "<slot> <bit>",
               "Toggles a skill bit on a pet that is out.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<uint32_t> slot =
      args.size() == 2 ? ParseNumber<uint32_t>(args[0]) : std::nullopt;
  const std::optional<uint16_t> bit =
      args.size() == 2 ? ParseNumber<uint16_t>(args[1]) : std::nullopt;
  if (!slot || !bit) {
    context.Reply("Usage: {}petskill <slot> <bit>", kCommandPrefix);
    return;
  }
  user::PetStatEdit edit;
  edit.skill = bit;
  context.Reply(context.user().pets().SetPetStat(*slot, edit)
                    ? "Toggled."
                    : "No pet in that slot.");
}

LONEMS_COMMAND("petexpire", kTester, "<slot>",
               "Ends a mortal pet's life at its next update.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<uint32_t> slot =
      args.size() == 1 ? ParseNumber<uint32_t>(args[0]) : std::nullopt;
  if (!slot) {
    context.Reply("Usage: {}petexpire <slot>", kCommandPrefix);
    return;
  }
  user::PetStatEdit edit;
  edit.date_dead = util::NowUnixMillis();
  context.Reply(context.user().pets().SetPetStat(*slot, edit)
                    ? "Expired."
                    : "No pet in that slot.");
}

LONEMS_COMMAND("item", kTester, "<item id> [count]",
               "Gives you an item, 1 if no count is given.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> item_id = args.size() == 1 || args.size() == 2
                                             ? ParseNumber<int32_t>(args[0])
                                             : std::nullopt;
  const std::optional<int32_t> count =
      args.size() == 2 ? ParseNumber<int32_t>(args[1]) : std::optional(1);
  if (!item_id || !count || *count <= 0) {
    context.Reply("Usage: {}item <item id> [count]", kCommandPrefix);
    return;
  }
  if (wz::ItemInfo::Get().GetItem(*item_id) == nullptr) {
    context.Reply("Item {} does not exist.", *item_id);
    return;
  }
  const user::ItemDelta delta{.item_id = *item_id, .count = *count};
  const std::optional<game::inventory::InventoryError> error =
      context.user().inventory().ExchangeItems(std::span(&delta, 1), 0, false);
  if (error) {
    context.Reply("Could not give item {}: {}.", *item_id,
                  InventoryErrorReason(*error));
    return;
  }
  context.Reply("Gave {} x {}.", *count, *item_id);
}

LONEMS_COMMAND("timeditem", kTester, "<item id> <minutes> [count]",
               "Gives you an item that expires after the given minutes.") {
  constexpr int32_t kMaxTimedItemMinutes = 525'600;
  const std::span<const std::string_view> args = context.args();
  const bool arity = args.size() == 2 || args.size() == 3;
  const std::optional<int32_t> item_id =
      arity ? ParseNumber<int32_t>(args[0]) : std::nullopt;
  const std::optional<int32_t> minutes =
      arity ? ParseNumber<int32_t>(args[1]) : std::nullopt;
  const std::optional<int32_t> count =
      args.size() == 3 ? ParseNumber<int32_t>(args[2]) : std::optional(1);
  if (!item_id || !minutes || *minutes <= 0 ||
      *minutes > kMaxTimedItemMinutes || !count || *count <= 0) {
    context.Reply("Usage: {}timeditem <item id> <1-{} minutes> [count]",
                  kCommandPrefix, kMaxTimedItemMinutes);
    return;
  }
  if (wz::ItemInfo::Get().GetItem(*item_id) == nullptr) {
    context.Reply("Item {} does not exist.", *item_id);
    return;
  }
  const user::ItemDelta delta{
      .item_id = *item_id,
      .count = *count,
      .date_expire =
          util::NowUnixMillis() + (int64_t{*minutes} * util::kMillisPerMinute)};
  const std::optional<game::inventory::InventoryError> error =
      context.user().inventory().ExchangeItems(std::span(&delta, 1), 0, false);
  if (error) {
    context.Reply("Could not give item {}: {}.", *item_id,
                  InventoryErrorReason(*error));
    return;
  }
  context.Reply("Gave {} x {}, expiring in {} min.", *count, *item_id,
                *minutes);
}

namespace {

constexpr size_t kMaxFindResults = 25;

// One plain weapon of each class weapon type
constexpr auto kBasicClassWeapons = std::to_array<int32_t>({
    1212000, 1222000, 1232000, 1242001, 1252001, 1302000, 1312004, 1322005,
    1332005, 1342000, 1362001, 1372005, 1382000, 1402001, 1412001, 1422000,
    1432000, 1442000, 1452002, 1462001, 1472000, 1482000, 1492000, 1522000,
    1532000, 1542000, 1552000, 1562000, 1572000,
});

}  // namespace

LONEMS_COMMAND("find", kTester, "<item|mob|npc|map|skill|quest|job> <name>",
               "Lists the ids whose name contains the text.") {
  const std::span<const std::string_view> args = context.args();
  if (args.size() < 2) {
    context.Reply("Usage: {}find <item|mob|npc|map|skill|quest|job> <name>",
                  kCommandPrefix);
    return;
  }
  std::string query(args[1]);
  for (const std::string_view word : args.subspan(2)) {
    query += ' ';
    query += word;
  }

  size_t found = 0;
  const auto check = [&](const int32_t id, const std::string_view name,
                         const std::string_view place) {
    if (!util::ContainsIgnoreCase(name, query) &&
        !util::ContainsIgnoreCase(place, query)) {
      return;
    }
    if (++found > kMaxFindResults) {
      return;
    }
    if (place.empty()) {
      context.Reply("{} - {}", id, name);
    } else {
      context.Reply("{} - {} ({})", id, name, place);
    }
  };
  const auto search = [&](const wz::StringTable& table, const bool with_place) {
    for (const wz::StringEntry& entry : table.entries()) {
      check(entry.id, entry.text,
            with_place ? entry.detail : std::string_view());
    }
  };

  const wz::StringInfo& strings = wz::StringInfo::Get();
  const std::string_view type = args[0];
  if (util::EqualsIgnoreCase(type, "item")) {
    search(strings.items(), false);
  } else if (util::EqualsIgnoreCase(type, "mob")) {
    search(strings.mobs(), false);
  } else if (util::EqualsIgnoreCase(type, "npc")) {
    search(strings.npcs(), false);
  } else if (util::EqualsIgnoreCase(type, "map")) {
    search(strings.maps(), true);
  } else if (util::EqualsIgnoreCase(type, "skill")) {
    search(strings.skills(), false);
  } else if (util::EqualsIgnoreCase(type, "job")) {
    search(strings.jobs(), false);
  } else if (util::EqualsIgnoreCase(type, "quest")) {
    for (const wz::QuestTemplate& quest : wz::QuestInfo::Get().quests()) {
      check(quest.quest_id(), quest.name(), std::string_view());
    }
  } else {
    context.Reply("Usage: {}find <item|mob|npc|map|skill|quest|job> <name>",
                  kCommandPrefix);
    return;
  }
  if (found == 0) {
    context.Reply("No {} matches '{}'.", type, query);
  } else if (found > kMaxFindResults) {
    context.Reply(ReplyStyle::kNote, "Showing {} of {} matches.",
                  kMaxFindResults, found);
  }
}

LONEMS_COMMAND("allequips", kTester, "",
               "Gives you one basic weapon for every class.") {
  size_t given = 0;
  for (const int32_t item_id : kBasicClassWeapons) {
    const user::ItemDelta delta{.item_id = item_id, .count = 1};
    const std::optional<game::inventory::InventoryError> error =
        context.user().inventory().ExchangeItems(std::span(&delta, 1), 0,
                                                 false);
    if (error) {
      context.Reply("Stopped at {}: {}.", item_id,
                    InventoryErrorReason(*error));
      break;
    }
    ++given;
  }
  context.Reply("Gave {} of {} weapons.", given, kBasicClassWeapons.size());
}

namespace {

using game::item::WeaponType;
using game::job::Job;

struct FafnirWeaponRule {
  Job job = Job::kNovice;
  bool line = false;
  std::array<WeaponType, 2> types{};
};

constexpr auto kFafnirWeaponRules = std::to_array<FafnirWeaponRule>({
    {.job = Job::kSwordman, .line = true, .types = {WeaponType::kThSword}},
    {.job = Job::kFighter, .line = true, .types = {WeaponType::kThSword}},
    {.job = Job::kPage, .line = true, .types = {WeaponType::kThMace}},
    {.job = Job::kSpearman, .line = true, .types = {WeaponType::kSpear}},
    {.job = Job::kMagician, .types = {WeaponType::kStaff}},
    {.job = Job::kArcher, .line = true, .types = {WeaponType::kBow}},
    {.job = Job::kHunter, .line = true, .types = {WeaponType::kBow}},
    {.job = Job::kCrossbowman, .line = true, .types = {WeaponType::kCrossbow}},
    {.job = Job::kRogue, .line = true, .types = {WeaponType::kThrowingGlove}},
    {.job = Job::kAssassin,
     .line = true,
     .types = {WeaponType::kThrowingGlove}},
    {.job = Job::kThief, .line = true, .types = {WeaponType::kDagger}},
    {.job = Job::kDual1,
     .line = true,
     .types = {WeaponType::kDagger, WeaponType::kSubDagger}},
    {.job = Job::kInfighter, .line = true, .types = {WeaponType::kKnuckle}},
    {.job = Job::kGunslinger, .line = true, .types = {WeaponType::kGun}},
    {.job = Job::kCannonShooter2,
     .line = true,
     .types = {WeaponType::kHandCannon}},
    {.job = Job::kJett2, .line = true, .types = {WeaponType::kGun}},
    {.job = Job::kSoulFighter, .types = {WeaponType::kThSword}},
    {.job = Job::kFlameWizard, .types = {WeaponType::kStaff}},
    {.job = Job::kWindBreaker, .types = {WeaponType::kBow}},
    {.job = Job::kNightWalker, .types = {WeaponType::kThrowingGlove}},
    {.job = Job::kStriker, .types = {WeaponType::kKnuckle}},
    {.job = Job::kAran, .types = {WeaponType::kPolearm}},
    {.job = Job::kEvan, .types = {WeaponType::kWand}},
    {.job = Job::kMercedes, .types = {WeaponType::kDualBow}},
    {.job = Job::kPhantom, .types = {WeaponType::kCane}},
    {.job = Job::kHidden1, .types = {WeaponType::kKnuckle}},
    {.job = Job::kLuminous, .types = {WeaponType::kRod}},
    {.job = Job::kDSlayer, .types = {WeaponType::kOhAxe}},
    {.job = Job::kBMage, .types = {WeaponType::kStaff}},
    {.job = Job::kWildHunter, .types = {WeaponType::kCrossbow}},
    {.job = Job::kMechanic, .types = {WeaponType::kGun}},
    {.job = Job::kResHybrid, .types = {WeaponType::kChainSword}},
    {.job = Job::kMichael1, .types = {WeaponType::kOhSword}},
    {.job = Job::kKaiser1, .types = {WeaponType::kThSword}},
    {.job = Job::kABurster1, .types = {WeaponType::kSoulShooter}},
    {.job = Job::kHayato, .types = {WeaponType::kKatana}},
    {.job = Job::kKanna, .types = {WeaponType::kFan}},
    {.job = Job::kBeastTamer, .types = {WeaponType::kScepter}},
});

constexpr std::array<WeaponType, 2> kDAvengerFafnirWeapons = {
    WeaponType::kOhDevilSword};
constexpr std::array<WeaponType, 2> kCannonShooterFafnirWeapons = {
    WeaponType::kHandCannon};
constexpr std::array<WeaponType, 2> kPirateFafnirWeapons = {WeaponType::kGun};

// Root Abyss Royal hats, Eagle Eye tops and Trixter bottoms, one per class
constexpr auto kRootAbyssArmorSets = std::to_array<std::array<int32_t, 5>>({
    {1003797, 1003798, 1003799, 1003800, 1003801},
    {1042254, 1042255, 1042256, 1042257, 1042258},
    {1062165, 1062166, 1062167, 1062168, 1062169},
});

[[nodiscard]] std::array<WeaponType, 2> GetFafnirWeaponTypes(
    const int32_t job) {
  if (game::job::IsDAvengerJob(job)) {
    return kDAvengerFafnirWeapons;
  }
  if (job == game::job::JobId(Job::kCannonShooter)) {
    return kCannonShooterFafnirWeapons;
  }
  if (job == game::job::JobId(Job::kPirate) ||
      job == game::job::JobId(Job::kJett)) {
    return kPirateFafnirWeapons;
  }
  for (const FafnirWeaponRule& rule : kFafnirWeaponRules) {
    if (rule.line ? game::job::IsJobLine(job, rule.job)
                  : game::job::IsJobBranch(job, rule.job)) {
      return rule.types;
    }
  }
  return {};
}

[[nodiscard]] const wz::ItemTemplate* FindNamedWeapon(
    const std::string_view prefix, const int32_t job, const WeaponType type) {
  for (const wz::StringEntry& entry : wz::StringInfo::Get().items().entries()) {
    if (!entry.text.starts_with(prefix) ||
        game::character::GetWeaponType(entry.id) != type) {
      continue;
    }
    const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(entry.id);
    if (item != nullptr && game::inventory::IsJobAllowed(job, *item)) {
      return item;
    }
  }
  return nullptr;
}

}  // namespace

LONEMS_COMMAND(
    "fafnir", kTester, "",
    "Gives you the Fafnir weapon and Root Abyss armor of your job.") {
  const int32_t job = context.user().character_data().character_stat().job;
  std::vector<user::ItemDelta> deltas;
  for (const WeaponType type : GetFafnirWeaponTypes(job)) {
    if (type == WeaponType::kNone) {
      continue;
    }
    if (const wz::ItemTemplate* weapon =
            FindNamedWeapon("Fafnir ", job, type)) {
      deltas.push_back({.item_id = weapon->item_id(), .count = 1});
    }
  }
  for (const std::array<int32_t, 5>& set : kRootAbyssArmorSets) {
    const auto* const found =
        std::ranges::find_if(set, [job](const int32_t item_id) {
          const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
          return item != nullptr && game::inventory::IsJobAllowed(job, *item);
        });
    if (found != set.end()) {
      deltas.push_back({.item_id = *found, .count = 1});
    }
  }
  if (deltas.empty()) {
    context.Reply("Job {} has no Fafnir set.", job);
    return;
  }
  const std::optional<game::inventory::InventoryError> error =
      context.user().inventory().ExchangeItems(deltas, 0, false);
  if (error) {
    context.Reply("Could not give the Fafnir set: {}.",
                  InventoryErrorReason(*error));
    return;
  }
  context.Reply("Gave {} Fafnir set items for job {}.", deltas.size(), job);
}

namespace {

enum class EndgameOption : uint16_t {
  kStrR = 40041,
  kDexR = 40042,
  kIntR = 40043,
  kLukR = 40044,
  kMaxHpR = 40045,
  kPadR = 40051,
  kMadR = 40052,
  kCriticalDamageMin = 40056,
  kAllStatR = 40086,
  kIgnoreTargetDef35 = 40291,
  kIgnoreTargetDef40 = 40292,
  kBonusMaxHpR = 42045,
  kBonusPadR = 42051,
  kBonusMadR = 42053,
  kBonusStrR = 42063,
  kBonusDexR = 42064,
  kBonusIntR = 42065,
  kBonusLukR = 42066,
  kBonusAllStatR = 42087,
};

struct EndgamePotential {
  EndgameOption attack = EndgameOption::kPadR;
  EndgameOption stat = EndgameOption::kStrR;
  EndgameOption bonus_attack = EndgameOption::kBonusPadR;
  EndgameOption bonus_stat = EndgameOption::kBonusStrR;
};

struct EndgameSlot {
  std::string_view name;
  std::array<int32_t, 5> items{};
};

constexpr auto kEndgameSlots = std::to_array<EndgameSlot>({
    {.name = "hat", .items = {1004422, 1004423, 1004424, 1004425, 1004426}},
    {.name = "overall", .items = {1052882, 1052887, 1052888, 1052889, 1052890}},
    {.name = "gloves", .items = {1082543, 1082544, 1082545, 1082546, 1082547}},
    {.name = "shoes", .items = {1072743, 1072744, 1072745, 1072746, 1072747}},
    {.name = "cape", .items = {1102481, 1102482, 1102483, 1102484, 1102485}},
    {.name = "belt", .items = {1132174, 1132175, 1132176, 1132177, 1132178}},
    {.name = "shoulder", .items = {1152160}},
    {.name = "face", .items = {1012438}},
    {.name = "eye", .items = {1022211}},
    {.name = "earrings", .items = {1032223}},
    {.name = "pendant", .items = {1122267}},
    {.name = "second pendant", .items = {1122269}},
    {.name = "ring 1", .items = {1113075}},
    {.name = "ring 2", .items = {1113078}},
    {.name = "ring 3", .items = {1113098}},
    {.name = "ring 4", .items = {1113055}},
    {.name = "badge", .items = {1182087}},
});

[[nodiscard]] EndgamePotential GetEndgamePotential(const int32_t job) {
  using enum EndgameOption;
  switch (GetFafnirWeaponTypes(job)[0]) {
    case WeaponType::kRod:
    case WeaponType::kWand:
    case WeaponType::kStaff:
    case WeaponType::kFan:
    case WeaponType::kScepter:
      return {.attack = kMadR,
              .stat = kIntR,
              .bonus_attack = kBonusMadR,
              .bonus_stat = kBonusIntR};
    case WeaponType::kBow:
    case WeaponType::kCrossbow:
    case WeaponType::kDualBow:
    case WeaponType::kGun:
    case WeaponType::kSoulShooter:
      return {.attack = kPadR,
              .stat = kDexR,
              .bonus_attack = kBonusPadR,
              .bonus_stat = kBonusDexR};
    case WeaponType::kDagger:
    case WeaponType::kSubDagger:
    case WeaponType::kCane:
    case WeaponType::kThrowingGlove:
      return {.attack = kPadR,
              .stat = kLukR,
              .bonus_attack = kBonusPadR,
              .bonus_stat = kBonusLukR};
    case WeaponType::kChainSword:
      return {.attack = kPadR,
              .stat = kAllStatR,
              .bonus_attack = kBonusPadR,
              .bonus_stat = kBonusAllStatR};
    case WeaponType::kOhDevilSword:
      return {.attack = kPadR,
              .stat = kMaxHpR,
              .bonus_attack = kBonusPadR,
              .bonus_stat = kBonusMaxHpR};
    default:
      return {};
  }
}

constexpr auto kEndgameIgnoreDefenseOptions = std::to_array<EndgameOption>(
    {EndgameOption::kIgnoreTargetDef40, EndgameOption::kIgnoreTargetDef35});

struct EndgameIgnoreDefense {
  EndgameOption strongest = EndgameOption::kIgnoreTargetDef40;
  EndgameOption second = EndgameOption::kIgnoreTargetDef40;
};

[[nodiscard]] bool IsEndgameOptionFit(const EndgameOption option,
                                      const game::item::ItemSlotEquip& equip,
                                      const wz::ItemTemplate& item) {
  const wz::ItemOptionEntry* entry =
      wz::ItemOptionInfo::Get().GetItemOption(std::to_underlying(option));
  return entry != nullptr &&
         entry->req_level() <= game::item::GetPotentialLevel(equip, item) &&
         wz::IsOptionTypeForPart(entry->option_type(),
                                 game::item::GetOptionPart(equip.base.item_id));
}

[[nodiscard]] bool IsEndgameCriticalGloves(
    const game::item::ItemSlotEquip& equip, const wz::ItemTemplate& item) {
  return game::item::GetOptionPart(equip.base.item_id) ==
             wz::OptionPart::kGloves &&
         IsEndgameOptionFit(EndgameOption::kCriticalDamageMin, equip, item);
}

[[nodiscard]] std::optional<EndgameIgnoreDefense> FindEndgameIgnoreDefense(
    const game::item::ItemSlotEquip& equip, const wz::ItemTemplate& item) {
  std::vector<EndgameOption> fitting;
  for (const EndgameOption option : kEndgameIgnoreDefenseOptions) {
    if (IsEndgameOptionFit(option, equip, item)) {
      fitting.push_back(option);
    }
  }
  if (fitting.empty()) {
    return std::nullopt;
  }
  return EndgameIgnoreDefense{
      .strongest = fitting.front(),
      .second = fitting.size() > 1 ? fitting[1] : fitting.front()};
}

void SetEndgamePotential(
    game::item::ItemSlotEquip& equip, const EndgamePotential& potential,
    const std::optional<EndgameIgnoreDefense> ignore_defense,
    const bool critical_gloves) {
  std::array<EndgameOption, game::item::kMainPotentialOptionCount> main = {
      potential.attack, potential.attack, potential.stat};
  if (critical_gloves) {
    main.fill(EndgameOption::kCriticalDamageMin);
  } else if (ignore_defense) {
    main[1] = ignore_defense->strongest;
    main[2] = ignore_defense->second;
  }
  const std::array<EndgameOption, game::item::kPotentialOptionCount> lines = {
      main[0],
      main[1],
      main[2],
      potential.bonus_attack,
      potential.bonus_attack,
      potential.bonus_stat};
  for (size_t line = 0; line < lines.size(); ++line) {
    equip.option.options[line] = std::to_underlying(lines[line]);
  }
  RevealPotentialLines(equip, false);
  RevealPotentialLines(equip, true);
}

[[nodiscard]] uint8_t GetEndgameStarForce(
    const game::item::ItemSlotEquip& equip, const wz::ItemTemplate& item) {
  game::item::ItemSlotEquip unstarred = equip;
  unstarred.item.ruc = 0;
  unstarred.option.chuc = 0;
  const int32_t type = game::item::GetHyperUpgradeType(0, item);
  if (game::item::CheckHyperUpgrade(type,
                                    {.equip = unstarred, .equip_item = item})) {
    return 0;
  }
  return std::min(game::item::GetHyperUpgradeCapacity(unstarred, item),
                  game::constants::kMaxHyperUpgrade);
}

[[nodiscard]] bool ApplyEndgameSpellTraces(game::item::ItemSlotEquip& equip,
                                           const wz::ItemTemplate& item) {
  if (equip.item.ruc == 0 || game::item::CheckScrollUpgradeEquip(
                                 {.equip = equip, .equip_item = item})) {
    return false;
  }
  std::array<game::item::ScrollUnit, game::constants::kMaxSpellTraceUnits>
      units{};
  const size_t count = game::item::GetScrollUpgradeInfos(equip, item, units);
  const game::item::ScrollUnit* rarest = nullptr;
  for (const game::item::ScrollUnit& unit : std::span(units).first(count)) {
    if (unit.kind == game::item::SpellTraceKind::kNormal &&
        (rarest == nullptr || unit.chance < rarest->chance)) {
      rarest = &unit;
    }
  }
  if (rarest == nullptr) {
    return false;
  }
  const game::item::UpgradeStats stats =
      game::item::GetUpgradeStats(rarest->option);
  while (equip.item.ruc > 0) {
    game::item::ApplyUpgradeStats(stats, equip.item);
  }
  return true;
}

struct EndgameFlameTypes {
  game::item::ExGradeOptionType main_stat = game::item::ExGradeOptionType::kStr;
  game::item::ExGradeOptionType paired_stat =
      game::item::ExGradeOptionType::kStrDex;
  game::item::ExGradeOptionType attack = game::item::ExGradeOptionType::kPad;
};

[[nodiscard]] EndgameFlameTypes GetEndgameFlameTypes(
    const EndgamePotential& potential) {
  using enum game::item::ExGradeOptionType;
  const game::item::ExGradeOptionType attack =
      potential.attack == EndgameOption::kMadR ? kMad : kPad;
  switch (potential.stat) {
    case EndgameOption::kDexR:
      return {.main_stat = kDex, .paired_stat = kStrDex, .attack = attack};
    case EndgameOption::kIntR:
      return {.main_stat = kInt, .paired_stat = kIntLuk, .attack = attack};
    case EndgameOption::kLukR:
      return {.main_stat = kLuk, .paired_stat = kDexLuk, .attack = attack};
    case EndgameOption::kAllStatR:
      return {.main_stat = kStrDex, .paired_stat = kDexLuk, .attack = attack};
    case EndgameOption::kMaxHpR:
      return {.main_stat = kMaxHp, .paired_stat = kStr, .attack = attack};
    default:
      return {.main_stat = kStr, .paired_stat = kStrDex, .attack = attack};
  }
}

[[nodiscard]] bool ApplyEndgameFlame(game::item::ItemSlotEquip& equip,
                                     const wz::ItemTemplate& item,
                                     const EndgameFlameTypes& types) {
  using enum game::item::ExGradeOptionType;
  const bool weapon =
      game::character::GetWeaponType(item.item_id()) != WeaponType::kNone;
  const std::array<game::item::ExGradeOptionType,
                   game::constants::kMaxExGradeLines>
      wanted = weapon ? std::array{types.attack, kBdr, kDamR, kStatR}
                      : std::array{types.main_stat, types.paired_stat,
                                   types.attack, kStatR};
  const game::item::ExGradeLines old =
      game::item::DecodeExGradeOption(equip.item.ex_grade_option)
          .value_or(game::item::ExGradeLines{});
  game::item::ExGradeLines lines;
  for (const game::item::ExGradeOptionType type : wanted) {
    const game::item::ExGradeLine line{
        .type = type,
        .tier = static_cast<uint8_t>(game::constants::kMaxExGradeTier)};
    if (game::item::GetExGradeLineValue(line, item) > 0) {
      lines.lines.at(lines.count) = line;
      ++lines.count;
    }
  }
  if (lines.count == 0 ||
      !game::item::ReplaceExGradeLines(old, lines, item, equip.item)) {
    return false;
  }
  equip.item.ex_grade_option = game::item::EncodeExGradeOption(lines);
  return true;
}

constexpr int32_t kEndgameBossDamageNebulite = 3'064'431;
constexpr int32_t kEndgameIgnoreDefenseNebulite = 3'064'350;
constexpr int32_t kEndgameTotalDamageNebulite = 3'064'291;
constexpr int32_t kEndgameAttackRateNebulite = 3'064'221;
constexpr int32_t kEndgameMagicAttackRateNebulite = 3'064'231;
constexpr int32_t kEndgameAllStatRateNebulite = 3'064'311;
constexpr int32_t kEndgameMaxHpRateNebulite = 3'064'181;

using EndgameNebulites = std::array<int32_t, 5>;

[[nodiscard]] EndgameNebulites GetEndgameNebulites(
    const EndgamePotential& potential) {
  return {kEndgameBossDamageNebulite, kEndgameIgnoreDefenseNebulite,
          kEndgameTotalDamageNebulite,
          potential.attack == EndgameOption::kMadR
              ? kEndgameMagicAttackRateNebulite
              : kEndgameAttackRateNebulite,
          potential.stat == EndgameOption::kMaxHpR
              ? kEndgameMaxHpRateNebulite
              : kEndgameAllStatRateNebulite};
}

[[nodiscard]] bool MountEndgameNebulite(game::item::ItemSlotEquip& equip,
                                        const wz::ItemTemplate& item,
                                        const game::character::Gender gender,
                                        const EndgameNebulites& nebulites) {
  if (game::item::CheckSocketCreate({.equip = equip, .equip_item = item},
                                    gender)) {
    return false;
  }
  game::item::ItemSlotEquip socketed = equip;
  game::item::AddSocket(socketed);
  for (const int32_t nebulite : nebulites) {
    if (!game::item::CheckNebuliteMount(
            {.equip = socketed, .equip_item = item}, gender, nebulite)) {
      game::item::MountNebulite(socketed, nebulite);
      equip = std::move(socketed);
      return true;
    }
  }
  return false;
}

[[nodiscard]] bool ApplyEndgameHammers(game::item::ItemSlotEquip& equip,
                                       const wz::ItemTemplate& item,
                                       util::Rng& rng) {
  const bool zero_weapon = game::item::IsZeroWeaponItem(equip.base.item_id);
  bool hammered = false;
  while (!game::item::CheckHammerUpgrade({.equip = equip, .equip_item = item},
                                         zero_weapon) &&
         game::item::UseHammer(nullptr, equip, rng)) {
    hammered = true;
  }
  return hammered;
}

[[nodiscard]] int32_t FindEndgameSoulSocket(
    const game::item::ItemSlotEquip& equip, const wz::ItemTemplate& item) {
  int32_t best_socket = 0;
  int32_t best_soul_max = 0;
  for (const wz::ItemTemplate& enchanter : wz::ItemInfo::Get().items()) {
    if (!game::item::IsItemSkillSocketUpgradeItem(enchanter.item_id()) ||
        game::item::CheckItemSkillSocketModifyEquipItem(
            enchanter, false, {.equip = equip, .equip_item = item})) {
      continue;
    }
    const int32_t socket_id =
        game::item::GetItemSkillSocketId(enchanter.item_id());
    const wz::ItemSkillSocket* socket =
        wz::ItemOptionInfo::Get().GetItemSkillSocket(socket_id);
    if (socket != nullptr && socket->soul_max > best_soul_max) {
      best_socket = socket_id;
      best_soul_max = socket->soul_max;
    }
  }
  return best_socket;
}

[[nodiscard]] bool ApplyEndgameSoul(game::item::ItemSlotEquip& equip,
                                    const wz::ItemTemplate& item,
                                    const bool magic) {
  if (game::character::GetWeaponType(equip.base.item_id) == WeaponType::kNone ||
      game::item::IsZeroWeaponItem(equip.base.item_id)) {
    return false;
  }
  const int32_t socket_id = FindEndgameSoulSocket(equip, item);
  if (socket_id == 0) {
    return false;
  }
  game::item::ItemSlotEquip socketed = equip;
  game::item::SetSoulSocket(socketed, socket_id);
  const int32_t level = game::item::GetSoulOptionLevel(item);
  const wz::ItemSkillOption* best_soul = nullptr;
  int32_t best_option = 0;
  int32_t best_rate = 0;
  for (const wz::ItemTemplate& soul : wz::ItemInfo::Get().items()) {
    const wz::ItemSkillOption* option =
        game::item::IsItemSkillOptionUpgradeItem(soul.item_id())
            ? wz::ItemOptionInfo::Get().GetItemSkillOption(
                  game::item::GetItemSkillOptionId(soul.item_id()))
            : nullptr;
    if (option == nullptr ||
        game::item::CheckItemSkillOptionModifyEquipItem(
            soul, false, {.equip = socketed, .equip_item = item})) {
      continue;
    }
    for (const wz::ItemSkillTempOption& temp : option->temp_options) {
      const wz::ItemOptionLevelData* data =
          wz::FindItemOptionLevel(temp.option_id, level);
      if (data == nullptr) {
        continue;
      }
      const int32_t rate = magic ? data->inc_mad_r() : data->inc_pad_r();
      if (rate > best_rate) {
        best_soul = option;
        best_option = temp.option_id;
        best_rate = rate;
      }
    }
  }
  if (best_soul == nullptr) {
    return false;
  }
  game::item::SetSoul(socketed, best_soul->option_id,
                      static_cast<uint16_t>(best_option));
  equip = std::move(socketed);
  return true;
}

constexpr uint8_t kEndgameEquipIgnoreDefenseRate = 10;

constexpr int32_t kEndgameAttackWeight = 4;
constexpr int32_t kEndgameHpPerStat = 100;
constexpr int32_t kEndgameAnyRequirement = std::numeric_limits<int16_t>::max();

struct EndgameScanSlot {
  std::string_view name;
  game::item::BodyPart part = game::item::BodyPart::kNone;
  bool every_job = true;
};

constexpr auto kEndgameScanSlots = std::to_array<EndgameScanSlot>({
    {.name = "secondary", .part = game::item::BodyPart::kShield},
    {.name = "emblem", .part = game::item::BodyPart::kEmblem},
    {.name = "medal", .part = game::item::BodyPart::kMedal},
    {.name = "pocket", .part = game::item::BodyPart::kPocket},
    {.name = "heart", .part = game::item::BodyPart::kMachineHeart},
    {.name = "android", .part = game::item::BodyPart::kAndroid},
    {.name = "totem 1", .part = game::item::BodyPart::kTotem},
    {.name = "totem 2", .part = game::item::BodyPart::kTotem2},
    {.name = "totem 3", .part = game::item::BodyPart::kTotem3},
    {.name = "dragon cap",
     .part = game::item::BodyPart::kDragonCap,
     .every_job = false},
    {.name = "dragon pendant",
     .part = game::item::BodyPart::kDragonPendant,
     .every_job = false},
    {.name = "dragon wing",
     .part = game::item::BodyPart::kDragonWing,
     .every_job = false},
    {.name = "dragon shoes",
     .part = game::item::BodyPart::kDragonShoes,
     .every_job = false},
    {.name = "mechanic engine",
     .part = game::item::BodyPart::kMechanicEngine,
     .every_job = false},
    {.name = "mechanic arm",
     .part = game::item::BodyPart::kMechanicArm,
     .every_job = false},
    {.name = "mechanic leg",
     .part = game::item::BodyPart::kMechanicLeg,
     .every_job = false},
    {.name = "mechanic frame",
     .part = game::item::BodyPart::kMechanicFrame,
     .every_job = false},
    {.name = "mechanic transistor",
     .part = game::item::BodyPart::kMechanicTransister,
     .every_job = false},
});

[[nodiscard]] int32_t GetEndgameScore(const wz::ItemTemplate& item) {
  return item.inc_str() + item.inc_dex() + item.inc_int() + item.inc_luk() +
         (kEndgameAttackWeight * (item.inc_pad() + item.inc_mad())) +
         (item.inc_mhp() / kEndgameHpPerStat);
}

[[nodiscard]] const wz::ItemTemplate* FindBestEquip(
    const game::item::BodyPart part, const game::inventory::EquipCheck& check,
    const std::span<const int32_t> taken) {
  const wz::ItemTemplate* best = nullptr;
  game::item::ItemSlotEquip equip;
  for (const wz::ItemTemplate& item : wz::ItemInfo::Get().items()) {
    if (item.cash() != 0 || item.only_() != 0 || item.time_limited() != 0 ||
        std::ranges::contains(taken, item.item_id()) ||
        !game::inventory::IsCorrectBodyPart(
            item.item_id(), std::to_underlying(part), check.gender, false)) {
      continue;
    }
    equip.base.item_id = item.item_id();
    if (!game::inventory::IsAbleToEquip(item, equip, check)) {
      continue;
    }
    if (best == nullptr ||
        std::pair(GetEndgameScore(item), item.req_level()) >
            std::pair(GetEndgameScore(*best), best->req_level())) {
      best = &item;
    }
  }
  return best;
}

}  // namespace

LONEMS_COMMAND("endgame", kTester, "",
               "Gives you end-game gear of your job at up to 15 stars, "
               "hammered and every slot scrolled, max flames, legendary "
               "lines, two ignore defense lines on weapon, secondary and "
               "emblem, minimum critical damage lines on the gloves, an S "
               "nebulite in each socketable piece, a soul on the weapon and "
               "ignore defense on every piece.") {
  user::User& user = context.user();
  const game::character::CharacterStat& stat =
      user.character_data().character_stat();
  const int32_t job = stat.job;
  const bool zero = game::job::IsZeroJob(job);
  const std::array<WeaponType, 2> weapon_types = GetFafnirWeaponTypes(job);
  std::vector<user::ItemDelta> deltas;
  std::string missing;
  const auto add_missing = [&missing](const std::string_view slot) {
    missing += missing.empty() ? "" : ", ";
    missing += slot;
  };
  int32_t weapon_id = 0;
  for (const WeaponType type : weapon_types) {
    if (type == WeaponType::kNone) {
      continue;
    }
    if (const wz::ItemTemplate* weapon =
            FindNamedWeapon("Absolute Labs ", job, type)) {
      weapon_id = weapon_id != 0 ? weapon_id : weapon->item_id();
      deltas.push_back({.item_id = weapon->item_id(), .count = 1});
    } else {
      add_missing("weapon");
    }
  }
  if (!zero && deltas.empty() && missing.empty()) {
    add_missing("weapon");
  }
  for (const EndgameSlot& slot : kEndgameSlots) {
    const auto* const found =
        std::ranges::find_if(slot.items, [job](const int32_t item_id) {
          const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
          return item != nullptr && game::inventory::IsJobAllowed(job, *item);
        });
    if (found == slot.items.end()) {
      add_missing(slot.name);
      continue;
    }
    deltas.push_back({.item_id = *found, .count = 1});
  }

  game::inventory::EquipCheck check{
      .gender = static_cast<game::character::Gender>(stat.gender),
      .level = game::character::kMaxLevel,
      .job = job,
      .sub_job = stat.sub_job,
      .str = kEndgameAnyRequirement,
      .dex = kEndgameAnyRequirement,
      .int_ = kEndgameAnyRequirement,
      .luk = kEndgameAnyRequirement,
      .pop = kEndgameAnyRequirement,
      .weapon_item_id = weapon_id};
  std::vector<int32_t> scanned;
  for (const EndgameScanSlot& slot : kEndgameScanSlots) {
    if (slot.part == game::item::BodyPart::kShield &&
        (zero || weapon_types[1] != WeaponType::kNone)) {
      continue;
    }
    const wz::ItemTemplate* item = FindBestEquip(slot.part, check, scanned);
    if (item == nullptr) {
      if (slot.every_job) {
        add_missing(slot.name);
      }
      continue;
    }
    scanned.push_back(item->item_id());
    deltas.push_back({.item_id = item->item_id(), .count = 1});
    if (slot.part == game::item::BodyPart::kMachineHeart) {
      check.machine_heart_item_id = item->item_id();
    }
  }

  const game::inventory::Inventory& equips =
      user.character_data().inventory(game::inventory::InventoryType::kEquip);
  const auto free_slots =
      static_cast<size_t>(game::inventory::GetEmptySlotCount(equips));
  if (deltas.size() > free_slots) {
    context.Reply("The end-game set needs {} free equip slots, you have {}.",
                  deltas.size(), free_slots);
    return;
  }
  std::vector<int64_t> owned;
  equips.ForEachItem([&owned](const game::inventory::InventoryItem& item) {
    if (const auto* equip =
            std::get_if<game::item::ItemSlotEquip>(&item.item)) {
      owned.push_back(equip->sn);
    }
  });
  std::ranges::sort(owned);
  size_t granted = 0;
  std::optional<game::inventory::InventoryError> error;
  while (granted < deltas.size() && !error) {
    const std::span<const user::ItemDelta> batch =
        std::span(deltas).subspan(granted).first(std::min(
            game::inventory::kMaxPlanRequests, deltas.size() - granted));
    error = user.inventory().ExchangeItems(batch, 0, false);
    granted += error ? 0 : batch.size();
  }
  if (error) {
    context.Reply("Could not give {} of the end-game items: {}.",
                  deltas.size() - granted, InventoryErrorReason(*error));
  }
  if (zero) {
    if (user.item_upgrade().SetZeroWeaponTier(game::item::kZeroWeaponTierCount -
                                              1)) {
      granted += 2;
    } else {
      add_missing("Zero weapons (free -10 and -11)");
    }
  }

  std::vector<std::pair<int16_t, game::item::ItemSlotEquip>> given;
  user.character_data()
      .inventory(game::inventory::InventoryType::kEquip)
      .ForEachItem([&](const game::inventory::InventoryItem& item) {
        const auto* equip = std::get_if<game::item::ItemSlotEquip>(&item.item);
        if (equip == nullptr) {
          return;
        }
        const bool new_item =
            item.position > 0 && !std::ranges::binary_search(owned, equip->sn);
        const bool zero_weapon =
            zero && (item.position == game::item::kZeroLazuliPosition ||
                     item.position == game::item::kZeroLapisPosition);
        if (new_item || zero_weapon) {
          given.emplace_back(item.position, *equip);
        }
      });
  const EndgamePotential potential = GetEndgamePotential(job);
  const EndgameFlameTypes flame_types = GetEndgameFlameTypes(potential);
  const EndgameNebulites nebulites = GetEndgameNebulites(potential);
  const auto gender = static_cast<game::character::Gender>(stat.gender);
  const bool magic = potential.attack == EndgameOption::kMadR;
  util::Rng* const rng =
      user.field() != nullptr ? user.field()->rng() : nullptr;
  size_t rolled = 0;
  size_t full_stars = 0;
  size_t ignore_defense_lines = 0;
  size_t scrolled = 0;
  size_t flamed = 0;
  size_t hammered = 0;
  size_t mounted = 0;
  size_t souls = 0;
  size_t critical_gloves = 0;
  std::string capped;
  for (auto& [position, equip] : given) {
    const wz::ItemTemplate* item =
        wz::ItemInfo::Get().GetItem(equip.base.item_id);
    if (item == nullptr) {
      continue;
    }
    const bool potential_part =
        !game::item::IsNoPotentialBodyPart(equip.base.item_id);
    std::optional<EndgameIgnoreDefense> ignore_defense;
    const bool critical_part =
        potential_part && IsEndgameCriticalGloves(equip, *item);
    if (potential_part) {
      ignore_defense = FindEndgameIgnoreDefense(equip, *item);
      SetEndgamePotential(equip, potential, ignore_defense, critical_part);
    }
    const bool hammer =
        rng != nullptr && ApplyEndgameHammers(equip, *item, *rng);
    const bool traced = ApplyEndgameSpellTraces(equip, *item);
    const bool flame = ApplyEndgameFlame(equip, *item, flame_types);
    const bool nebulite = MountEndgameNebulite(equip, *item, gender, nebulites);
    const bool soul = ApplyEndgameSoul(equip, *item, magic);
    equip.item.imdr = std::max(equip.item.imdr, kEndgameEquipIgnoreDefenseRate);
    const uint8_t stars = GetEndgameStarForce(equip, *item);
    if (stars > 0) {
      equip.option.chuc = stars;
      equip.item.item_state |= game::item::kHyperUpgradeItemState;
    }
    if (!user.inventory().ReplaceEquip(position, equip)) {
      continue;
    }
    if (stars < game::constants::kMaxHyperUpgrade) {
      capped += std::format("{}{} ({})", capped.empty() ? "" : ", ",
                            equip.base.item_id, stars);
    }
    rolled += potential_part ? 1 : 0;
    full_stars += stars == game::constants::kMaxHyperUpgrade ? 1 : 0;
    ignore_defense_lines += ignore_defense ? 1 : 0;
    scrolled += traced ? 1 : 0;
    flamed += flame ? 1 : 0;
    hammered += hammer ? 1 : 0;
    mounted += nebulite ? 1 : 0;
    souls += soul ? 1 : 0;
    critical_gloves += critical_part ? 1 : 0;
  }
  context.Reply(
      "Gave {} end-game items for job {}, {} with potential, {} at {} stars, "
      "{} scrolled, {} flamed, {} with ignore defense lines, +{}% ignore "
      "defense on each.",
      granted, job, rolled, full_stars, game::constants::kMaxHyperUpgrade,
      scrolled, flamed, ignore_defense_lines, kEndgameEquipIgnoreDefenseRate);
  context.Reply(
      "{} hammered, {} with a nebulite, {} soul weapon, {} gloves with three "
      "minimum critical damage lines.",
      hammered, mounted, souls, critical_gloves);
  if (!capped.empty()) {
    context.ReplyWrapped(
        ReplyStyle::kNote,
        std::format("Below {} stars (item cap): {}.",
                    game::constants::kMaxHyperUpgrade, capped));
  }
  if (!missing.empty()) {
    context.Reply(ReplyStyle::kNote, "No item for your job: {}.", missing);
  }
}

LONEMS_COMMAND("core", kTester, "<core id> [count]",
               "Adds cores to your Evolution System storage.") {
  const auto args = context.args();
  const auto id = args.size() == 1 || args.size() == 2
                      ? ParseNumber<int32_t>(args[0])
                      : std::nullopt;
  const auto count =
      args.size() == 2 ? ParseNumber<int32_t>(args[1]) : std::optional(1);
  if (!id || !count || *count <= 0 || !game::evolving::IsCoreItem(*id)) {
    context.Reply("Usage: {}core <core id> [count]", kCommandPrefix);
    return;
  }
  if (context.user().evolving().GainCore(*id, *count)) {
    context.Reply("Added {} of core {}.", *count, *id);
  }
}

LONEMS_COMMAND("cores", kTester, "",
               "Lists your core circuit and storage slots.") {
  const auto& cores = context.user().character_data().records().cores;
  for (const auto type : {game::evolving::SlotType::kCircuit,
                          game::evolving::SlotType::kInventory}) {
    std::string slots;
    for (const game::character::Core& core : cores) {
      if (core.slot_type == std::to_underlying(type)) {
        slots +=
            std::format(" [{}]{}x{}", core.slot, core.core_id, core.left_count);
      }
    }
    context.ReplyWrapped(
        ReplyStyle::kText,
        std::format(
            "{}:{}",
            type == game::evolving::SlotType::kCircuit ? "Circuit" : "Storage",
            slots.empty() ? " empty" : slots));
  }
}

LONEMS_COMMAND("evolving", kTester, "reset",
               "Resets your Evolution System entries for today.") {
  const auto args = context.args();
  user::User& user = context.user();
  if (args.size() != 1 || args[0] != "reset") {
    context.Reply("Usage: {}evolving reset", kCommandPrefix);
    return;
  }
  const auto* field = user.field();
  const auto definition =
      field != nullptr
          ? field->script_engine().FindPartyQuest("evolving_system")
          : nullptr;
  if (!definition) {
    context.Reply("The Evolution System event is unavailable.");
    return;
  }
  game::field::SetPartyQuestDailyCount(user, *definition, 0,
                                       std::chrono::system_clock::now());
  context.Reply("Today's Evolution System entry count is now zero.");
}

LONEMS_COMMAND("card", kTester, "<card item id>",
               "Records a monster card as if you picked it up.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> item_id =
      args.size() == 1 ? ParseNumber<int32_t>(args[0]) : std::nullopt;
  if (!item_id) {
    context.Reply("Usage: {}card <card item id>", kCommandPrefix);
    return;
  }
  if (wz::MonsterBookInfo::Get().GetCard(*item_id) == nullptr) {
    context.Reply("Item {} is not a monster card.", *item_id);
    return;
  }
  if (context.user().monster_book().PickUpMonsterCard(*item_id)) {
    context.Reply("Recorded card {}.", *item_id);
  } else {
    context.Reply("Card {} is already recorded.", *item_id);
  }
}

LONEMS_COMMAND("cardset", kTester, "<set id>",
               "Records every card of a monster set.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> set_id =
      args.size() == 1 ? ParseNumber<int32_t>(args[0]) : std::nullopt;
  if (!set_id) {
    context.Reply("Usage: {}cardset <set id>", kCommandPrefix);
    return;
  }
  const wz::MonsterBookSet* set = wz::MonsterBookInfo::Get().GetSet(*set_id);
  if (set == nullptr) {
    context.Reply("Set {} does not exist.", *set_id);
    return;
  }
  user::User& user = context.user();
  size_t recorded = 0;
  for (const int32_t item_id : set->cards) {
    if (game::monster_book::GetCount(user.character_data(), item_id) == 0 &&
        user.monster_book().PickUpMonsterCard(item_id)) {
      ++recorded;
    }
  }
  context.Reply("Recorded {} cards of {} of set {}.", recorded,
                set->cards.size(), *set_id);
}

LONEMS_COMMAND("familiar", kTester, "<card item id> | fatigue <id> <value>",
               "Gives a familiar card, or sets a familiar's fatigue.") {
  const std::span<const std::string_view> args = context.args();
  if (args.size() == 3 && args[0] == "fatigue") {
    const std::optional<uint32_t> id = ParseNumber<uint32_t>(args[1]);
    const std::optional<uint32_t> fatigue = ParseNumber<uint32_t>(args[2]);
    if (!id || !fatigue ||
        !context.user().familiars().SetFamiliarFatigue(*id, *fatigue)) {
      context.Reply("No familiar {} is registered.", args[1]);
      return;
    }
    context.Reply("Familiar {} fatigue is {}.", *id, *fatigue);
    return;
  }
  const std::optional<int32_t> item_id =
      args.size() == 1 ? ParseNumber<int32_t>(args[0]) : std::nullopt;
  if (!item_id ||
      wz::FamiliarInfo::Get().GetFamiliarByCard(*item_id) == nullptr) {
    context.Reply("Usage: {}familiar <card item id> | fatigue <id> <value>",
                  kCommandPrefix);
    return;
  }
  const user::ItemDelta delta{.item_id = *item_id, .count = 1};
  if (const std::optional<game::inventory::InventoryError> error =
          context.user().inventory().ExchangeItems(std::span(&delta, 1), 0,
                                                   false)) {
    context.Reply("Could not give card {}: {}.", *item_id,
                  InventoryErrorReason(*error));
    return;
  }
  context.Reply("Gave familiar card {}.", *item_id);
}

// NPC shops

namespace {

// The tab test shop sells Red Potion (2000000) for 1 meso
constexpr int32_t kTabTestItem = 2000000;
constexpr int32_t kTabTestPrice = 1;
// The shop id and header npc of the tab test shop (Luna)
constexpr int32_t kTabTestShopId = 1011100;

std::shared_ptr<const game::shop::ShopInfo> MakeTabTestShops() {
  game::shop::NpcShop shop;
  shop.shop_id = kTabTestShopId;
  shop.path = "!shop tabs open";
  for (const game::shop::ShopTabName& tab : game::shop::kShopTabNames) {
    game::shop::ShopItem item;
    item.item_id = kTabTestItem;
    item.price = kTabTestPrice;
    item.tab = tab.tab;
    item.index = static_cast<int32_t>(shop.items.size());
    shop.items.push_back(item);
  }
  shop.buy_item_count = shop.items.size();
  std::vector<game::shop::NpcShop> shops;
  shops.push_back(std::move(shop));
  return std::make_shared<const game::shop::ShopInfo>(
      std::move(shops), std::vector<std::pair<int32_t, int32_t>>{});
}

void OpenShopCommand(const CommandContext& context,
                     std::shared_ptr<const game::shop::ShopInfo> shops,
                     const game::shop::NpcShop& shop) {
  if (!context.user().shop().OpenShop(std::move(shops), shop,
                                      shop.default_npc(), std::nullopt)) {
    context.Reply("Close the shop you have open first.");
    return;
  }
  context.Reply("Opened shop {} ({} items).", shop.shop_id, shop.items.size());
}

}  // namespace

LONEMS_COMMAND("gachapon", kTester, "[tab]",
               "Opens the Gachapon window on your tickets, or on tab 0-6.") {
  const std::span<const std::string_view> args = context.args();
  std::optional<game::gachapon::GachaponTab> tab;
  if (args.size() == 1) {
    const std::optional<int32_t> index = ParseNumber<int32_t>(args[0]);
    tab = index ? game::gachapon::GachaponTabFromIndex(*index) : std::nullopt;
  }
  if (args.size() > 1 || (args.size() == 1 && !tab)) {
    context.Reply("Usage: {}gachapon [tab]", kCommandPrefix);
    return;
  }
  if (!context.user().shop().OpenGachapon(context.server().gachapon(), tab)) {
    context.Reply(tab ? "Close the window you have open first."
                      : "Close the open window, and hold a ticket of tab 0-4.");
    return;
  }
  context.Reply("Opened the Gachapon window.");
}

LONEMS_COMMAND("shop", kTester, "<shop id> | tabs [open]",
               "Opens a shop, or lists the tab names.") {
  const std::span<const std::string_view> args = context.args();
  if (args.size() == 1 && args[0] == "tabs") {
    for (const game::shop::ShopTabName& tab : game::shop::kShopTabNames) {
      context.Reply("{} = {} ({})", tab.name, int{std::to_underlying(tab.tab)},
                    tab.label);
    }
    return;
  }
  if (args.size() == 2 && args[0] == "tabs" && args[1] == "open") {
    static const std::shared_ptr<const game::shop::ShopInfo> test_shops =
        MakeTabTestShops();
    OpenShopCommand(context, test_shops, test_shops->shops().front());
    return;
  }
  const std::optional<int32_t> shop_id =
      args.size() == 1 ? ParseNumber<int32_t>(args[0]) : std::nullopt;
  if (!shop_id) {
    context.Reply("Usage: {}shop <shop id> | tabs [open]", kCommandPrefix);
    return;
  }
  const std::shared_ptr<const game::shop::ShopInfo>& shops =
      context.server().shops();
  const game::shop::NpcShop* shop = shops->GetShop(*shop_id);
  if (shop == nullptr) {
    context.Reply("Shop {} does not exist.", *shop_id);
    return;
  }
  OpenShopCommand(context, shops, *shop);
}

// Cash shop

namespace {

void ReloadCashShopCommand(const CommandContext& context) {
  ReloadLibrary(
      context, context.server().cash_shop_library(),
      {.log_tag = "[CashShop]",
       .library = "cash shop",
       .source = "the cash shop",
       .failed = "Cash shop"},
      [](const game::cash_shop::CashShopLoadResult& result) {
        return std::format(
            "Reloaded {} commodities, {} on sale, SetCashShop {} bytes.",
            result.info->commodities().size(), result.info->on_sale_count(),
            result.set_cash_shop_bytes);
      });
}

std::optional<db::CashCurrency> ParseCashCurrency(const std::string_view text,
                                                  const bool points) {
  if (points) {
    if (text == "vote") {
      return db::CashCurrency::kVotePoint;
    }
    if (text == "donation") {
      return db::CashCurrency::kDonationPoint;
    }
    return std::nullopt;
  }
  if (text == "credit") {
    return db::CashCurrency::kNxCredit;
  }
  if (text == "prepaid") {
    return db::CashCurrency::kNxPrepaid;
  }
  if (text == "maple") {
    return db::CashCurrency::kMaplePoint;
  }
  if (text == "reward") {
    return db::CashCurrency::kRewardPoint;
  }
  return std::nullopt;
}

// cash_charges.source of a charge this command writes
constexpr std::string_view kCommandChargeSource = "command";

struct NxLookupOutcome {
  uint32_t account_id = 0;
  uint8_t world_id = 0;
  std::optional<db::CashBalance> balance;
};

void SendNxChargeReply(server::ChannelServer& server,
                       const std::weak_ptr<user::User>& weak,
                       const std::string_view name, const uint32_t account_id,
                       const uint8_t world_id,
                       const db::Result<db::CashBalance>& result) {
  if (result) {
    server.sessions().RefreshCash(account_id);
  }
  const std::shared_ptr<user::User> user = weak.lock();
  if (user == nullptr || user->state() == user::UserState::kDetached) {
    return;
  }
  const std::string text =
      result
          ? std::format(
                "Cash of {} is now NX Credit {}, Maple Points "
                "{}, reward points {}, NX Prepaid {}, Vote Points {}, Donation "
                "Points {}.",
                name.empty() ? "your account" : name, result->nx_credit,
                result->maple_point, result->reward_point, result->nx_prepaid,
                result->vote_point, result->donation_points.at(world_id))
          : std::format("Charge failed: {}.", result.error().message);
  user->socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, text));
}

void ChargeAccount(const CommandContext& context,
                   const db::CashCurrency currency, const int32_t amount,
                   const std::string& name) {
  const std::optional<int64_t> request_id =
      context.user().inventory().TakeSerialNumber();
  if (!request_id) {
    context.Reply("No serial number is ready, try again.");
    return;
  }
  const uint32_t own_account = context.user().account_id();
  util::LogWarn("[Command] Character {} charges {} of currency {} to {}.",
                context.user().character_id(), amount,
                int{std::to_underlying(currency)},
                name.empty() ? "its own account" : name);
  db::Database& database = context.server().database();
  const size_t connection_count = database.connection_count();
  database.Run(
      own_account, context.server().game_context().get_executor(),
      [name, own_account,
       own_world = context.user().character_data().world_id(), connection_count,
       currency, amount, request_id = *request_id](
          db::Connection& connection) -> db::Result<NxLookupOutcome> {
        uint32_t account_id = own_account;
        uint8_t world_id = own_world;
        if (!name.empty()) {
          auto found = db::FindCharacterAccountByName(connection, name);
          if (!found) {
            return std::unexpected(std::move(found.error()));
          }
          if (!*found) {
            return std::unexpected(
                db::DbError{.code = 0, .message = "no such character"});
          }
          const db::CharacterAccount& target = **found;
          account_id = target.account_id;
          world_id = target.world_id;
          if (account_id % connection_count != own_account % connection_count) {
            return NxLookupOutcome{.account_id = account_id,
                                   .world_id = world_id,
                                   .balance = std::nullopt};
          }
        }
        auto charged = db::ChargeCash(connection,
                                      {.account_id = account_id,
                                       .currency = currency,
                                       .amount = amount,
                                       .source = kCommandChargeSource,
                                       .request_id = request_id,
                                       .world_id = world_id},
                                      util::NowUnixMillis());
        if (!charged) {
          return std::unexpected(std::move(charged.error()));
        }
        return NxLookupOutcome{.account_id = account_id,
                               .world_id = world_id,
                               .balance = *charged};
      },
      [&server = context.server(), weak = context.user().weak_from_this(), name,
       currency, amount,
       request_id = *request_id](db::Result<NxLookupOutcome> outcome) {
        if (!outcome) {
          SendNxChargeReply(server, weak, name, 0, 0,
                            std::unexpected(std::move(outcome.error())));
          return;
        }
        if (outcome->balance) {
          SendNxChargeReply(server, weak, name, outcome->account_id,
                            outcome->world_id, *outcome->balance);
          return;
        }
        const uint32_t target_account = outcome->account_id;
        server.database().Run(
            target_account, server.game_context().get_executor(),
            [target_account, world_id = outcome->world_id, currency, amount,
             request_id](db::Connection& connection) {
              return db::ChargeCash(connection,
                                    {.account_id = target_account,
                                     .currency = currency,
                                     .amount = amount,
                                     .source = kCommandChargeSource,
                                     .request_id = request_id,
                                     .world_id = world_id},
                                    util::NowUnixMillis());
            },
            [&server, weak, name, world_id = outcome->world_id,
             target_account](const db::Result<db::CashBalance>& result) {
              SendNxChargeReply(server, weak, name, target_account, world_id,
                                result);
            });
      });
}

void ChargeAccountCommand(const CommandContext& context, const bool points) {
  const std::span<const std::string_view> args = context.args();
  const std::optional<db::CashCurrency> currency =
      args.size() == 2 || args.size() == 3 ? ParseCashCurrency(args[0], points)
                                           : std::nullopt;
  const std::optional<int32_t> amount =
      currency ? ParseNumber<int32_t>(args[1]) : std::nullopt;
  if (!currency || !amount || *amount == 0 || (points && *amount < 0)) {
    context.Reply("Usage: {}{}", kCommandPrefix,
                  points ? "points <vote|donation> <positive amount> [name]"
                         : "nx <credit|prepaid|maple|reward> <amount> [name]");
    return;
  }
  ChargeAccount(context, *currency, *amount,
                args.size() == 3 ? std::string(args[2]) : "");
}

constexpr std::string_view kGiveCurrencyUsage = "<positive amount> [name]";

template <typename T>
std::optional<T> ParseGrantAmount(const CommandContext& context,
                                  const std::string_view command) {
  const auto args = context.args();
  const auto amount = args.size() == 1 || args.size() == 2
                          ? ParseNumber<T>(args.front())
                          : std::nullopt;
  if (!amount || *amount <= 0) {
    context.Reply("Usage: {}{} {}", kCommandPrefix, command,
                  kGiveCurrencyUsage);
    return std::nullopt;
  }
  return amount;
}

void GivePointsCommand(const CommandContext& context,
                       const db::CashCurrency currency,
                       const std::string_view command) {
  if (const auto amount = ParseGrantAmount<int32_t>(context, command)) {
    const auto args = context.args();
    ChargeAccount(context, currency, *amount,
                  args.size() == 2 ? std::string(args[1]) : "");
  }
}

void GiveMesosCommand(const CommandContext& context,
                      const std::string_view command) {
  const auto amount = ParseGrantAmount<int64_t>(context, command);
  if (!amount) {
    return;
  }
  const auto args = context.args();
  user::User* target = args.size() == 2
                           ? context.server().FindUserByName(args[1])
                           : &context.user();
  if (target == nullptr || target->state() != user::UserState::kInField) {
    context.Reply("The recipient must be in game on this channel.");
    return;
  }
  const auto& stat = target->character_data().character_stat();
  if (!target->inventory().IncMoney(*amount, false)) {
    context.Reply("That grant would exceed the meso cap for {}.",
                  stat.character_name);
    return;
  }
  if (target != &context.user()) {
    ReplyTo(*target, std::format("You received {} mesos.", *amount));
  }
  context.Reply("Gave {} mesos to {}. Balance is now {}.", *amount,
                stat.character_name, stat.money);
}

}  // namespace

LONEMS_COMMAND("nx", kTester, "<credit|prepaid|maple|reward> <amount> [name]",
               "Charges cash to your account, or to the account of a "
               "character. A negative amount takes it away.") {
  ChargeAccountCommand(context, false);
}

LONEMS_COMMAND("points", kTester, "<vote|donation> <amount> [name]",
               "Credits Vote Points to the account or Donation Points to the "
               "character's world.") {
  ChargeAccountCommand(context, true);
}

LONEMS_COMMAND(
    "givevp", kAdmin, kGiveCurrencyUsage,
    "Gives Vote Points to your account or a named character's account.") {
  GivePointsCommand(context, db::CashCurrency::kVotePoint, "givevp");
}

LONEMS_COMMAND(
    "givedp", kAdmin, kGiveCurrencyUsage,
    "Gives Donation Points to the recipient's account in their world.") {
  GivePointsCommand(context, db::CashCurrency::kDonationPoint, "givedp");
}

LONEMS_COMMAND("givemesos", kAdmin, kGiveCurrencyUsage,
               "Gives mesos to you or a character online on this channel.") {
  GiveMesosCommand(context, "givemesos");
}

LONEMS_COMMAND("mesos", kAdmin, kGiveCurrencyUsage,
               "Gives mesos to you or a character online on this channel.") {
  GiveMesosCommand(context, "mesos");
}

LONEMS_COMMAND("reload", kTester,
               "shops | rewards | alba | fields | cashshop | gachapon | "
               "starplanet | scripts",
               "Reloads data files without a restart.") {
  if (context.args().size() == 1 && context.args()[0] == "gachapon") {
    ReloadGachaponCommand(context);
    return;
  }
  if (context.args().size() == 1 && context.args()[0] == "starplanet") {
    ReloadStarPlanetCommand(context);
    return;
  }
  if (context.args().size() == 1 && context.args()[0] == "scripts") {
    ReloadScriptsCommand(context);
    return;
  }
  if (context.args().size() == 1 && context.args()[0] == "rewards") {
    ReloadRewardsCommand(context);
    return;
  }
  if (context.args().size() == 1 && context.args()[0] == "alba") {
    ReloadAlbaCommand(context);
    return;
  }
  if (context.args().size() == 1 && context.args()[0] == "cashshop") {
    ReloadCashShopCommand(context);
    return;
  }
  if (context.args().size() == 1 && context.args()[0] == "fields") {
    ReloadFieldsCommand(context);
    return;
  }
  if (context.args().size() != 1 || context.args()[0] != "shops") {
    context.Reply(
        "Usage: {}reload shops | rewards | alba | fields | cashshop | "
        "gachapon | starplanet | scripts",
        kCommandPrefix);
    return;
  }
  ReloadLibrary(context, context.server().shop_library(),
                {.log_tag = "[Shop]",
                 .library = "shop",
                 .source = "shops",
                 .failed = "Shops"},
                [](const game::shop::ShopLoadResult& result) {
                  return std::format("Reloaded {} shops.",
                                     result.info->shops().size());
                });
}

// Reward box

namespace {

constexpr std::string_view kRewardBoxUsage =
    "item <item id> [count] | <meso|exp|maple> <amount>";

}  // namespace

LONEMS_COMMAND("rewardbox", kTester, kRewardBoxUsage,
               "Puts a reward in your reward box, the gift icon on the left.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> value = args.size() == 2 || args.size() == 3
                                           ? ParseNumber<int32_t>(args[1])
                                           : std::nullopt;
  const std::optional<int32_t> count =
      args.size() == 3 ? ParseNumber<int32_t>(args[2]) : std::optional{1};
  if (!value || !count) {
    context.Reply("Usage: {}rewardbox {}", kCommandPrefix, kRewardBoxUsage);
    return;
  }
  const game::reward_box::RewardBoxGrant grant{
      .date_start = 0,
      .date_end = 0,
      .title = "GM reward",
      .description = "A reward from a GM."};
  const int64_t now = util::NowUnixMillis();
  std::optional<game::reward_box::RewardBoxItem> item;
  if (args[0] == "item") {
    item = game::reward_box::MakeGameItemReward(*value, *count, grant, now);
  } else if (args[0] == "meso" && args.size() == 2) {
    item = game::reward_box::MakeMesoReward(*value, grant, now);
  } else if (args[0] == "exp" && args.size() == 2) {
    item = game::reward_box::MakeExpReward(*value, grant, now);
  } else if (args[0] == "maple" && args.size() == 2) {
    item = game::reward_box::MakeMaplePointReward(*value, grant, now);
  }
  if (!item) {
    context.Reply("Usage: {}rewardbox {}", kCommandPrefix, kRewardBoxUsage);
    return;
  }
  if (const std::optional<std::string_view> error =
          context.user().inventory().GiveRewardBox(std::move(*item));
      error) {
    context.Reply("Not added: {}.", *error);
    return;
  }
  context.Reply("Added to your reward box.");
}

LONEMS_COMMAND("guild", kTester, "<gp|ggp|igp|battlesp> <amount> | resetbattle",
               "Adds guild points, GGP, IGP or battle SP, or resets battle.") {
  const std::span<const std::string_view> args = context.args();
  world::guild::GuildService* guilds = context.server().guild_service();
  const bool reset = args.size() == 1 && args[0] == "resetbattle";
  const std::optional<int32_t> amount =
      args.size() == 2 ? ParseNumber<int32_t>(args[1]) : std::nullopt;
  const bool known_kind =
      args.size() == 2 && (args[0] == "gp" || args[0] == "ggp" ||
                           args[0] == "igp" || args[0] == "battlesp");
  if (!reset && (!amount || *amount <= 0 || !known_kind)) {
    context.Reply("Usage: {}guild <gp|ggp|igp|battlesp> <amount> | resetbattle",
                  kCommandPrefix);
    return;
  }
  if (guilds == nullptr ||
      context.user().guild().guild_membership().guild_id == 0) {
    context.Reply("You are not in a guild.");
    return;
  }
  const uint32_t character_id = context.user().character_id();
  if (reset) {
    guilds->AdminResetBattleSkills(character_id);
    context.Reply("Reset your guild's battle skills.");
    return;
  }
  if (args[0] == "gp") {
    guilds->AdminAddPoint(character_id, *amount);
  } else if (args[0] == "ggp") {
    guilds->AdminAddGgp(character_id, *amount);
  } else if (args[0] == "igp") {
    guilds->AdminAddIgp(character_id, *amount);
  } else {
    guilds->AdminAddBattleSp(character_id, *amount);
  }
  context.Reply("Added {} {} to your guild.", *amount, args[0]);
}

namespace {

using game::job::Job;

using JobName = std::pair<std::string_view, Job>;
using JobClass = std::pair<std::string_view, std::array<Job, 4>>;

constexpr auto kJobNames = std::to_array<JobName>({
    {"beginner", Job::kNovice},
    {"warrior", Job::kSwordman},
    {"fighter", Job::kFighter},
    {"crusader", Job::kCrusader},
    {"hero", Job::kHero},
    {"page", Job::kPage},
    {"whiteknight", Job::kKnight},
    {"paladin", Job::kPaladin},
    {"spearman", Job::kSpearman},
    {"dragonknight", Job::kDragonKnight},
    {"darkknight", Job::kDarkKnight},
    {"magician", Job::kMagician},
    {"wizardfp", Job::kWizardFirePoison},
    {"wizardfirepoison", Job::kWizardFirePoison},
    {"magefp", Job::kMageFirePoison},
    {"magefirepoison", Job::kMageFirePoison},
    {"archmagefp", Job::kArchmageFirePoison},
    {"archmagefirepoison", Job::kArchmageFirePoison},
    {"firepoison", Job::kArchmageFirePoison},
    {"wizardil", Job::kWizardThunderCold},
    {"wizardicelightning", Job::kWizardThunderCold},
    {"mageil", Job::kMageThunderCold},
    {"mageicelightning", Job::kMageThunderCold},
    {"archmageil", Job::kArchmageThunderCold},
    {"archmageicelightning", Job::kArchmageThunderCold},
    {"icelightning", Job::kArchmageThunderCold},
    {"cleric", Job::kCleric},
    {"priest", Job::kPriest},
    {"bishop", Job::kBishop},
    {"archer", Job::kArcher},
    {"hunter", Job::kHunter},
    {"ranger", Job::kRanger},
    {"bowmaster", Job::kBowMaster},
    {"crossbowman", Job::kCrossbowman},
    {"sniper", Job::kSniper},
    {"marksman", Job::kCrossbowMaster},
    {"thief", Job::kRogue},
    {"assassin", Job::kAssassin},
    {"hermit", Job::kHermit},
    {"nightlord", Job::kNightLord},
    {"bandit", Job::kThief},
    {"chiefbandit", Job::kThiefMaster},
    {"shadower", Job::kShadower},
    {"bladerecruit", Job::kDual1},
    {"bladeacolyte", Job::kDual2},
    {"bladespecialist", Job::kDual3},
    {"bladelord", Job::kDual4},
    {"blademaster", Job::kDual5},
    {"dualblade", Job::kDual5},
    {"pirate", Job::kPirate},
    {"brawler", Job::kInfighter},
    {"marauder", Job::kBuccaneer},
    {"buccaneer", Job::kViper},
    {"gunslinger", Job::kGunslinger},
    {"outlaw", Job::kValkyrie},
    {"corsair", Job::kCaptain},
    {"cannonshooter", Job::kCannonShooter2},
    {"cannontrooper", Job::kCannonShooter3},
    {"cannonmaster", Job::kCannonShooter4},
    {"gm", Job::kAdmin},
    {"noblesse", Job::kNoblesse},
    {"legend", Job::kLegend},
    {"citizen", Job::kCitizen},
    {"evan", Job::kEvan10},
    {"evan1", Job::kEvan},
    {"evan2", Job::kEvan2},
    {"evan3", Job::kEvan3},
    {"evan4", Job::kEvan4},
    {"evan5", Job::kEvan5},
    {"evan6", Job::kEvan6},
    {"evan7", Job::kEvan7},
    {"evan8", Job::kEvan8},
    {"evan9", Job::kEvan9},
    {"evan10", Job::kEvan10},
    {"evanbeginner", Job::kEvanJr},
    {"mercedesbeginner", Job::kMercedesJr},
    {"phantombeginner", Job::kPhantomJr},
    {"luminousbeginner", Job::kLuminousJr},
    {"shadebeginner", Job::kHiddenJr},
    {"demonbeginner", Job::kDSlayerJr},
    {"xenonbeginner", Job::kResHybridJr},
    {"mihilebeginner", Job::kMichael0},
    {"kaiserbeginner", Job::kKaiserJr},
    {"angelicbusterbeginner", Job::kABursterJr},
    {"zerobeginner", Job::kZeroJr},
    {"hayatobeginner", Job::kHayatoJr},
    {"kannabeginner", Job::kKannaJr},
    {"beasttamerbeginner", Job::kBeastTamerJr},
    {"beasttamer", Job::kBeastTamer4},
});

constexpr auto kJobClasses = std::to_array<JobClass>({
    {"cannoneer",
     {Job::kCannonShooter, Job::kCannonShooter2, Job::kCannonShooter3,
      Job::kCannonShooter4}},
    {"jett", {Job::kJett, Job::kJett2, Job::kJett3, Job::kJett4}},
    {"dawnwarrior",
     {Job::kSoulFighter, Job::kSoulFighter2, Job::kSoulFighter3,
      Job::kSoulFighter4}},
    {"blazewizard",
     {Job::kFlameWizard, Job::kFlameWizard2, Job::kFlameWizard3,
      Job::kFlameWizard4}},
    {"windarcher",
     {Job::kWindBreaker, Job::kWindBreaker2, Job::kWindBreaker3,
      Job::kWindBreaker4}},
    {"nightwalker",
     {Job::kNightWalker, Job::kNightWalker2, Job::kNightWalker3,
      Job::kNightWalker4}},
    {"thunderbreaker",
     {Job::kStriker, Job::kStriker2, Job::kStriker3, Job::kStriker4}},
    {"aran", {Job::kAran, Job::kAran2, Job::kAran3, Job::kAran4}},
    {"mercedes",
     {Job::kMercedes, Job::kMercedes2, Job::kMercedes3, Job::kMercedes4}},
    {"phantom",
     {Job::kPhantom, Job::kPhantom2, Job::kPhantom3, Job::kPhantom4}},
    {"luminous",
     {Job::kLuminous, Job::kLuminous2, Job::kLuminous3, Job::kLuminous4}},
    {"shade", {Job::kHidden1, Job::kHidden2, Job::kHidden3, Job::kHidden4}},
    {"demonslayer",
     {Job::kDSlayer, Job::kDSlayer2, Job::kDSlayer3, Job::kDSlayer4}},
    {"demonavenger",
     {Job::kDAvenger, Job::kDAvenger2, Job::kDAvenger3, Job::kDAvenger4}},
    {"battlemage", {Job::kBMage, Job::kBMage2, Job::kBMage3, Job::kBMage4}},
    {"wildhunter",
     {Job::kWildHunter, Job::kWildHunter2, Job::kWildHunter3,
      Job::kWildHunter4}},
    {"mechanic",
     {Job::kMechanic, Job::kMechanic2, Job::kMechanic3, Job::kMechanic4}},
    {"xenon",
     {Job::kResHybrid, Job::kResHybrid2, Job::kResHybrid3, Job::kResHybrid4}},
    {"mihile",
     {Job::kMichael1, Job::kMichael2, Job::kMichael3, Job::kMichael4}},
    {"kaiser", {Job::kKaiser1, Job::kKaiser2, Job::kKaiser3, Job::kKaiser4}},
    {"angelicbuster",
     {Job::kABurster1, Job::kABurster2, Job::kABurster3, Job::kABurster4}},
    {"zero", {Job::kZero1, Job::kZero2, Job::kZero3, Job::kZero4}},
    {"hayato", {Job::kHayato, Job::kHayato2, Job::kHayato3, Job::kHayato4}},
    {"kanna", {Job::kKanna, Job::kKanna2, Job::kKanna3, Job::kKanna4}},
});

std::string NormalizeJobName(const std::span<const std::string_view> words) {
  std::string name;
  for (const std::string_view word : words) {
    for (const char c : word) {
      if (util::IsAlnumAscii(c)) {
        name.push_back(util::ToLowerAscii(c));
      }
    }
  }
  return name;
}

// is_dual_job_born 0x5B1520: sub job 1 shows the Dual Blade half of 400
constexpr int16_t kDualBladeSubJob = 1;
constexpr int16_t kNoSubJob = 0;

std::optional<int16_t> FindJobByName(const std::string_view name) {
  for (const auto& [entry_name, job] : kJobNames) {
    if (entry_name == name) {
      return std::to_underlying(job);
    }
  }
  for (const auto& [class_name, advancements] : kJobClasses) {
    if (!name.starts_with(class_name)) {
      continue;
    }
    const std::string_view rest = name.substr(class_name.size());
    if (rest.empty()) {
      return std::to_underlying(advancements.back());
    }
    const std::optional<size_t> advancement = ParseNumber<size_t>(rest);
    if (advancement && *advancement >= 1 &&
        *advancement <= advancements.size()) {
      return std::to_underlying(advancements[*advancement - 1]);
    }
  }
  return std::nullopt;
}

}  // namespace

LONEMS_COMMAND("job", kTester, "<job id | class name>",
               "Changes your job. A class name alone is its fourth job.") {
  const std::span<const std::string_view> args = context.args();
  std::optional<int16_t> job =
      args.size() == 1 ? ParseNumber<int16_t>(args[0]) : std::nullopt;
  if (!job && !args.empty()) {
    job = FindJobByName(NormalizeJobName(args));
  }
  if (!job) {
    context.Reply(
        "Usage: {}job <job id | class name> (hero, night lord, aran 2, ...)",
        kCommandPrefix);
    return;
  }
  user::User& user = context.user();
  if (!user.stat().SetJob(*job)) {
    context.Reply("Job {} is your job already or String.wz does not name it.",
                  *job);
    return;
  }
  game::character::CharacterStat& stat =
      user.mutable_character_data().mutable_character_stat();
  if (game::job::IsDualJob(*job) && stat.sub_job != kDualBladeSubJob) {
    stat.sub_job = kDualBladeSubJob;
    user.MarkDirty();
    context.Reply("Job set to {} as a Dual Blade. Relog to see its skills.",
                  *job);
    return;
  }
  if (!game::job::IsDualJob(*job) && stat.sub_job == kDualBladeSubJob &&
      !game::job::IsBeginnerJob(*job) &&
      *job != game::job::JobId(game::job::Job::kRogue)) {
    stat.sub_job = kNoSubJob;
    user.MarkDirty();
    context.Reply("Job set to {}, no longer a Dual Blade. Relog to see it.",
                  *job);
    return;
  }
  context.Reply("Job set to {}.", *job);
}

LONEMS_COMMAND("leveluntil", kTester, "<level>",
               "Levels up one level at a time, as EXP would, to a level.") {
  const std::optional<uint8_t> target =
      context.args().size() == 1 ? ParseNumber<uint8_t>(context.args()[0])
                                 : std::nullopt;
  user::User& user = context.user();
  const uint8_t start = user.character_data().character_stat().level;
  if (!target || *target <= start || *target > game::character::kMaxLevel) {
    context.Reply("Usage: {}leveluntil <{}-{}>", kCommandPrefix, start + 1,
                  game::character::kMaxLevel);
    return;
  }
  while (user.character_data().character_stat().level < *target) {
    const game::character::CharacterStat& stat =
        user.character_data().character_stat();
    const int64_t missing =
        game::character::GetNextLevelExp(stat.level) - stat.exp;
    if (missing <= 0 || !user.stat().IncExp(missing, false)) {
      break;
    }
  }
  context.Reply("Levelled from {} to {}.", start,
                user.character_data().character_stat().level);
}

LONEMS_COMMAND("exp", kTester, "<amount>", "Gains EXP, levelling up.") {
  const std::optional<int64_t> exp =
      context.args().size() == 1 ? ParseNumber<int64_t>(context.args()[0])
                                 : std::nullopt;
  if (!exp || !context.user().stat().IncExp(*exp, true)) {
    context.Reply("Usage: {}exp <amount>", kCommandPrefix);
    return;
  }
  context.Reply("Gained {} EXP.", *exp);
}

LONEMS_COMMAND("skill", kTester, "<skill id> <level> [master level]",
               "Sets a skill's level, and its master level when given.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> skill_id = args.size() == 2 || args.size() == 3
                                              ? ParseNumber<int32_t>(args[0])
                                              : std::nullopt;
  const std::optional<int32_t> level =
      skill_id ? ParseNumber<int32_t>(args[1]) : std::nullopt;
  const std::optional<int32_t> master =
      args.size() == 3 ? ParseNumber<int32_t>(args[2]) : std::nullopt;
  if (!level || (args.size() == 3 && !master) ||
      !context.user().skills().TeachSkill(*skill_id, *level, master)) {
    context.Reply("Usage: {}skill <skill id> <level> [master level]",
                  kCommandPrefix);
    return;
  }
  context.Reply("Skill {} set to level {}.", *skill_id, *level);
}

LONEMS_COMMAND("maxskills", kTester, "",
               "Maxes every skill you own or have in your skill book.") {
  context.Reply("Maxed {} skills.", context.user().skills().MaxSkills());
}

namespace {

game::field::TransferTarget SameSpot(const user::User& user,
                                     const int32_t field_id,
                                     const game::field::InstanceId instance) {
  game::field::TransferTarget target;
  target.field_id = field_id;
  target.instance = instance;
  target.spawn_position =
      game::field::FieldPoint{.x = user.position().x, .y = user.position().y};
  return target;
}

void ReplyInstance(const CommandContext& context,
                   const game::field::FieldInstance& instance) {
  context.Reply("Instance {} ({}): {} users, {} members, exit {}.",
                instance.id(), instance.name(), instance.user_count(),
                instance.members().size(), instance.return_field());
  if (const game::field::InstanceSharedRoom* room = instance.shared_room()) {
    context.Reply("  shared room {}/{}, entry {}{}", instance.members().size(),
                  room->capacity, instance.entry_closed() ? "closed" : "open",
                  instance.outside_busy() ? ", outside busy" : "");
  }
}

}  // namespace

LONEMS_COMMAND("instance", kTester,
               "[new [field id]|join <id>|leave|list|finish [id]|event <name> "
               "[field id]]",
               "Makes, joins and leaves private copies of fields.") {
  const std::span<const std::string_view> args = context.args();
  user::User& user = context.user();
  game::field::FieldManager& manager = context.server().field_manager();
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  const game::field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  game::field::FieldInstance* current = field->instance();
  if (args.empty()) {
    if (current == nullptr) {
      context.Reply("You are in the shared field {}.", field->field_id());
    } else {
      ReplyInstance(context, *current);
    }
    return;
  }
  const std::string_view action = args[0];
  if (action == "new" && args.size() <= 2) {
    const std::optional<int32_t> field_id =
        args.size() == 2 ? ParseNumber<int32_t>(args[1])
                         : std::optional<int32_t>(field->field_id());
    if (!field_id) {
      context.Reply("Usage: {}instance new [field id]", kCommandPrefix);
      return;
    }
    game::field::FieldInstanceConfig config;
    config.field_ids.push_back(*field_id);
    config.name =
        std::format("{}instance by {}", kCommandPrefix, user.character_id());
    auto created = manager.CreateInstance(std::move(config), nullptr,
                                          user.character_id(), now);
    if (!created) {
      context.Reply("No instance made: {}.",
                    game::field::InstanceCreateErrorName(created.error()));
      return;
    }
    game::field::FieldInstance& instance = **created;
    if (!instance.AddMember(user.character_id())) {
      return;
    }
    if (game::field::FieldInstance* previous =
            manager.InstanceOf(user.character_id());
        previous != nullptr && previous != &instance) {
      previous->RemoveMember(user.character_id());
    }
    game::field::TransferTarget target =
        SameSpot(user, *field_id, instance.id());
    if (*field_id != field->field_id()) {
      target.spawn_position.reset();
    }
    manager.TransferUser(user, target, now);
    context.Reply("You are in instance {} of field {}.", instance.id(),
                  *field_id);
    return;
  }
  if (action == "join" && args.size() == 2) {
    const std::optional<uint32_t> id = ParseNumber<uint32_t>(args[1]);
    game::field::FieldInstance* instance =
        id ? manager.FindInstance(*id) : nullptr;
    if (instance == nullptr || !instance->open()) {
      context.Reply("There is no open instance {}.", args[1]);
      return;
    }
    const int32_t target = instance->Contains(field->field_id())
                               ? field->field_id()
                               : instance->entry_field_id();
    if (!instance->AddMember(user.character_id())) {
      const auto* run = instance->party_quest();
      if (run != nullptr && run->definition().prepared_entry) {
        context.Reply("This event admits players through its entrance.");
      } else {
        context.Reply("Instance {} is full.", instance->id());
      }
      return;
    }
    if (current != nullptr && current != instance) {
      current->RemoveMember(user.character_id());
    }
    manager.TransferUser(user, SameSpot(user, target, instance->id()), now);
    ReplyInstance(context, *instance);
    return;
  }
  if (action == "leave" && args.size() == 1) {
    if (current == nullptr) {
      context.Reply("You are not in an instance.");
      return;
    }
    current->RemoveMember(user.character_id());
    manager.TransferUser(
        user, SameSpot(user, field->field_id(), game::field::kSharedInstance),
        now);
    context.Reply("You are in the shared field {}.", user.field()->field_id());
    return;
  }
  if (action == "list" && args.size() == 1) {
    if (manager.instances().empty()) {
      context.Reply("No instance is open on this channel.");
    }
    for (const auto& instance : manager.instances()) {
      ReplyInstance(context, *instance);
    }
    return;
  }
  if (action == "finish" && args.size() <= 2) {
    std::optional<uint32_t> id;
    if (args.size() == 2) {
      id = ParseNumber<uint32_t>(args[1]);
    } else if (current != nullptr) {
      id = current->id();
    }
    game::field::FieldInstance* instance =
        id ? manager.FindInstance(*id) : nullptr;
    if (instance == nullptr) {
      context.Reply("There is no such instance.");
      return;
    }
    instance->Finish(game::field::FieldInstanceEndReason::kCommand);
    context.Reply("Instance {} is closing.", instance->id());
    return;
  }
  if (action == "event" && (args.size() == 2 || args.size() == 3)) {
    std::optional<int32_t> field_id;
    if (args.size() == 3) {
      field_id = ParseNumber<int32_t>(args[2]);
      if (!field_id) {
        context.Reply("Usage: {}instance event <name> [field id]",
                      kCommandPrefix);
        return;
      }
    }
    if (!server::StartEvent(context.server(), user, args[1], field_id, false)) {
      context.Reply("Event {} did not start, the log says why.", args[1]);
    }
    return;
  }
  context.Reply("Usage: {}instance {}", kCommandPrefix,
                "[new [field id]|join <id>|leave|list|finish [id]|event "
                "<name> [field id]]");
}

namespace {

std::string_view PartyQuestPhaseName(const game::field::PartyQuestPhase phase) {
  switch (phase) {
    case game::field::PartyQuestPhase::kRunning:
      return "running";
    case game::field::PartyQuestPhase::kReward:
      return "reward";
    case game::field::PartyQuestPhase::kFailing:
      return "failing";
    case game::field::PartyQuestPhase::kFinishing:
      return "finishing";
  }
  return "running";
}

constexpr std::string_view kPartyQuestUsage =
    "[start <event> [stage]|clear|fail|info|signal <name> [number]|daily "
    "<event> [count]|points [count]]";

void ReplyPartyQuest(const CommandContext& context,
                     const game::field::FieldInstance& instance,
                     const game::field::PartyQuestRun& run) {
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  const std::optional<game::field::FieldClock::time_point> end =
      instance.clock_end();
  context.Reply(
      "{} (instance {}): stage {} of {}, {}, party {}, leader {}, {} inside, "
      "{} s left",
      run.definition().name, instance.id(), run.stage() + 1,
      run.definition().stages.size(), PartyQuestPhaseName(run.phase()),
      run.party_id(), run.leader_id(), instance.user_count(),
      end && *end > now
          ? std::chrono::ceil<std::chrono::seconds>(*end - now).count()
          : 0);
  for (const uint32_t member : instance.members()) {
    context.Reply("  member {}: {} kills{}", member, run.KillCount(member),
                  instance.FindUser(member) != nullptr ? "" : ", outside");
  }
  for (const game::field::ClosedPortal& portal : run.closed_portals()) {
    context.Reply("  closed {} in {}", portal.portal, portal.field_id);
  }
}

}  // namespace

LONEMS_COMMAND("pq", kAdmin, kPartyQuestUsage,
               "Starts, steps and inspects party quests.") {
  const std::span<const std::string_view> args = context.args();
  user::User& user = context.user();
  const std::string_view action = args.empty() ? "" : args[0];
  game::field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  game::field::FieldInstance* instance = field->instance();
  game::field::PartyQuestRun* run =
      instance != nullptr ? instance->party_quest() : nullptr;
  if (action == "start" && (args.size() == 2 || args.size() == 3)) {
    std::optional<int32_t> stage;
    if (args.size() == 3) {
      stage = ParseNumber<int32_t>(args[2]);
      if (!stage || *stage <= 0) {
        context.Reply("Usage: {}pq start <event> [stage]", kCommandPrefix);
        return;
      }
    }
    if (!server::StartEvent(context.server(), user, args[1], std::nullopt, true,
                            {.ignore_daily = true, .stage = stage})) {
      context.Reply("Party quest {} did not start, the log says why.", args[1]);
    }
    return;
  }
  if (action == "daily" && (args.size() == 2 || args.size() == 3)) {
    const std::shared_ptr<const game::field::PartyQuestDefinition> definition =
        field->script_engine().FindPartyQuest(args[1]);
    if (definition == nullptr) {
      context.Reply("{} is not a loaded party quest.", args[1]);
      return;
    }
    const std::chrono::system_clock::time_point wall_now =
        std::chrono::system_clock::now();
    if (args.size() == 3) {
      const std::optional<int32_t> count = ParseNumber<int32_t>(args[2]);
      if (!count || *count < 0) {
        context.Reply("Usage: {}pq daily <event> [count]", kCommandPrefix);
        return;
      }
      game::field::SetPartyQuestDailyCount(user, *definition, *count, wall_now);
    }
    context.Reply("{}: {} of {} today.", definition->name,
                  game::field::PartyQuestDailyCount(user.character_data(),
                                                    *definition, wall_now),
                  game::field::PartyQuestDailyLimit(*definition));
    return;
  }
  if (action == "points" && args.size() <= 2) {
    if (args.size() == 2) {
      const std::optional<int32_t> count = ParseNumber<int32_t>(args[1]);
      if (!count || *count < 0) {
        context.Reply("Usage: {}pq points [count]", kCommandPrefix);
        return;
      }
      user.quests().SetPointBalance(game::constants::kPartyQuestPointQuest,
                                    *count);
    }
    context.Reply(
        "Party Points: {}.",
        game::shop::GetPointBalance(user.character_data(),
                                    game::constants::kPartyQuestPointQuest));
    return;
  }
  if (run == nullptr) {
    context.Reply("You are not in a party quest. Usage: {}pq {}",
                  kCommandPrefix, kPartyQuestUsage);
    return;
  }
  if ((action == "clear" || action == "fail") && args.size() == 1) {
    game::field::InstancePartyQuestRequest request;
    request.kind = action == "clear"
                       ? game::field::PartyQuestRequestKind::kClearStage
                       : game::field::PartyQuestRequestKind::kFail;
    request.signal.name = "command";
    request.signal.character_id = user.character_id();
    if (action == "clear") {
      run->MarkUntimed();
    }
    context.Reply(instance->QueuePartyQuestRequest(std::move(request))
                      ? "Queued for the next tick."
                      : "The run is closing or busy.");
    return;
  }
  if (action == "signal" && (args.size() == 2 || args.size() == 3) &&
      args[1].size() <= game::constants::kMaxPartyQuestSignalName) {
    game::field::InstancePartyQuestRequest request;
    request.kind = game::field::PartyQuestRequestKind::kSignal;
    request.signal.name = std::string(args[1]);
    request.signal.character_id = user.character_id();
    if (args.size() == 3) {
      const std::optional<int64_t> number = ParseNumber<int64_t>(args[2]);
      if (!number) {
        context.Reply("Usage: {}pq signal <name> [number]", kCommandPrefix);
        return;
      }
      request.signal.args[0] = *number;
      request.signal.arg_count = 1;
    }
    context.Reply(instance->QueuePartyQuestRequest(std::move(request))
                      ? "Queued for the next tick."
                      : "The run is closing or busy.");
    return;
  }
  if (action == "info" && args.size() == 1) {
    ReplyPartyQuest(context, *instance, *run);
    return;
  }
  context.Reply("Usage: {}pq {}", kCommandPrefix, kPartyQuestUsage);
}

namespace {

constexpr std::string_view kMultiStageUsage =
    "stage <n> | gauge <max> | reward <exp|item|expitem> <exp> <item>";

}  // namespace

LONEMS_COMMAND("multistage", kAdmin, kMultiStageUsage,
               "Drives the fieldType 49 stage, gauge and reward banner.") {
  const std::span<const std::string_view> args = context.args();
  user::User& user = context.user();
  game::field::Field* field = user.field();
  game::field::MultiStageState* multi_stage =
      field != nullptr ? field->multi_stage() : nullptr;
  if (multi_stage == nullptr) {
    context.Reply("This is no instanced fieldType 49 copy.");
    return;
  }
  const std::string_view action = args.empty() ? "" : args[0];
  if (action == "stage" && args.size() == 2) {
    if (const std::optional<uint16_t> stage = ParseNumber<uint16_t>(args[1])) {
      multi_stage->SetStage(*field, *stage);
      context.Reply("Stage {}.", *stage);
      return;
    }
  }
  if (action == "gauge" && args.size() == 2) {
    if (const std::optional<int32_t> max = ParseNumber<int32_t>(args[1])) {
      context.Reply(
          multi_stage->SetGauge(*field, *max, game::field::FieldClock::now())
              ? "Gauge set."
              : "The gauge takes 0 or 4 to the spawn cap.");
      return;
    }
  }
  if (action == "reward" && args.size() == 4) {
    const std::optional<game::field::MultiStageRewardType> type =
        game::field::ParseMultiStageRewardType(args[1]);
    const std::optional<int64_t> exp = ParseNumber<int64_t>(args[2]);
    const std::optional<int32_t> item_id = ParseNumber<int32_t>(args[3]);
    if (type && exp && item_id) {
      context.Reply(game::field::MultiStageState::ShowReward(
                        *field, user, *type, *exp, *item_id)
                        ? "Banner sent."
                        : "Refused: EXP 0 to 2^31-1, item 0 or a known item.");
      return;
    }
  }
  context.Reply("Usage: {}multistage {}", kCommandPrefix, kMultiStageUsage);
}

LONEMS_COMMAND("closeshop", kAdmin, "<employer character id>",
               "Closes a Hired Merchant in this field; Fredrick keeps it.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<uint32_t> employer =
      args.size() == 1 ? ParseNumber<uint32_t>(args[0]) : std::nullopt;
  game::field::Field* field = context.user().field();
  if (!employer || field == nullptr) {
    context.Reply("Usage: {}closeshop <employer character id>", kCommandPrefix);
    return;
  }
  std::optional<game::mini_room::MiniRoomSave> save =
      field->mini_room_pool().CloseEntrustedShop(
          *employer, game::constants::MiniRoomLeaveReason::kDestroyByAdmin);
  if (!save) {
    context.Reply("No open Hired Merchant of {} here.", *employer);
    return;
  }
  server::SaveMiniRoom(context.server(), *field, std::move(save));
  context.Reply("Closed the Hired Merchant of {}.", *employer);
}

LONEMS_COMMAND("jaguar", kAdmin, "<riding type 1-9>",
               "Gives a Wild Hunter the jaguar a capture of it would.") {
  const std::optional<uint8_t> type =
      context.args().size() == 1 ? ParseNumber<uint8_t>(context.args()[0])
                                 : std::nullopt;
  if (!type || !game::skill::GiveJaguar(context.user(), *type)) {
    context.Reply("Usage: {}jaguar <riding type 1-9>", kCommandPrefix);
    return;
  }
  context.Reply(
      "Jaguar {} owned, riding type {}.", *type,
      context.user().character_data().ex().wild_hunter_info.riding_type);
}

LONEMS_COMMAND("overload", kAdmin, "<count>",
               "Sets a Demon Avenger's Overload, up to its cap.") {
  user::User& user = context.user();
  const std::optional<int32_t> count =
      context.args().size() == 1 ? ParseNumber<int32_t>(context.args()[0])
                                 : std::nullopt;
  const int32_t cap = game::skill::GetOverloadCap(user);
  if (!count || *count < 0 || *count > cap ||
      !game::job::IsDAvengerJob(user.character_data().character_stat().job)) {
    context.Reply("Usage: {}overload <0-{}>, as a Demon Avenger",
                  kCommandPrefix, cap);
    return;
  }
  game::skill::SetOverload(user, *count);
  context.Reply("Overload set to {} of {}.", game::skill::GetOverload(user),
                cap);
}

LONEMS_COMMAND("supply", kAdmin, "<count>",
               "Sets a Xenon's Surplus Supply, up to its job's cap.") {
  user::User& user = context.user();
  const std::optional<int32_t> count =
      context.args().size() == 1 ? ParseNumber<int32_t>(context.args()[0])
                                 : std::nullopt;
  const int32_t cap = game::skill::GetSurplusSupplyMax(
      user.character_data().character_stat().job);
  const bool learned = user.skills()
                           .GetLearnedSkill(game::skill::SkillIdValue(
                               game::skill::SkillId::kResHybridJrSupplySurplus))
                           .learned();
  if (!count || *count < 0 || *count > cap || cap == 0 || !learned) {
    context.Reply(
        "Usage: {}supply <0-{}>, as a Xenon who learned Supply Surplus",
        kCommandPrefix, cap);
    return;
  }
  game::skill::SetSurplusSupply(user, *count);
  context.Reply("Surplus Supply set to {} of {}.",
                game::skill::GetSurplusSupply(user), cap);
}

namespace {

// The template of the live, non-boss mob nearest the user, 0 for none
int32_t NearestPlainMobTemplate(const user::User& user,
                                const game::field::Field& field) {
  int32_t nearest = 0;
  int64_t nearest_distance = 0;
  for (const game::mob::Mob& mob : field.mob_pool().mobs()) {
    if (mob.dead() || mob.IsBossMob()) {
      continue;
    }
    const int64_t dx = mob.x() - user.position().x;
    const int64_t dy = mob.y() - user.position().y;
    const int64_t distance = (dx * dx) + (dy * dy);
    if (nearest == 0 || distance < nearest_distance) {
      nearest = mob.template_id();
      nearest_distance = distance;
    }
  }
  return nearest;
}

}  // namespace

LONEMS_COMMAND("elite", kAdmin,
               "spawn [grade] | kills <n> | boss | bonus | end | info",
               "Drives the field's elite mobs, elite boss and bonus stage.") {
  const std::span<const std::string_view> args = context.args();
  user::User& user = context.user();
  game::field::Field* field = user.field();
  if (args.empty() || field == nullptr) {
    context.Reply(
        "Usage: {}elite spawn [0-2] | kills <0-{}> | boss | bonus | "
        "end | info",
        kCommandPrefix, game::constants::kEliteBossKillCount - 1);
    return;
  }
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  const std::string_view action = args[0];
  if (action == "spawn" || action == "boss") {
    const int32_t template_id = NearestPlainMobTemplate(user, *field);
    const std::optional<int32_t> grade =
        args.size() == 2 ? ParseNumber<int32_t>(args[1]) : std::nullopt;
    const bool queued =
        template_id != 0 &&
        (action == "spawn"
             ? field->QueueElite(template_id, user.position().x,
                                 user.position().y, grade, now)
             : field->QueueEliteBoss(template_id, user.position().x,
                                     user.position().y));
    context.Reply("{} an elite {} from mob {}.",
                  queued ? "Queued" : "Could not queue",
                  action == "spawn" ? "mob" : "boss", template_id);
    return;
  }
  if (action == "kills") {
    const std::optional<int32_t> kills =
        args.size() == 2 ? ParseNumber<int32_t>(args[1]) : std::nullopt;
    if (!kills) {
      context.Reply("Usage: {}elite kills <0-{}>", kCommandPrefix,
                    game::constants::kEliteBossKillCount - 1);
      return;
    }
    field->SetEliteKills(*kills);
    context.Reply("Elite kills set to {}.", field->elite_state().kills());
    return;
  }
  if (action == "bonus") {
    field->StartEliteBonusStage(now);
    context.Reply("The bonus stage starts.");
    return;
  }
  if (action == "end") {
    field->EndEliteStage(now);
    context.Reply("The elite stage ended.");
    return;
  }
  const game::mob::FieldEliteState& state = field->elite_state();
  context.Reply("Elite: {}, stage {}, {} kills, {} pending.",
                state.enabled() ? "on" : "off",
                std::to_underlying(state.stage()), state.kills(),
                state.pending_elites().size());
  for (const game::mob::EliteBossNotice& notice :
       context.server().field_manager().elite_boss_board().notices()) {
    context.Reply(
        "Boss {} in field {}, {} s left.", notice.template_id, notice.field_id,
        std::chrono::ceil<std::chrono::seconds>(notice.deadline - now).count());
  }
}

LONEMS_COMMAND("defense", kAdmin, "wave <n> | life <n> | points <n>",
               "Edits the Nett's Pyramid defense of your field.") {
  const std::span<const std::string_view> args = context.args();
  game::field::Field* field = context.user().field();
  game::field::DefenseGame* defense =
      field != nullptr ? field->defense() : nullptr;
  if (defense == nullptr) {
    context.Reply("This field has no defense game.");
    return;
  }
  const std::optional<int32_t> value =
      args.size() == 2 ? ParseNumber<int32_t>(args[1]) : std::nullopt;
  if (!value) {
    context.Reply("Usage: {}defense wave <n> | life <n> | points <n>",
                  kCommandPrefix);
    return;
  }
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  bool done = false;
  if (args[0] == "wave") {
    done = defense->SetWave(*value, now);
  } else if (args[0] == "life") {
    done = defense->SetLife(*value, now);
  } else if (args[0] == "points") {
    done = defense->SetPoints(context.user(), *value);
  }
  if (done) {
    context.Reply("Defense {} set to {}.", args[0], *value);
  } else {
    context.Reply("Defense {} {} was refused.", args[0], *value);
  }
}

namespace {

using account::BlockReason;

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

LONEMS_COMMAND("starround", kAdmin, "",
               "Ends the Star Planet round of this world now.") {
  world::star_planet::StarPlanetService* service =
      context.server().star_planet_service();
  if (service == nullptr || context.server().star_planet_board() == nullptr) {
    context.Reply("Star Planet has no ranking board on this channel.");
    return;
  }
  util::LogWarn("[StarPlanet] character {} ends round {} of world {}",
                context.user().character_id(),
                context.server().star_planet_board()->round_id,
                service->world_id());
  service->ForceRoundEnd();
  context.Reply("Round {} ends; every channel settles once the board is out.",
                context.server().star_planet_board()->round_id);
}

LONEMS_COMMAND("starevent", kAdmin, "<bingo|rps|ticket|photo|stop>",
               "Starts a Star Planet world event on this channel now.") {
  using game::constants::StarPlanetWorldEventKind;
  const std::span<const std::string_view> args = context.args();
  server::StarPlanetWorldEvents& events =
      context.server().star_planet_world_events();
  const std::string_view name = args.empty() ? std::string_view() : args[0];
  if (name == "stop") {
    events.StopAll();
    context.Reply("Every world event of this channel ended.");
    return;
  }
  std::optional<StarPlanetWorldEventKind> kind;
  if (name == "bingo") {
    kind = StarPlanetWorldEventKind::kHundredBingo;
  } else if (name == "rps") {
    kind = StarPlanetWorldEventKind::kHundredRps;
  } else if (name == "ticket") {
    kind = StarPlanetWorldEventKind::kLuckyTicket;
  } else if (name == "photo") {
    kind = StarPlanetWorldEventKind::kPhotography;
  }
  if (!kind) {
    context.Reply("Usage: {}starevent <bingo|rps|ticket|photo|stop>",
                  kCommandPrefix);
    return;
  }
  if (!events.StartNow(*kind)) {
    context.Reply(
        "Not a Star Planet channel, or that event or one in its field runs.");
    return;
  }
  context.Reply("World event {} starts.", name);
}

namespace {

constexpr std::string_view kAlbaCommandUsage =
    "backdate <name> <hours> | set <1-5> <1-6> [special] | clear";
constexpr int32_t kMaxAlbaBackdateHours = 168;

enum class AlbaBackdateOutcome : uint8_t {
  kUpdated,
  kNoCharacter,
  kNotWorking,
};

[[nodiscard]] std::optional<bool> ParseAlbaSpecialFlag(
    const std::string_view text) {
  if (text == "1" || util::EqualsIgnoreCase(text, "true") ||
      util::EqualsIgnoreCase(text, "special")) {
    return true;
  }
  if (text == "0" || util::EqualsIgnoreCase(text, "false")) {
    return false;
  }
  return std::nullopt;
}

[[nodiscard]] db::Result<AlbaBackdateOutcome> BackdateAlbaRow(
    db::Connection& connection, const uint32_t character_id,
    const int64_t new_start) {
  return connection.Transaction([&] -> db::Result<AlbaBackdateOutcome> {
    const auto row = db::LoadAlbaRowForUpdate(connection, character_id);
    if (!row) {
      return std::unexpected(row.error());
    }
    if (!*row) {
      return AlbaBackdateOutcome::kNoCharacter;
    }
    const game::alba::AlbaState state{
        .activity_id = (*row)->alba_activity_id,
        .start_time = (*row)->alba_start_time,
        .duration = (*row)->alba_duration,
        .special_reward = (*row)->alba_special_reward != 0};
    if (game::alba::GetAlbaPhase(state) != game::alba::AlbaPhase::kWorking) {
      return AlbaBackdateOutcome::kNotWorking;
    }
    if (const db::Status updated =
            db::UpdateAlba(connection, character_id, state.activity_id,
                           new_start, state.duration, state.special_reward);
        !updated) {
      return std::unexpected(updated.error());
    }
    return AlbaBackdateOutcome::kUpdated;
  });
}

void RunAlbaBackdate(const CommandContext& context, std::string name,
                     const int32_t hours) {
  server::ChannelServer& server = context.server();
  const uint32_t requester_id = context.user().character_id();
  const int64_t now = util::NowUnixMillis();
  const int64_t shift = int64_t{hours} * game::constants::kAlbaHourMillis;
  const int64_t new_start = now > shift ? now - shift : 0;
  auto find_work = [name](db::Connection& connection) {
    return db::FindCharacterAccountByName(connection, name);
  };
  server.database().Run(
      context.user().account_id(), server.game_context().get_executor(),
      std::move(find_work),
      [&server, weak = context.user().weak_from_this(), name = std::move(name),
       requester_id, hours, new_start](
          const db::Result<std::optional<db::CharacterAccount>>& found) {
        if (!found) {
          SendModerationReply(
              weak, std::format("Failed: {}.", found.error().message));
          return;
        }
        if (!*found) {
          SendModerationReply(weak,
                              std::format("No character named {}.", name));
          return;
        }
        const uint32_t character_id = (*found)->character_id;
        const uint32_t account_id = (*found)->account_id;
        if (server.sessions().Find(account_id) !=
            server::AccountLocation::kLogin) {
          SendModerationReply(
              weak, std::format("{} is not at the login screen.", name));
          return;
        }
        auto update_work = [character_id,
                            new_start](db::Connection& connection) {
          return BackdateAlbaRow(connection, character_id, new_start);
        };
        server.database().Run(
            character_id, server.game_context().get_executor(),
            std::move(update_work),
            [weak, name, requester_id, character_id,
             hours](const db::Result<AlbaBackdateOutcome>& result) {
              if (!result) {
                util::LogError("[Alba] Backdate of {} ({}) by {} failed: {}",
                               name, character_id, requester_id,
                               result.error().message);
                SendModerationReply(
                    weak, std::format("Failed: {}.", result.error().message));
                return;
              }
              switch (*result) {
                case AlbaBackdateOutcome::kNoCharacter:
                  SendModerationReply(
                      weak, std::format("No character named {}.", name));
                  return;
                case AlbaBackdateOutcome::kNotWorking:
                  SendModerationReply(
                      weak,
                      std::format("{} is not working a Part-Time Job.", name));
                  return;
                case AlbaBackdateOutcome::kUpdated:
                  util::LogInfo("[Alba] Character {} backdated {} ({}) by {}h",
                                requester_id, name, character_id, hours);
                  SendModerationReply(
                      weak,
                      std::format(
                          "Moved {}'s Part-Time Job start back by {} hour(s).",
                          name, hours));
                  return;
              }
            });
      });
}

}  // namespace

LONEMS_COMMAND("alba", kTester, kAlbaCommandUsage,
               "Adjusts Part-Time Job state for testing.") {
  const std::span<const std::string_view> args = context.args();
  if (args.size() == 1 && args[0] == "clear") {
    context.user().stat().SetAlba({});
    context.Reply("Part-Time Job cleared.");
    return;
  }
  if ((args.size() == 3 || args.size() == 4) && args[0] == "set") {
    const std::optional<uint8_t> activity = ParseNumber<uint8_t>(args[1]);
    const std::optional<int32_t> hours = ParseNumber<int32_t>(args[2]);
    const std::optional<bool> special =
        args.size() == 4 ? ParseAlbaSpecialFlag(args[3]) : std::optional{false};
    if (!activity || !game::alba::IsValidAlbaActivity(*activity) || !hours ||
        *hours < 1 || *hours > game::constants::kAlbaMaxHours || !special) {
      context.Reply("Usage: {}alba {}", kCommandPrefix, kAlbaCommandUsage);
      return;
    }
    const int64_t now = util::NowUnixMillis();
    const int64_t shift = int64_t{*hours} * game::constants::kAlbaHourMillis;
    context.user().stat().SetAlba(
        game::alba::AlbaState{.activity_id = *activity,
                              .start_time = now > shift ? now - shift : 0,
                              .duration = *hours,
                              .special_reward = *special});
    context.Reply("Part-Time Job set to {} ({}h, special={}).",
                  game::alba::AlbaActivityName(*activity), *hours, *special);
    return;
  }
  if (args.size() == 3 && args[0] == "backdate") {
    const std::optional<int32_t> hours = ParseNumber<int32_t>(args[2]);
    if (args[1].empty() || !hours || *hours < 1 ||
        *hours > kMaxAlbaBackdateHours) {
      context.Reply("Usage: {}alba backdate <name> <1-{}>", kCommandPrefix,
                    kMaxAlbaBackdateHours);
      return;
    }
    RunAlbaBackdate(context, std::string(args[1]), *hours);
    return;
  }
  context.Reply("Usage: {}alba {}", kCommandPrefix, kAlbaCommandUsage);
}

}  // namespace lonems::command
