#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/skill/cygnus/night_walker/night_walker.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "net/packets/user/user_packet.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/inventory/user_inventory.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// ShadowServant and ShadowIllusion n, which only the buff icon reads
constexpr int32_t kCloneBuffActive = 1;
// ReviveOnce n, which SetDamaged 0x150A9F0 reads only through its r
constexpr int32_t kAscensionReviveArmed = 1;
// The HP a Darkness Ascending revive leaves before its recovery
constexpr int32_t kAscensionReviveHp = 1;
// Its text: invincible for 2 s at the end of the recovery
constexpr int32_t kAscensionEndInvincibleMs = 2000;
// The 14110030 slots: bats the recovery used, its last CP 505
constexpr size_t kAscensionBatsUsedValue = 0;
constexpr size_t kAscensionLastBatValue = 1;

constexpr int32_t kDarkServant =
    SkillIdValue(SkillId::kNightWalker3DarkServant);

[[nodiscard]] bool OwnsShadowIllusionClone(const user::User& user) {
  return user.summoned().FindSummoned(
             SkillIdValue(SkillId::kNightWalker4ShadowIllusion1055)) != nullptr;
}

void HealMaxHpPercent(user::User& user, const int32_t percent) {
  if (percent <= 0 || user.dead()) {
    return;
  }
  user.stat().IncHp(static_cast<int32_t>(int64_t{user.stat().basic_stat().mhp} *
                                         percent / util::kPercent));
}

}  // namespace

// CSummoned::Init 0xD5FE80 walks a clone after its owner by skill id
LONEMS_SUMMONED_TYPE(SkillId::kNightWalker3DarkServant,
                     summoned::MoveAbility::kWalkClone,
                     summoned::AssistType::kNone);

// DoActiveSkill_Summon 0x153DEC0 never sends it beside a 14121055
LONEMS_SKILL_USE_GATE(SkillId::kNightWalker3DarkServant) {
  if (OwnsShadowIllusionClone(user)) {
    return std::string_view("Shadow Illusion clones are out");
  }
  return std::nullopt;
}

LONEMS_SKILL_BUFF(SkillId::kNightWalker3DarkServant,
                  {CharacterTemporaryStat::kShadowServant, kCloneBuffActive})

// is_cancelable_buff_skill 0xC79D20: a CP 230 ends the clone too
LONEMS_SKILL_EVENT(SkillId::kNightWalker3DarkServant,
                   SkillEvent::kTemporaryStatEnded) {
  std::ignore = user.summoned().RemoveSummoned(
      kDarkServant, summoned::SummonedLeaveType::kDefault);
}

LONEMS_SKILL_EVENT(SkillId::kNightWalker3DarkServant,
                   SkillEvent::kSummonedRemoved) {
  if (user.summoned().FindSummoned(kDarkServant) == nullptr &&
      user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kShadowServant) == kDarkServant) {
    user.buffs().ResetTemporaryStat(kDarkServant);
  }
}

// DoActiveSkill_StatChange sends it only with a claw worn
LONEMS_SKILL_USE_GATE(SkillId::kNightWalker3SpiritProjection) {
  if (GetWornWeaponType(user.character_data(), item::BodyPart::kWeapon) !=
      item::WeaponType::kThrowingGlove) {
    return std::string_view("no claw worn");
  }
  return std::nullopt;
}

// Its text: the cast takes bulletConsume stars of the stack it names
LONEMS_SKILL_HANDLER(SkillId::kNightWalker3SpiritProjection) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int32_t item_id = request.bullet_item_id;
  if (!item::IsJavelinItem(item_id) || data.bullet_consume() <= 0) {
    util::LogWarn("[Skill] {} Spirit Projection with item {} set nothing",
                  user.character_id(), item_id);
    return;
  }
  const std::expected<inventory::InventoryChange, inventory::InventoryError>
      change = inventory::RemoveItemAcrossStacks(user.character_data(), item_id,
                                                 data.bullet_consume(),
                                                 util::NowUnixMillis());
  if (!change) {
    util::LogWarn(
        "[Skill] {} Spirit Projection with item {} set nothing: fewer than {} "
        "stars",
        user.character_id(), item_id, data.bullet_consume());
    return;
  }
  user.inventory().ApplyInventoryChange(*change, false);
  const stat::TemporaryStatEntry stars =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNoBulletConsume,
                             item_id - constants::kShadowStarsItemBase, skill,
                             level, stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&stars, 1));
}

// UpdateSelfStatChange 0x1496990 arms it every 500 ms until r is set
LONEMS_SKILL_USE_GATE(SkillId::kNightWalker3DarknessAscending) {
  if (user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kReviveOnce) == skill.skill_id()) {
    return std::string_view("Darkness Ascending is armed already");
  }
  return std::nullopt;
}

// The cooltime starts at the revive, not at the arming
LONEMS_SKILL_COOLTIME(SkillId::kNightWalker3DarknessAscending) { return 0; }

LONEMS_SKILL_HANDLER(SkillId::kNightWalker3DarknessAscending) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry revive =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kReviveOnce,
                             kAscensionReviveArmed, skill, level, now);
  HoldUntilToggledOff(revive, now);
  revive.caster_only = true;
  user.buffs().SetTemporaryStat(std::span(&revive, 1));
}

// Its text: at 0 HP, recover x% per subTime s, w% more per bat used
LONEMS_SKILL_EVENT(SkillId::kNightWalker3DarknessAscending, SkillEvent::kHit) {
  if (!event.hit.lethal || event.hit.prevented || level <= 0 ||
      user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kReviveOnce) != skill.skill_id()) {
    return;
  }
  event.hit.prevented = true;
  const wz::SkillLevelData data = skill.GetLevelData(level);
  user.buffs().ResetTemporaryStat(skill.skill_id());
  user.stat().IncHp(kAscensionReviveHp -
                    user.character_data().character_stat().hp);
  user.skills().SetSkillCooltime(skill.skill_id(), data.cooltime(),
                                 std::chrono::steady_clock::now());
  const int32_t window_ms = data.sub_time() * util::kMillisPerSecond32;
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry ascension = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kDarknessAscension, data.z(), skill, level, now);
  ascension.duration_ms = window_ms;
  ascension.expire = now + std::chrono::milliseconds(window_ms);
  stat::TemporaryStatEntry guard =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNotDamaged,
                             kNotDamagedActive, skill, level, now);
  guard.duration_ms = window_ms + kAscensionEndInvincibleMs;
  guard.expire = now + std::chrono::milliseconds(guard.duration_ms);
  const std::array entries = {ascension, guard};
  user.skills().ClearSkillValues(skill.skill_id());
  user.buffs().SetTemporaryStat(entries);
  user.socket().SendPacket(net::packets::user::UserEffectLocalSkillPreLoopEnd(
      skill.skill_id(), window_ms));
  if (field::Field* field = user.field()) {
    field->user_pool().Broadcast(
        net::packets::user::UserEffectRemoteSkillPreLoopEnd(
            user.character_id(), skill.skill_id(), window_ms),
        &user);
  }
  util::LogInfo("[Skill] {} Darkness Ascending took a lethal hit of {}",
                user.character_id(), event.hit.damage);
}

LONEMS_SKILL_EVENT(SkillId::kNightWalker3DarknessAscending,
                   SkillEvent::kTemporaryStatEnded) {
  const SkillEventData::TemporaryStatEnded& ended = event.temporary_stat_ended;
  if (ended.reason != TemporaryStatEndReason::kExpired || level <= 0 ||
      std::ranges::none_of(
          ended.entries, [](const stat::TemporaryStatEntry& e) {
            return e.stat == CharacterTemporaryStat::kDarknessAscension;
          })) {
    return;
  }
  HealMaxHpPercent(user, skill.GetLevelData(level).x());
  user.skills().ClearSkillValues(skill.skill_id());
}

// TryDoingRecoveryByAscension 0x1497620 offers the first bat every n ms
LONEMS_SUMMONED_SKILL_HANDLER(SkillId::kNightWalkerShadowBat,
                              SkillId::kNightWalker3DarknessAscending) {
  const stat::TemporaryStatEntry* ascension =
      user.buffs().temporary_stats().Get(
          CharacterTemporaryStat::kDarknessAscension);
  if (ascension == nullptr || ascension->reason != skill.skill_id() ||
      level <= 0) {
    util::LogWarn("[Skill] {} ascension bat {} refused: no recovery runs",
                  user.character_id(), summoned.id());
    return false;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int64_t used = user.skills().skill_values().Get(
      skill.skill_id(), kAscensionBatsUsedValue);
  const int64_t last = user.skills().skill_values().Get(skill.skill_id(),
                                                        kAscensionLastBatValue);
  const int64_t now_ms = util::NowSteadyMillis();
  if (used >= data.y() ||
      (last != 0 &&
       now_ms - last < ascension->value - kNightWalkerIntervalSlackMs)) {
    util::LogWarn("[Skill] {} ascension bat {} refused: {} used, {} ms after",
                  user.character_id(), summoned.id(), used, now_ms - last);
    return false;
  }
  if (!user.summoned().RemoveSummonedById(
          summoned.id(), summoned::SummonedLeaveType::kNoAct)) {
    return false;
  }
  std::ignore = user.skills().SetSkillValue(skill.skill_id(),
                                            kAscensionBatsUsedValue, used + 1);
  std::ignore = user.skills().SetSkillValue(skill.skill_id(),
                                            kAscensionLastBatValue, now_ms);
  HealMaxHpPercent(user, data.w());
  return true;
}

}  // namespace lonems::game::skill
