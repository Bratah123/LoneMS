#include "game/gachapon/gachapon.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <toml++/toml.hpp>
#include <utility>
#include <variant>
#include <vector>

#include "game/evolving/evolving_system.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "net/packets/gachapon_renewal/gachapon_renewal_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/item_info.h"

namespace lonems::game::gachapon {

namespace {

constexpr std::string_view kWindowFile = "window";
constexpr std::array<std::string_view, 1> kWindowKeys = {"notices"};
constexpr std::array<std::string_view, 3> kPoolKeys = {"ticket", "same_as",
                                                       "item"};
constexpr std::array<std::string_view, 8> kEntryKeys = {
    "item",     "weight",   "min",         "max",
    "announce", "featured", "period_days", "variance"};
constexpr std::string_view kVarianceNone = "none";
constexpr std::string_view kVarianceDrop = "drop";

constexpr int64_t kMaxItemId = std::numeric_limits<int32_t>::max();
constexpr int64_t kMaxEntryWeight = 1'000'000;
constexpr int64_t kMaxPeriodDays = 3650;
constexpr uint16_t kSingleItemQuantity = 1;

constexpr std::string_view kNotAvailableMessage =
    "This Gachapon is not available.";
// CUIGachaponRenewal_SendDrawRequest 0xF84F10 needs a free slot in each
constexpr std::array kDrawRoomTabs = {
    inventory::InventoryType::kEquip, inventory::InventoryType::kConsume,
    inventory::InventoryType::kInstall, inventory::InventoryType::kEtc};
constexpr std::string_view kNoTicketMessage =
    "You do not have that Gachapon Ticket.";
// StringPool 12794, the client's own text when a tab has no empty slot
constexpr std::string_view kInventoryFullMessage =
    "Please check if your inventory is full or not.";
constexpr std::string_view kOnlyItemMessage =
    "You already have the one-of-a-kind item you drew. Your ticket was kept.";
constexpr std::string_view kTryAgainMessage =
    "The Gachapon is busy. Please try again in a moment.";

std::string Path(const std::filesystem::path& path) {
  return path.generic_string();
}

class FileLoader {
 public:
  FileLoader(std::string path, std::vector<GachaponLoadError>& errors)
      : path_(std::move(path)), errors_(errors) {}

  void Error(const toml::source_region& source, const std::string_view key,
             std::string message) {
    errors_.push_back({.path = path_,
                       .line = static_cast<int32_t>(source.begin.line),
                       .key = std::string(key),
                       .message = std::move(message)});
  }
  void Error(const toml::node& node, const std::string_view key,
             std::string message) {
    Error(node.source(), key, std::move(message));
  }

  [[nodiscard]] size_t error_count() const { return errors_.size(); }
  [[nodiscard]] const std::string& path() const { return path_; }

  void CheckKeys(const toml::table& table,
                 const std::span<const std::string_view> allowed,
                 const std::string_view where) {
    for (auto&& [key, node] : table) {
      if (!std::ranges::contains(allowed, key.str())) {
        std::string valid;
        for (const std::string_view name : allowed) {
          valid += valid.empty() ? "" : ", ";
          valid += name;
        }
        Error(node, key.str(),
              std::format("unknown key in {} (valid: {})", where, valid));
      }
    }
  }

  std::optional<int64_t> Int(const toml::table& table,
                             const std::string_view key, const int64_t min,
                             const int64_t max) {
    const toml::node* node = table.get(key);
    if (node == nullptr) {
      return std::nullopt;
    }
    const std::optional<int64_t> value = node->value_exact<int64_t>();
    if (!value) {
      Error(*node, key, "must be an integer");
      return std::nullopt;
    }
    if (*value < min || *value > max) {
      Error(*node, key,
            std::format("{} is out of range {}..{}", *value, min, max));
      return std::nullopt;
    }
    return value;
  }

  std::optional<bool> Bool(const toml::table& table,
                           const std::string_view key) {
    const toml::node* node = table.get(key);
    if (node == nullptr) {
      return std::nullopt;
    }
    const std::optional<bool> value = node->value_exact<bool>();
    if (!value) {
      Error(*node, key, "must be true or false");
    }
    return value;
  }

 private:
  std::string path_;
  std::vector<GachaponLoadError>& errors_;
};

struct LoadedEntry {
  GachaponEntry entry;
  uint64_t weight = 0;
};

struct LoadedPool {
  GachaponPool pool;
  GachaponTab tab = GachaponTab::kGachapon;
  std::optional<int32_t> same_as;
  int32_t same_as_line = 0;
};

std::optional<LoadedEntry> LoadEntry(FileLoader& loader,
                                     const toml::node& node) {
  const toml::table* row = node.as_table();
  if (row == nullptr) {
    loader.Error(node, "item", "must be written as [[item]] sections");
    return std::nullopt;
  }
  const size_t errors = loader.error_count();
  loader.CheckKeys(*row, kEntryKeys, "an [[item]]");
  GachaponEntry entry;
  entry.line = static_cast<int32_t>(node.source().begin.line);
  const std::optional<int64_t> item_id =
      loader.Int(*row, "item", 1, kMaxItemId);
  if (!item_id) {
    if (!row->contains("item")) {
      loader.Error(node, "item", "every [[item]] needs an item id");
    }
    return std::nullopt;
  }
  entry.item_id = static_cast<int32_t>(*item_id);
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(entry.item_id);
  if (source == nullptr) {
    loader.Error(*row->get("item"), "item",
                 std::format("item {} is not in Item.wz", entry.item_id));
    return std::nullopt;
  }
  if (!item::GetInventoryType(entry.item_id)) {
    loader.Error(*row->get("item"), "item", "the item has no inventory tab");
  }
  if (evolving::IsCoreItem(entry.item_id)) {
    loader.Error(*row->get("item"), "item", "a core cannot be a prize");
  }
  if (item::IsOnlyItem(*source)) {
    loader.Error(*row->get("item"), "item",
                 "a one-of-a-kind item cannot be a prize");
  }
  if (item::IsPetItem(entry.item_id)) {
    loader.Error(*row->get("item"), "item", "a pet cannot be a prize");
  }
  const std::optional<int64_t> weight =
      loader.Int(*row, "weight", 1, kMaxEntryWeight);
  if (!weight && !row->contains("weight")) {
    loader.Error(node, "weight", "every [[item]] needs a weight");
  }
  const int64_t slot_max = std::max(item::GetSlotMax(*source), 1);
  const int64_t min = loader.Int(*row, "min", 1, slot_max).value_or(1);
  const int64_t max = loader.Int(*row, "max", 1, slot_max).value_or(min);
  if (max < min) {
    loader.Error(node, "max", std::format("max {} is below min {}", max, min));
  }
  entry.min = static_cast<uint16_t>(min);
  entry.max = static_cast<uint16_t>(max);
  entry.period_days = static_cast<int32_t>(
      loader.Int(*row, "period_days", 0, kMaxPeriodDays).value_or(0));
  entry.announce = loader.Bool(*row, "announce").value_or(false);
  entry.featured = loader.Bool(*row, "featured").value_or(false);
  if (const toml::node* variance = row->get("variance")) {
    const std::optional<std::string_view> name =
        variance->value_exact<std::string_view>();
    const bool equip =
        item::GetItemSlotType(entry.item_id) == item::ItemSlotType::kEquip;
    if (name == kVarianceDrop && equip) {
      entry.variance = item::ItemVariance::kNormal;
    } else if (name == kVarianceDrop) {
      loader.Error(*variance, "variance", "only an equip has a variance");
    } else if (name != kVarianceNone) {
      loader.Error(
          *variance, "variance",
          std::format(R"(must be "{}" or "{}")", kVarianceNone, kVarianceDrop));
    }
  }
  if (loader.error_count() != errors || !weight) {
    return std::nullopt;
  }
  return LoadedEntry{.entry = entry, .weight = static_cast<uint64_t>(*weight)};
}

std::optional<LoadedPool> LoadPoolFile(FileLoader& loader,
                                       const int32_t file_ticket,
                                       const toml::table& root) {
  const size_t errors = loader.error_count();
  loader.CheckKeys(root, kPoolKeys, "a pool file");
  LoadedPool loaded;
  loaded.pool.path = loader.path();
  const std::optional<int64_t> ticket =
      loader.Int(root, "ticket", 1, kMaxItemId);
  if (!ticket) {
    if (!root.contains("ticket")) {
      loader.Error(root.source(), "ticket", "the pool needs its ticket id");
    }
    return std::nullopt;
  }
  loaded.pool.ticket_id = static_cast<int32_t>(*ticket);
  const std::optional<GachaponTab> tab =
      GachaponTabOfTicket(loaded.pool.ticket_id);
  if (!tab) {
    loader.Error(*root.get("ticket"), "ticket",
                 std::format("{} is not a ticket of the Gachapon window",
                             loaded.pool.ticket_id));
    return std::nullopt;
  }
  loaded.tab = *tab;
  if (loaded.pool.ticket_id != file_ticket) {
    loader.Error(*root.get("ticket"), "ticket",
                 std::format("the file is named after ticket {}", file_ticket));
  }
  if (const toml::node* same_as = root.get("same_as")) {
    loaded.same_as_line = static_cast<int32_t>(same_as->source().begin.line);
    if (const std::optional<int64_t> other =
            loader.Int(root, "same_as", 1, kMaxItemId)) {
      loaded.same_as = static_cast<int32_t>(*other);
    }
    if (root.contains("item")) {
      loader.Error(*same_as, "same_as",
                   "a pool has either same_as or [[item]] sections");
    }
  }
  if (const toml::node* items = root.get("item")) {
    const toml::array* array = items->as_array();
    if (array == nullptr) {
      loader.Error(*items, "item", "must be written as [[item]] sections");
    } else if (array->size() > kMaxGachaponPoolEntries) {
      loader.Error(*items, "item",
                   std::format("{} entries pass the cap of {}", array->size(),
                               kMaxGachaponPoolEntries));
    } else {
      uint64_t sum = 0;
      loaded.pool.entries.reserve(array->size());
      loaded.pool.cumulative_weights.reserve(array->size());
      for (const toml::node& node : *array) {
        const std::optional<LoadedEntry> entry = LoadEntry(loader, node);
        if (!entry) {
          continue;
        }
        sum += entry->weight;
        loaded.pool.entries.push_back(entry->entry);
        loaded.pool.cumulative_weights.push_back(sum);
      }
    }
  }
  if (!loaded.same_as && !root.contains("same_as") &&
      loaded.pool.entries.empty() && loader.error_count() == errors) {
    loader.Error(root.source(), "item", "the pool has no [[item]]");
  }
  if (loader.error_count() != errors) {
    return std::nullopt;
  }
  return loaded;
}

std::vector<std::string> LoadWindowFile(FileLoader& loader,
                                        const toml::table& root) {
  loader.CheckKeys(root, kWindowKeys, "the window file");
  std::vector<std::string> notices;
  const toml::node* node = root.get("notices");
  const toml::array* array = node != nullptr ? node->as_array() : nullptr;
  if (array == nullptr || array->empty()) {
    loader.Error(node != nullptr ? node->source() : root.source(), "notices",
                 "must be a list with at least one line");
    return notices;
  }
  if (array->size() > kMaxGachaponNotices) {
    loader.Error(*node, "notices",
                 std::format("{} lines pass the cap of {}", array->size(),
                             kMaxGachaponNotices));
    return notices;
  }
  for (const toml::node& line : *array) {
    const std::optional<std::string> text = line.value_exact<std::string>();
    if (!text || text->empty() || text->size() > kMaxGachaponNoticeLength) {
      loader.Error(line, "notices",
                   std::format("each line is a string of 1 to {} bytes",
                               kMaxGachaponNoticeLength));
      continue;
    }
    notices.push_back(*text);
  }
  return notices;
}

struct Refusal {
  GachaponResultCode code = GachaponResultCode::kClose;
  std::string_view message;
  std::string_view reason;
};

struct Win {
  item::ItemSlot prize;
  bool announce = false;
};

std::unexpected<Refusal> Refuse(const std::string_view message,
                                const std::string_view reason) {
  return std::unexpected(Refusal{.code = GachaponResultCode::kMessage,
                                 .message = message,
                                 .reason = reason});
}

std::unexpected<Refusal> RefuseAndClose(const std::string_view reason) {
  return std::unexpected(Refusal{
      .code = GachaponResultCode::kClose, .message = {}, .reason = reason});
}

std::expected<Win, Refusal> Draw(
    user::User& user, const int32_t ticket_id, const int64_t now,
    const std::chrono::steady_clock::time_point steady_now, util::Rng& rng) {
  user::OpenGachaponSession* session = user.open_gachapon();
  if (session == nullptr) {
    return RefuseAndClose("no window is open");
  }
  const std::optional<GachaponTab> tab = GachaponTabOfTicket(ticket_id);
  if (!tab || !session->tabs.Has(*tab)) {
    return Refuse(kNotAvailableMessage, "the window does not show that ticket");
  }
  const GachaponPool* pool = session->snapshot->GetPool(ticket_id);
  if (pool == nullptr) {
    return Refuse(kNotAvailableMessage, "the ticket has no pool");
  }
  const character::CharacterData& character = user.character_data();
  if (inventory::GetSlotItemCount(character, ticket_id) < 1) {
    return Refuse(kNoTicketMessage, "no ticket is held");
  }
  const std::optional<std::chrono::steady_clock::time_point> last_draw =
      user.gachapon_history().last_draw();
  if (last_draw && steady_now - *last_draw < kMinGachaponDrawInterval) {
    return RefuseAndClose("drew again too soon");
  }
  for (const inventory::InventoryType tab : kDrawRoomTabs) {
    if (inventory::GetEmptySlotCount(character.inventory(tab)) < 1) {
      return Refuse(kInventoryFullMessage, "a tab the client checks is full");
    }
  }
  const GachaponEntry& entry = Roll(*pool, rng);
  const std::expected<item::ItemSlot, item::ItemCreateError> prize =
      item::CreateItem(
          item::ItemGrant{
              .item_id = entry.item_id,
              .count = rng.NextInt(entry.min, entry.max),
              .period_millis = entry.period_days * util::kMillisPerDay,
              .variance = entry.variance},
          now, rng);
  if (!prize) {
    util::LogError("[Gachapon] {}:{}: item {} cannot be made: {}", pool->path,
                   entry.line, entry.item_id,
                   item::ItemCreateErrorName(prize.error()));
    return Refuse(kTryAgainMessage, "the prize cannot be made");
  }
  const std::expected<inventory::InventoryChange, inventory::InventoryError>
      change =
          inventory::PlanRemoveAndPlace(character, ticket_id, 1, *prize, now);
  if (!change) {
    switch (change.error()) {
      case inventory::InventoryError::kInventoryFull:
        return Refuse(kInventoryFullMessage, "the prize does not fit");
      case inventory::InventoryError::kOnlyItem:
        return Refuse(kOnlyItemMessage, "the prize is an only item held");
      case inventory::InventoryError::kNotEnoughItems:
        return Refuse(kNoTicketMessage, "no usable ticket stack");
      default:
        return Refuse(kTryAgainMessage, "the plan failed");
    }
  }
  if (user.available_item_sns() < change->new_item_count()) {
    return Refuse(kTryAgainMessage, "no item serial is ready");
  }
  const auto added = std::ranges::find(change->operations(),
                                       inventory::InventoryOperationType::kAdd,
                                       &inventory::InventoryOperation::type);
  const inventory::InventoryType prize_tab = added->tab;
  const int16_t prize_position = added->position;
  user.ApplyInventoryChange(*change, false, &*prize);
  session = user.open_gachapon();
  const inventory::InventoryItem* placed =
      user.character_data().inventory(prize_tab).Find(prize_position);
  if (session == nullptr || placed == nullptr ||
      item::Base(placed->item).item_id != entry.item_id) {
    util::LogError("[Gachapon] {} drew item {} but it is not in its slot",
                   user.character_id(), entry.item_id);
    return RefuseAndClose("the prize was not placed");
  }
  user.gachapon_history().set_last_draw(steady_now);
  return Win{.prize = placed->item, .announce = entry.announce};
}

}  // namespace

GachaponInfo::GachaponInfo(
    std::vector<GachaponPool> pools,
    const std::array<int8_t, kGachaponTabCount> pool_of_tab,
    std::vector<std::string> notices, std::vector<GachaponFeatured> featured)
    : pools_(std::move(pools)),
      pool_of_tab_(pool_of_tab),
      notices_(std::move(notices)),
      featured_(std::move(featured)) {}

const GachaponPool* GachaponInfo::GetPool(const int32_t ticket_id) const {
  const std::optional<GachaponTab> tab = GachaponTabOfTicket(ticket_id);
  if (!tab || pool_of_tab_[std::to_underlying(*tab)] == kNoPool) {
    return nullptr;
  }
  return &pools_[static_cast<size_t>(pool_of_tab_[std::to_underlying(*tab)])];
}

size_t GachaponInfo::entry_count() const {
  size_t count = 0;
  for (const GachaponPool& pool : pools_) {
    count += pool.entries.size();
  }
  return count;
}

std::string GachaponLoadError::ToString() const {
  return std::format("{}:{}: {}: {}", path, line, key, message);
}

std::filesystem::path GachaponRootFromEnvironment() {
  if (const char* gachapon = std::getenv("LONEMS_GACHAPON_DIR");
      gachapon != nullptr && *gachapon != '\0') {
    return gachapon;
  }
  const char* data = std::getenv("LONEMS_DATA_DIR");
  const std::filesystem::path root =
      data != nullptr && *data != '\0' ? data : LONEMS_DATA_DIR;
  return root / "gachapon";
}

GachaponLoadResult LoadGachaponInfo(const std::filesystem::path& root) {
  GachaponLoadResult result;
  std::error_code error;
  if (!std::filesystem::is_directory(root, error)) {
    result.errors.push_back({.path = Path(root),
                             .line = 0,
                             .key = "",
                             .message = "the gachapon folder does not exist"});
    return result;
  }
  std::vector<std::filesystem::path> files;
  for (const auto& entry : std::filesystem::directory_iterator(root, error)) {
    if (entry.is_regular_file() && entry.path().extension() == ".toml") {
      files.push_back(entry.path());
    }
  }
  std::ranges::sort(files);
  std::vector<LoadedPool> loaded;
  std::vector<std::string> notices;
  bool window_seen = false;
  for (const std::filesystem::path& file : files) {
    FileLoader loader(Path(file), result.errors);
    const std::string stem = file.stem().string();
    int32_t file_ticket = 0;
    if (stem != kWindowFile) {
      const auto [end, parsed] =
          std::from_chars(stem.data(), stem.data() + stem.size(), file_ticket);
      if (parsed != std::errc{} || end != stem.data() + stem.size() ||
          stem != std::to_string(file_ticket)) {
        result.errors.push_back(
            {.path = loader.path(),
             .line = 0,
             .key = "",
             .message = "the file name must be window.toml or a ticket id, "
                        "like 5220000.toml"});
        continue;
      }
    }
    toml::parse_result parsed_file = toml::parse_file(Path(file));
    if (!parsed_file) {
      const toml::parse_error& parse_error = parsed_file.error();
      loader.Error(parse_error.source(), "",
                   std::string(parse_error.description()));
      continue;
    }
    if (stem == kWindowFile) {
      window_seen = true;
      notices = LoadWindowFile(loader, parsed_file.table());
      continue;
    }
    if (std::optional<LoadedPool> pool =
            LoadPoolFile(loader, file_ticket, parsed_file.table())) {
      loaded.push_back(std::move(*pool));
    }
  }
  if (!window_seen) {
    result.errors.push_back({.path = Path(root / "window.toml"),
                             .line = 0,
                             .key = "notices",
                             .message = "the window file does not exist"});
  }
  std::vector<GachaponPool> pools;
  std::array<int8_t, kGachaponTabCount> pool_of_tab{};
  pool_of_tab.fill(-1);
  for (LoadedPool& entry : loaded) {
    if (entry.same_as) {
      continue;
    }
    pool_of_tab[std::to_underlying(entry.tab)] =
        static_cast<int8_t>(pools.size());
    pools.push_back(std::move(entry.pool));
  }
  for (const LoadedPool& entry : loaded) {
    if (!entry.same_as) {
      continue;
    }
    const std::optional<GachaponTab> shared =
        GachaponTabOfTicket(*entry.same_as);
    if (!shared || pool_of_tab[std::to_underlying(*shared)] < 0 ||
        *entry.same_as == entry.pool.ticket_id ||
        pools[static_cast<size_t>(pool_of_tab[std::to_underlying(*shared)])]
                .ticket_id != *entry.same_as) {
      result.errors.push_back(
          {.path = entry.pool.path,
           .line = entry.same_as_line,
           .key = "same_as",
           .message = std::format(
               "{} is not another ticket with its own [[item]] sections",
               *entry.same_as)});
      continue;
    }
    pool_of_tab[std::to_underlying(entry.tab)] =
        pool_of_tab[std::to_underlying(*shared)];
  }
  std::vector<GachaponFeatured> featured;
  for (const GachaponPool& pool : pools) {
    const std::optional<GachaponTab> tab = GachaponTabOfTicket(pool.ticket_id);
    if (!tab) {
      continue;
    }
    for (const GachaponEntry& entry : pool.entries) {
      if (!entry.featured) {
        continue;
      }
      if (featured.size() == kMaxGachaponFeatured) {
        result.errors.push_back(
            {.path = pool.path,
             .line = entry.line,
             .key = "featured",
             .message = std::format("more than {} featured prizes",
                                    kMaxGachaponFeatured)});
        break;
      }
      featured.push_back({.tab = *tab, .item_id = entry.item_id});
    }
  }
  if (featured.empty() && result.errors.empty()) {
    result.errors.push_back(
        {.path = Path(root),
         .line = 0,
         .key = "featured",
         .message = "at least one [[item]] needs featured = true"});
  }
  if (!result.errors.empty()) {
    return result;
  }
  for (size_t tab = 0; tab < kGachaponTabCount; ++tab) {
    if (pool_of_tab[tab] < 0) {
      result.warnings.push_back(
          std::format("{}: ticket {} has no pool file, its tab cannot draw",
                      Path(root), kGachaponTickets[tab]));
    }
  }
  result.info = std::make_shared<const GachaponInfo>(
      std::move(pools), pool_of_tab, std::move(notices), std::move(featured));
  return result;
}

const GachaponEntry& Roll(const GachaponPool& pool, util::Rng& rng) {
  const uint64_t pick = rng.Next() % pool.cumulative_weights.back();
  const auto found = std::ranges::upper_bound(pool.cumulative_weights, pick);
  return pool
      .entries[static_cast<size_t>(found - pool.cumulative_weights.begin())];
}

uint16_t PrizeQuantity(const item::ItemSlot& item) {
  const auto* bundle = std::get_if<item::ItemSlotBundle>(&item);
  return bundle != nullptr ? bundle->number : kSingleItemQuantity;
}

void GachaponHistory::Push(item::ItemSlot prize) {
  if (prizes_.size() == kMaxGachaponHistory) {
    prizes_.erase(prizes_.begin());
  }
  prizes_.push_back(std::move(prize));
}

std::optional<GachaponAnnouncement> DrawGachapon(
    user::User& user, const int32_t ticket_id, const int64_t now,
    const std::chrono::steady_clock::time_point steady_now, util::Rng& rng) {
  namespace packets = net::packets::gachapon_renewal;
  std::expected<Win, Refusal> drawn =
      Draw(user, ticket_id, now, steady_now, rng);
  if (!drawn) {
    const Refusal& refusal = drawn.error();
    util::LogDebug("[Gachapon] {} ticket {} refused: {}", user.character_id(),
                   ticket_id, refusal.reason);
    user.CloseGachapon();
    user.socket().SendPacket(
        refusal.code == GachaponResultCode::kMessage
            ? packets::GachaponResultMessage(refusal.message)
            : packets::GachaponResultClose());
    return std::nullopt;
  }
  user.gachapon_history().Push(drawn->prize);
  user.socket().SendPacket(packets::GachaponResultSuccess(drawn->prize));
  util::LogInfo("[Gachapon] {} ticket {} -> {} x{}", user.character_id(),
                ticket_id, item::Base(drawn->prize).item_id,
                PrizeQuantity(drawn->prize));
  if (!drawn->announce) {
    return std::nullopt;
  }
  return GachaponAnnouncement{.ticket_id = ticket_id,
                              .prize = std::move(drawn->prize)};
}

void CancelGachapon(user::User& user) {
  user.CloseGachapon();
  user.socket().SendPacket(
      net::packets::gachapon_renewal::GachaponResultClose());
}

}  // namespace lonems::game::gachapon
