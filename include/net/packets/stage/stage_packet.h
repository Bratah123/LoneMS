#ifndef LONEMS_NET_PACKETS_STAGE_STAGE_PACKET_H_
#define LONEMS_NET_PACKETS_STAGE_STAGE_PACKET_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "game/cash_shop/cash_shop.h"
#include "game/character/character_data.h"
#include "game/field/field_state.h"
#include "net/packet.h"
#include "user/user_fwd.h"

namespace lonems::net::packets::stage {

// CStage::OnSetField 0xCF6240 notifier dialog: a title and its lines
struct FieldNotifier {
  std::string title;
  std::vector<std::string> lines;
};

// CStage::OnSetField 0xCF6240. CharacterData goes on the first SetField only
[[nodiscard]] OutPacket SetField(const ::lonems::user::User& user,
                                 uint8_t channel_id,
                                 const FieldNotifier& notifier,
                                 const game::field::FieldStageState& field,
                                 const game::field::TransferTarget& target);

// CStage::OnSetCashShop 0xCF8110: CharacterData, then the CCashShop ctor
[[nodiscard]] OutPacket SetCashShop(
    const game::character::CharacterData& character,
    const game::cash_shop::CashShopInfo& catalog,
    uint32_t account_max_character_level);

// LP 365 without its CharacterData, for the catalog size check
[[nodiscard]] size_t SetCashShopSizeWithoutCharacterData(
    const game::cash_shop::CashShopInfo& catalog);

}  // namespace lonems::net::packets::stage
#endif  // LONEMS_NET_PACKETS_STAGE_STAGE_PACKET_H_
