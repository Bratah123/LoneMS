#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

#include "game/inventory/inventory.h"
#include "game/job/job.h"
#include "game/skill/beast_tamer/beast_tamer.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/key_mapped/func_key_mapped_man.h"
#include "user/key_mapped/macro_sys_man.h"
#include "user/key_mapped/quickslot_key_mapped_man.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/item_info.h"

namespace lonems::server {

namespace {

// get_item_type: an item id / 1000000 is its inventory tab
constexpr int32_t kItemTypeDivisor = 1000000;

struct FuncKeyChange {
  uint8_t key = 0;
  user::FuncKeyMapped mapped;
};

[[nodiscard]] bool IsValidPetConsumeItem(const int32_t item_id) {
  return item_id == 0 ||
         (item_id / kItemTypeDivisor ==
              std::to_underlying(game::inventory::InventoryType::kConsume) &&
          wz::ItemInfo::Get().GetItem(item_id) != nullptr);
}

void OnFuncKeyMappedChanged(user::User& client, net::InPacket& packet) {
  const uint32_t count = packet.Decode4();
  if (count > user::kShortcutNo) {
    util::LogWarn("[Channel] character {} sent {} func key changes",
                  client.character_id(), count);
    return;
  }
  std::array<FuncKeyChange, user::kShortcutNo> changes{};
  for (uint32_t index = 0; index < count; ++index) {
    const uint32_t key = packet.Decode4();
    const uint8_t type = packet.Decode1();
    const auto id = static_cast<int32_t>(packet.Decode4());
    if (key >= user::kShortcutNo || !user::IsKnownFuncKeyType(type)) {
      util::LogWarn("[Channel] character {} sent func key {} type {}",
                    client.character_id(), key, type);
      return;
    }
    changes[index] = {
        .key = static_cast<uint8_t>(key),
        .mapped = {.type = static_cast<user::FuncKeyType>(type), .id = id}};
  }
  if (packet.failed()) {
    return;
  }
  // SaveFuncKeyMap 0x8BAE50 writes into layout[GetBeastTamerAnimalMode]
  const std::optional<size_t> layout =
      game::job::IsBeastTamerJob(client.character_data().character_stat().job)
          ? std::optional<size_t>(
                std::to_underlying(game::skill::GetBeastTamerMode(
                    client.buffs().temporary_stats())))
          : std::nullopt;
  user::FuncKeyMappedMan& man = client.mutable_key_mapped().func_key_mapped_man;
  for (uint32_t index = 0; index < count; ++index) {
    man.SetFuncKeyMapped(changes[index].key, changes[index].mapped, layout);
  }
  client.MarkDirty();
}

}  // namespace

// CFuncKeyMappedMan::SaveFuncKeyMap 0x8BAE50 and ChangePetConsume*ItemID
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFuncKeyMappedModified) {
  const auto type =
      static_cast<user::FuncKeyMappedModifiedType>(packet.Decode4());
  if (type == user::FuncKeyMappedModifiedType::kFuncKeyMapped) {
    OnFuncKeyMappedChanged(client, packet);
    return;
  }
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  if (!IsValidPetConsumeItem(item_id)) {
    util::LogWarn("[Channel] character {} set pet consume item {}",
                  client.character_id(), item_id);
    return;
  }
  if (!client.mutable_key_mapped().func_key_mapped_man.SetPetConsumeItemId(
          type, item_id)) {
    util::LogWarn("[Channel] character {} sent func key mode {}",
                  client.character_id(), std::to_underlying(type));
    return;
  }
  client.MarkDirty();
}

// CQuickslotKeyMappedMan::SaveQuickslotKeyMap 0xC13F20
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kQuickslotKeyMappedModified) {
  user::QuickslotKeyMappedMan quickslots;
  quickslots.Decode(packet);
  if (packet.failed()) {
    return;
  }
  for (const int32_t key : quickslots.quickslot_key_mapped) {
    if (key < 0 || std::cmp_greater_equal(key, user::kShortcutNo)) {
      util::LogWarn("[Channel] character {} mapped a quick slot to key {}",
                    client.character_id(), key);
      return;
    }
  }
  user::QuickslotKeyMappedMan& current =
      client.mutable_key_mapped().quickslot_key_mapped_man;
  if (current == quickslots) {
    return;
  }
  current = quickslots;
  client.MarkDirty();
}

// CMacroSysMan::FlushToSvr 0xA34C40
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserMacroSysDataModified) {
  if (packet.remaining() == 0 ||
      packet.unread().front() > user::kMaxSingleMacroCount) {
    util::LogWarn("[Channel] character {} sent too many macros",
                  client.character_id());
    return;
  }
  user::MacroSysData macros;
  macros.Decode(packet);
  if (packet.failed()) {
    return;
  }
  user::MacroSysData& current = client.mutable_key_mapped().macro_sys_data;
  if (current == macros) {
    return;
  }
  current = macros;
  client.MarkDirty();
}

}  // namespace lonems::server
