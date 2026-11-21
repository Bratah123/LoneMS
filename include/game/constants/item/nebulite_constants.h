#ifndef LONEMS_GAME_CONSTANTS_ITEM_NEBULITE_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_ITEM_NEBULITE_CONSTANTS_H_

#include <array>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// GW_ItemSlotEquip::IsSocketEnabled 0x6AEA50 state & 1: has sockets
inline constexpr int16_t kSocketStateHasSocket = 0x01;
// CUIAlienStone_SendNebuliteMountRequest 0xDC8620 state & 2: socket 0 open
inline constexpr int16_t kSocketStateOpen0 = 0x02;
// GW_ItemSlotEquip::IsSocketStateSet 0x6DAC00 state & 0x10: socket 0 filled
inline constexpr int16_t kSocketStateFilled0 = 0x10;
// 0xDC8620, 0xE99980 and 0xDC89E0 Encode4 the socket index, always 0
inline constexpr uint32_t kMountableSocketIndex = 0;
// CUserLocal::OnNebuliteFusionResult 0x14B5750 reads the id only on success
inline constexpr int32_t kNoFusionResultItemId = 0;

// BasicStat::ApplyNebuliteOption 0xD1E560: nebulite 3060000 + socket value
inline constexpr int32_t kNebuliteItemIdBase = 3'060'000;
// get_cashslot_item_type 134, CP 172 by CUIAlienCube::SendUseRequest 0xDC82D0
inline constexpr int32_t kAlienCubeItemId = 5'750'000;
// get_cashslot_item_type 135, CUINebuliteDiffuser::SendUseRequest 0xDC89E0
inline constexpr int32_t kNebuliteDiffuserItemId = 5'750'001;
// CUINebuliteFusion::SendFusionRequest 0xDC28B0 GetItemCount(4, 4420000)
inline constexpr int32_t kPremiumFusionTicketItemId = 4'420'000;
// CUIEgoEquip senders 0xE99980 / 0xE9AF90: the Zero weapon UI position
inline constexpr int16_t kZeroEgoEquipPosition = -10;

// Skill.wz 80001152 masterLevel, the Nebulite Fusion every character holds
inline constexpr int32_t kNebuliteFusionSkillLevel = 1;

// get_nebulite_grade 0x6DA9A0 grades, -1 for an id that is no nebulite
enum class NebuliteGrade : int8_t {
  kNone = -1,
  kD = 0,
  kC = 1,
  kB = 2,
  kA = 3,
  kS = 4,
};

// CUINebuliteFusion::OnChildNotify 0xDC0510 by higher grade: D and C mesos
inline constexpr std::array<int64_t, 2> kFusionMesoFee = {3'000, 5'000};
// The same table: Premium Fusion Tickets for B and A
inline constexpr std::array<int32_t, 2> kFusionTicketFee = {1, 2};

// CUIEgoEquip / CUISocketCreator::OnSocketAddResult 0xE996E0 / 0xDC23A0
enum class SocketAddResult : uint8_t {
  kRolledSuccess = 0,
  kRolledFailure = 1,
  kSuccess = 2,
  kFailure = 3,
};

// Alien Cube grade-up chance in percent from D, C, B and A
inline constexpr std::array<int32_t, 4> kAlienCubeGradeUpPercent = {10, 5, 2,
                                                                    0};
// Fusion grade-up chance in percent from the higher input grade D to A
inline constexpr std::array<int32_t, 4> kFusionGradeUpPercent = {10, 5, 3, 1};
// Nebulite Box grade weights D to S, per mille
inline constexpr std::array<int32_t, 5> kNebuliteBoxGradeWeights = {500, 300,
                                                                    150, 45, 5};

// StringPool 9638, the LP 458 line of a mount
inline constexpr std::string_view kNebuliteMountSuccessText =
    "Successfully mounted Nebulite.";
// StringPool 9639
inline constexpr std::string_view kNebuliteMountFailureText =
    "Failed to mount Nebulite.";
// StringPool 9642, the Alien Cube result with the name and socket string
inline constexpr std::string_view kAlienCubeResultFormat =
    "You have acquired a {}.\n({})";
// StringPool 9644
inline constexpr std::string_view kNebuliteInventoryFullText =
    "Inventory full!";
// StringPool 9651
inline constexpr std::string_view kNebuliteDiffuseSuccessText =
    "Successfully emptied the socket.";
// StringPool 9652
inline constexpr std::string_view kNebuliteDiffuseFailureText =
    "Failed to empty the socket.";

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_ITEM_NEBULITE_CONSTANTS_H_
