#include "user/key_mapped/func_key_mapped_man.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <span>

#include "net/packet.h"

namespace lonems::user {

namespace {

struct DefaultFuncKey {
  uint8_t key = 0;
  FuncKeyType type = FuncKeyType::kNone;
  int32_t id = 0;
};

// Table 0x1DFF2E8, layout 0: the keys the basic key setting maps
constexpr std::array<DefaultFuncKey, 46> kBasicFuncKeys = {{
    {.key = 2, .type = FuncKeyType::kMenu, .id = 10},
    {.key = 3, .type = FuncKeyType::kMenu, .id = 12},
    {.key = 4, .type = FuncKeyType::kMenu, .id = 13},
    {.key = 5, .type = FuncKeyType::kMenu, .id = 18},
    {.key = 6, .type = FuncKeyType::kMenu, .id = 23},
    {.key = 7, .type = FuncKeyType::kMenu, .id = 25},
    {.key = 8, .type = FuncKeyType::kMenu, .id = 40},
    {.key = 12, .type = FuncKeyType::kMenu, .id = 36},
    {.key = 16, .type = FuncKeyType::kMenu, .id = 8},
    {.key = 17, .type = FuncKeyType::kMenu, .id = 5},
    {.key = 18, .type = FuncKeyType::kMenu, .id = 0},
    {.key = 19, .type = FuncKeyType::kMenu, .id = 4},
    {.key = 20, .type = FuncKeyType::kMenu, .id = 27},
    {.key = 21, .type = FuncKeyType::kMenu, .id = 30},
    {.key = 22, .type = FuncKeyType::kMenu, .id = 39},
    {.key = 23, .type = FuncKeyType::kMenu, .id = 1},
    {.key = 24, .type = FuncKeyType::kMenu, .id = 41},
    {.key = 25, .type = FuncKeyType::kMenu, .id = 19},
    {.key = 26, .type = FuncKeyType::kMenu, .id = 14},
    {.key = 27, .type = FuncKeyType::kMenu, .id = 15},
    {.key = 29, .type = FuncKeyType::kAction, .id = 52},
    {.key = 31, .type = FuncKeyType::kMenu, .id = 2},
    {.key = 34, .type = FuncKeyType::kMenu, .id = 17},
    {.key = 35, .type = FuncKeyType::kMenu, .id = 11},
    {.key = 37, .type = FuncKeyType::kMenu, .id = 3},
    {.key = 38, .type = FuncKeyType::kMenu, .id = 20},
    {.key = 39, .type = FuncKeyType::kMenu, .id = 26},
    {.key = 40, .type = FuncKeyType::kMenu, .id = 16},
    {.key = 41, .type = FuncKeyType::kMenu, .id = 22},
    {.key = 43, .type = FuncKeyType::kMenu, .id = 9},
    {.key = 44, .type = FuncKeyType::kAction, .id = 50},
    {.key = 45, .type = FuncKeyType::kAction, .id = 51},
    {.key = 46, .type = FuncKeyType::kMenu, .id = 6},
    {.key = 47, .type = FuncKeyType::kMenu, .id = 31},
    {.key = 48, .type = FuncKeyType::kMenu, .id = 29},
    {.key = 49, .type = FuncKeyType::kMenu, .id = 21},
    {.key = 50, .type = FuncKeyType::kMenu, .id = 7},
    {.key = 56, .type = FuncKeyType::kAction, .id = 53},
    {.key = 57, .type = FuncKeyType::kAction, .id = 54},
    {.key = 59, .type = FuncKeyType::kEmotion, .id = 100},
    {.key = 60, .type = FuncKeyType::kEmotion, .id = 101},
    {.key = 61, .type = FuncKeyType::kEmotion, .id = 102},
    {.key = 63, .type = FuncKeyType::kEmotion, .id = 103},
    {.key = 64, .type = FuncKeyType::kEmotion, .id = 104},
    {.key = 65, .type = FuncKeyType::kEmotion, .id = 105},
    {.key = 66, .type = FuncKeyType::kEmotion, .id = 106},
}};

// Table 0x1DFF2E8 + 445, layout 1: the secondary key setting
constexpr std::array<DefaultFuncKey, 41> kSecondaryFuncKeys = {{
    {.key = 12, .type = FuncKeyType::kMenu, .id = 36},
    {.key = 20, .type = FuncKeyType::kMenu, .id = 27},
    {.key = 21, .type = FuncKeyType::kMenu, .id = 30},
    {.key = 22, .type = FuncKeyType::kMenu, .id = 0},
    {.key = 23, .type = FuncKeyType::kMenu, .id = 1},
    {.key = 25, .type = FuncKeyType::kMenu, .id = 19},
    {.key = 26, .type = FuncKeyType::kMenu, .id = 14},
    {.key = 27, .type = FuncKeyType::kMenu, .id = 15},
    {.key = 29, .type = FuncKeyType::kAction, .id = 52},
    {.key = 34, .type = FuncKeyType::kMenu, .id = 17},
    {.key = 35, .type = FuncKeyType::kMenu, .id = 11},
    {.key = 36, .type = FuncKeyType::kMenu, .id = 8},
    {.key = 37, .type = FuncKeyType::kMenu, .id = 3},
    {.key = 38, .type = FuncKeyType::kMenu, .id = 20},
    {.key = 39, .type = FuncKeyType::kMenu, .id = 26},
    {.key = 40, .type = FuncKeyType::kMenu, .id = 16},
    {.key = 41, .type = FuncKeyType::kMenu, .id = 22},
    {.key = 43, .type = FuncKeyType::kMenu, .id = 9},
    {.key = 44, .type = FuncKeyType::kAction, .id = 50},
    {.key = 45, .type = FuncKeyType::kAction, .id = 51},
    {.key = 46, .type = FuncKeyType::kMenu, .id = 2},
    {.key = 47, .type = FuncKeyType::kMenu, .id = 31},
    {.key = 48, .type = FuncKeyType::kMenu, .id = 29},
    {.key = 49, .type = FuncKeyType::kMenu, .id = 5},
    {.key = 50, .type = FuncKeyType::kMenu, .id = 7},
    {.key = 52, .type = FuncKeyType::kMenu, .id = 4},
    {.key = 56, .type = FuncKeyType::kAction, .id = 53},
    {.key = 57, .type = FuncKeyType::kAction, .id = 54},
    {.key = 59, .type = FuncKeyType::kEmotion, .id = 100},
    {.key = 60, .type = FuncKeyType::kEmotion, .id = 101},
    {.key = 61, .type = FuncKeyType::kEmotion, .id = 102},
    {.key = 63, .type = FuncKeyType::kEmotion, .id = 103},
    {.key = 64, .type = FuncKeyType::kEmotion, .id = 104},
    {.key = 65, .type = FuncKeyType::kEmotion, .id = 105},
    {.key = 66, .type = FuncKeyType::kEmotion, .id = 106},
    {.key = 71, .type = FuncKeyType::kMenu, .id = 12},
    {.key = 73, .type = FuncKeyType::kMenu, .id = 13},
    {.key = 79, .type = FuncKeyType::kMenu, .id = 23},
    {.key = 81, .type = FuncKeyType::kMenu, .id = 25},
    {.key = 82, .type = FuncKeyType::kMenu, .id = 10},
    {.key = 83, .type = FuncKeyType::kMenu, .id = 18},
}};

using DenseFuncKeyMap = std::array<FuncKeyMapped, kShortcutNo>;

constexpr DenseFuncKeyMap MakeDenseFuncKeyMap(
    const std::span<const DefaultFuncKey> keys) {
  DenseFuncKeyMap map{};
  for (const DefaultFuncKey& key : keys) {
    map[key.key] = {.type = key.type, .id = key.id};
  }
  return map;
}

constexpr DenseFuncKeyMap kEmptyDenseMap{};
constexpr DenseFuncKeyMap kBasicDenseMap = MakeDenseFuncKeyMap(kBasicFuncKeys);
constexpr DenseFuncKeyMap kSecondaryDenseMap =
    MakeDenseFuncKeyMap(kSecondaryFuncKeys);

uint16_t GrowCap(const uint16_t current, const uint16_t min_needed) {
  const uint16_t next =
      current == 0 ? 4 : static_cast<uint16_t>(current + (current >> 1));
  return std::clamp<uint16_t>(next, min_needed,
                              static_cast<uint16_t>(kShortcutNo));
}

}  // namespace

const std::array<FuncKeyMapped, kShortcutNo>& FuncKeyMap::BaseArray(
    const Base base) noexcept {
  switch (base) {
    case Base::kBasic:
      return kBasicDenseMap;
    case Base::kSecondary:
      return kSecondaryDenseMap;
    case Base::kEmpty:
      break;
  }
  return kEmptyDenseMap;
}

FuncKeyMap::Slab* FuncKeyMap::AllocateSlab(const uint16_t cap) {
  const size_t bytes = sizeof(Slab) + static_cast<size_t>(cap) * sizeof(Entry);
  void* raw = ::operator new(bytes, std::align_val_t{alignof(Slab)});
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
  auto* slab = ::new (raw) Slab{};
  slab->cap = cap;
  return slab;
}

void FuncKeyMap::DestroySlab(Slab* slab) noexcept {
  slab->~Slab();
  ::operator delete(slab, std::align_val_t{alignof(Slab)});
}

FuncKeyMapped FuncKeyMap::Get(const size_t key) const noexcept {
  if (key >= kShortcutNo) {
    return {};
  }
  if (slab_ != nullptr && slab_->size != 0) {
    const Entry* begin = slab_->entries();
    const Entry* end = begin + slab_->size;
    const auto k = static_cast<uint8_t>(key);
    const Entry* it = std::lower_bound(
        begin, end, k,
        [](const Entry& e, const uint8_t target) { return e.key < target; });
    if (it != end && it->key == k) {
      return {.type = it->type, .id = it->id};
    }
  }
  return BaseArray(base_)[key];
}

void FuncKeyMap::ReserveOverrides(const size_t capacity) {
  const auto want = static_cast<uint16_t>(
      std::min<size_t>(capacity, kShortcutNo));
  if (want == 0) {
    return;
  }
  if (slab_ != nullptr &&
      slab_->refs.load(std::memory_order_acquire) == 1 &&
      slab_->cap >= want) {
    return;
  }
  const uint16_t cur_size = slab_ != nullptr ? slab_->size : 0;
  Slab* next = AllocateSlab(std::max(want, cur_size));
  next->size = cur_size;
  if (cur_size != 0) {
    std::memcpy(next->entries(), slab_->entries(),
                static_cast<size_t>(cur_size) * sizeof(Entry));
  }
  Release();
  slab_ = next;
}

void FuncKeyMap::Set(const size_t key, const FuncKeyMapped& mapped) {
  if (key >= kShortcutNo) {
    return;
  }
  const auto k = static_cast<uint8_t>(key);
  const bool matches_base = BaseArray(base_)[key] == mapped;
  const uint16_t cur_size = slab_ != nullptr ? slab_->size : 0;
  const Entry* cur_entries = slab_ != nullptr ? slab_->entries() : nullptr;

  size_t pos = 0;
  bool found = false;
  if (cur_size != 0) {
    const Entry* it = std::lower_bound(
        cur_entries, cur_entries + cur_size, k,
        [](const Entry& e, const uint8_t target) { return e.key < target; });
    pos = static_cast<size_t>(it - cur_entries);
    if (it != cur_entries + cur_size && it->key == k) {
      found = true;
      if (it->type == mapped.type && it->id == mapped.id) {
        return;
      }
    }
  }
  if (!found && matches_base) {
    return;
  }

  if (matches_base) {
    // Erase existing override at `pos`.
    if (cur_size == 1) {
      Release();
      return;
    }
    if (slab_->refs.load(std::memory_order_acquire) == 1) {
      Entry* dst = slab_->entries();
      std::memmove(dst + pos, dst + pos + 1,
                   (cur_size - pos - 1) * sizeof(Entry));
      --slab_->size;
      return;
    }
    Slab* next = AllocateSlab(static_cast<uint16_t>(cur_size - 1));
    next->size = static_cast<uint16_t>(cur_size - 1);
    std::memcpy(next->entries(), cur_entries, pos * sizeof(Entry));
    std::memcpy(next->entries() + pos, cur_entries + pos + 1,
                (cur_size - pos - 1) * sizeof(Entry));
    Release();
    slab_ = next;
    return;
  }

  const Entry entry{.key = k, .type = mapped.type, .id = mapped.id};
  if (found) {
    if (slab_->refs.load(std::memory_order_acquire) == 1) {
      slab_->entries()[pos] = entry;
      return;
    }
    Slab* next = AllocateSlab(cur_size);
    next->size = cur_size;
    std::memcpy(next->entries(), cur_entries, cur_size * sizeof(Entry));
    next->entries()[pos] = entry;
    Release();
    slab_ = next;
    return;
  }

  // Insert new override at `pos`.
  if (slab_ != nullptr && slab_->refs.load(std::memory_order_acquire) == 1 &&
      cur_size < slab_->cap) {
    Entry* dst = slab_->entries();
    std::memmove(dst + pos + 1, dst + pos, (cur_size - pos) * sizeof(Entry));
    dst[pos] = entry;
    ++slab_->size;
    return;
  }
  const uint16_t new_cap = GrowCap(slab_ != nullptr ? slab_->cap : 0,
                                   static_cast<uint16_t>(cur_size + 1));
  Slab* next = AllocateSlab(new_cap);
  next->size = static_cast<uint16_t>(cur_size + 1);
  if (pos != 0) {
    std::memcpy(next->entries(), cur_entries, pos * sizeof(Entry));
  }
  next->entries()[pos] = entry;
  if (pos < cur_size) {
    std::memcpy(next->entries() + pos + 1, cur_entries + pos,
                (cur_size - pos) * sizeof(Entry));
  }
  Release();
  slab_ = next;
}

void FuncKeyMap::EncodeAll(net::OutPacket& packet) const {
  const auto& base_arr = BaseArray(base_);
  const Entry* ov = slab_ != nullptr ? slab_->entries() : nullptr;
  const size_t ov_size = slab_ != nullptr ? slab_->size : 0;
  size_t idx = 0;
  for (size_t key = 0; key < kShortcutNo; ++key) {
    FuncKeyMapped val = base_arr[key];
    if (idx < ov_size && ov[idx].key == key) {
      val = {.type = ov[idx].type, .id = ov[idx].id};
      ++idx;
    }
    val.Encode(packet);
  }
}

size_t FuncKeyMap::CountNonEmpty() const noexcept {
  const auto& base_arr = BaseArray(base_);
  const Entry* ov = slab_ != nullptr ? slab_->entries() : nullptr;
  const size_t ov_size = slab_ != nullptr ? slab_->size : 0;
  size_t idx = 0;
  size_t count = 0;
  for (size_t key = 0; key < kShortcutNo; ++key) {
    FuncKeyMapped val = base_arr[key];
    if (idx < ov_size && ov[idx].key == key) {
      val = {.type = ov[idx].type, .id = ov[idx].id};
      ++idx;
    }
    count += (val != FuncKeyMapped{}) ? 1 : 0;
  }
  return count;
}

bool operator==(const FuncKeyMap& left, const FuncKeyMap& right) noexcept {
  if (left.base_ == right.base_) {
    if (left.slab_ == right.slab_) {
      return true;
    }
    const uint16_t ls = left.slab_ != nullptr ? left.slab_->size : 0;
    const uint16_t rs = right.slab_ != nullptr ? right.slab_->size : 0;
    if (ls != rs) {
      return false;
    }
    return ls == 0 ||
           std::equal(left.slab_->entries(), left.slab_->entries() + ls,
                      right.slab_->entries());
  }
  const auto& lb = FuncKeyMap::BaseArray(left.base_);
  const auto& rb = FuncKeyMap::BaseArray(right.base_);
  const FuncKeyMap::Entry* lo =
      left.slab_ != nullptr ? left.slab_->entries() : nullptr;
  const FuncKeyMap::Entry* ro =
      right.slab_ != nullptr ? right.slab_->entries() : nullptr;
  const size_t ls = left.slab_ != nullptr ? left.slab_->size : 0;
  const size_t rs = right.slab_ != nullptr ? right.slab_->size : 0;
  size_t li = 0;
  size_t ri = 0;
  for (size_t key = 0; key < kShortcutNo; ++key) {
    FuncKeyMapped lv = lb[key];
    if (li < ls && lo[li].key == key) {
      lv = {.type = lo[li].type, .id = lo[li].id};
      ++li;
    }
    FuncKeyMapped rv = rb[key];
    if (ri < rs && ro[ri].key == key) {
      rv = {.type = ro[ri].type, .id = ro[ri].id};
      ++ri;
    }
    if (lv != rv) {
      return false;
    }
  }
  return true;
}

// CFuncKeyMappedMan::DefaultFuncKeyMap 0x8BA790 treats values from 2 as 0
KeySettingType ToKeySettingType(const int32_t value) {
  return value == static_cast<int32_t>(KeySettingType::kSecondary)
             ? KeySettingType::kSecondary
             : KeySettingType::kBasic;
}

// FUNCKEY_MAPPED::Encode 0x6C24A0
void FuncKeyMapped::Encode(net::OutPacket& packet) const {
  packet.Encode1(static_cast<uint8_t>(type));
  packet.Encode4(static_cast<uint32_t>(id));
}

// FUNCKEY_MAPPED::Decode 0x6B4AE0
void FuncKeyMapped::Decode(net::InPacket& packet) {
  type = static_cast<FuncKeyType>(packet.Decode1());
  id = static_cast<int32_t>(packet.Decode4());
}

const FuncKeyMap& DefaultFuncKeyMap(const KeySettingType type) {
  static const std::array<FuncKeyMap, 2> kDefaults = {
      FuncKeyMap(FuncKeyMap::Base::kBasic),
      FuncKeyMap(FuncKeyMap::Base::kSecondary),
  };
  return kDefaults[static_cast<size_t>(type)];
}

BeastTamerFuncKeyLayouts BeastTamerFuncKeyLayouts::Default(
    const KeySettingType type) {
  static const auto make_shared = [](const KeySettingType setting) {
    Layouts filled{};
    filled.fill(DefaultFuncKeyMap(setting));
    return util::CowPtr<Layouts>::Make(std::move(filled));
  };
  static const std::array<util::CowPtr<Layouts>, 2> kSharedDefaults = {
      make_shared(KeySettingType::kBasic),
      make_shared(KeySettingType::kSecondary),
  };
  return BeastTamerFuncKeyLayouts(
      kSharedDefaults[static_cast<size_t>(type)]);
}

const FuncKeyMap& BeastTamerFuncKeyLayouts::operator[](
    const size_t layout) const {
  static const FuncKeyMap kEmptyLayout{};
  if (!layouts_) {
    return kEmptyLayout;
  }
  const Layouts& arr = *layouts_;
  return arr[layout];
}

FuncKeyMap& BeastTamerFuncKeyLayouts::operator[](const size_t layout) {
  return layouts_.GetOrCreate()[layout];
}

void BeastTamerFuncKeyLayouts::Fill(const FuncKeyMap& map) {
  layouts_.GetOrCreate().fill(map);
}

bool operator==(const BeastTamerFuncKeyLayouts& left,
                const BeastTamerFuncKeyLayouts& right) {
  if (left.layouts_.get() == right.layouts_.get()) {
    return true;
  }
  for (size_t layout = 0; layout < kBeastTamerFuncKeyLayoutCount; ++layout) {
    if (left[layout] != right[layout]) {
      return false;
    }
  }
  return true;
}

FuncKeyMappedMan FuncKeyMappedMan::Default(const KeySettingType type) {
  return {
      .func_key_mapped = DefaultFuncKeyMap(type),
      .beast_tamer_func_key_mapped = BeastTamerFuncKeyLayouts::Default(type),
  };
}

bool IsKnownFuncKeyType(const uint8_t type) {
  return type <= static_cast<uint8_t>(FuncKeyType::kMacro);
}

void FuncKeyMappedMan::SetFuncKeyMapped(const size_t key,
                                        const FuncKeyMapped& mapped,
                                        const bool beast_tamer) {
  const FuncKeyMapped old = func_key_mapped[key];
  func_key_mapped[key] = mapped;
  if (!beast_tamer) {
    return;
  }
  // SaveFuncKeyMap 0x8BB033 copies only non-skill, non-macro keys to layouts
  const auto is_shared = [](const FuncKeyType type) {
    return type != FuncKeyType::kNone && type != FuncKeyType::kSkill &&
           type != FuncKeyType::kMacro;
  };
  for (size_t index = 0; index < kBeastTamerFuncKeyLayoutCount; ++index) {
    FuncKeyMap& layout = beast_tamer_func_key_mapped[index];
    if (is_shared(mapped.type) ||
        (is_shared(old.type) && mapped.type == FuncKeyType::kNone)) {
      layout[key] = mapped;
    } else if (is_shared(old.type)) {
      FuncKeyMapped cur = layout[key];
      cur.type = FuncKeyType::kNone;
      layout[key] = cur;
    }
  }
}

bool FuncKeyMappedMan::SetPetConsumeItemId(const FuncKeyMappedModifiedType type,
                                           const int32_t item_id) {
  switch (type) {
    case FuncKeyMappedModifiedType::kPetConsumeItem:
      pet_consume_item_id = item_id;
      return true;
    case FuncKeyMappedModifiedType::kPetConsumeMpItem:
      pet_consume_mp_item_id = item_id;
      return true;
    case FuncKeyMappedModifiedType::kPetConsumeAllCureItem:
      pet_consume_all_cure_item_id = item_id;
      return true;
    case FuncKeyMappedModifiedType::kFuncKeyMapped:
      return false;
  }
  return false;
}

void FuncKeyMappedMan::EncodeFuncKeyMapped(net::OutPacket& packet,
                                           const bool beast_tamer) const {
  if (!beast_tamer) {
    func_key_mapped.EncodeAll(packet);
    return;
  }
  const BeastTamerFuncKeyLayouts& layouts = beast_tamer_func_key_mapped;
  for (size_t layout = 0; layout < kBeastTamerFuncKeyLayoutCount; ++layout) {
    layouts[layout].EncodeAll(packet);
  }
}

}  // namespace lonems::user
