#include "game/skill/nova/a_burster/a_burster.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "game/combat/combat.h"
#include "game/constants/job/a_burster_constants.h"
#include "game/field/field.h"
#include "game/field/pool/user_pool.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/quest/quest_demand.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "user/combat/user_skills.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// Every 65xx job has Affinity Heart I, so it keeps the Soul Recharge state
constexpr SkillId kSoulRechargeSkill = SkillId::kABurster1AffinityHeartI;
constexpr size_t kOffMaskSlot = 0;
constexpr size_t kRechargeFailuresSlot = 1;
constexpr size_t kRechargeKillsSlot = 2;
// The off mask bit that says this session already reset the client's set
constexpr int64_t kOffMaskSynced = int64_t{1} << kOnOffSkills.size();
// is_onoff_skill 0x15304B0: the hundreds digit of an on/off skill
constexpr int32_t kOnOffSkillDigit = 1;

// The hits that never roll: atom and chain follow-ups of a cast that did
constexpr auto kNoRechargeSkills = std::to_array<SkillId>({
    SkillId::kABurster3SoulSeeker1007,
    SkillId::kABurster4SoulSeekerExpert,
    SkillId::kABurster4Trinity2Hits,
    SkillId::kABurster4Trinity3Hits,
});

[[nodiscard]] std::optional<size_t> OnOffSkillIndex(const int32_t skill_id) {
  const auto* const found =
      std::ranges::find(kOnOffSkills, static_cast<SkillId>(skill_id));
  if (found == kOnOffSkills.end()) {
    return std::nullopt;
  }
  return static_cast<size_t>(found - kOnOffSkills.begin());
}

[[nodiscard]] int64_t StateValue(const user::User& user, const size_t index) {
  return user.skills().skill_values().Get(SkillIdValue(kSoulRechargeSkill),
                                          index);
}

void SetStateValue(user::User& user, const size_t index, const int64_t value) {
  if (!user.skills().SetSkillValue(SkillIdValue(kSoulRechargeSkill), index,
                                   value)) {
    util::LogWarn("[Skill] {} Soul Recharge state not kept: SkillValues full",
                  user.character_id());
  }
}

[[nodiscard]] stat::LearnedSkill Learned(const user::User& user,
                                         const SkillId skill_id) {
  return user.skills().GetLearnedSkill(SkillIdValue(skill_id));
}

// The rolled skill's onActive, the capital key on 65101006
[[nodiscard]] int32_t RechargeRate(const user::User& user,
                                   const int32_t skill_id) {
  const stat::LearnedSkill learned = user.skills().GetLearnedSkill(skill_id);
  if (!learned.learned()) {
    return 0;
  }
  const wz::SkillLevelData data = learned.data();
  return std::max(data.on_active(), data.on_active_capital());
}

[[nodiscard]] int32_t RechargeChance(const user::User& user,
                                     const int32_t skill_id,
                                     const int32_t rate) {
  int32_t chance = rate;
  if (const stat::LearnedSkill heart = Learned(user, kSoulRechargeSkill);
      heart.learned()) {
    chance += heart.data().x();
  }
  const SkillId original = static_cast<SkillId>(skill_id);
  if (original == SkillId::kABurster3SoulSeeker1100) {
    if (const stat::LearnedSkill hyper =
            Learned(user, SkillId::kABurster4SoulSeekerRechargeUp);
        hyper.learned()) {
      chance += hyper.data().on_active();
    }
  } else if (original == SkillId::kABurster4Trinity) {
    if (const stat::LearnedSkill hyper =
            Learned(user, SkillId::kABurster4TrinityRechargeUp);
        hyper.learned()) {
      chance += hyper.data().on_active();
    }
  }
  if (const stat::LearnedSkill heart =
          Learned(user, SkillId::kABurster3AffinityHeartIii);
      heart.learned() &&
      StateValue(user, kRechargeFailuresSlot) >= heart.data().s()) {
    chance += heart.data().x();
  }
  return std::clamp(chance, 0, util::kPercent32);
}

[[nodiscard]] bool RollABursterChance(const user::User& user,
                                      const int32_t chance) {
  const field::Field* field = user.field();
  return field != nullptr && RollSkillProp(*field, chance);
}

void CountRechargeChallenge(user::User& user) {
  if (quest::GetQuestState(user.character_data(),
                           constants::kRechargeChallengeQuest) !=
      quest::QuestState::kPerform) {
    return;
  }
  const int32_t done =
      util::ParseInt32(
          user.character_data().GetQuest(constants::kRechargeChallengeRecord))
          .value_or(0);
  if (done >= constants::kRechargeChallengeCount) {
    return;
  }
  user.quests().SetQuestRecord(constants::kRechargeChallengeRecord,
                               std::to_string(done + 1));
}

// Affinity Heart IV's text: on a recharge, its y damage for 5 seconds
void ApplyAffinityHeartIvDamage(user::User& user) {
  const stat::LearnedSkill heart =
      Learned(user, SkillId::kABurster4AffinityHeartIv);
  if (!heart.learned() || heart.entry == nullptr ||
      !RollABursterChance(user, constants::kAffinityHeartIvDamageProp)) {
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry entry =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieDamR,
                             heart.data().y(), *heart.entry, heart.level, now);
  const std::chrono::seconds term{constants::kAffinityHeartIvDamageSeconds};
  entry.duration_ms = static_cast<int32_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(term).count());
  entry.expire = now + term;
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
}

void Recharge(user::User& user) {
  ResetOnState(user);
  ApplyAffinityHeartIvDamage(user);
  CountRechargeChallenge(user);
}

void FailRecharge(user::User& user, const int32_t skill_id) {
  if (const stat::LearnedSkill heart =
          Learned(user, SkillId::kABurster4AffinityHeartIv);
      heart.learned() && RollABursterChance(user, heart.data().x())) {
    Recharge(user);
    return;
  }
  SetStateValue(user, kRechargeFailuresSlot,
                StateValue(user, kRechargeFailuresSlot) + 1);
  const std::optional<size_t> index = OnOffSkillIndex(skill_id);
  if (!index) {
    return;
  }
  SetStateValue(user, kOffMaskSlot,
                StateValue(user, kOffMaskSlot) | (int64_t{1} << *index));
  user.socket().SendPacket(
      net::packets::wvs_context::SetOffStateForOnOffSkill(skill_id));
}

// Affinity Heart II: every x kills, a y recharge roll
void CountRechargeKills(user::User& user, const combat::AttackResult& result) {
  const stat::LearnedSkill heart =
      Learned(user, SkillId::kABurster2AffinityHeartIi);
  if (!heart.learned()) {
    return;
  }
  const auto kills = std::ranges::count_if(
      result.target_list(),
      [](const combat::AttackTargetResult& target) { return target.killed; });
  if (kills == 0) {
    return;
  }
  const wz::SkillLevelData data = heart.data();
  int64_t count = StateValue(user, kRechargeKillsSlot) + kills;
  bool roll = false;
  if (data.x() > 0 && count >= data.x()) {
    count = 0;
    roll = true;
  }
  SetStateValue(user, kRechargeKillsSlot, count);
  if (roll && RollABursterChance(user, data.y())) {
    Recharge(user);
  }
}

}  // namespace

bool IsOnOffSkill(const int32_t job, const int32_t skill_id) {
  return job::IsAngelicBursterJob(job) &&
         skill_id / 100 % 10 == kOnOffSkillDigit &&
         OnOffSkillIndex(skill_id).has_value();
}

bool IsOffStateSkill(const user::User& user, const int32_t skill_id) {
  const std::optional<size_t> index = OnOffSkillIndex(skill_id);
  return index &&
         (StateValue(user, kOffMaskSlot) & (int64_t{1} << *index)) != 0;
}

void RollSoulRecharge(user::User& user, const int32_t skill_id) {
  const int32_t linked = GetOriginalOfLinkedSkill(skill_id);
  const int32_t original = linked != 0 ? linked : skill_id;
  const int32_t rate = RechargeRate(user, skill_id);
  if (rate <= 0) {
    return;
  }
  if (RollABursterChance(user, RechargeChance(user, original, rate))) {
    Recharge(user);
    return;
  }
  FailRecharge(user, original);
}

void ResetOnState(user::User& user) {
  SetStateValue(user, kOffMaskSlot,
                StateValue(user, kOffMaskSlot) & kOffMaskSynced);
  SetStateValue(user, kRechargeFailuresSlot, 0);
  user.socket().SendPacket(
      net::packets::wvs_context::ResetOnStateForOnOffSkill());
  user.socket().SendPacket(net::packets::user::UserEffectLocal(
      net::packets::user::UserEffectType::kResetOnStateForOnOffSkill));
  if (field::Field* field = user.field()) {
    field->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemote(
            user.character_id(),
            net::packets::user::UserEffectType::kResetOnStateForOnOffSkill),
        &user);
  }
}

void OnRequestSetOffTrinity(user::User& user) {
  if (!job::IsAngelicBursterJob(user.character_data().character_stat().job) ||
      !Learned(user, SkillId::kABurster4Trinity).learned()) {
    util::LogDebug("[Skill] {} CP 410 dropped: no Trinity",
                   user.character_id());
    return;
  }
  // SetOffStateForTrinity 0x1682470 keeps it on under SoulExalt
  if (user.buffs().temporary_stats().GetValue(
          stat::CharacterTemporaryStat::kSoulExalt) != 0) {
    return;
  }
  const std::optional<size_t> index =
      OnOffSkillIndex(SkillIdValue(SkillId::kABurster4Trinity));
  if (!index.has_value()) {
    return;
  }
  SetStateValue(user, kOffMaskSlot,
                StateValue(user, kOffMaskSlot) | (int64_t{1} << *index));
}

// The client refuses an off skill itself, so this stops a modified one
LONEMS_JOB_SKILL_GATE(JobScope::Predicate(&job::IsAngelicBursterJob)) {
  if (IsOffStateSkill(user, skill_id)) {
    return std::string_view("soul battery is off");
  }
  return std::nullopt;
}

// OnLeaveGame 0x16A1800 keeps the client's off set, so a login resets both
LONEMS_JOB_EVENT(JobScope::Predicate(&job::IsAngelicBursterJob),
                 JobEvent::kEnterField) {
  const int64_t mask = StateValue(user, kOffMaskSlot);
  if ((mask & kOffMaskSynced) != 0) {
    return;
  }
  SetStateValue(user, kOffMaskSlot, kOffMaskSynced);
  SetStateValue(user, kRechargeFailuresSlot, 0);
  SetStateValue(user, kRechargeKillsSlot, 0);
  user.socket().SendPacket(
      net::packets::wvs_context::ResetOnStateForOnOffSkill());
}

LONEMS_MIGRATED_SKILL_VALUES(kSoulRechargeSkill);

LONEMS_SKILL_EVENT(kSoulRechargeSkill, SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  if (result == nullptr) {
    return;
  }
  CountRechargeKills(user, *result);
  const int32_t skill_id = event.attack_resolved.skill_id;
  const bool hit = std::ranges::any_of(
      result->target_list(), [](const combat::AttackTargetResult& target) {
        return target.damage > 0;
      });
  if (!hit || std::ranges::contains(kNoRechargeSkills,
                                    static_cast<SkillId>(skill_id))) {
    return;
  }
  const std::optional<combat::KeydownHold>& hold = user.skills().keydown_hold();
  if (hold && hold->skill_id == skill_id && hold->attacks > 1) {
    return;
  }
  RollSoulRecharge(user, skill_id);
}

}  // namespace lonems::game::skill
