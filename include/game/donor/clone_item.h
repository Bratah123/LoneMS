#ifndef LONEMS_GAME_DONOR_CLONE_ITEM_H_
#define LONEMS_GAME_DONOR_CLONE_ITEM_H_

#include <chrono>
#include <cstdint>

namespace lonems::user {
class User;
}

namespace lonems::game::inventory {
struct InventoryItem;
}

namespace lonems::game::item {
struct ItemSlotBundle;
}

namespace lonems::game::donor {

inline constexpr int32_t kCloneSoda = 2022035;

struct CloneItemState {
  int64_t active_serial = 0;
  int64_t next_expiry = 0;
  int16_t active_position = 0;
  bool migration_pending = false;
  std::chrono::steady_clock::time_point next_migration;
};

[[nodiscard]] bool IsCloneSoda(const item::ItemSlotBundle& bundle);
[[nodiscard]] bool IsCloneSoda(const inventory::InventoryItem& slot);
[[nodiscard]] bool IsCloneSodaAt(const user::User& user, int16_t position);
[[nodiscard]] int64_t CloneRentalExpiry(const user::User& user);
[[nodiscard]] bool BuyCloneSoda(user::User& user, int32_t price,
                                int32_t minutes, bool vote_points);
void ToggleCloneSoda(user::User& user, int16_t position);
void RefreshCloneItem(user::User& user, int64_t now);
void UpdateCloneInventory(user::User& user);
void UpdateCloneItem(user::User& user, int64_t now,
                     std::chrono::steady_clock::time_point clock);

}  // namespace lonems::game::donor

#endif
