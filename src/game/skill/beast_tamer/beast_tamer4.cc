#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>
#include <utility>

#include "game/combat/add_attack.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/beast_tamer_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/beast_tamer/beast_tamer.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/cleric.h"
#include "game/skill/explorer/magician/wizard_fire_poison.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/field/mob_pool_packet.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "world/party/party.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// A party passive's caster id, an extra no block of these stats reads
constexpr size_t kCatPassiveCasterExtra = 3;
// The 112120021 SkillValues slots: the next passive sync and Purr-Powered heal
constexpr size_t kCatPassiveSyncValue = 0;
constexpr size_t kPurrPoweredHealValue = 1;
// The 112121057 SkillValues slot: the steady clock ms of the next proc
constexpr size_t kBlitzkriegNextProcValue = 0;
// How long a Blitzkrieg proc stuns a non-boss mob
constexpr std::chrono::seconds kBlitzkriegStunTime{1};
// The most stats the six party passives set on one target
constexpr size_t kMaxCatPassiveEntries = 9;
// The most stats one Meow Card sets, the Gold Card's five
constexpr size_t kMaxMeowCardEntries = 5;
// FindParty 0x1531470 adds (-range, -50)-(0, 50) for 112121013
constexpr int32_t kMeowHealRectHalfHeight = 50;

constexpr int32_t kKittyBattleSquad =
    SkillIdValue(SkillId::kBeastTamer4KittyBattleSquad);
constexpr int32_t kFriendLauncherChainKey =
    SkillIdValue(SkillId::kBeastTamer4FriendLauncher);

using SkillValue = int32_t (wz::SkillLevelData::*)() const;

struct CatPassiveStat {
  CharacterTemporaryStat stat{};
  SkillValue value = nullptr;
};

struct CatPassive {
  SkillId skill;
  std::array<CatPassiveStat, 2> stats{};
};

// The CTS of each party passive, from its Skill.wz keys
constexpr auto kCatPassives = std::to_array<CatPassive>({
    {.skill = SkillId::kBeastTamer4KittyBattleSquad,
     .stats = {{{.stat = CharacterTemporaryStat::kIndiePAD,
                 .value = &wz::SkillLevelData::indie_pad},
                {.stat = CharacterTemporaryStat::kIndieMAD,
                 .value = &wz::SkillLevelData::indie_mad}}}},
    {.skill = SkillId::kBeastTamer4KittyTreats,
     .stats = {{{.stat = CharacterTemporaryStat::kIndieMHP,
                 .value = &wz::SkillLevelData::indie_mhp},
                {.stat = CharacterTemporaryStat::kIndieMMP,
                 .value = &wz::SkillLevelData::indie_mmp}}}},
    {.skill = SkillId::kBeastTamer4StickyPaws,
     .stats = {{{.stat = CharacterTemporaryStat::kDropRate,
                 .value = &wz::SkillLevelData::v},
                {}}}},
    {.skill = SkillId::kBeastTamer4CatClaws,
     .stats = {{{.stat = CharacterTemporaryStat::kCriticalBuff,
                 .value = &wz::SkillLevelData::x},
                {.stat = CharacterTemporaryStat::kIncCriticalDamMin,
                 .value = &wz::SkillLevelData::y}}}},
    {.skill = SkillId::kBeastTamer4MouserInsight,
     .stats = {{{.stat = CharacterTemporaryStat::kIgnoreMobpdpR,
                 .value = &wz::SkillLevelData::x},
                {}}}},
    {.skill = SkillId::kBeastTamer4FriendsOfArby,
     .stats = {{{.stat = CharacterTemporaryStat::kHolySymbol,
                 .value = &wz::SkillLevelData::x},
                {}}}},
});

// The three cards Meow Card draws from without the Gold Card
constexpr auto kMeowCardDraws = std::to_array<SkillId>({
    SkillId::kBeastTamer4RedCard,
    SkillId::kBeastTamer4BlueCard,
    SkillId::kBeastTamer4GreenCard,
});
constexpr auto kAllMeowCards = std::to_array<SkillId>({
    SkillId::kBeastTamer4RedCard,
    SkillId::kBeastTamer4BlueCard,
    SkillId::kBeastTamer4GreenCard,
    SkillId::kBeastTamer4GoldCard,
});

struct MeowCardStat {
  CharacterTemporaryStat stat{};
  SkillValue value = nullptr;
};
// Each card sets the stats its own Skill.wz level holds
constexpr auto kMeowCardStats = std::to_array<MeowCardStat>({
    {.stat = CharacterTemporaryStat::kIndieDamR,
     .value = &wz::SkillLevelData::indie_dam_r},
    {.stat = CharacterTemporaryStat::kIndiePDD,
     .value = &wz::SkillLevelData::pdd},
    {.stat = CharacterTemporaryStat::kIndieMDD,
     .value = &wz::SkillLevelData::mdd},
    {.stat = CharacterTemporaryStat::kIndieBooster,
     .value = &wz::SkillLevelData::indie_booster},
    {.stat = CharacterTemporaryStat::kIndieSpeed,
     .value = &wz::SkillLevelData::indie_speed},
});

[[nodiscard]] bool IsCatModeCaster(const user::User& user) {
  return GetBeastTamerMode(user.buffs().temporary_stats()) ==
         BeastTamerMode::kCat;
}

// The same user, or both in one field and each in the other's party
[[nodiscard]] bool SharesCatPassives(const user::User& caster,
                                     const user::User& member) {
  if (&caster == &member) {
    return true;
  }
  return caster.field() != nullptr && caster.field() == member.field() &&
         caster.party().party_members().FindSlot(member.character_id()) &&
         member.party().party_members().FindSlot(caster.character_id());
}

[[nodiscard]] bool HoldsSkillReason(const user::User& user,
                                    const int32_t reason) {
  return std::ranges::contains(user.buffs().temporary_stats().entries(), reason,
                               &stat::TemporaryStatEntry::reason);
}

// The entry a copy would replace: the stat, and its reason for an indie stat
[[nodiscard]] const stat::TemporaryStatEntry* FindHeldCatPassiveStat(
    const user::User& target, const stat::TemporaryStatEntry& entry) {
  const bool indie = stat::IsIndieTempStat(entry.stat);
  for (const stat::TemporaryStatEntry& held :
       target.buffs().temporary_stats().entries()) {
    if (held.stat == entry.stat && (!indie || held.reason == entry.reason)) {
      return &held;
    }
  }
  return nullptr;
}

// An equal or stronger stat of another source stays, an unchanged copy too
[[nodiscard]] bool NeedsCatPassiveStat(const user::User& target,
                                       const stat::TemporaryStatEntry& entry,
                                       const uint32_t caster_id) {
  const stat::TemporaryStatEntry* held = FindHeldCatPassiveStat(target, entry);
  if (held == nullptr) {
    return true;
  }
  const bool own =
      held->reason == entry.reason &&
      std::cmp_equal(held->extra[kCatPassiveCasterExtra], caster_id);
  return own ? held->value != entry.value : held->value < entry.value;
}

using CatPassiveEntries =
    std::array<stat::TemporaryStatEntry, kMaxCatPassiveEntries>;

[[nodiscard]] size_t MakeCatPassiveEntries(const user::User& caster,
                                           CatPassiveEntries& out) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  size_t count = 0;
  for (const CatPassive& passive : kCatPassives) {
    const stat::LearnedSkill learned =
        caster.skills().GetLearnedSkill(SkillIdValue(passive.skill));
    if (!learned.learned()) {
      continue;
    }
    const wz::SkillLevelData data = learned.data();
    for (const CatPassiveStat& passive_stat : passive.stats) {
      const int32_t value =
          passive_stat.value == nullptr ? 0 : (data.*passive_stat.value)();
      if (value <= 0 || count == out.size()) {
        continue;
      }
      stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
          passive_stat.stat, value, *learned.entry, learned.level, now);
      HoldUntilToggledOff(entry, now);
      entry.extra[kCatPassiveCasterExtra] =
          static_cast<int32_t>(caster.character_id());
      out[count++] = entry;
    }
  }
  return count;
}

// One LP 45 with the stats the target lacks, none when nothing changed
void GiveCatPassives(const user::User& caster, user::User& target,
                     const std::span<const stat::TemporaryStatEntry> entries) {
  if (target.dead()) {
    return;
  }
  CatPassiveEntries changed{};
  size_t count = 0;
  for (const stat::TemporaryStatEntry& entry : entries) {
    if (NeedsCatPassiveStat(target, entry, caster.character_id())) {
      changed[count++] = entry;
    }
  }
  if (count != 0) {
    target.buffs().SetTemporaryStat(std::span(changed).first(count));
  }
}

void SyncCatPassiveMembers(user::User& caster) {
  const field::Field* field = caster.field();
  if (field == nullptr || !IsCatModeCaster(caster)) {
    return;
  }
  CatPassiveEntries entries{};
  const size_t count = MakeCatPassiveEntries(caster, entries);
  if (count == 0) {
    return;
  }
  const std::span<const stat::TemporaryStatEntry> made =
      std::span(entries).first(count);
  GiveCatPassives(caster, caster, made);
  if (caster.party().party_members().party_id == 0) {
    return;
  }
  for (const uint32_t member_id :
       caster.party().party_members().character_ids) {
    if (member_id == 0 || member_id == caster.character_id()) {
      continue;
    }
    user::User* member = field->user_pool().Find(member_id);
    if (member != nullptr && SharesCatPassives(caster, *member)) {
      GiveCatPassives(caster, *member, made);
    }
  }
}

void ArmCatPassiveSync(user::User& user, const int64_t now_ms) {
  std::ignore = user.skills().SetSkillValue(
      kKittyBattleSquad, kCatPassiveSyncValue,
      now_ms + constants::kPartyPassiveSyncInterval.count());
}

// A Cat-mode caster syncs once per kPartyPassiveSyncInterval
void TickCatPassiveCaster(user::User& user) {
  if (!IsCatModeCaster(user)) {
    if (user.skills().skill_values().Has(kKittyBattleSquad)) {
      user.skills().ClearSkillValues(kKittyBattleSquad);
    }
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  if (now_ms < user.skills().skill_values().Get(kKittyBattleSquad,
                                                kCatPassiveSyncValue)) {
    return;
  }
  ArmCatPassiveSync(user, now_ms);
  SyncCatPassiveMembers(user);
}

// The copy's caster still lends it: present, in Cat mode, learned, in party
[[nodiscard]] bool IsCatPassiveLent(const user::User& holder,
                                    const stat::TemporaryStatEntry& copy) {
  const auto caster_id =
      static_cast<uint32_t>(copy.extra[kCatPassiveCasterExtra]);
  const field::Field* field = holder.field();
  const user::User* caster = &holder;
  if (caster_id != holder.character_id()) {
    caster = field == nullptr ? nullptr : field->user_pool().Find(caster_id);
  }
  return caster != nullptr && IsCatModeCaster(*caster) &&
         caster->skills().GetLearnedSkill(copy.reason).learned() &&
         SharesCatPassives(*caster, holder);
}

void CheckCatPassiveCopies(user::User& holder, const int32_t reason) {
  for (const stat::TemporaryStatEntry& entry :
       holder.buffs().temporary_stats().entries()) {
    if (entry.reason != reason) {
      continue;
    }
    if (!IsCatPassiveLent(holder, entry)) {
      holder.buffs().ResetTemporaryStat(reason);
    }
    return;
  }
}

// The caster left Cat mode: its own entries and every copy it lent end
void EndCatPassives(user::User& caster) {
  const field::Field* field = caster.field();
  const auto end_lent = [&caster](user::User& holder) {
    for (const CatPassive& passive : kCatPassives) {
      const int32_t reason = SkillIdValue(passive.skill);
      const bool lent = std::ranges::any_of(
          holder.buffs().temporary_stats().entries(),
          [&](const stat::TemporaryStatEntry& entry) {
            return entry.reason == reason &&
                   std::cmp_equal(entry.extra[kCatPassiveCasterExtra],
                                  caster.character_id());
          });
      if (lent) {
        holder.buffs().ResetTemporaryStat(reason);
      }
    }
  };
  end_lent(caster);
  if (field == nullptr) {
    return;
  }
  for (const uint32_t member_id :
       caster.party().party_members().character_ids) {
    user::User* member = member_id == 0 || member_id == caster.character_id()
                             ? nullptr
                             : field->user_pool().Find(member_id);
    if (member != nullptr) {
      end_lent(*member);
    }
  }
  for (const uint32_t member_id :
       caster.party().party_members().character_ids) {
    user::User* other = member_id == 0 || member_id == caster.character_id()
                            ? nullptr
                            : field->user_pool().Find(member_id);
    if (other != nullptr && IsCatModeCaster(*other)) {
      SyncCatPassiveMembers(*other);
    }
  }
}

// The stat window's mean line, the base of the Cat's server damage
[[nodiscard]] int64_t MeanCatStatWindowLine(const user::User& user) {
  const field::Field* field = user.field();
  const stat::StatWindow window = stat::MakeStatWindow(
      user.character_data(), user.stat().basic_stat(),
      user.stat().secondary_stat(), user.stat().passive_skill_data(),
      user.stat().forced_stat(), user.buffs().temporary_stats(),
      GetDragonFury(user.combat().client_calc_damage_values().applied()),
      field != nullptr ? &field->field_template() : nullptr);
  if (!window.damage_shown) {
    return 0;
  }
  return (int64_t{window.damage_min} + window.damage_max) / 2;
}

// Gold Card at 112120019's x when learned, else one of the other three
[[nodiscard]] SkillId PickMeowCard(const user::User& user,
                                   const field::Field& field) {
  const stat::LearnedSkill gold = user.skills().GetLearnedSkill(
      SkillIdValue(SkillId::kBeastTamer4MeowGoldCard));
  if (gold.learned() && RollSkillProp(field, gold.data().x())) {
    return SkillId::kBeastTamer4GoldCard;
  }
  const int32_t last = static_cast<int32_t>(kMeowCardDraws.size()) - 1;
  const int32_t index =
      field.rng() == nullptr ? 0 : field.rng()->NextInt(0, last);
  return kMeowCardDraws[static_cast<size_t>(index)];
}

void DrawMeowCard(user::User& user, const wz::SkillEntry& cast,
                  const int32_t level, const SkillUseRequest& request) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const int32_t card_id = SkillIdValue(PickMeowCard(user, *field));
  const stat::LearnedSkill card = user.skills().GetLearnedSkill(card_id);
  const wz::SkillEntry* card_entry =
      card.entry != nullptr ? card.entry
                            : wz::SkillInfo::Get().GetSkill(card_id);
  if (card_entry == nullptr) {
    return;
  }
  const int32_t card_level = card.level > 0 ? card.level : level;
  const wz::SkillLevelData data = card_entry->GetLevelData(card_level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, kMaxMeowCardEntries> entries{};
  size_t count = 0;
  for (const MeowCardStat& card_stat : kMeowCardStats) {
    if (const int32_t value = (data.*card_stat.value)(); value != 0) {
      entries[count++] = MakeSkillTemporaryStat(card_stat.stat, value,
                                                *card_entry, card_level, now);
    }
  }
  std::array<user::User*, world::party::kMaxPartyMembers + 1> holders{};
  holders[0] = &user;
  const size_t members = FindPartySkillTargets(
      user, cast, level,
      request.affected_member_bits.value_or(kNoPartyMemberBits),
      std::span(holders).subspan<1, world::party::kMaxPartyMembers>());
  for (user::User* holder : std::span(holders).first(members + 1)) {
    for (const SkillId other : kAllMeowCards) {
      if (SkillIdValue(other) != card_id &&
          HoldsSkillReason(*holder, SkillIdValue(other))) {
        holder->buffs().ResetTemporaryStat(SkillIdValue(other));
      }
    }
  }
  const std::span<const stat::TemporaryStatEntry> drawn =
      std::span(entries).first(count);
  if (!drawn.empty()) {
    user.buffs().SetTemporaryStat(drawn);
  }
  ShareTemporaryStats(user, *card_entry, card_level,
                      std::span(holders).subspan(1, members), drawn);
  util::LogDebug("[Skill] {} drew Meow Card {} for {} members",
                 user.character_id(), card_id, members);
}

// The client gates 112120019 on 112121006's cooltime, so both cool together
void ShareMeowCardCooltime(user::User& user, const int32_t cast_id) {
  const int32_t meow_card = SkillIdValue(SkillId::kBeastTamer4MeowCard);
  const int32_t other = cast_id == meow_card
                            ? SkillIdValue(SkillId::kBeastTamer4MeowGoldCard)
                            : meow_card;
  if (!user.skills().GetLearnedSkill(other).learned()) {
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const int64_t left = std::chrono::ceil<std::chrono::seconds>(
                           user.skills().SkillCooltimeLeft(cast_id, now))
                           .count();
  if (left > 0) {
    user.skills().SetSkillCooltime(other, util::ClampToInt32(left), now);
  }
}

// A new cast replaces the caster's area of the skill (LP 848, then LP 846)
void ReplaceOwnCatArea(const user::User& user,
                       const combat::AttackRequest& request) {
  field::Field* field = user.field();
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(request.skill_id);
  const int32_t level = user.skills().GetLearnedSkill(request.skill_id).level;
  if (field == nullptr || user.dead() || entry == nullptr || level <= 0) {
    return;
  }
  field::AffectedAreaPool& pool = field->affected_area_pool();
  while (const std::optional<field::ObjectId> oldest =
             pool.FindOldestOwned(user.character_id(), request.skill_id)) {
    pool.Remove(*oldest, false, field->user_pool());
  }
  if (pool.CreateSkillArea(user.character_id(), *entry, level,
                           {.x = user.position().x, .y = user.position().y},
                           request.left, std::nullopt,
                           std::chrono::steady_clock::now(),
                           field->user_pool()) == nullptr) {
    util::LogWarn("[Skill] {} skill {} level {} made no area",
                  user.character_id(), request.skill_id, level);
  }
}

// Mobs inside without the owner's running burn, at most mobCount burning
void BurnPurrZoneMobs(field::Field& field, const field::AffectedArea& area,
                      const user::User& owner, const wz::SkillLevelData& data,
                      const std::chrono::steady_clock::time_point now) {
  const int64_t line = MeanCatStatWindowLine(owner);
  if (line <= 0 || data.dot() <= 0 || data.dot_time() <= 0) {
    return;
  }
  const mob::BurnedInfo info = MakeLineBurn(
      area.owner_id,
      SkillBurn{.skill_id = area.skill_id,
                .lines = 1,
                .dot = data.dot(),
                .interval_seconds = std::max(data.dot_interval(), 1),
                .time_seconds = data.dot_time(),
                .max_super_pos = 0,
                .keep_one_hp = false},
      line, now);
  const int32_t cap = data.mob_count() > 0
                          ? data.mob_count()
                          : static_cast<int32_t>(field.mob_pool().size());
  int32_t burning = 0;
  for (size_t index = 0; index < field.mob_pool().size() && burning < cap;
       ++index) {
    const mob::Mob& mob = field.mob_pool().mobs()[index];
    if (mob.dead() || !area.rect.ContainsMob(mob)) {
      continue;
    }
    ++burning;
    if (mob.FindBurn(area.owner_id, area.skill_id, now) == nullptr) {
      std::ignore = field.SetMobBurned(mob.object_id(), info, now);
    }
  }
}

// Party members inside, the owner too, get hp each, with Heal's effect
void HealPurrZoneParty(const field::Field& field,
                       const field::AffectedArea& area, user::User& owner,
                       const wz::SkillEntry& skill,
                       const wz::SkillLevelData& data) {
  if (data.hp() <= 0) {
    return;
  }
  const auto heal = [&](user::User& target) {
    if (target.dead() ||
        !area.rect.Contains(field::FieldPoint{.x = target.position().x,
                                              .y = target.position().y}) ||
        target.character_data().character_stat().hp >=
            target.stat().basic_stat().mhp) {
      return false;
    }
    target.stat().IncHp(data.hp());
    return true;
  };
  std::ignore = heal(owner);
  std::array<user::User*, world::party::kMaxPartyMembers> healed{};
  size_t count = 0;
  for (const uint32_t member_id : owner.party().party_members().character_ids) {
    if (member_id == 0 || member_id == owner.character_id()) {
      continue;
    }
    user::User* member = field.user_pool().Find(member_id);
    if (member != nullptr && SharesCatPassives(owner, *member) &&
        heal(*member)) {
      healed[count++] = member;
    }
  }
  ShareTemporaryStats(owner, skill, area.level, std::span(healed).first(count),
                      {});
}

void ProcBlitzkrieg(field::Field& field, const field::AffectedArea& area,
                    const user::User& caster,
                    const std::chrono::steady_clock::time_point now) {
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(area.skill_id);
  if (skill == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill->GetLevelData(area.level);
  const std::optional<field::AffectedAreaRect> rect =
      field::MakeSkillSecondRect(data, {.x = area.x, .y = area.y}, !area.flip);
  const int64_t amount =
      MeanCatStatWindowLine(caster) * data.damage() / util::kPercent32;
  if (!rect || amount <= 0) {
    return;
  }
  std::array<field::ObjectId, constants::kMaxBlitzkriegTargets> targets{};
  size_t count = 0;
  for (const mob::Mob& mob : field.mob_pool().mobs()) {
    if (count == targets.size()) {
      break;
    }
    if (!mob.dead() && rect->ContainsMob(mob)) {
      targets[count++] = mob.object_id();
    }
  }
  const mob::MobTemporaryStatEntry stun{.stat = mob::MobStatFlag::kStun,
                                        .value = kSkillMobStatusActive,
                                        .reason = area.skill_id,
                                        .expire = now + kBlitzkriegStunTime};
  for (const field::ObjectId mob_id : std::span(targets).first(count)) {
    const mob::Mob* mob = field.mob_pool().Find(mob_id);
    if (mob == nullptr || mob->dead()) {
      continue;
    }
    const bool boss = mob->IsBossMob();
    const net::OutPacket damaged =
        net::packets::mob_pool::MobDamaged(*mob, util::ClampToInt32(amount));
    const field::MobDamageOutcome outcome = field.DamageMob(
        mob_id,
        field::MobDamageRequest{.attacker = caster.character_id(),
                                .amount = amount,
                                .source = mob::MobDamageSource::kAttack,
                                .show_hp_to = &caster},
        now);
    if (!outcome.applied || outcome.gated) {
      continue;
    }
    field.user_pool().Broadcast(damaged);
    if (!outcome.killed && !boss && RollSkillProp(field, data.hc_prop())) {
      std::ignore = field.SetMobTemporaryStat(mob_id, std::span(&stun, 1), now);
    }
  }
}

// DoActiveAddAttackAfterSkill type 3 casts the next step with no cost
void OpenFriendLauncherStep(user::User& user,
                            const combat::AttackRequest& request) {
  combat::OpenAddAttackFollowUps(user, kFriendLauncherChainKey,
                                 request.skill_id,
                                 combat::kAddAttackLinkWindow);
}

[[nodiscard]] combat::AttackGate TakeFriendLauncherStep(
    user::User& user, const combat::AttackRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (combat::TakeAddAttackFollowUp(user, kFriendLauncherChainKey,
                                    request.skill_id, now)) {
    return {.result = combat::AttackGateResult::kAllowFree, .reason = {}};
  }
  return {.result = combat::AttackGateResult::kRefuse,
          .reason = "no Friend Launcher step opened it"};
}

}  // namespace

LONEMS_SKILL_EVENT(SkillId::kBeastTamer4KittyBattleSquad,
                   SkillEvent::kFieldTick) {
  CheckCatPassiveCopies(user, skill.skill_id());
  TickCatPassiveCaster(user);
}

// A copy that rode a migration ends here, a caster's passives reach the field
LONEMS_SKILL_EVENT(SkillId::kBeastTamer4KittyBattleSquad,
                   SkillEvent::kEnterField) {
  CheckCatPassiveCopies(user, skill.skill_id());
  if (IsCatModeCaster(user)) {
    ArmCatPassiveSync(user, util::NowSteadyMillis());
    SyncCatPassiveMembers(user);
  }
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamer4KittyTreats, SkillEvent::kFieldTick) {
  CheckCatPassiveCopies(user, skill.skill_id());
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamer4KittyTreats, SkillEvent::kEnterField) {
  CheckCatPassiveCopies(user, skill.skill_id());
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamer4StickyPaws, SkillEvent::kFieldTick) {
  CheckCatPassiveCopies(user, skill.skill_id());
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamer4StickyPaws, SkillEvent::kEnterField) {
  CheckCatPassiveCopies(user, skill.skill_id());
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamer4CatClaws, SkillEvent::kFieldTick) {
  CheckCatPassiveCopies(user, skill.skill_id());
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamer4CatClaws, SkillEvent::kEnterField) {
  CheckCatPassiveCopies(user, skill.skill_id());
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamer4MouserInsight, SkillEvent::kFieldTick) {
  CheckCatPassiveCopies(user, skill.skill_id());
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamer4MouserInsight,
                   SkillEvent::kEnterField) {
  CheckCatPassiveCopies(user, skill.skill_id());
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamer4FriendsOfArby, SkillEvent::kFieldTick) {
  CheckCatPassiveCopies(user, skill.skill_id());
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamer4FriendsOfArby,
                   SkillEvent::kEnterField) {
  CheckCatPassiveCopies(user, skill.skill_id());
}

LONEMS_BEAST_MODE_CHANGED() {
  if (old_mode == BeastTamerMode::kCat) {
    EndCatPassives(user);
  } else if (new_mode == BeastTamerMode::kCat) {
    ArmCatPassiveSync(user, util::NowSteadyMillis());
    SyncCatPassiveMembers(user);
  }
}

// Its text: hp and mp every 4 seconds while in Cat Mode
LONEMS_SKILL_EVENT(SkillId::kBeastTamer4PurrPowered, SkillEvent::kFieldTick) {
  if (level <= 0 || user.dead() || !IsCatModeCaster(user)) {
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  const int64_t next = user.skills().skill_values().Get(kKittyBattleSquad,
                                                        kPurrPoweredHealValue);
  if (next != 0 && now_ms < next) {
    return;
  }
  std::ignore = user.skills().SetSkillValue(
      kKittyBattleSquad, kPurrPoweredHealValue,
      now_ms + constants::kPurrPoweredInterval.count());
  if (next == 0) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const character::CharacterStat& stat = user.character_data().character_stat();
  if (data.hp() > 0 && stat.hp < user.stat().basic_stat().mhp) {
    user.stat().IncHp(data.hp());
  }
  if (data.mp() > 0 && stat.mp < user.stat().basic_stat().mmp) {
    user.stat().IncMp(data.mp());
  }
}

// CUserLocal::DoActiveSkill_Heal 0x1534EE0: CP 229 heals, then CP 107 hits
LONEMS_SKILL_HANDLER(SkillId::kBeastTamer4MeowHeal) {
  const wz::SkillLevelData& data = skill.GetLevelData(level);
  HealPercentOfMax(user, data.hp());
  std::array<user::User*, world::party::kMaxPartyMembers> targets{};
  const size_t count = FindPartySkillTargets(
      user, skill.skill_id(),
      PartySkillRect{.left = -data.range(),
                     .top = -kMeowHealRectHalfHeight,
                     .right = 0,
                     .bottom = kMeowHealRectHalfHeight},
      request.affected_member_bits.value_or(kNoPartyMemberBits), targets);
  const std::span<user::User* const> reached = std::span(targets).first(count);
  for (user::User* member : reached) {
    HealPercentOfMax(*member, data.hp());
  }
  ShareTemporaryStats(user, skill, level, reached, {});
  GrantAttackPermit(user, skill.skill_id(), std::chrono::steady_clock::now());
}

LONEMS_ATTACK_GATE(SkillId::kBeastTamer4MeowHeal) {
  return TakeAttackPermit(user, request.skill_id, now, kHealAttackWindow);
}

// A permit no CP 107 took frees its SkillValues slot once its window passed
LONEMS_SKILL_EVENT(SkillId::kBeastTamer4MeowHeal, SkillEvent::kFieldTick) {
  const int64_t granted =
      user.skills().skill_values().Get(skill.skill_id(), kAttackPermitValue);
  if (granted > 0 &&
      util::NowSteadyMillis() - granted > kHealAttackWindow.count()) {
    user.skills().ClearSkillValues(skill.skill_id());
  }
}

// Its text: abnormal statuses of the caster and nearby members, at prop
LONEMS_SKILL_HANDLER(SkillId::kBeastTamer4MeowCure) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  constexpr size_t kMembers = world::party::kMaxPartyMembers;
  std::array<user::User*, kMembers + 1> targets{};
  targets[0] = &user;
  const size_t members = FindPartySkillTargets(
      user, skill, level,
      request.affected_member_bits.value_or(kNoPartyMemberBits),
      std::span(targets).subspan<1, kMembers>());
  size_t cured = 0;
  for (user::User* target : std::span(targets).first(members + 1)) {
    if (std::ranges::any_of(target->buffs().temporary_stats().entries(),
                            mob::IsMobDiseaseEntry) &&
        RollSkillProp(*field, data.prop())) {
      CureMobDiseases(*target);
      ++cured;
    }
  }
  ShareTemporaryStats(user, skill, level,
                      std::span(targets).subspan(1, members), {});
  util::LogDebug("[Skill] {} Meow Cure cured {} of {} users",
                 user.character_id(), cured, members + 1);
  DispelMobs(user, skill, level, request.target_mobs);
}

LONEMS_SKILL_HANDLER(SkillId::kBeastTamer4MeowRevive) {
  user.skills().ReviveParty(
      skill, level, request.affected_member_bits.value_or(kNoPartyMemberBits));
}

LONEMS_SKILL_HANDLER(SkillId::kBeastTamer4MeowCard) {
  DrawMeowCard(user, skill, level, request);
  ShareMeowCardCooltime(user, skill.skill_id());
}

LONEMS_SKILL_HANDLER(SkillId::kBeastTamer4MeowGoldCard) {
  DrawMeowCard(user, skill, level, request);
  ShareMeowCardCooltime(user, skill.skill_id());
}

// Its text: the caster turns invincible, the party gets the damage
LONEMS_SKILL_HANDLER(SkillId::kBeastTamer4TeamRoar) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNotDamaged,
                             kNotDamagedActive, skill, level, now),
  };
  entries[1].caster_only = true;
  user.buffs().SetTemporaryStat(entries);
}

// info/mes reduceTargetPDP&&reduceTargetMDP: x is already negative
LONEMS_ATTACK_HANDLER(SkillId::kBeastTamer4FireKitty) {
  const field::FieldClock::time_point expire =
      field::FieldClock::now() + std::chrono::seconds(skill.time());
  const std::array entries = {
      mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kPDR,
                                 .value = skill.x(),
                                 .reason = request.skill_id,
                                 .expire = expire},
      mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kMDR,
                                 .value = skill.x(),
                                 .reason = request.skill_id,
                                 .expire = expire},
  };
  SetHitMobStatus(user, result, entries, kSkillPropAlways, true);
}

LONEMS_ATTACK_HANDLER(SkillId::kBeastTamer4PurrZone) {
  ReplaceOwnCatArea(user, request);
}

LONEMS_AFFECTED_AREA_TICK(SkillId::kBeastTamer4PurrZone) {
  user::User* owner = field.user_pool().Find(area.owner_id);
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(area.skill_id);
  if (owner == nullptr || owner->dead() || skill == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill->GetLevelData(area.level);
  const int64_t interval = std::max(data.dot_interval(), 1);
  if (now < area.created ||
      std::chrono::duration_cast<std::chrono::seconds>(now - area.created)
                  .count() %
              interval !=
          0) {
    return;
  }
  BurnPurrZoneMobs(field, area, *owner, data, now);
  HealPurrZoneParty(field, area, *owner, *skill, data);
}

LONEMS_ATTACK_HANDLER(SkillId::kBeastTamer4CatCradleBlitzkrieg) {
  ReplaceOwnCatArea(user, request);
}

// Its text: a party member's successful hit inside damages every mob in range
LONEMS_AFFECTED_AREA_ATTACK(SkillId::kBeastTamer4CatCradleBlitzkrieg) {
  user::User* caster = field.user_pool().Find(area.owner_id);
  if (caster == nullptr || caster->dead() ||
      (caster != &attacker &&
       !caster->party().party_members().FindSlot(attacker.character_id()))) {
    return;
  }
  if (std::ranges::none_of(
          hits, [&area](const combat::AttackTargetResult& hit) {
            return hit.damage > 0 && area.rect.Contains(field::FieldPoint{
                                         .x = hit.x, .y = hit.y});
          })) {
    return;
  }
  const int64_t now_ms = util::SteadyMillis(now);
  if (now_ms < caster->skills().skill_values().Get(area.skill_id,
                                                   kBlitzkriegNextProcValue) ||
      !caster->skills().SetSkillValue(
          area.skill_id, kBlitzkriegNextProcValue,
          now_ms + constants::kBlitzkriegProcInterval.count())) {
    return;
  }
  ProcBlitzkrieg(field, area, *caster, now);
}

// The proc pacing slot frees once the caster has no area of it left
LONEMS_SKILL_EVENT(SkillId::kBeastTamer4CatCradleBlitzkrieg,
                   SkillEvent::kFieldTick) {
  const field::Field* field = user.field();
  if (user.skills().skill_values().Has(skill.skill_id()) &&
      (field == nullptr || field->affected_area_pool().CountOwned(
                               user.character_id(), skill.skill_id()) == 0)) {
    user.skills().ClearSkillValues(skill.skill_id());
  }
}

LONEMS_ATTACK_HANDLER(SkillId::kBeastTamer4FriendLauncher) {
  OpenFriendLauncherStep(user, request);
}

LONEMS_ATTACK_GATE(SkillId::kBeastTamer4FriendLauncher2) {
  return TakeFriendLauncherStep(user, request, now);
}

LONEMS_ATTACK_HANDLER(SkillId::kBeastTamer4FriendLauncher2) {
  OpenFriendLauncherStep(user, request);
}

LONEMS_ATTACK_GATE(SkillId::kBeastTamer4FriendLauncher3) {
  return TakeFriendLauncherStep(user, request, now);
}

LONEMS_ATTACK_HANDLER(SkillId::kBeastTamer4FriendLauncher3) {
  OpenFriendLauncherStep(user, request);
}

LONEMS_ATTACK_GATE(SkillId::kBeastTamer4FriendLauncher4) {
  return TakeFriendLauncherStep(user, request, now);
}

// The chain's last step frees its SkillValues slot
LONEMS_ATTACK_HANDLER(SkillId::kBeastTamer4FriendLauncher4) {
  user.skills().ClearSkillValues(kFriendLauncherChainKey);
}

}  // namespace lonems::game::skill
