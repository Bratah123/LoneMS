#ifndef LONEMS_GAME_CHARACTER_CHARACTER_STAT_H_
#define LONEMS_GAME_CHARACTER_CHARACTER_STAT_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "game/constants/skill/skill_constants.h"
#include "net/packet.h"

namespace lonems::game::character {

// GW_CharacterStat sCharacterName: DecodeBuffer of 13 bytes
inline constexpr size_t kCharacterNameLength = 13;
// ExtendSP lSPSet: one SPSet per job advancement, the server keeps 10
inline constexpr size_t kMaxSpSets = 10;
// CHARACTERCARD::Decode 0x6B53D0: nine CARD entries
inline constexpr size_t kCharacterCardCount = 9;
// GW_CharacterStat::Decode 0x6C50D0 sets nMixBaseHairColor to -1 first
inline constexpr uint8_t kNoMixHairColor = 0xFF;

// KMST CS_* bits of the u64 mask GW_CharacterStat::DecodeChangeStat reads
namespace cs {
inline constexpr uint64_t kSkin = 0x1;
inline constexpr uint64_t kFace = 0x2;
inline constexpr uint64_t kHair = 0x4;
inline constexpr uint64_t kLev = 0x10;
inline constexpr uint64_t kJob = 0x20;
inline constexpr uint64_t kStr = 0x40;
inline constexpr uint64_t kDex = 0x80;
inline constexpr uint64_t kInt = 0x100;
inline constexpr uint64_t kLuk = 0x200;
inline constexpr uint64_t kHp = 0x400;
inline constexpr uint64_t kMhp = 0x800;
inline constexpr uint64_t kMp = 0x1000;
inline constexpr uint64_t kMmp = 0x2000;
inline constexpr uint64_t kAp = 0x4000;
inline constexpr uint64_t kSp = 0x8000;
inline constexpr uint64_t kExp = 0x10000;
inline constexpr uint64_t kPop = 0x20000;
inline constexpr uint64_t kMoney = 0x40000;
inline constexpr uint64_t kFatigue = 0x80000;
inline constexpr uint64_t kCharismaExp = 0x100000;
inline constexpr uint64_t kInsightExp = 0x200000;
inline constexpr uint64_t kWillExp = 0x400000;
inline constexpr uint64_t kCraftExp = 0x800000;
inline constexpr uint64_t kSenseExp = 0x1000000;
inline constexpr uint64_t kCharmExp = 0x2000000;
inline constexpr uint64_t kNcsLimit = 0x4000000;
inline constexpr uint64_t kAlba = 0x8000000;
inline constexpr uint64_t kCharCard = 0x10000000;
inline constexpr uint64_t kPvp = 0x20000000;
inline constexpr uint64_t kPvpModeLevel = 0x40000000;
inline constexpr uint64_t kEventPoint = 0x80000000;
}  // namespace cs

// OnIncNonCombatStatEXPMessage 0x16F38B0 reads one i32 per bit in this order
inline constexpr size_t kNonCombatStatCount = 6;
inline constexpr std::array<uint64_t, kNonCombatStatCount> kNonCombatStatFlags =
    {cs::kCharismaExp, cs::kInsightExp, cs::kWillExp,
     cs::kCraftExp,    cs::kSenseExp,   cs::kCharmExp};
using NonCombatStatExp = std::array<int32_t, kNonCombatStatCount>;

// The NonCombatStatExp entry of a cs::kCharismaExp to kCharmExp flag
[[nodiscard]] constexpr size_t NonCombatStatIndex(const uint64_t flag) {
  return static_cast<size_t>(std::ranges::find(kNonCombatStatFlags, flag) -
                             kNonCombatStatFlags.begin());
}

// get_next_level_exp 0xD02F90 has no entry above level 250
inline constexpr uint8_t kMaxLevel = 250;

// KMST GENDER_*: a character's gender, or kNone for an item either can wear
enum class Gender : uint8_t {
  kMale = 0,
  kFemale = 1,
  kNone = 2,
};

struct SpSet {
  uint8_t job_level = 0;
  int32_t sp = 0;
};

struct ExtendSp {
  std::array<SpSet, kMaxSpSets> sp_sets{};
  uint8_t count = 0;

  [[nodiscard]] int32_t total_sp() const;

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct NonCombatStatDayLimit {
  int16_t charisma = 0;
  int16_t insight = 0;
  int16_t will = 0;
  int16_t craft = 0;
  int16_t sense = 0;
  int16_t charm = 0;
  uint8_t charm_by_cash_pr = 0;
  int64_t last_update_charm_by_cash_pr = 0;

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct CharacterCard {
  struct Card {
    uint32_t character_id = 0;
    uint8_t level = 0;
    int32_t job = 0;
  };

  std::array<Card, kCharacterCardCount> cards{};

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct CharacterStat {
  uint32_t character_id = 0;
  std::string character_name;
  uint8_t gender = 0;
  uint8_t skin = 0;
  int32_t face = 0;
  int32_t hair = 0;
  uint8_t mix_base_hair_color = kNoMixHairColor;
  uint8_t mix_add_hair_color = 0;
  uint8_t mix_hair_base_prob = 0;
  uint8_t level = 1;
  int16_t job = 0;
  int16_t str = 0;
  int16_t dex = 0;
  int16_t int_ = 0;
  int16_t luk = 0;
  int32_t hp = 0;
  int32_t max_hp = 0;
  int32_t mp = 0;
  int32_t max_mp = 0;
  int16_t ap = 0;
  int16_t sp = 0;
  ExtendSp extend_sp;
  int64_t exp = 0;
  int32_t pop = 0;
  int64_t money = 0;
  int32_t wp = 0;
  int32_t temp_exp = 0;
  uint32_t pos_map = 0;
  uint8_t portal = 0;
  int32_t unknown_258 = 0;
  int16_t sub_job = 0;
  int32_t def_face_acc = 0;
  uint8_t fatigue = 0;
  int32_t last_fatigue_update_time = 0;
  int32_t charisma_exp = 0;
  int32_t insight_exp = 0;
  int32_t will_exp = 0;
  int32_t craft_exp = 0;
  int32_t sense_exp = 0;
  int32_t charm_exp = 0;
  NonCombatStatDayLimit day_limit;
  int32_t pvp_exp = 0;
  uint8_t pvp_grade = 0;
  int32_t pvp_point = 0;
  uint8_t pvp_mode_level = constants::kPvpModeLevel;
  uint8_t pvp_mode_type = 0;
  int32_t event_point = 0;
  uint8_t alba_activity_id = 0;
  int64_t alba_start_time = 0;
  int32_t alba_duration = 0;
  bool alba_special_reward = false;
  int64_t account_last_logout = 0;

  // The card is the account deck, CharacterData::MakeCharacterCard
  void Encode(net::OutPacket& packet, const CharacterCard& card) const;
  void Decode(net::InPacket& packet, CharacterCard& card);
  // GW_CharacterStat::DecodeChangeStat 0x6C5650, the fields in cs flags
  void EncodeChangeStat(net::OutPacket& packet, uint64_t flags,
                        const CharacterCard& card) const;
  // GW_CharacterStat::DecodeChangeMixHairStat 0x6B4970
  void EncodeChangeMixHairStat(net::OutPacket& packet) const;
};

// The STR, DEX, INT or LUK field a single cs flag names, else null
[[nodiscard]] constexpr int16_t* BasicStatField(CharacterStat& stat,
                                                const uint64_t flag) {
  switch (flag) {
    case cs::kStr:
      return &stat.str;
    case cs::kDex:
      return &stat.dex;
    case cs::kInt:
      return &stat.int_;
    case cs::kLuk:
      return &stat.luk;
    default:
      return nullptr;
  }
}

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_CHARACTER_STAT_H_
