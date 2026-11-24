#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_MESSAGE_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_MESSAGE_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "game/character/character_stat.h"
#include "net/packet.h"
#include "net/packets/wvs_context/evolving_packet.h"

namespace lonems::net::packets::message {

// CWvsContext::OnMessage 0x1706F20 jump table 0x1707118, KMST MS_* names
enum class MessageType : uint8_t {
  kDropPickUp = 0,
  kQuestRecord = 1,
  kCashItemExpire = 2,
  kIncExp = 3,
  kIncSp = 4,
  kIncPop = 5,
  kIncMoney = 6,
  kIncGp = 7,
  kIncCommitment = 8,
  kGiveBuff = 9,
  kGeneralItemExpire = 10,
  kSystem = 11,
  kQuestRecordEx = 12,
  kItemProtectExpire = 13,
  kItemExpireReplace = 14,
  kItemAbilityTimeLimitedExpire = 15,
  kSkillExpire = 16,
  kIncNonCombatStatExp = 17,
  kLimitNonCombatStatExp = 18,
  // The table sends it to the default case, which reads nothing
  kRecipeExpire = 19,
  kAndroidMachineHeartAlert = 20,
  kIncFatigueByRest = 21,
  kIncPvpPoint = 22,
  kPvpItemUse = 23,
  kWeddingPortalError = 24,
  kPvpHardCoreExp = 25,
  kNoticeAutoLineChanged = 26,
  kEntryRecord = 27,
  kEvolvingSystem = 28,
  kEvolvingSystemWithName = 29,
  kCoreInvenOperation = 30,
  // The table sends it to the default case, which reads nothing
  kNxRecord = 31,
  kBlockedBehaviorType = 32,
  kIncWp = 33,
  kMaxWp = 34,
  kStylishKill = 35,
  kBarrierEffectIgnore = 36,
  kExpiredCashItemResult = 37,
};

// What CWvsContext::OnIncEXPMessage 0x1705170 reads before its bonus mask
struct IncExpMessage {
  // White text when set, yellow otherwise
  bool is_last_hit = false;
  int32_t inc_exp = 0;
  // The quest reward line in the chat log instead of the side notice
  bool on_quest = false;
  // Read only when on_quest is set
  uint8_t quest_bonus_rate = 0;
  // Read only when quest_bonus_rate is not 0
  uint8_t quest_bonus_remain_count = 0;
  // StringPool 4547 "Bonus EXP for PARTY (+%d)"
  int32_t party_bonus_exp = 0;
  // StringPool 9269 "Potion Bonus EXP (+%d)"
  int32_t potion_bonus_exp = 0;
  // StringPool 9270 "%s Bonus EXP (+%d)", %s from the client's passives
  int32_t passive_bonus_exp = 0;
  // StringPool 9271 "Buff Bonus EXP (+%d)"
  int32_t buff_bonus_exp = 0;
  // StringPool 333 "Item Bonus EXP (+%d)", the EXP coupon
  int32_t item_bonus_exp = 0;
  // StringPool 9705 "% additional EXP gained from the item (+%d)"
  int32_t item_option_bonus_exp = 0;

  // The bonus lines, which inc_exp leaves out
  [[nodiscard]] int64_t bonus_exp() const {
    return int64_t{party_bonus_exp} + potion_bonus_exp + passive_bonus_exp +
           buff_bonus_exp + item_bonus_exp + item_option_bonus_exp;
  }
};

// CWvsContext::OnIncEXPMessage 0x1705170
[[nodiscard]] OutPacket IncExp(const IncExpMessage& message);
// CWvsContext::OnIncSPMessage 0x16F3790
[[nodiscard]] OutPacket IncSp(int16_t job, uint8_t sp);
// CWvsContext::OnIncPOPMessage 0x16F4130
[[nodiscard]] OutPacket IncPop(int32_t pop);
// CWvsContext::OnIncMoneyMessage 0x16F4260
[[nodiscard]] OutPacket IncMoney(int32_t money);
// OnIncMoneyMessage 0x16F4260 reason 24: StringPool 8235 with the user's name
[[nodiscard]] OutPacket IncMoneyByDecomposerFee(int32_t money,
                                                std::string_view user_name);
// CWvsContext::OnIncFatigueByRestMessage 0x16F3640, StringPool 8388
[[nodiscard]] OutPacket IncFatigueByRest();
// CWvsContext::OnGiveBuffMessage 0x16F49C0: the item's desc to the chat log
[[nodiscard]] OutPacket GiveBuff(int32_t item_id);
// CWvsContext::OnAndroidMachineHeartAlsetMessage 0x16F3580, StringPool 8387
[[nodiscard]] OutPacket AndroidMachineHeartAlert();
[[nodiscard]] OutPacket GeneralItemExpire(std::span<const int32_t> item_ids);
// CWvsContext::OnIncNonCombatStatEXPMessage 0x16F38B0, the nonzero traits
[[nodiscard]] OutPacket IncNonCombatStatExp(
    const game::character::NonCombatStatExp& exp);

// CWvsContext::OnDropPickUpMessage 0x16F23A0 subtypes. Names are descriptive
enum class DropPickUpMessageType : int8_t {
  // StringPool 6405 / 6407: u32 item id, u32 count
  kBundle = 0,
  // StringPool 337 / 6201 / 339 / 340: the meso line
  kMoney = 1,
  // StringPool 6408 "You have gained an item (%s)": u32 item id
  kItem = 2,
  kNoMsg = 4,
  // StringPool 338: u32 voyage profit, u16 bonus
  kVoyageProfit = 8,
  // Any value the switch lacks: StringPool 344 "You can't get anymore items"
  kInventoryFull = -1,
  // StringPool 3708 "This item is unavailable for pick-up"
  kUnavailable = -2,
  kItemCrcFail = -3,
  // StringPool 345 "You cannot pick up this item"
  kCannotPickUp = -4,
  kOwnTeamFlag = -5,
  kPotionPot = -10,
};

enum class EvolvingSystemWithNameCode : uint8_t {
  kEntryLimitToday =
      std::to_underlying(evolving::MessageCode::kEnterFailMemberDayLimit),
  kMemberLevel =
      std::to_underlying(evolving::MessageCode::kEnterFailMemberLevel),
  kMemberIsDead =
      std::to_underlying(evolving::MessageCode::kEnterFailMemberIsDead),
  kMemberEnterField =
      std::to_underlying(evolving::MessageCode::kEnterFailMemberEnterField),
  kWorkingOnSomethingElse =
      std::to_underlying(evolving::MessageCode::kEnterFailMemberBusy),
  kMemberUnknown =
      std::to_underlying(evolving::MessageCode::kEnterFailMemberUnknown),
  kMemberRequestCancel =
      std::to_underlying(evolving::MessageCode::kEnterFailMemberRequestCancel),
  kMemberTutorialNotComplete = std::to_underlying(
      evolving::MessageCode::kEnterFailMemberTutorialNotComplete),
};

[[nodiscard]] OutPacket EvolvingSystemWithName(EvolvingSystemWithNameCode code,
                                               std::string_view name);

// LP 58 type 0 for a picked up bundle
[[nodiscard]] OutPacket DropPickUpBundle(int32_t item_id, int32_t count);
// LP 58 type 0 for a picked up equip or pet
[[nodiscard]] OutPacket DropPickUpItem(int32_t item_id);
// LP 58 type 0 for picked up mesos
[[nodiscard]] OutPacket DropPickUpMoney(int32_t money);
// LP 58 type 0 with a refusal subtype, which reads nothing more
[[nodiscard]] OutPacket DropPickUpRefused(DropPickUpMessageType type);

}  // namespace lonems::net::packets::message

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_MESSAGE_PACKET_H_
