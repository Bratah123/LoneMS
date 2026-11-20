#ifndef LONEMS_WZ_COMMERCE_INFO_H_
#define LONEMS_WZ_COMMERCE_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace lonems::wz {

class WzPackage;

// CommerceInfo_ParseGoodsType 0x940D60 -> CommerceInfo goods +4
enum class CommerceGoodsType : uint8_t {
  kNormal = 0,
  kSpecial = 1,
  kQuest = 2,
  kRare = 3,
};

struct CommerceTimeAdvance {
  int32_t percent = 0;
  int32_t bonus = 0;
};

struct CommerceItemAdvance {
  int32_t item_id = 0;
  int32_t percent = 0;
};

// Etc/commerce.img/local/<key>
struct CommerceLocal {
  uint8_t key = 0;
  std::string title;
  int32_t time_sec = 0;
  int32_t energy = 0;
  std::span<const int32_t> mobs;
  // Ascending by percent
  std::span<const CommerceTimeAdvance> time_advances;
  std::span<const CommerceItemAdvance> item_advances;
  // A local with no active node needs no license
  bool has_active = false;
  int32_t license_coin = 0;
  std::optional<uint8_t> required_destination;
  int32_t required_voyages = 0;
};

struct CommerceVesselLevel {
  int32_t cargo = 0;
  // The EXP that reaches this level from the one below, 0 for level 1
  int32_t sailing_exp = 0;
};

inline constexpr size_t kCommerceVesselSkillCount = 3;
inline constexpr size_t kCommerceVesselLevelCount = 10;

// Etc/commerce.img/vessel/<rank>
struct CommerceVessel {
  uint8_t rank = 0;
  std::string name;
  int32_t energy = 0;
  int32_t pad = 0;
  // Denaros to upgrade into this rank, 0 for the starting rank
  int32_t coin = 0;
  // 80011001-80011003 marked "able"
  std::array<bool, kCommerceVesselSkillCount> skills{};
  // Index 0 is level 1
  std::array<CommerceVesselLevel, kCommerceVesselLevelCount> levels{};
  int32_t level_count = 0;

  [[nodiscard]] const CommerceVesselLevel* Level(int32_t level) const;
};

// Item.wz/Install/0310.img/<id>/info/commerce
struct CommerceGoods {
  int32_t item_id = 0;
  CommerceGoodsType type = CommerceGoodsType::kNormal;
  int32_t coin_price = 0;
  int32_t day_quantity = 0;
  // Destination keys, unset when the goods sail anywhere
  std::optional<uint8_t> spot;
  std::optional<uint8_t> open_location;
  int32_t quest_id = 0;
};

// Item.wz/Install/0310.img/<id>/info/spec of a VesselUI enhancement
struct CommerceShipGear {
  int32_t item_id = 0;
  int32_t power_up = 0;
  int32_t cooltime_down = 0;
  int32_t attack_count_up = 0;
};

struct CommerceTransferItem {
  int32_t item_id = 0;
  int32_t prop = 0;
};

// Etc/ItemOptionTransfer.img
struct CommerceTransfer {
  // Sorted
  std::vector<int32_t> targets;
  int32_t npc_cost = 0;
  int32_t npc_prop = 0;
  std::vector<CommerceTransferItem> items;

  [[nodiscard]] bool IsTarget(int32_t item_id) const;
  [[nodiscard]] const CommerceTransferItem* FindItem(int32_t item_id) const;
};

inline constexpr size_t kCommerceActionBarSkillMax = 3;

// Etc/ActionBar.img/ActionBar/<id> with a voyage field type
struct CommerceActionBar {
  int32_t bar_id = 0;
  int32_t field_type = 0;
  std::array<int32_t, kCommerceActionBarSkillMax> skills{};
  size_t skill_count = 0;

  [[nodiscard]] std::span<const int32_t> skill_ids() const {
    return std::span(skills).first(skill_count);
  }
  [[nodiscard]] bool HasSkill(int32_t skill_id) const;
};

// CommerceInfo::GetLocalInfo 0x619BF0, GetVesselInfo 0x619320 and the goods
class CommerceInfo {
 public:
  [[nodiscard]] static CommerceInfo Load(const WzPackage& etc_wz,
                                         const WzPackage& item_wz);
  [[nodiscard]] static const CommerceInfo& Get();

  [[nodiscard]] const CommerceLocal* FindLocal(int32_t key) const;
  [[nodiscard]] std::span<const CommerceLocal> locals() const {
    return locals_;
  }
  [[nodiscard]] const CommerceVessel* FindVessel(int32_t rank) const;
  [[nodiscard]] std::span<const CommerceVessel> vessels() const {
    return vessels_;
  }
  [[nodiscard]] const CommerceGoods* FindGoods(int32_t item_id) const;
  [[nodiscard]] std::span<const CommerceGoods> goods() const { return goods_; }
  [[nodiscard]] const CommerceShipGear* FindShipGear(int32_t item_id) const;
  [[nodiscard]] std::span<const CommerceShipGear> ship_gear() const {
    return ship_gear_;
  }
  [[nodiscard]] const CommerceTransfer& transfer() const { return transfer_; }
  [[nodiscard]] const CommerceActionBar* FindActionBar(int32_t bar_id) const;
  [[nodiscard]] std::span<const CommerceActionBar> action_bars() const {
    return action_bars_;
  }

 private:
  // Sorted by key
  std::vector<CommerceLocal> locals_;
  std::vector<int32_t> local_mobs_;
  std::vector<CommerceTimeAdvance> time_advances_;
  std::vector<CommerceItemAdvance> item_advances_;
  // Indexed by rank
  std::vector<CommerceVessel> vessels_;
  // Sorted by item id
  std::vector<CommerceGoods> goods_;
  std::vector<CommerceShipGear> ship_gear_;
  CommerceTransfer transfer_;
  // Sorted by bar id
  std::vector<CommerceActionBar> action_bars_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_COMMERCE_INFO_H_
