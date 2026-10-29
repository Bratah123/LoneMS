#ifndef LONEMS_GAME_SKILL_SKILL_EVENT_H_
#define LONEMS_GAME_SKILL_SKILL_EVENT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "game/skill/skill_id.h"
#include "game/stat/temporary_stat.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::wz {
class SkillEntry;
}  // namespace lonems::wz

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::combat {
struct AttackResult;
}  // namespace lonems::game::combat

namespace lonems::game::summoned {
class Summoned;
enum class SummonedLeaveType : uint8_t;
}  // namespace lonems::game::summoned

namespace lonems::game::skill {

// What a skill reacts to. Each fires where the client runs its own code
enum class SkillEvent : uint8_t {
  // LP 44 after ValidateStat 0x1710907, SetField with CharacterData 0xCF6E3C
  kStatChanged,
  // An accepted attack after its damage and kills, before its attack handler
  kAttackResolved,
  // A mob hit before its damage applies
  kHit,
  // The temporary stats of one reason ended, after their LP 46
  kTemporaryStatEnded,
  // The end of Field::AddUser, after every enter packet
  kEnterField,
  // HP fell to 0, after the death EXP loss
  kDeath,
  // A summon left the pool, after its LP 748
  kSummonedRemoved,
  kCount,
};

inline constexpr size_t kSkillEventCount =
    static_cast<size_t>(SkillEvent::kCount);
// The most entries of one reason a kTemporaryStatEnded event carries
inline constexpr size_t kMaxEndedTemporaryStats = 8;
// The most hooks one user subscribes to, over every event
inline constexpr size_t kMaxSkillEventSubscriptions = 16;
// The most skills one user keeps SkillValues for
inline constexpr size_t kMaxSkillValueSkills = 4;
// The values SkillValues keeps per skill
inline constexpr size_t kSkillValueCount = 3;

enum class TemporaryStatEndReason : uint8_t {
  // CP 230 or a server reset by reason
  kCancelled,
  // The field tick found the expiry passed
  kExpired,
};

struct SkillEventData {
  struct StatChanged {
    // The CS_* mask LP 44 carried, 0 for SetField
    uint64_t flags = 0;
    bool set_field = false;
  };
  struct AttackResolved {
    const combat::AttackResult* result = nullptr;
    int32_t skill_id = 0;
  };
  struct Hit {
    int32_t damage = 0;
    bool lethal = false;
    // Set by a hook that kept the user alive: no damage, no later hooks
    bool prevented = false;
  };
  struct TemporaryStatEnded {
    // A copy of every entry of the reason that ended
    std::span<const stat::TemporaryStatEntry> entries;
    TemporaryStatEndReason reason = TemporaryStatEndReason::kCancelled;
  };
  struct SummonedRemoved {
    // Already gone from the pool
    const summoned::Summoned* summoned = nullptr;
    summoned::SummonedLeaveType leave{};
  };

  // Nonzero runs only that skill's hooks: the reason that ended, the summon
  int32_t subject_skill_id = 0;
  StatChanged stat_changed;
  AttackResolved attack_resolved;
  Hit hit;
  TemporaryStatEnded temporary_stat_ended;
  SummonedRemoved summoned_removed;
};

// The learned level, 0 for a buff or value held without the skill
using SkillEventHook = void (*)(user::User& user, const wz::SkillEntry& skill,
                                int32_t level, SkillEventData& event);

// Per-user hook values the client keeps in CWvsContext and no packet sends
class SkillValues {
 public:
  [[nodiscard]] int64_t Get(int32_t skill_id, size_t index) const;
  [[nodiscard]] bool Has(int32_t skill_id) const;
  // False when kMaxSkillValueSkills other skills hold values
  bool Set(int32_t skill_id, size_t index, int64_t value);
  void Clear(int32_t skill_id);
  [[nodiscard]] size_t size() const { return count_; }
  template <typename Visit>
  void ForEachSkill(const Visit& visit) const {
    for (size_t i = 0; i < count_; ++i) {
      visit(entries_[i].skill_id);
    }
  }

 private:
  struct Entry {
    int32_t skill_id = 0;
    std::array<int64_t, kSkillValueCount> values{};
  };

  std::array<Entry, kMaxSkillValueSkills> entries_{};
  size_t count_ = 0;
};

// False makes PassiveSkillData::Update skip the skill's level data
using PassiveSkillGate = bool (*)(const SkillValues* values);

// Hooks run while the skill is learned, a buff reason or in SkillValues
class SkillEventSubscriptions {
 public:
  void Rebuild(const character::CharacterData& character,
               const stat::TemporaryStats& temporary,
               const SkillValues& values);
  // Indexes into the frozen hook table, in the order they run
  [[nodiscard]] std::span<const uint16_t> Get(SkillEvent event) const;
  [[nodiscard]] bool empty() const { return count_ == 0; }
  [[nodiscard]] size_t size() const { return count_; }
  // True when a hook could not be subscribed for lack of room
  [[nodiscard]] bool overflowed() const { return overflowed_; }

 private:
  std::array<uint16_t, kMaxSkillEventSubscriptions> hooks_{};
  std::array<uint8_t, kSkillEventCount + 1> begin_{};
  uint8_t count_ = 0;
  bool overflowed_ = false;
};

[[nodiscard]] std::string_view SkillEventName(SkillEvent event);

// Static init only, before FreezeSkillEvents
void RegisterSkillEvent(int32_t skill_id, SkillEvent event,
                        SkillEventHook hook);
void RegisterPassiveSkillGate(int32_t skill_id, PassiveSkillGate gate);
// Sorts the tables. False on a duplicate or an id Skill.wz lacks
[[nodiscard]] bool FreezeSkillEvents();
// nullptr when the skill's level data always applies
[[nodiscard]] PassiveSkillGate FindPassiveSkillGate(int32_t skill_id);
// The skill id and event of one frozen hook, for logs and commands
[[nodiscard]] int32_t SkillEventHookSkill(uint16_t hook);
[[nodiscard]] SkillEvent SkillEventHookEvent(uint16_t hook);
// Runs the user's subscribed hooks of the event in ascending skill id order
void RunSkillEvents(user::User& user, SkillEvent event, SkillEventData& data);
// The same over hooks copied before a change that may unsubscribe them
void RunSkillEvents(user::User& user, SkillEvent event, SkillEventData& data,
                    std::span<const uint16_t> hooks);

// Taken before a reset, so a reason's kTemporaryStatEnded hooks still run
class TemporaryStatEndWatch {
 public:
  TemporaryStatEndWatch(const SkillEventSubscriptions& subscriptions,
                        const stat::TemporaryStats& temporary);
  // One kTemporaryStatEnded per reason whose entries the user no longer holds
  void Fire(user::User& user, TemporaryStatEndReason reason) const;

 private:
  std::array<uint16_t, kMaxSkillEventSubscriptions> hooks_{};
  size_t hook_count_ = 0;
  std::array<stat::TemporaryStatEntry, kMaxEndedTemporaryStats> entries_{};
  size_t entry_count_ = 0;
};

}  // namespace lonems::game::skill

#define LONEMS_SKILL_EVENT_CONCAT_INNER(a, b) a##b
#define LONEMS_SKILL_EVENT_CONCAT(a, b) LONEMS_SKILL_EVENT_CONCAT_INNER(a, b)
#define LONEMS_SKILL_EVENT_IMPL(skill_id, skill_event, counter)           \
  static void LONEMS_SKILL_EVENT_CONCAT(LoneMSSkillEvent, counter)(       \
      ::lonems::user::User & user, const ::lonems::wz::SkillEntry& skill, \
      int32_t level, ::lonems::game::skill::SkillEventData& event);       \
  [[maybe_unused]] static const bool LONEMS_SKILL_EVENT_CONCAT(           \
      kLoneMSSkillEventRegistered, counter) = [] {                        \
    ::lonems::game::skill::RegisterSkillEvent(                            \
        ::lonems::game::skill::SkillIdValue(skill_id), skill_event,       \
        &LONEMS_SKILL_EVENT_CONCAT(LoneMSSkillEvent, counter));           \
    return true;                                                          \
  }();                                                                    \
  static void LONEMS_SKILL_EVENT_CONCAT(LoneMSSkillEvent, counter)(       \
      [[maybe_unused]] ::lonems::user::User & user,                       \
      [[maybe_unused]] const ::lonems::wz::SkillEntry& skill,             \
      [[maybe_unused]] int32_t level,                                     \
      [[maybe_unused]] ::lonems::game::skill::SkillEventData& event)
#define LONEMS_SKILL_EVENT(skill_id, skill_event) \
  LONEMS_SKILL_EVENT_IMPL(skill_id, skill_event, __COUNTER__)

#define LONEMS_PASSIVE_SKILL_GATE_IMPL(skill_id, counter)                 \
  static bool LONEMS_SKILL_EVENT_CONCAT(LoneMSPassiveSkillGate, counter)( \
      const ::lonems::game::skill::SkillValues* values);                  \
  [[maybe_unused]] static const bool LONEMS_SKILL_EVENT_CONCAT(           \
      kLoneMSPassiveSkillGateRegistered, counter) = [] {                  \
    ::lonems::game::skill::RegisterPassiveSkillGate(                      \
        ::lonems::game::skill::SkillIdValue(skill_id),                    \
        &LONEMS_SKILL_EVENT_CONCAT(LoneMSPassiveSkillGate, counter));     \
    return true;                                                          \
  }();                                                                    \
  static bool LONEMS_SKILL_EVENT_CONCAT(LoneMSPassiveSkillGate, counter)( \
      [[maybe_unused]] const ::lonems::game::skill::SkillValues* values)
#define LONEMS_PASSIVE_SKILL_GATE(skill_id) \
  LONEMS_PASSIVE_SKILL_GATE_IMPL(skill_id, __COUNTER__)

#endif  // LONEMS_GAME_SKILL_SKILL_EVENT_H_
