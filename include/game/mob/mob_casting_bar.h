#ifndef LONEMS_GAME_MOB_MOB_CASTING_BAR_H_
#define LONEMS_GAME_MOB_MOB_CASTING_BAR_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string_view>

#include "game/mob/mob_skill.h"
#include "game/mob/mob_stat_flag.h"
#include "util/rng.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

enum class MobCastingBreakRule : uint8_t {
  kCancleType,
  kDamageOrStatus,
};

enum class MobCastingFollowUpKind : uint8_t {
  kNone,
  kAttack,
  kSkill,
};

struct MobCastingFollowUp {
  MobCastingFollowUpKind kind = MobCastingFollowUpKind::kNone;
  uint8_t index = 0;
  int32_t weight = 0;

  [[nodiscard]] static constexpr MobCastingFollowUp Attack(
      const uint8_t attack_index) {
    return MobCastingFollowUp{.kind = MobCastingFollowUpKind::kAttack,
                              .index = attack_index};
  }
  [[nodiscard]] static constexpr MobCastingFollowUp Skill(const uint8_t slot) {
    return MobCastingFollowUp{.kind = MobCastingFollowUpKind::kSkill,
                              .index = slot};
  }
};

inline constexpr size_t kMaxMobCastingFollowUps = 8;

struct MobCastingFollowUps {
  std::array<MobCastingFollowUp, kMaxMobCastingFollowUps> entries{};
  uint8_t count = 0;

  [[nodiscard]] std::span<const MobCastingFollowUp> list() const {
    return std::span(entries).first(count);
  }
  [[nodiscard]] MobCastingFollowUp Pick(util::Rng* rng) const;
};

struct MobCastingBarPlan {
  uint8_t slot = 0;
  int32_t level = 0;
  std::chrono::milliseconds casting{};
  uint16_t cancle_type_mask = 0;
  bool hide_bar = false;
  MobCastingFollowUps succeed;
  MobCastingFollowUps failed;
};

enum class MobCastingBarPlanError : uint8_t {
  kNoSlot,
  kNotCastingBar,
  kNoLevel,
  kNoCastingTime,
  kNoSucceed,
  kBadFollowUpName,
  kMissingAttack,
  kUncommandableSkillSlot,
  kTooManyFollowUps,
};

[[nodiscard]] std::string_view MobCastingBarPlanErrorName(
    MobCastingBarPlanError error);

[[nodiscard]] constexpr bool IsMobCastingBarSkill(const int32_t skill) {
  return skill == MobSkillIdValue(MobSkillId::kCastingBar);
}

[[nodiscard]] const wz::MobSkillLevelData* FindMobCastingBarLevel(
    const wz::MobTemplate& mob_template, size_t slot);

[[nodiscard]] std::expected<MobCastingBarPlan, MobCastingBarPlanError>
PlanMobCastingBar(const wz::MobTemplate& mob_template, size_t slot);

[[nodiscard]] uint16_t PlayerCancleTypeMask();

inline constexpr std::array kCastingBarBreakStats{
    MobStatFlag::kStun, MobStatFlag::kFreeze, MobStatFlag::kRiseByToss};
inline constexpr int64_t kCastingBarBreakPercent = 1;

class MobCastingBar {
 public:
  void Start(MobCastingBreakRule rule, uint8_t slot,
             std::chrono::milliseconds casting, uint16_t cancle_type_mask,
             MobStatClock::time_point now, bool hide_bar = false);
  void Stop(MobStatClock::time_point now);

  [[nodiscard]] bool running() const { return running_; }
  [[nodiscard]] bool hide_bar() const { return hide_bar_; }
  [[nodiscard]] std::chrono::milliseconds ReplayCasting(
      MobStatClock::time_point now) const;
  [[nodiscard]] MobCastingBreakRule rule() const { return rule_; }
  [[nodiscard]] uint8_t slot() const { return slot_; }
  [[nodiscard]] MobStatClock::time_point due() const { return due_; }
  [[nodiscard]] MobStatClock::time_point deadline() const;
  [[nodiscard]] bool ReadyToStart(MobStatClock::time_point now) const {
    return !running_ && now >= next_start_at_;
  }
  [[nodiscard]] bool BreaksOnPlayerSkill(uint16_t skill_mask) const;
  bool TakeDamage(int64_t dealt, int64_t max_hp);
  void AwaitFollowUpAttack(const int32_t attack_index,
                           const MobStatClock::time_point until) {
    follow_up_attack_ = attack_index;
    follow_up_attack_until_ = until;
  }
  void ForgetFollowUpAttack(const int32_t attack_index) {
    if (attack_index == follow_up_attack_) {
      follow_up_attack_until_ = MobStatClock::time_point::min();
    }
  }
  [[nodiscard]] int32_t follow_up_attack() const { return follow_up_attack_; }
  [[nodiscard]] MobStatClock::time_point follow_up_attack_until() const {
    return follow_up_attack_until_;
  }
  [[nodiscard]] bool BreaksOnStatus(const MobStatFlags& set) const;

 private:
  bool running_ = false;
  bool hide_bar_ = false;
  MobCastingBreakRule rule_ = MobCastingBreakRule::kCancleType;
  uint8_t slot_ = 0;
  uint16_t cancle_type_mask_ = 0;
  int64_t cast_damage_ = 0;
  MobStatClock::time_point due_ = MobStatClock::time_point::max();
  MobStatClock::time_point next_start_at_ = MobStatClock::time_point::min();
  int32_t follow_up_attack_ = 0;
  MobStatClock::time_point follow_up_attack_until_ =
      MobStatClock::time_point::min();
};

void LogMobCastingBarPlans(const wz::MobInfo& mobs);

}  // namespace lonems::game::mob

#endif
