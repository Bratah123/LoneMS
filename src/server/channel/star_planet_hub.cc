#include "server/channel/star_planet_hub.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "net/client_socket.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/server_settings.h"
#include "user/inventory/user_inventory.h"
#include "user/user.h"
#include "util/log.h"
#include "world/channel.h"
#include "wz/field_info.h"

namespace lonems::server {

namespace {

namespace spc = game::constants;
using StarPlanetRequest = net::opcode::Client;

constexpr std::array kStarPlanetRefusedItemRequests{
    StarPlanetRequest::kUserStatChangeItemUseRequest,
    StarPlanetRequest::kUserMobSummonItemUseRequest,
    StarPlanetRequest::kUserPetFoodItemUseRequest,
    StarPlanetRequest::kUserTamingMobFoodItemUseRequest,
    StarPlanetRequest::kUserScriptItemUseRequest,
    StarPlanetRequest::kUserRecipeOpenItemUseRequest,
    StarPlanetRequest::kNebuliteSocketMountRequest,
    StarPlanetRequest::kNebuliteSocketCreateRequest,
    StarPlanetRequest::kNebuliteFusionRequest,
    StarPlanetRequest::kUserAdditionalSlotExtendItemUseRequest,
    StarPlanetRequest::kUserBridleItemUseRequest,
    StarPlanetRequest::kUserSkillLearnItemUseRequest,
    StarPlanetRequest::kUserSkillResetItemUseRequest,
    StarPlanetRequest::kUserAbilityResetItemUseRequest,
    StarPlanetRequest::kUserAbilityChangeItemUseRequest,
    StarPlanetRequest::kUserExpConsumeItemUseRequest,
    StarPlanetRequest::kUserMonsterLifeInviteItemUseRequest,
    StarPlanetRequest::kPotionPotUpgradeItemUseRequest,
    StarPlanetRequest::kUserCharSlotIncItemUseRequest,
    StarPlanetRequest::kUserCharRenameItemUseRequest,
    StarPlanetRequest::kUserKaiserColorChangeItemUseRequest,
    StarPlanetRequest::kUserShopScannerItemUseRequest,
    StarPlanetRequest::kUserMapTransferItemUseRequest,
    StarPlanetRequest::kUserPortalScrollUseRequest,
    StarPlanetRequest::kUserUpgradeItemUseRequest,
    StarPlanetRequest::kUserUpgradeAssistItemUseRequest,
    StarPlanetRequest::kUserHyperUpgradeItemUseRequest,
    StarPlanetRequest::kUserExItemUpgradeItemUseRequest,
    StarPlanetRequest::kUserKarmaConsumeItemUseRequest,
    StarPlanetRequest::kUserEventUpgradeItemUseRequest,
    StarPlanetRequest::kUserItemOptionUpgradeItemUseRequest,
    StarPlanetRequest::kUserAdditionalOptUpgradeItemUseRequest,
    StarPlanetRequest::kUserItemSlotExtendItemUseRequest,
    StarPlanetRequest::kUserItemSkillSocketUpgradeItemUseRequest,
    StarPlanetRequest::kUserItemSkillOptionUpgradeItemUseRequest,
    StarPlanetRequest::kUserFreeMiracleCubeItemUseRequest,
    StarPlanetRequest::kUserEquipmentEnchantWithSingleUIRequest,
    StarPlanetRequest::kUserUIOpenItemUseRequest,
    StarPlanetRequest::kUserBagItemUseRequest,
    StarPlanetRequest::kUserItemReleaseRequest,
    StarPlanetRequest::kUserMemorialCubeOptionRequest,
    StarPlanetRequest::kCrusaderCodexSetItemUseRequest,
    StarPlanetRequest::kUserSelectNpcItemUseRequest,
    StarPlanetRequest::kUserLotteryItemUseRequest,
    StarPlanetRequest::kTreasureBoxItemUseRequest,
    StarPlanetRequest::kPetLifeItemUseRequest,
    StarPlanetRequest::kUserConsumeHairItemUseRequest,
    StarPlanetRequest::kUserLuckyItemUseRequest,
    StarPlanetRequest::kSolomonItemUseRequest,
    StarPlanetRequest::kUserEquipSlotLevelMinusItemUseRequest,
    StarPlanetRequest::kPetStatChangeItemUseRequest,
    StarPlanetRequest::kPetFoodItemUseRequest,
    StarPlanetRequest::kEgoEquipCreateUpgradeItem};

template <size_t N>
consteval size_t MaxStarPlanetRefusedOpcode(
    const std::array<StarPlanetRequest, N>& opcodes) {
  size_t max_value = 0;
  for (const StarPlanetRequest op : opcodes) {
    const auto raw = std::to_underlying(op);
    if (std::cmp_less(raw, 0)) {
      std::unreachable();
    }
    const auto value = static_cast<size_t>(raw);
    max_value = std::max(max_value, value);
  }
  return max_value;
}

template <size_t Words, size_t N>
consteval std::array<uint64_t, Words> MakeStarPlanetRefusedBits(
    const std::array<StarPlanetRequest, N>& opcodes) {
  std::array<uint64_t, Words> bits{};
  for (const StarPlanetRequest op : opcodes) {
    const auto value = static_cast<size_t>(std::to_underlying(op));
    bits[value >> 6] |= uint64_t{1} << (value & 63);
  }
  return bits;
}

constexpr auto kStarPlanetRefusedItemRequestBits = MakeStarPlanetRefusedBits<
    MaxStarPlanetRefusedOpcode(kStarPlanetRefusedItemRequests) / 64 + 1>(
    kStarPlanetRefusedItemRequests);

[[nodiscard]] bool IsStarPlanetRefusedItemRequest(const uint16_t opcode) {
  const size_t word = opcode >> 6;
  return word < kStarPlanetRefusedItemRequestBits.size() &&
         ((kStarPlanetRefusedItemRequestBits[word] &
           (uint64_t{1} << (opcode & 63))) != 0);
}

[[nodiscard]] bool IsStarPlanetRequest(const uint16_t opcode,
                                       const StarPlanetRequest request) {
  return std::cmp_equal(std::to_underlying(request), opcode);
}

bool RefuseStarPlanetItemRequest(user::User& user, const uint16_t opcode,
                                 const std::string_view why) {
  util::LogDebug("[StarPlanet] {} CP {} refused in field {}: {}",
                 user.character_id(), opcode, user.field()->field_id(), why);
  user.inventory().ApplyInventoryChange({}, true);
  return true;
}

// CWvsContext::SendChangeSlotPositionRequest 0x16A3360: time, tab, from, to
bool RefuseStarPlanetSlotRequest(user::User& user, const uint16_t opcode,
                                 net::InPacket& packet) {
  static_cast<void>(packet.Decode4());
  const auto tab =
      static_cast<game::inventory::InventoryType>(packet.Decode1());
  const auto from = static_cast<int16_t>(packet.Decode2());
  const auto to = static_cast<int16_t>(packet.Decode2());
  if (packet.failed()) {
    return false;
  }
  if (to == 0 && from != 0) {
    return RefuseStarPlanetItemRequest(user, opcode, "item drop");
  }
  if (user.field()->field_template().limit_on_off_equip() != 0 &&
      tab == game::inventory::InventoryType::kEquip && (from < 0 || to < 0)) {
    return RefuseStarPlanetItemRequest(user, opcode, "limitOnOffEquip");
  }
  return false;
}

// CWvsContext::SendConsumeCashItemUseRequest 0x16B4700: time, slot, item id
bool RefuseStarPlanetCashItemRequest(user::User& user, const uint16_t opcode,
                                     net::InPacket& packet) {
  static_cast<void>(packet.Decode4());
  static_cast<void>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || spc::IsStarPlanetUseableCashItem(item_id)) {
    return false;
  }
  return RefuseStarPlanetItemRequest(user, opcode, "cash item");
}

}  // namespace

bool HasStarPlanetRoom(const world::Channel& channel) {
  return channel.star_planet_user_count() < spc::kStarPlanetChannelUserCap;
}

std::optional<int32_t> StarPlanetEntryFallback(const int32_t saved_field,
                                               const world::Channel& channel,
                                               const bool transfer) {
  if (!spc::IsStarPlanetField(saved_field)) {
    return std::nullopt;
  }
  if (!GetServerSettings().IsStarPlanetChannel(channel.channel_id()) ||
      (!transfer && !HasStarPlanetRoom(channel))) {
    return spc::kStarPlanetGateway;
  }
  return std::nullopt;
}

bool IsStarPlanetCashShopRefused(const game::field::Field& field,
                                 const bool in_world_event) {
  return in_world_event || spc::IsStarPlanetGameField(field.field_id());
}

bool RefuseStarPlanetFieldRequest(user::User& user,
                                  const std::span<const uint8_t> packet) {
  const game::field::Field* field = user.field();
  if (field == nullptr || !spc::IsStarPlanetField(field->field_id())) {
    return false;
  }
  net::InPacket in(packet);
  const uint16_t opcode = in.Decode2();
  if (IsStarPlanetRefusedItemRequest(opcode)) {
    return RefuseStarPlanetItemRequest(user, opcode, "item use");
  }
  if (IsStarPlanetRequest(opcode,
                          StarPlanetRequest::kUserConsumeCashItemUseRequest)) {
    return RefuseStarPlanetCashItemRequest(user, opcode, in);
  }
  if (IsStarPlanetRequest(opcode,
                          StarPlanetRequest::kUserChangeSlotPositionRequest)) {
    return RefuseStarPlanetSlotRequest(user, opcode, in);
  }
  if (IsStarPlanetRequest(opcode, StarPlanetRequest::kUserDropMoneyRequest) ||
      IsStarPlanetRequest(opcode, StarPlanetRequest::kUserAbilityUpRequest) ||
      IsStarPlanetRequest(opcode,
                          StarPlanetRequest::kUserAbilityMassUpRequest)) {
    util::LogDebug("[StarPlanet] {} CP {} refused in field {}",
                   user.character_id(), opcode, field->field_id());
    user.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
    return true;
  }
  if (IsStarPlanetRequest(opcode, StarPlanetRequest::kUserSkillUpRequest) ||
      IsStarPlanetRequest(opcode,
                          StarPlanetRequest::kUserHyperSkillUpRequest)) {
    util::LogDebug("[StarPlanet] {} CP {} refused in field {}",
                   user.character_id(), opcode, field->field_id());
    user.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
        user.character_data(), {}, true, false));
    return true;
  }
  return false;
}

}  // namespace lonems::server
