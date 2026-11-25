#ifndef LONEMS_WZ_TENTH_BOARD_GAME_INFO_H_
#define LONEMS_WZ_TENTH_BOARD_GAME_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace lonems::wz {

class WzPackage;

// CTenthAnniBoardGameDlg::OnCreate 0xD83B90 builds a CTABG_Cell array of 30
inline constexpr size_t kTenthBoardCellCount = 30;
// mobInfo/mobDamage0..3 and tameDamage0..3, one per reinforce level
inline constexpr size_t kTenthBoardMobLevels = 4;

enum class TenthBoardCellKind : uint8_t {
  kStart,
  kMonster,
  kHeartArea,
  kSpecialCard,
};

// One boss node of a cell (HealCell, TrapCell, ...): who must land to fire it
struct TenthBoardBossEffect {
  bool present = false;
  // 1 when the owner lands, 2 when another player lands
  int32_t turn = 0;
  // value, or damage in AreaDamageCell
  int32_t value = 0;
  // HealCell: 0 heals the visitor, 1 the owner
  int32_t target = 0;
  int32_t delay = 0;
  int32_t count = 0;
};

// Etc/TenthBoardGameInfo.img/cell/<group>/<n>
struct TenthBoardCell {
  int32_t ui_type = 0;
  TenthBoardCellKind kind = TenthBoardCellKind::kSpecialCard;
  int32_t mob_code = 0;
  std::array<int32_t, kTenthBoardMobLevels> mob_damage{};
  std::array<int32_t, kTenthBoardMobLevels> tame_damage{};
  // How many mobDamageN levels the cell defines, 1 for the boss cells
  uint8_t levels = 0;
  bool no_upgrade = false;
  int32_t boss_id = 0;
  int32_t card_id = 0;
  // areaInfo/HP_Area: hearts gained or lost on landing
  int32_t hp_area = 0;
  TenthBoardBossEffect heal;
  TenthBoardBossEffect reserve_damage;
  TenthBoardBossEffect area_damage;
  TenthBoardBossEffect teleport;
  TenthBoardBossEffect trap;
  TenthBoardBossEffect reserve_area_damage;
  TenthBoardBossEffect random_trap;
  // HaveDiscount/value: percent off the owner's costs
  int32_t discount = 0;
};

// Etc/TenthBoardGameInfo.img/etc
struct TenthBoardEtc {
  int32_t hp = 0;
  double take_over_rate = 0;
  int32_t pay = 0;
  int32_t max_double = 0;
  int32_t time_limit_to_dice = 0;
  int32_t time_limit_to_tame = 0;
  int32_t time_limit_to_select_cell = 0;
  int32_t click_check = 0;
};

// Etc/TenthBoardGameInfo.img, the Star Monsteropoly board
class TenthBoardGameInfo {
 public:
  [[nodiscard]] static TenthBoardGameInfo Load(const WzPackage& etc_wz);
  [[nodiscard]] static const TenthBoardGameInfo& Get();

  // Board index order: bottom 0..9, left 10..14, top 15..24, right 25..29
  [[nodiscard]] std::span<const TenthBoardCell, kTenthBoardCellCount> cells()
      const {
    return cells_;
  }
  [[nodiscard]] const TenthBoardEtc& etc() const { return etc_; }
  // Cells the loader filled, kTenthBoardCellCount for a complete board
  [[nodiscard]] size_t loaded_cells() const { return loaded_cells_; }

 private:
  std::array<TenthBoardCell, kTenthBoardCellCount> cells_{};
  TenthBoardEtc etc_;
  size_t loaded_cells_ = 0;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_TENTH_BOARD_GAME_INFO_H_
