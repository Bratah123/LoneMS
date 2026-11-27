#ifndef LONEMS_GAME_ITEM_LOTTERY_ITEM_H_
#define LONEMS_GAME_ITEM_LOTTERY_ITEM_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::item {

inline constexpr int32_t kMysteryRecipe = 2028062;
inline constexpr size_t kMaxLotteryEntries = 64;
inline constexpr size_t kMaxLotteryLevels = 8;
inline constexpr int32_t kMaxLotteryRange = 64;
inline constexpr int32_t kMaxLotteryWeight = 1000000;

// One row of a box table a script declared
struct LotteryEntry {
  // A uniform pick of an id in item_id..last_item_id
  int32_t item_id = 0;
  int32_t last_item_id = 0;
  int32_t count = 1;
  int32_t weight = 0;
  // A fix-level equip's level n weighs level_weights[n - 1]
  std::array<int32_t, kMaxLotteryLevels> level_weights{};
  size_t level_count = 0;
};

// The box LP 665 opened a window for, until its CP 263 result request
struct PendingLottery {
  int16_t position = 0;
  int32_t item_id = 0;
  std::vector<LotteryEntry> entries;
};

// CWvsContext::SendLotteryItemUseRequest 0x167A940
struct LotteryItemUseRequest {
  int16_t position = 0;
  int32_t item_id = 0;
  bool from_dialog = false;
  bool start = false;
};

// UI/UIWindow4.img/aliciasBox/EffectResult/<n>, which one the server picks
enum class LotteryUiResultTier : uint8_t {
  kCommon = 1,
  kRare = 2,
  kTop = 3,
};

// True: run the box's script, then FinishLotteryWindow. Else it unlocked
[[nodiscard]] bool OnLotteryItemUseRequest(
    user::User& user, const LotteryItemUseRequest& request);
// LP 665 with the script's table and the unlock, else the refusal line
[[nodiscard]] bool OpenLotteryWindow(user::User& user, int16_t position,
                                     int32_t item_id,
                                     std::vector<LotteryEntry> entries);
// After the box's script: unlocks the client when it opened no window
void FinishLotteryWindow(user::User& user,
                         const LotteryItemUseRequest& request);
// A CP 263 that did not decode: the unlock, and the pending box forgotten
void RefuseLotteryItemUse(user::User& user);

// Alicia's Ring Box of rank 1-10, 0 for another rank
[[nodiscard]] int32_t RingBoxItemOfRank(int32_t rank);
// One box into the bag: the refusal line, else nullopt
[[nodiscard]] std::optional<std::string> GiveRingBox(user::User& user,
                                                     int32_t item_id);

// The worn Tower Boost Ring's 80000304 level, 0 without one
[[nodiscard]] int32_t TowerBoostLevel(const user::User& user);
// Points of a boost floor with the ring's Skill.wz x percent added
[[nodiscard]] int64_t ApplyTowerBoost(const user::User& user, int64_t points);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_LOTTERY_ITEM_H_
