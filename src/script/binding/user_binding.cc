#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/alba/alba.h"
#include "game/android/android.h"
#include "game/android/android_info.h"
#include "game/boss/boss_entry.h"
#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/cosmetic/cosmetic.h"
#include "game/character/level.h"
#include "game/character/new_character.h"
#include "game/character/timed_record.h"
#include "game/constants/boss/boss_entry_constants.h"
#include "game/constants/companion/android_constants.h"
#include "game/constants/item/item_constants.h"
#include "game/constants/item/reward_constants.h"
#include "game/constants/script/script_constants.h"
#include "game/evolving/evolving_system.h"
#include "game/field/dojang/dojang.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/field/mirror_dungeon/mirror_dungeon.h"
#include "game/field/the_seed/the_seed.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/inverse_codex.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/item_use.h"
#include "game/item/potential.h"
#include "game/item/random_equip.h"
#include "game/item/zero_weapon.h"
#include "game/job/job.h"
#include "game/monster_book/monster_book.h"
#include "game/pet/pet.h"
#include "game/reward/reward.h"
#include "game/reward_box/reward_box.h"
#include "game/shop/shop.h"
#include "game/skill/zero/zero.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/user/user_packet.h"
#include "script/binding/binding.h"
#include "script/binding/field.h"
#include "script/binding/item.h"
#include "script/binding/quest.h"
#include "script/binding/user.h"
#include "script/conversation.h"
#include "script/script_engine.h"
#include "server/server_settings.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_android.h"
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
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_inner_ability.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "user/world_notifier.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "world/alliance/alliance.h"
#include "world/guild/guild.h"
#include "wz/android_info.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/monster_book_info.h"
#include "wz/pet_info.h"
#include "wz/string_info.h"
#include "wz/waiting_lines_boss_info.h"

namespace lonems::script {

namespace {

using game::character::CharacterData;
using game::character::CharacterStat;
using game::inventory::Inventory;
using game::inventory::InventoryItem;
using game::inventory::InventoryType;

const CharacterStat& Stat(const User& self, const ScriptArgs& args) {
  return ResolveUser(self, args.state()).character_data().character_stat();
}

int64_t CheckItemSn(const ScriptArgs& args, const int index) {
  const std::string_view text = args.CheckString(index);
  if (text.size() > std::numeric_limits<int64_t>::digits10 + 1U) {
    luaL_argerror(args.state(), index + 1, "invalid item serial number");
  }
  int64_t sn = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), sn);
  if (error != std::errc{} || end != text.data() + text.size()) {
    luaL_argerror(args.state(), index + 1, "invalid item serial number");
  }
  return sn;
}

int32_t CountItem(const CharacterData& character, const int32_t item_id) {
  if (game::evolving::IsCoreItem(item_id)) {
    return game::evolving::CoreCount(character.records().cores, item_id);
  }
  const std::optional<InventoryType> type = ItemInventoryType(item_id);
  if (!type) {
    return 0;
  }
  const int64_t now = util::NowUnixMillis();
  int32_t count = 0;
  character.inventory(*type).ForEachItem([&](const InventoryItem& slot) {
    if (slot.position <= 0 || game::item::Base(slot.item).item_id != item_id ||
        game::item::IsExpiredGeneralItem(slot.item, now)) {
      return;
    }
    const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&slot.item);
    count += bundle != nullptr ? bundle->number : 1;
  });
  return count;
}

bool IsWearing(const CharacterData& character, const int32_t item_id) {
  bool wearing = false;
  character.inventory(InventoryType::kEquip)
      .ForEachItem([&](const InventoryItem& slot) {
        wearing = wearing || (slot.position < 0 &&
                              game::item::Base(slot.item).item_id == item_id);
      });
  return wearing;
}

uint16_t CheckQuestId(const ScriptArgs& args, const int index) {
  const int32_t quest_id = args.CheckInt(index);
  if (!std::in_range<uint16_t>(quest_id)) {
    luaL_argerror(args.state(), index + 1, "quest id out of range");
  }
  return static_cast<uint16_t>(quest_id);
}

InventoryType CheckInventoryType(const ScriptArgs& args, const int index) {
  const int32_t type = args.CheckInt(index);
  if (std::cmp_less(type, std::to_underlying(InventoryType::kEquip)) ||
      std::cmp_greater(type, std::to_underlying(InventoryType::kCash))) {
    luaL_argerror(args.state(), index + 1, "inventory type is 1-5");
  }
  return static_cast<InventoryType>(type);
}

}  // namespace

namespace {

int32_t LiveFieldId(const User& self, const ScriptArgs& args) {
  const user::User& user = ResolveUser(self, args.state());
  if (const game::field::Field* field = user.field()) {
    return field->field_id();
  }
  return static_cast<int32_t>(user.character_data().character_stat().pos_map);
}

}  // namespace

user::User& ConversationUser(lua_State* state) {
  const Conversation* conversation = RunningConversation(state);
  if (conversation == nullptr || conversation->user == nullptr) {
    luaL_error(state, "this conversation has no user");
  }
  return *conversation->user;
}

user::User& ResolveUser(const User& self, lua_State* state) {
  user::User& player = ConversationUser(state);
  if (player.character_id() != self.character_id) {
    luaL_error(state, "user %u is not in this conversation", self.character_id);
  }
  return player;
}

LONEMS_SCRIPT_PROPERTY(User, id, "number") {
  return args.Return(static_cast<int64_t>(Stat(self, args).character_id));
}

LONEMS_SCRIPT_PROPERTY(User, accountId, "number") {
  return args.Return(
      static_cast<int64_t>(ResolveUser(self, args.state()).account_id()));
}

LONEMS_SCRIPT_PROPERTY(User, name, "string") {
  return args.Return(std::string_view(Stat(self, args).character_name));
}

LONEMS_SCRIPT_PROPERTY(User, gender, "number") {
  return args.Return(Stat(self, args).gender);
}

LONEMS_SCRIPT_PROPERTY(User, skin, "number") {
  return args.Return(Stat(self, args).skin);
}

LONEMS_SCRIPT_PROPERTY(User, face, "number") {
  return args.Return(Stat(self, args).face);
}

LONEMS_SCRIPT_PROPERTY(User, hair, "number") {
  return args.Return(Stat(self, args).hair);
}

LONEMS_SCRIPT_PROPERTY(User, level, "number") {
  return args.Return(Stat(self, args).level);
}

LONEMS_SCRIPT_PROPERTY(User, job, "number") {
  return args.Return(Stat(self, args).job);
}

LONEMS_SCRIPT_PROPERTY(User, subJob, "number") {
  return args.Return(Stat(self, args).sub_job);
}

LONEMS_SCRIPT_PROPERTY(User, str, "number") {
  return args.Return(Stat(self, args).str);
}

LONEMS_SCRIPT_PROPERTY(User, dex, "number") {
  return args.Return(Stat(self, args).dex);
}

LONEMS_SCRIPT_PROPERTY(User, int, "number") {
  return args.Return(Stat(self, args).int_);
}

LONEMS_SCRIPT_PROPERTY(User, luk, "number") {
  return args.Return(Stat(self, args).luk);
}

LONEMS_SCRIPT_PROPERTY(User, hp, "number") {
  return args.Return(Stat(self, args).hp);
}

LONEMS_SCRIPT_PROPERTY(User, maxHp, "number") {
  return args.Return(Stat(self, args).max_hp);
}

LONEMS_SCRIPT_PROPERTY(User, mp, "number") {
  return args.Return(Stat(self, args).mp);
}

LONEMS_SCRIPT_PROPERTY(User, maxMp, "number") {
  return args.Return(Stat(self, args).max_mp);
}

LONEMS_SCRIPT_PROPERTY(User, ap, "number") {
  return args.Return(Stat(self, args).ap);
}

LONEMS_SCRIPT_PROPERTY(User, exp, "number") {
  return args.Return(Stat(self, args).exp);
}

LONEMS_SCRIPT_PROPERTY(User, fame, "number") {
  return args.Return(Stat(self, args).pop);
}

LONEMS_SCRIPT_PROPERTY(User, money, "number") {
  return args.Return(Stat(self, args).money);
}

LONEMS_SCRIPT_PROPERTY(User, maplePoint, "number") {
  return args.Return(ResolveUser(self, args.state()).account().maple_point());
}

LONEMS_SCRIPT_PROPERTY(User, votePoint, "number") {
  return args.Return(ResolveUser(self, args.state()).account().vote_point());
}

LONEMS_SCRIPT_PROPERTY(User, donationPoint, "number") {
  const user::User& user = ResolveUser(self, args.state());
  return args.Return(
      user.account().donation_point(user.character_data().world_id()));
}

LONEMS_SCRIPT_METHOD(User, donationWorlds,
                     "(self) -> { { id: number, name: string } }") {
  lua_State* state = args.state();
  const user::User& user = ResolveUser(self, state);
  lua_newtable(state);
  int count = 0;
  for (const world::WorldId world : server::GetServerSettings().worlds) {
    const uint8_t id = std::to_underlying(world);
    if (id == user.character_data().world_id() ||
        !user.account().has_character_in_world(id)) {
      continue;
    }
    lua_createtable(state, 0, 2);
    lua_pushinteger(state, id);
    lua_setfield(state, -2, "id");
    const std::string_view name = world::WorldName(world);
    lua_pushlstring(state, name.data(), name.size());
    lua_setfield(state, -2, "name");
    lua_rawseti(state, -2, ++count);
  }
  return 1;
}

LONEMS_SCRIPT_METHOD(User, transferDonationPoints,
                     "(self, worldId: number, amount: number) -> boolean") {
  const int32_t world_id = args.CheckInt(1);
  if (!std::in_range<uint8_t>(world_id) ||
      !std::ranges::contains(server::GetServerSettings().worlds,
                             static_cast<world::WorldId>(world_id))) {
    return args.Return(false);
  }
  return args.Return(ResolveUser(self, args.state())
                         .inventory()
                         .TransferDonationPoints(static_cast<uint8_t>(world_id),
                                                 args.CheckInt(2)));
}

LONEMS_SCRIPT_PROPERTY(User, monsterBookSetName, "string") {
  const auto& data = ResolveUser(self, args.state()).character_data();
  const auto* set =
      wz::MonsterBookInfo::Get().GetSet(data.ex().monster_book_selected_set_id);
  return args.Return(set != nullptr &&
                             game::monster_book::IsSetComplete(data, *set)
                         ? set->name
                         : std::string_view{});
}

LONEMS_SCRIPT_PROPERTY(User, sp, "number") {
  const CharacterStat& stat = Stat(self, args);
  return args.Return(
      game::character::GetSp(stat, game::character::GetSpBook(stat.job)));
}

LONEMS_SCRIPT_METHOD(User, gainMoney,
                     "(self, amount: number, showMessage: boolean?) -> "
                     "boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .inventory()
                         .IncMoney(args.CheckInt64(1), args.OptBool(2, true)));
}

LONEMS_SCRIPT_METHOD(User, gainExp,
                     "(self, amount: number, showMessage: boolean?) -> "
                     "boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .stat()
                         .IncExp(args.CheckInt64(1), args.OptBool(2, true)));
}

LONEMS_SCRIPT_METHOD(User, expToLevel, "(self, level: number) -> number") {
  const CharacterStat& stat = Stat(self, args);
  return args.Return(
      game::character::GetExpToLevel(stat.level, stat.exp, args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainFame,
                     "(self, amount: number, showMessage: boolean?) -> "
                     "boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .stat()
                         .IncPop(args.CheckInt(1), args.OptBool(2, true)));
}

LONEMS_SCRIPT_METHOD(User, gainSp,
                     "(self, amount: number, showMessage: boolean?) -> "
                     "boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .stat()
                         .IncSp(args.CheckInt(1), args.OptBool(2, true)));
}

LONEMS_SCRIPT_METHOD(User, teachSkill,
                     "(self, skill: number, level: number, masterLevel: "
                     "number?) -> boolean") {
  const int32_t level = args.CheckInt(2);
  const std::optional<int32_t> master_level =
      args.IsNone(3) ? std::nullopt : std::optional(args.CheckInt(3));
  return args.Return(ResolveUser(self, args.state())
                         .skills()
                         .TeachSkill(args.CheckInt(1), level, master_level));
}

LONEMS_SCRIPT_METHOD(User, removeSkill, "(self, skill: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state()).skills().RemoveSkill(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, unlockInnerAbility, "(self) -> boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .inner_ability()
                         .UnlockCharacterPotentialLine());
}

LONEMS_SCRIPT_PROPERTY(User, innerAbilityLines, "number") {
  return args.Return(
      static_cast<int32_t>(ResolveUser(self, args.state())
                               .character_data()
                               .records()
                               .character_potential_skills.size()));
}

LONEMS_SCRIPT_METHOD(User, gainHp, "(self, amount: number) -> ()") {
  ResolveUser(self, args.state()).stat().IncHp(args.CheckInt(1));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, gainMp, "(self, amount: number) -> ()") {
  ResolveUser(self, args.state()).stat().IncMp(args.CheckInt(1));
  return ScriptArgs::Return();
}

// The longest buff a script may give, so the milliseconds fit an int32
constexpr int32_t kMaxScriptItemBuffSeconds = 24 * 60 * 60;

LONEMS_SCRIPT_METHOD(
    User, giveItemBuff,
    "(self, itemId: number, stat: string, value: number, seconds: number) -> "
    "boolean") {
  const int32_t item_id = args.CheckInt(1);
  const std::optional<game::stat::CharacterTemporaryStat> stat =
      game::item::FindItemBuffStat(args.CheckString(2));
  const int32_t value = args.CheckInt(3);
  const int32_t seconds = args.CheckInt(4);
  if (!stat) {
    luaL_argerror(args.state(), args.stack_index(2),
                  "expected an Item.wz spec key such as indiePad");
  }
  if (item_id <= 0 || seconds <= 0 || seconds > kMaxScriptItemBuffSeconds) {
    return args.Return(false);
  }
  game::item::ItemBuffEffect effect;
  effect.duration_ms = static_cast<int32_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::seconds(seconds))
          .count());
  effect.stats[0] = game::item::ItemBuffStat{.stat = *stat, .value = value};
  effect.count = 1;
  ResolveUser(self, args.state())
      .buffs()
      .ApplyItemBuff(effect, item_id, std::chrono::steady_clock::now());
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(User, gainMaxHp, "(self, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state()).stat().IncMaxHp(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainMaxMp, "(self, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state()).stat().IncMaxMp(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainAp, "(self, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state()).stat().IncAp(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainStr, "(self, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state())
          .stat()
          .IncBasicStat(game::character::cs::kStr, args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainDex, "(self, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state())
          .stat()
          .IncBasicStat(game::character::cs::kDex, args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainInt, "(self, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state())
          .stat()
          .IncBasicStat(game::character::cs::kInt, args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainLuk, "(self, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state())
          .stat()
          .IncBasicStat(game::character::cs::kLuk, args.CheckInt(1)));
}

namespace {

struct BasicStatName {
  std::string_view name;
  uint64_t flag;
};

constexpr std::array kBasicStatNames = {
    BasicStatName{.name = "str", .flag = game::character::cs::kStr},
    BasicStatName{.name = "dex", .flag = game::character::cs::kDex},
    BasicStatName{.name = "int", .flag = game::character::cs::kInt},
    BasicStatName{.name = "luk", .flag = game::character::cs::kLuk},
};

}  // namespace

LONEMS_SCRIPT_METHOD(User, resetAp, "(self, stat: string) -> boolean") {
  const std::string_view name = args.CheckString(1);
  for (const BasicStatName& stat : kBasicStatNames) {
    if (stat.name == name) {
      return args.Return(
          ResolveUser(self, args.state()).stat().ResetAp(stat.flag));
    }
  }
  luaL_argerror(args.state(), args.stack_index(1),
                "expected str, dex, int or luk");
}

LONEMS_SCRIPT_METHOD(User, setLevel, "(self, level: number) -> boolean") {
  const int32_t level = args.CheckInt(1);
  if (!std::in_range<uint8_t>(level)) {
    return args.Return(false);
  }
  return args.Return(ResolveUser(self, args.state())
                         .stat()
                         .SetLevel(static_cast<uint8_t>(level)));
}

// CWvsContext::UI_Open 0x16AFBC0 type, 201 for the Equipment Enchant window
LONEMS_SCRIPT_METHOD(User, openUI, "(self, uiType: number) -> boolean") {
  const int32_t ui_type = args.CheckInt(1);
  if (!std::in_range<uint16_t>(ui_type)) {
    return args.Return(false);
  }
  return args.Return(ResolveUser(self, args.state())
                         .conversation()
                         .OpenUI(static_cast<uint16_t>(ui_type)));
}

// LP 598 to this user. UI 515 is refused: its window reads one more byte
LONEMS_SCRIPT_METHOD(User, openUIWithOption,
                     "(self, uiType: number, option: number) -> boolean") {
  // CUserLocal::OnOpenUIWithOption 0x14D6660 reads a trailing u8 for UI 515
  constexpr int32_t kOpenUIWithTrailingByte = 515;
  const int32_t ui_type = args.CheckInt(1);
  const int32_t option = args.CheckInt(2);
  if (ui_type < 0 || ui_type == kOpenUIWithTrailingByte) {
    return args.Return(false);
  }
  ResolveUser(self, args.state())
      .socket()
      .SendPacket(
          net::packets::user::UserOpenUIWithOption(ui_type, option, {}));
  return args.Return(true);
}

// LP 186 to this user: a FloatNotice portrait and a line
LONEMS_SCRIPT_METHOD(User, weatherNotice,
                     "(self, text: string, type: number, ms: number) -> ()") {
  const std::string_view text = args.CheckString(1);
  const int32_t type = args.CheckInt(2);
  const int64_t ms = args.CheckInt64(3);
  if (text.size() > game::constants::kMaxScriptMessageLength) {
    luaL_argerror(args.state(), 2, "text is too long");
  }
  if (type < 0 || ms < 0) {
    luaL_argerror(args.state(), 3, "type and ms must not be negative");
  }
  game::field::SendTheSeedNotice(ResolveUser(self, args.state()), text, type,
                                 std::chrono::milliseconds(ms));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, showClock, "(self, seconds: number) -> ()") {
  const int32_t seconds = args.CheckInt(1);
  if (seconds <= 0) {
    luaL_argerror(args.state(), 2, "seconds must be positive");
  }
  ResolveUser(self, args.state())
      .socket()
      .SendPacket(net::packets::field::Clock(seconds));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, setJob, "(self, job: number) -> boolean") {
  const int32_t job = args.CheckInt(1);
  if (!std::in_range<int16_t>(job)) {
    return args.Return(false);
  }
  return args.Return(
      ResolveUser(self, args.state()).stat().SetJob(static_cast<int16_t>(job)));
}

LONEMS_SCRIPT_METHOD(User, setSkin, "(self, skin: number) -> boolean") {
  const int32_t skin = args.CheckInt(1);
  if (!std::in_range<uint8_t>(skin)) {
    return args.Return(false);
  }
  return args.Return(ResolveUser(self, args.state())
                         .look()
                         .SetSkin(static_cast<uint8_t>(skin)));
}

LONEMS_SCRIPT_METHOD(
    User, setDamageSkin,
    "(self, skin: number) -> \"changed\" | \"unchanged\" | \"invalid\" | "
    "\"zero\" | \"basiceff\"") {
  return args.Return(user::DamageSkinChangeName(
      ResolveUser(self, args.state()).look().SetDamageSkin(args.CheckInt(1))));
}

LONEMS_SCRIPT_METHOD(User, damageSkin, "(self) -> number") {
  return args.Return(static_cast<int64_t>(
      ResolveUser(self, args.state()).look().active_damage_skin()));
}

LONEMS_SCRIPT_METHOD(User, setFace, "(self, face: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state()).look().SetFace(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, setHair, "(self, hair: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state()).look().SetHair(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, validLooks, "(self, ids: {number}) -> {number}") {
  static_cast<void>(ResolveUser(self, args.state()));
  const std::vector<int32_t> ids =
      args.CheckIntList(1, game::character::kMaxAvatarCandidates);
  lua_State* state = args.state();
  lua_createtable(state, static_cast<int>(ids.size()), 0);
  int index = 1;
  for (const int32_t id : ids) {
    if (game::character::IsValidLook(game::character::LookKindOf(id), id)) {
      lua_pushnumber(state, id);
      lua_rawseti(state, -2, index++);
    }
  }
  return 1;
}

// The field the user stands in. Inside an instance pos_map is its exit
LONEMS_SCRIPT_PROPERTY(User, fieldId, "number") {
  return args.Return(static_cast<int64_t>(LiveFieldId(self, args)));
}

// The position from the user's last move, not the one a request carries
LONEMS_SCRIPT_PROPERTY(User, x, "number") {
  return args.Return(
      static_cast<int64_t>(ResolveUser(self, args.state()).position().x));
}

LONEMS_SCRIPT_PROPERTY(User, y, "number") {
  return args.Return(
      static_cast<int64_t>(ResolveUser(self, args.state()).position().y));
}

LONEMS_SCRIPT_PROPERTY(User, field, "Field") {
  return args.ReturnObject(Field{.field_id = LiveFieldId(self, args)});
}

// 0 in a shared field
LONEMS_SCRIPT_PROPERTY(User, instanceId, "number") {
  const game::field::Field* field = ResolveUser(self, args.state()).field();
  return args.Return(static_cast<int64_t>(
      field != nullptr ? field->key().instance : game::field::kSharedInstance));
}

LONEMS_SCRIPT_METHOD(User, outOfLivesIn, "(self, fieldId: number) -> boolean") {
  const user::User& user = ResolveUser(self, args.state());
  const int32_t field_id = args.CheckInt(1);
  const game::field::Field* field = user.field();
  const game::field::FieldInstance* instance =
      field != nullptr ? field->instance() : nullptr;
  return args.Return(instance != nullptr &&
                     instance->IsOutOfLivesIn(user.character_id(), field_id));
}

// Ends the conversation. The instance's encounter picks the destination
LONEMS_SCRIPT_METHOD(User, useEncounterPortal,
                     "(self, portalId: number) -> never") {
  const auto& user = ResolveUser(self, args.state());
  const auto* portal = RunningConversation(args.state())->source_portal;
  const int32_t id = args.CheckInt(1);
  const auto* field = user.field();
  return ScriptEngine::From(args.state())
      .End(args.state(),
           EncounterPortalAction{
               .portal =
                   portal != nullptr && portal->sn == id ? portal : nullptr,
               .instance_id = field != nullptr ? field->key().instance
                                               : game::field::kSharedInstance,
               .field_key = user.field_key()});
}

// Ends the conversation, then the user leaves the instance they are in
LONEMS_SCRIPT_METHOD(User, leaveInstance, "(self) -> never") {
  const auto* field = ResolveUser(self, args.state()).field();
  return ScriptEngine::From(args.state())
      .End(args.state(),
           LeaveInstanceAction{
               .instance_id = field != nullptr ? field->key().instance
                                               : game::field::kSharedInstance});
}

// Ends the conversation, then starts scripts/event/<name> in a new instance
LONEMS_SCRIPT_METHOD(User, createInstance,
                     "(self, name: string, fieldId: number?, withParty: "
                     "boolean?) -> never") {
  static_cast<void>(ResolveUser(self, args.state()));
  EventStartAction start{.name = std::string(args.CheckString(1)),
                         .field_id = std::nullopt,
                         .with_party = args.OptBool(3, false)};
  if (!args.IsNone(2)) {
    start.field_id = args.CheckInt(2);
  }
  return ScriptEngine::From(args.state()).End(args.state(), std::move(start));
}

LONEMS_SCRIPT_METHOD(User, enterSharedRoom, "(self, name: string) -> never") {
  static_cast<void>(ResolveUser(self, args.state()));
  return ScriptEngine::From(args.state())
      .End(args.state(),
           EventStartAction{.name = std::string(args.CheckString(1)),
                            .field_id = std::nullopt,
                            .shared_room = true});
}

// The party's character ids, the user included. sameField keeps the ones
// standing in the user's field
LONEMS_SCRIPT_METHOD(User, partyMembers,
                     "(self, sameField: boolean?) -> { number }") {
  const user::User& user = ResolveUser(self, args.state());
  const bool same_field = args.OptBool(1, false);
  const game::field::Field* field = user.field();
  lua_State* state = args.state();
  lua_createtable(state, 0, 0);
  int index = 1;
  if (user.party().party_members().party_id == 0) {
    lua_pushnumber(state, static_cast<double>(user.character_id()));
    lua_rawseti(state, -2, index);
    return 1;
  }
  for (const uint32_t member : user.party().party_members().character_ids) {
    if (member == 0 ||
        (same_field &&
         (field == nullptr || field->user_pool().Find(member) == nullptr))) {
      continue;
    }
    lua_pushnumber(state, static_cast<double>(member));
    lua_rawseti(state, -2, index++);
  }
  return 1;
}

LONEMS_SCRIPT_PROPERTY(User, partyLeader, "boolean") {
  const user::User& user = ResolveUser(self, args.state());
  const world::party::PartyMembers& party = user.party().party_members();
  return args.Return(party.party_id != 0 &&
                     party.leader_id == user.character_id());
}

namespace {

const game::boss::BossEntryGroup& CheckBossEntryGroup(const ScriptArgs& args,
                                                      const int index) {
  const std::string_view key = args.CheckString(index);
  const game::boss::BossEntryGroup* group =
      key.size() <= game::constants::kMaxBossEntryGroupKeyLength
          ? game::boss::BossEntryInfo::Get().Find(key)
          : nullptr;
  if (group == nullptr) {
    std::array<char, game::constants::kMaxBossEntryGroupKeyLength + 1> shown{};
    std::copy_n(key.begin(), std::min(key.size(), shown.size() - 1),
                shown.begin());
    luaL_error(args.state(), "'%s' names no boss entry group", shown.data());
  }
  return *group;
}

const wz::WaitingLinesBossGradeInfo& CheckBossGrade(const ScriptArgs& args,
                                                    const int group_index) {
  const game::boss::BossEntryGroup& group =
      CheckBossEntryGroup(args, group_index);
  const int32_t difficulty = args.CheckInt(group_index + 1);
  const wz::WaitingLinesBossGradeInfo* grade =
      game::boss::FindBossEntryGrade(group, difficulty);
  if (grade == nullptr) {
    luaL_error(args.state(), "boss group %s has no difficulty %d",
               group.key.c_str(), difficulty);
  }
  return *grade;
}

}  // namespace

LONEMS_SCRIPT_METHOD(User, bossEntriesLeft, "(self, group: string) -> number") {
  const user::User& user = ResolveUser(self, args.state());
  return args.Return(game::boss::BossEntriesLeft(
      user.character_data().records(), CheckBossEntryGroup(args, 1),
      std::chrono::system_clock::now()));
}

LONEMS_SCRIPT_METHOD(User, bossEntryLimit, "(self, group: string) -> number") {
  static_cast<void>(ResolveUser(self, args.state()));
  return args.Return(CheckBossEntryGroup(args, 1).limit);
}

LONEMS_SCRIPT_METHOD(User, bossEntryBlocked,
                     "(self, group: string, withParty: boolean?) -> string?") {
  lua_State* state = args.state();
  const user::User& user = ResolveUser(self, state);
  const game::boss::BossEntryGroup& group = CheckBossEntryGroup(args, 1);
  const std::optional<game::boss::BossEntryBlock> blocked =
      game::boss::FirstBossEntryBlocked(user, group, args.OptBool(2, false),
                                        std::chrono::system_clock::now());
  if (!blocked) {
    lua_pushnil(state);
    return 1;
  }
  return args.Return(std::string_view(
      blocked->user->character_data().character_stat().character_name));
}

LONEMS_SCRIPT_METHOD(User, bossEntryRefusal,
                     "(self, group: string, withParty: boolean?) -> string?") {
  lua_State* state = args.state();
  const user::User& user = ResolveUser(self, state);
  const game::boss::BossEntryGroup& group = CheckBossEntryGroup(args, 1);
  const std::chrono::system_clock::time_point now =
      std::chrono::system_clock::now();
  const std::optional<game::boss::BossEntryBlock> blocked =
      game::boss::FirstBossEntryBlocked(user, group, args.OptBool(2, false),
                                        now);
  if (!blocked) {
    lua_pushnil(state);
    return 1;
  }
  return args.Return(std::string_view(game::boss::BossEntryRefusalText(
      group, *blocked, game::boss::BossEntryTextMarkup::kDialog, now)));
}

LONEMS_SCRIPT_METHOD(User, bossClears, "(self, group: string) -> number") {
  const user::User& user = ResolveUser(self, args.state());
  return args.Return(game::boss::BossClears(user.character_data().records(),
                                            CheckBossEntryGroup(args, 1),
                                            std::chrono::system_clock::now()));
}

LONEMS_SCRIPT_METHOD(User, resetBossEntry, "(self, group: string) -> boolean") {
  user::User& user = ResolveUser(self, args.state());
  return args.Return(
      game::boss::ResetBossEntry(user, CheckBossEntryGroup(args, 1)));
}

LONEMS_SCRIPT_METHOD(User, partyMemberLacking,
                     "(self, itemId: number) -> string?") {
  lua_State* state = args.state();
  const user::User& user = ResolveUser(self, state);
  const int32_t item_id = args.CheckInt(1);
  const auto lacks = [item_id](const user::User& member) {
    return CountItem(member.character_data(), item_id) <= 0;
  };
  const user::User* lacking =
      lacks(user) ? &user : game::boss::FindPartyMemberInField(user, lacks);
  if (lacking == nullptr) {
    lua_pushnil(state);
    return 1;
  }
  return args.Return(std::string_view(
      lacking->character_data().character_stat().character_name));
}

LONEMS_SCRIPT_METHOD(User, partyMemberBelowLevel,
                     "(self, minLevel: number) -> string?") {
  lua_State* state = args.state();
  const user::User& user = ResolveUser(self, state);
  const int32_t min_level = args.CheckInt(1);
  const auto below = [min_level](const user::User& member) {
    return std::cmp_less(member.character_data().character_stat().level,
                         min_level);
  };
  const user::User* blocked =
      below(user) ? &user : game::boss::FindPartyMemberInField(user, below);
  if (blocked == nullptr) {
    lua_pushnil(state);
    return 1;
  }
  return args.Return(std::string_view(
      blocked->character_data().character_stat().character_name));
}

LONEMS_SCRIPT_METHOD(User, bossGradeBlocked,
                     "(self, group: string, difficulty: number, "
                     "withParty: boolean?) -> string?") {
  lua_State* state = args.state();
  const user::User& user = ResolveUser(self, state);
  const user::User* blocked = game::boss::FirstBossGradeBlocked(
      user, CheckBossGrade(args, 1), args.OptBool(3, false));
  if (blocked == nullptr) {
    lua_pushnil(state);
    return 1;
  }
  return args.Return(std::string_view(
      blocked->character_data().character_stat().character_name));
}

LONEMS_SCRIPT_FUNCTION(bossGradeMinLevel,
                       "(group: string, difficulty: number) -> number") {
  return args.Return(CheckBossGrade(args, 1).level_min);
}

LONEMS_SCRIPT_FUNCTION(bossGradeReqItem,
                       "(group: string, difficulty: number) -> number") {
  return args.Return(CheckBossGrade(args, 1).req_item);
}

LONEMS_SCRIPT_FUNCTION(bossEntryName, "(group: string) -> string") {
  return args.Return(std::string_view(CheckBossEntryGroup(args, 1).name));
}

LONEMS_SCRIPT_FUNCTION(bossEntryResetText, "(group: string) -> string") {
  return args.Return(std::string_view(
      game::boss::BossEntryResetText(CheckBossEntryGroup(args, 1), nullptr,
                                     std::chrono::system_clock::now())));
}

LONEMS_SCRIPT_FUNCTION(bossEntryBlockedText,
                       "(group: string, name: string) -> string") {
  const game::boss::BossEntryGroup& group = CheckBossEntryGroup(args, 1);
  return args.Return(std::string_view(game::boss::BossEntryBlockedText(
      group, args.CheckString(2), nullptr, std::chrono::system_clock::now())));
}

namespace {

game::character::TimedRecordPeriod CheckScriptTimedRecordPeriod(
    const ScriptArgs& args, const int index) {
  const std::string_view period = args.CheckString(index);
  if (period == "day") {
    return game::character::TimedRecordPeriod::kDay;
  }
  if (period == "week") {
    return game::character::TimedRecordPeriod::kWeek;
  }
  if (period == "lifetime") {
    return game::character::TimedRecordPeriod::kLifetime;
  }
  luaL_argerror(args.state(), args.stack_index(index),
                "expected day, week or lifetime");
}

}  // namespace

LONEMS_SCRIPT_METHOD(User, timedRecord,
                     "(self, key: string, period: \"day\" | \"week\" | "
                     "\"lifetime\") -> number") {
  const user::User& user = ResolveUser(self, args.state());
  const std::string_view key = args.CheckString(1);
  const game::character::TimedRecordPeriod period =
      CheckScriptTimedRecordPeriod(args, 2);
  if (!game::character::IsValidTimedRecordKey(key)) {
    return args.Return(int64_t{0});
  }
  return args.Return(game::character::GetTimedRecord(
      user.character_data().records(), key, period,
      std::chrono::system_clock::now()));
}

LONEMS_SCRIPT_METHOD(User, setTimedRecord,
                     "(self, key: string, period: \"day\" | \"week\" | "
                     "\"lifetime\", value: number) -> boolean") {
  user::User& user = ResolveUser(self, args.state());
  const std::string_view key = args.CheckString(1);
  const game::character::TimedRecordPeriod period =
      CheckScriptTimedRecordPeriod(args, 2);
  const int64_t value = args.CheckInt64(3);
  if (!game::character::IsValidTimedRecordKey(key)) {
    return args.Return(false);
  }
  return args.Return(user.quests().SetTimedRecord(
      key, period, value, std::chrono::system_clock::now()));
}

LONEMS_SCRIPT_METHOD(User, itemCount, "(self, itemId: number) -> number") {
  return args.Return(CountItem(ResolveUser(self, args.state()).character_data(),
                               args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, rollNebuliteBox, "(self) -> number") {
  return args.Return(
      ResolveUser(self, args.state()).item_upgrade().RollNebuliteBox());
}

LONEMS_SCRIPT_METHOD(User, hasItem,
                     "(self, itemId: number, count: number?) -> boolean") {
  const int32_t count = args.OptInt(2, 1);
  return args.Return(CountItem(ResolveUser(self, args.state()).character_data(),
                               args.CheckInt(1)) >= count);
}

LONEMS_SCRIPT_METHOD(User, isWearing, "(self, itemId: number) -> boolean") {
  return args.Return(IsWearing(ResolveUser(self, args.state()).character_data(),
                               args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, wornItemFor, "(self, itemId: number) -> number") {
  const CharacterData& character =
      ResolveUser(self, args.state()).character_data();
  const auto part = std::to_underlying(game::character::GetBodyPartFromItem(
      args.CheckInt(1),
      static_cast<game::character::Gender>(character.character_stat().gender)));
  const InventoryItem* worn = part > 0
                                  ? character.inventory(InventoryType::kEquip)
                                        .Find(static_cast<int16_t>(-part))
                                  : nullptr;
  return args.Return(worn != nullptr ? game::item::Base(worn->item).item_id
                                     : 0);
}

LONEMS_SCRIPT_METHOD(
    User, quoteInverseCodex,
    "(self) -> {level: number, maxLevel: number, cost: number}?") {
  lua_State* state = args.state();
  const auto quote = game::item::QuoteWornInverseCodex(
      ResolveUser(self, state).character_data());
  if (!quote) {
    return 0;
  }
  lua_createtable(state, 0, 3);
  lua_pushinteger(state, quote->level);
  lua_setfield(state, -2, "level");
  lua_pushinteger(state, quote->max_level);
  lua_setfield(state, -2, "maxLevel");
  lua_pushinteger(state, quote->cost);
  lua_setfield(state, -2, "cost");
  return 1;
}

LONEMS_SCRIPT_METHOD(
    User, upgradeInverseCodex,
    "(self, level: number, cost: number) -> (boolean, string)") {
  lua_State* state = args.state();
  const auto upgraded =
      ResolveUser(self, state)
          .item_upgrade()
          .UpgradeInverseCodex(args.CheckInt(1), args.CheckInt(2));
  lua_pushboolean(state, static_cast<int>(upgraded.has_value()));
  const std::string_view reason = upgraded ? "" : upgraded.error();
  lua_pushlstring(state, reason.data(), reason.size());
  return 2;
}

LONEMS_SCRIPT_METHOD(User, wearNewEquip, "(self, itemId: number) -> boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .inventory()
                         .WearNewEquip(args.CheckInt(1)));
}

LONEMS_SCRIPT_PROPERTY(User, dressChanged, "boolean") {
  return args.Return(ResolveUser(self, args.state()).look().dress_changed());
}

LONEMS_SCRIPT_METHOD(User, setDressUpInfo,
                     "(self, look: { face: number?, hair: number?, clothe: "
                     "number?, skin: number?, mixBase: number?, mixAdd: "
                     "number?, mixProb: number? }) -> boolean") {
  // AvatarLook::ChangeDress 0x6BF910 mixes only colours 0-7
  constexpr int32_t kMaxDressUpMixColor = 7;
  constexpr int32_t kMaxDressUpSkin = 255;
  user::User& user = ResolveUser(self, args.state());
  if (!args.IsTable(1) || !game::job::IsAngelicBursterJob(
                              user.character_data().character_stat().job)) {
    return args.Return(false);
  }
  game::character::DressUpInfo info = user.character_data().ex().dress_up_info;
  info.face = args.OptTableInt(1, "face").value_or(info.face);
  info.hair = args.OptTableInt(1, "hair").value_or(info.hair);
  info.clothe = args.OptTableInt(1, "clothe").value_or(info.clothe);
  const int32_t skin = args.OptTableInt(1, "skin").value_or(info.skin);
  info.mix_base_hair_color =
      args.OptTableInt(1, "mixBase").value_or(info.mix_base_hair_color);
  info.mix_add_hair_color =
      args.OptTableInt(1, "mixAdd").value_or(info.mix_add_hair_color);
  info.mix_hair_base_prob =
      args.OptTableInt(1, "mixProb").value_or(info.mix_hair_base_prob);
  if (info.face < 0 || info.hair < 0 || info.clothe < 0 || skin < 0 ||
      skin > kMaxDressUpSkin || info.mix_base_hair_color < 0 ||
      info.mix_base_hair_color > kMaxDressUpMixColor ||
      info.mix_add_hair_color < 0 ||
      info.mix_add_hair_color > kMaxDressUpMixColor ||
      info.mix_hair_base_prob < 0 ||
      info.mix_hair_base_prob > util::kPercent32) {
    return args.Return(false);
  }
  info.skin = static_cast<uint8_t>(skin);
  user.look().SetDressUpInfo(info);
  return args.Return(true);
}

namespace {

template <typename Push>
int PushCashItems(lua_State* state, const user::User& user, const Push& push) {
  lua_createtable(state, 0, 0);
  int index = 1;
  for (const InventoryType type :
       {InventoryType::kEquip, InventoryType::kConsume, InventoryType::kInstall,
        InventoryType::kEtc, InventoryType::kCash}) {
    const int32_t end = user.character_data().inventory(type).slot_count();
    for (int32_t position = 1; position <= end; ++position) {
      if (const InventoryItem* slot =
              user.inventory().FindBaggedCashItem(type, position)) {
        push(*slot, type);
        lua_rawseti(state, -2, index++);
      }
    }
  }
  return 1;
}

}  // namespace

LONEMS_SCRIPT_METHOD(User, cashItemIds, "(self) -> {number}") {
  lua_State* state = args.state();
  return PushCashItems(state, ResolveUser(self, state),
                       [state](const InventoryItem& slot, InventoryType) {
                         lua_pushinteger(state,
                                         game::item::Base(slot.item).item_id);
                       });
}

LONEMS_SCRIPT_METHOD(User, cashItemSlots,
                     "(self) -> {{itemId: number, tab: number, position: "
                     "number, sn: string, count: number}}") {
  lua_State* state = args.state();
  return PushCashItems(
      state, ResolveUser(self, state),
      [state](const InventoryItem& slot, const InventoryType tab) {
        lua_createtable(state, 0, 5);
        lua_pushinteger(state, game::item::Base(slot.item).item_id);
        lua_setfield(state, -2, "itemId");
        lua_pushinteger(state, std::to_underlying(tab));
        lua_setfield(state, -2, "tab");
        lua_pushinteger(state, slot.position);
        lua_setfield(state, -2, "position");
        const auto sn = std::to_string(slot.sn);
        lua_pushlstring(state, sn.data(), sn.size());
        lua_setfield(state, -2, "sn");
        const auto* bundle =
            std::get_if<game::item::ItemSlotBundle>(&slot.item);
        lua_pushinteger(state, bundle != nullptr ? bundle->number : 1);
        lua_setfield(state, -2, "count");
      });
}

LONEMS_SCRIPT_METHOD(User, dropCashItem,
                     "(self, itemId: number, position: number, sn: string, "
                     "count: number) -> never") {
  static_cast<void>(ResolveUser(self, args.state()));
  return ScriptEngine::From(args.state())
      .End(args.state(), DropCashItemAction{.item_id = args.CheckInt(1),
                                            .position = args.CheckInt(2),
                                            .sn = CheckItemSn(args, 3),
                                            .count = args.CheckInt(4)});
}

LONEMS_SCRIPT_METHOD(User, rename,
                     "(self, name: string, donationCost: number) -> never") {
  static_cast<void>(ResolveUser(self, args.state()));
  const auto name = args.CheckString(1);
  return ScriptEngine::From(args.state())
      .End(args.state(),
           RenameAction{.name = game::character::IsValidCharacterName(name)
                                    ? std::string(name)
                                    : std::string{},
                        .donation_cost = args.CheckInt(2)});
}

LONEMS_SCRIPT_METHOD(User, pets,
                     "(self) -> { { sn: string, itemId: number, name: string, "
                     "level: number, tameness: number, repleteness: number, "
                     "dead: boolean, active: boolean, canEvolve: boolean } }") {
  lua_State* state = args.state();
  lua_createtable(state, 0, 0);
  int index = 1;
  const int64_t now_millis = util::NowUnixMillis();
  ResolveUser(self, state)
      .character_data()
      .inventory(InventoryType::kCash)
      .ForEachItem([&](const InventoryItem& slot) {
        const auto* pet = std::get_if<game::item::ItemSlotPet>(&slot.item);
        if (pet == nullptr || slot.position <= 0) {
          return;
        }
        lua_createtable(state, 0, 9);
        const std::string sn = std::to_string(pet->base.cash_item_sn);
        lua_pushlstring(state, sn.data(), sn.size());
        lua_setfield(state, -2, "sn");
        lua_pushnumber(state, pet->base.item_id);
        lua_setfield(state, -2, "itemId");
        lua_pushlstring(state, pet->pet_name.data(), pet->pet_name.size());
        lua_setfield(state, -2, "name");
        lua_pushnumber(state, pet->level);
        lua_setfield(state, -2, "level");
        lua_pushnumber(state, pet->tameness);
        lua_setfield(state, -2, "tameness");
        lua_pushnumber(state, pet->repleteness);
        lua_setfield(state, -2, "repleteness");
        lua_pushboolean(state, game::pet::IsDead(*pet, now_millis) ? 1 : 0);
        lua_setfield(state, -2, "dead");
        lua_pushboolean(state, pet->active_state != 0 ? 1 : 0);
        lua_setfield(state, -2, "active");
        const wz::PetTemplate* pet_template =
            wz::PetInfo::Get().GetPet(pet->base.item_id);
        lua_pushboolean(
            state, pet_template != nullptr &&
                           pet_template->evolution_count != 0 &&
                           std::cmp_greater_equal(
                               pet->level, pet_template->evol_req_pet_level)
                       ? 1
                       : 0);
        lua_setfield(state, -2, "canEvolve");
        lua_rawseti(state, -2, index++);
      });
  return 1;
}

namespace {

void PushIdList(lua_State* state, const std::span<const int32_t> ids,
                const int32_t base) {
  lua_createtable(state, static_cast<int>(ids.size()), 0);
  int index = 1;
  for (const int32_t id : ids) {
    lua_pushnumber(state, id - base);
    lua_rawseti(state, -2, index++);
  }
}

}  // namespace

LONEMS_SCRIPT_METHOD(User, android,
                     "(self) -> { item: number, template: number, gender: "
                     "number, skin: number, hair: number, face: number, name: "
                     "string, skins: {number}, hairs: {number}, faces: "
                     "{number} }?") {
  lua_State* state = args.state();
  const user::User& user = ResolveUser(self, state);
  const std::optional<game::android::ShownAndroid> shown =
      user.android().placed()
          ? game::android::FindShownAndroid(user.character_data())
          : std::nullopt;
  if (!shown || shown->item_sn != user.android().placed()->item_sn) {
    lua_pushnil(state);
    return 1;
  }
  const game::android::AndroidInfo& look = shown->equip->android;
  const wz::AndroidTemplate& android_template = *shown->android_template;
  const wz::AndroidInfo& templates = wz::AndroidInfo::Get();
  lua_createtable(state, 0, 10);
  lua_pushnumber(state, shown->equip->base.item_id);
  lua_setfield(state, -2, "item");
  lua_pushnumber(state, android_template.template_id);
  lua_setfield(state, -2, "template");
  lua_pushnumber(state, android_template.gender);
  lua_setfield(state, -2, "gender");
  lua_pushnumber(state, look.skin);
  lua_setfield(state, -2, "skin");
  lua_pushnumber(state, look.HairId());
  lua_setfield(state, -2, "hair");
  lua_pushnumber(state, look.FaceId());
  lua_setfield(state, -2, "face");
  lua_pushlstring(state, look.name.data(), look.name.size());
  lua_setfield(state, -2, "name");
  PushIdList(state, templates.skins(android_template),
             game::constants::kAndroidSkinBase);
  lua_setfield(state, -2, "skins");
  PushIdList(state, templates.hairs(android_template), 0);
  lua_setfield(state, -2, "hairs");
  PushIdList(state, templates.faces(android_template), 0);
  lua_setfield(state, -2, "faces");
  return 1;
}

LONEMS_SCRIPT_METHOD(User, setAndroidLook, "(self, id: number) -> boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .android()
                         .SetAndroidLook(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, zeroInfo,
                     "(self) -> { beta: boolean, subHp: number, subMp: "
                     "number, subMaxHp: number, subMaxMp: number }") {
  lua_State* state = args.state();
  const game::character::ZeroInfo& info =
      ResolveUser(self, state).character_data().zero_info();
  lua_createtable(state, 0, 5);
  lua_pushboolean(state, info.is_beta ? 1 : 0);
  lua_setfield(state, -2, "beta");
  lua_pushnumber(state, info.sub_hp);
  lua_setfield(state, -2, "subHp");
  lua_pushnumber(state, info.sub_mp);
  lua_setfield(state, -2, "subMp");
  lua_pushnumber(state, info.sub_max_hp);
  lua_setfield(state, -2, "subMaxHp");
  lua_pushnumber(state, info.sub_max_mp);
  lua_setfield(state, -2, "subMaxMp");
  return 1;
}

LONEMS_SCRIPT_METHOD(User, isZeroBeta, "(self) -> boolean") {
  return args.Return(
      game::skill::IsZeroBetaMain(ResolveUser(self, args.state())));
}

LONEMS_SCRIPT_METHOD(User, setZeroSubLook,
                     "(self, skin: number, hair: number, face: number) -> "
                     "boolean") {
  const int32_t skin = args.CheckInt(1);
  const int32_t hair = args.CheckInt(2);
  const int32_t face = args.CheckInt(3);
  if (!std::in_range<uint8_t>(skin)) {
    return args.Return(false);
  }
  return args.Return(game::skill::SetZeroSubLook(
      ResolveUser(self, args.state()), static_cast<uint8_t>(skin), hair, face));
}

LONEMS_SCRIPT_METHOD(User, revivePet,
                     "(self, sn: string, lifeItemId: number) -> boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .pets()
                         .RevivePet(CheckItemSn(args, 1), args.CheckInt(2)));
}

LONEMS_SCRIPT_METHOD(User, evolvePet, "(self, sn: string) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state()).pets().EvolvePet(CheckItemSn(args, 1)));
}

LONEMS_SCRIPT_METHOD(User, gainPetTameness,
                     "(self, slot: number, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state())
          .pets()
          .GainPetTameness(static_cast<uint32_t>(args.CheckInt(1)),
                           args.CheckInt(2)));
}

LONEMS_SCRIPT_METHOD(User, hasFamiliar,
                     "(self, familiarId: number) -> boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .familiars()
                         .FindFamiliarRecord(static_cast<uint32_t>(
                             args.CheckInt(1))) != nullptr);
}

LONEMS_SCRIPT_METHOD(User, familiarCount, "(self) -> number") {
  return args.Return(static_cast<int32_t>(ResolveUser(self, args.state())
                                              .character_data()
                                              .records()
                                              .familiars.size()));
}

LONEMS_SCRIPT_METHOD(User, monsterCardCount, "(self) -> number") {
  return args.Return(static_cast<int32_t>(ResolveUser(self, args.state())
                                              .character_data()
                                              .records()
                                              .monster_book_cards.size()));
}

LONEMS_SCRIPT_METHOD(User, activateMonsterBookSet,
                     "(self, setId: number) -> boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .monster_book()
                         .ActivateMonsterBookSet(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, freeSlots,
                     "(self, inventoryType: number) -> number") {
  const Inventory& inventory = ResolveUser(self, args.state())
                                   .character_data()
                                   .inventory(CheckInventoryType(args, 1));
  int32_t free = 0;
  for (int16_t position = 1;
       std::cmp_less_equal(position, inventory.slot_count()); ++position) {
    if (inventory.Find(position) == nullptr) {
      ++free;
    }
  }
  return args.Return(free);
}

LONEMS_SCRIPT_METHOD(User, skillLevel, "(self, skillId: number) -> number") {
  const int32_t skill_id = args.CheckInt(1);
  const auto skills =
      ResolveUser(self, args.state()).character_data().skill_records();
  const auto found = std::ranges::find(skills, skill_id,
                                       &game::character::SkillRecord::skill_id);
  return args.Return(found != skills.end() ? found->level : 0);
}

// Item 0 when some line would not fit, so a full bag cannot steer the roll
LONEMS_SCRIPT_METHOD(User, rollItemReward,
                     "(self, tableItemId: number, spentItemId: number?) -> "
                     "(number?, number?)") {
  const user::User& user = ResolveUser(self, args.state());
  const game::field::Field* field = user.field();
  const std::span<const wz::ItemReward> rewards =
      wz::ItemInfo::Get().GetItemRewards(args.CheckInt(1));
  const int32_t spent_item_id = args.OptInt(2, 0);
  if (field == nullptr || rewards.empty()) {
    return ScriptArgs::Return();
  }
  for (const wz::ItemReward& line : rewards) {
    const std::array deltas = {
        user::ItemDelta{.item_id = spent_item_id, .count = -1},
        user::ItemDelta{.item_id = line.item_id, .count = line.count}};
    const std::span<const user::ItemDelta> change =
        spent_item_id != 0 ? std::span<const user::ItemDelta>(deltas)
                           : std::span<const user::ItemDelta>(deltas).last(1);
    if (user.inventory().CanExchangeItems(change).has_value()) {
      return args.Return(0);
    }
  }
  const wz::ItemReward* reward =
      game::item::RollItemReward(rewards, *field->rng());
  if (reward == nullptr) {
    return ScriptArgs::Return();
  }
  static_cast<void>(args.Return(reward->item_id));
  return 1 + args.Return(reward->count);
}

LONEMS_SCRIPT_METHOD(User, questState, "(self, questId: number) -> number") {
  return args.Return(static_cast<int32_t>(std::to_underlying(
      GetQuestState(ResolveUser(self, args.state()).character_data(),
                    CheckQuestId(args, 1)))));
}

LONEMS_SCRIPT_METHOD(User, quest, "(self, questId: number) -> Quest") {
  static_cast<void>(ResolveUser(self, args.state()));
  return args.ReturnObject(Quest{.quest_id = CheckQuestId(args, 1)});
}

LONEMS_SCRIPT_METHOD(User, questEx,
                     "(self, questId: number, key: string) -> string") {
  return args.Return(
      ResolveUser(self, args.state())
          .character_data()
          .GetQuestEx(CheckQuestId(args, 1), args.CheckString(2)));
}

LONEMS_SCRIPT_METHOD(User, warp,
                     "(self, fieldId: number, portal: (number | string)?) -> "
                     "never") {
  static_cast<void>(ResolveUser(self, args.state()));
  WarpAction warp{.field_id = args.CheckInt(1), .portal = {}};
  if (args.IsString(2)) {
    warp.portal = std::string(args.CheckString(2));
  } else if (!args.IsNone(2)) {
    const int32_t portal = args.CheckInt(2);
    if (!std::in_range<uint8_t>(portal)) {
      luaL_argerror(args.state(), 3, "portal id out of range");
    }
    warp.portal = portal;
  }
  return ScriptEngine::From(args.state()).End(args.state(), std::move(warp));
}

// LP 579 to a portal of the user's own field, with no SetField
LONEMS_SCRIPT_METHOD(User, teleport, "(self, portal: string) -> boolean") {
  user::User& user = ResolveUser(self, args.state());
  const std::string_view name = args.CheckString(1);
  const game::field::Field* field = user.field();
  const wz::Portal* portal = field != nullptr
                                 ? field->field_template().GetPortalByName(name)
                                 : nullptr;
  if (portal == nullptr || user.dead() || !std::in_range<int16_t>(portal->x) ||
      !std::in_range<int16_t>(portal->y)) {
    return args.Return(false);
  }
  const auto x = static_cast<int16_t>(portal->x);
  const auto y = static_cast<int16_t>(portal->y);
  user.OnMove({.x = x,
               .y = y,
               .foothold = 0,
               .move_action = user.position().move_action});
  user.socket().SendPacket(net::packets::user::UserTeleportByCalling(
      false, net::packets::user::TeleportCallingType::kNoEcho,
      user.character_id(), x, y));
  return args.Return(true);
}

LONEMS_SCRIPT_PROPERTY(User, guildId, "number") {
  return args.Return(static_cast<int64_t>(
      ResolveUser(self, args.state()).guild().guild_membership().guild_id));
}

LONEMS_SCRIPT_PROPERTY(User, guildGrade, "number") {
  return args.Return(static_cast<int64_t>(std::to_underlying(
      ResolveUser(self, args.state()).guild().guild_membership().grade)));
}

LONEMS_SCRIPT_METHOD(User, openGuildCreate, "(self) -> ()") {
  ResolveUser(self, args.state()).guild().OpenGuildNameInput();
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, disbandGuild, "(self) -> boolean") {
  return args.Return(ResolveUser(self, args.state()).guild().DisbandGuild());
}

LONEMS_SCRIPT_METHOD(User, openGuildMark, "(self) -> ()") {
  ResolveUser(self, args.state()).guild().OpenGuildMarkInput();
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_PROPERTY(User, guildMaxMembers, "number") {
  return args.Return(static_cast<int64_t>(ResolveUser(self, args.state())
                                              .guild()
                                              .guild_membership()
                                              .max_member_num));
}

LONEMS_SCRIPT_METHOD(User, checkGuildCapacity, "(self) -> string") {
  return args.Return(world::guild::GuildRefusalName(
      ResolveUser(self, args.state()).guild().CheckGuildCapacityRaise()));
}

LONEMS_SCRIPT_METHOD(User, increaseGuildCapacity, "(self) -> string") {
  return args.Return(world::guild::GuildRefusalName(
      ResolveUser(self, args.state()).guild().IncreaseGuildCapacity()));
}

LONEMS_SCRIPT_METHOD(User, changeGuildName, "(self, name: string) -> string") {
  return args.Return(world::guild::GuildRefusalName(
      ResolveUser(self, args.state())
          .guild()
          .ChangeGuildName(args.CheckString(1))));
}

LONEMS_SCRIPT_METHOD(User, showGuildRanking, "(self) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state()).guild().ShowGuildRanking());
}

LONEMS_SCRIPT_PROPERTY(User, allianceId, "number") {
  return args.Return(static_cast<int64_t>(
      ResolveUser(self, args.state()).guild().guild_membership().alliance_id));
}

LONEMS_SCRIPT_PROPERTY(User, allianceGrade, "number") {
  return args.Return(
      static_cast<int64_t>(std::to_underlying(ResolveUser(self, args.state())
                                                  .guild()
                                                  .guild_membership()
                                                  .alliance_grade)));
}

LONEMS_SCRIPT_PROPERTY(User, allianceName, "string") {
  return args.Return(std::string_view(ResolveUser(self, args.state())
                                          .guild()
                                          .guild_membership()
                                          .alliance_name));
}

LONEMS_SCRIPT_PROPERTY(User, allianceMaxGuilds, "number") {
  return args.Return(static_cast<int64_t>(ResolveUser(self, args.state())
                                              .guild()
                                              .guild_membership()
                                              .alliance_max_member_num));
}

LONEMS_SCRIPT_METHOD(User, checkAllianceCreate, "(self) -> string") {
  return args.Return(world::alliance::AllianceRefusalName(
      ResolveUser(self, args.state()).guild().CheckAllianceCreate(nullptr)));
}

LONEMS_SCRIPT_METHOD(User, createAlliance, "(self, name: string) -> string") {
  return args.Return(world::alliance::AllianceRefusalName(
      ResolveUser(self, args.state())
          .guild()
          .CreateAlliance(args.CheckString(1))));
}

LONEMS_SCRIPT_METHOD(User, checkAllianceCapacity, "(self) -> string") {
  return args.Return(world::alliance::AllianceRefusalName(
      ResolveUser(self, args.state()).guild().CheckAllianceCapacityRaise()));
}

LONEMS_SCRIPT_METHOD(User, increaseAllianceCapacity, "(self) -> string") {
  return args.Return(world::alliance::AllianceRefusalName(
      ResolveUser(self, args.state()).guild().IncreaseAllianceCapacity()));
}

LONEMS_SCRIPT_METHOD(User, changeAllianceName,
                     "(self, name: string) -> string") {
  return args.Return(world::alliance::AllianceRefusalName(
      ResolveUser(self, args.state())
          .guild()
          .ChangeAllianceName(args.CheckString(1))));
}

LONEMS_SCRIPT_METHOD(User, setAllianceNotice,
                     "(self, notice: string) -> string") {
  return args.Return(world::alliance::AllianceRefusalName(
      ResolveUser(self, args.state())
          .guild()
          .SetAllianceNotice(args.CheckString(1))));
}

LONEMS_SCRIPT_METHOD(User, disbandAlliance, "(self) -> string") {
  return args.Return(world::alliance::AllianceRefusalName(
      ResolveUser(self, args.state()).guild().DisbandAlliance()));
}

LONEMS_SCRIPT_METHOD(User, openNpc, "(self, templateId: number) -> never") {
  static_cast<void>(ResolveUser(self, args.state()));
  return ScriptEngine::From(args.state())
      .End(args.state(), NpcTalkAction{.npc_template_id = args.CheckInt(1)});
}

namespace {

// One script exchange moves at most this many item ids
constexpr size_t kMaxExchangeItems = game::inventory::kMaxPlanRequests;

int32_t CheckItemCount(const ScriptArgs& args, const int index) {
  const int32_t count = args.OptInt(index, 1);
  if (count <= 0) {
    luaL_argerror(args.state(), args.stack_index(index), "count must be > 0");
  }
  return count;
}

using ItemDeltas = std::array<user::ItemDelta, kMaxExchangeItems>;

std::span<const user::ItemDelta> CheckItemDeltas(const ScriptArgs& args,
                                                 const int index,
                                                 ItemDeltas& items) {
  lua_State* state = args.state();
  const int table = args.stack_index(index);
  luaL_checktype(state, table, LUA_TTABLE);
  size_t count = 0;
  lua_pushnil(state);
  while (lua_next(state, table) != 0) {
    int is_key = 0;
    int is_value = 0;
    const int key = lua_tointegerx(state, -2, &is_key);
    const int value = lua_tointegerx(state, -1, &is_value);
    lua_pop(state, 1);
    if (is_key == 0 || is_value == 0 || count == items.size()) {
      lua_pop(state, 1);
      luaL_argerror(state, table, "expected at most 32 [itemId] = count pairs");
    }
    items[count++] = {.item_id = key, .count = value};
  }
  return std::span(items).first(count);
}

}  // namespace

LONEMS_SCRIPT_METHOD(User, gainItem,
                     "(self, itemId: number, count: number?) -> boolean") {
  const user::ItemDelta item{.item_id = args.CheckInt(1),
                             .count = CheckItemCount(args, 2)};
  user::User& user = ResolveUser(self, args.state());
  if (game::evolving::IsCoreItem(item.item_id)) {
    return args.Return(user.evolving().GainCore(item.item_id, item.count));
  }
  return args.Return(
      !user.inventory().ExchangeItems(std::span(&item, 1), 0, true));
}

LONEMS_SCRIPT_METHOD(User, setBitsCase, "(self, itemId: number) -> boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .inventory()
                         .SetBitsCase(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainCore,
                     "(self, itemId: number, count: number?) -> boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .evolving()
                         .GainCore(args.CheckInt(1), CheckItemCount(args, 2)));
}

LONEMS_SCRIPT_METHOD(
    User, giveRewardBox,
    "(self, itemId: number, count: number, claimDays: number?) -> boolean") {
  const int32_t item_id = args.CheckInt(1);
  const int32_t count = args.CheckInt(2);
  const int32_t days = args.OptInt(3, 0);
  const int64_t now = util::NowUnixMillis();
  constexpr int64_t kLastFileTimeMillis =
      util::FileTimeToUnixMillis(std::numeric_limits<int64_t>::max());
  if (days < 0 || days > (kLastFileTimeMillis - now) / util::kMillisPerDay) {
    return args.Return(false);
  }
  const game::reward_box::RewardBoxGrant grant{
      .date_end = days == 0 ? 0 : now + days * util::kMillisPerDay,
      .title = "Quest reward",
      .description = std::string(wz::StringInfo::Get().GetItemName(item_id))};
  return args.Return(!ResolveUser(self, args.state())
                          .inventory()
                          .GiveRewardBox(game::reward_box::MakeGameItemReward(
                              item_id, count, grant, now)));
}

LONEMS_SCRIPT_METHOD(User, coreCount, "(self, itemId: number) -> number") {
  return args.Return(
      ResolveUser(self, args.state()).evolving().CoreCount(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, hasCircuitCore,
                     "(self, itemId: number) -> boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .evolving()
                         .HasCircuitCore(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainRandomEquip,
                     "(self, kind: string, levelSpan: number?) -> boolean") {
  user::User& user = ResolveUser(self, args.state());
  const std::optional<game::item::RandomEquipKind> kind =
      game::item::ParseRandomEquipKind(args.CheckString(1));
  const int32_t span =
      std::clamp(args.OptInt(2, game::item::kDefaultRandomEquipLevelSpan), 0,
                 int32_t{game::character::kMaxLevel});
  const game::field::Field* field = user.field();
  util::Rng* rng = field != nullptr ? field->rng() : nullptr;
  if (!kind || rng == nullptr) {
    return args.Return(false);
  }
  const CharacterStat& stat = user.character_data().character_stat();
  const std::optional<int32_t> item_id = game::item::PickRandomEquip(
      *kind, stat.level - span, stat.level, stat.job,
      static_cast<game::character::Gender>(stat.gender), *rng);
  if (!item_id) {
    return args.Return(false);
  }
  const user::ItemDelta item{.item_id = *item_id, .count = 1};
  return args.Return(!user.inventory()
                          .ExchangeItems(std::span(&item, 1), 0, true)
                          .has_value());
}

LONEMS_SCRIPT_METHOD(User, removeItem,
                     "(self, itemId: number, count: number?) -> boolean") {
  const user::ItemDelta item{.item_id = args.CheckInt(1),
                             .count = -CheckItemCount(args, 2)};
  return args.Return(!ResolveUser(self, args.state())
                          .inventory()
                          .ExchangeItems(std::span(&item, 1), 0, true)
                          .has_value());
}

LONEMS_SCRIPT_METHOD(User, canHold,
                     "(self, itemId: number, count: number?) -> boolean") {
  const user::ItemDelta item{.item_id = args.CheckInt(1),
                             .count = CheckItemCount(args, 2)};
  const user::User& user = ResolveUser(self, args.state());
  if (game::evolving::IsCoreItem(item.item_id)) {
    return args.Return(user.evolving().CanGainCore(item.item_id, item.count));
  }
  return args.Return(!user.inventory().CanExchangeItems(std::span(&item, 1)));
}

LONEMS_SCRIPT_METHOD(
    User, incInventorySlots,
    "(self, inventoryType: number, count: number) -> boolean") {
  const int32_t type = args.CheckInt(1);
  const int32_t count = args.CheckInt(2);
  if (std::cmp_less(
          type, std::to_underlying(game::inventory::InventoryType::kEquip)) ||
      std::cmp_greater(
          type, std::to_underlying(game::inventory::InventoryType::kEtc))) {
    luaL_argerror(args.state(), args.stack_index(1),
                  "expected an inventory type from 1 to 4");
  }
  return args.Return(
      ResolveUser(self, args.state())
          .inventory()
          .IncInventorySlotCount(
              static_cast<game::inventory::InventoryType>(type), count));
}

LONEMS_SCRIPT_METHOD(
    User, exchange,
    "(self, items: { [number]: number }, meso: number?, "
    "periodDays: number?, points: { maplePoint: number?, votePoint: number?, "
    "donationPoint: number?, nxCredit: number? }?, periodMinutes: number?) -> "
    "boolean") {
  ItemDeltas items{};
  const std::span<const user::ItemDelta> deltas =
      CheckItemDeltas(args, 1, items);
  const int64_t meso = args.IsNone(2) ? 0 : args.CheckInt64(2);
  const int32_t days = args.OptInt(3, 0);
  if (!args.IsNone(4) && !args.IsTable(4)) {
    luaL_argerror(args.state(), args.stack_index(4), "expected a points table");
  }
  const user::ExchangePoints points{
      .maple_point = args.OptTableInt(4, "maplePoint").value_or(0),
      .vote_point = args.OptTableInt(4, "votePoint").value_or(0),
      .donation_point = args.OptTableInt(4, "donationPoint").value_or(0),
      .nx_credit = args.OptTableInt(4, "nxCredit").value_or(0)};
  const int32_t minutes = args.OptInt(5, 0);
  const int64_t now = util::NowUnixMillis();
  constexpr int64_t kLastItemExpiry =
      util::FileTimeToUnixMillis(std::numeric_limits<int64_t>::max());
  if (days < 0 || days > (kLastItemExpiry - now) / util::kMillisPerDay) {
    luaL_argerror(args.state(), args.stack_index(3),
                  "periodDays is out of range");
  }
  const int64_t day_expire = now + days * util::kMillisPerDay;
  if (minutes < 0 ||
      minutes > (kLastItemExpiry - day_expire) / util::kMillisPerMinute) {
    luaL_argerror(args.state(), args.stack_index(5),
                  "periodMinutes is out of range");
  }
  if (days > 0 || minutes > 0) {
    const int64_t date_expire = day_expire + minutes * util::kMillisPerMinute;
    for (user::ItemDelta& item : std::span(items).first(deltas.size())) {
      if (item.count > 0) {
        item.date_expire = date_expire;
      }
    }
  }
  return args.Return(!ResolveUser(self, args.state())
                          .inventory()
                          .ExchangeItems(deltas, meso, true, points)
                          .has_value());
}

LONEMS_SCRIPT_METHOD(
    User, exchangeAt,
    "(self, tab: number, position: number, sn: string, "
    "items: { [number]: number }, keep: boolean?) -> boolean") {
  const int32_t tab = args.CheckInt(1);
  const int32_t position = args.CheckInt(2);
  const std::string_view sn_text = args.CheckString(3);
  ItemDeltas items{};
  const std::span<const user::ItemDelta> deltas =
      CheckItemDeltas(args, 4, items);
  const bool keep = args.OptBool(5, false);
  const std::optional<int64_t> sn =
      sn_text.size() > std::numeric_limits<int64_t>::digits10 + 1U
          ? std::nullopt
          : util::ParseInt64(sn_text);
  if (std::cmp_less(
          tab, std::to_underlying(game::inventory::InventoryType::kEquip)) ||
      std::cmp_greater(
          tab, std::to_underlying(game::inventory::InventoryType::kCash)) ||
      !std::in_range<int16_t>(position) || !sn.has_value()) {
    return args.Return(false);
  }
  const user::ItemSlotTake take{
      .tab = static_cast<game::inventory::InventoryType>(tab),
      .position = static_cast<int16_t>(position),
      .sn = *sn,
      .keep = keep};
  return args.Return(!ResolveUser(self, args.state())
                          .inventory()
                          .ExchangeItems(take, deltas, true)
                          .has_value());
}

LONEMS_SCRIPT_METHOD(User, canExchange,
                     "(self, items: { [number]: number }) -> boolean") {
  ItemDeltas items{};
  const std::span<const user::ItemDelta> deltas =
      CheckItemDeltas(args, 1, items);
  return args.Return(!ResolveUser(self, args.state())
                          .inventory()
                          .CanExchangeItems(deltas)
                          .has_value());
}

namespace {

bool ReadExpectedSellSlots(
    lua_State* state, const int table_index,
    std::vector<game::shop::ExpectedSellSlot>& expected) {
  if (!lua_istable(state, table_index)) {
    return false;
  }
  const int length = lua_objlen(state, table_index);
  if (length <= 0 ||
      std::cmp_greater(length, game::constants::kInventoryMaxSlotCount)) {
    return false;
  }
  expected.reserve(static_cast<size_t>(length));
  for (int index = 1; index <= length; ++index) {
    lua_rawgeti(state, table_index, index);
    if (!lua_istable(state, -1)) {
      lua_pop(state, 1);
      return false;
    }
    lua_getfield(state, -1, "position");
    const bool has_position = lua_isnumber(state, -1) != 0;
    const int32_t position = has_position ? lua_tointeger(state, -1) : 0;
    lua_pop(state, 1);

    lua_getfield(state, -1, "count");
    const bool has_count = lua_isnumber(state, -1) != 0;
    const int32_t count = has_count ? lua_tointeger(state, -1) : 0;
    lua_pop(state, 1);

    lua_getfield(state, -1, "sn");
    std::optional<int64_t> sn;
    if (lua_isstring(state, -1) != 0) {
      size_t sn_length = 0;
      const char* sn_data = lua_tolstring(state, -1, &sn_length);
      if (sn_data != nullptr &&
          sn_length <= std::numeric_limits<int64_t>::digits10 + 1U) {
        sn = util::ParseInt64(std::string_view(sn_data, sn_length));
      }
    }
    lua_pop(state, 2);
    if (!has_position || !has_count || !std::in_range<int16_t>(position) ||
        count <= 0 || !sn.has_value()) {
      return false;
    }
    expected.push_back({.position = static_cast<int16_t>(position),
                        .sn = *sn,
                        .count = count});
  }
  return true;
}

std::string_view BulkSellRefusalMessage(const game::shop::ShopRefusal& error) {
  if (error.code == game::shop::ShopResultCode::kSellOverflow) {
    return "You cannot hold that many mesos.";
  }
  if (error.code == game::shop::ShopResultCode::kSellLimitPriceAtOnetime) {
    return "One or more items exceed the meso limit per sale.";
  }
  if (error.reason == "busy") {
    return "You cannot sell items right now.";
  }
  if (error.reason == "inventory changed") {
    return "Your inventory changed. Please try again.";
  }
  return "Those items could not be sold.";
}

}  // namespace

LONEMS_SCRIPT_METHOD(User, sellableItems,
                     "(self, tab: number) -> {{position: number, itemId: "
                     "number, sn: string, count: number, price: number}}") {
  lua_State* state = args.state();
  const int32_t tab_value = args.CheckInt(1);
  lua_createtable(state, 0, 0);
  if (std::cmp_less(tab_value, std::to_underlying(InventoryType::kEquip)) ||
      std::cmp_greater(tab_value, std::to_underlying(InventoryType::kEtc))) {
    return 1;
  }
  const std::vector<game::shop::SellableItem> items =
      ResolveUser(self, state)
          .shop()
          .ListSellableItems(static_cast<InventoryType>(tab_value));
  int index = 0;
  for (const game::shop::SellableItem& item : items) {
    lua_createtable(state, 0, 5);
    lua_pushinteger(state, item.position);
    lua_setfield(state, -2, "position");
    lua_pushinteger(state, item.item_id);
    lua_setfield(state, -2, "itemId");
    const std::string sn = std::to_string(item.sn);
    lua_pushlstring(state, sn.data(), sn.size());
    lua_setfield(state, -2, "sn");
    lua_pushinteger(state, item.count);
    lua_setfield(state, -2, "count");
    lua_pushnumber(state, static_cast<double>(item.price));
    lua_setfield(state, -2, "price");
    lua_rawseti(state, -2, ++index);
  }
  return 1;
}

LONEMS_SCRIPT_METHOD(
    User, sellItemRange,
    "(self, tab: number, startPosition: number, endPosition: number, "
    "expected: {{position: number, sn: string, count: number}}) -> "
    "({count: number, meso: number}?, string)") {
  lua_State* state = args.state();
  const auto refuse = [state](const std::string_view message) {
    lua_pushnil(state);
    lua_pushlstring(state, message.data(), message.size());
    return 2;
  };
  const int32_t tab_value = args.CheckInt(1);
  const int32_t start_position = args.CheckInt(2);
  const int32_t end_position = args.CheckInt(3);
  if (std::cmp_less(tab_value, std::to_underlying(InventoryType::kEquip)) ||
      std::cmp_greater(tab_value, std::to_underlying(InventoryType::kEtc)) ||
      !std::in_range<int16_t>(start_position) ||
      !std::in_range<int16_t>(end_position)) {
    return refuse("Those items could not be sold.");
  }
  std::vector<game::shop::ExpectedSellSlot> expected;
  if (!ReadExpectedSellSlots(state, args.stack_index(4), expected)) {
    return refuse("Those items could not be sold.");
  }
  const auto result =
      ResolveUser(self, state)
          .shop()
          .SellItemRange(
              {.tab = static_cast<InventoryType>(tab_value),
               .start_position = static_cast<int16_t>(start_position),
               .end_position = static_cast<int16_t>(end_position),
               .expected = expected});
  if (!result) {
    return refuse(BulkSellRefusalMessage(result.error()));
  }
  lua_createtable(state, 0, 2);
  lua_pushinteger(state, result->sold_count);
  lua_setfield(state, -2, "count");
  lua_pushnumber(state, static_cast<double>(result->money));
  lua_setfield(state, -2, "meso");
  lua_pushliteral(state, "");
  return 2;
}

namespace {

using BoxCandidates = std::array<const game::reward::BoxRewardEntry*,
                                 game::constants::kMaxBoxEntries>;

std::optional<std::span<const game::reward::BoxRewardEntry* const>>
CollectBoxCandidates(const user::User& user, const game::reward::BoxReward& box,
                     BoxCandidates& candidates) {
  const int32_t job = user.character_data().character_stat().job;
  size_t count = 0;
  for (const game::reward::BoxRewardEntry& entry : box.entries) {
    if (count == candidates.size() ||
        !game::reward::BoxEntryAllowsJob(entry, job)) {
      continue;
    }
    const std::array deltas = {
        user::ItemDelta{.item_id = box.box_item_id, .count = -1},
        user::ItemDelta{.item_id = entry.item_id, .count = entry.max}};
    const std::optional<game::inventory::InventoryError> error =
        user.inventory().CanExchangeItems(deltas);
    if (error == game::inventory::InventoryError::kOnlyItem) {
      continue;
    }
    if (error.has_value()) {
      util::LogDebug(
          "[Script] Character {} cannot open box {}: item {} x{} refused "
          "with error {}",
          user.character_id(), box.box_item_id, entry.item_id, entry.max,
          std::to_underlying(*error));
      return std::nullopt;
    }
    candidates[count++] = &entry;
  }
  return std::span<const game::reward::BoxRewardEntry* const>(candidates)
      .first(count);
}

int64_t BoxEntryExpiry(const game::reward::BoxRewardEntry& entry) {
  if (entry.period_minutes == 0) {
    return 0;
  }
  return util::NowUnixMillis() +
         (int64_t{entry.period_minutes} * util::kMillisPerMinute);
}

}  // namespace

LONEMS_SCRIPT_METHOD(User, openBoxItem,
                     "(self, boxItemId: number) -> boolean") {
  const int32_t box_item_id = args.CheckInt(1);
  user::User& user = ResolveUser(self, args.state());
  game::field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr) {
    return args.Return(false);
  }
  const std::shared_ptr<const game::reward::RewardInfo> rewards =
      field->manager().rewards();
  const game::reward::BoxReward* box =
      rewards != nullptr ? rewards->GetBox(box_item_id) : nullptr;
  if (box == nullptr) {
    util::LogWarn(
        "[Script] Character {} opened item {}, which has no box "
        "table",
        user.character_id(), box_item_id);
    return args.Return(false);
  }
  BoxCandidates storage{};
  const std::optional<std::span<const game::reward::BoxRewardEntry* const>>
      candidates = CollectBoxCandidates(user, *box, storage);
  if (!candidates.has_value()) {
    return args.Return(false);
  }
  util::Rng& rng = *field->rng();
  const game::reward::BoxRewardEntry* rolled =
      game::reward::RollBoxEntry(*candidates, rng);
  if (rolled == nullptr) {
    util::LogDebug("[Script] Character {} has no entry of box {} to roll",
                   user.character_id(), box_item_id);
    return args.Return(false);
  }
  const std::array deltas = {
      user::ItemDelta{.item_id = box_item_id, .count = -1},
      user::ItemDelta{.item_id = rolled->item_id,
                      .count = rng.NextInt(rolled->min, rolled->max),
                      .date_expire = BoxEntryExpiry(*rolled)}};
  if (const std::optional<game::inventory::InventoryError> error =
          user.inventory().ExchangeItems(deltas, 0, true)) {
    util::LogDebug(
        "[Script] Character {} box {} exchange for item {} failed with "
        "error {}",
        user.character_id(), box_item_id, rolled->item_id,
        std::to_underlying(*error));
    return args.Return(false);
  }
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(User, setNewEquipPotential,
                     "(self, itemId: number, grade: number) -> boolean") {
  const int32_t item_id = args.CheckInt(1);
  const int32_t grade = args.CheckInt(2);
  user::User& user = ResolveUser(self, args.state());
  if (std::cmp_less(grade,
                    std::to_underlying(game::item::PotentialGrade::kRare)) ||
      std::cmp_greater(
          grade, std::to_underlying(game::item::PotentialGrade::kLegendary))) {
    return args.Return(false);
  }
  const InventoryItem* newest = nullptr;
  user.character_data()
      .inventory(InventoryType::kEquip)
      .ForEachItem([&](const InventoryItem& slot) {
        const auto* equip = std::get_if<game::item::ItemSlotEquip>(&slot.item);
        if (slot.position > 0 && equip != nullptr &&
            equip->base.item_id == item_id && equip->option.grade == 0 &&
            (newest == nullptr || slot.sn > newest->sn)) {
          newest = &slot;
        }
      });
  if (newest == nullptr) {
    return args.Return(false);
  }
  game::item::ItemSlotEquip updated =
      std::get<game::item::ItemSlotEquip>(newest->item);
  game::item::SetHiddenPotential(
      updated, static_cast<game::item::PotentialGrade>(grade), false);
  return args.Return(user.inventory().ReplaceEquip(newest->position, updated));
}

namespace {

// ForcedStat::Decode 0xD09310: STR to EVA are u16, the speeds a u8
constexpr int32_t kMaxForcedShortStat = std::numeric_limits<int16_t>::max();
constexpr int32_t kMaxForcedByteStat = std::numeric_limits<uint8_t>::max();

int32_t ForcedStatField(const ScriptArgs& args, const char* field,
                        const int32_t max_value) {
  const int32_t value = args.OptTableInt(1, field).value_or(0);
  if (value < 0 || value > max_value) {
    luaL_argerror(args.state(), args.stack_index(1),
                  "a forced stat is out of range");
  }
  return value;
}

int32_t CheckNonNegative(const ScriptArgs& args, const int index,
                         const char* what) {
  const int32_t value = args.CheckInt(index);
  if (value < 0) {
    luaL_argerror(args.state(), args.stack_index(index), what);
  }
  return value;
}

}  // namespace

LONEMS_SCRIPT_METHOD(
    User, setForcedStat,
    "(self, stats: { str: number?, dex: number?, int: number?, luk: number?, "
    "pad: number?, pdd: number?, mad: number?, mdd: number?, acc: number?, "
    "eva: number?, speed: number?, jump: number?, speedMax: number? }) -> ()") {
  if (!args.IsTable(1)) {
    luaL_argerror(args.state(), args.stack_index(1), "stats is not a table");
  }
  const game::stat::ForcedStat stat{
      .str = ForcedStatField(args, "str", kMaxForcedShortStat),
      .dex = ForcedStatField(args, "dex", kMaxForcedShortStat),
      .int_ = ForcedStatField(args, "int", kMaxForcedShortStat),
      .luk = ForcedStatField(args, "luk", kMaxForcedShortStat),
      .pad = ForcedStatField(args, "pad", kMaxForcedShortStat),
      .pdd = ForcedStatField(args, "pdd", kMaxForcedShortStat),
      .mad = ForcedStatField(args, "mad", kMaxForcedShortStat),
      .mdd = ForcedStatField(args, "mdd", kMaxForcedShortStat),
      .acc = ForcedStatField(args, "acc", kMaxForcedShortStat),
      .eva = ForcedStatField(args, "eva", kMaxForcedShortStat),
      .speed = ForcedStatField(args, "speed", kMaxForcedByteStat),
      .jump = ForcedStatField(args, "jump", kMaxForcedByteStat),
      .speed_max = ForcedStatField(args, "speedMax", kMaxForcedByteStat)};
  ResolveUser(self, args.state()).stat().SetForcedStat(stat);
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, resetForcedStat, "(self) -> ()") {
  ResolveUser(self, args.state()).stat().ResetForcedStat();
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, hireTutor, "(self, on: boolean) -> ()") {
  ResolveUser(self, args.state())
      .conversation()
      .HireTutor(args.OptBool(1, true));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, tutorHint,
                     "(self, index: number, durationMs: number) -> ()") {
  const int32_t hint = CheckNonNegative(args, 1, "index below 0");
  const int32_t duration_ms = CheckNonNegative(args, 2, "durationMs below 0");
  ResolveUser(self, args.state()).conversation().TutorHint(hint, duration_ms);
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(
    User, tutorSay,
    "(self, text: string, width: number, durationMs: number) -> ()") {
  const std::string_view text = args.CheckString(1);
  const int32_t width = CheckNonNegative(args, 2, "width below 0");
  const int32_t duration_ms = CheckNonNegative(args, 3, "durationMs below 0");
  ResolveUser(self, args.state())
      .conversation()
      .TutorSay(text, width, duration_ms);
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, wp, "(self) -> number") {
  return args.Return(Stat(self, args).wp);
}

LONEMS_SCRIPT_METHOD(User, gainWp, "(self, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state()).stat().IncWp(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, zeroWeaponTier, "(self) -> number") {
  return args.Return(
      ResolveUser(self, args.state()).item_upgrade().GetZeroWeaponTier());
}

LONEMS_SCRIPT_METHOD(User, nextZeroWeaponLevel, "(self) -> number") {
  const int32_t tier =
      ResolveUser(self, args.state()).item_upgrade().GetZeroWeaponTier();
  return args.Return(game::item::GetNextZeroWeaponLevel(tier).value_or(0));
}

LONEMS_SCRIPT_METHOD(User, upgradeZeroWeapon,
                     "(self, keepUpgrades: boolean) -> boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .item_upgrade()
                         .UpgradeZeroWeapon(args.OptBool(1, true)));
}

// LP 425 again for the user's town, the Dungeon Entrance NPC 2400023
LONEMS_SCRIPT_METHOD(User, openMirrorDungeonList, "(self) -> ()") {
  user::User& user = ResolveUser(self, args.state());
  if (const game::field::Field* field = user.field()) {
    game::field::SendMirrorDungeonList(user, field->field_id());
  }
  return ScriptArgs::Return();
}

// The field a nextDungeon (+n) or beforeDungeon (-n) portal leads to, or 0
LONEMS_SCRIPT_METHOD(User, mirrorDungeonStage,
                     "(self, offset: number) -> number") {
  return args.Return(game::field::MirrorDungeonStageField(
                         ResolveUser(self, args.state()), args.CheckInt(1))
                         .value_or(0));
}

// The run's boss, once per boss stage. False outside one or when it came
LONEMS_SCRIPT_METHOD(User, spawnMirrorDungeonBoss, "(self) -> boolean") {
  return args.Return(
      game::field::SpawnMirrorDungeonBoss(ResolveUser(self, args.state())));
}

LONEMS_SCRIPT_PROPERTY(User, dojangMode, "string?") {
  const auto mode = game::field::GetDojangMode(ResolveUser(self, args.state()));
  if (mode) {
    return args.Return(game::field::DojangModeName(*mode));
  }
  lua_pushnil(args.state());
  return 1;
}

LONEMS_SCRIPT_METHOD(User, dojangEntriesLeft,
                     "(self, mode: string) -> number") {
  const auto mode = game::field::ParseDojangMode(args.CheckString(1));
  const user::User& user = ResolveUser(self, args.state());
  return args.Return(mode ? game::field::DojangEntriesLeft(user, *mode) : 0);
}

LONEMS_SCRIPT_METHOD(User, enterDojang, "(self, mode: string) -> string?") {
  const auto mode = game::field::ParseDojangMode(args.CheckString(1));
  if (!mode) {
    return args.Return(std::string_view("Choose Normal, Hard or Ranked."));
  }
  if (const auto refusal = game::field::CheckDojangEntry(
          ResolveUser(self, args.state()), *mode)) {
    return args.Return(*refusal);
  }
  return ScriptEngine::From(args.state())
      .End(args.state(), EnterDojangAction{*mode});
}

LONEMS_SCRIPT_METHOD(User, leaveDojang, "(self) -> ()") {
  if (!game::field::GetDojangMode(ResolveUser(self, args.state()))) {
    return ScriptArgs::Return();
  }
  return ScriptEngine::From(args.state())
      .End(args.state(), LeaveDojangAction{});
}

LONEMS_SCRIPT_METHOD(User, dojangUp, "(self) -> boolean") {
  return args.Return(game::field::DojangUp(ResolveUser(self, args.state())));
}

LONEMS_SCRIPT_METHOD(User, dojangNextFloor, "(self) -> boolean") {
  if (!game::field::CanAdvanceDojang(ResolveUser(self, args.state()))) {
    return args.Return(false);
  }
  return ScriptEngine::From(args.state())
      .End(args.state(), DojangNextFloorAction{});
}

LONEMS_SCRIPT_METHOD(User, showDojangRanking, "(self) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state()).guild().ShowDojangRanking());
}

LONEMS_SCRIPT_METHOD(User, setSessionValue,
                     "(self, key: string, value: string) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state())
          .SetSessionValue(args.CheckString(1), args.CheckString(2)));
}

LONEMS_SCRIPT_METHOD(
    User, albaState,
    "(self) -> { phase: \"idle\" | \"working\" | \"completed\", activity: "
    "number, hours: number, special: boolean, items: { { id: number, count: "
    "number } } }") {
  lua_State* state = args.state();
  const user::User& user = ResolveUser(self, state);
  const game::alba::AlbaState& alba =
      user.character_data().character_stat().alba;
  const game::alba::AlbaPhase phase = game::alba::GetAlbaPhase(alba);
  const std::string_view phase_name = game::alba::AlbaPhaseName(phase);
  lua_createtable(state, 0, 5);
  lua_pushlstring(state, phase_name.data(), phase_name.size());
  lua_setfield(state, -2, "phase");
  lua_pushinteger(state, alba.activity_id);
  lua_setfield(state, -2, "activity");
  lua_pushinteger(state, alba.duration);
  lua_setfield(state, -2, "hours");
  lua_pushboolean(state, alba.special_reward ? 1 : 0);
  lua_setfield(state, -2, "special");
  const user::WorldNotifier* notifier = user.world_notifier();
  const game::alba::AlbaRewardTable* table =
      notifier != nullptr ? notifier->FindAlbaRewardTable() : nullptr;
  const game::alba::AlbaRewardRoll roll =
      phase == game::alba::AlbaPhase::kCompleted && table != nullptr
          ? game::alba::PreviewAlbaReward(user, *table)
          : game::alba::AlbaRewardRoll{};
  lua_createtable(state, static_cast<int>(roll.size), 0);
  int index = 1;
  for (const game::alba::AlbaRewardItem& item : roll.view()) {
    lua_createtable(state, 0, 2);
    lua_pushinteger(state, item.item_id);
    lua_setfield(state, -2, "id");
    lua_pushinteger(state, item.count);
    lua_setfield(state, -2, "count");
    lua_rawseti(state, -2, index++);
  }
  lua_setfield(state, -2, "items");
  return 1;
}

LONEMS_SCRIPT_METHOD(User, claimAlbaReward,
                     "(self) -> \"claimed\" | \"none\" | \"full\"") {
  user::User& user = ResolveUser(self, args.state());
  const user::WorldNotifier* notifier = user.world_notifier();
  const game::alba::AlbaRewardTable* table =
      notifier != nullptr ? notifier->FindAlbaRewardTable() : nullptr;
  if (table == nullptr) {
    return args.Return(
        game::alba::AlbaClaimResultName(game::alba::AlbaClaimResult::kNone));
  }
  return args.Return(game::alba::AlbaClaimResultName(
      game::alba::ClaimAlbaReward(user, *table)));
}

}  // namespace lonems::script
