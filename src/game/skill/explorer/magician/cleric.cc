#include "game/skill/explorer/magician/cleric.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "world/party/party.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int64_t kMillisPerSecond = 1000;
// FindParty 0x1531470 mirrors its rect while move action bit 0 is clear
constexpr uint8_t kFacingLeftBit = 1;

[[nodiscard]] int64_t ToMillis(const std::chrono::steady_clock::time_point at) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             at.time_since_epoch())
      .count();
}

[[nodiscard]] bool IsFacingLeft(const user::User& user) {
  return (user.position().move_action & kFacingLeftBit) != 0;
}

[[nodiscard]] const stat::TemporaryStatEntry* FindOwnEntry(
    const user::User& user, const int32_t reason,
    const CharacterTemporaryStat stat) {
  for (const stat::TemporaryStatEntry& entry :
       user.temporary_stats().entries()) {
    if (entry.reason == reason && entry.stat == stat) {
      return &entry;
    }
  }
  return nullptr;
}

// Advanced Blessing excludes Bless, and GetBlessSkill 0xD04EB0 prefers Bless
[[nodiscard]] bool HasNoAdvancedBless(const user::User& target) {
  return !target.temporary_stats().IsSet(
      CharacterTemporaryStat::kAdvancedBless);
}

// Heal's text: up to u mobs in its rect take x percent more party damage
void SetHealMobDebuff(const user::User& user, const wz::SkillEntry& skill,
                      const wz::SkillLevelData& data,
                      const SkillUseRequest& request) {
  field::Field* field = user.field();
  if (field == nullptr || data.u() <= 0 || data.x() <= 0) {
    return;
  }
  const std::optional<field::AffectedAreaRect> rect = field::MakeSkillRect(
      data, {.x = user.position().x, .y = user.position().y},
      IsFacingLeft(user));
  if (!rect) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  mob::MobTemporaryStatEntry debuff{
      .stat = mob::MobStatFlag::kAddDamParty,
      .value = data.x(),
      .reason = skill.skill_id(),
      .expire = now + std::chrono::seconds(data.time())};
  debuff.extra[mob::kAddDamPartyOwnerExtra] =
      static_cast<int32_t>(user.character_id());
  debuff.extra[mob::kAddDamPartyPartyExtra] =
      static_cast<int32_t>(user.party_members().party_id);
  int32_t count = 0;
  for (const uint32_t mob_id : request.target_mobs.list()) {
    if (count >= data.u()) {
      break;
    }
    const mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (mob == nullptr || mob->dead() ||
        !rect->Contains({.x = mob->x(), .y = mob->y()}, kSkillTargetMobSlack)) {
      continue;
    }
    if (field->SetMobTemporaryStat(mob_id, std::span(&debuff, 1), now)) {
      ++count;
    }
  }
}

}  // namespace

size_t FindPartySkillTargets(const user::User& caster, const int32_t skill_id,
                             const PartySkillRect& rect, const uint8_t bits,
                             const PartySkillTargets out) {
  const field::Field* field = caster.field();
  const world::party::PartyMembers& party = caster.party_members();
  if (field == nullptr || party.party_id == 0 || rect.left >= rect.right ||
      rect.top >= rect.bottom) {
    return 0;
  }
  const user::FieldPosition& from = caster.position();
  const bool facing_left = IsFacingLeft(caster);
  const int32_t left = from.x + (facing_left ? rect.left : -rect.right) -
                       constants::kPartySkillRangeSlackX;
  const int32_t right = from.x + (facing_left ? rect.right : -rect.left) +
                        constants::kPartySkillRangeSlackX;
  const int32_t top = from.y + rect.top - constants::kPartySkillRangeSlackY;
  const int32_t bottom =
      from.y + rect.bottom + constants::kPartySkillRangeSlackY;
  constexpr size_t kSlots = world::party::kMaxPartyMembers;
  size_t count = 0;
  for (size_t slot = 0; slot < kSlots; ++slot) {
    const uint32_t member_id = party.character_ids[slot];
    if ((bits & (1U << (kSlots - 1 - slot))) == 0 || member_id == 0 ||
        member_id == caster.character_id()) {
      continue;
    }
    user::User* member = field->user_pool().Find(member_id);
    if (member == nullptr || member->dead() ||
        !member->party_members().FindSlot(caster.character_id()) ||
        !CanReceivePartySkill(skill_id,
                              member->character_data().character_stat().job)) {
      continue;
    }
    const user::FieldPosition& at = member->position();
    if (at.x < left || at.x >= right || at.y < top || at.y >= bottom) {
      continue;
    }
    out[count++] = member;
  }
  return count;
}

size_t FindPartySkillTargets(const user::User& caster,
                             const wz::SkillEntry& skill, const int32_t level,
                             const uint8_t bits, const PartySkillTargets out) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  return FindPartySkillTargets(caster, skill.skill_id(),
                               PartySkillRect{.left = data.lt_x(),
                                              .top = data.lt_y(),
                                              .right = data.rb_x(),
                                              .bottom = data.rb_y()},
                               bits, out);
}

void ShareTemporaryStats(
    const user::User& caster, const wz::SkillEntry& skill, const int32_t level,
    const std::span<user::User* const> targets,
    const std::span<const stat::TemporaryStatEntry> stats) {
  const field::Field* field = caster.field();
  if (field == nullptr) {
    return;
  }
  for (user::User* target : targets) {
    if (!stats.empty()) {
      target->SetTemporaryStat(stats);
    }
    target->socket().SendPacket(
        net::packets::user::UserEffectLocalSkillAffected(skill.skill_id(),
                                                         level));
    field->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillAffected(
            target->character_id(), skill.skill_id(), level),
        target);
  }
}

size_t ApplyPartyBuff(user::User& caster, const wz::SkillEntry& skill,
                      const int32_t level, const uint8_t bits,
                      const PartyBuff& buff, const PartyBuffFilter accept,
                      const PartyBuffApplied applied) {
  constexpr size_t kMaxStats = constants::kMaxPartySkillStats;
  if (buff.shared.size() + buff.caster_only.size() > kMaxStats) {
    util::LogWarn("[Skill] {} party buff {} sets more than {} stats",
                  caster.character_id(), skill.skill_id(), kMaxStats);
    return 0;
  }
  std::array<stat::TemporaryStatEntry, kMaxStats> own{};
  size_t own_count = 0;
  for (const std::span<const stat::TemporaryStatEntry> part :
       {buff.shared, buff.caster_only}) {
    for (const stat::TemporaryStatEntry& entry : part) {
      own[own_count] = entry;
      own[own_count++].caster_only = true;
    }
  }
  const bool caster_takes = accept == nullptr || accept(caster);
  if (caster_takes && own_count != 0) {
    caster.SetTemporaryStat(std::span(own).first(own_count));
    if (applied != nullptr) {
      applied(caster, skill, level);
    }
  }
  std::array<stat::TemporaryStatEntry, kMaxStats> copies{};
  for (size_t i = 0; i < buff.shared.size(); ++i) {
    const stat::TemporaryStatEntry* stored =
        caster_takes
            ? FindOwnEntry(caster, skill.skill_id(), buff.shared[i].stat)
            : nullptr;
    copies[i] = stored != nullptr ? *stored : buff.shared[i];
    copies[i].caster_only = false;
  }
  const std::span<const stat::TemporaryStatEntry> shared =
      std::span(copies).first(buff.shared.size());
  std::array<user::User*, world::party::kMaxPartyMembers> found{};
  const size_t found_count =
      FindPartySkillTargets(caster, skill, level, bits, found);
  std::array<user::User*, world::party::kMaxPartyMembers> targets{};
  size_t count = 0;
  for (user::User* member : std::span(found).first(found_count)) {
    if (accept == nullptr || accept(*member)) {
      targets[count++] = member;
    }
  }
  const std::span<user::User* const> reached = std::span(targets).first(count);
  ShareTemporaryStats(caster, skill, level, reached, shared);
  if (applied != nullptr) {
    for (user::User* member : reached) {
      applied(*member, skill, level);
    }
  }
  UpdateBlessedEnsemble(caster, count,
                        shared.empty() ? 0 : shared.front().duration_ms);
  return count;
}

// Its text: x percent per buffed member, x of 2320013 once it is learned
void UpdateBlessedEnsemble(user::User& caster, const size_t members,
                           const int32_t duration_ms) {
  const int32_t ensemble_id = SkillIdValue(SkillId::kClericBlessedEnsemble);
  const stat::LearnedSkill ensemble = caster.GetLearnedSkill(ensemble_id);
  if (!ensemble.learned()) {
    return;
  }
  if (members == 0 || duration_ms <= 0) {
    if (caster.temporary_stats().GetReason(
            CharacterTemporaryStat::kBlessEnsenble) == ensemble_id) {
      caster.ResetTemporaryStat(ensemble_id);
    }
    return;
  }
  const stat::LearnedSkill harmony =
      caster.GetLearnedSkill(SkillIdValue(SkillId::kBishopBlessedHarmony));
  const int64_t per_member =
      harmony.learned() ? harmony.data().x() : ensemble.data().x();
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kBlessEnsenble,
      util::ClampToInt32(per_member * static_cast<int64_t>(members)),
      *ensemble.entry, ensemble.level, now);
  entry.duration_ms = duration_ms;
  entry.expire = now + std::chrono::milliseconds(duration_ms);
  entry.caster_only = true;
  caster.SetTemporaryStat(std::span(&entry, 1));
}

void UpdateBlessedEnsemble(user::User& caster, const wz::SkillEntry& skill,
                           const int32_t level, const uint8_t bits) {
  std::array<user::User*, world::party::kMaxPartyMembers> found{};
  const size_t count = FindPartySkillTargets(caster, skill, level, bits, found);
  UpdateBlessedEnsemble(
      caster, count,
      util::ClampToInt32(int64_t{skill.GetLevelData(level).time()} *
                         kMillisPerSecond));
}

void GrantAttackPermit(user::User& user, const int32_t skill_id,
                       const std::chrono::steady_clock::time_point now) {
  std::ignore = user.SetSkillValue(skill_id, kAttackPermitValue, ToMillis(now));
}

combat::AttackGate TakeAttackPermit(
    user::User& user, const int32_t skill_id,
    const std::chrono::steady_clock::time_point now,
    const std::chrono::milliseconds window) {
  const int64_t granted = user.skill_values().Get(skill_id, kAttackPermitValue);
  const int64_t elapsed = ToMillis(now) - granted;
  if (granted <= 0 || elapsed < 0 || elapsed > window.count()) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "no accepted CP 229 of the skill just before"};
  }
  user.ClearSkillValues(skill_id);
  return {.result = combat::AttackGateResult::kAllowFree, .reason = {}};
}

// A permit no CP 107 took frees its SkillValues slot once its window passed
LONEMS_SKILL_EVENT(SkillId::kClericHeal, SkillEvent::kFieldTick) {
  struct Permit {
    SkillId skill;
    std::chrono::milliseconds window;
  };
  constexpr std::array kPermits = {
      Permit{.skill = SkillId::kClericHeal, .window = kHealAttackWindow},
      Permit{.skill = SkillId::kBishopAngelRay, .window = kHealAttackWindow},
      Permit{.skill = SkillId::kBishopHeavenDoor1052,
             .window = kHeavensDoorBlessWindow}};
  const int64_t now_ms = ToMillis(std::chrono::steady_clock::now());
  for (const Permit& permit : kPermits) {
    const int64_t granted =
        user.skill_values().Get(SkillIdValue(permit.skill), kAttackPermitValue);
    if (granted > 0 && now_ms - granted > permit.window.count()) {
      user.ClearSkillValues(SkillIdValue(permit.skill));
    }
  }
}

// CUserLocal::DoActiveSkill_Heal 0x1534EE0: CP 229 heals, then CP 107 hits
LONEMS_SKILL_HANDLER(SkillId::kClericHeal) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  user.ApplyPartyHeal(skill, level,
                      request.affected_member_bits.value_or(kNoPartyMemberBits),
                      data.hp());
  GrantAttackPermit(user, skill.skill_id(), std::chrono::steady_clock::now());
  SetHealMobDebuff(user, skill, data, request);
}

// FindHitUndeadMobInRect 0xAF0F90 keeps only mobs whose template is undead
LONEMS_ATTACK_GATE(SkillId::kClericHeal) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "not in a field"};
  }
  for (const combat::AttackTarget& target : request.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (mob != nullptr && mob->mob_template().undead() == 0) {
      return {.result = combat::AttackGateResult::kRefuse,
              .reason = "a Heal target is not undead"};
    }
  }
  return TakeAttackPermit(user, request.skill_id, now, kHealAttackWindow);
}

LONEMS_SKILL_HANDLER(SkillId::kClericInvincible) {
  const stat::TemporaryStatEntry invincible = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kInvincible, skill.GetLevelData(level).x(), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&invincible, 1));
}

// GetBlessSkill 0xD04EB0 reads the Bless level data at n
LONEMS_SKILL_HANDLER(SkillId::kClericBless) {
  const stat::TemporaryStatEntry bless =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kBless, level, skill,
                             level, stat::TemporaryStatClock::now());
  std::ignore = ApplyPartyBuff(
      user, skill, level,
      request.affected_member_bits.value_or(kNoPartyMemberBits),
      PartyBuff{.shared = std::span(&bless, 1), .caster_only = {}},
      HasNoAdvancedBless, nullptr);
}

}  // namespace lonems::game::skill
