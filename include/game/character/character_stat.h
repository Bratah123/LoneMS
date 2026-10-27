#ifndef LONEMS_GAME_CHARACTER_CHARACTER_STAT_H_
#define LONEMS_GAME_CHARACTER_CHARACTER_STAT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "net/packet.h"

namespace lonems::game::character {

// GW_CharacterStat sCharacterName: DecodeBuffer of 13 bytes.
inline constexpr size_t kCharacterNameLength = 13;
// ExtendSP lSPSet: one SPSet per job advancement, the server keeps 10.
inline constexpr size_t kMaxSpSets = 10;
// CHARACTERCARD::Decode 0x6B53D0: nine CARD entries.
inline constexpr size_t kCharacterCardCount = 9;
// GW_CharacterStat::Decode 0x6C50D0 sets nMixBaseHairColor to -1 first.
inline constexpr uint8_t kNoMixHairColor = 0xFF;

// KMST GENDER_*: a character's gender, or kNone for an item either can wear.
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
  uint8_t pvp_mode_level = 0;
  uint8_t pvp_mode_type = 0;
  int32_t event_point = 0;
  uint8_t alba_activity_id = 0;
  int64_t alba_start_time = 0;
  int32_t alba_duration = 0;
  bool alba_special_reward = false;
  CharacterCard character_card;
  int64_t account_last_logout = 0;

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_CHARACTER_STAT_H_
