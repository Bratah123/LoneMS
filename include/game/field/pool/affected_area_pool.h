#ifndef LONEMS_GAME_FIELD_POOL_AFFECTED_AREA_POOL_H_
#define LONEMS_GAME_FIELD_POOL_AFFECTED_AREA_POOL_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/constants/skill/skill_constants.h"
#include "game/field/field_state.h"
#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::mob {
class Mob;
}

namespace lonems::game::field {
class Field;

using AffectedAreaClock = std::chrono::steady_clock;

// AFFECTEDAREA +0x38, in field coordinates
struct AffectedAreaRect {
  int32_t left = 0;
  int32_t top = 0;
  int32_t right = 0;
  int32_t bottom = 0;

  [[nodiscard]] bool Contains(FieldPoint point, int32_t slack = 0) const;
  // The mob's body when it has a MobGeometry, its point otherwise
  [[nodiscard]] bool ContainsMob(const mob::Mob& mob, int32_t slack = 0) const;
};

// The skill's lt / rb around the point, mirrored when it faces right
[[nodiscard]] std::optional<AffectedAreaRect> MakeSkillRect(
    const wz::SkillLevelData& data, FieldPoint point, bool left);
// The same with lt2 / rb2
[[nodiscard]] std::optional<AffectedAreaRect> MakeSkillSecondRect(
    const wz::SkillLevelData& data, FieldPoint point, bool left);

enum class AffectedAreaType : uint8_t {
  kUserSkill = 0,
  kMob = 1,
};

inline constexpr size_t kMaxMobAffectedAreas = 32;
inline constexpr uint32_t kNoAffectedAreaElement = 0;
inline constexpr uint32_t kMobAreaForceElement = 8;

[[nodiscard]] uint32_t GetAffectedAreaElement(std::string_view elem_attr);

struct AreaDotHit {
  uint32_t mob_id = 0;
  AffectedAreaClock::time_point time;
};

// RemakeAssistHuntingUpdate 0x4B90B0: the attack phase, then the reload phase
struct AffectedAreaPhase {
  std::chrono::milliseconds attack{0};
  std::chrono::milliseconds reload{0};
};

// OnAffectedAreaCreated 0x4C6990 -> AFFECTEDAREA+40 / +44 for 33111013
[[nodiscard]] std::optional<AffectedAreaPhase> GetAffectedAreaPhase(
    int32_t skill_id, const wz::SkillLevelData& data);

// One area on the field (client AFFECTEDAREA)
struct AffectedArea {
  ObjectId id = 0;
  AffectedAreaType type = AffectedAreaType::kUserSkill;
  uint32_t owner_id = 0;
  int32_t skill_id = 0;
  uint8_t level = 0;
  uint16_t start_delay = 0;
  AffectedAreaRect rect;
  int16_t x = 0;
  int16_t y = 0;
  // AFFECTEDAREA+0x7C, Effect_SkillUse's flip: the owner faced right
  bool flip = false;
  // AFFECTEDAREA+0x74, the level of the area's hyper skill
  uint32_t option = 0;
  std::optional<bool> option_flag;
  // AFFECTEDAREA+0xB4, GetAffectAreaByPoint 0x4BBB20 matches the user's team
  uint32_t team = 0;
  uint32_t force = 0;
  uint32_t elem_attr = kNoAffectedAreaElement;
  AffectedAreaClock::time_point created;
  AffectedAreaClock::time_point expires;
  AffectedAreaClock::time_point next_tick;
  // Holy Fountain's uses left. 0 for an area without uses
  int32_t uses_left = 0;
  std::array<AreaDotHit, constants::kMaxAreaDotMobs> dot_hits{};
  size_t dot_hit_count = 0;
  // An area that alternates attacking and reloading, nullopt attacks always
  std::optional<AffectedAreaPhase> phase;

  // (now - created) mod (attack + reload) < attack, widened by slack
  [[nodiscard]] bool IsInAttackPhase(
      AffectedAreaClock::time_point now,
      AffectedAreaClock::duration slack =
          AffectedAreaClock::duration::zero()) const;
};

inline constexpr std::chrono::milliseconds kAffectedAreaDelayStep{100};

inline constexpr std::chrono::milliseconds kAr01InFlightWindow{1000};
// How far the server position may trail the client's across an ar01 edge
inline constexpr int32_t kAr01EdgeSlack = constants::kPartySkillRangeSlackX;
// Removed ar01 areas the pool remembers for the in-flight value
inline constexpr size_t kMaxRemovedAr01Areas = 4;

// What GetAffectAreaByPoint 0x4BBB20 is asked for one attack
struct Ar01AreaQuery {
  uint32_t character_id = 0;
  // CUser+0xBB40, compared with AFFECTEDAREA+0xB4
  uint32_t team = 0;
  // The attacker's party, any id may own a counted area
  std::span<const uint32_t> party_ids;
  FieldPoint point;
  AffectedAreaClock::time_point now;
};

// GetAr01AreaPAD 0x4BBD80 for the server's state
struct Ar01AreaPad {
  int32_t pad = 0;
  // The value the client may hold for an area in flight or near its edge
  std::optional<int32_t> alternative;
};

// What an ar01 area leaves behind for the in-flight window
struct RemovedAr01Area {
  uint32_t owner_id = 0;
  uint32_t team = 0;
  uint8_t level = 0;
  uint32_t option = 0;
  AffectedAreaRect rect;
  AffectedAreaClock::time_point removed;
};

// Client CAffectedAreaPool
class AffectedAreaPool {
 public:
  // LP 846 to the field. Null when the field holds the most areas
  const AffectedArea* Create(AffectedArea area, const UserPool& users);
  // A CP 229 area: the skill rect at the point, time s, removed with its owner
  const AffectedArea* CreateSkillArea(
      uint32_t owner_id, const wz::SkillEntry& skill, int32_t level,
      FieldPoint point, bool left, std::optional<AffectedAreaPhase> phase,
      AffectedAreaClock::time_point now, const UserPool& users);
  const AffectedArea* CreateMobSkillArea(
      uint32_t mob_id, int32_t skill_id, int32_t level,
      const wz::MobSkillLevelData& data, FieldPoint mob_position,
      bool facing_left, AffectedAreaClock::time_point now,
      const UserPool& users, uint16_t start_delay = 0);
  const AffectedArea* CreateMobAreaForce(
      uint32_t mob_id, int32_t skill_id, int32_t level,
      const wz::MobSkillLevelData& data, FieldPoint mob_position,
      bool facing_left, const AffectedAreaRect& rect_without_range,
      uint32_t force, AffectedAreaClock::time_point now, const UserPool& users);
  // LP 848, explode only matters to a Poison Mist
  void Remove(ObjectId id, bool explode, const UserPool& users);
  void RemoveOwned(uint32_t owner_id, const UserPool& users);
  void RemoveOwnedByMob(uint32_t mob_id, const UserPool& users);
  size_t RemoveMobAreas(uint32_t mob_id, int32_t skill_id,
                        const UserPool& users);
  [[nodiscard]] const AffectedArea* FindMobAreaAt(FieldPoint point,
                                                  int32_t skill_id,
                                                  int32_t level,
                                                  int32_t slack) const;
  [[nodiscard]] size_t mob_area_count() const { return mob_area_count_; }
  bool TakeUserTick(ObjectId id, uint32_t character_id,
                    AffectedAreaClock::duration min_interval,
                    AffectedAreaClock::time_point now);

  [[nodiscard]] const AffectedArea* Find(ObjectId id) const {
    return areas_.Find(id);
  }
  [[nodiscard]] std::span<const AffectedArea> areas() const {
    return areas_.objects();
  }
  [[nodiscard]] size_t CountOwned(uint32_t owner_id, int32_t skill_id) const;
  // Live areas of a skill with a LONEMS_AFFECTED_AREA_ATTACK hook
  [[nodiscard]] size_t attack_hooked_count() const {
    return attack_hooked_count_;
  }
  // The owner's oldest area of the skill
  [[nodiscard]] std::optional<ObjectId> FindOldestOwned(uint32_t owner_id,
                                                        int32_t skill_id) const;
  // GetAffectAreaByPoint 0x4BBB20 for 35120002, then GetAr01AreaPAD's value
  [[nodiscard]] Ar01AreaPad GetAr01AreaPad(const Ar01AreaQuery& query) const;

  // False when the area hit the mob sooner than min_interval ago
  bool TakeDotHit(ObjectId id, uint32_t mob_id,
                  AffectedAreaClock::duration min_interval,
                  AffectedAreaClock::time_point now);
  // One use, removing the area with its last. False when none was left
  bool TakeUse(ObjectId id, const UserPool& users);

  // LP 846 per area to a user entering
  void SendEnterField(const user::User& user) const;
  [[nodiscard]] bool NeedsUpdate(AffectedAreaClock::time_point now) const {
    return party_area_buffs_dirty_ || now >= next_update_;
  }
  // Removes expired areas with LP 848. Writes the areas whose tick is due
  size_t Update(AffectedAreaClock::time_point now, const UserPool& users,
                std::span<ObjectId, constants::kMaxAreasPerField> due);

 private:
  ObjectSlots<AffectedArea> areas_;
  std::array<RemovedAr01Area, kMaxRemovedAr01Areas> removed_ar01_areas_{};
  size_t next_removed_ar01_area_ = 0;
  size_t attack_hooked_count_ = 0;
  size_t mob_area_count_ = 0;
  bool party_area_buffs_dirty_ = false;
  AffectedAreaClock::time_point next_update_ =
      AffectedAreaClock::time_point::max();
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_AFFECTED_AREA_POOL_H_
