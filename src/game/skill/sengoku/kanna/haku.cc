#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>

#include "game/companion/companion.h"
#include "game/constants/job/kanna_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/equipment_enchant.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/job/job_remote_view.h"
#include "game/skill/sengoku/kanna/kanna.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/skill_pet/skill_pet.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/fox_man/fox_man_packet.h"
#include "net/packets/skill_pet/skill_pet_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_companion.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/fox_man_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// 42101002's SkillValues: the last accepted CP 521, steady ms
constexpr size_t kLastActionSetValue = 0;
// CUserLocal_ApplyChangeFoxManDamR adds n to nTotalDAMr. v176 sends 0
constexpr int32_t kChangeFoxManNoDamR = 0;
// 42101002's SkillValues: 1 + the upgraded byte of the FoxMan as placed
constexpr size_t kFoxManUpgradedValue = 1;
// Foxfire's SkillValues: the hits taken since the last fire was spent
constexpr size_t kFoxfireHitsValue = 0;
// Set when the last fire is used, so the hit's reflect still sees the stat
constexpr size_t kFoxfireSpentValue = 1;

[[nodiscard]] const item::ItemSlotEquip* FindFan(const user::User& user) {
  const inventory::InventoryItem* worn =
      user.character_data()
          .inventory(inventory::InventoryType::kEquip)
          .Find(static_cast<int16_t>(
              -std::to_underlying(item::BodyPart::kFpWeapon)));
  return worn != nullptr ? std::get_if<item::ItemSlotEquip>(&worn->item)
                         : nullptr;
}

// CFoxMan+12596 keeps LP 507's upgraded byte until the next LP 507
void PlaceFoxMan(user::User& user) {
  user.companion().PlaceCompanion(0);
  std::ignore = user.skills().SetSkillValue(
      SkillIdValue(SkillId::kKanna2HakuReborn), kFoxManUpgradedValue,
      int64_t{IsHakuPerfected(user)} + 1);
}

[[nodiscard]] bool IsPlacedFoxManUpgraded(const user::User& user) {
  const int64_t placed = user.skills().skill_values().Get(
      SkillIdValue(SkillId::kKanna2HakuReborn), kFoxManUpgradedValue);
  return placed == 0 ? IsHakuPerfected(user) : placed > 1;
}

[[nodiscard]] net::packets::fox_man::FoxManLook MakeFoxManLook(
    const user::User& user) {
  const item::ItemSlotEquip* fan = FindFan(user);
  return {.type = constants::kFoxManTypeDefault,
          .upgraded = IsPlacedFoxManUpgraded(user),
          .fan_item_id = fan != nullptr ? fan->base.item_id : 0};
}

void CastHakuReborn(user::User& user, const wz::SkillEntry& skill,
                    const int32_t level) {
  const bool out = HasFoxMan(user);
  const stat::TemporaryStatEntry fox_man = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kChangeFoxMan, kChangeFoxManNoDamR, skill, level,
      stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&fox_man, 1));
  field::Field* field = user.field();
  if (out || field == nullptr) {
    return;
  }
  PlaceFoxMan(user);
  const std::optional<companion::Companion>& placed = user.companion().placed();
  if (!placed) {
    return;
  }
  field->user_pool().Broadcast(net::packets::fox_man::FoxManEnterField(
      user.character_id(), *placed, MakeFoxManLook(user)));
  field->user_pool().Broadcast(
      net::packets::fox_man::FoxManShowChangeEffect(user.character_id()));
  SetHakuFoxShown(user, false);
}

void EndFoxMan(user::User& user,
               const skill::SkillEventData::TemporaryStatEnded& ended) {
  const bool fox_man = std::ranges::contains(
      ended.entries, CharacterTemporaryStat::kChangeFoxMan,
      &stat::TemporaryStatEntry::stat);
  if (!fox_man || !user.companion().placed() ||
      user.buffs().temporary_stats().IsSet(
          CharacterTemporaryStat::kChangeFoxMan)) {
    return;
  }
  user.companion().RemoveCompanion();
  if (field::Field* field = user.field()) {
    field->user_pool().Broadcast(
        net::packets::fox_man::FoxManLeaveField(user.character_id()));
  }
  SetHakuFoxShown(user, true);
}

[[nodiscard]] std::optional<std::string_view> CheckActionSet(
    const user::User& user, const wz::FoxManEvent event,
    const wz::SkillEntry& action, const int32_t level,
    const wz::FoxManActionSet& set) {
  const stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  const int32_t skill_id = action.skill_id();
  if (set.remain_hp != wz::kNoFoxManHpCondition) {
    const int32_t mhp = user.stat().basic_stat().mhp;
    const int64_t hp = user.character_data().character_stat().hp;
    if (mhp <= 0 || hp * util::kPercent / mhp > set.remain_hp) {
      return "HP above the action set's condition";
    }
  }
  if (event == wz::FoxManEvent::kBind &&
      temporary.IsSet(CharacterTemporaryStat::kStance) &&
      temporary.GetReason(CharacterTemporaryStat::kStance) == skill_id) {
    return "its Stance is already held";
  }
  if (event == wz::FoxManEvent::kFireBarrier &&
      temporary.IsSet(CharacterTemporaryStat::kFireBarrier) &&
      temporary.GetReason(CharacterTemporaryStat::kFireBarrier) == skill_id) {
    return "its FireBarrier is already held";
  }
  if (level <= 0) {
    return "not learned";
  }
  return std::nullopt;
}

void ApplyActionSet(user::User& user, const wz::FoxManEvent event,
                    const wz::SkillEntry& action, const int32_t level) {
  const wz::SkillLevelData data = action.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  switch (event) {
    case wz::FoxManEvent::kHeal:
      user.stat().IncHp(static_cast<int32_t>(
          int64_t{user.stat().basic_stat().mhp} * data.hp() / util::kPercent));
      return;
    case wz::FoxManEvent::kFireBarrier: {
      user.skills().ClearSkillValues(action.skill_id());
      const stat::TemporaryStatEntry fires = MakeSkillTemporaryStat(
          CharacterTemporaryStat::kFireBarrier, data.y(), action, level, now);
      user.buffs().SetTemporaryStat(std::span(&fires, 1));
      return;
    }
    case wz::FoxManEvent::kFoxBless: {
      const item::ItemSlotEquip* fan = FindFan(user);
      const int64_t fan_mad =
          fan != nullptr ? item::GetEquipStats(*fan).mad : 0;
      std::array<stat::TemporaryStatEntry, 3> entries = {
          MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePDD,
                                 data.indie_pdd(), action, level, now),
          MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMDD,
                                 data.indie_mdd(), action, level, now),
          MakeSkillTemporaryStat(
              CharacterTemporaryStat::kIndieMAD,
              static_cast<int32_t>(fan_mad * data.x() / util::kPercent), action,
              level, now),
      };
      const size_t count =
          entries.back().value > 0 ? entries.size() : entries.size() - 1;
      user.buffs().SetTemporaryStat(std::span(entries).first(count));
      return;
    }
    case wz::FoxManEvent::kBind: {
      const std::array entries = {
          MakeSkillTemporaryStat(CharacterTemporaryStat::kStance, data.prop(),
                                 action, level, now),
          MakeSkillTemporaryStat(CharacterTemporaryStat::kIgnoreMobpdpR,
                                 data.x(), action, level, now),
      };
      user.buffs().SetTemporaryStat(entries);
      return;
    }
    case wz::FoxManEvent::kLevelUp:
    case wz::FoxManEvent::kDead:
      return;
  }
}

void SpendFoxfire(user::User& user, const wz::SkillEntry& skill) {
  const stat::TemporaryStatEntry* held =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kFireBarrier);
  if (held == nullptr || held->reason != skill.skill_id() ||
      user.skills().skill_values().Get(skill.skill_id(), kFoxfireSpentValue) !=
          0) {
    return;
  }
  const int64_t hits =
      user.skills().skill_values().Get(skill.skill_id(), kFoxfireHitsValue) + 1;
  if (hits < constants::kFoxfireHitsPerFire) {
    std::ignore =
        user.skills().SetSkillValue(skill.skill_id(), kFoxfireHitsValue, hits);
    return;
  }
  user.skills().ClearSkillValues(skill.skill_id());
  stat::TemporaryStatEntry left = *held;
  --left.value;
  if (left.value <= 0) {
    std::ignore =
        user.skills().SetSkillValue(skill.skill_id(), kFoxfireSpentValue, 1);
    return;
  }
  user.buffs().SetTemporaryStat(std::span(&left, 1));
}

void EndSpentFoxfire(user::User& user, const wz::SkillEntry& skill) {
  if (user.skills().skill_values().Get(skill.skill_id(), kFoxfireSpentValue) ==
      0) {
    return;
  }
  user.skills().ClearSkillValues(skill.skill_id());
  const stat::TemporaryStatEntry* held =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kFireBarrier);
  if (held != nullptr && held->reason == skill.skill_id()) {
    user.buffs().ResetTemporaryStat(skill.skill_id());
  }
}

void SyncFoxManFan(user::User& user,
                   const skill::SkillEventData::EquipChanged& changed) {
  const auto fan_position =
      static_cast<int16_t>(-std::to_underlying(item::BodyPart::kFpWeapon));
  field::Field* field = user.field();
  if (field == nullptr || !HasFoxMan(user) ||
      !std::ranges::contains(changed.positions, fan_position)) {
    return;
  }
  const item::ItemSlotEquip* fan = FindFan(user);
  const int32_t fan_item_id = fan != nullptr ? fan->base.item_id : 0;
  field->user_pool().Broadcast(net::packets::fox_man::FoxManModified(
                                   user.character_id(), fan_item_id, false),
                               &user);
  user.socket().SendPacket(net::packets::fox_man::FoxManModified(
      user.character_id(), fan_item_id, true));
}

}  // namespace

bool HasFoxMan(const user::User& user) {
  return user.companion().placed() &&
         user.buffs().temporary_stats().IsSet(
             CharacterTemporaryStat::kChangeFoxMan);
}

bool IsHakuPerfected(const user::User& user) {
  return user.skills()
      .GetLearnedSkill(SkillIdValue(SkillId::kKanna4HakuPerfected))
      .learned();
}

void PlaceHeldFoxMan(user::User& user) {
  if (!user.companion().placed() &&
      user.buffs().temporary_stats().IsSet(
          CharacterTemporaryStat::kChangeFoxMan)) {
    PlaceFoxMan(user);
  }
}

int32_t GetFoxManActionSetSkill(const uint32_t action_set,
                                const bool upgraded) {
  const wz::FoxManActionSet* set =
      wz::FoxManInfo::Get().Find(wz::FoxManType::kDefault, action_set);
  if (set == nullptr || set->skill_id == 0) {
    return 0;
  }
  if (!upgraded) {
    return set->skill_id;
  }
  // get_foxman_upgraded_action_set_skill maps only the four 4210 skills
  constexpr std::array<std::pair<SkillId, SkillId>, 4> kUpgrades = {{
      {SkillId::kKanna2HakuGift, SkillId::kKanna4HakuGift},
      {SkillId::kKanna2Foxfire, SkillId::kKanna4Foxfire},
      {SkillId::kKanna2HakuBlessing, SkillId::kKanna4HakuBlessing},
      {SkillId::kKanna2BreathOfTheUnseen, SkillId::kKanna4BreathOfTheUnseen},
  }};
  const auto* const found =
      std::ranges::find(kUpgrades, static_cast<SkillId>(set->skill_id),
                        &std::pair<SkillId, SkillId>::first);
  return found != kUpgrades.end() ? SkillIdValue(found->second) : 0;
}

LONEMS_SKILL_HANDLER(SkillId::kKanna2HakuReborn) {
  CastHakuReborn(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kKanna4ShadowboundHaku) {
  CastHakuReborn(user, skill, level);
}

// Expiry, CP 230, death or a dispel ends the FoxMan. The fox comes back
LONEMS_SKILL_EVENT(SkillId::kKanna2HakuReborn,
                   SkillEvent::kTemporaryStatEnded) {
  EndFoxMan(user, event.temporary_stat_ended);
}

LONEMS_SKILL_EVENT(SkillId::kKanna4ShadowboundHaku,
                   SkillEvent::kTemporaryStatEnded) {
  EndFoxMan(user, event.temporary_stat_ended);
}

LONEMS_SKILL_EVENT(SkillId::kKanna2HakuReborn, SkillEvent::kDeath) {
  user.buffs().ResetTemporaryStatByStat(CharacterTemporaryStat::kChangeFoxMan);
}

LONEMS_SKILL_EVENT(SkillId::kKanna4ShadowboundHaku, SkillEvent::kDeath) {
  user.buffs().ResetTemporaryStatByStat(CharacterTemporaryStat::kChangeFoxMan);
}

// CFoxMan::CheckDemand 0x8B18A0, repeated on the server before the effect
LONEMS_SKILL_EVENT(SkillId::kKanna2HakuReborn, SkillEvent::kFoxManActionSet) {
  SkillEventData::FoxManActionSet& request = event.fox_man_action_set;
  const auto refuse = [&](const std::string_view why) {
    util::LogInfo("[Kanna] {} action set {} refused: {}", user.character_id(),
                  request.action_set, why);
  };
  const auto now = std::chrono::steady_clock::now();
  const int64_t now_ms = util::NowSteadyMillis();
  if (!HasFoxMan(user) || user.dead()) {
    refuse("no FoxMan out");
    return;
  }
  const int64_t last =
      user.skills().skill_values().Get(skill.skill_id(), kLastActionSetValue);
  if (last != 0 &&
      now_ms - last < constants::kFoxManActionSetInterval.count()) {
    refuse("within the action set interval");
    return;
  }
  if (request.action_set < std::to_underlying(wz::FoxManEvent::kHeal) ||
      request.action_set > std::to_underlying(wz::FoxManEvent::kBind)) {
    refuse("not a skill action set");
    return;
  }
  const bool upgraded = IsPlacedFoxManUpgraded(user);
  if ((request.upgraded != 0) != upgraded) {
    refuse("upgraded flag differs from the placed FoxMan's");
    return;
  }
  const int32_t skill_id =
      GetFoxManActionSetSkill(request.action_set, upgraded);
  const wz::SkillEntry* action = wz::SkillInfo::Get().GetSkill(skill_id);
  const wz::FoxManActionSet* set =
      wz::FoxManInfo::Get().Find(wz::FoxManType::kDefault, request.action_set);
  if (action == nullptr || set == nullptr) {
    refuse("no skill for the action set");
    return;
  }
  const int32_t action_level = user.skills().GetLearnedSkill(skill_id).level;
  if (std::cmp_not_equal(action_level, request.skill_level)) {
    refuse("skill level differs");
    return;
  }
  if (user.skills().IsSkillCoolingDown(skill_id, now)) {
    refuse("cooling down");
    return;
  }
  const auto action_event = static_cast<wz::FoxManEvent>(request.action_set);
  if (const std::optional<std::string_view> why =
          CheckActionSet(user, action_event, *action, action_level, *set)) {
    refuse(*why);
    return;
  }
  std::ignore = user.skills().TakeSkillCooltime(*action, action_level, now);
  std::ignore = user.skills().SetSkillValue(skill.skill_id(),
                                            kLastActionSetValue, now_ms);
  ApplyActionSet(user, action_event, *action, action_level);
  request.accepted = true;
  if (field::Field* field = user.field()) {
    field->user_pool().Broadcast(
        net::packets::user::UserEffectRemoteFoxManActionSetUsed(
            user.character_id(), {.fox_man_type = constants::kFoxManTypeDefault,
                                  .action_set = request.action_set,
                                  .upgraded = upgraded,
                                  .skill_level = request.skill_level}),
        &user);
  }
}

// CFoxMan::OnModified 0x8B68F0 redraws the fan from LP 511
LONEMS_SKILL_EVENT(SkillId::kKanna2HakuReborn, SkillEvent::kEquipChanged) {
  SyncFoxManFan(user, event.equip_changed);
}

LONEMS_SKILL_EVENT(SkillId::kKanna2Foxfire, SkillEvent::kHit) {
  SpendFoxfire(user, skill);
}

LONEMS_SKILL_EVENT(SkillId::kKanna4Foxfire, SkillEvent::kHit) {
  SpendFoxfire(user, skill);
}

// After the hit packet, whose kMobHitReflected reads the last fire
LONEMS_SKILL_EVENT(SkillId::kKanna2Foxfire, SkillEvent::kFieldTick) {
  EndSpentFoxfire(user, skill);
}

LONEMS_SKILL_EVENT(SkillId::kKanna4Foxfire, SkillEvent::kFieldTick) {
  EndSpentFoxfire(user, skill);
}

// The fox inline in LP 438 left the viewer drawing none of its owner's attacks
LONEMS_JOB_REMOTE_VIEW(JobScope::Predicate(&job::IsKannaJob)) {
  if (view != job::RemoteView::kEnter) {
    return;
  }
  if (const std::optional<skill_pet::SkillPet>& fox =
          owner.companion().skill_pet()) {
    out.Add(net::packets::skill_pet::SkillPetTransferField(owner.character_id(),
                                                           *fox));
  }
  const std::optional<companion::Companion>& fox_man =
      owner.companion().placed();
  if (!fox_man || !HasFoxMan(owner)) {
    return;
  }
  out.Add(net::packets::fox_man::FoxManEnterField(
      owner.character_id(), *fox_man, MakeFoxManLook(owner)));
}

}  // namespace lonems::game::skill
