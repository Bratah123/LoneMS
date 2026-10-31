#ifndef LONEMS_USER_KEY_MAPPED_FUNC_KEY_MAPPED_MAN_H_
#define LONEMS_USER_KEY_MAPPED_FUNC_KEY_MAPPED_MAN_H_

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iterator>

#include "net/packet.h"
#include "util/cow_ptr.h"

namespace lonems::user {

// SHORTCUT_NO: the keys of CFuncKeyMappedMan m_aFuncKeyMapped
inline constexpr size_t kShortcutNo = 89;

// sub_8BA830 0x8BA830: Beast Tamer layouts at CFuncKeyMappedMan+1140
inline constexpr size_t kBeastTamerFuncKeyLayoutCount = 5;

// CLogin m_nKeySettingType picks a default layout. Any other value is basic
enum class KeySettingType : int32_t {
  kBasic = 0,
  kSecondary = 1,
};

[[nodiscard]] KeySettingType ToKeySettingType(int32_t value);

// FUNCKEY_MAPPED nType. Descriptive names, the KMST PDB has no enum
enum class FuncKeyType : uint8_t {
  kNone = 0,
  kSkill = 1,
  kConsumeItem = 2,
  kUnknownItem3 = 3,
  kMenu = 4,
  kAction = 5,
  kEmotion = 6,
  kUnknownItem7 = 7,
  kMacro = 8,
};

// FUNCKEY_MAPPED: nType and nID, five packed bytes
struct FuncKeyMapped {
  FuncKeyType type = FuncKeyType::kNone;
  int32_t id = 0;

  friend bool operator==(const FuncKeyMapped&, const FuncKeyMapped&) = default;

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

[[nodiscard]] bool IsKnownFuncKeyType(uint8_t type);

// Compact CoW sparse overlay over an 89-slot base layout (empty, basic, or
// secondary). Default and untouched preset layouts take zero heap allocations,
// and snapshots share customized overrides in O(1).
class FuncKeyMap {
 public:
  enum class Base : uint8_t {
    kEmpty = 0,
    kBasic = 1,
    kSecondary = 2,
  };

  struct Entry {
    uint8_t key = 0;
    FuncKeyType type = FuncKeyType::kNone;
    int32_t id = 0;

    friend bool operator==(const Entry&, const Entry&) = default;
  };

  // NOLINTNEXTLINE(cppcoreguidelines-special-member-functions)
  class SlotRef {
   public:
    constexpr SlotRef(FuncKeyMap* map, size_t key) noexcept
        : map_(map), key_(key) {}
    SlotRef& operator=(const FuncKeyMapped& mapped) {
      map_->Set(key_, mapped);
      return *this;
    }
    SlotRef& operator=(const SlotRef& other) {
      if (this != &other && (map_ != other.map_ || key_ != other.key_)) {
        map_->Set(key_, static_cast<FuncKeyMapped>(other));
      }
      return *this;
    }
    // NOLINTNEXTLINE(google-explicit-constructor)
    constexpr operator FuncKeyMapped() const noexcept {
      return map_->Get(key_);
    }

    friend bool operator==(const SlotRef& left,
                           const FuncKeyMapped& right) noexcept {
      return static_cast<FuncKeyMapped>(left) == right;
    }

   private:
    FuncKeyMap* map_;
    size_t key_;
  };

  class ConstIterator {
   public:
    using iterator_category = std::random_access_iterator_tag;
    using iterator_concept = std::random_access_iterator_tag;
    using value_type = FuncKeyMapped;
    using difference_type = ptrdiff_t;
    using pointer = void;
    using reference = FuncKeyMapped;

    constexpr ConstIterator() = default;
    constexpr ConstIterator(const FuncKeyMap* map, size_t index) noexcept
        : map_(map), index_(index) {}

    [[nodiscard]] FuncKeyMapped operator*() const noexcept {
      return map_->Get(index_);
    }
    [[nodiscard]] FuncKeyMapped operator[](difference_type n) const noexcept {
      return map_->Get(static_cast<size_t>(static_cast<ptrdiff_t>(index_) + n));
    }

    ConstIterator& operator++() noexcept {
      ++index_;
      return *this;
    }
    ConstIterator operator++(int) noexcept {
      ConstIterator tmp = *this;
      ++index_;
      return tmp;
    }
    ConstIterator& operator--() noexcept {
      --index_;
      return *this;
    }
    ConstIterator operator--(int) noexcept {
      ConstIterator tmp = *this;
      --index_;
      return tmp;
    }
    ConstIterator& operator+=(difference_type n) noexcept {
      index_ = static_cast<size_t>(static_cast<ptrdiff_t>(index_) + n);
      return *this;
    }
    ConstIterator& operator-=(difference_type n) noexcept {
      index_ = static_cast<size_t>(static_cast<ptrdiff_t>(index_) - n);
      return *this;
    }

    friend ConstIterator operator+(ConstIterator it,
                                   difference_type n) noexcept {
      return it += n;
    }
    friend ConstIterator operator+(difference_type n,
                                   ConstIterator it) noexcept {
      return it += n;
    }
    friend ConstIterator operator-(ConstIterator it,
                                   difference_type n) noexcept {
      return it -= n;
    }
    friend difference_type operator-(const ConstIterator& a,
                                     const ConstIterator& b) noexcept {
      return static_cast<ptrdiff_t>(a.index_) -
             static_cast<ptrdiff_t>(b.index_);
    }
    friend bool operator==(const ConstIterator& a,
                           const ConstIterator& b) noexcept {
      return a.index_ == b.index_;
    }
    friend auto operator<=>(const ConstIterator& a,
                            const ConstIterator& b) noexcept {
      return a.index_ <=> b.index_;
    }

   private:
    const FuncKeyMap* map_ = nullptr;
    size_t index_ = 0;
  };

  constexpr FuncKeyMap() noexcept = default;
  constexpr explicit FuncKeyMap(Base base) noexcept : base_(base) {}

  FuncKeyMap(const FuncKeyMap& other) noexcept
      : slab_(other.slab_), base_(other.base_) {
    if (slab_ != nullptr) {
      slab_->refs.fetch_add(1, std::memory_order_relaxed);
    }
  }
  FuncKeyMap& operator=(const FuncKeyMap& other) noexcept {
    if (this != &other) {
      if (other.slab_ != nullptr) {
        other.slab_->refs.fetch_add(1, std::memory_order_relaxed);
      }
      Release();
      slab_ = other.slab_;
      base_ = other.base_;
    }
    return *this;
  }
  FuncKeyMap(FuncKeyMap&& other) noexcept
      : slab_(other.slab_), base_(other.base_) {
    other.slab_ = nullptr;
    other.base_ = Base::kEmpty;
  }
  FuncKeyMap& operator=(FuncKeyMap&& other) noexcept {
    if (this != &other) {
      Release();
      slab_ = other.slab_;
      base_ = other.base_;
      other.slab_ = nullptr;
      other.base_ = Base::kEmpty;
    }
    return *this;
  }
  ~FuncKeyMap() { Release(); }

  [[nodiscard]] static constexpr size_t size() noexcept { return kShortcutNo; }
  [[nodiscard]] FuncKeyMapped Get(size_t key) const noexcept;
  void Set(size_t key, const FuncKeyMapped& mapped);
  void ReserveOverrides(size_t capacity);

  [[nodiscard]] FuncKeyMapped operator[](size_t key) const noexcept {
    return Get(key);
  }
  [[nodiscard]] SlotRef operator[](size_t key) noexcept { return {this, key}; }

  [[nodiscard]] ConstIterator begin() const noexcept { return {this, 0}; }
  [[nodiscard]] ConstIterator end() const noexcept {
    return {this, kShortcutNo};
  }

  void EncodeAll(net::OutPacket& packet) const;
  [[nodiscard]] size_t CountNonEmpty() const noexcept;

  template <typename Visit>
  // NOLINTNEXTLINE(cppcoreguidelines-missing-std-forward)
  void ForEachNonEmpty(Visit&& visit) const {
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
      if (val != FuncKeyMapped{}) {
        visit(static_cast<uint8_t>(key), val);
      }
    }
  }

  friend bool operator==(const FuncKeyMap& left,
                         const FuncKeyMap& right) noexcept;

 private:
  struct alignas(8) Slab {
    std::atomic<uint32_t> refs{1};
    uint16_t size = 0;
    uint16_t cap = 0;

    [[nodiscard]] Entry* entries() noexcept {
      return reinterpret_cast<Entry*>(this + 1);
    }
    [[nodiscard]] const Entry* entries() const noexcept {
      return reinterpret_cast<const Entry*>(this + 1);
    }
  };

  [[nodiscard]] static const std::array<FuncKeyMapped, kShortcutNo>& BaseArray(
      Base base) noexcept;
  [[nodiscard]] static Slab* AllocateSlab(uint16_t cap);
  static void DestroySlab(Slab* slab) noexcept;
  void Release() noexcept {
    if (slab_ != nullptr &&
        slab_->refs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
      DestroySlab(slab_);
    }
    slab_ = nullptr;
  }

  Slab* slab_ = nullptr;
  Base base_ = Base::kEmpty;
};

static_assert(sizeof(FuncKeyMap) == 16);

// CFuncKeyMappedMan::DefaultFuncKeyMap 0x8BA790, the table at 0x1DFF2E8
[[nodiscard]] const FuncKeyMap& DefaultFuncKeyMap(KeySettingType type);

// CFuncKeyMappedMan::OnInit 0x8BB230 u8. Nonzero loads the client default
enum class FuncKeyMappedInitType : uint8_t {
  kMapped = 0,
  kDefault = 1,
};

// CP 346 first u32 (SaveFuncKeyMap, ChangePetConsume*ItemID)
enum class FuncKeyMappedModifiedType : int32_t {
  kFuncKeyMapped = 0,
  kPetConsumeItem = 1,
  kPetConsumeMpItem = 2,
  kPetConsumeAllCureItem = 3,
};

// The five Beast Tamer layouts, shared via CoW until customized
class BeastTamerFuncKeyLayouts {
 public:
  using Layouts = std::array<FuncKeyMap, kBeastTamerFuncKeyLayoutCount>;

  BeastTamerFuncKeyLayouts() = default;

  [[nodiscard]] static BeastTamerFuncKeyLayouts Default(KeySettingType type);

  [[nodiscard]] bool allocated() const noexcept {
    return static_cast<bool>(layouts_);
  }
  // An unallocated layout reads as empty keys
  [[nodiscard]] const FuncKeyMap& operator[](size_t layout) const;
  [[nodiscard]] FuncKeyMap& operator[](size_t layout);
  void Fill(const FuncKeyMap& map);
  void Release() noexcept { layouts_.reset(); }

  friend bool operator==(const BeastTamerFuncKeyLayouts& left,
                         const BeastTamerFuncKeyLayouts& right);

 private:
  explicit BeastTamerFuncKeyLayouts(util::CowPtr<Layouts> shared) noexcept
      : layouts_(std::move(shared)) {}

  util::CowPtr<Layouts> layouts_;
};

static_assert(sizeof(BeastTamerFuncKeyLayouts) == 8);

// CFuncKeyMappedMan: the key map and the pet potion items of one character
struct FuncKeyMappedMan {
  FuncKeyMap func_key_mapped;
  BeastTamerFuncKeyLayouts beast_tamer_func_key_mapped;
  int32_t pet_consume_item_id = 0;
  int32_t pet_consume_mp_item_id = 0;
  int32_t pet_consume_all_cure_item_id = 0;

  // sub_8BA830 0x8BA830 fills every Beast Tamer layout with the default
  [[nodiscard]] static FuncKeyMappedMan Default(KeySettingType type);

  // CFuncKeyMappedMan::OnInit 0x8BB230 after the u8. Beast Tamers read 5
  void EncodeFuncKeyMapped(net::OutPacket& packet, bool beast_tamer) const;

  // CFuncKeyMappedMan::SaveFuncKeyMap 0x8BAE50, one changed key
  void SetFuncKeyMapped(size_t key, const FuncKeyMapped& mapped,
                        bool beast_tamer);
  // CFuncKeyMappedMan::ChangePetConsume*ItemID 0x8BAAA0, 0x8BAB40, 0x8BABE0
  [[nodiscard]] bool SetPetConsumeItemId(FuncKeyMappedModifiedType type,
                                         int32_t item_id);

  friend bool operator==(const FuncKeyMappedMan&,
                         const FuncKeyMappedMan&) = default;
};

static_assert(sizeof(FuncKeyMappedMan) == 40);

}  // namespace lonems::user

#endif  // LONEMS_USER_KEY_MAPPED_FUNC_KEY_MAPPED_MAN_H_
