#include "game/commerce/commerce.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/instance/commerce_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/voyage/voyage.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_slot.h"
#include "game/quest/quest_demand.h"
#include "net/packets/wvs_context/commerce_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/script/user_conversation.h"
#include "user/social/user_party.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/find.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/commerce_info.h"

namespace lonems::game::commerce {

namespace {

namespace commerce_packets = net::packets::wvs_context;
using character::VoyageSettlementState;
using inventory::InventoryType;

// CharacterData::Decode reads a nonzero byte as a present vessel
constexpr uint8_t kVoyageVesselPresent = 1;
constexpr uint32_t kVesselRankFirstLevel = 1;
// One plan add stays free for the Denaros a receipt also owes
constexpr size_t kMaxClaimItemLines =
    std::min(constants::kMaxSettlementItems, inventory::kMaxPlanRequests - 1);

constexpr std::array kCommerceClaimFields = {
    constants::kTradingPostField, constants::kMerchantUnionDockField};

int32_t CommerceFieldId(const user::User& user) {
  return user.in_field() ? user.field()->field_id() : 0;
}

bool IsSoloVoyageDestination(const uint8_t destination) {
  return std::ranges::contains(constants::kSoloVoyageRoutes, destination,
                               &constants::VoyageRoute::destination);
}

const character::VoyageLicense* FindVoyageLicense(
    const character::CharacterData& character, const uint8_t destination) {
  const std::vector<character::VoyageLicense>& licenses =
      character.records().voyage_licenses;
  return util::FindPtr(licenses, destination,
                       &character::VoyageLicense::destination);
}

const character::VoyageRecord* FindVoyageRecord(
    const character::CharacterData& character, const int32_t item_id) {
  const std::vector<character::VoyageRecord>& records =
      character.records().voyage_records;
  const auto found = std::ranges::find(records, static_cast<uint32_t>(item_id),
                                       &character::VoyageRecord::item_id);
  return found != records.end() ? &*found : nullptr;
}

int32_t CountHoldItem(const character::CharacterData& character,
                      const int16_t first, const int16_t last,
                      const int32_t item_id) {
  const inventory::Inventory& install =
      character.inventory(InventoryType::kInstall);
  int32_t count = 0;
  for (int16_t position = first; position <= last; ++position) {
    const inventory::InventoryItem* slot = install.Find(position);
    if (slot != nullptr && install.held(position) == 0 &&
        item::Base(slot->item).item_id == item_id) {
      count += item::SlotNumber(slot->item);
    }
  }
  return count;
}

// Install positions past the slot count, which PlanBuilder never walks
bool PushHoldRemoval(const character::CharacterData& character,
                     inventory::InventoryChange& change, const int16_t first,
                     const int16_t last, const int32_t item_id,
                     const int32_t count) {
  const inventory::Inventory& install =
      character.inventory(InventoryType::kInstall);
  int32_t remaining = count;
  for (int16_t position = first; position <= last && remaining > 0;
       ++position) {
    const inventory::InventoryItem* slot = install.Find(position);
    if (slot == nullptr || install.held(position) != 0 ||
        item::Base(slot->item).item_id != item_id) {
      continue;
    }
    const int32_t number = item::SlotNumber(slot->item);
    const int32_t take = std::min(number, remaining);
    remaining -= take;
    inventory::InventoryOperation operation{
        .type = inventory::InventoryOperationType::kRemove,
        .tab = InventoryType::kInstall,
        .position = position};
    if (number > take) {
      operation.type = inventory::InventoryOperationType::kUpdateQuantity;
      operation.value = number - take;
    }
    if (!change.Push(operation)) {
      return false;
    }
  }
  return remaining == 0;
}

std::optional<CommerceRefusal> PlanRefusal(
    const inventory::InventoryError error) {
  return error == inventory::InventoryError::kServerBusy
             ? CommerceRefusal::kBusy
             : CommerceRefusal::kInventoryFull;
}

void ClearCommerceTutorialStep(user::User& user) {
  if (user.character_data()
          .GetQuestEx(constants::kCommerceTutorialRecord,
                      constants::kCommerceTutorialStepKey)
          .empty()) {
    return;
  }
  user.quests().SetQuestEx(constants::kCommerceTutorialRecord,
                           constants::kCommerceTutorialStepKey, "");
}

void RefundUnderwaySettlement(user::User& user, const std::string_view why) {
  character::CharacterData& character = user.mutable_character_data();
  character::VoyageSettlement& settlement =
      character.mutable_ex().voyage_settlement;
  settlement.denaro_due = settlement.paid_principal;
  settlement.meso_due = 0;
  settlement.character_exp_due = 0;
  settlement.state = std::to_underlying(settlement.denaro_due > 0
                                            ? VoyageSettlementState::kPayable
                                            : VoyageSettlementState::kNone);
  character.mutable_records().voyage_settlement_items.clear();
  user.MarkDirty();
  util::LogInfo("[Commerce] {} voyage to {} refunded {} Denaros: {}",
                user.character_id(), settlement.destination,
                settlement.denaro_due, why);
}

std::optional<CommerceRefusal> GrantStarterVessel(user::User& user,
                                                  const int64_t now_ms) {
  const wz::CommerceVessel* data =
      wz::CommerceInfo::Get().FindVessel(constants::kStarterVesselRank);
  if (data == nullptr) {
    util::LogError("[Commerce] commerce.img has no vessel rank {}",
                   constants::kStarterVesselRank);
    return CommerceRefusal::kUnavailable;
  }
  inventory::PlanBuilder plan(user.character_data());
  plan.Add(constants::kDenaroItemId, constants::kStarterDenaros, 0);
  const std::expected<inventory::InventoryChange, inventory::InventoryError>
      change = plan.Finish(user.inventory().available_item_sns());
  if (!change) {
    util::LogInfo(
        "[Commerce] {} starter vessel refused: the Denaros do not fit",
        user.character_id());
    return PlanRefusal(change.error());
  }
  user.inventory().ApplyInventoryChange(*change, false);
  character::CharacterDataEx& ex = user.mutable_character_data().mutable_ex();
  ex.voyage_vessel = character::VoyageVessel{
      .has_vessel = kVoyageVesselPresent,
      .rank = constants::kStarterVesselRank,
      .level = constants::kStarterVesselLevel,
      .exp = 0,
      .energy = static_cast<uint32_t>(std::max(data->energy, 0)),
      .unknown_time = 0};
  ex.voyage_trade_day = util::PacificCivilDate(now_ms);
  user.MarkDirty();
  util::LogInfo("[Commerce] {} got the starter vessel and {} Denaros",
                user.character_id(), constants::kStarterDenaros);
  return std::nullopt;
}

struct ShipmentPlan {
  field::SoloVoyageDeparture departure;
  inventory::InventoryChange change;
  int32_t energy = 0;
};

std::expected<ShipmentPlan, std::string_view> PlanShipment(
    const user::User& user, const ShipmentRequest& request) {
  const character::CharacterData& character = user.character_data();
  const character::VoyageVessel& vessel = character.ex().voyage_vessel;
  if (request.tutorial) {
    return std::unexpected("the tutorial flag is set");
  }
  if (vessel.has_vessel == 0) {
    return std::unexpected("no vessel");
  }
  if (HasOpenSettlement(user)) {
    return std::unexpected("a receipt is open");
  }
  const wz::CommerceInfo& info = wz::CommerceInfo::Get();
  const wz::CommerceLocal* local = info.FindLocal(request.destination);
  if (!IsSoloVoyageDestination(request.destination) || local == nullptr) {
    return std::unexpected("unknown destination");
  }
  if (GetLicenseUnlockState(character, request.destination) !=
      LicenseUnlockState::kAvailable) {
    return std::unexpected("no license for the destination");
  }
  if (std::cmp_less(vessel.energy, local->energy)) {
    return std::unexpected("not enough energy");
  }
  ShipmentPlan plan;
  Cargo& cargo = plan.departure.cargo;
  int64_t units = 0;
  for (const ShipmentLine& row : request.rows()) {
    if (row.count <= 0) {
      return std::unexpected("a row has no quantity");
    }
    if (std::ranges::contains(cargo.rows(), row.item_id, &CargoLine::item_id)) {
      return std::unexpected("a good is listed twice");
    }
    const wz::CommerceGoods* goods = info.FindGoods(row.item_id);
    if (goods == nullptr) {
      return std::unexpected("not a trade good");
    }
    units += row.count;
    if (goods->type == wz::CommerceGoodsType::kRare) {
      if (CountHoldItem(character, constants::kCargoHoldSlotFirst,
                        constants::kCargoHoldSlotLast,
                        row.item_id) < row.count) {
        return std::unexpected("rare cargo is not in the goods hold");
      }
    } else {
      if (goods->spot && *goods->spot != request.destination) {
        return std::unexpected("the good sells at another destination");
      }
      if (goods->open_location &&
          GetLicenseUnlockState(character, *goods->open_location) !=
              LicenseUnlockState::kAvailable) {
        return std::unexpected("the good needs another license");
      }
      if (goods->quest_id != 0 &&
          (!std::in_range<uint16_t>(goods->quest_id) ||
           quest::GetQuestState(character,
                                static_cast<uint16_t>(goods->quest_id)) !=
               quest::QuestState::kPerform)) {
        return std::unexpected("the good's quest is not in progress");
      }
      const character::VoyageRecord* record =
          FindVoyageRecord(character, row.item_id);
      const int64_t bought = record != nullptr ? record->count : 0;
      if (bought + row.count > goods->day_quantity) {
        return std::unexpected("past the daily quantity");
      }
    }
    cargo.lines[cargo.line_count++] = {.item_id = row.item_id,
                                       .count = row.count,
                                       .type = goods->type,
                                       .unit_price = goods->coin_price};
  }
  if (cargo.line_count == 0) {
    return std::unexpected("no cargo");
  }
  if (units > GetCargoCapacity(vessel)) {
    return std::unexpected("past the vessel's cargo");
  }
  const int64_t principal = cargo.Principal();
  if (principal < 0 || !std::in_range<int32_t>(principal)) {
    return std::unexpected("a bad principal");
  }
  inventory::PlanBuilder builder(character);
  if (principal > 0) {
    builder.Remove(constants::kDenaroItemId, static_cast<int32_t>(principal));
  }
  std::expected<inventory::InventoryChange, inventory::InventoryError> change =
      builder.Finish(user.inventory().available_item_sns());
  if (!change) {
    return std::unexpected(change.error() ==
                                   inventory::InventoryError::kNotEnoughItems
                               ? "not enough Denaros"
                               : "the Denaro plan failed");
  }
  for (const CargoLine& line : cargo.rows()) {
    if (line.type == wz::CommerceGoodsType::kRare &&
        !PushHoldRemoval(character, *change, constants::kCargoHoldSlotFirst,
                         constants::kCargoHoldSlotLast, line.item_id,
                         line.count)) {
      return std::unexpected("the rare cargo plan failed");
    }
  }
  plan.departure.loadout = ReadShipLoadout(character);
  for (size_t i = 0; i < plan.departure.loadout.gear_item_ids.size(); ++i) {
    const int32_t gear_id = plan.departure.loadout.gear_item_ids[i];
    const auto position =
        static_cast<int16_t>(constants::kVesselGearSlotFirst + i);
    if (gear_id != 0 &&
        !PushHoldRemoval(character, *change, position, position, gear_id, 1)) {
      return std::unexpected("the ship gear plan failed");
    }
  }
  plan.departure.destination = request.destination;
  plan.departure.vessel_rank = vessel.rank;
  plan.departure.paid_principal = static_cast<uint32_t>(principal);
  plan.change = *change;
  plan.energy = local->energy;
  return plan;
}

void RecordGoodsBought(character::CharacterData& character, const Cargo& cargo,
                       const int64_t now_ms) {
  std::vector<character::VoyageRecord>& records =
      character.mutable_records().voyage_records;
  for (const CargoLine& line : cargo.rows()) {
    if (line.type == wz::CommerceGoodsType::kRare) {
      continue;
    }
    const auto item_id = static_cast<uint32_t>(line.item_id);
    const auto found =
        std::ranges::find(records, item_id, &character::VoyageRecord::item_id);
    if (found != records.end()) {
      found->count += static_cast<uint32_t>(line.count);
      found->recorded_at = now_ms;
      continue;
    }
    records.push_back({.seq = 0,
                       .item_id = item_id,
                       .count = static_cast<uint32_t>(line.count),
                       .recorded_at = now_ms});
  }
  character::Renumber(records);
}

void StoreSettlementItems(user::User& user,
                          const std::span<const VoyagePrizeItem> items) {
  std::vector<character::VoyageSettlementItem>& stored =
      user.mutable_character_data().mutable_records().voyage_settlement_items;
  stored.clear();
  for (const VoyagePrizeItem& prize : items) {
    if (prize.item_id <= 0 || prize.quantity <= 0) {
      continue;
    }
    const auto item_id = static_cast<uint32_t>(prize.item_id);
    const auto found = std::ranges::find(
        stored, item_id, &character::VoyageSettlementItem::item_id);
    if (found != stored.end()) {
      found->quantity = static_cast<uint32_t>(
          std::min<int64_t>(int64_t{found->quantity} + prize.quantity,
                            std::numeric_limits<int32_t>::max()));
      continue;
    }
    if (stored.size() == kMaxClaimItemLines) {
      util::LogError("[Commerce] {} receipt dropped item {} x{}: {} lines",
                     user.character_id(), prize.item_id, prize.quantity,
                     kMaxClaimItemLines);
      continue;
    }
    stored.push_back({.seq = 0,
                      .item_id = item_id,
                      .quantity = static_cast<uint32_t>(prize.quantity)});
  }
  character::Renumber(stored);
}

uint32_t CountSoloCompletion(user::User& user, const uint8_t destination) {
  std::vector<character::VoyageLicense>& licenses =
      user.mutable_character_data().mutable_records().voyage_licenses;
  auto found = std::ranges::find(licenses, destination,
                                 &character::VoyageLicense::destination);
  if (found == licenses.end()) {
    licenses.push_back({.seq = 0,
                        .destination = destination,
                        .voyage_count = 0,
                        .unknown_value2 = 0});
    character::Renumber(licenses);
    found = std::ranges::find(licenses, destination,
                              &character::VoyageLicense::destination);
  }
  if (std::cmp_less(found->voyage_count, std::numeric_limits<int32_t>::max())) {
    ++found->voyage_count;
  }
  user.socket().SendPacket(
      commerce_packets::CommerciLicenseCount(destination, found->voyage_count));
  return found->voyage_count;
}

}  // namespace

int32_t Cargo::Units() const {
  int32_t units = 0;
  for (const CargoLine& line : rows()) {
    units += line.count;
  }
  return units;
}

int64_t Cargo::Principal() const {
  int64_t principal = 0;
  for (const CargoLine& line : rows()) {
    if (line.type != wz::CommerceGoodsType::kRare) {
      principal += int64_t{line.unit_price} * line.count;
    }
  }
  return principal;
}

std::string_view CommerceRefusalMessage(const CommerceRefusal refusal) {
  switch (refusal) {
    case CommerceRefusal::kWrongPlace:
      return "You cannot do that here.";
    case CommerceRefusal::kNoVessel:
      return "You do not have a Voyage Vessel yet.";
    case CommerceRefusal::kBusy:
      return "Please try again in a moment.";
    case CommerceRefusal::kInventoryFull:
      return "Please make room in your inventory and try again.";
    case CommerceRefusal::kReceiptPending:
      return "Please collect the proceeds of your last voyage first.";
    case CommerceRefusal::kNothingToClaim:
      return "You have no voyage proceeds to collect.";
    case CommerceRefusal::kVoyageUnderway:
      return "Your voyage is still underway.";
    case CommerceRefusal::kNotInVoyage:
      return "You are not on a voyage.";
    case CommerceRefusal::kNotLeader:
      return "Only the party leader can set sail.";
    case CommerceRefusal::kPartySize:
      return "A Merchant Union voyage needs a party of exactly three.";
    case CommerceRefusal::kPartyMember:
      return "Every party member must be here and ready to sail.";
    case CommerceRefusal::kNoLicense:
      return "You need the Herb Town Voyage License.";
    case CommerceRefusal::kNoStartsLeft:
      return "You have used all of today's Merchant Union voyages.";
    case CommerceRefusal::kUnavailable:
      return "Trade voyages are not available right now.";
    case CommerceRefusal::kMesoFull:
      return "You cannot hold any more mesos.";
  }
  return "You cannot do that right now.";
}

// CommerceInfo::GetLicenseUnlockState 0x619CF0
LicenseUnlockState GetLicenseUnlockState(
    const character::CharacterData& character, const uint8_t destination) {
  if (destination == constants::kDolceDestination) {
    return LicenseUnlockState::kAvailable;
  }
  if (FindVoyageLicense(character, destination) != nullptr) {
    return LicenseUnlockState::kAvailable;
  }
  const wz::CommerceLocal* local =
      wz::CommerceInfo::Get().FindLocal(destination);
  if (local == nullptr) {
    return LicenseUnlockState::kNoData;
  }
  if (local->required_destination &&
      std::cmp_less(GetVoyageCount(character, *local->required_destination),
                    local->required_voyages)) {
    return LicenseUnlockState::kLocked;
  }
  return LicenseUnlockState::kPurchasable;
}

uint32_t GetVoyageCount(const character::CharacterData& character,
                        const uint8_t destination) {
  const character::VoyageLicense* license =
      FindVoyageLicense(character, destination);
  return license != nullptr ? license->voyage_count : 0;
}

int32_t GetDenaroCount(const character::CharacterData& character) {
  return inventory::GetItemCount(character, constants::kDenaroItemId);
}

ShipLoadout ReadShipLoadout(const character::CharacterData& character) {
  const inventory::Inventory& install =
      character.inventory(InventoryType::kInstall);
  const wz::CommerceInfo& info = wz::CommerceInfo::Get();
  ShipLoadout loadout;
  for (size_t i = 0; i < loadout.gear_item_ids.size(); ++i) {
    const inventory::InventoryItem* slot =
        install.Find(static_cast<int16_t>(constants::kVesselGearSlotFirst + i));
    if (slot == nullptr) {
      continue;
    }
    const int32_t item_id = item::Base(slot->item).item_id;
    const wz::CommerceShipGear* gear = info.FindShipGear(item_id);
    if (gear == nullptr) {
      continue;
    }
    loadout.gear_item_ids[i] = item_id;
    loadout.power_up += gear->power_up;
    loadout.cooltime_down += gear->cooltime_down;
    loadout.attack_count_up += gear->attack_count_up;
  }
  return loadout;
}

int32_t GetCargoCapacity(const character::VoyageVessel& vessel) {
  const wz::CommerceVessel* data =
      wz::CommerceInfo::Get().FindVessel(vessel.rank);
  if (vessel.has_vessel == 0 || data == nullptr ||
      !std::in_range<int32_t>(vessel.level)) {
    return 0;
  }
  const wz::CommerceVesselLevel* level =
      data->Level(static_cast<int32_t>(vessel.level));
  return level != nullptr ? level->cargo : 0;
}

int32_t ShortenedPercent(const int64_t shortened_ms, const int64_t nominal_ms) {
  if (shortened_ms <= 0 || nominal_ms <= 0) {
    return 0;
  }
  return static_cast<int32_t>(
      std::min(shortened_ms * util::kPercent / nominal_ms, util::kPercent));
}

int32_t GetTimeBonus(const wz::CommerceLocal& local,
                     const int32_t shortened_percent) {
  int32_t bonus = 0;
  for (const wz::CommerceTimeAdvance& advance : local.time_advances) {
    if (advance.percent <= shortened_percent) {
      bonus = advance.bonus;
    }
  }
  return bonus;
}

VoyagePayout ComputeVoyagePayout(const wz::CommerceLocal& local,
                                 const Cargo& cargo,
                                 const int32_t shortened_percent) {
  int64_t hundredths = 0;
  for (const CargoLine& line : cargo.rows()) {
    const int64_t value = int64_t{line.unit_price} * line.count;
    if (line.type == wz::CommerceGoodsType::kRare) {
      hundredths += value * util::kPercent;
      continue;
    }
    int32_t margin = kDefaultGoodsMarginPercent;
    if (line.type == wz::CommerceGoodsType::kSpecial) {
      const auto advance = std::ranges::find(local.item_advances, line.item_id,
                                             &wz::CommerceItemAdvance::item_id);
      if (advance != local.item_advances.end()) {
        margin = advance->percent;
      }
    }
    hundredths += value * margin;
  }
  const auto clamp = [](const int64_t value) {
    return static_cast<uint32_t>(
        std::clamp<int64_t>(value, 0, std::numeric_limits<int32_t>::max()));
  };
  return VoyagePayout{
      .principal = clamp(cargo.Principal()),
      .earned = clamp(hundredths / util::kPercent),
      .time_bonus = clamp(GetTimeBonus(local, shortened_percent))};
}

void GainVesselExp(character::VoyageVessel& vessel,
                   const wz::CommerceVessel& data, const int64_t exp) {
  if (exp <= 0) {
    return;
  }
  if (std::cmp_greater_equal(vessel.level, data.level_count)) {
    vessel.exp = 0;
    return;
  }
  const wz::CommerceVesselLevel* next =
      data.Level(static_cast<int32_t>(vessel.level) + 1);
  if (next == nullptr) {
    vessel.exp = 0;
    return;
  }
  const int64_t total = int64_t{vessel.exp} + exp;
  if (total >= next->sailing_exp) {
    ++vessel.level;
    vessel.exp = 0;
    return;
  }
  vessel.exp = static_cast<uint32_t>(total);
}

std::optional<CommerceRefusal> OpenCommerce(user::User& user) {
  if (CommerceFieldId(user) != constants::kTradingPostField) {
    return CommerceRefusal::kWrongPlace;
  }
  if (field::IsInVoyage(user)) {
    return CommerceRefusal::kVoyageUnderway;
  }
  const int64_t now = util::NowUnixMillis();
  RecoverStaleSettlement(user);
  if (HasOpenSettlement(user)) {
    return CommerceRefusal::kReceiptPending;
  }
  if (user.character_data().ex().voyage_vessel.has_vessel == 0) {
    if (const std::optional<CommerceRefusal> refusal =
            GrantStarterVessel(user, now)) {
      return refusal;
    }
  }
  ClearCommerceTutorialStep(user);
  ApplyTradeDayReset(user, now);
  user.socket().SendPacket(commerce_packets::CommerciVesselSet(
      user.character_data().ex().voyage_vessel));
  std::ignore = user.conversation().OpenUI(constants::kCommerceUi);
  return std::nullopt;
}

std::optional<CommerceRefusal> OpenVessel(user::User& user) {
  if (user.character_data().ex().voyage_vessel.has_vessel == 0) {
    return CommerceRefusal::kNoVessel;
  }
  std::ignore = user.conversation().OpenUI(constants::kVesselUi);
  return std::nullopt;
}

void ApplyTradeDayReset(user::User& user, const int64_t now_ms) {
  character::CharacterData& character = user.mutable_character_data();
  character::CharacterDataEx& ex = character.mutable_ex();
  const uint32_t today = util::PacificCivilDate(now_ms);
  if (ex.voyage_trade_day == today) {
    return;
  }
  const bool first_observation = ex.voyage_trade_day == 0;
  bool records_changed = false;
  for (character::VoyageRecord& record :
       character.mutable_records().voyage_records) {
    if (record.count == 0 ||
        (first_observation && record.recorded_at > 0 &&
         util::PacificCivilDate(record.recorded_at) == today)) {
      continue;
    }
    record.count = 0;
    records_changed = true;
  }
  bool vessel_changed = false;
  character::VoyageVessel& vessel = ex.voyage_vessel;
  if (!first_observation && vessel.has_vessel != 0) {
    if (const wz::CommerceVessel* data =
            wz::CommerceInfo::Get().FindVessel(vessel.rank)) {
      const auto energy = static_cast<uint32_t>(std::max(data->energy, 0));
      vessel_changed = vessel.energy != energy;
      vessel.energy = energy;
    }
  }
  ex.voyage_union_starts = 0;
  ex.voyage_trade_day = today;
  user.MarkDirty();
  util::LogDebug("[Commerce] {} trade day {}{}", user.character_id(), today,
                 first_observation ? " (first seen, no refill)" : "");
  if (!user.in_field()) {
    return;
  }
  if (vessel_changed) {
    user.socket().SendPacket(commerce_packets::CommerciVesselSet(vessel));
  }
  if (records_changed) {
    user.socket().SendPacket(commerce_packets::CommerciGoodsRecords(
        character.records().voyage_records));
  }
}

void RecoverStaleSettlement(user::User& user) {
  if (user.character_data().ex().voyage_settlement.settlement_state() !=
          VoyageSettlementState::kUnderway ||
      field::IsInVoyage(user)) {
    return;
  }
  RefundUnderwaySettlement(user, "no voyage is running");
}

void OnVesselUpgradeRequest(user::User& user) {
  const auto refuse = [&user](const std::string_view why) {
    util::LogInfo("[Commerce] {} vessel upgrade refused: {}",
                  user.character_id(), why);
    user.socket().SendPacket(
        commerce_packets::CommerciVesselUpgradeResult(nullptr));
  };
  const character::CharacterData& character = user.character_data();
  const character::VoyageVessel& vessel = character.ex().voyage_vessel;
  if (!user.in_field() || field::IsInVoyage(user)) {
    refuse("not at port");
    return;
  }
  if (vessel.has_vessel == 0) {
    refuse("no vessel");
    return;
  }
  if (vessel.level < constants::kVesselUpgradeLevel) {
    refuse("below the upgrade level");
    return;
  }
  const wz::CommerceVessel* next =
      wz::CommerceInfo::Get().FindVessel(vessel.rank + 1);
  if (next == nullptr) {
    refuse("the rank is maxed out");
    return;
  }
  inventory::PlanBuilder plan(character);
  if (next->coin > 0) {
    plan.Remove(constants::kDenaroItemId, next->coin);
  }
  const std::expected<inventory::InventoryChange, inventory::InventoryError>
      change = plan.Finish(user.inventory().available_item_sns());
  if (!change) {
    refuse("not enough Denaros");
    return;
  }
  if (!change->empty()) {
    user.inventory().ApplyInventoryChange(*change, false);
  }
  character::VoyageVessel& upgraded =
      user.mutable_character_data().mutable_ex().voyage_vessel;
  upgraded.rank = next->rank;
  upgraded.level = kVesselRankFirstLevel;
  upgraded.exp = 0;
  upgraded.energy = std::min(upgraded.energy,
                             static_cast<uint32_t>(std::max(next->energy, 0)));
  user.MarkDirty();
  util::LogInfo("[Commerce] {} upgraded the vessel to rank {} for {} Denaros",
                user.character_id(), upgraded.rank, next->coin);
  user.socket().SendPacket(
      commerce_packets::CommerciVesselUpgradeResult(&upgraded));
}

namespace {

void ReturnUnboardedShipment(
    user::User& user, const ShipmentPlan& plan, const uint32_t energy_before,
    const std::vector<character::VoyageRecord>& records_before) {
  character::CharacterData& character = user.mutable_character_data();
  character.mutable_ex().voyage_vessel.energy = energy_before;
  character.mutable_records().voyage_records = records_before;
  std::array<VoyagePrizeItem,
             constants::kMaxShipmentRows +
                 std::tuple_size_v<decltype(ShipLoadout::gear_item_ids)>>
      returned{};
  size_t count = 0;
  for (const CargoLine& line : plan.departure.cargo.rows()) {
    if (line.type == wz::CommerceGoodsType::kRare) {
      returned[count++] = {.item_id = line.item_id, .quantity = line.count};
    }
  }
  for (const int32_t gear_id : plan.departure.loadout.gear_item_ids) {
    if (gear_id != 0) {
      returned[count++] = {.item_id = gear_id, .quantity = 1};
    }
  }
  RefundUnderwaySettlement(user, "boarding failed");
  StoreSettlementItems(user, std::span(returned).first(count));
  character::VoyageSettlement& settlement =
      character.mutable_ex().voyage_settlement;
  if (!character.records().voyage_settlement_items.empty()) {
    settlement.state = std::to_underlying(VoyageSettlementState::kPayable);
  }
  user.socket().SendPacket(
      commerce_packets::CommerciVesselSet(character.ex().voyage_vessel));
  user.socket().SendPacket(commerce_packets::CommerciGoodsRecords(
      character.records().voyage_records));
}

}  // namespace

void OnShipmentRequest(field::FieldManager& manager, user::User& user,
                       const ShipmentRequest& request) {
  const auto refuse = [&user, &request](const std::string_view why) {
    util::LogInfo("[Commerce] {} shipment to {} refused: {}",
                  user.character_id(), request.destination, why);
    user.socket().SendPacket(commerce_packets::CommerciShipmentRefused());
  };
  if (CommerceFieldId(user) != constants::kTradingPostField ||
      field::IsInVoyage(user)) {
    refuse("not at the Trading Post");
    return;
  }
  if (user.Busy({user::UserActivity::kShop, user::UserActivity::kTrunk,
                 user::UserActivity::kTrunkMove, user::UserActivity::kMiniRoom,
                 user::UserActivity::kMiniRoomSave,
                 user::UserActivity::kRewardBoxClaim,
                 user::UserActivity::kStoreBank,
                 user::UserActivity::kGachapon})) {
    refuse("busy");
    return;
  }
  if (user.party().party_members().party_id != 0) {
    util::LogInfo("[Commerce] {} shipment refused: in a party",
                  user.character_id());
    user.socket().SendPacket(commerce_packets::CommerciShipmentPartyRefused());
    return;
  }
  const int64_t now = util::NowUnixMillis();
  RecoverStaleSettlement(user);
  ApplyTradeDayReset(user, now);
  std::expected<ShipmentPlan, std::string_view> plan =
      PlanShipment(user, request);
  if (!plan) {
    refuse(plan.error());
    return;
  }
  field::FieldInstance* instance =
      field::CreateSoloVoyage(manager, user, plan->departure);
  if (instance == nullptr) {
    refuse("the sea instance could not be made");
    return;
  }
  if (!plan->change.empty()) {
    user.inventory().ApplyInventoryChange(plan->change, false);
  }
  character::CharacterData& character = user.mutable_character_data();
  character::CharacterDataEx& ex = character.mutable_ex();
  const uint32_t energy_before = ex.voyage_vessel.energy;
  const std::vector<character::VoyageRecord> records_before =
      character.records().voyage_records;
  ex.voyage_vessel.energy -= static_cast<uint32_t>(plan->energy);
  RecordGoodsBought(character, plan->departure.cargo, now);
  ex.voyage_settlement = character::VoyageSettlement{
      .state = std::to_underlying(VoyageSettlementState::kUnderway),
      .destination = plan->departure.destination,
      .paid_principal = plan->departure.paid_principal,
      .denaro_due = 0,
      .meso_due = 0,
      .character_exp_due = 0};
  character.mutable_records().voyage_settlement_items.clear();
  user.MarkDirty();
  util::LogInfo(
      "[Commerce] {} sails to {} with {} units for {} Denaros, {} energy",
      user.character_id(), plan->departure.destination,
      plan->departure.cargo.Units(), plan->departure.paid_principal,
      plan->energy);
  user.socket().SendPacket(
      commerce_packets::CommerciVesselSet(ex.voyage_vessel));
  user.socket().SendPacket(commerce_packets::CommerciShipmentAccepted(
      character.records().voyage_records));
  if (!field::BoardSoloVoyage(manager, user, *instance)) {
    ReturnUnboardedShipment(user, *plan, energy_before, records_before);
  }
}

void OnLicenseRequest(user::User& user, const uint8_t destination) {
  const auto refuse = [&user, destination](const std::string_view why) {
    util::LogInfo("[Commerce] {} license {} refused: {}", user.character_id(),
                  destination, why);
    user.socket().SendPacket(
        commerce_packets::CommerciLicenseResult(false, destination));
  };
  const character::CharacterData& character = user.character_data();
  if (CommerceFieldId(user) != constants::kTradingPostField ||
      field::IsInVoyage(user)) {
    refuse("not at the Trading Post");
    return;
  }
  if (character.ex().voyage_vessel.has_vessel == 0) {
    refuse("no vessel");
    return;
  }
  const wz::CommerceLocal* local =
      wz::CommerceInfo::Get().FindLocal(destination);
  if (!IsSoloVoyageDestination(destination) || local == nullptr ||
      !local->has_active) {
    refuse("not a licensed destination");
    return;
  }
  if (GetLicenseUnlockState(character, destination) !=
      LicenseUnlockState::kPurchasable) {
    refuse("the license is held or locked");
    return;
  }
  inventory::PlanBuilder plan(character);
  if (local->license_coin > 0) {
    plan.Remove(constants::kDenaroItemId, local->license_coin);
  }
  const std::expected<inventory::InventoryChange, inventory::InventoryError>
      change = plan.Finish(user.inventory().available_item_sns());
  if (!change) {
    refuse("not enough Denaros");
    return;
  }
  if (!change->empty()) {
    user.inventory().ApplyInventoryChange(*change, false);
  }
  std::vector<character::VoyageLicense>& licenses =
      user.mutable_character_data().mutable_records().voyage_licenses;
  licenses.push_back({.seq = 0,
                      .destination = destination,
                      .voyage_count = 0,
                      .unknown_value2 = 0});
  character::Renumber(licenses);
  user.MarkDirty();
  util::LogInfo("[Commerce] {} bought license {} for {} Denaros",
                user.character_id(), destination, local->license_coin);
  user.socket().SendPacket(
      commerce_packets::CommerciLicenseResult(true, destination));
}

void OnTutorialRequest(user::User& user, const int32_t quest_id,
                       const int32_t step) {
  if (!std::ranges::contains(constants::kCommerceTutorialQuests, quest_id)) {
    util::LogWarn("[Commerce] {} sent tutorial quest {} step {}",
                  user.character_id(), quest_id, step);
    return;
  }
  ClearCommerceTutorialStep(user);
  util::LogDebug("[Commerce] {} left tutorial {} at step {}",
                 user.character_id(), quest_id, step);
}

std::optional<CommerceRefusal> ClaimVoyage(user::User& user) {
  if (!std::ranges::contains(kCommerceClaimFields, CommerceFieldId(user))) {
    return CommerceRefusal::kWrongPlace;
  }
  RecoverStaleSettlement(user);
  const character::CharacterData& character = user.character_data();
  const character::VoyageSettlement& settlement =
      character.ex().voyage_settlement;
  switch (settlement.settlement_state()) {
    case VoyageSettlementState::kPayable:
      break;
    case VoyageSettlementState::kUnderway:
      return CommerceRefusal::kVoyageUnderway;
    default:
      return CommerceRefusal::kNothingToClaim;
  }
  inventory::PlanBuilder plan(character);
  if (settlement.denaro_due > 0) {
    if (!std::in_range<int32_t>(settlement.denaro_due)) {
      return CommerceRefusal::kUnavailable;
    }
    plan.Add(constants::kDenaroItemId,
             static_cast<int32_t>(settlement.denaro_due), 0);
  }
  for (const character::VoyageSettlementItem& item :
       character.records().voyage_settlement_items) {
    if (item.quantity == 0) {
      continue;
    }
    if (!std::in_range<int32_t>(item.item_id) ||
        !std::in_range<int32_t>(item.quantity)) {
      return CommerceRefusal::kUnavailable;
    }
    plan.Add(static_cast<int32_t>(item.item_id),
             static_cast<int32_t>(item.quantity), 0);
  }
  const std::expected<inventory::InventoryChange, inventory::InventoryError>
      change = plan.Finish(user.inventory().available_item_sns());
  if (!change) {
    util::LogInfo("[Commerce] {} claim refused: the proceeds do not fit",
                  user.character_id());
    return PlanRefusal(change.error());
  }
  if (settlement.meso_due > 0 &&
      !user.inventory().CanIncMoney(settlement.meso_due)) {
    util::LogInfo("[Commerce] {} claim refused: the mesos do not fit",
                  user.character_id());
    return CommerceRefusal::kMesoFull;
  }
  const character::VoyageSettlement claimed = settlement;
  if (!change->empty()) {
    user.inventory().ApplyInventoryChange(*change, false);
  }
  if (claimed.meso_due > 0) {
    std::ignore = user.inventory().IncMoney(claimed.meso_due, true);
  }
  if (claimed.character_exp_due > 0) {
    std::ignore = user.stat().IncExp(claimed.character_exp_due, true);
  }
  character::CharacterData& owner = user.mutable_character_data();
  const size_t item_lines = owner.records().voyage_settlement_items.size();
  owner.mutable_ex().voyage_settlement = {};
  owner.mutable_records().voyage_settlement_items.clear();
  user.MarkDirty();
  util::LogInfo(
      "[Commerce] {} claimed voyage {}: {} Denaros, {} mesos, {} EXP, {} item "
      "lines",
      user.character_id(), claimed.destination, claimed.denaro_due,
      claimed.meso_due, claimed.character_exp_due, item_lines);
  return std::nullopt;
}

uint32_t SettleVoyage(user::User& user, const VoyageOutcome& outcome) {
  character::CharacterData& character = user.mutable_character_data();
  character::CharacterDataEx& ex = character.mutable_ex();
  character::VoyageSettlement& settlement = ex.voyage_settlement;
  const VoyageSettlementState expected = outcome.solo
                                             ? VoyageSettlementState::kUnderway
                                             : VoyageSettlementState::kNone;
  if (settlement.settlement_state() != expected) {
    util::LogError(
        "[Commerce] {} settle of voyage {} refused: receipt state {}",
        user.character_id(), outcome.destination, settlement.state);
    return GetVoyageCount(character, outcome.destination);
  }
  const bool completed = outcome.kind == VoyageOutcomeKind::kCompleted;
  settlement.destination = outcome.destination;
  if (!completed && outcome.solo) {
    RefundUnderwaySettlement(user, "the voyage failed");
    return GetVoyageCount(character, outcome.destination);
  }
  if (!outcome.solo) {
    settlement.paid_principal = 0;
  }
  settlement.denaro_due = outcome.denaro_due;
  settlement.meso_due = std::max<int64_t>(outcome.meso_due, 0);
  settlement.character_exp_due =
      std::max<int64_t>(outcome.character_exp_due, 0);
  StoreSettlementItems(user, outcome.items);
  const bool owed = settlement.denaro_due > 0 || settlement.meso_due > 0 ||
                    settlement.character_exp_due > 0 ||
                    !character.records().voyage_settlement_items.empty();
  settlement.state = std::to_underlying(owed ? VoyageSettlementState::kPayable
                                             : VoyageSettlementState::kNone);
  uint32_t voyage_count = GetVoyageCount(character, outcome.destination);
  if (completed && outcome.solo) {
    voyage_count = CountSoloCompletion(user, outcome.destination);
  }
  character::VoyageVessel& vessel = ex.voyage_vessel;
  if (completed && outcome.vessel_exp > 0 && vessel.has_vessel != 0) {
    if (const wz::CommerceVessel* data =
            wz::CommerceInfo::Get().FindVessel(vessel.rank)) {
      GainVesselExp(vessel, *data, outcome.vessel_exp);
      user.socket().SendPacket(commerce_packets::CommerciVesselSet(vessel));
    }
  }
  user.MarkDirty();
  util::LogInfo(
      "[Commerce] {} voyage {} {}: owed {} Denaros, {} mesos, {} EXP, {} "
      "vessel EXP, count {}",
      user.character_id(), outcome.destination,
      completed ? "completed" : "failed", settlement.denaro_due,
      settlement.meso_due, settlement.character_exp_due,
      completed ? outcome.vessel_exp : 0, voyage_count);
  return voyage_count;
}

bool HasOpenSettlement(const user::User& user) {
  return user.character_data().ex().voyage_settlement.settlement_state() !=
         VoyageSettlementState::kNone;
}

std::optional<CommerceRefusal> CheckMerchantUnionMember(const user::User& user,
                                                        const int64_t now_ms) {
  const character::CharacterData& character = user.character_data();
  if (CommerceFieldId(user) != constants::kMerchantUnionDockField) {
    return CommerceRefusal::kWrongPlace;
  }
  if (character.ex().voyage_vessel.has_vessel == 0) {
    return CommerceRefusal::kNoVessel;
  }
  if (FindVoyageLicense(character, constants::kMerchantUnionLicense) ==
      nullptr) {
    return CommerceRefusal::kNoLicense;
  }
  if (HasOpenSettlement(user)) {
    return CommerceRefusal::kReceiptPending;
  }
  if (MerchantUnionStartsLeft(user, now_ms) <= 0) {
    return CommerceRefusal::kNoStartsLeft;
  }
  return std::nullopt;
}

void CountMerchantUnionStart(user::User& user, const int64_t now_ms) {
  ApplyTradeDayReset(user, now_ms);
  character::CharacterDataEx& ex = user.mutable_character_data().mutable_ex();
  if (ex.voyage_union_starts < std::numeric_limits<uint8_t>::max()) {
    ++ex.voyage_union_starts;
  }
  user.MarkDirty();
  util::LogInfo("[Commerce] {} started Merchant Union voyage {} of {} today",
                user.character_id(), ex.voyage_union_starts,
                constants::kMerchantUnionDailyStarts);
}

int32_t MerchantUnionStartsLeft(const user::User& user, const int64_t now_ms) {
  const character::CharacterDataEx& ex = user.character_data().ex();
  const int32_t used = ex.voyage_trade_day == util::PacificCivilDate(now_ms)
                           ? ex.voyage_union_starts
                           : 0;
  return std::max(constants::kMerchantUnionDailyStarts - used, 0);
}

}  // namespace lonems::game::commerce
