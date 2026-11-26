#ifndef LONEMS_WZ_ITEM_POT_LIFE_INFO_H_
#define LONEMS_WZ_ITEM_POT_LIFE_INFO_H_

#include <cstdint>
#include <span>
#include <vector>

#include "wz/wz_package.h"

namespace lonems::wz {

// is_itempot_lifetype 0x63CFE0 tests info/type == 1
enum class ItemPotLifeType : int32_t {
  kLife = 1,
  kBuff = 2,
};

// LifeInfo +88..+104: a functional pot's info/subInfo
struct ItemPotSubInfo {
  int32_t direction = -1;
  int32_t add_sleep = 0;
  int32_t wake_up = 0;
  int32_t emergency_food = 0;
  int32_t add_friendly = 0;
};

// CItemPotLifeInfoForClient::LifeInfo, one Etc/ItemPotLifeInfo.img entry
struct ItemPotLife {
  int32_t life_id = 0;
  ItemPotLifeType type = ItemPotLifeType::kLife;
  // info/counsumeItem, the 244 item that plants it
  int32_t consume_item_id = 0;
  // The last level/<n> stage
  uint8_t max_level = 0;
  ItemPotSubInfo sub_info;

  [[nodiscard]] bool life() const { return type == ItemPotLifeType::kLife; }
};

// CItemPotLifeInfoForClient::LoadItemPotLifeInfo 0x9A4F80, sorted by life id
class ItemPotLifeInfo {
 public:
  [[nodiscard]] static ItemPotLifeInfo Load(const WzPackage& etc_wz);
  [[nodiscard]] static const ItemPotLifeInfo& Get();

  // CItemPotLifeInfoForClient::GetItemPotLifeInfo 0x6DB4E0
  [[nodiscard]] const ItemPotLife* Find(int32_t life_id) const;
  [[nodiscard]] std::span<const ItemPotLife> lives() const { return lives_; }

 private:
  std::vector<ItemPotLife> lives_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_ITEM_POT_LIFE_INFO_H_
