#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "db/cash_shop_repository.h"
#include "db/database.h"
#include "game/android/android.h"
#include "game/character/character_data.h"
#include "game/character/cosmetic/beauty_album.h"
#include "game/character/inner_ability/inner_ability.h"
#include "game/chat/chat.h"
#include "game/constants/field/map_transfer_constants.h"
#include "game/constants/item/item_constants.h"
#include "game/constants/item/nebulite_constants.h"
#include "game/familiar/familiar.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/inventory/inventory.h"
#include "game/item/item.h"
#include "game/item/item_upgrade.h"
#include "game/item/item_use.h"
#include "game/item/lottery_item.h"
#include "game/item/potential.h"
#include "game/item/reset_item.h"
#include "game/pet/pet.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/broadcast_packet.h"
#include "net/packets/wvs_context/inventory_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/mini_room/shop/shop_scanner.h"
#include "server/channel/script_conversation.h"
#include "user/companion/user_android.h"
#include "user/companion/user_familiars.h"
#include "user/companion/user_pets.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/inventory/user_item_use.h"
#include "user/look/user_look.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_inner_ability.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "world/channel.h"
#include "world/world.h"
#include "wz/item_info.h"

namespace lonems::server {

namespace {

// RunMapTransferItem 0x16B4596: an empty target name is never sent
std::optional<int32_t> FindUserField(const ChannelServer& server,
                                     const std::string_view name) {
  const user::User* target = server.FindUserByName(name);
  if (target == nullptr || target->field() == nullptr ||
      target->field()->instance() != nullptr) {
    return std::nullopt;
  }
  return target->field()->field_id();
}

// CP 172 upgrade cases. False when the item is not one, nothing decoded
bool UseUpgradeCashItem(user::User& client, net::InPacket& packet,
                        const int16_t position, const int32_t item_id) {
  using game::item::UpgradeCashSlotItemType;
  const UpgradeCashSlotItemType type =
      game::item::GetUpgradeCashSlotItemType(item_id);
  const auto now = std::chrono::steady_clock::now();
  switch (type) {
    case UpgradeCashSlotItemType::kNone:
      return false;
    case UpgradeCashSlotItemType::kViciousHammer: {
      const auto equip_tab = static_cast<int32_t>(packet.Decode4());
      const auto equip_position = static_cast<int32_t>(packet.Decode4());
      const bool valid =
          !packet.failed() &&
          std::cmp_equal(
              equip_tab,
              std::to_underlying(game::inventory::InventoryType::kEquip)) &&
          equip_position >= std::numeric_limits<int16_t>::min() &&
          equip_position <= std::numeric_limits<int16_t>::max();
      client.item_upgrade().OnViciousHammerUseRequest(
          position, item_id,
          valid ? static_cast<int16_t>(equip_position) : int16_t{0}, now);
      return true;
    }
    default:
      break;
  }
  game::item::UpgradeItemUseRequest request{.scroll_position = position,
                                            .scroll_id = item_id};
  if (type == UpgradeCashSlotItemType::kInnocent) {
    static_cast<void>(packet.Decode4());
  }
  request.equip_position = static_cast<int16_t>(packet.Decode2());
  request.enchant_dlg = packet.Decode1() != 0;
  if (packet.failed()) {
    client.inventory().ApplyInventoryChange({}, true);
    return true;
  }
  if (type == UpgradeCashSlotItemType::kInnocent) {
    client.item_upgrade().OnCashInnocentItemUseRequest(request, now);
  } else {
    client.item_upgrade().OnUpgradeAssistItemUseRequest(request, true, now);
  }
  return true;
}

// CP 172 cube and stamp types: u32 equip position. False when not one
bool UseCubeCashItem(user::User& client, net::InPacket& packet,
                     const int16_t position, const int32_t item_id) {
  if (game::item::GetCubeCashSlotItemType(item_id) ==
      game::item::CubeCashSlotItemType::kNone) {
    return false;
  }
  const auto equip_position = static_cast<int32_t>(packet.Decode4());
  client.item_upgrade().OnCubeItemUseRequest(
      position, item_id, packet.failed() ? 0 : equip_position,
      std::chrono::steady_clock::now());
  return true;
}

// CP 172 types 134 / 135, CUIAlienCube / CUINebuliteDiffuser::SendUseRequest
bool UseNebuliteCashItem(user::User& client, net::InPacket& packet,
                         const int16_t position, const int32_t item_id) {
  const auto now = std::chrono::steady_clock::now();
  if (item_id == game::constants::kAlienCubeItemId) {
    const auto nebulite_position = static_cast<int32_t>(packet.Decode4());
    client.item_upgrade().OnAlienCubeUse(
        position, packet.failed() ? 0 : nebulite_position, now);
    return true;
  }
  if (item_id != game::constants::kNebuliteDiffuserItemId) {
    return false;
  }
  const auto equip_position = static_cast<int32_t>(packet.Decode4());
  const uint32_t socket = packet.Decode4();
  client.item_upgrade().OnNebuliteDiffuserUse(
      position, packet.failed() ? 0 : equip_position, socket, now);
  return true;
}

// The u32 tab and position CItemSpeakerDlg::PutItem 0x9A6A10 stored
const game::item::ItemSlot* FindItemSpeakerItem(const user::User& client,
                                                const uint32_t tab,
                                                const int32_t position) {
  using game::inventory::InventoryType;
  if (tab < static_cast<uint32_t>(std::to_underlying(InventoryType::kEquip)) ||
      tab > static_cast<uint32_t>(std::to_underlying(InventoryType::kCash)) ||
      position < std::numeric_limits<int16_t>::min() ||
      position > std::numeric_limits<int16_t>::max()) {
    return nullptr;
  }
  return client.character_data().GetItem(static_cast<InventoryType>(tab),
                                         static_cast<int16_t>(position));
}

std::optional<net::packets::wvs_context::BroadcastMsgType>
SpeakerWorldBroadcastType(const game::item::SpeakerCashSlotItemType type) {
  using game::item::SpeakerCashSlotItemType;
  using net::packets::wvs_context::BroadcastMsgType;
  switch (type) {
    case SpeakerCashSlotItemType::kSpeakerWorld:
      return BroadcastMsgType::kSpeakerWorld;
    case SpeakerCashSlotItemType::kSkullSpeakerWorld:
      return BroadcastMsgType::kSkullSpeakerWorld;
    case SpeakerCashSlotItemType::kCakeSpeakerWorld:
      return BroadcastMsgType::kCakeSpeakerWorld;
    case SpeakerCashSlotItemType::kPieSpeakerWorld:
      return BroadcastMsgType::kPieSpeakerWorld;
    default:
      return std::nullopt;
  }
}

// CP 172 avatar megaphones: 4 x str, u8 whisper (0x16B4700 case 128)
void UseAvatarMegaphone(ChannelServer& server, user::User& client,
                        net::InPacket& packet, const int16_t position,
                        const int32_t item_id) {
  namespace chat = game::chat;
  using net::packets::wvs_context::AvatarMegaphoneRes;
  using net::packets::wvs_context::AvatarMegaphoneResult;
  std::array<std::string_view, chat::kAvatarMegaphoneLines> lines;
  std::string text;
  for (std::string_view& line : lines) {
    line = chat::TrimLineBreaks(packet.DecodeStr());
    text.append(line);
  }
  const bool whisper_icon = packet.Decode1() != 0;
  const std::string_view refused = [&] -> std::string_view {
    if (packet.failed()) {
      return "truncated";
    }
    if (!chat::IsValidSpeakerText(text, chat::kAvatarMegaphoneMaxLength)) {
      return "bad text";
    }
    if (!client.item_use().HasSpeakerItem(position, item_id)) {
      return "no item at the position";
    }
    return {};
  }();
  if (!refused.empty()) {
    util::LogDebug("[Megaphone] {} avatar megaphone {} refused: {}",
                   client.character_id(), item_id, refused);
    client.inventory().ApplyInventoryChange({}, true);
    return;
  }
  const game::character::CharacterData& character = client.character_data();
  if (character.character_stat().level <= chat::kMegaphoneUseLevelLimit) {
    client.socket().SendPacket(
        AvatarMegaphoneRes(AvatarMegaphoneResult::kLevelTooLow));
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  const std::optional<std::chrono::steady_clock::time_point> start =
      server.world().ReserveAvatarMegaphone(now, chat::kAvatarMegaphoneShowTime,
                                            chat::kAvatarMegaphoneMaxWait);
  if (!start) {
    client.socket().SendPacket(
        AvatarMegaphoneRes(AvatarMegaphoneResult::kWaitTooLong));
    return;
  }
  if (!client.item_use().TakeSpeakerItem(position, item_id)) {
    return;
  }
  server.BroadcastToWorldAt(
      net::packets::wvs_context::SetAvatarMegaphone(
          item_id, character.character_stat().character_name, lines,
          server.channel().channel_id(), whisper_icon,
          character.MakeAvatarLook()),
      *start);
}

// CP 172 megaphone types (0x16B4700 cases 12-14, 45, 61, 83, 84, 128, 142)
bool UseSpeakerCashItem(ChannelServer& server, user::User& client,
                        net::InPacket& packet, const int16_t position,
                        const int32_t item_id) {
  namespace chat = game::chat;
  namespace packets = net::packets::wvs_context;
  using game::item::SpeakerCashSlotItemType;
  const SpeakerCashSlotItemType type =
      game::item::GetSpeakerCashSlotItemType(item_id);
  if (type == SpeakerCashSlotItemType::kNone) {
    return false;
  }
  if (client.account().IsChatBlocked(util::NowUnixMillis())) {
    util::LogDebug("[Megaphone] {} item {} refused: chat blocked",
                   client.character_id(), item_id);
    client.inventory().ApplyInventoryChange({}, true);
    return true;
  }
  if (type == SpeakerCashSlotItemType::kAvatarMegaphone ||
      type == SpeakerCashSlotItemType::kGhostAvatarMegaphone) {
    UseAvatarMegaphone(server, client, packet, position, item_id);
    return true;
  }
  const game::character::CharacterStat& stat =
      client.character_data().character_stat();
  const std::string_view speaker = stat.character_name;
  const uint8_t channel_id = server.channel().channel_id();
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Megaphone] {} item {} refused: {}", client.character_id(),
                   item_id, why);
    client.inventory().ApplyInventoryChange({}, true);
    return true;
  };
  if (type == SpeakerCashSlotItemType::kArtSpeakerWorld) {
    std::array<std::string_view, chat::kArtSpeakerWorldMaxLines> lines;
    const uint8_t count = packet.Decode1();
    if (count == 0 || count > lines.size()) {
      return refuse("bad line count");
    }
    for (std::string_view& line : std::span(lines).first(count)) {
      line = packet.DecodeStr();
    }
    const bool whisper_icon = packet.Decode1() != 0;
    const std::span<const std::string_view> sent =
        std::span(lines).first(count);
    if (packet.failed() || !std::ranges::all_of(sent, [](const auto line) {
          return chat::IsValidSpeakerText(line);
        })) {
      return refuse("bad lines");
    }
    if (client.item_use().TakeSpeakerItem(position, item_id)) {
      server.BroadcastToWorld(
          packets::ArtSpeakerWorld(speaker, sent, channel_id, whisper_icon));
    }
    return true;
  }
  const std::string_view text = packet.DecodeStr();
  const bool whisper_icon =
      type != SpeakerCashSlotItemType::kSpeakerChannel && packet.Decode1() != 0;
  if (packet.failed() || !chat::IsValidSpeakerText(text)) {
    return refuse("bad text");
  }
  if (type == SpeakerCashSlotItemType::kItemSpeaker) {
    std::optional<game::item::ItemSlot> shown;
    if (packet.Decode1() != 0) {
      const uint32_t tab = packet.Decode4();
      const auto item_position = static_cast<int32_t>(packet.Decode4());
      const game::item::ItemSlot* found =
          FindItemSpeakerItem(client, tab, item_position);
      if (packet.failed() || found == nullptr) {
        return refuse("no item to show");
      }
      shown = *found;
    }
    if (client.item_use().TakeSpeakerItem(position, item_id)) {
      server.BroadcastToWorld(packets::ItemSpeaker(
          speaker, text, channel_id, whisper_icon, shown ? &*shown : nullptr));
    }
    return true;
  }
  if (stat.level <= chat::kMegaphoneUseLevelLimit) {
    return refuse("level too low");
  }
  if (type == SpeakerCashSlotItemType::kSpeakerChannel) {
    if (client.item_use().TakeSpeakerItem(position, item_id)) {
      server.BroadcastToChannel(packets::SpeakerChannel(speaker, text));
    }
    return true;
  }
  const std::optional<packets::BroadcastMsgType> broadcast =
      SpeakerWorldBroadcastType(type);
  if (!broadcast) {
    return refuse("no broadcast type");
  }
  if (client.item_use().TakeSpeakerItem(position, item_id)) {
    server.BroadcastToWorld(packets::SpeakerWorld(*broadcast, speaker, text,
                                                  channel_id, whisper_icon));
  }
  return true;
}

// SendAbilityChangeItemUseRequest 0x16A4850: u64 stat raised, u64 lowered
void UseAbilityChangeItem(user::User& client, net::InPacket& packet,
                          const int16_t position, const int32_t item_id) {
  const uint64_t to = packet.Decode8();
  const uint64_t from = packet.Decode8();
  client.item_use().OnAbilityChangeItemUseRequest(
      position, item_id, packet.failed() ? 0 : to, from);
}

// get_cashslot_item_type 0x55A1D0 case 505: types 23, 24, 78 and 110
bool UseResetCashItem(user::User& client, net::InPacket& packet,
                      const int16_t position, const int32_t item_id) {
  if (game::item::IsSkillResetItem(item_id)) {
    client.item_use().OnSkillResetItemUseRequest(position, item_id);
    return true;
  }
  if (game::item::IsAbilityResetItem(item_id)) {
    client.item_use().OnAbilityResetItemUseRequest(position, item_id);
    return true;
  }
  if (game::item::IsAbilityChangeItem(item_id)) {
    UseAbilityChangeItem(client, packet, position, item_id);
    return true;
  }
  if (!game::item::IsSkillChangeItem(item_id)) {
    return false;
  }
  // SendConsumeCashItemUseRequest 0x16B4700 case 24: u32 raised, u32 lowered
  const auto to_skill = static_cast<int32_t>(packet.Decode4());
  const auto from_skill = static_cast<int32_t>(packet.Decode4());
  client.item_use().OnSkillChangeItemUseRequest(
      position, item_id, packet.failed() ? 0 : to_skill, from_skill);
  return true;
}

// The user left before the raise landed, so the coupon it kept buys nothing
void UndoCharSlotInc(ChannelServer& server, const user::User& user,
                     const uint8_t restored, const uint8_t raised) {
  util::LogWarn("[Item] {} left before its slot raise, undoing it",
                user.character_id());
  server.database().Run(user.character_id(),
                        [account_id = user.account_id(), restored,
                         raised](db::Connection& connection) {
                          return db::UpdateCharacterSlotCount(
                              connection, account_id, raised, restored);
                        });
}

}  // namespace

// SendSkillResetItemUseRequest 0x1685640: time, slot, item id, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserSkillResetItemUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  client.item_use().OnSkillResetItemUseRequest(
      packet.failed() ? int16_t{0} : position, item_id);
}

// SendAbilityResetItemUseRequest 0x16859B0: time, slot, item id, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserAbilityResetItemUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  client.item_use().OnAbilityResetItemUseRequest(
      packet.failed() ? int16_t{0} : position, item_id);
}

// SendAbilityChangeItemUseRequest 0x16A4850 for 2502000, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserAbilityChangeItemUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  UseAbilityChangeItem(client, packet, position, item_id);
}

// CWvsContext::SendConsumeCashItemUseRequest 0x16B4700 case 95, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserConsumeCashItemUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (item_id == game::familiar::kBoosterPackItem) {
    static_cast<void>(packet.Decode2());
    client.familiars().OpenBoosterPack(packet.failed() ? int16_t{0} : position);
    return;
  }
  if (item_id == game::item::kTimsSecretLab) {
    const auto equip_position = static_cast<int32_t>(packet.Decode4());
    client.item_upgrade().OnAdvancedPotentialUse(
        position,
        packet.failed() || packet.remaining() != 0 ? 0 : equip_position,
        std::chrono::steady_clock::now());
    return;
  }
  if (IsShopScannerCashItem(item_id)) {
    UseShopScanner(server, client, packet, position, item_id,
                   game::inventory::InventoryType::kCash);
    return;
  }
  // CWvsContext::SendMiracleCirculatorUse 0x168A250 sends only the header
  if (game::character::IsMiracleCirculatorItem(item_id)) {
    client.inner_ability().OnMiracleCirculatorUse(
        packet.failed() ? int16_t{0} : position, item_id);
    return;
  }
  // BeautyAlbum_UseSlotCoupon 0x58CED0 sends only the item use header
  if (game::character::BeautyAlbumSlotCouponKind(item_id)) {
    client.look().OnBeautyAlbumSlotCouponUse(
        packet.failed() ? int16_t{0} : position, item_id);
    return;
  }
  if (UseUpgradeCashItem(client, packet, position, item_id) ||
      UseCubeCashItem(client, packet, position, item_id) ||
      UseNebuliteCashItem(client, packet, position, item_id) ||
      UseSpeakerCashItem(server, client, packet, position, item_id)) {
    return;
  }
  if (UseResetCashItem(client, packet, position, item_id)) {
    return;
  }
  if (game::item::IsRewardBoxCashItem(item_id)) {
    client.item_use().OnRewardBoxCashItemUse(
        packet.failed() ? int16_t{0} : position, item_id);
    return;
  }
  // SendConsumeCashItemUseRequest 0x16B4700 case 125 sends only the header
  if (game::item::IsDressUpClotheItem(item_id)) {
    client.look().OnDressUpClotheItemUse(
        packet.failed() ? int16_t{0} : position, item_id);
    return;
  }
  if (const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
      item != nullptr && item->karma() > 0) {
    const auto target_tab = packet.Decode4();
    const auto target_position = packet.Decode4();
    client.item_use().OnKarmaScissorsUse(
        position, item_id, packet.failed() ? 0 : target_tab, target_position);
    return;
  }
  client.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  // SendConsumeCashItemUseRequest 0x16B4700 case 34 adds the trimmed note
  if (game::item::IsADBoardItem(item_id)) {
    const std::string_view message = packet.DecodeStr();
    if (packet.failed()) {
      util::LogDebug("[Item] {} CP 172 chalkboard truncated",
                     client.character_id());
      return;
    }
    client.item_use().OnADBoardItemUse(position, item_id, message,
                                       std::chrono::steady_clock::now());
    return;
  }
  // SendConsumeCashItemUseRequest 0x16B4700 case 16 adds the message
  if (game::field::IsBlowWeatherItem(item_id)) {
    const std::string_view message = packet.DecodeStr();
    if (packet.failed()) {
      util::LogDebug("[Item] {} CP 172 weather truncated",
                     client.character_id());
      client.inventory().ApplyInventoryChange({}, true);
      return;
    }
    client.item_use().OnWeatherItemUse(position, item_id, message,
                                       std::chrono::steady_clock::now());
    return;
  }
  if (game::pet::IsCashPetFoodItem(item_id)) {
    client.pets().OnCashPetFoodUse(position, item_id);
    return;
  }
  if (game::pet::IsPetNameItem(item_id)) {
    const auto cash_item_sn = static_cast<int64_t>(packet.Decode8());
    const std::string_view name = packet.DecodeStr();
    client.pets().OnCashPetRename(position, item_id,
                                  packet.failed() ? 0 : cash_item_sn, name);
    return;
  }
  if (game::android::IsAndroidNameItem(item_id)) {
    const auto serial = static_cast<int64_t>(packet.Decode8());
    const std::string_view name = packet.DecodeStr();
    client.android().OnAndroidRename(position, item_id,
                                     packet.failed() ? 0 : serial, name);
    return;
  }
  if (game::pet::IsPetSkillChangeItem(item_id)) {
    const auto cash_item_sn = static_cast<int64_t>(packet.Decode8());
    client.pets().OnCashPetSkillChange(position, item_id,
                                       packet.failed() ? 0 : cash_item_sn);
    return;
  }
  if (game::pet::IsPetDyeItem(item_id)) {
    const auto cash_item_sn = static_cast<int64_t>(packet.Decode8());
    const auto hue = static_cast<int32_t>(packet.Decode4());
    client.pets().OnCashPetDye(position, item_id,
                               packet.failed() ? 0 : cash_item_sn, hue);
    return;
  }
  if (item_id != game::constants::kHyperTeleportRockItemId) {
    util::LogDebug("[Item] {} CP 172 item {} refused: no cash item use",
                   client.character_id(), item_id);
    return;
  }
  const bool world_map = packet.Decode1() != 0;
  const bool by_name = packet.Decode1() != 0;
  std::optional<int32_t> target_field;
  if (by_name) {
    target_field = FindUserField(server, packet.DecodeStr());
  } else {
    target_field = static_cast<int32_t>(packet.Decode4());
  }
  if (packet.failed() || (world_map && by_name)) {
    return;
  }
  const std::optional<int32_t> field = client.item_use().OnHyperTeleportRockUse(
      position, target_field, by_name, std::chrono::steady_clock::now());
  if (field) {
    game::field::TransferTarget target;
    target.field_id = *field;
    server.field_manager().TransferUser(client, target,
                                        game::field::FieldClock::now());
  }
}

// CWvsContext::SendConsumeHairItemUseRequest 0x1692D40, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserConsumeHairItemUseRequest) {
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const bool dress_up = packet.Decode1() != 0;
  const bool android = packet.Decode1() != 0;
  const bool zero_beta = packet.Decode1() != 0;
  if (packet.failed()) {
    client.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
    return;
  }
  client.android().OnConsumeHairItemUse(position, item_id, dress_up, android,
                                        zero_beta);
}

// CWvsContext::SendCharSlotIncItemUseRequest 0x1686AB0, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserCharSlotIncItemUseRequest) {
  using net::packets::wvs_context::CharSlotIncResult;
  using net::packets::wvs_context::CharSlotIncResultPacket;
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const std::optional<std::string_view> refused =
      packet.failed()
          ? "truncated"
          : client.item_use().CheckCharSlotIncItemUse(position, item_id);
  if (refused) {
    util::LogDebug("[Item] {} CP 194 item {} at {} refused: {}",
                   client.character_id(), item_id, position, *refused);
    client.socket().SendPacket(
        CharSlotIncResultPacket(CharSlotIncResult::kFailed));
    return;
  }
  const uint8_t before = client.account().character_slots();
  const auto after =
      static_cast<uint8_t>(before + game::constants::kCharacterSlotIncrement);
  server.database().Run(
      client.character_id(), server.game_context().get_executor(),
      [account_id = client.account_id(), before,
       after](db::Connection& connection) {
        return db::UpdateCharacterSlotCount(connection, account_id, before,
                                            after);
      },
      [&server, weak = client.weak_from_this(), item_id, before,
       after](const db::Result<bool>& result) {
        net::RunForClient(server.name(), weak, [&](user::User& user) {
          if (user.state() != user::UserState::kInField) {
            if (result && *result) {
              UndoCharSlotInc(server, user, before, after);
            }
            return;
          }
          if (!result || !*result) {
            user.socket().SendPacket(
                CharSlotIncResultPacket(CharSlotIncResult::kFailed));
            return;
          }
          user.mutable_account().set_character_slots(after);
          const user::ItemDelta used{.item_id = item_id, .count = -1};
          if (user.inventory().ExchangeItems(std::span(&used, 1), 0, false)) {
            util::LogError("[Item] {} kept coupon {} after the slot raise",
                           user.character_id(), item_id);
          }
          user.socket().SendPacket(
              CharSlotIncResultPacket(CharSlotIncResult::kSuccess));
        });
      });
}

// CWvsContext::SendMapTransferRequest 0x16DB950
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserMapTransferRequest) {
  const bool add = packet.Decode1() != 0;
  const uint8_t client_type = packet.Decode1();
  const int32_t field_id = add ? 0 : static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  client.item_use().OnMapTransferRequest(add, client_type, field_id,
                                         std::chrono::steady_clock::now());
}

// CWvsContext::SendStatChangeItemUseRequest 0x16ADC50: u16 position, u32 item
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserStatChangeItemUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const std::optional<std::string> notice =
      client.item_use().OnStatChangeItemUseRequest(
          packet.failed() ? int16_t{0} : position, item_id,
          std::chrono::steady_clock::now());
  if (notice) {
    server.BroadcastToWorld(
        net::packets::wvs_context::BroadcastNotice(*notice));
  }
}

// CWvsContext::SendPortalScrollUseRequest 0x16DE630, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserPortalScrollUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const std::optional<int32_t> field = client.item_use().OnPortalScrollUse(
      packet.failed() ? int16_t{0} : position, item_id,
      std::chrono::steady_clock::now());
  if (field) {
    game::field::TransferTarget target;
    target.field_id = *field;
    server.field_manager().TransferUser(client, target,
                                        game::field::FieldClock::now());
  }
}

// CWvsContext::SendBridleItemUseRequest 0x16A3E10, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserBridleItemUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const uint32_t mob_id = packet.Decode4();
  if (packet.failed()) {
    util::LogDebug("[Item] {} CP 178 truncated", client.character_id());
    client.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
    return;
  }
  client.item_use().OnBridleItemUse(position, item_id, mob_id,
                                    std::chrono::steady_clock::now());
}

// CWvsContext::SendStatChangeItemCancelRequest 0x16A38E0: u32 reason -item id
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserStatChangeItemCancelRequest) {
  const auto reason = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || reason >= 0 ||
      reason == std::numeric_limits<int32_t>::min()) {
    util::LogDebug("[Item] {} CP 161 reason {} refused", client.character_id(),
                   reason);
    return;
  }
  client.buffs().CancelItemBuff(-reason);
}

// CWvsContext::SendScriptRunItemRequest 0x16AEBD0: u16 position, u32 item, u32
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserScriptItemUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const uint32_t unknown_script_run_arg = packet.Decode4();
  if (packet.failed()) {
    util::LogDebug("[Item] {} CP 166 truncated", client.character_id());
    client.inventory().ApplyInventoryChange({}, true);
    return;
  }
  if (const std::optional<std::string_view> refused =
          client.item_use().CheckScriptItemUse(
              position, item_id, std::chrono::steady_clock::now())) {
    util::LogDebug("[Item] {} CP 166 item {} at {} refused: {}",
                   client.character_id(), item_id, position, *refused);
    client.inventory().ApplyInventoryChange({}, true);
    return;
  }
  client.inventory().ApplyInventoryChange({}, true);
  if (!RunItemScript(server, client, position, item_id)) {
    util::LogDebug("[Item] {} CP 166 item {} ({}) started no script",
                   client.character_id(), item_id, unknown_script_run_arg);
  }
}

// CWvsContext::SendLotteryItemUseRequest 0x167A940, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserLotteryItemUseRequest) {
  game::item::LotteryItemUseRequest request;
  request.position = static_cast<int16_t>(packet.Decode2());
  request.item_id = static_cast<int32_t>(packet.Decode4());
  request.from_dialog = packet.Decode1() != 0;
  request.start = packet.Decode1() != 0;
  const uint32_t unknown_lottery_item_use_tail = packet.Decode4();
  if (packet.failed()) {
    game::item::RefuseLotteryItemUse(client);
    return;
  }
  util::LogDebug("[Lottery] {} CP 263 item {} at {} ({}, {}, {})",
                 client.character_id(), request.item_id, request.position,
                 request.from_dialog, request.start,
                 unknown_lottery_item_use_tail);
  if (game::item::OnLotteryItemUseRequest(client, request)) {
    static_cast<void>(RunLotteryItemScript(server, client, request.position,
                                           request.item_id));
    game::item::FinishLotteryWindow(client, request);
  }
}

}  // namespace lonems::server
