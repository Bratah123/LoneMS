#include "game/skill/resistance/battle_mage/battle_mage.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/active_skill_consume.h"
#include "game/combat/combat.h"
#include "game/constants/job/battle_mage_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/party_aura.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "net/packets/summoned/summoned_packet.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr std::array kBMageAuraSkills = {
    SkillId::kBMageHastyAura,      SkillId::kBMage2DrainingAura,
    SkillId::kBMage3BlueAura,      SkillId::kBMage4DarkAura,
    SkillId::kBMage4WeakeningAura,
};

// get_upgrade_skill 0xCE0FD0 casts the first of these the user has
constexpr std::array kBMageDeathSkills = {
    SkillId::kBMage4GrimContractIii,
    SkillId::kBMage3GrimContractIi,
    SkillId::kBMage2GrimContract,
    SkillId::kBMageCondemnation,
};

constexpr PartyAuraSpec kBMageAuraSpec{
    .stat = CharacterTemporaryStat::kBMageAura,
    .mode_extra = kBMageAuraModeExtra,
    .caster_extra = kBMageAuraCasterIdExtra,
    .caster_value = kBMageAuraCaster,
    .member_value = kBMageAuraMember,
};

// BMageAura and the most indie stats one aura sets beside it
constexpr size_t kMaxBMageAuraEntries = 4;
// An aura's SkillValues slot, the steady clock ms of its next tick
constexpr size_t kBMageAuraTickValue = 0;
// The slot of Weakening Aura's first debuff and Blue Aura's next dispel
constexpr size_t kBMageAuraEffectValue = 1;
// 32101009's slot of its next passive heal, kept while it is learned
constexpr size_t kDrainingRecoveryValue = 2;

// MobStat::DecodeTemporary 0xD29020 BMageDebuff trailer u32, never read
constexpr int32_t kUnknownBMageDebuffElemDecrease = 0;
constexpr size_t kBMageDebuffTrailerExtra = 0;

// 32001014's SkillValues slot, the steady clock ms the death may fire again
constexpr size_t kDeathCooldownValue = 0;
// The slot of the boss hits not yet worth a soul
constexpr size_t kDeathBossHitValue = 1;
// The slot of the ms the CP 503 of a sent LP 759 is accepted until
constexpr size_t kDeathTicketValue = 2;

constexpr int32_t kDeathStateSkill = SkillIdValue(SkillId::kBMageCondemnation);

[[nodiscard]] int64_t MillisOfSeconds(const int32_t seconds) {
  return int64_t{seconds} * util::kMillisPerSecond;
}

// 32120060's indieBDR rides the Dark Aura of a caster that learned it
[[nodiscard]] int32_t GetAuraBossDamage(const user::User& caster,
                                        const int32_t aura_id) {
  if (aura_id != SkillIdValue(SkillId::kBMage4DarkAura)) {
    return 0;
  }
  return LearnedValue(caster, SkillId::kBMage4DarkAuraBossRush,
                      &wz::SkillLevelData::indie_bdr);
}

void SetBMageAura(user::User& target, const wz::SkillEntry& skill,
                  const int32_t level, const int32_t mode,
                  const uint32_t caster_id, const int32_t boss_damage) {
  if (level <= 0) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, kMaxBMageAuraEntries> entries{};
  size_t count = 0;
  const auto add = [&](const CharacterTemporaryStat temporary_stat,
                       const int32_t value) {
    if (value == 0 || count == entries.size()) {
      return;
    }
    entries[count] =
        MakeSkillTemporaryStat(temporary_stat, value, skill, level, now);
    HoldUntilToggledOff(entries[count], now);
    entries[count].caster_only = true;
    ++count;
  };
  add(CharacterTemporaryStat::kBMageAura, level);
  entries[0].extra[kBMageAuraCasterIdExtra] = static_cast<int32_t>(caster_id);
  entries[0].extra[kBMageAuraModeExtra] = mode;
  add(CharacterTemporaryStat::kIndieSpeed, data.indie_speed());
  add(CharacterTemporaryStat::kIndieBooster, data.indie_booster());
  add(CharacterTemporaryStat::kIndieAsrR, data.indie_asr_r());
  add(CharacterTemporaryStat::kIndieDamR, data.indie_dam_r());
  add(CharacterTemporaryStat::kIndieBDR, boss_damage);
  target.buffs().SetTemporaryStat(std::span(entries).first(count));
}

void LendBMageAura(user::User& member, const user::User& caster) {
  const stat::TemporaryStatEntry* aura = FindCasterAura(caster, kBMageAuraSpec);
  const wz::SkillEntry* skill =
      aura == nullptr ? nullptr : wz::SkillInfo::Get().GetSkill(aura->reason);
  if (skill == nullptr) {
    return;
  }
  SetBMageAura(member, *skill, aura->value, kBMageAuraMember,
               caster.character_id(), GetAuraBossDamage(caster, aura->reason));
}

void SyncBMageAuraMembers(const user::User& caster,
                          const wz::SkillEntry& skill) {
  const stat::TemporaryStatEntry* aura = FindCasterAura(caster, kBMageAuraSpec);
  if (aura == nullptr || aura->reason != skill.skill_id()) {
    return;
  }
  SyncPartyAuraMembers(caster, kBMageAuraSpec, skill.GetLevelData(aura->value),
                       &LendBMageAura);
}

// A copy ends once its caster is gone, recast it, or left the party or rect
void CheckBMageAuraCaster(user::User& member, const wz::SkillEntry& skill) {
  const stat::TemporaryStatEntry* copy = FindMemberAura(member, kBMageAuraSpec);
  if (copy == nullptr || copy->reason != skill.skill_id()) {
    return;
  }
  const user::User* caster = FindPartyAuraCaster(member, kBMageAuraSpec);
  const stat::TemporaryStatEntry* aura =
      caster == nullptr ? nullptr : FindCasterAura(*caster, kBMageAuraSpec);
  if (aura == nullptr || aura->value != copy->value ||
      !IsInPartyAura(*caster, member, skill.GetLevelData(copy->value))) {
    member.buffs().ResetTemporaryStat(skill.skill_id());
  }
}

void SyncBMageAura(user::User& user, const wz::SkillEntry& skill) {
  if (FindCasterAura(user, kBMageAuraSpec) != nullptr) {
    SyncBMageAuraMembers(user, skill);
  } else {
    CheckBMageAuraCaster(user, skill);
  }
}

// The client never drains an aura: its mpCon each tick, false when MP is out
[[nodiscard]] bool DrainBMageAuraMp(user::User& user,
                                    const wz::SkillEntry& skill,
                                    const int32_t level) {
  const combat::ActiveSkillConsume consume = combat::CheckConsumeForActiveSkill(
      user.character_data(), user.stat().basic_stat(),
      user.stat().secondary_stat(), user.buffs().temporary_stats(),
      user.stat().passive_skill_data(), skill.skill_id(), level,
      combat::ConsumeContext{.now = stat::TemporaryStatClock::now()});
  const int32_t cost =
      consume.ok() ? consume.mp : skill.GetLevelData(level).mp_con();
  if (consume.result == combat::ConsumeResult::kNoMp ||
      user.character_data().character_stat().mp < cost) {
    return false;
  }
  if (cost > 0) {
    user.stat().IncMp(-cost);
  }
  return true;
}

// BMageDebuff n cuts the defense CalcDamage reads, renewed at half its term
void WeakenMobsInAura(const user::User& user, const wz::SkillEntry& skill,
                      const int32_t level) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const user::FieldPosition& from = user.position();
  const std::optional<field::AffectedAreaRect> rect = field::MakeSkillRect(
      data, {.x = from.x, .y = from.y}, (from.move_action & 1) != 0);
  if (!rect) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const std::chrono::seconds time(data.time());
  mob::MobTemporaryStatEntry debuff{.stat = mob::MobStatFlag::kBMageDebuff,
                                    .value = data.x(),
                                    .reason = skill.skill_id(),
                                    .expire = now + time};
  debuff.extra[kBMageDebuffTrailerExtra] = kUnknownBMageDebuffElemDecrease;
  std::array<uint32_t, combat::kMaxAttackTargets> mob_ids{};
  size_t count = 0;
  for (const mob::Mob& mob : field->mob_pool().mobs()) {
    if (count == mob_ids.size()) {
      break;
    }
    const mob::MobTemporaryStatEntry* held =
        mob.GetTemporaryStat(mob::MobStatFlag::kBMageDebuff);
    if (mob.dead() || !rect->ContainsMob(mob) ||
        (held != nullptr && held->reason == skill.skill_id() &&
         held->value == debuff.value && held->expire - now > time / 2)) {
      continue;
    }
    mob_ids[count++] = mob.object_id();
  }
  for (const uint32_t mob_id : std::span(mob_ids).first(count)) {
    std::ignore =
        field->SetMobTemporaryStat(mob_id, std::span(&debuff, 1), now);
  }
}

// 32120062's text: the caster and each holder of its copy lose their diseases
void DispelByBlueAura(user::User& caster, const int32_t aura_id) {
  CureMobDiseases(caster);
  const field::Field* field = caster.field();
  if (field == nullptr) {
    return;
  }
  for (const uint32_t member_id :
       caster.party().party_members().character_ids) {
    user::User* member = member_id == 0 || member_id == caster.character_id()
                             ? nullptr
                             : field->user_pool().Find(member_id);
    if (member == nullptr || member->dead()) {
      continue;
    }
    const stat::TemporaryStatEntry* copy =
        FindMemberAura(*member, kBMageAuraSpec);
    if (copy != nullptr && copy->reason == aura_id &&
        static_cast<uint32_t>(copy->extra[kBMageAuraCasterIdExtra]) ==
            caster.character_id()) {
      CureMobDiseases(*member);
    }
  }
}

// The steady clock ms of an aura's own effect, 0 for an aura with none
[[nodiscard]] int64_t GetAuraEffectDeadline(const user::User& caster,
                                            const wz::SkillEntry& skill,
                                            const int32_t level,
                                            const int64_t now_ms) {
  if (skill.skill_id() == SkillIdValue(SkillId::kBMage4WeakeningAura)) {
    return now_ms + MillisOfSeconds(skill.GetLevelData(level).y());
  }
  if (skill.skill_id() != SkillIdValue(SkillId::kBMage3BlueAura)) {
    return 0;
  }
  const stat::LearnedSkill dispel = caster.skills().GetLearnedSkill(
      SkillIdValue(SkillId::kBMage4BlueAuraDispelMagic));
  return dispel.learned() && dispel.data().time() > 0
             ? now_ms + MillisOfSeconds(dispel.data().time())
             : 0;
}

void RunBMageAuraEffect(user::User& caster, const wz::SkillEntry& skill,
                        const int32_t level, const int64_t now_ms) {
  const int32_t aura_id = skill.skill_id();
  const int64_t deadline =
      caster.skills().skill_values().Get(aura_id, kBMageAuraEffectValue);
  if (deadline == 0) {
    // The slot is lost on a migration, and 32120062 may be learned mid-aura
    if (const int64_t next =
            GetAuraEffectDeadline(caster, skill, level, now_ms);
        next != 0) {
      std::ignore =
          caster.skills().SetSkillValue(aura_id, kBMageAuraEffectValue, next);
    }
    return;
  }
  if (now_ms < deadline) {
    return;
  }
  if (aura_id == SkillIdValue(SkillId::kBMage4WeakeningAura)) {
    WeakenMobsInAura(caster, skill, level);
    return;
  }
  std::ignore = caster.skills().SetSkillValue(
      aura_id, kBMageAuraEffectValue,
      GetAuraEffectDeadline(caster, skill, level, now_ms));
  DispelByBlueAura(caster, aura_id);
}

// Draining Aura's text: hp back every kDrainingAuraRecoveryInterval
void RecoverByDrainingAura(user::User& user, const wz::SkillEntry& skill,
                           const int32_t level) {
  if (level <= 0 || user.dead()) {
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  const int64_t next = user.skills().skill_values().Get(skill.skill_id(),
                                                        kDrainingRecoveryValue);
  if (now_ms < next) {
    return;
  }
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), kDrainingRecoveryValue,
      now_ms + constants::kDrainingAuraRecoveryInterval.count());
  const int32_t hp = skill.GetLevelData(level).hp();
  if (next != 0 && hp > 0 &&
      user.character_data().character_stat().hp <
          user.stat().basic_stat().mhp) {
    user.stat().IncHp(hp);
  }
}

// A learner of 32101009 keeps its heal slot, any other holder drops them all
void ClearBMageAuraValues(user::User& user, const int32_t aura_id,
                          const int32_t level) {
  if (!user.skills().skill_values().Has(aura_id)) {
    return;
  }
  if (aura_id != SkillIdValue(SkillId::kBMage2DrainingAura) || level <= 0) {
    user.skills().ClearSkillValues(aura_id);
    return;
  }
  for (const size_t slot : {kBMageAuraTickValue, kBMageAuraEffectValue}) {
    if (user.skills().skill_values().Get(aura_id, slot) != 0) {
      std::ignore = user.skills().SetSkillValue(aura_id, slot, 0);
    }
  }
}

void OnBMageAuraFieldTick(user::User& user, const wz::SkillEntry& skill,
                          const int32_t level, SkillEventData&) {
  const int32_t aura_id = skill.skill_id();
  if (aura_id == SkillIdValue(SkillId::kBMage2DrainingAura)) {
    RecoverByDrainingAura(user, skill, level);
  }
  const stat::TemporaryStatEntry* aura =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kBMageAura);
  if (aura == nullptr || aura->reason != aura_id) {
    ClearBMageAuraValues(user, aura_id, level);
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  if (now_ms < user.skills().skill_values().Get(aura_id, kBMageAuraTickValue)) {
    return;
  }
  const bool member = aura->extra[kBMageAuraModeExtra] == kBMageAuraMember;
  const int32_t aura_level = aura->value;
  std::ignore = user.skills().SetSkillValue(
      aura_id, kBMageAuraTickValue,
      now_ms + constants::kBMageAuraSyncInterval.count());
  if (member) {
    CheckBMageAuraCaster(user, skill);
    return;
  }
  if (user.dead()) {
    return;
  }
  if (!DrainBMageAuraMp(user, skill, aura_level)) {
    user.buffs().ResetTemporaryStat(aura_id);
    return;
  }
  SyncBMageAuraMembers(user, skill);
  RunBMageAuraEffect(user, skill, aura_level, now_ms);
}

// A copy that rode a migration ends here, a caster's aura reaches the field
void OnBMageAuraEnterField(user::User& user, const wz::SkillEntry& skill,
                           int32_t, SkillEventData&) {
  const stat::TemporaryStatEntry* aura =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kBMageAura);
  if (aura != nullptr && aura->reason == skill.skill_id()) {
    SyncBMageAura(user, skill);
  }
}

// The caster's aura ended: every member copy of it ends with it
void OnBMageAuraEnded(user::User& user, const wz::SkillEntry& skill, int32_t,
                      SkillEventData& event) {
  const auto aura = std::ranges::find(event.temporary_stat_ended.entries,
                                      CharacterTemporaryStat::kBMageAura,
                                      &stat::TemporaryStatEntry::stat);
  if (aura == event.temporary_stat_ended.entries.end() ||
      aura->extra[kBMageAuraModeExtra] != kBMageAuraCaster) {
    return;
  }
  EndPartyAuraCopies(user, kBMageAuraSpec, skill.skill_id());
}

[[nodiscard]] int32_t GetUpgradedDeathSkill(const user::User& user) {
  for (const SkillId death : kBMageDeathSkills) {
    if (user.skills().GetLearnedSkill(SkillIdValue(death)).learned()) {
      return SkillIdValue(death);
    }
  }
  return 0;
}

[[nodiscard]] const summoned::Summoned* FindDeathSummoned(
    const user::User& user) {
  for (const SkillId death : kBMageDeathSkills) {
    if (const summoned::Summoned* summoned =
            user.summoned().FindSummoned(SkillIdValue(death));
        summoned != nullptr) {
      return summoned;
    }
  }
  return nullptr;
}

// BMageDeath n is the soul count CTemporaryStatView 0xD705FB draws
void SetDeathSouls(user::User& user, const wz::SkillEntry& skill,
                   const int32_t level, const int32_t souls) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kBMageDeath, souls, skill, level, now);
  HoldUntilToggledOff(entry, now);
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
}

void ClearDeathState(user::User& user, const int32_t death_skill_id) {
  if (user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kBMageDeath) == death_skill_id) {
    user.buffs().ResetTemporaryStat(death_skill_id);
  }
  if (user.skills().skill_values().Has(kDeathStateSkill)) {
    user.skills().ClearSkillValues(kDeathStateSkill);
  }
}

// DoActiveSkill_Summon 0x153DEC0 upgrades the id and never casts a second
std::optional<std::string_view> DeathCastGate(const user::User& user,
                                              const wz::SkillEntry& skill,
                                              int32_t, const SkillUseRequest&) {
  if (skill.skill_id() != GetUpgradedDeathSkill(user)) {
    return std::string_view("not the death skill of the user's job");
  }
  if (FindDeathSummoned(user) != nullptr) {
    return std::string_view("a death summon is already out");
  }
  return std::nullopt;
}

// TryDoingAttackManual 0xD5A8D0 attacks at the LP 747 level, the user's
summoned::SummonedCast DeathCast(user::User& user, const wz::SkillEntry& skill,
                                 int32_t) {
  summoned::SummonedCast cast;
  cast.skill_ids[0] = skill.skill_id();
  cast.levels[0] = static_cast<uint8_t>(std::clamp<int32_t>(
      user.character_data().character_stat().level, 1, skill.max_level()));
  cast.count = 1;
  return cast;
}

void DeathCastHandler(user::User& user, const wz::SkillEntry& skill,
                      const int32_t level, const SkillUseRequest&) {
  if (user.summoned().FindSummoned(skill.skill_id()) == nullptr) {
    return;
  }
  SetDeathSouls(user, skill, level, 0);
}

// The souls that fire the death: its x, or 32121056's under Battle Master
[[nodiscard]] int32_t GetDeathSoulThreshold(const user::User& user,
                                            const summoned::Summoned& death,
                                            const wz::SkillEntry& skill) {
  const stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  if (temporary.GetReason(CharacterTemporaryStat::kAttackCountX) ==
      SkillIdValue(SkillId::kBMage4BattleMaster)) {
    const stat::LearnedSkill master = user.skills().GetLearnedSkill(
        SkillIdValue(SkillId::kBMage4BattleMaster));
    if (master.learned() && master.data().x() > 0) {
      return master.data().x();
    }
  }
  return skill.GetLevelData(death.skill_level()).x();
}

// Its text: the next attack after x kills fires it, then time s of rest
void OnDeathOwnerAttack(user::User& user, const wz::SkillEntry&, int32_t,
                        SkillEventData& event) {
  const combat::AttackResult* result = event.attack_resolved.result;
  const summoned::Summoned* death = FindDeathSummoned(user);
  const stat::TemporaryStatEntry* held =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kBMageDeath);
  const field::Field* field = user.field();
  if (result == nullptr || death == nullptr || held == nullptr ||
      field == nullptr || held->reason != death->skill_id() || user.dead()) {
    return;
  }
  const wz::SkillEntry* skill =
      wz::SkillInfo::Get().GetSkill(death->skill_id());
  if (skill == nullptr) {
    return;
  }
  const int32_t death_level = death->skill_level();
  const wz::SkillLevelData data = skill->GetLevelData(death_level);
  const int32_t threshold =
      std::max(GetDeathSoulThreshold(user, *death, *skill), 1);
  const int64_t now_ms = util::NowSteadyMillis();
  const SkillValues& values = user.skills().skill_values();
  int32_t souls = held->value;
  const int32_t before = souls;
  if (souls >= threshold && !result->target_list().empty() &&
      now_ms >= values.Get(kDeathStateSkill, kDeathCooldownValue) &&
      now_ms >= values.Get(kDeathStateSkill, kDeathTicketValue)) {
    user.socket().SendPacket(
        net::packets::summoned::SummonedAssistAttackRequest(*death));
    std::ignore =
        user.skills().SetSkillValue(kDeathStateSkill, kDeathCooldownValue,
                                    now_ms + MillisOfSeconds(data.time()));
    std::ignore = user.skills().SetSkillValue(
        kDeathStateSkill, kDeathTicketValue,
        now_ms + constants::kDeathAssistTicketWindow.count());
    souls = 0;
  }
  int64_t boss_hits = values.Get(kDeathStateSkill, kDeathBossHitValue);
  const int64_t boss_hits_before = boss_hits;
  for (const combat::AttackTargetResult& target : result->target_list()) {
    if (target.killed) {
      ++souls;
      continue;
    }
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.damage > 0 && mob != nullptr && mob->IsBossMob()) {
      ++boss_hits;
    }
  }
  if (const int32_t per_soul = data.y(); per_soul > 0) {
    souls += static_cast<int32_t>(boss_hits / per_soul);
    boss_hits %= per_soul;
  }
  if (boss_hits != boss_hits_before) {
    std::ignore = user.skills().SetSkillValue(kDeathStateSkill,
                                              kDeathBossHitValue, boss_hits);
  }
  souls = std::min(souls, threshold);
  if (souls != before) {
    SetDeathSouls(user, *skill, death_level, souls);
  }
}

// The death attacks only for an LP 759, once, inside the ticket's window
std::optional<std::string_view> DeathAttackGate(
    user::User& user, const summoned::Summoned&,
    const summoned::SummonedAttackRequest&,
    const summoned::SummonedClock::time_point) {
  const int64_t ticket =
      user.skills().skill_values().Get(kDeathStateSkill, kDeathTicketValue);
  if (ticket == 0 || util::NowSteadyMillis() > ticket) {
    return std::string_view("no open assist attack request");
  }
  std::ignore =
      user.skills().SetSkillValue(kDeathStateSkill, kDeathTicketValue, 0);
  return std::nullopt;
}

// OnAssistAttackRequest 0xD5FAF0 attacks, then sends CP 509: the ticket ends
void OnDeathAssistAttackDone(user::User& user, const wz::SkillEntry&, int32_t,
                             SkillEventData&) {
  const int64_t ticket =
      user.skills().skill_values().Get(kDeathStateSkill, kDeathTicketValue);
  const int64_t grace =
      util::NowSteadyMillis() + constants::kDeathAssistDoneGrace.count();
  if (ticket > grace) {
    std::ignore =
        user.skills().SetSkillValue(kDeathStateSkill, kDeathTicketValue, grace);
  }
}

void OnDeathRemoved(user::User& user, const wz::SkillEntry& skill, int32_t,
                    SkillEventData&) {
  ClearDeathState(user, skill.skill_id());
}

[[nodiscard]] bool MatchesEveryJob(int32_t) { return true; }

[[maybe_unused]] const bool kBattleMageRegistered = [] {
  for (const SkillId aura : kBMageAuraSkills) {
    const int32_t aura_id = SkillIdValue(aura);
    RegisterSkillEvent(aura_id, SkillEvent::kFieldTick, &OnBMageAuraFieldTick);
    RegisterSkillEvent(aura_id, SkillEvent::kEnterField,
                       &OnBMageAuraEnterField);
    RegisterSkillEvent(aura_id, SkillEvent::kTemporaryStatEnded,
                       &OnBMageAuraEnded);
  }
  for (const SkillId death : kBMageDeathSkills) {
    const int32_t death_id = SkillIdValue(death);
    // CSummoned::Update 0xD63A60 case 6 runs TryDoingAttackManual 0xD5A8D0
    summoned::RegisterSummonedType(
        death_id, summoned::SummonedType{
                      .move_ability = summoned::MoveAbility::kWalk,
                      .assist_type = summoned::AssistType::kAttackManual});
    summoned::RegisterSummonedNoTerm(death_id);
    summoned::RegisterSummonedCast(death_id, &DeathCast);
    summoned::RegisterSummonedAttackGate(death_id, death_id, &DeathAttackGate);
    RegisterSkillUseGate(death_id, &DeathCastGate);
    RegisterSkillHandler(death_id, &DeathCastHandler);
    RegisterSkillEvent(death_id, SkillEvent::kSummonedRemoved, &OnDeathRemoved);
    RegisterSkillEvent(death_id, SkillEvent::kSummonedAssistAttackDone,
                       &OnDeathAssistAttackDone);
  }
  RegisterSkillEvent(kDeathStateSkill, SkillEvent::kAttackResolved,
                     &OnDeathOwnerAttack);
  return true;
}();

}  // namespace

void CastBMageAura(user::User& user, const wz::SkillEntry& skill,
                   const int32_t level) {
  const int32_t aura_id = skill.skill_id();
  const stat::TemporaryStatEntry* held =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kBMageAura);
  if (held != nullptr &&
      (held->reason != aura_id ||
       held->extra[kBMageAuraModeExtra] == kBMageAuraMember)) {
    user.buffs().ResetTemporaryStat(held->reason);
  }
  SetBMageAura(user, skill, level, kBMageAuraCaster, user.character_id(),
               GetAuraBossDamage(user, aura_id));
  const int64_t now_ms = util::NowSteadyMillis();
  std::ignore = user.skills().SetSkillValue(
      aura_id, kBMageAuraTickValue,
      now_ms + constants::kBMageAuraSyncInterval.count());
  std::ignore = user.skills().SetSkillValue(
      aura_id, kBMageAuraEffectValue,
      GetAuraEffectDeadline(user, skill, level, now_ms));
  SyncBMageAuraMembers(user, skill);
}

// Its text: x % of an attack's damage back as HP, and HP for each kill
LONEMS_SKILL_EVENT(SkillId::kBMage2DrainingAura, SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  if (result == nullptr || user.dead()) {
    return;
  }
  const int64_t max_hp = user.stat().basic_stat().mhp;
  int64_t heal = 0;
  if (level > 0) {
    const int64_t kills = std::ranges::count(
        result->target_list(), true, &combat::AttackTargetResult::killed);
    heal += kills * max_hp * skill.GetLevelData(level).kill_recovery_r() /
            util::kPercent32;
  }
  const stat::TemporaryStatEntry* aura =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kBMageAura);
  if (aura != nullptr && aura->reason == skill.skill_id() && aura->value > 0) {
    heal +=
        std::min(SumAttackDamage(*result) *
                     skill.GetLevelData(aura->value).x() / util::kPercent32,
                 max_hp * constants::kDrainingAuraMaxHealR / util::kPercent32);
  }
  if (heal > 0) {
    user.stat().IncHp(static_cast<int32_t>(std::min(heal, max_hp)));
  }
}

// The next cast takes the upgraded id, and no other job keeps a death
LONEMS_JOB_EVENT(JobScope::Predicate(&MatchesEveryJob), JobEvent::kJobChanged) {
  if (!job::IsJobBranch(event.job_changed.old_job, job::Job::kBMage) &&
      !job::IsJobBranch(event.job_changed.new_job, job::Job::kBMage)) {
    return;
  }
  for (const SkillId death : kBMageDeathSkills) {
    if (user.summoned().FindSummoned(SkillIdValue(death)) != nullptr) {
      std::ignore = user.summoned().RemoveSummoned(
          SkillIdValue(death), summoned::SummonedLeaveType::kDefault);
    }
    ClearDeathState(user, SkillIdValue(death));
  }
}

}  // namespace lonems::game::skill
