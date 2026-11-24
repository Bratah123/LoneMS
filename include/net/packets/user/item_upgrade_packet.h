#ifndef LONEMS_NET_PACKETS_USER_ITEM_UPGRADE_PACKET_H_
#define LONEMS_NET_PACKETS_USER_ITEM_UPGRADE_PACKET_H_

#include <cstdint>

#include "game/constants/item/enchant_constants.h"
#include "game/item/item_mixer.h"
#include "game/item/item_slot.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

// What CUser::ShowItemUpgradeEffect 0x145F680 shows
struct ItemUpgradeEffect {
  game::constants::ItemUpgradeResult result =
      game::constants::ItemUpgradeResult::kFail;
  // The request's enchant flag. 1 with no CUIEnchantDlg disconnects the user
  bool enchant_dlg = false;
  int32_t scroll_id = 0;
  int32_t equip_id = 0;
  bool offer_pams_song = false;
};

// LP 445, to the field with the user included
[[nodiscard]] OutPacket UserShowItemUpgradeEffect(
    uint32_t character_id, const ItemUpgradeEffect& effect);
[[nodiscard]] OutPacket PamsSongDialog();
[[nodiscard]] OutPacket UserShowPamsSongEffect(uint32_t character_id);
[[nodiscard]] OutPacket UserMixerResult(uint32_t character_id,
                                        game::item::MixerResult result,
                                        int32_t item_id);

// LP 449, to the user only (CUser::ShowItemReleaseEffect 0x145E860)
[[nodiscard]] OutPacket UserShowItemReleaseEffect(uint32_t character_id,
                                                  int16_t equip_position,
                                                  bool additional);

// LP 450, CUser::ShowItemUnreleaseEffect 0x145F030
[[nodiscard]] OutPacket UserShowItemUnreleaseEffect(uint32_t character_id,
                                                    bool success,
                                                    int32_t item_id);

// LP 451, CUser::ShowItemLuckyItemEffect 0x145EC60: the set the joker joins
[[nodiscard]] OutPacket UserShowItemLuckyItemEffect(uint32_t character_id,
                                                    bool success,
                                                    int32_t set_item_id);

// LP 452, CUser::ShowItemMemorialCubeEffect 0x145F3D0
[[nodiscard]] OutPacket UserShowItemMemorialCubeEffect(uint32_t character_id,
                                                       bool success,
                                                       int32_t cube_id);

// LP 453, CUser::ShowItemAdditionalUnReleaseEffect 0x1461F40
[[nodiscard]] OutPacket UserShowItemAdditionalUnReleaseEffect(
    uint32_t character_id, bool success, int32_t cube_id);

// LP 454, CUser::ShowItemAdditionalSlotExtendEffect 0x1462200
[[nodiscard]] OutPacket UserShowItemAdditionalSlotExtendEffect(
    uint32_t character_id, bool success, int32_t item_id, bool destroyed);

// LP 457, to the user only: CUser::OnRedCubeResult 0x1416290 opens a dialog
[[nodiscard]] OutPacket UserRedCubeResult(
    uint32_t character_id, bool grade_up, int32_t cube_id,
    int16_t equip_position, const game::item::ItemSlotEquip& item);

}  // namespace lonems::net::packets::user

#endif  // LONEMS_NET_PACKETS_USER_ITEM_UPGRADE_PACKET_H_
