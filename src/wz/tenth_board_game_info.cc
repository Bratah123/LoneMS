#include "wz/tenth_board_game_info.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

// CTenthAnniBoardGameDlg::OnCreate 0xD83B90 loads the groups in this order
constexpr std::array<std::string_view, 4> kTenthBoardCellGroups{
    "cell/bottom", "cell/left", "cell/top", "cell/right"};
// uiType 4 is the start corner, bottom/0
constexpr int32_t kTenthBoardStartUiType = 4;

TenthBoardBossEffect LoadTenthBoardBossEffect(const WzProperty node) {
  if (!node.valid()) {
    return {};
  }
  return {.present = true,
          .turn = node.GetInt("turn", 0),
          .value = node["value"].valid() ? node.GetInt("value", 0)
                                         : node.GetInt("damage", 0),
          .target = node.GetInt("target", 0),
          .delay = node.GetInt("delay", 0),
          .count = node.GetInt("count", 0)};
}

TenthBoardCell LoadTenthBoardCell(const WzProperty node) {
  TenthBoardCell cell;
  cell.ui_type = node.GetInt("uiType", 0);
  cell.boss_id = node.GetInt("bossId", 0);
  cell.card_id = node.GetInt("cardId", 0);
  const WzProperty mob = node["mobInfo"];
  const WzProperty area = node["areaInfo"];
  if (cell.ui_type == kTenthBoardStartUiType) {
    cell.kind = TenthBoardCellKind::kStart;
  } else if (mob.valid()) {
    cell.kind = TenthBoardCellKind::kMonster;
  } else if (area.valid()) {
    cell.kind = TenthBoardCellKind::kHeartArea;
  }
  if (mob.valid()) {
    cell.mob_code = mob.GetInt("mobCode", 0);
    cell.no_upgrade = mob.GetInt("noUpgrade", 0) != 0;
    for (size_t level = 0; level < kTenthBoardMobLevels; ++level) {
      const std::string index = std::to_string(level);
      const WzProperty damage = mob["mobDamage" + index];
      if (!damage.valid()) {
        break;
      }
      cell.mob_damage[level] = damage.GetInt();
      cell.tame_damage[level] = mob.GetInt("tameDamage" + index, 0);
      cell.levels = static_cast<uint8_t>(level + 1);
    }
  }
  if (area.valid()) {
    cell.hp_area = area.GetInt("HP_Area", 0);
  }
  cell.heal = LoadTenthBoardBossEffect(node["HealCell"]);
  cell.reserve_damage = LoadTenthBoardBossEffect(node["ReserveDamageCell"]);
  cell.area_damage = LoadTenthBoardBossEffect(node["AreaDamageCell"]);
  cell.teleport = LoadTenthBoardBossEffect(node["TeleportCell"]);
  cell.trap = LoadTenthBoardBossEffect(node["TrapCell"]);
  cell.reserve_area_damage =
      LoadTenthBoardBossEffect(node["ReserveAreaDamageCell"]);
  cell.random_trap = LoadTenthBoardBossEffect(node["RandomTrap"]);
  cell.discount = node["HaveDiscount"].GetInt("value", 0);
  return cell;
}

}  // namespace

TenthBoardGameInfo TenthBoardGameInfo::Load(const WzPackage& etc_wz) {
  TenthBoardGameInfo info;
  const WzProperty image = etc_wz.root()["TenthBoardGameInfo.img"];
  for (const std::string_view group_path : kTenthBoardCellGroups) {
    const WzProperty group = image.Resolve(group_path);
    for (size_t index = 0; info.loaded_cells_ < kTenthBoardCellCount; ++index) {
      const WzProperty node = group[std::to_string(index)];
      if (!node.valid()) {
        break;
      }
      info.cells_[info.loaded_cells_++] = LoadTenthBoardCell(node);
    }
  }
  const WzProperty etc = image["etc"];
  info.etc_ = {
      .hp = etc.GetInt("HP", 0),
      .take_over_rate = etc["takeOverRate"].GetDouble(),
      .pay = etc.GetInt("pay", 0),
      .max_double = etc.GetInt("maxDouble", 0),
      .time_limit_to_dice = etc.GetInt("timeLimitToDice", 0),
      .time_limit_to_tame = etc.GetInt("timeLimitToTame", 0),
      .time_limit_to_select_cell = etc.GetInt("timeLimitToSelectCell", 0),
      .click_check = etc.GetInt("clickCheck", 0)};
  return info;
}

const TenthBoardGameInfo& TenthBoardGameInfo::Get() {
  return GameData::Get().tenth_board_game_info();
}

}  // namespace lonems::wz
