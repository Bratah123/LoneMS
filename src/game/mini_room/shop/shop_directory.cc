#include "game/mini_room/shop/shop_directory.h"

#include <algorithm>
#include <chrono>
#include <limits>
#include <ranges>
#include <utility>

#include "game/character/character_data.h"
#include "game/field/field.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/item/item.h"
#include "user/user.h"
#include "util/time.h"

namespace lonems::game::mini_room {
namespace {

constexpr size_t kScannerHotListLimit = 10;

void AddListing(PublishedShop& shop, const item::ItemSlot& item,
                const uint16_t bundles, const uint16_t per_bundle,
                const int64_t price, const int64_t store_expiry) {
  const auto& base = item::Base(item);
  if (item::Type(item) != item::GetItemSlotType(base.item_id)) {
    return;
  }
  auto& listing = shop.listings.emplace_back();
  listing.item_id = base.item_id;
  listing.bundles = bundles;
  listing.per_bundle = per_bundle;
  listing.price = price;
  listing.expires = base.date_expire;
  if (store_expiry > 0 &&
      (listing.expires == 0 || store_expiry < listing.expires)) {
    listing.expires = store_expiry;
  }
  if (std::holds_alternative<item::ItemSlotEquip>(item)) {
    listing.equip = std::make_unique<item::ItemSlot>(item);
  }
}

}  // namespace

void ShopDirectory::Publish(PublishedShop shop) {
  const auto& link = shop.link;
  if (shop.listings.empty()) {
    Remove(link.channel_id, link.field_id, link.sn);
    return;
  }
  const ShopKey key{link.channel_id, link.field_id, link.sn};
  const auto published = std::make_shared<PublishedShop>(std::move(shop));
  PriceIndex prices;
  std::vector<PriceIndex::iterator> entries;
  entries.reserve(published->listings.size());
  for (size_t i = 0; i < published->listings.size(); ++i) {
    const auto& listing = published->listings[i];
    entries.push_back(
        prices.emplace(std::pair{listing.item_id, listing.price},
                       ShopListingRef{.shop = published, .slot = i}));
  }
  const std::scoped_lock lock(mutex_);
  auto& previous = shops_[key];
  published->link.generation =
      previous.empty() ? ++generation_
                       : previous.front()->second.shop->link.generation;
  for (const auto it : previous) {
    prices_.erase(it);
  }
  prices_.merge(prices);
  previous.swap(entries);
}

void ShopDirectory::Remove(const uint8_t channel, const int32_t field_id,
                           const uint32_t sn) {
  const std::scoped_lock lock(mutex_);
  const auto it = shops_.find({channel, field_id, sn});
  if (it != shops_.end()) {
    for (const auto entry : it->second) {
      prices_.erase(entry);
    }
    shops_.erase(it);
  }
}

std::span<const ShopListingRef> ShopDirectory::Find(
    const int32_t item_id, const bool descending, const int64_t now,
    ShopScanBuffer& rows) const {
  size_t size = 0;
  const std::scoped_lock lock(mutex_);
  const auto first =
      prices_.lower_bound({item_id, std::numeric_limits<int64_t>::lowest()});
  const auto last =
      prices_.upper_bound({item_id, std::numeric_limits<int64_t>::max()});
  const auto collect = [&](const auto& range) {
    for (const auto& [key, ref] : range) {
      if (ref.listing().expires == 0 || ref.listing().expires > now) {
        rows[size++] = ref;
        if (size == rows.size()) {
          break;
        }
      }
    }
  };
  const auto matches = std::ranges::subrange(first, last);
  if (descending) {
    collect(std::views::reverse(matches));
  } else {
    collect(matches);
  }
  return std::span(rows).first(size);
}

bool ShopDirectory::Contains(const ShopLink& link, const int64_t now) const {
  const std::scoped_lock lock(mutex_);
  const auto shop = shops_.find({link.channel_id, link.field_id, link.sn});
  return shop != shops_.end() &&
         std::ranges::any_of(shop->second, [&](const auto it) {
           const auto& ref = it->second;
           return ref.shop->link.generation == link.generation &&
                  ref.shop->link.owner_id == link.owner_id &&
                  ref.listing().item_id == link.item_id &&
                  (ref.listing().expires == 0 || ref.listing().expires > now);
         });
}

void ShopDirectory::RecordSearch(const int32_t item_id) {
  const std::scoped_lock lock(mutex_);
  std::erase(hot_list_, item_id);
  if (hot_list_.size() == kScannerHotListLimit) {
    hot_list_.pop_back();
  }
  hot_list_.insert(hot_list_.begin(), item_id);
}

std::vector<int32_t> ShopDirectory::HotList() const {
  const std::scoped_lock lock(mutex_);
  return hot_list_;
}

MiniRoomPool::~MiniRoomPool() { SetShopDirectory(nullptr); }

void MiniRoomPool::SetShopDirectory(ShopDirectory* const directory) {
  if (shop_directory_ == directory) {
    return;
  }
  if (shop_directory_ != nullptr) {
    for (const auto& room : rooms_.objects()) {
      UnpublishShop(room);
    }
  }
  shop_directory_ = directory;
  if (shop_directory_ != nullptr) {
    for (const auto& room : rooms_.objects()) {
      PublishShop(room);
    }
  }
}

void MiniRoomPool::UnpublishShop(const MiniRoom& room) const {
  if (shop_directory_ != nullptr && room.IsShop()) {
    shop_directory_->Remove(field_.channel_id(), field_.field_id(), room.sn());
  }
}

void MiniRoomPool::PublishShop(const MiniRoom& room) const {
  if (shop_directory_ == nullptr || !room.open() || !room.IsShop()) {
    return;
  }
  PublishedShop published;
  published.link.sn = room.sn();
  published.link.channel_id = field_.channel_id();
  published.link.field_id = field_.field_id();
  published.title = room.title();
  if (const auto* shop = room.personal_shop()) {
    const user::User* owner = UserAt(room, kOwnerSlot);
    if (owner == nullptr) {
      UnpublishShop(room);
      return;
    }
    published.owner = NameOf(*owner);
    published.link.owner_id = owner->character_id();
    const int64_t now = util::NowUnixMillis();
    for (const auto& row : shop->items) {
      if (row.bundles > 0 &&
          IsOfferIntact(owner->character_data(), row.held, now)) {
        const auto* slot = owner->character_data()
                               .inventory(row.held.tab)
                               .Find(row.held.position);
        AddListing(published, slot->item, row.bundles, row.per_bundle,
                   row.price, 0);
      }
    }
  } else {
    const auto& merchant = *room.entrusted_shop();
    if (room.user(kOwnerSlot) != 0) {
      UnpublishShop(room);
      return;
    }
    published.owner = merchant.employer_name;
    published.link.owner_id = merchant.employer_id;
    const auto expiry = merchant.opened_at +
                        std::chrono::duration_cast<std::chrono::milliseconds>(
                            constants::kEntrustedShopDuration)
                            .count();
    for (const auto& row : merchant.items) {
      if (row.bundles > 0) {
        AddListing(published, row.item.item, row.bundles, row.per_bundle,
                   row.price, expiry);
      }
    }
  }
  shop_directory_->Publish(std::move(published));
}

}  // namespace lonems::game::mini_room
