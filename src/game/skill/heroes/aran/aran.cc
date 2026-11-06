#include "game/skill/heroes/aran/aran.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/character/character_data.h"
#include "game/combat/active_skill_consume.h"
#include "game/combat/combat.h"
#include "game/constants/aran_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/item/body_part.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using job::Job;
using job::JobId;
using stat::CharacterTemporaryStat;

constexpr size_t kComboCreditsValue = 1;
constexpr size_t kComboTickValue = 2;
// Every ComboAbilityBuff reader takes min(x, n / 10) stacks (0xD0BBFD)
constexpr int32_t kComboPerStack = 10;
// CUserLocal::Update 0x1526600: clamp(3500 - combo / 5, 600, 3500) ms
constexpr int32_t kComboTickBaseMs = 3500;
constexpr int32_t kComboTickComboDivisor = 5;
constexpr int32_t kComboTickMinMs = 600;
constexpr int64_t kPercent = 100;
// The skills whose x caps the ComboAbilityBuff stacks a reader takes
constexpr std::array kComboStackReaders = {
    SkillId::kAranComboAbility,
    SkillId::kAran3AdvancedComboAbility,
    SkillId::kLegendTutorialSkill17,
    SkillId::kLegendTutorialSkill18,
};

enum class ComboAnswer : uint8_t {
  kModCombo,
  kComboRecharge,
};

[[nodiscard]] int32_t Job(const user::User& user) {
  return user.character_data().character_stat().job;
}

[[nodiscard]] bool IsComboSourceFor(const user::User& user,
                                    const wz::SkillEntry& skill) {
  return skill.skill_id() == GetComboSourceSkill(Job(user));
}

[[nodiscard]] bool HasComboSource(const user::User& user) {
  return user.GetLearnedSkill(GetComboSourceSkill(Job(user))).learned();
}

[[nodiscard]] int64_t NowMillis() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

[[nodiscard]] int64_t Value(const user::User& user, const size_t index) {
  return user.skill_values().Get(SkillIdValue(kAranComboSkill), index);
}

void Store(user::User& user, const size_t index, const int64_t value) {
  std::ignore = user.SetSkillValue(SkillIdValue(kAranComboSkill), index, value);
}

[[nodiscard]] int64_t TickInterval(const int32_t combo) {
  return std::clamp(kComboTickBaseMs - combo / kComboTickComboDivisor,
                    kComboTickMinMs, kComboTickBaseMs);
}

[[nodiscard]] bool TickDue(const user::User& user, const int64_t now) {
  const int64_t slack =
      std::chrono::milliseconds(constants::kComboTickSlack).count();
  return now - Value(user, kComboTickValue) >=
         TickInterval(GetCombo(user)) - slack;
}

[[nodiscard]] bool IsPolearmWorn(const user::User& user) {
  return GetWornWeaponType(user.character_data(), item::BodyPart::kWeapon) ==
         item::WeaponType::kPolearm;
}

[[nodiscard]] int32_t ComboStackCap(const user::User& user) {
  int32_t cap = 0;
  for (const SkillId reader : kComboStackReaders) {
    const stat::LearnedSkill learned =
        user.GetLearnedSkill(SkillIdValue(reader));
    if (learned.learned()) {
      cap = std::max(cap, learned.data().x());
    }
  }
  return cap;
}

[[nodiscard]] int32_t ComboStacks(const int32_t combo, const int32_t cap) {
  return std::min(std::max(combo, 0) / kComboPerStack, cap);
}

// CTS 114 n follows the combo only when a reader's stack count would change
void SyncComboAbilityBuff(user::User& user) {
  const stat::TemporaryStats& temporary = user.temporary_stats();
  const int32_t cap = ComboStackCap(user);
  const int32_t stacks =
      HasComboSource(user) ? ComboStacks(GetCombo(user), cap) : 0;
  const stat::TemporaryStatEntry* current =
      temporary.Get(CharacterTemporaryStat::kComboAbilityBuff);
  if (stacks == 0) {
    if (current != nullptr) {
      user.ResetTemporaryStat(current->reason);
    }
    return;
  }
  const int32_t source = GetComboSourceSkill(Job(user));
  if (current != nullptr && current->reason == source &&
      ComboStacks(current->value, cap) == stacks) {
    return;
  }
  const stat::LearnedSkill learned = user.GetLearnedSkill(source);
  stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kComboAbilityBuff,
      std::min(GetCombo(user), constants::kComboAbilityBuffMaxValue),
      *learned.entry, learned.level, stat::TemporaryStatClock::now());
  entry.expire = stat::TemporaryStatClock::time_point::max();
  user.SetTemporaryStat(std::span(&entry, 1));
}

void SetCombo(user::User& user, const int32_t combo) {
  Store(user, kAranComboValue, std::clamp(combo, 0, constants::kMaxAranCombo));
  Store(user, kComboTickValue, NowMillis());
}

void AddCombo(user::User& user, const int32_t amount,
              const ComboAnswer answer) {
  if (amount <= 0 && answer == ComboAnswer::kModCombo) {
    return;
  }
  SetCombo(user, GetCombo(user) + std::max(amount, 0));
  const int32_t combo = GetCombo(user);
  if (answer == ComboAnswer::kComboRecharge) {
    user.socket().SendPacket(
        net::packets::user::IncComboResponseByComboRecharge(combo));
  } else {
    user.socket().SendPacket(net::packets::user::ModComboResponse(combo));
  }
  SyncComboAbilityBuff(user);
}

void ResetCombo(user::User& user) {
  if (user.skill_values().Has(SkillIdValue(kAranComboSkill))) {
    SetCombo(user, 0);
    Store(user, kComboCreditsValue, 0);
  }
  if (const stat::TemporaryStatEntry* buff = user.temporary_stats().Get(
          CharacterTemporaryStat::kComboAbilityBuff)) {
    user.ResetTemporaryStat(buff->reason);
  }
}

// CMob::OnHit 0xAEBCC7: a line asks only for a skill with no combo cost
[[nodiscard]] bool AsksForCombo(const user::User& user,
                                const int32_t skill_id) {
  return combat::GetRequiredComboCount(user.character_data(),
                                       user.temporary_stats(), skill_id) <= 0;
}

[[nodiscard]] int64_t CountDamagingLines(const combat::AttackRequest& request,
                                         const combat::AttackResult& result) {
  int64_t lines = 0;
  const size_t hits =
      std::min<size_t>(request.hit_count, combat::kMaxAttackHits);
  for (const combat::AttackTargetResult& hit : result.target_list()) {
    for (const combat::AttackTarget& target : request.target_list()) {
      if (target.mob_id != hit.mob_id) {
        continue;
      }
      for (size_t i = 0; i < hits; ++i) {
        lines += target.damage[i] > 0 ? 1 : 0;
      }
      break;
    }
  }
  return lines;
}

void CreditHits(user::User& user, const SkillEventData& event) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (attack.result == nullptr || attack.request == nullptr ||
      !HasComboSource(user) || !IsPolearmWorn(user) ||
      !AsksForCombo(user, attack.skill_id)) {
    return;
  }
  const int64_t lines = CountDamagingLines(*attack.request, *attack.result);
  if (lines == 0) {
    return;
  }
  Store(user, kComboCreditsValue,
        std::min(Value(user, kComboCreditsValue) + lines,
                 constants::kMaxComboHitCredits));
}

void OnHitRequest(user::User& user, const int32_t skill_id) {
  if (user.dead() || !HasComboSource(user) || !IsPolearmWorn(user) ||
      !AsksForCombo(user, skill_id)) {
    return;
  }
  const int64_t credits = Value(user, kComboCreditsValue);
  if (credits <= 0) {
    return;
  }
  Store(user, kComboCreditsValue, credits - 1);
  AddCombo(user, 1, ComboAnswer::kModCombo);
}

[[nodiscard]] bool IsBossInField(const user::User& user) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return false;
  }
  return std::ranges::any_of(field->mob_pool().mobs(), [](const mob::Mob& mob) {
    return mob.IsBossMob();
  });
}

// CUserLocal::Update 0x152A4F0: a boss in the field and combo below x
void OnBossReverseTick(user::User& user) {
  const stat::LearnedSkill reverse =
      user.GetLearnedSkill(SkillIdValue(SkillId::kAran4BossReverseCombo));
  const int64_t now = NowMillis();
  if (user.dead() || !HasComboSource(user) || !reverse.learned() ||
      GetCombo(user) >= reverse.data().x() || !TickDue(user, now) ||
      !IsBossInField(user)) {
    return;
  }
  AddCombo(user, 1, ComboAnswer::kModCombo);
}

// DecCombo 0x14BB400 with Update's pct: s of 21000000, at least 1, 0 for 2000
void OnDecay(user::User& user, const wz::SkillEntry& skill,
             const int32_t level) {
  const int32_t combo = GetCombo(user);
  if (combo <= 0 ||
      user.temporary_stats().GetValue(CharacterTemporaryStat::kComboUnlimited) >
          0 ||
      !TickDue(user, NowMillis())) {
    return;
  }
  const int32_t pct = Job(user) == JobId(Job::kLegend)
                          ? 0
                          : std::max(skill.GetLevelData(level).s(), 1);
  const auto dec =
      static_cast<int32_t>(pct > 0 ? int64_t{pct} * combo / kPercent + 1 : 1);
  SetCombo(user, combo - dec);
  SyncComboAbilityBuff(user);
}

void OnComboRequest(user::User& user, const wz::SkillEntry& skill,
                    const int32_t level, const SkillEventData& event) {
  if (!IsComboSourceFor(user, skill)) {
    return;
  }
  switch (event.combo_request.kind) {
    case ComboRequestKind::kHit:
      OnHitRequest(user, event.combo_request.skill_id);
      return;
    case ComboRequestKind::kBossReverseTick:
      OnBossReverseTick(user);
      return;
    case ComboRequestKind::kDecay:
      if (level > 0) {
        OnDecay(user, skill, level);
      }
      return;
    case ComboRequestKind::kClear:
      if (user.skill_values().Has(SkillIdValue(kAranComboSkill))) {
        SetCombo(user, 0);
      }
      SyncComboAbilityBuff(user);
      return;
  }
}

// ConCombo 0x14BB4E0 after DoActiveSkill 0x15542B8: the client sends nothing
void OnComboCostPaid(user::User& user, const wz::SkillEntry& skill,
                     const SkillEventData& event) {
  const int32_t cost = event.skill_cost_paid.combo;
  if (cost <= 0 || !IsComboSourceFor(user, skill) ||
      user.temporary_stats().GetValue(CharacterTemporaryStat::kComboUnlimited) >
          0) {
    return;
  }
  SetCombo(user, GetCombo(user) - cost);
  SyncComboAbilityBuff(user);
}

void OnFieldReset(user::User& user, const wz::SkillEntry& skill) {
  if (IsComboSourceFor(user, skill)) {
    ResetCombo(user);
  }
}

}  // namespace

int32_t GetComboSourceSkill(const int32_t job) {
  return SkillIdValue(job == JobId(Job::kLegend)
                          ? SkillId::kLegendTutorialSkill17
                          : SkillId::kAranComboAbility);
}

int32_t GetCombo(const user::User& user) {
  return GetAranCombo(user.skill_values());
}

void IncCombo(user::User& user, const int32_t amount) {
  AddCombo(user, amount, ComboAnswer::kModCombo);
}

void IncComboByComboRecharge(user::User& user, const int32_t amount) {
  AddCombo(user, amount, ComboAnswer::kComboRecharge);
}

int32_t GetAdvancedComboAbilityAsrR(const user::User& user) {
  const stat::LearnedSkill advanced =
      user.GetLearnedSkill(SkillIdValue(SkillId::kAran3AdvancedComboAbility));
  if (!advanced.learned()) {
    return 0;
  }
  const wz::SkillLevelData data = advanced.data();
  const int32_t combo = user.temporary_stats().GetValue(
      CharacterTemporaryStat::kComboAbilityBuff);
  return std::min(data.x(), combo / kComboPerStack) * data.w();
}

LONEMS_SKILL_EVENT(SkillId::kAranComboAbility, SkillEvent::kComboRequest) {
  OnComboRequest(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kLegendTutorialSkill17, SkillEvent::kComboRequest) {
  OnComboRequest(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kAranComboAbility, SkillEvent::kAttackResolved) {
  if (IsComboSourceFor(user, skill)) {
    CreditHits(user, event);
  }
}

LONEMS_SKILL_EVENT(SkillId::kLegendTutorialSkill17,
                   SkillEvent::kAttackResolved) {
  if (IsComboSourceFor(user, skill)) {
    CreditHits(user, event);
  }
}

LONEMS_SKILL_EVENT(SkillId::kAranComboAbility, SkillEvent::kSkillCostPaid) {
  OnComboCostPaid(user, skill, event);
}

LONEMS_SKILL_EVENT(SkillId::kLegendTutorialSkill17,
                   SkillEvent::kSkillCostPaid) {
  OnComboCostPaid(user, skill, event);
}

// Every SetField rebuilds CUserLocal with combo 0 (ctor 0x152F48E)
LONEMS_SKILL_EVENT(SkillId::kAranComboAbility, SkillEvent::kEnterField) {
  OnFieldReset(user, skill);
}

LONEMS_SKILL_EVENT(SkillId::kLegendTutorialSkill17, SkillEvent::kEnterField) {
  OnFieldReset(user, skill);
}

LONEMS_SKILL_EVENT(SkillId::kAranComboAbility, SkillEvent::kDeath) {
  OnFieldReset(user, skill);
}

LONEMS_SKILL_EVENT(SkillId::kLegendTutorialSkill17, SkillEvent::kDeath) {
  OnFieldReset(user, skill);
}

}  // namespace lonems::game::skill
