#ifndef LONEMS_GAME_MOB_SEPERATE_SOUL_H_
#define LONEMS_GAME_MOB_SEPERATE_SOUL_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

// DecodeTemporary 0xD2A32C -> MobStat +0x378, nonzero draws P.u on the body
inline constexpr size_t kSeperateSoulPActiveExtra = 0;
// DecodeTemporary 0xD2A339 -> MobStat +0x37C, DamageInfoUpdate mirrors hits
inline constexpr size_t kSeperateSoulPDummyExtra = 1;
// DecodeTemporary 0xD2A349 -> MobStat +0x380, no client reader
inline constexpr size_t kSeperateSoulPTimeExtra = 2;
// DecodeTemporary 0xD2A356 -> MobStat +0x384, no client reader
inline constexpr size_t kSeperateSoulPUnreadWExtra = 3;
// DecodeTemporary 0xD2A361 -> MobStat +0x388, UpdateAffectedSkillList's skill
inline constexpr size_t kSeperateSoulPSkillExtra = 4;
// DecodeTemporary 0xD2A37D -> MobStat +0x38C, PDamageForPvM's intake cut
inline constexpr size_t kSeperateSoulCIntakeCutExtra = 0;
// DecodeTemporary 0xD2A38A -> MobStat +0x390, nonzero fixes and grays the mob
inline constexpr size_t kSeperateSoulCBodyExtra = 1;
// DecodeTemporary 0xD2A398 -> MobStat +0x394, no client reader
inline constexpr size_t kSeperateSoulCTimeExtra = 2;
// DecodeTemporary 0xD2A3A5 -> MobStat +0x398, no client reader
inline constexpr size_t kSeperateSoulCUnreadWExtra = 3;

// UpdateAffectedSkillList 0xAC186D draws the affected skill while P.n != 0
inline constexpr int32_t kSeperateSoulPActive = 1;
// MobStat +0x380 / +0x394, a u16 no client code reads
inline constexpr int32_t kUnreadSeperateSoulTime = 0;
// MobStat +0x384 / +0x398, a u32 no client code reads
inline constexpr int32_t kUnreadSeperateSoulW = 0;

// At most this many split souls in one field at a time
inline constexpr size_t kMaxSeperateSoulsPerField = 64;

// What a split gives the body and its dummy
struct SeperateSoulSplit {
  // The character whose skill split the soul
  uint32_t owner = 0;
  // P.u, the affected skill the body shows
  int32_t skill_id = 0;
  // C.n, the percent less damage the dummy takes
  int32_t intake_cut = 0;
  // The percent a kill of the body adds to its EXP
  int32_t exp_bonus_r = 0;
  MobStatClock::time_point end;
};

// One body and the dummy that shares its HP
struct SeperateSoulLink {
  uint32_t body = 0;
  // 0 once the dummy left before the body
  uint32_t dummy = 0;
  uint32_t owner = 0;
  MobStatClock::time_point end;
};

// The split souls of one field, at most kMaxSeperateSoulsPerField
class SeperateSoulLinks {
 public:
  [[nodiscard]] bool full() const { return count_ == links_.size(); }
  [[nodiscard]] std::span<const SeperateSoulLink> links() const {
    return std::span(links_).first(count_);
  }
  // Dummies still in the field
  [[nodiscard]] size_t dummy_count() const;
  [[nodiscard]] const SeperateSoulLink* FindByBody(uint32_t body) const;
  // False when full or the body is already linked
  bool Add(const SeperateSoulLink& link);
  // Drops the body's link. Its dummy id, 0 when it had none left
  uint32_t TakeByBody(uint32_t body);
  // The dummy left on its own, so its body's link waits for its release
  void ForgetDummy(uint32_t dummy);

 private:
  std::array<SeperateSoulLink, kMaxSeperateSoulsPerField> links_{};
  size_t count_ = 0;
};

// CMob::IsSeperateSoulDummy: SeperateSoulC whose r names the body
[[nodiscard]] bool IsSeperateSoulDummy(const Mob& mob);
// CMob::IsSeperateSoulOriginal: SeperateSoulP whose r names the dummy
[[nodiscard]] bool IsSeperateSoulOriginal(const Mob& mob);
// The body a dummy shares its HP with, 0 for a mob that is no dummy
[[nodiscard]] uint32_t GetSeperateSoulBody(const Mob& mob);
// The dummy of a split body, 0 for a mob that is not split
[[nodiscard]] uint32_t GetSeperateSoulDummy(const Mob& mob);
// CMob::IsPosFixed 0xA97D40 first test: a template that has no move ability
[[nodiscard]] bool IsPosFixedTemplate(const wz::MobTemplate& mob_template);
// Not a boss template nor fixed in place, elites split. Dummies answer true
[[nodiscard]] bool CanSeperateSoul(const Mob& mob);

// The dummy's SeperateSoulC, linked to the body
[[nodiscard]] MobTemporaryStatEntry MakeSeperateSoulC(
    uint32_t body, const SeperateSoulSplit& split);
// The body's SeperateSoulP, linked to the dummy
[[nodiscard]] MobTemporaryStatEntry MakeSeperateSoulP(
    uint32_t dummy, const SeperateSoulSplit& split);

}  // namespace lonems::game::mob

#endif  // LONEMS_GAME_MOB_SEPERATE_SOUL_H_
