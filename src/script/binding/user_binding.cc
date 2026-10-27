#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/level.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "script/binding/binding.h"
#include "script/binding/field.h"
#include "script/binding/item.h"
#include "script/binding/quest.h"
#include "script/binding/user.h"
#include "script/conversation.h"
#include "script/script_engine.h"
#include "user/user.h"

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

int32_t CountItem(const CharacterData& character, const int32_t item_id) {
  const std::optional<InventoryType> type = ItemInventoryType(item_id);
  if (!type) {
    return 0;
  }
  int32_t count = 0;
  character.inventory(*type).ForEachItem([&](const InventoryItem& slot) {
    if (slot.position <= 0 || game::item::Base(slot.item).item_id != item_id) {
      return;
    }
    const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&slot.item);
    count += bundle != nullptr ? bundle->number : 1;
  });
  return count;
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
  if (type < static_cast<int32_t>(InventoryType::kEquip) ||
      type > static_cast<int32_t>(InventoryType::kCash)) {
    luaL_argerror(args.state(), index + 1, "inventory type is 1-5");
  }
  return static_cast<InventoryType>(type);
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

LONEMS_SCRIPT_PROPERTY(User, sp, "number") {
  const CharacterStat& stat = Stat(self, args);
  return args.Return(
      game::character::GetSp(stat, game::character::GetSpBook(stat.job)));
}

LONEMS_SCRIPT_METHOD(User, gainMoney,
                     "(self, amount: number, showMessage: boolean?) -> "
                     "boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .IncMoney(args.CheckInt64(1), args.OptBool(2, true)));
}

LONEMS_SCRIPT_METHOD(User, gainExp,
                     "(self, amount: number, showMessage: boolean?) -> "
                     "boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .IncExp(args.CheckInt64(1), args.OptBool(2, true)));
}

LONEMS_SCRIPT_METHOD(User, gainFame,
                     "(self, amount: number, showMessage: boolean?) -> "
                     "boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .IncPop(args.CheckInt(1), args.OptBool(2, true)));
}

LONEMS_SCRIPT_METHOD(User, gainSp,
                     "(self, amount: number, showMessage: boolean?) -> "
                     "boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .IncSp(args.CheckInt(1), args.OptBool(2, true)));
}

LONEMS_SCRIPT_METHOD(User, gainHp, "(self, amount: number) -> ()") {
  ResolveUser(self, args.state()).IncHp(args.CheckInt(1));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, gainMp, "(self, amount: number) -> ()") {
  ResolveUser(self, args.state()).IncMp(args.CheckInt(1));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, gainMaxHp, "(self, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state()).IncMaxHp(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainMaxMp, "(self, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state()).IncMaxMp(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainAp, "(self, amount: number) -> boolean") {
  return args.Return(ResolveUser(self, args.state()).IncAp(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainStr, "(self, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state())
          .IncBasicStat(game::character::cs::kStr, args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainDex, "(self, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state())
          .IncBasicStat(game::character::cs::kDex, args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainInt, "(self, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state())
          .IncBasicStat(game::character::cs::kInt, args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, gainLuk, "(self, amount: number) -> boolean") {
  return args.Return(
      ResolveUser(self, args.state())
          .IncBasicStat(game::character::cs::kLuk, args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, setLevel, "(self, level: number) -> boolean") {
  const int32_t level = args.CheckInt(1);
  if (!std::in_range<uint8_t>(level)) {
    return args.Return(false);
  }
  return args.Return(
      ResolveUser(self, args.state()).SetLevel(static_cast<uint8_t>(level)));
}

LONEMS_SCRIPT_METHOD(User, setJob, "(self, job: number) -> boolean") {
  const int32_t job = args.CheckInt(1);
  if (!std::in_range<int16_t>(job)) {
    return args.Return(false);
  }
  return args.Return(
      ResolveUser(self, args.state()).SetJob(static_cast<int16_t>(job)));
}

LONEMS_SCRIPT_METHOD(User, setSkin, "(self, skin: number) -> boolean") {
  const int32_t skin = args.CheckInt(1);
  if (!std::in_range<uint8_t>(skin)) {
    return args.Return(false);
  }
  return args.Return(
      ResolveUser(self, args.state()).SetSkin(static_cast<uint8_t>(skin)));
}

LONEMS_SCRIPT_METHOD(User, setFace, "(self, face: number) -> boolean") {
  return args.Return(ResolveUser(self, args.state()).SetFace(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, setHair, "(self, hair: number) -> boolean") {
  return args.Return(ResolveUser(self, args.state()).SetHair(args.CheckInt(1)));
}

LONEMS_SCRIPT_PROPERTY(User, fieldId, "number") {
  return args.Return(static_cast<int64_t>(Stat(self, args).pos_map));
}

LONEMS_SCRIPT_PROPERTY(User, field, "Field") {
  return args.ReturnObject(
      Field{.field_id = static_cast<int32_t>(Stat(self, args).pos_map)});
}

LONEMS_SCRIPT_METHOD(User, itemCount, "(self, itemId: number) -> number") {
  return args.Return(CountItem(ResolveUser(self, args.state()).character_data(),
                               args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, hasItem,
                     "(self, itemId: number, count: number?) -> boolean") {
  const int32_t count = args.OptInt(2, 1);
  return args.Return(CountItem(ResolveUser(self, args.state()).character_data(),
                               args.CheckInt(1)) >= count);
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

LONEMS_SCRIPT_METHOD(User, questState, "(self, questId: number) -> number") {
  return args.Return(static_cast<int32_t>(
      GetQuestState(ResolveUser(self, args.state()).character_data(),
                    CheckQuestId(args, 1))));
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

}  // namespace lonems::script
