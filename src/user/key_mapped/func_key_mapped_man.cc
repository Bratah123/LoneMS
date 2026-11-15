#include "user/key_mapped/func_key_mapped_man.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

#include "game/skill/skill_id.h"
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

constexpr FuncKeyMap MakeFuncKeyMap(
    const std::span<const DefaultFuncKey> keys) {
  FuncKeyMap map{};
  for (const DefaultFuncKey& key : keys) {
    map[key.key] = {.type = key.type, .id = key.id};
  }
  return map;
}

constexpr std::array<FuncKeyMap, 2> kDefaultFuncKeyMaps = {
    MakeFuncKeyMap(kBasicFuncKeys), MakeFuncKeyMap(kSecondaryFuncKeys)};

}  // namespace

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
  return kDefaultFuncKeyMaps[static_cast<size_t>(type)];
}

BeastTamerFuncKeyLayouts::BeastTamerFuncKeyLayouts(
    const BeastTamerFuncKeyLayouts& other)
    : layouts_(other.layouts_ != nullptr
                   ? std::make_unique<Layouts>(*other.layouts_)
                   : nullptr) {}

BeastTamerFuncKeyLayouts& BeastTamerFuncKeyLayouts::operator=(
    const BeastTamerFuncKeyLayouts& other) {
  if (this != &other) {
    layouts_ = other.layouts_ != nullptr
                   ? std::make_unique<Layouts>(*other.layouts_)
                   : nullptr;
  }
  return *this;
}

const FuncKeyMap& BeastTamerFuncKeyLayouts::operator[](
    const size_t layout) const {
  static constexpr FuncKeyMap kEmptyLayout{};
  if (layouts_ == nullptr) {
    return kEmptyLayout;
  }
  const Layouts& layouts = *layouts_;
  return layouts[layout];
}

FuncKeyMap& BeastTamerFuncKeyLayouts::operator[](const size_t layout) {
  return Allocate()[layout];
}

void BeastTamerFuncKeyLayouts::Fill(const FuncKeyMap& map) {
  Allocate().fill(map);
}

BeastTamerFuncKeyLayouts::Layouts& BeastTamerFuncKeyLayouts::Allocate() {
  if (layouts_ == nullptr) {
    layouts_ = std::make_unique<Layouts>();
  }
  return *layouts_;
}

bool operator==(const BeastTamerFuncKeyLayouts& left,
                const BeastTamerFuncKeyLayouts& right) {
  for (size_t layout = 0; layout < kBeastTamerFuncKeyLayoutCount; ++layout) {
    if (left[layout] != right[layout]) {
      return false;
    }
  }
  return true;
}

FuncKeyMappedMan FuncKeyMappedMan::Default(const KeySettingType type) {
  FuncKeyMappedMan man;
  man.func_key_mapped = DefaultFuncKeyMap(type);
  man.beast_tamer_func_key_mapped.Fill(man.func_key_mapped);
  return man;
}

bool IsKnownFuncKeyType(const uint8_t type) {
  return type <= static_cast<uint8_t>(FuncKeyType::kMacro);
}

void FuncKeyMappedMan::SetFuncKeyMapped(
    const size_t key, const FuncKeyMapped& mapped,
    const std::optional<size_t> beast_tamer_layout) {
  const FuncKeyMapped old = func_key_mapped[key];
  func_key_mapped[key] = mapped;
  if (!beast_tamer_layout ||
      *beast_tamer_layout >= kBeastTamerFuncKeyLayoutCount) {
    return;
  }
  // SaveFuncKeyMap 0x8BB033 copies only non-skill, non-macro keys to layouts
  const auto is_shared = [](const FuncKeyType type) {
    return type != FuncKeyType::kNone && type != FuncKeyType::kSkill &&
           type != FuncKeyType::kMacro;
  };
  for (size_t index = 0; index < kBeastTamerFuncKeyLayoutCount; ++index) {
    FuncKeyMap& layout = beast_tamer_func_key_mapped[index];
    if (index == *beast_tamer_layout || is_shared(mapped.type) ||
        (is_shared(old.type) && mapped.type == FuncKeyType::kNone)) {
      layout[key] = mapped;
    } else if (is_shared(old.type)) {
      layout[key].type = FuncKeyType::kNone;
    }
  }
}

void FuncKeyMappedMan::ApplyBeastTamerLayout(const size_t layout) {
  if (layout >= kBeastTamerFuncKeyLayoutCount) {
    return;
  }
  func_key_mapped = beast_tamer_func_key_mapped[layout];
  const FuncKeyMapped critter_select{
      .type = FuncKeyType::kSkill,
      .id = game::skill::SkillIdValue(
          game::skill::SkillId::kBeastTamerJrCritterSelect)};
  if (std::ranges::contains(func_key_mapped, critter_select) ||
      func_key_mapped[kCritterSelectKey].type != FuncKeyType::kNone) {
    return;
  }
  SetFuncKeyMapped(kCritterSelectKey, critter_select, layout);
}

void FuncKeyMappedMan::MapCritterSelect() {
  const FuncKeyMapped critter_select{
      .type = FuncKeyType::kSkill,
      .id = game::skill::SkillIdValue(
          game::skill::SkillId::kBeastTamerJrCritterSelect)};
  func_key_mapped[kCritterSelectKey] = critter_select;
  for (size_t layout = 0; layout < kBeastTamerFuncKeyLayoutCount; ++layout) {
    beast_tamer_func_key_mapped[layout][kCritterSelectKey] = critter_select;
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
    for (const FuncKeyMapped& key : func_key_mapped) {
      key.Encode(packet);
    }
    return;
  }
  const BeastTamerFuncKeyLayouts& layouts = beast_tamer_func_key_mapped;
  for (size_t layout = 0; layout < kBeastTamerFuncKeyLayoutCount; ++layout) {
    for (const FuncKeyMapped& key : layouts[layout]) {
      key.Encode(packet);
    }
  }
}

}  // namespace lonems::user
