#ifndef LONEMS_GAME_CONSTANTS_INSTANCE_DEFENSE_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_INSTANCE_DEFENSE_CONSTANTS_H_

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// CWvsContext::ShowUI 0x16A7650 opens the Eye shop on CField +0x358 == 38
inline constexpr int32_t kDefenseFieldType = 38;

// CField_Defense::Update 0x7E7940 sends 3, CUIFieldItem::OnMouseButton 1
enum class DefenseGameRequestType : uint32_t {
  kBuy = 1,
  kSell = 2,
  kHeartbeat = 3,
};

// LP 215, the first u32 CUIFieldItem::OnPacket 0xF80DC0 reads
enum class DefenseShopResponseType : uint32_t {
  kFailed = 1,
  kUsed = 2,
};

// LP 215 type 1, the u16 CUIFieldItem::OnPacket 0xF80DC0 maps to StringPool
enum class DefenseShopFailCode : uint16_t {
  kCannotPurchase = 5,
  kNotEnoughPoints = 6,
  kAlreadyPossess = 7,
};

// The CUIFieldItem shop items, 2800014 first (CWvsContext::ShowUI 0x16A7650)
inline constexpr int32_t kAnubisEye = 2800014;
inline constexpr int32_t kHorusEye = 2800015;
inline constexpr int32_t kIsisEye = 2800016;
inline constexpr int32_t kOsirisEye = 2800017;
inline constexpr int32_t kRaEye = 2800019;
inline constexpr std::array<int32_t, 5> kDefenseShopItems{
    kAnubisEye, kHorusEye, kIsisEye, kOsirisEye, kRaEye};

// Map.wz 926010100 reactors: the Obelisk and the lane rects CP 674 reports
inline constexpr int32_t kObeliskReactor = 9238000;
inline constexpr int32_t kObeliskDummyReactor = 9239000;
inline constexpr std::string_view kObeliskReactorName = "obelisk";

// The Mob.wz changeableMob_Type of Pharaoh Yeti and Pharaoh Mummy
inline constexpr std::array<std::string_view, 2> kDefenseYetiTypes{
    "pyramidBoss1", "pyramidBoss101"};
inline constexpr std::array<std::string_view, 2> kDefenseMummyTypes{
    "pyramidBoss2", "pyramidBoss102"};

inline constexpr std::string_view kDefenseWaveEffect = "defense/wave/";
inline constexpr std::string_view kDefenseCountEffect = "defense/count";
// StringPool 9577, which no client code shows, so the server sends it
inline constexpr std::string_view kDefenseWaveClearText =
    "You cleared this wave. Prepare yourself for the next wave!";

// The gameplay numbers below are server choices after the GMS wiki
inline constexpr int32_t kDefenseObeliskLife = 20;
// The x of the 9239000 lane portals, whose rects the client reports on touch
inline constexpr int32_t kDefenseLeakX = -634;
inline constexpr std::chrono::milliseconds kDefenseLeakSweep{500};
inline constexpr std::chrono::seconds kDefenseFirstBreak{10};
inline constexpr std::chrono::seconds kDefenseWaveBreak{10};
// Map.wz Effect.img defense/count: 3-2-1 in 23 frames at the default 100 ms
inline constexpr std::chrono::milliseconds kDefenseCountdownLength{2300};
inline constexpr std::chrono::milliseconds kDefenseBuyInterval{200};
inline constexpr int32_t kDefenseKillPoints = 10;
inline constexpr int32_t kDefenseYetiPoints = 50;
inline constexpr int32_t kDefenseMummyPoints = 100;
// Horus, Osiris and Ra land on a Pharaoh Yeti or Mummy on this roll
inline constexpr int32_t kDefenseBossEyeChance = 30;
// Ra takes this percent of a Pharaoh's max HP
inline constexpr int32_t kDefenseRaBossDamagePercent = 10;
// Ra hits the mobs nearest the Obelisk, up to this many
inline constexpr size_t kDefenseRaTargets = 20;
// Isis burns this many permille of the mob's max HP per dot percent
inline constexpr int32_t kDefenseIsisBaseHpPermille = 10;
inline constexpr size_t kMaxDefenseScores = 4;
// Above the largest Map.wz monsterDefense wave of 92 spawns
inline constexpr size_t kMaxDefenseLiveMobs = 128;
// MobStat Stun n, which CMob only tests for nonzero
inline constexpr int32_t kDefenseStunOption = 1;

// QuestEx of the run's last result, per member
inline constexpr uint16_t kDefenseResultQuest = 7240;
inline constexpr uint16_t kDefenseLifeQuest = 7241;

// The Obelisk's reactor state for a life left: 16-20 is 0, 1-5 is 3
[[nodiscard]] constexpr int32_t ObeliskState(const int32_t life) {
  constexpr int32_t kLifePerState = 5;
  constexpr int32_t kLastState = 3;
  if (life <= 0) {
    return kLastState;
  }
  return std::max(kLastState - ((life - 1) / kLifePerState), 0);
}

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_INSTANCE_DEFENSE_CONSTANTS_H_
