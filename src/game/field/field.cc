#include "game/field/field.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <expected>
#include <format>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/level.h"
#include "game/combat/calc_damage/calc_damage_mob.h"
#include "game/combat/calc_damage/set_damaged.h"
#include "game/combat/combat.h"
#include "game/combat/damage_replay.h"
#include "game/combat/grenade.h"
#include "game/constants/boss/boss_constants.h"
#include "game/constants/companion/android_constants.h"
#include "game/constants/companion/companion_constants.h"
#include "game/constants/companion/familiar_constants.h"
#include "game/constants/field/field_drain_constants.h"
#include "game/constants/field/weather_constants.h"
#include "game/constants/instance/defense_constants.h"
#include "game/constants/instance/dojang_constants.h"
#include "game/constants/item/reward_constants.h"
#include "game/constants/item/soul_weapon_constants.h"
#include "game/constants/job/kanna_constants.h"
#include "game/constants/mob/elite_mob_constants.h"
#include "game/constants/mob/mob_constants.h"
#include "game/constants/mob/monster_book_constants.h"
#include "game/constants/skill/combat_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/constants/star_planet/star_planet_reward_constants.h"
#include "game/donor/donor.h"
#include "game/evolving/evolving_system.h"
#include "game/familiar/familiar.h"
#include "game/field/cook/cook.h"
#include "game/field/defense/defense_game.h"
#include "game/field/dojang/dojang.h"
#include "game/field/dojang/dojang_skill.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/field_config.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/field_pools.h"
#include "game/field/field_state.h"
#include "game/field/follow_character.h"
#include "game/field/fps_mode/fps_mode.h"
#include "game/field/mirror_dungeon/mirror_dungeon.h"
#include "game/field/mob_attack_guard.h"
#include "game/field/move_path.h"
#include "game/field/multi_stage/multi_stage.h"
#include "game/field/pool/drop_pool.h"
#include "game/field/pool/summoned_pool.h"
#include "game/field/quick_move/quick_move.h"
#include "game/field/side_scroll_fly_shooting/side_scroll_fly_shooting.h"
#include "game/field/star_planet/screen_board.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/exp_coupon.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/item_use.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/job/job_remote_view.h"
#include "game/mob/channel_stats.h"
#include "game/mob/elite_mob/elite_mob.h"
#include "game/mob/escort.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_geometry.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_teleport.h"
#include "game/mob/mob_zone_effects.h"
#include "game/mob/pierrot.h"
#include "game/mob/seperate_soul.h"
#include "game/monster_book/monster_book.h"
#include "game/npc/npc.h"
#include "game/pet/pet.h"
#include "game/quest/quest_demand.h"
#include "game/reward/reward.h"
#include "game/skill/cygnus/night_walker/night_walker.h"
#include "game/skill/heroes/aran/aran.h"
#include "game/skill/heroes/evan/evan.h"
#include "game/skill/heroes/phantom/steal.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"
#include "net/packets/android/android_packet.h"
#include "net/packets/dragon/dragon_packet.h"
#include "net/packets/familiar/familiar_packet.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/field/mob_pool_packet.h"
#include "net/packets/field/npc_pool_packet.h"
#include "net/packets/field/user_pool_packet.h"
#include "net/packets/fox_man/fox_man_packet.h"
#include "net/packets/pet/pet_packet.h"
#include "net/packets/skill_pet/skill_pet_packet.h"
#include "net/packets/stage/stage_packet.h"
#include "net/packets/user/follow_character_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/user/user_remote_packet.h"
#include "net/packets/wvs_context/inventory_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "script/script_engine.h"
#include "server/server_settings.h"
#include "user/anti_macro/user_anti_macro.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_android.h"
#include "user/companion/user_companion.h"
#include "user/companion/user_familiars.h"
#include "user/companion/user_pets.h"
#include "user/companion/user_summoned.h"
#include "user/field/user_rune_stone.h"
#include "user/inventory/user_evolving.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/inventory/user_item_use.h"
#include "user/inventory/user_monster_book.h"
#include "user/profession/user_profession.h"
#include "user/quest/user_quests.h"
#include "user/script/user_conversation.h"
#include "user/social/user_party.h"
#include "user/star_planet/user_star_planet.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_inner_ability.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/find.h"
#include "util/fixed_vector.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "world/channel.h"
#include "wz/familiar_info.h"
#include "wz/field_info.h"
#include "wz/field_skill_info.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/monster_defense_info.h"
#include "wz/skill_info.h"
#include "wz/string_info.h"

namespace lonems::game::field {

namespace {

constexpr std::chrono::seconds kHazardRefusalLogInterval{1};

mob::ChangeableMobModifiers FieldSpawnScaleModifiers(const MobPool& pool) {
  if (const mob::ChangeableMobScaler* scaler = pool.mob_scaler()) {
    return scaler->modifiers();
  }
  return mob::ChangeableMobModifiers{.lowest_row_level =
                                         constants::kMinChangeableMobLevel};
}

// Cash.img msg "%s's snow : %s" takes the speaker, then the message
std::string FormatCashWeatherText(const std::string_view message_template,
                                  const std::string_view speaker,
                                  const std::string_view message) {
  constexpr std::string_view kPlaceholder = "%s";
  const size_t first = message_template.find(kPlaceholder);
  if (first == std::string_view::npos) {
    return std::string(message_template.empty() ? message : message_template);
  }
  const std::string_view before = message_template.substr(0, first);
  const std::string_view rest =
      message_template.substr(first + kPlaceholder.size());
  const size_t second = rest.find(kPlaceholder);
  if (second == std::string_view::npos) {
    return std::format("{}{}{}", before, message, rest);
  }
  return std::format("{}{}{}{}{}", before, speaker, rest.substr(0, second),
                     message, rest.substr(second + kPlaceholder.size()));
}

// CMob::OnMove 0xAE8840 flags. Their mapping from CP 641 is not traced yet
constexpr uint8_t kMobMoveRelayFlags = 0;
// CMob::OnMove 0xAE8840 last u8. Its meaning is not traced yet
constexpr bool kMobMoveRelayUnknownAfterPath = false;
// A CP 642 priority this far below the server's own is logged as a false claim
constexpr int32_t kMobControlPrioritySlack = 30;
constexpr int32_t kLiveMobHpTagMinimum = 1;

int32_t LiveMobHpTagMinimum(const int32_t template_id) {
  const auto* const rule = std::ranges::find_if(
      constants::kMobHpTagRules, [&](const constants::MobHpTagRule& entry) {
        return template_id >= entry.first_template &&
               template_id <= entry.last_template;
      });
  if (rule == constants::kMobHpTagRules.end()) {
    return kLiveMobHpTagMinimum;
  }
  return static_cast<int32_t>(rule->minimum);
}

net::OutPacket MakeLiveMobHpTagPacket(const mob::Mob& mob) {
  return net::packets::field::FieldEffectMobHpTag(
      net::packets::mob_pool::MobHpTagOf(
          mob,
          std::max(mob.client_hp(), LiveMobHpTagMinimum(mob.template_id()))));
}

bool IsHeldByReviveWait(const mob::MobDamageSource source) {
  switch (source) {
    case mob::MobDamageSource::kAttack:
    case mob::MobDamageSource::kSummonAttack:
    case mob::MobDamageSource::kFamiliarAttack:
    case mob::MobDamageSource::kInstantKill:
    case mob::MobDamageSource::kBurn:
    case mob::MobDamageSource::kMob:
      return true;
    case mob::MobDamageSource::kBehavior:
    case mob::MobDamageSource::kEncounter:
    case mob::MobDamageSource::kLinkHp:
    case mob::MobDamageSource::kExpired:
      return false;
  }
  return false;
}

DropOwnType RewardOwnType(const wz::MobTemplate& mob, const uint32_t owner) {
  if (mob.explosive_reward() != 0) {
    return DropOwnType::kExplosive;
  }
  if (mob.public_reward() != 0 || owner == 0) {
    return DropOwnType::kFreeForAll;
  }
  return DropOwnType::kUser;
}

user::FieldPosition PositionOf(const wz::Portal& portal) {
  return user::FieldPosition{.x = static_cast<int16_t>(portal.x),
                             .y = static_cast<int16_t>(portal.y),
                             .foothold = 0,
                             .move_action = 0};
}

// CPortalList::FindPortal (KMST 0xE52ED0) takes y within 50 of the portal
constexpr int32_t kPortalRangeY = 50;
// The widest x range HandleUpKeyDown 0x14DA37A passes to FindPortal
constexpr int32_t kPortalRangeX = 200;
// CUserLocal::CheckPortal_Collision 0x14D9D40: a portal tm of this leads
// nowhere
constexpr int32_t kNoTargetField = 999999999;

// The server position trails the client by the moves it has not sent yet
constexpr int32_t kUnsentMoveSlackX = 100;
// A fall into a portal arrived with the server position up to 284 px above
constexpr int32_t kUnsentFallSlackY = 400;

constexpr int32_t kTryRegisterTeleportFootholdProbeRise = 10;
constexpr int32_t kTryRegisterTeleportStoredRise = 10;
constexpr int32_t kGetLadderOrRopeHalfWidth = 20;
constexpr int32_t kRopeTeleportMinDropToFloor = 50;

bool LadderOrRopeCoversPoint(const wz::FieldTemplate& field_template,
                             const int32_t x, const int32_t y) {
  return std::ranges::any_of(
      field_template.ladder_ropes(), [x, y](const wz::LadderOrRope& line) {
        return std::abs(line.x - x) <= kGetLadderOrRopeHalfWidth &&
               std::min(line.y1, line.y2) <= y &&
               y <= std::max(line.y1, line.y2);
      });
}

bool IsNearPortal(const int32_t x, const int32_t y, const wz::Portal& portal) {
  return std::abs(x - portal.x) <= kPortalRangeX &&
         std::abs(y - portal.y) <= kPortalRangeY;
}

// CUserLocal::HandleUpKeyDown 0x14DA2A0 tests tm against CField+5976 (link)
bool PortalLeadsIntoField(const wz::Portal& portal,
                          const wz::FieldTemplate& field) {
  const int32_t own_id = field.link() != 0 ? field.link() : field.field_id();
  return portal.target_field == own_id;
}

// Its tm names no field the client has and its tn names a portal of this one
bool IsInFieldLinkPortal(const wz::Portal& portal,
                         const wz::FieldTemplate& field) {
  return portal.target_field != kNoTargetField &&
         wz::FieldInfo::Get().GetField(portal.target_field) == nullptr &&
         field.GetPortalByName(portal.target_name) != nullptr;
}

bool IsServerPositionNearPortal(const user::FieldPosition& known,
                                const wz::Portal& portal) {
  return std::abs(known.x - portal.x) <= kPortalRangeX + kUnsentMoveSlackX &&
         known.y >= portal.y - kPortalRangeY - kUnsentFallSlackY &&
         known.y <= portal.y + kPortalRangeY;
}

// CUserRemote::OnHit 0x1578FA0 reads a skill id after this damage, a miss
constexpr int32_t kMissDamage = -1;

// The behavior name logs and !mobai show for a mob with none
constexpr std::string_view kWzBehaviorName = "WZ";

// The BanMap n mob skill 129 sets, read by no client code
constexpr int32_t kBanMapIconValue = 1;
// UpdateAboutBodyAttack 0x151EBA0 sends CP 127 for template +732 banType 1
constexpr int32_t kBanTypeBodyContact = 1;
// How far from a ban mob a CP 127 sender may stand, the move lag included
constexpr int32_t kBanContactRangeX = 300;
constexpr int32_t kBanContactRangeY = 200;
constexpr std::chrono::seconds kBanMapHookInterval{1};
constexpr int32_t kFirstMobSkillLevel = 1;
constexpr uint32_t kForcedDeathOnekillMob = 0;
constexpr size_t kMaxOnekillDeathsPerTick = 32;
constexpr size_t kMaxVenomSnakeCarriersPerTick = 16;
constexpr size_t kMaxVenomSnakeVictims = 32;
constexpr size_t kMaxScreenDamageVictims = 32;
constexpr uint8_t kUserMoveActionFacingLeftBit = 1;
constexpr std::chrono::seconds kMinVenomSnakeTickInterval{1};
constexpr size_t kMaxUserBombBearersPerTick = 16;
constexpr int32_t kFieldCygnusTemplateId = 8850011;
constexpr int32_t kFieldCygnusAreaReportAttack = 2;
constexpr std::array kMobAreaReportAttackTypes{3, 4, 8};
constexpr int32_t kMinMobAreaReportsPerAttack = 1;
constexpr int32_t kMinMobAttackAreaCount = 1;
constexpr int32_t kFireBombReachX = (2 * constants::kUserBodyHalfWidth) +
                                    constants::kFireBombBodyInflate +
                                    constants::kPartySkillRangeSlackX;
constexpr int32_t kFireBombReachY = constants::kUserBodyHeight +
                                    constants::kFireBombBodyInflate +
                                    constants::kPartySkillRangeSlackY;
constexpr std::chrono::milliseconds kMaxMobSkillCommandGap{60000};
constexpr int16_t kAirborneSummonFoothold = 0;
constexpr std::string_view kSelfDestructionBlastBehavior = "selfDestruction";
constexpr int32_t kMpLeftByDeadlyHit = 1;

[[nodiscard]] std::chrono::milliseconds ReportedMobAttackWindow(
    const wz::MobAttackInfo& attack) {
  return std::chrono::milliseconds(std::max(attack.attack_after, 0)) +
         std::chrono::milliseconds(std::max(attack.rand_delay_attack, 0)) +
         constants::kAreaAttackSlack;
}

[[nodiscard]] bool IsReportedMobAttackShowing(
    const mob::Mob& mob, const int32_t attack_index,
    const wz::MobAttackInfo& attack, const FieldClock::time_point now) {
  const mob::MobAttackWindow& shown = mob.reported_attack();
  if (shown.attack_index != attack_index) {
    return false;
  }
  return now < shown.opened_at + mob::MobAttackShowLength(attack) +
                   constants::kMobChainStepHitSlack;
}

[[nodiscard]] bool SendsMobAreaAttackReport(const wz::MobTemplate& mob_template,
                                            const int32_t attack_index,
                                            const wz::MobAttackInfo& attack) {
  if (!std::ranges::contains(kMobAreaReportAttackTypes, attack.type)) {
    return false;
  }
  return attack.disease > 0 ||
         (mob_template.template_id() == kFieldCygnusTemplateId &&
          attack_index == kFieldCygnusAreaReportAttack);
}

[[nodiscard]] bool IsEffectMobAppear(const mob::MobAppearType appear) {
  return std::to_underlying(appear) >= 0;
}

[[nodiscard]] bool AcceptsReportedMobAttack(mob::Mob& mob,
                                            const int32_t attack_index,
                                            const FieldClock::time_point now) {
  mob.NoteReportedAttack(attack_index, now);
  mob.mutable_casting_bar().ForgetFollowUpAttack(attack_index);
  const std::span<const wz::MobAttackInfo> attacks =
      mob.mob_template().attacks();
  if (attack_index < 0 || !std::cmp_less(attack_index, attacks.size())) {
    return true;
  }
  const wz::MobAttackInfo& attack = attacks[static_cast<size_t>(attack_index)];
  if (attack.only_fsm == 0 || mob.TakeForcedAttack(attack_index, now)) {
    return true;
  }
  mob.MarkRefusedAttack(attack_index, now + ReportedMobAttackWindow(attack));
  return false;
}

[[nodiscard]] int32_t ReflectSummonXIntoFloor(const int32_t x,
                                              const FootholdExtent& extent) {
  int64_t reflected = x;
  if (x > extent.right) {
    reflected = (2 * int64_t{extent.right}) - x;
  } else if (x < extent.left) {
    reflected = (2 * int64_t{extent.left}) - x;
  }
  return static_cast<int32_t>(std::clamp<int64_t>(
      reflected, int64_t{extent.left}, int64_t{extent.right}));
}

[[nodiscard]] constexpr bool IsSelfDestructionBlastHit(
    const mob::MobDamageSource source) {
  return mob::IsPlayerMobDamageSource(source) &&
         source != mob::MobDamageSource::kBurn;
}

void QueueSelfDestructionBlast(mob::MobActionQueue& queue,
                               const ObjectId mob_id) {
  const mob::MobAction blast{
      .source = mob_id,
      .behavior = kSelfDestructionBlastBehavior,
      .body = mob::RemoveMobsAction{.target = mob_id,
                                    .leave = mob::MobLeaveType::kSelfDestruct}};
  if (!queue.Push(blast)) {
    queue.NoteRefused(blast.behavior);
  }
}

void DrainMpAfterDeadlyHit(user::User& user, const int32_t hp_before_hit) {
  const character::CharacterStat& stat = user.character_data().character_stat();
  if (user.dead() || stat.hp >= hp_before_hit ||
      character::IsNoManaJob(stat.job) || stat.mp <= kMpLeftByDeadlyHit) {
    return;
  }
  user.stat().IncMp(kMpLeftByDeadlyHit - stat.mp);
}

[[nodiscard]] std::optional<mob::MobSpawn> PlaceSummonOnFloorUnder(
    const FootholdIndex& footholds, const int32_t x, const int32_t y) {
  if (!std::in_range<int16_t>(x) || !std::in_range<int16_t>(y)) {
    return std::nullopt;
  }
  const std::optional<FootholdPoint> floor =
      footholds.GetFootholdUnderneath(x, y);
  if (!floor) {
    return std::nullopt;
  }
  return mob::MobSpawn{.x = static_cast<int16_t>(x),
                       .y = static_cast<int16_t>(floor->y),
                       .foothold = static_cast<int16_t>(floor->foothold),
                       .flip = false};
}

[[nodiscard]] std::optional<mob::MobSpawn> PlaceMobSkillSummon(
    const FootholdIndex& footholds, const wz::MobTemplate& summon_template,
    const mob::MobSkillPlanSummon& summon) {
  if (summon.fixed_position) {
    if (!std::in_range<int16_t>(summon.x) ||
        !std::in_range<int16_t>(summon.y)) {
      return std::nullopt;
    }
    if (summon_template.move_ability() != wz::MobMoveAbility::kFly) {
      if (std::optional<mob::MobSpawn> floor =
              PlaceSummonOnFloorUnder(footholds, summon.x, summon.y)) {
        return floor;
      }
    }
    return mob::MobSpawn{.x = static_cast<int16_t>(summon.x),
                         .y = static_cast<int16_t>(summon.y),
                         .foothold = kAirborneSummonFoothold,
                         .flip = false};
  }
  const std::optional<FootholdExtent>& extent = footholds.extent();
  const bool rect_picked_height = summon.y != summon.fallback_y;
  if (summon_template.move_ability() == wz::MobMoveAbility::kFly &&
      rect_picked_height) {
    const int32_t x =
        extent ? ReflectSummonXIntoFloor(summon.x, *extent) : summon.x;
    if (!std::in_range<int16_t>(x) || !std::in_range<int16_t>(summon.y)) {
      return std::nullopt;
    }
    return mob::MobSpawn{.x = static_cast<int16_t>(x),
                         .y = static_cast<int16_t>(summon.y),
                         .foothold = kAirborneSummonFoothold,
                         .flip = false};
  }
  if (std::optional<mob::MobSpawn> placed =
          PlaceSummonOnFloorUnder(footholds, summon.x, summon.y)) {
    return placed;
  }
  const int32_t reflected_x =
      extent ? ReflectSummonXIntoFloor(summon.x, *extent) : summon.x;
  for (const int32_t candidate : {summon.x, summon.fallback_x, reflected_x}) {
    if (std::optional<mob::MobSpawn> placed =
            PlaceSummonOnFloorUnder(footholds, candidate, summon.fallback_y)) {
      return placed;
    }
  }
  return std::nullopt;
}

[[nodiscard]] bool MobAreaReportInReach(const mob::Mob& mob,
                                        const wz::MobAttackInfo& attack,
                                        const FootholdExtent& extent,
                                        const MobAreaAttackReport& report) {
  const int64_t slot_width =
      int64_t{attack.range.right} - int64_t{attack.range.left};
  if (slot_width <= 0) {
    return false;
  }
  const int64_t area_count =
      std::max(attack.range.area_count, kMinMobAttackAreaCount);
  const int64_t reach =
      (slot_width * (std::abs(int64_t{attack.range.start}) + area_count)) +
      constants::kAreaAttackSlackPx;
  const int64_t x = report.x;
  const int64_t y = report.y;
  const int64_t floor_offset = attack.range.bottom;
  return std::abs(x - int64_t{mob.x()}) <= reach &&
         x >= int64_t{extent.left} - constants::kAreaAttackSlackPx &&
         x <= int64_t{extent.right} + constants::kAreaAttackSlackPx &&
         y >= int64_t{extent.top} + floor_offset -
                  constants::kAreaAttackSlackPx &&
         y <= int64_t{extent.bottom} + floor_offset +
                  constants::kAreaAttackSlackPx;
}

[[nodiscard]] bool FieldUserIsLapidified(const user::User& user) {
  return user.buffs().lapidification().has_value() ||
         user.buffs().temporary_stats().IsSet(
             stat::CharacterTemporaryStat::kLapidification);
}

[[nodiscard]] bool FieldUserFacesLeft(const user::User& user) {
  return (user.position().move_action & kUserMoveActionFacingLeftBit) != 0;
}

int32_t FirstStartPoint(const wz::FieldTemplate& field) {
  for (const wz::Portal& portal : field.portals()) {
    if (portal.type == wz::kStartPointPortalType) {
      return portal.sn;
    }
  }
  return 0;
}

// GetAbnormalityStateResistantTotal 0xD0B070: 3110012 x per stack, jobs 310-312
int32_t GetConcentrationAsrR(const user::User& user) {
  const int32_t stacks = user.buffs().temporary_stats().GetValue(
      stat::CharacterTemporaryStat::kBowMasterConcentration);
  if (stacks <= 0 || !job::IsJobLine(user.character_data().character_stat().job,
                                     job::Job::kHunter)) {
    return 0;
  }
  const stat::LearnedSkill focused = user.skills().GetLearnedSkill(
      skill::SkillIdValue(skill::SkillId::kRangerFocusedFury));
  if (!focused.learned()) {
    return 0;
  }
  return std::clamp(focused.data().x() * stacks, 0, util::kPercent32);
}

int32_t GetRemoteHitStanceSkill(const user::User& user) {
  return combat::GetStanceSkillId(user.character_data().character_stat().job,
                                  user.buffs().temporary_stats().GetReason(
                                      stat::CharacterTemporaryStat::kStance));
}

// CMob::IsAbleTargetEscortMob 0xAAB180 escort test of CMobTemplate +772
constexpr int32_t kEscortMobFlag = 1;
// CMob::Update 0xAEE9E0 CP 645 sends a body touch, which has no attack index
constexpr int8_t kMobBodyTouchAttack = -1;

[[nodiscard]] bool IsEscortMobTemplate(const wz::MobTemplate& mob) {
  return mob.escort() == kEscortMobFlag;
}

// CMob::CheckDamagedByMob 0xAAE9B0
[[nodiscard]] bool IsDamagedByMobTemplate(const wz::MobTemplate& target,
                                          const int32_t attacker_template_id) {
  if (target.damaged_by_mob() == 0) {
    return false;
  }
  const std::span<const int32_t> selected = target.damaged_by_selected_mobs();
  return selected.empty() ||
         std::ranges::contains(selected, attacker_template_id);
}

// CMob::SetDamagedByMob 0xAE1410 teams: a hit lands across them
[[nodiscard]] bool AreHostileMobTemplates(const wz::MobTemplate& attacker,
                                          const wz::MobTemplate& target) {
  return (attacker.ally_mob() != 0) != (target.ally_mob() != 0) ||
         IsEscortMobTemplate(attacker) != IsEscortMobTemplate(target);
}

[[nodiscard]] bool IsMagicMobAttack(const wz::MobTemplate& mob,
                                    const int8_t attack) {
  const std::span<const wz::MobAttackInfo> attacks = mob.attacks();
  return attack >= 0 && static_cast<size_t>(attack) < attacks.size() &&
         attacks[static_cast<size_t>(attack)].magic != 0;
}

// CalcDamage::PDamageForMvM 0xD064E0 / MDamageForMvM 0xD06530
[[nodiscard]] int32_t RollMobDamageForMvM(const wz::MobTemplate& attacker,
                                          const wz::MobTemplate& target,
                                          const bool magic,
                                          const uint32_t random) {
  const int32_t attack = magic ? attacker.ma_damage() : attacker.pa_damage();
  const int32_t rate = magic ? target.md_rate() : target.pd_rate();
  const auto base = static_cast<int64_t>(
      combat::GetMobBaseDamageRange(std::max(attack, 0), random));
  const auto damage =
      static_cast<int64_t>(static_cast<double>(base) *
                           ((util::kPercentDouble - static_cast<double>(rate)) /
                            util::kPercentDouble));
  return std::max(util::ClampToInt32(damage), 1);
}

// The most PDamageForMvM / MDamageForMvM can roll: the base range's top
[[nodiscard]] int32_t MaxMobDamageForMvM(const wz::MobTemplate& attacker,
                                         const wz::MobTemplate& target,
                                         const bool magic) {
  const int32_t attack = magic ? attacker.ma_damage() : attacker.pa_damage();
  const int32_t rate = magic ? target.md_rate() : target.pd_rate();
  const auto damage =
      static_cast<int64_t>(static_cast<double>(std::max(attack, 0)) *
                           ((util::kPercentDouble - static_cast<double>(rate)) /
                            util::kPercentDouble));
  return std::max(util::ClampToInt32(damage), 1);
}

[[nodiscard]] uint32_t NextMobHitRandom(util::Rng* const rng) {
  return rng == nullptr ? 0 : static_cast<uint32_t>(rng->Next());
}

constexpr int32_t kMobSpeakProbPercent = 100;

struct MobSpeakPick {
  uint32_t speak_index = 0;
  uint32_t string_index = 0;
};

[[nodiscard]] std::optional<MobSpeakPick> PickMobSpeak(
    const wz::MobTemplate& mob_template, const int32_t action,
    util::Rng* const rng) {
  const std::span<const wz::MobSpeak> speaks = mob_template.speaks();
  if (speaks.empty() || rng == nullptr) {
    return std::nullopt;
  }
  const auto found = std::ranges::find(speaks, action, &wz::MobSpeak::action);
  if (found == speaks.end() || found->string_count <= 0 || found->prob <= 0 ||
      rng->NextInt(1, kMobSpeakProbPercent) > found->prob) {
    return std::nullopt;
  }
  return MobSpeakPick{
      .speak_index = static_cast<uint32_t>(found - speaks.begin()),
      .string_index =
          static_cast<uint32_t>(rng->NextInt(0, found->string_count - 1))};
}

[[nodiscard]] bool MobsWithin(const mob::Mob& first, const mob::Mob& second,
                              const int32_t range_x, const int32_t range_y) {
  return std::abs(first.x() - second.x()) <= range_x &&
         std::abs(first.y() - second.y()) <= range_y;
}

constexpr int32_t kMobAreaTickPositionSlack = constants::kPartySkillRangeSlackX;
constexpr std::chrono::milliseconds kMobAreaTickMinInterval =
    constants::kAreaTick - constants::kAreaDotSlack;
constexpr uint32_t kMobAreaTickSkillShift = 8;
constexpr uint32_t kMobAreaTickLevelMask = 0xFF;
constexpr int64_t kMobAreaFixDamRScale = 100;
constexpr uint8_t kMobTeleportFacingLeftAction = 1;
constexpr uint8_t kMobTeleportFacingRightAction = 0;
constexpr size_t kMaxCancelledDiseaseReasons = 8;
constexpr size_t kMaxWarnedMissingPortals = 64;

bool ShowsMobHpIndicatorToField(const wz::MobTemplate& mob_template) {
  return !mob_template.change_images().empty() ||
         mob_template.hp_gauge_hide() != 0;
}

constexpr std::string_view kAffectedOtherSkillNode = "affectedOtherSkill";
constexpr std::string_view kAffectedOtherSkillIdKey = "affectedOtherSkillID";
constexpr std::string_view kAffectedOtherSkillLevelKey =
    "affectedOtherSkillLev";

[[nodiscard]] int32_t NormalizeLaserAngle(const int32_t angle) {
  const int32_t turned = angle % constants::kMobLaserFullTurnDegrees;
  return turned < 0 ? turned + constants::kMobLaserFullTurnDegrees : turned;
}

void NoteUnknownMobSkill229Skipped() {
  static std::atomic<bool> logged{false};
  if (logged.exchange(true, std::memory_order_relaxed)) {
    return;
  }
  util::LogInfo(
      "[Field] mob skill 229 named by an affectedOtherSkill list is skipped: "
      "its user stat is unknown");
}

[[nodiscard]] bool IsMobAreaTickSource(const uint8_t source) {
  return source ==
         std::to_underlying(combat::ClientTickSource::kMobAffectedArea);
}

[[nodiscard]] int32_t MobAreaTickSkill(const combat::HitRequest& hit) {
  return static_cast<int32_t>(hit.tick_value >> kMobAreaTickSkillShift);
}

[[nodiscard]] int32_t MobAreaTickLevel(const combat::HitRequest& hit) {
  return static_cast<int32_t>(hit.tick_value & kMobAreaTickLevelMask);
}

[[nodiscard]] bool IsFixDamRMobArea(const wz::MobSkillLevelData& data) {
  return data.fix_dam_r > 0 && data.property["footholdRect"].valid();
}

[[nodiscard]] int64_t MobAreaTickBound(const wz::MobSkillLevelData& data,
                                       const int32_t max_hp) {
  if (IsFixDamRMobArea(data)) {
    return int64_t{data.fix_dam_r} * max_hp / kMobAreaFixDamRScale;
  }
  return data.x;
}

[[nodiscard]] bool MobAreaFacesLeft(const wz::MobTemplate& mob_template,
                                    const bool cast_left) {
  if (mob_template.forced_flip() != 0) {
    return false;
  }
  if (mob_template.no_flip() != 0) {
    return true;
  }
  return cast_left;
}

constexpr uint32_t kEveryFieldUser = 0;

bool HasCloneSkillEffect(const wz::SkillEntry& entry) {
  using enum skill::SkillId;
  // CUser::OnEffect 0x14659E0 redirects these effects away from the summon
  constexpr std::array kOwnerEffects{kMechanicRocketBoosterLanding,
                                     kMechanicRocketBooster,
                                     kWildHunter3FelineBerserk,
                                     kFlameWizardFirewalk1027,
                                     kFlameWizardFirewalk1028,
                                     kKanna2BurningShikigamiHaunting,
                                     kKanna3FrozenShikigamiHaunting,
                                     kKanna4MightyShikigamiHaunting,
                                     kCommon2MightyShikigamiHaunting,
                                     kZero2ThrowingWeapon,
                                     kZero2AdvancedThrowingWeapon,
                                     kGuildRiseMinions,
                                     kGuildMorePartyPlay,
                                     kGuildISummonThee,
                                     kGuildGuildMeetUp,
                                     kDSlayer4LeechAura};
  // CUser::OnEffect 0x14659E0 remaps this skill to Tank Mech
  constexpr int32_t kTankMechSource = 35110003;
  // CUser::OnEffect 0x14659E0 reads a result byte for this event skill
  constexpr int32_t kEventSkillWithResult = 80001132;
  const int32_t id = entry.skill_id();
  const auto novice =
      static_cast<skill::SkillId>(skill::GetNoviceSkillFromRace(id));
  return entry.has_effect() && id != kTankMechSource &&
         id != kEventSkillWithResult && novice != kUnknownNoviceSkill1113 &&
         novice != kUnknownNoviceSkill1114 &&
         !std::ranges::contains(kOwnerEffects,
                                static_cast<skill::SkillId>(id)) &&
         combat::GetSkillEffectLayout(id) ==
             combat::SkillEffectLayout::kSkillUse;
}

void ShowCloneSkillUse(const Field& field, user::User& owner,
                       const combat::AttackRequest& attack, const bool relayed,
                       const FieldClock::time_point now) {
  const auto* skill = wz::SkillInfo::Get().GetSkill(attack.skill_id);
  if (skill == nullptr || attack.skill_level == 0 ||
      !HasCloneSkillEffect(*skill)) {
    return;
  }
  const auto* actor = field.summoned_pool().Find(owner.donor().clone_id);
  if (actor == nullptr) {
    return;
  }
  const auto packet = [&](const std::optional<uint32_t> remote) {
    return net::packets::user::UserEffectSkillUseBySummoned(
        remote, actor->skill_id(), attack.skill_id,
        owner.character_data().character_stat().level, attack.skill_level);
  };
  owner.socket().SendPacket(packet(std::nullopt));
  if (relayed && field.user_pool().users().size() > 1 &&
      owner.combat().TakeRemoteRelay(now, false)) {
    field.user_pool().BroadcastCoalesced(packet(owner.character_id()), &owner);
  }
}

bool CancelMobDiseaseOfUser(user::User& user, const mob::MobSkillId skill) {
  std::array<int32_t, kMaxCancelledDiseaseReasons> reasons{};
  size_t reason_count = 0;
  for (const stat::TemporaryStatEntry& entry :
       user.buffs().temporary_stats().entries()) {
    if (reason_count == reasons.size()) {
      break;
    }
    const std::span<const int32_t> seen =
        std::span(reasons).first(reason_count);
    if (mob::IsMobSkillReason(entry.reason, skill) &&
        !std::ranges::contains(seen, entry.reason)) {
      reasons[reason_count++] = entry.reason;
    }
  }
  for (const int32_t reason : std::span(reasons).first(reason_count)) {
    user.buffs().ResetTemporaryStat(reason);
  }
  return reason_count > 0;
}

}  // namespace

// A field's entry points nest on its own queue. Only the outermost drains
class Field::MobActionScope {
 public:
  MobActionScope(Field& field, const FieldClock::time_point now)
      : field_(field), now_(now), exceptions_(std::uncaught_exceptions()) {
    field_.pools_->mob_actions.Enter();
  }
  ~MobActionScope() {
    mob::MobActionQueue& queue = field_.pools_->mob_actions;
    const bool outermost = queue.depth() == 1;
    try {
      if (outermost && std::uncaught_exceptions() == exceptions_) {
        field_.DrainMobActions(now_);
      } else if (outermost && !queue.empty()) {
        util::LogWarn("[MobAI] Field {}: {} actions dropped by an exception",
                      field_.field_id(), queue.Clear());
      }
    } catch (const std::exception& exception) {
      util::LogError("[MobAI] Field {}: the action drain failed: {}",
                     field_.field_id(), exception.what());
      static_cast<void>(queue.Clear());
    }
    queue.Leave();
  }
  MobActionScope(const MobActionScope&) = delete;
  MobActionScope& operator=(const MobActionScope&) = delete;
  MobActionScope(MobActionScope&&) = delete;
  MobActionScope& operator=(MobActionScope&&) = delete;

 private:
  Field& field_;
  FieldClock::time_point now_;
  int exceptions_;
};

void FieldCustom::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(party_bonus_exp_rate));
  packet.EncodeStr(bgm);
  packet.Encode4(static_cast<uint32_t>(bg_field_id));
}

Field::Field(const wz::FieldTemplate& field_template,
             const FieldChannel& channel, FieldInstance* instance,
             const FieldClock::time_point now)
    : field_template_(&field_template),
      foothold_index_(field_template),
      field_id_(field_template.field_id()),
      channel_(&channel),
      instance_(instance),
      instance_id_(instance != nullptr ? instance->id() : kSharedInstance),
      user_pool_(channel.broadcast_queue),
      pools_(std::make_unique<Pools>(*this)),
      mob_pool_(&pools_->mob_pool),
      empty_since_(now) {
  const FieldData* data = field_data();
  pools_->npc_pool.Spawn(field_template, data);
  const std::span<const wz::FieldLife> extra_mobs =
      data != nullptr ? std::span<const wz::FieldLife>(data->mobs)
                      : std::span<const wz::FieldLife>{};
  pools_->mob_pool.BuildGens(field_template, channel.channel_id, extra_mobs);
  if (instance == nullptr) {
    const server::ServerSettings& settings = server::GetServerSettings();
    pools_->mob_pool.ApplyServerRates(settings.mob_capacity_rate,
                                      settings.mob_spawn_rate);
  }
  pools_->reactor_pool.Spawn(field_template);
  pools_->rune_stone_pool.Init(field_template, pools_->mob_pool,
                               instance != nullptr);
  InitEliteState();
  if (instance != nullptr &&
      field_template.field_type() == constants::kDefenseFieldType) {
    if (const wz::MonsterDefense* schedule =
            wz::MonsterDefenseInfo::Get().Find(field_id())) {
      defense_ = std::make_unique<DefenseGame>(*this, *schedule);
    }
  }
  if (IsFpsModeField(field_template.field_type())) {
    fps_mode_ = std::make_unique<FpsModeState>();
  }
  if (field_template.field_type() == kSideScrollFlyShootingFieldType) {
    side_scroll_fly_shooting_ = std::make_unique<SideScrollFlyShooting>();
  }
  if (instance != nullptr && field_template.field_type() == kCookFieldType) {
    cook_ = std::make_unique<CookState>();
  }
  if (instance != nullptr &&
      field_template.field_type() == kMultiStageFieldType) {
    multi_stage_ = std::make_unique<MultiStageState>();
  }
  pools_->tagged_object_pool.Init(field_template);
  if (npc::Npc* screen =
          pools_->npc_pool.FindByTemplate(constants::kStarPlanetScreenNpc);
      screen != nullptr) {
    screen_board_ = std::make_unique<star_planet::ScreenBoard>();
    screen->set_screen_board(screen_board_.get());
  }
}

Field::~Field() = default;

void Field::RefreshMobDeadline(const ObjectId mob_id) {
  pools_->mob_pool.RefreshDeadline(mob_id);
}

bool Field::has_entrusted_shops() const {
  return pools_->mini_room_pool.has_entrusted_shops();
}

bool Field::has_town_portals() const {
  return !pools_->town_portal_pool.empty();
}

const mob::FieldEliteState& Field::elite_state() const {
  return pools_->elite_state;
}

void Field::SetEliteKills(const int32_t kills) {
  pools_->elite_state.set_kills(kills);
}

const DropPool& Field::drop_pool() const { return pools_->drop_pool; }

const NpcPool& Field::npc_pool() const { return pools_->npc_pool; }

NpcPool& Field::npc_pool() { return pools_->npc_pool; }

const ReactorPool& Field::reactor_pool() const { return pools_->reactor_pool; }

ReactorPool& Field::reactor_pool() { return pools_->reactor_pool; }

uint32_t Field::NextDebuffObjKey() { return pools_->debuff_obj_pool.NextKey(); }

const FallingCatcherPool& Field::falling_catcher_pool() const {
  return pools_->falling_catcher_pool;
}

const ObtacleAtomPool& Field::obtacle_atom_pool() const {
  return pools_->obtacle_atom_pool;
}

const DebuffObjPool& Field::debuff_obj_pool() const {
  return pools_->debuff_obj_pool;
}

const SummonedPool& Field::summoned_pool() const {
  return pools_->summoned_pool;
}

SummonedPool& Field::summoned_pool() { return pools_->summoned_pool; }

const FieldAttackObjPool& Field::field_attack_obj_pool() const {
  return pools_->field_attack_obj_pool;
}

FieldAttackObjPool& Field::field_attack_obj_pool() {
  return pools_->field_attack_obj_pool;
}

const AffectedAreaPool& Field::affected_area_pool() const {
  return pools_->affected_area_pool;
}

AffectedAreaPool& Field::affected_area_pool() {
  return pools_->affected_area_pool;
}

const OpenGatePool& Field::open_gate_pool() const {
  return pools_->open_gate_pool;
}

OpenGatePool& Field::open_gate_pool() { return pools_->open_gate_pool; }

const TownPortalPool& Field::town_portal_pool() const {
  return pools_->town_portal_pool;
}

TownPortalPool& Field::town_portal_pool() { return pools_->town_portal_pool; }

const RuneStonePool& Field::rune_stone_pool() const {
  return pools_->rune_stone_pool;
}

RuneStonePool& Field::rune_stone_pool() { return pools_->rune_stone_pool; }

mini_room::MiniRoomPool& Field::mini_room_pool() {
  return pools_->mini_room_pool;
}

const mini_room::MiniRoomPool& Field::mini_room_pool() const {
  return pools_->mini_room_pool;
}

DecomposerPool& Field::decomposer_pool() { return pools_->decomposer_pool; }

const DecomposerPool& Field::decomposer_pool() const {
  return pools_->decomposer_pool;
}

EmployeePool& Field::employee_pool() { return pools_->employee_pool; }

const EmployeePool& Field::employee_pool() const {
  return pools_->employee_pool;
}

const TaggedObjectPool& Field::tagged_object_pool() const {
  return pools_->tagged_object_pool;
}

void Field::OnReactorRectInMob(const user::User& user,
                               const ObjectId reactor_id, const ObjectId mob_id,
                               const FieldClock::time_point now) {
  Encounter* encounter = running_encounter();
  if (defense_ == nullptr && encounter == nullptr) {
    return;
  }
  const MobActionScope scope(*this, now);
  if (defense_ != nullptr) {
    defense_->OnReactorRectInMob(user, reactor_id, mob_id, now);
  } else if (instance_->IsMember(user.character_id())) {
    EncounterContext context(*instance_, now);
    encounter->OnReactorRectInMob(context, {.field_id = field_id(),
                                            .character_id = user.character_id(),
                                            .reactor_id = reactor_id,
                                            .mob_id = mob_id});
  }
}

void Field::OnCatchDebuffCollision(user::User& user, const uint32_t key,
                                   const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  if (!ApplyFallingCatcherHit(user, key, now)) {
    return;
  }
  Encounter* encounter = running_encounter();
  if (encounter == nullptr || !instance_->IsMember(user.character_id())) {
    return;
  }
  EncounterContext context(*instance_, now);
  encounter->OnCatchDebuffCollision(context, user.character_id(), field_id(),
                                    key);
}

bool Field::OnUserDazzleHit(const user::User& user, const int32_t template_id,
                            const FieldClock::time_point now) {
  Encounter* encounter = running_encounter();
  if (encounter == nullptr || user.field() != this ||
      !instance_->IsMember(user.character_id())) {
    return false;
  }
  const MobActionScope scope(*this, now);
  EncounterContext context(*instance_, now);
  encounter->OnUserDazzleHit(context, user.character_id(), field_id(),
                             template_id);
  return true;
}

bool Field::OnMobAreaAttackDisease(const user::User& controller,
                                   const ObjectId mob_id, const int32_t slot,
                                   const int32_t x, const int32_t y,
                                   const int32_t delay_ms) const {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->geometry() == nullptr) {
    return false;
  }
  if (mob->dead() || mob->controller() != controller.character_id() ||
      mob->IsAttackBlocked(slot) ||
      !IsMobAreaWarning(*this, *mob, slot, x, y, delay_ms)) {
    util::LogDebug(
        "[Field {}] area warning of mob {} slot {} at ({}, {}) from {} refused",
        field_id(), mob_id, slot, x, y, controller.character_id());
  }
  return true;
}

bool Field::runs_field_scripts() const {
  return instance_ == nullptr || instance_->runs_field_scripts();
}

void Field::SetFootholdsActive(const std::span<const int32_t> serial_numbers,
                               const bool active) {
  constexpr size_t kWordBits = std::numeric_limits<uint64_t>::digits;
  for (const int32_t sn : serial_numbers) {
    if (sn <= 0 || field_template_->GetFoothold(sn) == nullptr) {
      continue;
    }
    const size_t word = static_cast<size_t>(sn) / kWordBits;
    const uint64_t bit = uint64_t{1} << (static_cast<size_t>(sn) % kWordBits);
    if (word >= inactive_footholds_.size()) {
      if (active) {
        continue;
      }
      inactive_footholds_.resize(word + 1, 0);
    }
    const bool inactive = (inactive_footholds_[word] & bit) != 0;
    if (active && inactive) {
      inactive_footholds_[word] &= ~bit;
      --inactive_foothold_count_;
    } else if (!active && !inactive) {
      inactive_footholds_[word] |= bit;
      ++inactive_foothold_count_;
    }
  }
}

bool Field::IsFootholdActive(const int32_t serial_number) const {
  constexpr size_t kWordBits = std::numeric_limits<uint64_t>::digits;
  if (serial_number <= 0) {
    return false;
  }
  const size_t word = static_cast<size_t>(serial_number) / kWordBits;
  return word >= inactive_footholds_.size() ||
         (inactive_footholds_[word] &
          (uint64_t{1} << (static_cast<size_t>(serial_number) % kWordBits))) ==
             0;
}

MobAttackGuard& Field::MobAttackGuardOf() {
  if (mob_attack_guard_ == nullptr) {
    mob_attack_guard_ = std::make_unique<MobAttackGuard>();
  }
  return *mob_attack_guard_;
}

void Field::VoidMobAttack(const ObjectId mob_id, const int32_t slot) {
  if (mob_attack_guard_ != nullptr) {
    mob_attack_guard_->VoidHits(mob_id, slot);
  }
}

void Field::OnDefenseBuy(user::User& user, const int32_t item_id,
                         const FieldClock::time_point now) {
  if (defense_ == nullptr) {
    return;
  }
  const MobActionScope scope(*this, now);
  defense_->OnBuy(user, item_id, now);
}

const FieldData* Field::field_data() const {
  return channel_->field_data != nullptr
             ? channel_->field_data->GetField(field_id())
             : nullptr;
}

NpcReloadCount Field::ReloadFieldData() {
  const FieldData* data = field_data();
  const NpcReloadCount count =
      pools_->npc_pool.Reload(*field_template_, data, user_pool_);
  if (data != nullptr && !data->imitated_npcs.empty() &&
      !user_pool_.users().empty()) {
    user_pool_.Broadcast(
        net::packets::npc_pool::ImitatedNpcData(data->imitated_npcs));
  }
  return count;
}

user::FieldPosition Field::ResolveSpawn(const TransferTarget& target) const {
  if (target.spawn_position) {
    return user::FieldPosition{
        .x = static_cast<int16_t>(target.spawn_position->x),
        .y = static_cast<int16_t>(target.spawn_position->y),
        .foothold = 0,
        .move_action = 0};
  }
  const std::span<const wz::Portal> portals = field_template_->portals();
  for (const wz::Portal& portal : portals) {
    if (std::cmp_equal(portal.sn, target.portal)) {
      return PositionOf(portal);
    }
  }
  for (const wz::Portal& portal : portals) {
    if (portal.type == wz::kStartPointPortalType) {
      return PositionOf(portal);
    }
  }
  return user::FieldPosition{};
}

int32_t Field::NearestStartPoint(const user::FieldPosition& position,
                                 const int32_t fallback) const {
  int32_t nearest = fallback;
  int64_t nearest_distance = std::numeric_limits<int64_t>::max();
  for (const wz::Portal& portal : field_template_->portals()) {
    if (portal.type != wz::kStartPointPortalType) {
      continue;
    }
    const int64_t dx = int64_t{portal.x} - position.x;
    const int64_t dy = int64_t{portal.y} - position.y;
    const int64_t distance = (dx * dx) + (dy * dy);
    if (distance < nearest_distance) {
      nearest_distance = distance;
      nearest = portal.sn;
    }
  }
  return nearest;
}

void Field::AddUser(user::User& user, TransferTarget target,
                    const FieldClock::time_point now) {
  const net::ClientSocket::SendBatch sends(user.socket());
  const MobActionScope scope(*this, now);
  target.field_id = field_id();
  const user::FieldPosition position = ResolveSpawn(target);
  user.OnEnterField(*this, static_cast<uint32_t>(field_id()), position);
  user.familiars().PlaceFamiliar(now);
  user.pets().PlacePets();
  user.android().PlaceAndroid();
  character::CharacterStat& stat =
      user.mutable_character_data().mutable_character_stat();
  const uint32_t previous_pos_map = stat.pos_map;
  const uint8_t previous_portal = stat.portal;
  // The saved position is never an instanced field
  const int32_t saved_field =
      instance_ != nullptr ? instance_->return_field() : field_id();
  const uint8_t saved_portal =
      instance_ != nullptr ? instance_->return_portal() : target.portal;
  const bool saved_position_changed =
      std::cmp_not_equal(stat.pos_map, saved_field) ||
      std::cmp_not_equal(stat.portal, saved_portal);
  if (saved_position_changed) {
    stat.pos_map = static_cast<uint32_t>(saved_field);
    stat.portal = saved_portal;
  }

  const bool character_data = !user.character_data_sent();
  if (character_data) {
    const int64_t unix_now = util::NowUnixMillis();
    user.quests().UpdateQuestEntries(unix_now);
    user.profession().PrepareProfessionForSetField(unix_now);
  }
  const net::OutPacket set_field = net::packets::stage::SetField(
      user, channel_->channel_id, *channel_->notifier, stage_state_, target);
  if (set_field.size() > net::kMaxSendPacketSize) {
    if (saved_position_changed) {
      stat.pos_map = previous_pos_map;
      stat.portal = previous_portal;
    }
    user.OnLeaveField();
    util::LogError(
        "[Field {}] SetField of character {} is {} bytes (max {}), "
        "disconnecting.",
        field_id(), user.character_id(), set_field.size(),
        net::kMaxSendPacketSize);
    user.socket().Close();
    return;
  }
  if (saved_position_changed) {
    user.MarkDirty();
  }
  user_pool_.Insert(user);
  if (channel_->manager != nullptr) {
    channel_->manager->MarkFieldActive(*this);
  }
  if (user.combat().pending_onekill().has_value()) {
    has_active_onekill_ = true;
  }
  if (user.buffs().venom_snake().has_value()) {
    has_active_venom_snake_ = true;
  }
  if (user.buffs().user_bomb().has_value()) {
    has_active_user_bomb_ = true;
  }
  if (constants::IsStarPlanetField(field_id()) &&
      channel_->world_channel != nullptr) {
    channel_->world_channel->AddStarPlanetUser();
  }
  user.set_field_arrived_at(now);
  user.socket().SendPacket(set_field);
  user.set_character_data_sent();
  if (character_data) {
    // CStage::OnSetField 0xCF6E3C, after the CharacterData cooltimes
    user.buffs().RunSetFieldStatEvents();
    user.profession().SendItemPotInit();
    static_cast<void>(user.item_upgrade().ShowReturnEffect());
  }
  user.star_planet().OnSetField(character_data);

  for (const user::User* other : user_pool_.users()) {
    if (other != &user) {
      user.socket().SendPacket(net::packets::user_pool::UserEnterField(*other));
    }
  }
  pools_->npc_pool.SendEnterField(user);
  if (const FieldData* data = field_data();
      data != nullptr && !data->imitated_npcs.empty()) {
    user.socket().SendPacket(
        net::packets::npc_pool::ImitatedNpcData(data->imitated_npcs));
  }
  user.socket().SendPacket(
      net::packets::field::SetQuickMoveInfo(QuickMoveInfosFor(
          *field_template_, key().instance, util::NowUnixMillis())));
  SendMirrorDungeonList(user, field_id());
  pools_->mob_pool.SendEnterField(user, now);
  SendNewestMobHpTag(user, now);
  pools_->drop_pool.SendEnterField(user, now);
  pools_->reactor_pool.SendEnterField(user);
  pools_->field_attack_obj_pool.SendEnterField(user);
  pools_->affected_area_pool.SendEnterField(user);
  pools_->debuff_obj_pool.SendEnterField(user, now);
  pools_->town_portal_pool.SendEnterField(user);
  pools_->rune_stone_pool.SendEnterField(user);
  if (user.rune_stone().GetRuneStoneWait(now) ==
      std::chrono::milliseconds::zero()) {
    pools_->rune_stone_pool.SpawnIfMissing(user_pool_, channel_->rng);
  }
  pools_->open_gate_pool.SendEnterField(user);
  pools_->employee_pool.SendEnterField(user, pools_->mini_room_pool);
  pools_->decomposer_pool.SendEnterField(user);
  SendEliteStage(user);
  user_pool_.Broadcast(net::packets::user_pool::UserEnterField(user), &user);
  pools_->summoned_pool.SendEnterField(user, user_pool_);
  pools_->summoned_pool.ReregisterCarried(user, user_pool_, now);
  user.familiars().OnFamiliarEnteredField();
  user.pets().OnPetsEnteredField();

  const bool first_user = user_pool_.users().size() == 1;
  pools_->npc_pool.OnUserEnter(user);
  pools_->mob_pool.OnUserEnter(user, user_pool_);
  if (first_user) {
    const size_t mobs_before = pools_->mob_pool.size();
    pools_->mob_pool.SpawnInitial(now, DayTimeAt(util::NowUnixMillis()),
                                  user_pool_, channel_->rng);
    QueueNewMobHpTags(mobs_before, now);
  }
  if (!stalking_chases_.empty()) {
    SendStalkingMarkersTo(user);
    UpdateStalkingChases(now);
  }
  user.buffs().FinishTemporaryStatExpiry();
  // The client keeps nFlying across SetField, so a field without flight ends it
  if (!field_template_->IsPermitMapFlyingSkill() &&
      user.buffs().temporary_stats().IsSet(
          stat::CharacterTemporaryStat::kFlying)) {
    user.buffs().ResetTemporaryStatByStat(
        stat::CharacterTemporaryStat::kFlying);
  }
  if (const int32_t riding = field_template_->riding_field(); riding != 0) {
    user.buffs().ApplyRidingField(riding);
  } else {
    user.buffs().ClearRidingField();
  }
  user.quests().SendQuestTimers(util::NowUnixMillis());
  user.anti_macro().ResendAdminAntiMacro(now);
  user.item_upgrade().SyncSoulWeapon();
  donor::Refresh(user);
  job::RunJobEvent(user, job::JobEvent::kEnterField, {});
  for (const user::User* other : user_pool_.users()) {
    if (other == &user) {
      continue;
    }
    job::RemoteViewPackets view;
    job::BuildRemoteView(*other, job::RemoteView::kEnter, view);
    view.ForEach([&user](const net::OutPacket& packet) {
      user.socket().SendPacket(packet);
    });
    if (const std::optional<net::OutPacket> android =
            other->android().AndroidEnterFieldPacket()) {
      user.socket().SendPacket(*android);
    }
  }
  BroadcastRemoteView(user);
  user.android().OnAndroidEnteredField(character_data);
  skill::SkillEventData entered;
  skill::RunSkillEvents(user, skill::SkillEvent::kEnterField, entered);
  if (const std::optional<FieldClock::time_point> clock_end = ClockEnd();
      clock_end && *clock_end > now) {
    user.socket().SendPacket(net::packets::field::Clock(static_cast<int32_t>(
        std::chrono::ceil<std::chrono::seconds>(*clock_end - now).count())));
  }
  SendTimerGaugeTo(user, now);
  if (weather_.item_id != 0 && weather_.until.has_value() &&
      now >= *weather_.until) {
    weather_ = FieldWeather{};
  }
  if (weather_.item_id != 0) {
    user.socket().SendPacket(net::packets::field::BlowWeather(
        weather_.item_id, weather_.text_view()));
  }
  if (!kept_bgm_.empty()) {
    user.socket().SendPacket(
        net::packets::field::FieldEffectChangeBgm(kept_bgm_, 0));
  }
  if (!object_states_.empty()) {
    std::array<net::packets::field::ChangingObjectState, kMaxFieldObjectStates>
        states{};
    for (size_t index = 0; index < object_states_.size(); ++index) {
      states[index] = {.name = object_states_[index].name,
                       .state = object_states_[index].state};
    }
    user.socket().SendPacket(net::packets::field::SetChangingObjectStates(
        std::span(states).first(object_states_.size())));
  }
  if (defense_ != nullptr) {
    defense_->OnUserEnter(user);
  }
  if (multi_stage_ != nullptr) {
    multi_stage_->OnUserEnter(*this, user);
  }
  pools_->tagged_object_pool.SendEnterField(user);
  if (witchtower_score_) {
    user.socket().SendPacket(
        net::packets::field::WitchtowerScore(*witchtower_score_));
  }
  if (instance_ != nullptr) {
    instance_->OnUserEntered(user, field_id());
  }
  if (Encounter* encounter = running_encounter()) {
    EncounterContext context(*instance_, now);
    encounter->OnUserEnter(context, user.character_id(), field_id());
  }
  for (const mob::Mob& mob : pools_->mob_pool.mobs()) {
    if (mob.behavior() != nullptr && !mob.dead()) {
      mob::MobBehaviorContext context = MakeMobContext(mob, now);
      mob.behavior()->OnUserEnter(mob, context, user.character_id());
    }
  }
}

void Field::RemoveUser(user::User& user, const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  if (Encounter* encounter = running_encounter()) {
    EncounterContext context(*instance_, now);
    encounter->OnUserLeaving(context, user, field_id());
  }
  if (constants::IsStarPlanetField(field_id()) &&
      channel_->world_channel != nullptr) {
    channel_->world_channel->RemoveStarPlanetUser();
  }
  {
    const util::ScopeExit erase([&] { user_pool_.Erase(user); });
    StopFollowing(user);
    ReleaseMultiRide(user);
    ReleaseVampDeath(user.character_id(), now);
    pools_->mini_room_pool.OnUserLeave(user);
    pools_->field_attack_obj_pool.GetOff(user.character_id(), now, user_pool_);
  }
  pools_->debuff_obj_pool.RemoveUser(user.character_id());
  if (fps_mode_ != nullptr) {
    fps_mode_->OnUserLeave(user);
  }
  if (side_scroll_fly_shooting_ != nullptr) {
    side_scroll_fly_shooting_->OnUserLeave(user);
  }
  std::erase_if(ban_map_hook_calls_, [&user](const BanMapHookCall& call) {
    return call.character_id == user.character_id();
  });
  if (cook_ != nullptr) {
    cook_->OnUserLeave(*this, user);
  }
  user.set_field_arrived_at(std::nullopt);
  if (user_pool_.empty()) {
    empty_since_ = now;
    if (cash_weather_) {
      cash_weather_.reset();
      weather_ = FieldWeather{};
    }
    pools_->obtacle_atom_pool.Clear();
    pools_->debuff_obj_pool.Clear();
    FlushMobScreenDamages(now);
  }
  // The splits the user made end with the user's stay
  UpdateSeperateSouls(now);
  for (mob::Mob& mob : pools_->mob_pool.mutable_mobs()) {
    if (mob::DamageSharingInfo* sharing = mob.mutable_damage_sharing_info();
        sharing != nullptr && sharing->Remove(user.character_id())) {
      SendDamageShareCount(mob, user.character_id());
    }
  }
  for (const mob::Mob& mob : pools_->mob_pool.mobs()) {
    if (mob.behavior() != nullptr && !mob.dead()) {
      mob::MobBehaviorContext context = MakeMobContext(mob, now);
      mob.behavior()->OnUserLeave(mob, context, user.character_id());
    }
  }
  const std::optional<script::ConversationHandle> conversation =
      user.conversation().handle();
  user.conversation().clear_conversation();
  user.buffs().ClearRidingField();
  user.combat().ClearOnekill();
  user.OnLeaveField();
  if (conversation && channel_->script_engine != nullptr) {
    channel_->script_engine->Cancel(*conversation);
  }
  pools_->mob_pool.OnUserLeave(user, user_pool_);
  if (!stalking_chases_.empty()) {
    UpdateStalkingChases(now);
  }
  pools_->npc_pool.OnUserLeave(user, user_pool_);
  pools_->summoned_pool.TakeOwned(user.character_id(), user_pool_,
                                  user.summoned().carried_summoned());
  pools_->field_attack_obj_pool.RemoveOwned(user.character_id(), user_pool_);
  pools_->affected_area_pool.RemoveOwned(user.character_id(), user_pool_);
  pools_->open_gate_pool.RemoveOwned(user.character_id(), user_pool_);
  pools_->rune_stone_pool.ReleasePrompt(user.character_id());
  ReleaseGather(user, now);
  user.profession().ClearProfessionSession();
  pools_->decomposer_pool.Remove(
      user.character_id(),
      net::packets::decomposer::DecomposerLeaveReason::kOwnerLeft, user_pool_);
  job::RemoteViewPackets leave;
  job::BuildRemoteView(user, job::RemoteView::kLeave, leave);
  leave.ForEach(
      [this](const net::OutPacket& packet) { user_pool_.Broadcast(packet); });
  user_pool_.Broadcast(
      net::packets::user_pool::UserLeaveField(user.character_id()));
  if (instance_ != nullptr) {
    instance_->OnUserLeft(user, field_id(), now);
  }
  if (Encounter* encounter = running_encounter()) {
    EncounterContext context(*instance_, now);
    encounter->OnUserLeave(context, user.character_id(), field_id());
  }
}

ObjectId Field::SpawnScriptedReactor(const int32_t template_id, const int16_t x,
                                     const int16_t y, const bool flip) {
  return pools_->reactor_pool.SpawnScripted(template_id, x, y, flip,
                                            user_pool_);
}

size_t Field::CreateObstacleAtoms(
    const std::span<const net::packets::field::ObtacleAtomInfo> atoms,
    const FieldClock::time_point now) {
  std::array<net::packets::field::ObtacleAtomInfo, kMaxObstacleAtomsPerPacket>
      keyed{};
  const size_t requested = std::min(atoms.size(), keyed.size());
  std::ranges::copy(atoms.first(requested), keyed.begin());
  const size_t created =
      pools_->obtacle_atom_pool.Create(std::span(keyed).first(requested), now);
  if (created > 0) {
    user_pool_.Broadcast(net::packets::field::ObtacleAtomCreate(
        std::span(keyed).first(created)));
  }
  return created;
}

void Field::ClearObstacleAtoms() {
  pools_->obtacle_atom_pool.Clear();
  user_pool_.Broadcast(net::packets::field::ObtacleAtomClear());
}

void Field::OnObtacleAtomEnded(const uint32_t character_id,
                               const uint32_t key) {
  static_cast<void>(pools_->obtacle_atom_pool.MarkEnded(key, character_id));
}

size_t Field::DebuffObjOn(const std::span<const DebuffObjRequest> requests,
                          const FieldClock::time_point now) {
  return pools_->debuff_obj_pool.On(requests, *field_template_, user_pool_,
                                    now);
}

void Field::DebuffObjOff() { pools_->debuff_obj_pool.Off(user_pool_); }

void Field::OnDebuffObjCollision(user::User& user, const uint32_t key,
                                 const uint32_t data_type,
                                 const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  const bool accepted = !user.dead() && user.field() == this &&
                        pools_->debuff_obj_pool.OnCollision(
                            user, key, data_type, *field_template_, now);
  if (!accepted) {
    if (TakeHazardRefusalLog(now)) {
      util::LogDebug(
          "[Field {}] {} debuff object contact {} ({}) at ({}, {}) refused",
          field_id(), user.character_id(), key, data_type, user.position().x,
          user.position().y);
    }
    return;
  }
  Encounter* encounter = running_encounter();
  if (encounter == nullptr) {
    util::LogDebug("[Field {}] {} touched debuff object {} ({}) at ({}, {})",
                   field_id(), user.character_id(), key, data_type,
                   user.position().x, user.position().y);
    return;
  }
  EncounterContext context(*instance_, now);
  encounter->OnDebuffObjCollision(context, user.character_id(), field_id(), key,
                                  data_type);
}

bool Field::TakeHazardRefusalLog(const FieldClock::time_point now) {
  if (now < hazard_refusal_log_after_) {
    return false;
  }
  hazard_refusal_log_after_ = now + kHazardRefusalLogInterval;
  return true;
}

void Field::UpdateTownPortals(const FieldClock::time_point now) {
  pools_->town_portal_pool.Update(now, user_pool_);
  pools_->mini_room_pool.Update(now);
}

Encounter* Field::running_encounter() const {
  return instance_ != nullptr ? instance_->running_encounter() : nullptr;
}

void Field::UpdateEliteWhileEmpty(const FieldClock::time_point now) {
  {
    const MobActionScope scope(*this, now);
    UpdateElite(now);
  }
  user_pool_.FlushBroadcasts();
}

void Field::Update(const FieldClock::time_point now) {
  {
    const MobActionScope scope(*this, now);
    // Before the walk, so an expiring SeperateSoulC never resets on its own
    UpdateSeperateSouls(now);
    const size_t mobs_before = pools_->mob_pool.size();
    pools_->mob_pool.Update(now, DayTimeAt(util::NowUnixMillis()), user_pool_,
                            channel_->rng);
    QueueNewMobHpTags(mobs_before, now);
    // A burn tick can kill, so burning mobs update after the index walk
    if (now >= pools_->mob_pool.min_deadline()) {
      std::array<ObjectId, constants::kMaxMobRemovalsPerTick> removals{};
      size_t removal_count = 0;
      std::array<ObjectId, constants::kMaxBurningMobsPerTick> burning{};
      size_t burning_count = 0;
      const std::span<const FieldClock::time_point> deadlines =
          pools_->mob_pool.deadlines();
      for (size_t index = 0; index < deadlines.size(); ++index) {
        if (deadlines[index] > now) {
          continue;
        }
        const mob::Mob& mob = pools_->mob_pool.mobs()[index];
        if (mob.next_burn_tick() <= now && burning_count < burning.size()) {
          burning[burning_count++] = mob.object_id();
          continue;
        }
        const ObjectId mob_id = mob.object_id();
        if (UpdateMob(mob_id, now)) {
          if (removal_count < removals.size()) {
            removals[removal_count++] = mob_id;
          }
        } else {
          pools_->mob_pool.RefreshDeadline(mob_id);
        }
      }
      for (const ObjectId id : std::span(removals).first(removal_count)) {
        ExpireMob(id, now);
      }
      for (const ObjectId id : std::span(burning).first(burning_count)) {
        TickMobBurns(id, now);
        if (UpdateMob(id, now)) {
          ExpireMob(id, now);
        } else {
          pools_->mob_pool.RefreshDeadline(id);
        }
      }
      pools_->mob_pool.RecomputeMinDeadline();
    }
    WakeStaleExchangeSleepers(now);
    UpdatePendingMobTeleports(now);
    if (!stalking_chases_.empty()) {
      UpdateStalkingChases(now);
    }
    if (now >= next_escort_deadline_) {
      UpdateEscorts(now);
    }
    UpdatePendingMobScreenDamages(now);
    UpdatePendingMobHpTag(now);
    UpdateVampDeathBindings(now);
    UpdateOnekillDeadlines(now);
    UpdateVenomSnakes(now);
    UpdateUserBombs(now);
    if (!user_restraints_.empty()) {
      UpdateUserRestraints(now);
    }
    UpdatePendingMobAreaAttacks(now);
    UpdatePendingMobCallSkills(now);
    UpdateFallingCatchers(now);
    UpdateWeather(now);
    pools_->mob_zone_drain.Update(*this, now);
    UpdateFieldDecHp(now);
    UpdateBuffZones(now);
    if (!pools_->tagged_object_pool.empty()) {
      pools_->tagged_object_pool.Update(*this, now);
    }
    if (fps_mode_ != nullptr) {
      fps_mode_->Update(*this, now);
    }
    if (cook_ != nullptr) {
      cook_->Update(*this, now);
    }
    if (multi_stage_ != nullptr) {
      multi_stage_->Update(*this, now);
    }
    if (screen_board_ != nullptr) {
      screen_board_->Update(*this, now);
    }
    if (!pools_->obtacle_atom_pool.empty()) {
      pools_->obtacle_atom_pool.Sweep(now);
    }
    if (!pools_->debuff_obj_pool.empty()) {
      pools_->debuff_obj_pool.Sweep(user_pool_, now);
    }
    UpdateElite(now);
    if (defense_ != nullptr) {
      defense_->Update(now);
    }
    pools_->drop_pool.Update(now, user_pool_);
    if (cash_weather_ && now >= cash_weather_->end) {
      if (weather_.item_id == cash_weather_->item_id) {
        BlowWeather(0, {});
      }
      cash_weather_.reset();
    }
    UpdateTimedReactors(now);
    UpdateGathering(now);
    RunFindItemChecks(now);
    pools_->field_attack_obj_pool.Update(now, user_pool_);
    pools_->town_portal_pool.Update(now, user_pool_);
    if (const std::optional<uint32_t> expired =
            pools_->rune_stone_pool.Update(now, user_pool_, channel_->rng)) {
      if (user::User* holder = user_pool_.Find(*expired)) {
        holder->rune_stone().OnRuneStonePromptExpired(now);
      }
    }
    pools_->open_gate_pool.Update(now, user_pool_);
    pools_->mini_room_pool.Update(now);
    if (pools_->affected_area_pool.NeedsUpdate(now)) {
      std::array<ObjectId, constants::kMaxAreasPerField> due_areas{};
      const size_t due_count =
          pools_->affected_area_pool.Update(now, user_pool_, due_areas);
      for (const ObjectId id : std::span(due_areas).first(due_count)) {
        const AffectedArea* area = pools_->affected_area_pool.Find(id);
        if (area == nullptr) {
          continue;
        }
        if (const skill::AffectedAreaTickFunction tick =
                skill::FindAffectedAreaTick(area->skill_id)) {
          const AffectedArea copy = *area;
          tick(*this, copy, now);
        }
      }
    }
    if (pools_->summoned_pool.NeedsUpdate(now)) {
      RemovedSummonedList expired;
      const size_t expired_count =
          pools_->summoned_pool.Update(now, user_pool_, expired);
      for (const RemovedSummoned& left :
           std::span(expired).first(expired_count)) {
        if (user::User* owner = user_pool_.Find(left.summoned.owner_id())) {
          owner->summoned().OnSummonedRemoved(left.summoned, left.leave);
        }
      }
    }
    const int64_t unix_now = util::NowUnixMillis();
    for (user::User* user : user_pool_.users()) {
      if ((user->follow().phase == FollowPhase::kRequesting ||
           user->follow().phase == FollowPhase::kAwaitingPortal) &&
          now >= user->follow().expires) {
        StopFollowing(*user);
      }
      user->quests().UpdateQuestTimers(unix_now);
      user->quests().UpdateQuestEntries(unix_now);
      user->stat().UpdateEquipExt(unix_now);
      user->buffs().UpdateTemporaryStats(now);
      user->skills().UpdateSkillObjects(now);
      user->familiars().UpdateFamiliar(now);
      user->pets().UpdatePets(now);
      donor::Update(*user, unix_now, now);
      user->inventory().ExpireGeneralItems(unix_now);
      user->anti_macro().UpdateAntiMacro(now);
      if (user->the_seed().has_value()) {
        user->UpdateTheSeed(now);
      }
      user->profession().UpdateProfession(now, unix_now);
    }
  }
  user_pool_.FlushBroadcasts();
}

void Field::OnMobDead(const DeadMob& mob,
                      const std::span<const uint32_t> killers,
                      const FieldClock::time_point now) {
  for (const uint32_t killer : killers) {
    if (user::User* user = user_pool_.Find(killer); user != nullptr) {
      user->quests().OnMobKilled(mob.mob_template->template_id(), 1);
      GainMirrorWorldKillWp(*user, field_id());
      if (const item::WornSoulWeapon& soul =
              user->item_upgrade().worn_soul_weapon();
          soul.worn && mob.mob_template->exp() > 0 &&
          std::cmp_less(user->character_data().ex().soul_mp, soul.soul_max)) {
        AbsorbSoulOrb(*user, mob, now);
        user->item_upgrade().GainSoulMp(constants::kSoulMpPerOrb);
      }
    }
  }
  QueueMobScripts(mob.mob_template->template_id(), killers);
  int32_t elite_drop_r = 0;
  if (mob.elite_type == mob::EliteType::kReinforce && mob.elite_grade >= 0 &&
      std::cmp_less(mob.elite_grade, constants::kEliteMobDropBonusR.size())) {
    elite_drop_r =
        constants::kEliteMobDropBonusR[static_cast<size_t>(mob.elite_grade)];
  } else if (mob.elite_type > mob::EliteType::kReinforce) {
    elite_drop_r = constants::kEliteBossDropBonusR;
  }
  static_cast<void>(DropRewards(*mob.mob_template, mob.x, mob.y, mob.object_id,
                                killers, std::chrono::milliseconds::zero(), now,
                                mob.reward_bonus_r + elite_drop_r));
  OnEliteMobDead(mob, now);
}

std::optional<combat::AttackResult> Field::OnUserAttack(
    user::User& user, const combat::AttackRequest& request,
    const wz::SkillLevelData& skill, const combat::AttackDraws& draws,
    const combat::AttackReplayInput& input, const FieldClock::time_point now,
    const bool direct_attack) {
  const MobActionScope scope(*this, now);
  const std::span<const combat::AttackTarget> targets = request.target_list();
  for (size_t index = 0; index < targets.size(); ++index) {
    const combat::AttackTarget& target = targets[index];
    if (std::ranges::contains(targets.first(index), target.mob_id,
                              &combat::AttackTarget::mob_id)) {
      util::LogWarn("[Field {}] {} attack refused: mob {} listed twice",
                    field_id(), user.character_id(), target.mob_id);
      return std::nullopt;
    }
    const std::span<const int32_t> lines =
        std::span(target.damage).first(request.hit_count);
    if (const auto negative = std::ranges::find_if(
            lines, [](const int32_t damage) { return damage < 0; });
        negative != lines.end()) {
      util::LogWarn(
          "[Field {}] {} attack refused: skill {} sent {} damage on mob {}",
          field_id(), user.character_id(), request.skill_id, *negative,
          target.mob_id);
      return std::nullopt;
    }
  }

  const combat::AttackerStat attacker = combat::MakeAttackerStat(
      user.character_data(), user.stat().basic_stat(),
      user.stat().secondary_stat(), user.buffs().temporary_stats());
  const int64_t max_damage = combat::GetProvisionalMaxDamage(attacker, skill);
  combat::AttackReach reach = combat::GetAttackReach(skill);
  if (combat::IsAngledBladeSkill(request.skill_id)) {
    reach.y = std::max(reach.x, reach.y);
    reach.x = reach.y;
  }
  int32_t origin_x = user.position().x;
  int32_t origin_y = user.position().y;
  const combat::Grenade* grenade =
      request.grenade != 0 ? user.combat().FindGrenade(request.grenade)
                           : nullptr;
  // TryDoingAreaDot 0x15420C0 hits inside the area's rect, User checked it
  const AffectedArea* dot_area =
      request.area_dot ? pools_->affected_area_pool.Find(
                             static_cast<ObjectId>(request.affected_area_id))
                       : nullptr;
  if (dot_area != nullptr) {
    origin_x = dot_area->x;
    origin_y = dot_area->y;
  } else if (const std::optional<user::AttackOrigin>& origin =
                 user.combat().attack_origin();
             origin && origin->skill_id == request.skill_id) {
    origin_x = origin->point.x;
    origin_y = origin->point.y;
    reach.x += origin->extra_reach_x;
  } else if (grenade != nullptr && grenade->skill_id == request.skill_id) {
    // CGrenade::Update 0x8DA3C0 moves a pass by nX or its walk from the throw
    origin_x = grenade->x;
    origin_y = grenade->y;
    reach.x += combat::GetGrenadeReachX(*grenade, now);
  } else if (request.box_attack && IsTrackedB2BodySkill(request.skill_id)) {
    // TryDoingBox2DAttack 0x1549670 hits around the body, which User checked
    origin_x = request.box_x;
    origin_y = request.box_y;
  } else if (const FieldAttackObj* attack_obj =
                 pools_->field_attack_obj_pool.FindOwned(user.character_id(),
                                                         request.skill_id)) {
    origin_x = attack_obj->x;
    origin_y = attack_obj->y;
  } else if (const std::optional<combat::RepeatSkill>& repeat =
                 user.combat().repeat_skill();
             repeat && repeat->skill_id == request.skill_id &&
             repeat->has_point) {
    // A super nova's rect stays at the point User checked on its first attack
    origin_x = repeat->point_x;
    origin_y = repeat->point_y;
  } else if (request.dragon_origin) {
    // TryDoingMagicAttack centres the hit test on the dragon, near its owner
    origin_x = request.dragon_origin->x;
    origin_y = request.dragon_origin->y;
  } else if (request.teleport_start && request.has_user_position) {
    // Dark Shock strikes along the teleport, from its start to the user
    origin_x = (request.teleport_start->x + request.user_x) / 2;
    origin_y = (request.teleport_start->y + request.user_y) / 2;
    reach.x += std::abs(request.teleport_start->x - request.user_x) / 2;
    reach.y += std::abs(request.teleport_start->y - request.user_y) / 2;
  }
  // A server atom hits where it flew, and User took the permit it needs
  const bool server_atom = combat::IsServerForceAtomSkill(request.skill_id) ||
                           request.non_target_force_atom;
  const std::optional<combat::AttackReach> chain_hop =
      combat::GetChainHopReach(request.skill_id, skill);
  // A chain's later targets stand near an earlier one, not near the caster
  std::array<FieldPoint, combat::kMaxAttackTargets> chain_points{};
  size_t chain_count = 0;
  const auto in_reach = [&](const mob::Mob& mob,
                            const combat::AttackTarget& target) {
    if (dot_area != nullptr) {
      if (mob::GetMobBody(mob).has_value()) {
        return dot_area->rect.ContainsMob(mob, constants::kAreaDotRectSlack);
      }
      // The controller's MobMove trails its mob, so its own view stands near
      const bool seen_near =
          std::abs(target.x - mob.x()) <= constants::kAttackTargetDriftX &&
          std::abs(target.y - mob.y()) <= constants::kAttackTargetDriftY;
      const FieldPoint at = seen_near ? FieldPoint{.x = target.x, .y = target.y}
                                      : FieldPoint{.x = mob.x(), .y = mob.y()};
      return dot_area->rect.Contains(at, constants::kAreaDotRectSlack);
    }
    const auto point =
        mob::GetMobTargetPoint(mob, {.x = origin_x, .y = origin_y});
    return std::abs(point.x - origin_x) <= reach.x &&
           std::abs(point.y - origin_y) <= reach.y;
  };
  const auto in_chain_reach = [&](const mob::Mob& mob) {
    return chain_hop &&
           std::ranges::any_of(
               std::span(chain_points).first(chain_count),
               [&](const FieldPoint& prior) {
                 const auto point = mob::GetMobTargetPoint(mob, prior);
                 return std::abs(point.x - prior.x) <= chain_hop->x &&
                        std::abs(point.y - prior.y) <= chain_hop->y;
               });
  };
  // The live targets in reach, relayed and dealt
  combat::AttackRequest accepted = request;
  accepted.target_count = 0;
  std::array<combat::ReplayTarget, combat::kMaxAttackTargets> replay_targets{};
  // The client takes a counter from every target it listed, before any kill
  std::array<combat::CounterMob, combat::kMaxAttackTargets> counters{};
  size_t counter_count = 0;
  for (size_t index = 0; index < targets.size(); ++index) {
    const combat::AttackTarget& target = targets[index];
    const mob::Mob* mob = pools_->mob_pool.Find(target.mob_id);
    if (mob == nullptr || mob->dead()) {
      util::LogDebug("[Field {}] {} hit mob {} after it died", field_id(),
                     user.character_id(), target.mob_id);
      continue;
    }
    if (!mob->IsRefImgMobId(target.template_id)) {
      util::LogWarn("[Field {}] {} attack refused: mob {} is {}, sent {}",
                    field_id(), user.character_id(), target.mob_id,
                    mob->template_id(), target.template_id);
      return std::nullopt;
    }
    if (mob->IsBlackMob()) {
      continue;
    }
    if (mob->GetTemporaryStat(mob::MobStatFlag::kPCounter) != nullptr ||
        mob->GetTemporaryStat(mob::MobStatFlag::kMCounter) != nullptr) {
      counters[counter_count++] = combat::MakeCounterMob(*mob, now);
    }
    if (!server_atom && !in_reach(*mob, target) && !in_chain_reach(*mob)) {
      util::LogWarn(
          "[Field {}] {} attack on mob {} skipped: mob at ({}, {}), attack "
          "from ({}, {}), reach ({}, {})",
          field_id(), user.character_id(), target.mob_id, mob->x(), mob->y(),
          origin_x, origin_y, reach.x, reach.y);
      user.combat().NotifyCombatNotice(
          combat::CombatNotice::kSkipped,
          std::format("skill {} on mob {} skipped: out of reach",
                      request.skill_id, mob->template_id()),
          now);
      continue;
    }
    if (chain_hop) {
      chain_points[chain_count++] =
          mob::GetMobTargetPoint(*mob, {.x = origin_x, .y = origin_y});
    }
    combat::FillReplayTarget(replay_targets[accepted.target_count], index,
                             target.calc_damage_stat_index, *mob,
                             user.buffs().temporary_stats(), input.user.job,
                             user.character_id(),
                             user.combat().fresh_mob_statuses());
    accepted.targets[accepted.target_count++] = target;
  }

  // The client's own lines where the replay matched them, else the bound
  const combat::AttackReplay replay =
      user.combat().mutable_damage_replay().Resolve(
          draws, input, std::span(replay_targets).first(accepted.target_count),
          now);
  user.combat().ClearFreshMobStatuses();
  if (const std::optional<combat::DamageMismatch>& mismatch =
          replay.first_mismatch) {
    user.combat().NotifyDamageMismatch(
        std::format("skill {} line {}", request.skill_id, mismatch->line),
        mismatch->client, mismatch->server,
        static_cast<uint32_t>(replay.mismatched_targets - 1), now);
  }
  if (replay.skipped != combat::CalcDamageSupport::kExact) {
    user.combat().NotifyCombatNotice(
        combat::CombatNotice::kNotReplayed,
        std::format("skill {} not replayed: {}", request.skill_id,
                    combat::CalcDamageSupportName(replay.skipped)),
        now);
  }
  for (size_t kept_index = 0; kept_index < accepted.target_count;
       ++kept_index) {
    combat::AttackTarget& kept = accepted.targets[kept_index];
    const size_t index = replay_targets[kept_index].index;
    if (replay.exact(index)) {
      kept.critical = replay.critical[index];
      kept.replayed = true;
      continue;
    }
    std::array<int64_t, combat::kMaxAttackHits> bounds{};
    combat::GetFallbackLineBounds(input, replay_targets[kept_index], max_damage,
                                  bounds);
    int32_t highest = 0;
    int64_t bound = 0;
    int32_t clamped = 0;
    for (size_t line = 0; line < request.hit_count; ++line) {
      int32_t& damage = kept.damage[line];
      if (damage > bounds[line]) {
        if (damage > highest) {
          highest = damage;
          bound = bounds[line];
        }
        damage = static_cast<int32_t>(bounds[line]);
        ++clamped;
      }
    }
    if (clamped > 0) {
      util::LogWarn(
          "[Field {}] {} skill {} on mob {}: {} of {} lines above the bound "
          "{} (highest {}), clamped",
          field_id(), user.character_id(), request.skill_id, kept.template_id,
          clamped, request.hit_count, bound, highest);
      user.combat().NotifyCombatNotice(
          combat::CombatNotice::kClamped,
          std::format("skill {} on mob {}: {} of {} lines cut to {} (highest "
                      "{})",
                      request.skill_id, kept.template_id, clamped,
                      request.hit_count, bound, highest),
          now);
    }
  }

  const bool dojang =
      field_template().field_type() == constants::kDojangFieldType;
  const bool bamboo = dojang && IsDojangBambooRain(request.skill_id);
  if (bamboo && !SpendDojangEnergy(user, true)) {
    return std::nullopt;
  }
  std::array<skill::SkillEventData::AttackDamagingTarget,
             combat::kMaxAttackTargets>
      damaging_targets{};
  size_t damaging_count = 0;
  for (const combat::AttackTarget& target : accepted.target_list()) {
    const mob::Mob* mob = pools_->mob_pool.Find(target.mob_id);
    if (mob == nullptr) {
      continue;
    }
    damaging_targets[damaging_count++] = {
        .mob_id = target.mob_id,
        .damage = accepted.TotalDamage(target),
        .hp = mob->hp(),
        .boss = mob->IsBossMob()};
  }
  skill::SkillEventData damaging;
  damaging.attack_damaging = {
      .skill_id = request.skill_id,
      .request = &accepted,
      .targets = std::span(damaging_targets).first(damaging_count)};
  skill::RunSkillEvents(user, skill::SkillEvent::kAttackDamaging, damaging);

  // As in GMS, remote viewers never see area dot damage: CP 109 has no peer
  const bool relayed =
      !request.area_dot && user.combat().TakeRemoteRelay(now, false);
  if (relayed) {
    user_pool_.BroadcastCoalesced(
        net::packets::user_remote::UserAttack(
            net::packets::user_remote::RemoteAttacker{
                .character_id = user.character_id(),
                .level = user.character_data().character_stat().level,
                .bullet_item_id = combat::GetRemoteShootBulletItemId(
                    user.character_data(), user.buffs().temporary_stats(),
                    request),
                .x = user.position().x,
                .y = user.position().y,
                .skill_values = &user.skills().skill_values()},
            accepted),
        &user);
  }
  if (direct_attack && accepted.skill_id != 0 && user.field() == this &&
      donor::CloneDamageRate(user) > 0) {
    ShowCloneSkillUse(*this, user, accepted, relayed, now);
  }
  combat::AttackResult result;
  result.replay_matched = replay.verdict == combat::ReplayVerdict::kMatched;
  result.variant = replay.variant;
  result.variant_kind = replay.variant_kind;
  result.variant_tag = replay.variant_tag;
  result.variant_ruled_out = replay.ruled_out;
  size_t recovery_hits = 0;
  for (size_t kept = 0; kept < accepted.target_count; ++kept) {
    const auto& target = accepted.targets[kept];
    const mob::Mob* hit = pools_->mob_pool.Find(target.mob_id);
    const int16_t hit_x = hit == nullptr ? target.x : hit->x();
    const int16_t hit_y = hit == nullptr ? target.y : hit->y();
    // The sent id may be a changeImg image of the mob's own template
    const int32_t hit_template_id =
        hit == nullptr ? target.template_id : hit->template_id();
    // A kill erases its mob and may spawn revives, which moves the others
    const auto lines = std::span(target.damage).first(request.hit_count);
    const int64_t direct = accepted.TotalDamage(target);
    const MobDamageOutcome damage = DamageMob(
        target.mob_id,
        MobDamageRequest{.attacker = user.character_id(),
                         .amount = direct,
                         .source = mob::MobDamageSource::kAttack,
                         .show_hp_to = &user,
                         .hit_delay = std::chrono::milliseconds{target.delay},
                         .area_dot_tick = request.area_dot},
        now);
    if (!damage.applied) {
      continue;
    }
    if (!damage.killed && !request.area_dot && user.field() == this) {
      OnPlayerHitMob(user, target.mob_id, accepted.skill_id, damage.dealt, now);
    }
    if (damage.dealt > 0 && !request.area_dot && request.by_summoned_id == 0) {
      recovery_hits += static_cast<size_t>(std::ranges::count_if(
          lines, [](const int32_t line) { return line > 0; }));
    }
    result.targets[result.target_count++] = combat::AttackTargetResult{
        .mob_id = target.mob_id,
        .template_id = hit_template_id,
        .damage = std::min(direct, damage.dealt),
        .killed = damage.killed,
        .critical = std::ranges::any_of(
            std::span(target.critical).first(request.hit_count),
            std::identity{}),
        .replayed = target.replayed,
        .x = hit_x,
        .y = hit_y};
    if (damage.killed && user.field() != this) {
      break;
    }
  }
  if (dojang && !bamboo && user.field() == this) {
    for (const combat::AttackTargetResult& hit : result.target_list()) {
      if (hit.damage > 0 &&
          AddDojangBossEnergy(user, hit.mob_id,
                              constants::kDojangEnergyPerAttack)) {
        break;
      }
    }
  }
  donor::RecoverOnAttack(user, recovery_hits);
  if (!request.area_dot) {
    ApplyCounterDamage(user, request, std::span(counters).first(counter_count),
                       request.by_summoned_id != 0);
  }
  return result;
}

void Field::ApplyCounterDamage(user::User& user,
                               const combat::AttackRequest& request,
                               const std::span<const combat::CounterMob> mobs,
                               const bool clone) {
  if (mobs.empty()) {
    return;
  }
  combat::CounterAttack attack;
  switch (request.type) {
    case combat::AttackType::kMelee:
      attack.type = combat::CounterAttackType::kMelee;
      break;
    case combat::AttackType::kShoot:
      attack.type = combat::CounterAttackType::kShoot;
      break;
    case combat::AttackType::kMagic:
      attack.type = combat::CounterAttackType::kMagic;
      break;
    case combat::AttackType::kBody:
      attack.type = combat::CounterAttackType::kBody;
      break;
  }
  attack.update_time = request.update_time;
  attack.mob_count = request.target_count;
  attack.line_count = request.hit_count;
  attack.skill_id = request.skill_id;
  attack.action = request.action;
  const combat::CharacterDataSkillSource skills(user.character_data());
  attack.ignore = combat::GetCounterIgnoreFlags(
      attack.type, request.skill_id,
      request.skill_id == 0 ? nullptr
                            : wz::SkillInfo::Get().GetSkill(request.skill_id),
      user.buffs().temporary_stats(), skills, clone);
  for (const combat::CounterMob& mob : mobs) {
    const std::optional<int32_t> counter =
        combat::GetCounterDamage(mob, attack);
    if (!counter.has_value()) {
      util::LogWarn(
          "[Field {}] {} counter not replayed: counter prob {} is rolled on "
          "the client's global RNG",
          field_id(), user.character_id(), mob.counter_prob);
      continue;
    }
    const int32_t taken = user.combat().OnCounterHit(*counter);
    if (taken != 0 && user.field() == this) {
      user_pool_.Broadcast(net::packets::user_remote::UserHitByCounter(
                               user.character_id(), taken),
                           &user);
    }
  }
}

bool Field::SetMobTemporaryStat(
    const ObjectId mob_id,
    const std::span<const mob::MobTemporaryStatEntry> entries,
    const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  if (mob_status_observer_ != nullptr) {
    for (const auto& entry : entries) {
      if (!mob->RefusesTemporaryStat(entry)) {
        mob_status_observer_->combat().RecordFreshMobStatus(*mob, entry.stat,
                                                            now);
      }
    }
  }
  const mob::MobStatFlags changed = mob->SetTemporaryStat(entries);
  if (changed.IsEmpty()) {
    return false;
  }
  pools_->mob_pool.RefreshDeadline(mob_id);
  user_pool_.Broadcast(net::packets::mob_pool::MobStatSet(*mob, changed, now),
                       nullptr);
  NotifyMobStatus(mob_id, changed, {}, now);
  return true;
}

bool Field::StartMobLaser(const ObjectId mob_id, const int32_t skill,
                          const int32_t level, const int32_t step,
                          const bool increasing, const int32_t angle,
                          const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || mob->laser().has_value() ||
      level < kFirstMobSkillLevel ||
      std::cmp_greater(level, std::numeric_limits<uint16_t>::max()) ||
      step < 0 || step > constants::kMobLaserFullTurnDegrees ||
      wz::SkillInfo::Get().GetMobSkillLevelData(skill, level) == nullptr) {
    return false;
  }
  const mob::MobStatFlags changed = mob->StartLaser(
      skill, level, step, increasing, NormalizeLaserAngle(angle), now);
  if (changed.IsEmpty()) {
    return false;
  }
  pools_->mob_pool.RefreshDeadline(mob_id);
  user_pool_.Broadcast(net::packets::mob_pool::MobStatSet(*mob, changed, now),
                       nullptr);
  NotifyMobStatus(mob_id, changed, {}, now);
  return true;
}

bool Field::SetMobLaserMotion(const ObjectId mob_id, const int32_t angle,
                              const int32_t step, const bool increasing,
                              const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || !mob->laser().has_value() || step < 0 ||
      step > constants::kMobLaserFullTurnDegrees) {
    return false;
  }
  const int32_t normalized = NormalizeLaserAngle(angle);
  mob->SetLaserMotion(normalized, step, increasing, now);
  user_pool_.Broadcast(net::packets::mob_pool::MobLaserControl(
                           mob_id, normalized, step, increasing),
                       nullptr);
  return true;
}

bool Field::ResetMobTemporaryStat(const ObjectId mob_id,
                                  const mob::MobStatFlags& flags,
                                  const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  if (const mob::MobStatFlags removed = mob->ResetTemporaryStat(flags);
      !removed.IsEmpty()) {
    user_pool_.Broadcast(net::packets::mob_pool::MobStatReset(*mob, removed),
                         nullptr);
    NotifyMobStatus(mob_id, {}, removed, now);
  }
  return true;
}

bool Field::SetMobBurned(const ObjectId mob_id, const mob::BurnedInfo& burn,
                         const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  mob::BurnedInfo ticking = burn;
  ticking.next_tick =
      now + std::chrono::milliseconds(burn.attack_delay + burn.interval);
  const mob::MobStatFlags changed = mob->SetBurned(ticking);
  if (changed.IsEmpty()) {
    return false;
  }
  pools_->mob_pool.RefreshDeadline(mob_id);
  user_pool_.Broadcast(net::packets::mob_pool::MobStatSet(*mob, changed, now),
                       nullptr);
  NotifyMobStatus(mob_id, changed, {}, now);
  return true;
}

// DecodeTemporary 0xD2A14A refills the whole list, so the rest goes as a set
bool Field::RemoveMobBurned(const ObjectId mob_id, const uint32_t character_id,
                            const int32_t skill_id,
                            const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  const mob::MobStatFlags changed = mob->RemoveBurn(character_id, skill_id);
  if (changed.IsEmpty()) {
    return false;
  }
  pools_->mob_pool.RefreshDeadline(mob_id);
  if (mob->burned_infos().empty()) {
    user_pool_.Broadcast(net::packets::mob_pool::MobStatReset(*mob, changed),
                         nullptr);
    NotifyMobStatus(mob_id, {}, changed, now);
    return true;
  }
  user_pool_.Broadcast(net::packets::mob_pool::MobStatSet(*mob, changed, now),
                       nullptr);
  NotifyMobStatus(mob_id, changed, {}, now);
  return true;
}

void Field::OnUserRequestChangeMobZoneState(
    user::User& user, const MobZoneStateRequest& request) {
  const user::FieldPosition& known = user.position();
  const bool sent_near =
      std::abs(request.x - known.x) <= constants::kMobZonePositionSlackX &&
      std::abs(request.y - known.y) <= constants::kMobZonePositionSlackY;
  if (!sent_near) {
    util::LogDebug(
        "[Field {}] {} mob zone position ({}, {}) far from ({}, {}), using the "
        "server's",
        field_id(), user.character_id(), request.x, request.y, known.x,
        known.y);
  }
  const int32_t x = sent_near ? request.x : known.x;
  const int32_t y = sent_near ? request.y : known.y;
  const mob::Mob* mob = pools_->mob_pool.Find(request.mob_id);
  const bool in = mob != nullptr && !mob->dead() &&
                  mob->mob_template().has_mob_zone() &&
                  mob::IsInMobZone(*mob, x, y);
  user.buffs().SetMobZoneState(request.mob_id, in);
}

bool Field::SetMobZone(const ObjectId mob_id, const int32_t zone) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || !mob->mob_template().has_mob_zone() ||
      zone < 0 ||
      std::cmp_greater(zone, mob->mob_template().mob_zones().size())) {
    return false;
  }
  const bool had_zone = mob->current_zone_data_type() > 0;
  const bool has_zone = zone > 0;
  mob->set_current_zone_data_type(zone);
  if (had_zone != has_zone) {
    pools_->mob_pool.NoteMobZoneChange(has_zone ? 1 : -1);
  }
  user_pool_.Broadcast(net::packets::field::ChangeMobZone(mob_id, zone),
                       nullptr);
  return true;
}

bool Field::KillMob(user::User& user, const ObjectId mob_id,
                    const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  return DamageMob(
             mob_id,
             MobDamageRequest{.attacker = user.character_id(),
                              .amount = mob->hp(),
                              .source = mob::MobDamageSource::kInstantKill,
                              .show_hp_to = nullptr},
             now)
      .killed;
}

bool Field::SeperateMobSoul(const ObjectId body,
                            const mob::SeperateSoulSplit& split,
                            const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  const mob::Mob* original = pools_->mob_pool.Find(body);
  if (original == nullptr || original->dead() ||
      !mob::CanSeperateSoul(*original) || mob::IsSeperateSoulDummy(*original) ||
      mob::IsSeperateSoulOriginal(*original) ||
      original->temporary_stats().size() >= mob::kMaxMobTemporaryStats ||
      split.end <= now || pools_->mob_pool.size() >= kMaxSpawnedMobsPerField) {
    return false;
  }
  const ObjectId dummy =
      pools_->mob_pool.SpawnSeperateSoul(body, split, user_pool_);
  if (dummy == 0) {
    return false;
  }
  const mob::MobTemporaryStatEntry soul = mob::MakeSeperateSoulP(dummy, split);
  if (!SetMobTemporaryStat(body, std::span(&soul, 1), now)) {
    EndSeperateSoul(body, mob::MobLeaveType::kNoAnimation, now);
    return false;
  }
  util::LogDebug("[Field {}] mob {} split by {}: dummy {}", field_id(), body,
                 split.owner, dummy);
  return true;
}

void Field::EndSeperateSoul(const ObjectId body,
                            const mob::MobLeaveType dummy_leave,
                            const FieldClock::time_point now) {
  static_cast<void>(
      pools_->mob_pool.EndSeperateSoul(body, dummy_leave, now, user_pool_));
  const mob::Mob* original = pools_->mob_pool.Find(body);
  if (original == nullptr || !mob::IsSeperateSoulOriginal(*original)) {
    return;
  }
  mob::MobStatFlags soul;
  soul.Set(mob::MobStatFlag::kSeperateSoulP);
  static_cast<void>(ResetMobTemporaryStat(body, soul, now));
}

void Field::UpdateSeperateSouls(const FieldClock::time_point now) {
  const std::span<const mob::SeperateSoulLink> links =
      pools_->mob_pool.seperate_souls().links();
  if (links.empty()) {
    return;
  }
  std::array<ObjectId, mob::kMaxSeperateSoulsPerField> ended{};
  size_t ended_count = 0;
  for (const mob::SeperateSoulLink& link : links) {
    const mob::Mob* body = pools_->mob_pool.Find(link.body);
    if (link.end <= now || link.dummy == 0 || body == nullptr || body->dead() ||
        mob::GetSeperateSoulDummy(*body) != link.dummy ||
        (link.owner != 0 && user_pool_.Find(link.owner) == nullptr)) {
      ended[ended_count++] = link.body;
    }
  }
  for (const ObjectId body : std::span(ended).first(ended_count)) {
    EndSeperateSoul(body, mob::MobLeaveType::kNoAnimation, now);
  }
}

void Field::MirrorSeperateSoulHp(const mob::Mob& body,
                                 const user::User* show_hp_to) {
  mob::Mob* dummy = pools_->mob_pool.Find(mob::GetSeperateSoulDummy(body));
  if (dummy == nullptr ||
      mob::GetSeperateSoulBody(*dummy) != body.object_id()) {
    return;
  }
  dummy->MirrorHp(body.hp());
  if (show_hp_to != nullptr) {
    show_hp_to->socket().SendPacket(
        net::packets::mob_pool::MobHpIndicator(*dummy));
  }
}

MobDamageOutcome Field::DamageMob(const ObjectId mob_id,
                                  const MobDamageRequest& request,
                                  const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || mob->IsBlackMob()) {
    return {};
  }
  if (now < mob->active_at() && IsHeldByReviveWait(request.source)) {
    util::LogDebug(
        "[Field {}] mob {} ({}) hit by {} during its revive wait, refused",
        field_id(), mob_id, mob->template_id(), request.attacker);
    return MobDamageOutcome{.applied = true, .gated = true};
  }
  if (mob->mob_template().invincible() != 0 &&
      mob::IsPlayerMobDamageSource(request.source)) {
    return MobDamageOutcome{.applied = true, .gated = true};
  }
  if (mob::IsPlayerMobDamageSource(request.source) &&
      std::ranges::any_of(
          mob->mob_template().prev_link_mobs(),
          [this](const int32_t link) { return CountMobs(link) > 0; })) {
    util::LogDebug(
        "[Field {}] mob {} ({}) hit by {} while its prevLinkMob "
        "lives, refused",
        field_id(), mob_id, mob->template_id(), request.attacker);
    return MobDamageOutcome{.applied = true, .gated = true};
  }
  // A 201 linkHP summon shares its summoner's HP while the summoner lives
  if (const ObjectId link = mob->link_hp_target();
      link != 0 && link != mob_id && request.amount > 0) {
    if (const mob::Mob* summoner = pools_->mob_pool.Find(link);
        summoner != nullptr && !summoner->dead()) {
      MobDamageRequest linked = request;
      linked.source = mob::MobDamageSource::kLinkHp;
      MobDamageOutcome outcome = DamageMob(link, linked, now);
      outcome.gated = true;
      return outcome;
    }
  }
  // A split soul's dummy holds no HP of its own: its body takes the hit
  if (const ObjectId body = mob::GetSeperateSoulBody(*mob); body != 0) {
    const mob::Mob* original = pools_->mob_pool.Find(body);
    if (original == nullptr || original->dead() || request.amount <= 0) {
      return MobDamageOutcome{.applied = true, .gated = true};
    }
    return DamageMob(body, request, now);
  }
  if (HealsPierrotHit(*mob, request)) {
    static_cast<void>(HealMob(mob_id, request.amount, 0, 0, now,
                              MobHealNumber::kDrawnByAttacker));
    return MobDamageOutcome{.applied = true, .gated = true};
  }
  if (request.amount > 0 &&
      mob->temporary_flags().Test(mob::MobStatFlag::kExchangeAttack)) {
    return MobDamageOutcome{.applied = true, .gated = true};
  }
  int64_t amount = request.amount;
  if (mob->behavior() != nullptr && amount > 0) {
    mob::MobBehaviorContext context = MakeMobContext(*mob, now);
    amount = std::max<int64_t>(
        mob->behavior()->AdjustDamage(*mob, context, request.attacker, amount),
        0);
    if (amount == 0) {
      return MobDamageOutcome{.applied = true, .gated = true};
    }
  }
  if (Encounter* encounter = running_encounter();
      encounter != nullptr && amount > 0) {
    EncounterContext context(*instance_, now);
    amount = std::max<int64_t>(
        encounter->AdjustMobDamage(context, *mob, field_id(), request.attacker,
                                   amount, request.source),
        0);
    if (amount == 0) {
      return MobDamageOutcome{.applied = true, .gated = true};
    }
  }
  const uint8_t percent_before = mob->hp_percent();
  const mob::DamageResult damage = mob->Damage(request.attacker, amount);
  if (mob->ArmHpRecovery(now)) {
    pools_->mob_pool.RefreshDeadline(mob_id);
  }
  if (instance_ != nullptr && instance_->owner() != nullptr &&
      damage.dealt > 0) {
    instance_->owner()->OnMobDamaged(*instance_, request.attacker,
                                     damage.dealt);
  }
  if (ShowsMobHpIndicatorToField(mob->mob_template())) {
    if (mob->hp_percent() != percent_before) {
      user_pool_.Broadcast(net::packets::mob_pool::MobHpIndicator(*mob),
                           nullptr);
    }
  } else if (request.show_hp_to != nullptr) {
    request.show_hp_to->socket().SendPacket(
        net::packets::mob_pool::MobHpIndicator(*mob));
  }
  const MobDamageOutcome outcome{.applied = true,
                                 .gated = false,
                                 .dealt = damage.dealt,
                                 .killed = damage.killed};
  if (damage.sealed) {
    BroadcastMobHpTag(*mob);
    if (Encounter* encounter = running_encounter()) {
      EncounterContext context(*instance_, now);
      encounter->OnMobDamaged(
          context, *mob, field_id(),
          mob::MobDamagedEvent{.attacker = request.attacker,
                               .dealt = damage.dealt,
                               .source = request.source,
                               .hp_percent_before = percent_before,
                               .hp_percent_after = 0});
      if (const mob::Mob* sealed = pools_->mob_pool.Find(mob_id)) {
        encounter->OnMobSealed(context, *sealed, field_id(), request.attacker);
      }
    }
    return outcome;
  }
  if (damage.killed) {
    pools_->mob_pool.NoteMobDead(mob_id);
    HandleMobDeath(mob_id,
                   mob::MobDeathEvent{.last_hitter = request.attacker,
                                      .source = request.source,
                                      .dealt = damage.dealt},
                   now, request.reward, request.hit_delay);
    return outcome;
  }
  if (damage.dealt <= 0) {
    return outcome;
  }
  BroadcastMobHpTag(*mob);
  MirrorSeperateSoulHp(*mob, request.show_hp_to);
  RefreshMobHpBandBuffStage(*mob, now);
  mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return outcome;
  }
  if (IsSelfDestructionBlastHit(request.source) && !request.area_dot_tick &&
      mob::ShouldSelfDestructAt(mob->mob_template(), mob->hp())) {
    QueueSelfDestructionBlast(pools_->mob_actions, mob_id);
  }
  const mob::MobDamagedEvent damaged{.attacker = request.attacker,
                                     .dealt = damage.dealt,
                                     .source = request.source,
                                     .hp_percent_before = percent_before,
                                     .hp_percent_after = mob->hp_percent()};
  if (Encounter* encounter = running_encounter()) {
    EncounterContext context(*instance_, now);
    encounter->OnMobDamaged(context, *mob, field_id(), damaged);
  }
  mob::MobBehavior* behavior = mob->behavior();
  if (behavior == nullptr) {
    return outcome;
  }
  mob::MobBehaviorContext context = MakeMobContext(*mob, now);
  const uint8_t percent_after = damaged.hp_percent_after;
  behavior->OnDamaged(*mob, context, damaged);
  const std::span<const uint8_t> thresholds = behavior->hp_thresholds();
  for (size_t index = 0; index < thresholds.size(); ++index) {
    if (percent_after < thresholds[index] &&
        !mob->skill_state().threshold_passed(index)) {
      mob->mutable_skill_state().set_threshold_passed(index);
      behavior->OnHpThreshold(*mob, context, thresholds[index]);
    }
  }
  return outcome;
}

bool Field::SealMob(const ObjectId mob_id) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || mob->sealed()) {
    return false;
  }
  mob->Seal();
  return true;
}

bool Field::UnsealMob(const ObjectId mob_id, const int64_t hp) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || !mob->sealed()) {
    return false;
  }
  mob->Unseal(hp);
  BroadcastMobHpTag(*mob);
  return true;
}

bool Field::SetMobHp(const ObjectId mob_id, const int64_t hp,
                     const uint32_t attacker, const bool reward,
                     const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  const int64_t target = std::clamp<int64_t>(hp, 0, mob->max_hp());
  const int64_t current = mob->hp();
  if (target < current) {
    return DamageMob(
               mob_id,
               MobDamageRequest{.attacker = attacker,
                                .amount = current - target,
                                .source = mob::MobDamageSource::kEncounter,
                                .show_hp_to = user_pool_.Find(attacker),
                                .reward = reward},
               now)
        .applied;
  }
  if (target > current) {
    return HealMob(mob_id, target - current, 0, 0, now) >= 0;
  }
  return true;
}

void Field::OnMobDie(const ObjectId mob_id, const uint32_t last_hitter,
                     const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  HandleMobDeath(mob_id, mob::MobDeathEvent{.last_hitter = last_hitter}, now);
}

void Field::HandleMobDeath(const ObjectId mob_id,
                           const mob::MobDeathEvent& death,
                           const FieldClock::time_point now, const bool reward,
                           const std::chrono::milliseconds hit_delay) {
  const uint32_t last_hitter = death.last_hitter;
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr) {
    return;
  }
  // A dummy is no reward body: no revive, afterDead, count or reward
  if (const ObjectId body = mob::GetSeperateSoulBody(*mob); body != 0) {
    EndSeperateSoul(body, mob::MobLeaveType::kDie, now);
    RemoveMobFromPool(mob_id, mob::MobLeaveType::kDie, now);
    return;
  }
  if (mob->behavior() != nullptr) {
    mob::MobBehaviorContext context = MakeMobContext(*mob, now);
    mob->behavior()->OnDeath(*mob, context, death);
  }
  if (Encounter* encounter = running_encounter()) {
    EncounterContext context(*instance_, now);
    encounter->OnMobDie(context, *mob, field_id(), death);
  }
  ApplyAfterDeadSkills(mob_id, now);
  mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr) {
    return;
  }
  // Copied out first: a revive or a level up can move the mob in the pool
  const DeadMob dead{.mob_template = &mob->mob_template(),
                     .object_id = mob_id,
                     .x = mob->x(),
                     .y = mob->y(),
                     .hit_delay = hit_delay,
                     .reward_bonus_r = mob->GetRewardBonusRate(),
                     .owned_template = mob->owned_template(),
                     .gen_index = mob->gen_index(),
                     .foothold = mob->foothold(),
                     .elite_grade = mob->elite_grade(),
                     .elite_type = mob->elite_type()};
  const mob::MobSpawn spawn{
      .x = mob->x(), .y = mob->y(), .foothold = mob->foothold(), .flip = false};
  std::array<mob::DamageLogEntry, constants::kMaxDamageLogEntries> log{};
  const std::span<const mob::DamageLogEntry> entries = mob->damage_log();
  std::ranges::copy(entries, log.begin());
  const std::span<mob::DamageLogEntry> attackers =
      std::span(log).first(entries.size());
  std::ranges::sort(attackers, std::ranges::greater{},
                    &mob::DamageLogEntry::damage);
  const int64_t max_hp = std::max<int64_t>(1, mob->max_hp());
  const int32_t maple_points = mob->maple_point_reward();
  const int32_t exp_bonus_r = dead.reward_bonus_r + mob->GetExpBonusRate();
  if (user_pool_.RecordMobKill(last_hitter)) {
    pools_->mob_pool.OnMobAggroOwnerChanged(user_pool_, now);
  }

  // CMob::Init links a revive to the dead mob, so it enters before the leave
  bool carried = false;
  for (const int32_t revive_id : dead.mob_template->revives()) {
    mob::MobReviveChoice choice = mob::MobReviveChoice::kSpawn;
    mob::Mob* dying = pools_->mob_pool.Find(mob_id);
    if (dying == nullptr) {
      break;
    }
    if (dying->behavior() != nullptr) {
      mob::MobBehaviorContext context = MakeMobContext(*dying, now);
      choice = dying->behavior()->ChooseRevive(*dying, context, revive_id);
    }
    if (Encounter* encounter = running_encounter();
        encounter != nullptr && choice != mob::MobReviveChoice::kSuppress) {
      EncounterContext context(*instance_, now);
      if (!encounter->AllowRevive(context, *dying, field_id(), revive_id)) {
        choice = mob::MobReviveChoice::kSuppress;
      }
    }
    const wz::MobTemplate* revive =
        wz::MobInfo::Get().GetMobTemplate(revive_id);
    if (choice == mob::MobReviveChoice::kSuppress || revive == nullptr) {
      continue;
    }
    std::shared_ptr<const wz::MobTemplate> inherited =
        ScaleInheritedRevive(dead, *revive);
    if (choice == mob::MobReviveChoice::kCarry && !carried &&
        dying->behavior() != nullptr) {
      carried = true;
      std::unique_ptr<mob::MobBehavior> behavior = dying->TakeBehavior();
      StartReviveWait(
          inherited != nullptr
              ? pools_->mob_pool.SpawnScaledRevive(std::move(inherited), spawn,
                                                   mob_id, std::move(behavior),
                                                   user_pool_)
              : pools_->mob_pool.SpawnCarried(*revive, spawn, mob_id,
                                              std::move(behavior), user_pool_),
          *dead.mob_template, now);
      continue;
    }
    StartReviveWait(
        inherited != nullptr
            ? pools_->mob_pool.SpawnScaledRevive(std::move(inherited), spawn,
                                                 mob_id, nullptr, user_pool_)
            : pools_->mob_pool.SpawnAt(
                  *revive, spawn, mob::MobAppearType::kRevived,
                  static_cast<int32_t>(mob_id), user_pool_),
        *dead.mob_template, now);
  }
  RemoveMobFromPool(mob_id, mob::MobLeaveType::kDie, now);
  if (defense_ != nullptr) {
    defense_->OnMobDie(mob_id, *dead.mob_template, reward ? last_hitter : 0);
  }
  if (!reward) {
    if (instance_ != nullptr) {
      instance_->OnMobDied({.mob_id = mob_id,
                            .template_id = dead.mob_template->template_id(),
                            .field_id = field_id(),
                            .killer = last_hitter,
                            .x = dead.x,
                            .y = dead.y,
                            .rewarded = false});
    }
    return;
  }

  std::array<reward::ExpSharer, constants::kMaxExpSharers> sharers{};
  const std::span<const reward::ExpSharer> kill_sharers =
      std::span(sharers).first(CollectKillSharers(attackers, sharers));
  GiveMobMaplePoints(maple_points, kill_sharers);
  GiveMobExp(*dead.mob_template, kill_sharers, max_hp, last_hitter,
             exp_bonus_r);
  ApplyDeathBuff(*dead.mob_template, now);
  std::array<uint32_t, constants::kMaxDamageLogEntries> killers{};
  size_t killer_count = 0;
  for (const mob::DamageLogEntry& entry : attackers) {
    if (user_pool_.Find(entry.character_id) != nullptr) {
      killers[killer_count++] = entry.character_id;
    }
  }
  OnMobDead(dead, std::span(killers).first(killer_count), now);
  if (instance_ != nullptr) {
    instance_->OnMobDied({.mob_id = mob_id,
                          .template_id = dead.mob_template->template_id(),
                          .field_id = field_id(),
                          .killer = last_hitter,
                          .x = dead.x,
                          .y = dead.y,
                          .rewarded = true});
  }
}

size_t Field::CollectKillSharers(
    const std::span<const mob::DamageLogEntry> attackers,
    const std::span<reward::ExpSharer> out) const {
  size_t count = 0;
  const auto add = [&](const user::User& user, const int64_t damage) {
    if (count < out.size()) {
      out[count++] = {.character_id = user.character_id(),
                      .party_id = user.party().party_members().party_id,
                      .level = user.character_data().character_stat().level,
                      .damage = damage};
    }
  };
  const auto listed = [&](const uint32_t character_id) {
    return std::ranges::any_of(out.first(count),
                               [character_id](const reward::ExpSharer& sharer) {
                                 return sharer.character_id == character_id;
                               });
  };
  for (const mob::DamageLogEntry& entry : attackers) {
    const user::User* attacker = user_pool_.Find(entry.character_id);
    if (attacker != nullptr && entry.damage > 0) {
      add(*attacker, entry.damage);
    }
  }
  const size_t attacker_count = count;
  for (size_t index = 0; index < attacker_count; ++index) {
    const uint32_t party_id = out[index].party_id;
    const user::User* attacker = user_pool_.Find(out[index].character_id);
    if (party_id == 0 || attacker == nullptr) {
      continue;
    }
    for (const uint32_t member_id :
         attacker->party().party_members().character_ids) {
      if (member_id == 0 || listed(member_id)) {
        continue;
      }
      const user::User* member = user_pool_.Find(member_id);
      if (member != nullptr && !member->dead() &&
          member->party().party_members().party_id == party_id) {
        add(*member, 0);
      }
    }
  }
  return count;
}

void Field::GiveMobMaplePoints(
    const int32_t average, const std::span<const reward::ExpSharer> sharers) {
  if (average <= 0) {
    return;
  }
  const server::ServerSettings& settings = server::GetServerSettings();
  if (channel_->rng != nullptr &&
      !channel_->rng->RollIfUncertain(settings.mob_maple_point_chance_percent,
                                      util::kPercent32)) {
    return;
  }
  const reward::MobMaplePointRule rule{
      .spread_percent = settings.mob_maple_point_spread_percent,
      .party_share_percent = settings.mob_maple_point_party_share_percent,
      .party_bonus_percent = settings.mob_maple_point_party_bonus_percent,
      .party_bonus_max_percent =
          settings.mob_maple_point_party_bonus_max_percent};
  std::array<reward::MaplePointShare, world::party::kMaxPartyMembers> shares{};
  const size_t count = reward::DistributeMobMaplePoints(average, sharers, rule,
                                                        channel_->rng, shares);
  for (const reward::MaplePointShare& share : std::span(shares).first(count)) {
    if (user::User* user = user_pool_.Find(share.character_id)) {
      static_cast<void>(user->inventory().IncMaplePoint(
          settings.ApplyNxRate(share.amount), true));
    }
  }
}

void Field::GiveMobExp(const wz::MobTemplate& mob_template,
                       const std::span<const reward::ExpSharer> sharers,
                       const int64_t max_hp, const uint32_t last_hitter,
                       const int32_t reward_bonus_r) {
  const int64_t mob_exp =
      int64_t{mob_template.exp()} * server::GetServerSettings().exp_rate *
      (util::kPercent32 + reward_bonus_r) / util::kPercent32;
  if (mob_template.charisma_exp() > 0) {
    character::NonCombatStatExp charisma{};
    charisma[character::NonCombatStatIndex(character::cs::kCharismaExp)] =
        mob_template.charisma_exp();
    for (const reward::ExpSharer& sharer : sharers) {
      if (user::User* user = user_pool_.Find(sharer.character_id)) {
        static_cast<void>(user->stat().IncNonCombatStatExp(charisma, true));
      }
    }
  }
  if (mob_exp <= 0) {
    return;
  }
  std::array<reward::ExpShare, constants::kMaxExpSharers> shares{};
  const size_t share_count = reward::DistributeMobExp(
      mob_exp, max_hp, mob_template.level(), sharers, shares,
      reward_modifiers_ == nullptr ? 0 : reward_modifiers_->party_exp_rate);
  for (const reward::ExpShare& share : std::span(shares).first(share_count)) {
    if (user::User* user = user_pool_.Find(share.character_id)) {
      static_cast<void>(user->stat().GainMobExp(
          share.exp, share.party_bonus_exp, share.character_id == last_hitter));
      if (share.character_id == last_hitter) {
        user->inner_ability().GainMobHonorExp(mob_template.level(),
                                              mob_template.boss() != 0);
      }
    }
  }
}

void Field::StartReviveWait(const ObjectId revive_id,
                            const wz::MobTemplate& dead,
                            const FieldClock::time_point now) {
  mob::Mob* revive =
      revive_id == 0 ? nullptr : pools_->mob_pool.Find(revive_id);
  if (revive == nullptr) {
    return;
  }
  revive->set_active_at(
      now + std::chrono::milliseconds(std::max(dead.die1_duration(), 0)));
  QueueMobHpTagOnEnter(*revive, now);
}

void Field::ApplyDeathBuff(const wz::MobTemplate& dead,
                           const FieldClock::time_point now) {
  const int32_t item_id = dead.death_buff_item();
  if (item_id == 0) {
    return;
  }
  size_t buffed = 0;
  for (user::User* user : user_pool_.users()) {
    if (!user->dead() &&
        user->item_use().ApplyStatChangeItemEffect(item_id, now)) {
      ++buffed;
    }
  }
  util::LogInfo("[Field {}] mob {} died: death buff {} given to {} users",
                field_id(), dead.template_id(), item_id, buffed);
}

std::optional<ObjectId> Field::SpawnMob(const int32_t template_id,
                                        const int32_t x, const int32_t y,
                                        const mob::MobAppearType appear) {
  return SpawnMobWithAppearOption(template_id, x, y, appear, 0, 0);
}

std::optional<ObjectId> Field::SpawnMobWithMaxHp(
    const int32_t template_id, const int32_t x, const int32_t y,
    const mob::MobAppearType appear, const int64_t max_hp) {
  return SpawnMobWithAppearOption(template_id, x, y, appear, max_hp, 0, {});
}

std::optional<ObjectId> Field::SpawnMobWithMaxHp(
    const int32_t template_id, const int32_t x, const int32_t y,
    const mob::MobAppearType appear, const int64_t max_hp,
    const mob::MobSpawnTraits& traits) {
  return SpawnMobWithAppearOption(template_id, x, y, appear, max_hp, 0, traits);
}

std::optional<ObjectId> Field::SpawnMobWithAppearOption(
    const int32_t template_id, const int32_t x, const int32_t y,
    const mob::MobAppearType appear, const int64_t max_hp,
    const int32_t appear_option) {
  return SpawnMobWithAppearOption(template_id, x, y, appear, max_hp,
                                  appear_option, {});
}

std::optional<ObjectId> Field::SpawnMobWithAppearOption(
    const int32_t template_id, const int32_t x, const int32_t y,
    const mob::MobAppearType appear, const int64_t max_hp,
    const int32_t appear_option, const mob::MobSpawnTraits& traits,
    const int64_t carried_hp) {
  const FieldClock::time_point now = FieldClock::now();
  const MobActionScope scope(*this, now);
  const wz::MobTemplate* mob_template =
      max_hp <= 0 ? wz::MobInfo::Get().GetMobTemplate(template_id)
                  : pools_->mob_pool.ChannelTemplateOf(template_id);
  if (mob_template == nullptr || !std::in_range<int16_t>(x) ||
      !std::in_range<int16_t>(y)) {
    return std::nullopt;
  }
  const std::optional<FootholdPoint> floor =
      foothold_index_.GetFootholdUnderneath(x, y);
  if (!floor || pools_->mob_pool.size() >= kMaxSpawnedMobsPerField) {
    return std::nullopt;
  }
  const mob::MobSpawn spawn{.x = static_cast<int16_t>(x),
                            .y = static_cast<int16_t>(floor->y),
                            .foothold = static_cast<int16_t>(floor->foothold),
                            .flip = traits.flip};
  ObjectId id = 0;
  if (max_hp <= 0 && carried_hp <= 0 && traits == mob::MobSpawnTraits{}) {
    id = pools_->mob_pool.SpawnAt(*mob_template, spawn, appear, appear_option,
                                  user_pool_);
  } else {
    const std::shared_ptr<const wz::MobTemplate> owned =
        max_hp > 0 ? mob::MakeOwnedMobTemplate(
                         mob_template->WithCombatStats(
                             mob_template->level(), max_hp, mob_template->exp(),
                             mob_template->pd_rate(), mob_template->md_rate()),
                         {})
                   : nullptr;
    mob::Mob mob(owned != nullptr ? *owned : *mob_template, spawn, kNoMobGen);
    if (owned != nullptr) {
      mob.SetOwnedTemplate(owned);
    }
    mob.set_appear_option(appear_option);
    mob.ApplySpawnTraits(traits);
    mob.SetCarriedSpawnHp(carried_hp);
    id = pools_->mob_pool.SpawnPrepared(std::move(mob), appear, user_pool_);
  }
  if (id == 0) {
    return std::nullopt;
  }
  if (mob::Mob* spawned = pools_->mob_pool.Find(id)) {
    if (appear_option > 0 && IsEffectMobAppear(appear)) {
      spawned->set_active_at(now + std::chrono::milliseconds(appear_option));
    }
    QueueMobHpTagOnEnter(*spawned, now);
  }
  return id;
}

std::optional<ObjectId> Field::SpawnMobAtLevel(const int32_t template_id,
                                               const int32_t x, const int32_t y,
                                               const mob::MobAppearType appear,
                                               const int64_t max_hp,
                                               const int32_t level) {
  const wz::MobTemplate* base = wz::MobInfo::Get().GetMobTemplate(template_id);
  std::shared_ptr<const wz::MobTemplate> owned =
      base != nullptr
          ? mob::ScaleChangeableMob(
                *base, level, FieldSpawnScaleModifiers(pools_->mob_pool), false)
          : nullptr;
  if (owned == nullptr) {
    return SpawnMobWithMaxHp(template_id, x, y, appear, max_hp);
  }
  if (max_hp > 0) {
    owned = mob::MakeOwnedMobTemplate(
        owned->WithCombatStats(owned->level(), max_hp, owned->exp(),
                               owned->pd_rate(), owned->md_rate()),
        {});
  }
  const FieldClock::time_point now = FieldClock::now();
  const MobActionScope scope(*this, now);
  if (!std::in_range<int16_t>(x) || !std::in_range<int16_t>(y)) {
    return std::nullopt;
  }
  const std::optional<FootholdPoint> floor =
      foothold_index_.GetFootholdUnderneath(x, y);
  if (!floor || pools_->mob_pool.size() >= kMaxSpawnedMobsPerField) {
    return std::nullopt;
  }
  const mob::MobSpawn spawn{.x = static_cast<int16_t>(x),
                            .y = static_cast<int16_t>(floor->y),
                            .foothold = static_cast<int16_t>(floor->foothold),
                            .flip = false};
  mob::Mob mob(*owned, spawn, kNoMobGen);
  mob.SetOwnedTemplate(std::move(owned));
  const ObjectId id =
      pools_->mob_pool.SpawnPrepared(std::move(mob), appear, user_pool_);
  if (id == 0) {
    return std::nullopt;
  }
  if (mob::Mob* spawned = pools_->mob_pool.Find(id)) {
    QueueMobHpTagOnEnter(*spawned, now);
  }
  return id;
}

size_t Field::SpawnSummons(const ObjectId caster, const mob::MobSkillPlan& plan,
                           const std::span<ObjectId> spawned_ids) {
  // summonEffect >= 0 is an Effect/Summon.img effect CMob::Init plays
  const mob::MobAppearType appear =
      plan.summon_effect >= 0 && std::in_range<int8_t>(plan.summon_effect)
          ? static_cast<mob::MobAppearType>(plan.summon_effect)
          : mob::MobAppearType::kRegen;
  size_t spawned = 0;
  for (const mob::MobSkillPlanSummon& summon : plan.summon_list()) {
    const wz::MobTemplate* summon_template =
        wz::MobInfo::Get().GetMobTemplate(summon.template_id);
    if (summon_template == nullptr ||
        pools_->mob_pool.size() >= kMaxSpawnedMobsPerField) {
      continue;
    }
    std::optional<mob::MobSpawn> placed =
        PlaceMobSkillSummon(foothold_index_, *summon_template, summon);
    if (placed && summon.fixed_facing) {
      placed->flip = !summon.fixed_facing_left;
    }
    if (!placed) {
      util::LogDebug(
          "[Field {}] summon {} of mob {} has no place at ({}, {}), nor at y "
          "{} from x {}",
          field_id(), summon.template_id, caster, summon.x, summon.y,
          summon.fallback_y, summon.fallback_x);
      continue;
    }
    const ObjectId id = pools_->mob_pool.SpawnSummoned(
        *summon_template, *placed, appear, caster, plan.link_hp, user_pool_);
    if (id == 0) {
      continue;
    }
    if (const mob::Mob* spawned = pools_->mob_pool.Find(id)) {
      QueueMobHpTagOnEnter(*spawned, FieldClock::now());
    }
    if (spawned < spawned_ids.size()) {
      spawned_ids[spawned] = id;
    }
    ++spawned;
  }
  return spawned;
}

void Field::RemoveMobFromPool(const ObjectId mob_id,
                              const mob::MobLeaveType leave,
                              const FieldClock::time_point now) {
  if (const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
      mob != nullptr && !mob::IsSeperateSoulDummy(*mob)) {
    if (leave == mob::MobLeaveType::kSelfDestruct) {
      RecordSelfDestruct(*mob, now);
    }
    if (Encounter* encounter = running_encounter()) {
      EncounterContext context(*instance_, now);
      encounter->OnMobRemoved(context, *mob, field_id());
    }
    ReleaseExchangeSummon(*mob, now);
  }
  if (mob_attack_guard_ != nullptr) {
    mob_attack_guard_->Forget(mob_id);
  }
  EndStalkingChase(mob_id);
  pools_->mob_pool.Remove(mob_id, leave, now, user_pool_);
  if (!pools_->escorts.empty()) {
    RefreshEscortDeadline();
  }
  FreeVampDeathByChalice(mob_id);
  pools_->affected_area_pool.RemoveOwnedByMob(mob_id, user_pool_);
  pools_->pending_mob_teleports.Forget(mob_id);
  ForgetMobScreenDamages(mob_id);
  ForgetMobAreaAttacks(mob_id);
  ForgetMobCallSkills(mob_id);
}

void Field::SleepForExchangeSummons(const ObjectId caster,
                                    const std::span<const ObjectId> summons,
                                    const FieldClock::time_point now) {
  mob::Mob* mob = pools_->mob_pool.Find(caster);
  if (mob == nullptr || mob->dead() || summons.empty()) {
    return;
  }
  const bool was_sleeping = !mob->exchange_summons().empty();
  if (mob->AddExchangeSummons(summons) == 0) {
    return;
  }
  if (!was_sleeping) {
    ++exchange_sleepers_;
  }
  mob::MobTemporaryStatEntry sleep{.stat = mob::MobStatFlag::kExchangeAttack,
                                   .value = 0,
                                   .reason = 0,
                                   .expire = mob::kIndefiniteMobStatExpiry,
                                   .extra = {}};
  sleep.extra[0] = mob::kExchangeAttackSleeping;
  static_cast<void>(SetMobTemporaryStat(caster, std::span(&sleep, 1), now));
}

void Field::ReleaseExchangeSummon(const mob::Mob& summon,
                                  const FieldClock::time_point now) {
  if (exchange_sleepers_ == 0 || summon.summoner() == 0) {
    return;
  }
  const ObjectId caster_id = summon.summoner();
  mob::Mob* caster = pools_->mob_pool.Find(caster_id);
  if (caster == nullptr || !caster->ForgetExchangeSummon(summon.object_id()) ||
      !caster->exchange_summons().empty()) {
    return;
  }
  --exchange_sleepers_;
  mob::MobStatFlags wake;
  wake.Set(mob::MobStatFlag::kExchangeAttack);
  static_cast<void>(ResetMobTemporaryStat(caster_id, wake, now));
}

void Field::WakeStaleExchangeSleepers(const FieldClock::time_point now) {
  if (exchange_sleepers_ == 0) {
    return;
  }
  std::array<ObjectId, constants::kMaxExchangeSleepersPerTick> wake{};
  size_t wake_count = 0;
  size_t sleepers = 0;
  for (mob::Mob& mob : pools_->mob_pool.mutable_mobs()) {
    if (mob.exchange_summons().empty()) {
      continue;
    }
    std::array<uint32_t, constants::kMaxExchangeSummons> gone{};
    size_t gone_count = 0;
    for (const uint32_t summon : mob.exchange_summons()) {
      const mob::Mob* alive = pools_->mob_pool.Find(summon);
      if (alive == nullptr || alive->dead()) {
        gone[gone_count++] = summon;
      }
    }
    const bool all_gone = gone_count == mob.exchange_summons().size();
    if (all_gone && wake_count == wake.size()) {
      ++sleepers;
      continue;
    }
    for (const uint32_t summon : std::span(gone).first(gone_count)) {
      static_cast<void>(mob.ForgetExchangeSummon(summon));
    }
    if (all_gone) {
      wake[wake_count++] = mob.object_id();
    } else {
      ++sleepers;
    }
  }
  exchange_sleepers_ = sleepers;
  mob::MobStatFlags flags;
  flags.Set(mob::MobStatFlag::kExchangeAttack);
  for (const ObjectId id : std::span(wake).first(wake_count)) {
    static_cast<void>(ResetMobTemporaryStat(id, flags, now));
  }
}

void Field::ApplyAfterDeadSkills(const ObjectId mob_id,
                                 const FieldClock::time_point now) {
  for (size_t index = 0; index < constants::kMaxMobSkillSlots; ++index) {
    const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
    if (mob == nullptr) {
      return;
    }
    const std::span<const wz::MobSkillInfo> skills =
        mob->mob_template().skills();
    if (index >= skills.size()) {
      return;
    }
    const wz::MobSkillInfo& entry = skills[index];
    if (entry.after_dead == 0 ||
        mob::GetMobSkillFamily(entry.skill) != mob::MobSkillFamily::kSummon) {
      continue;
    }
    constexpr bool kAfterDeadAllowsFieldScriptLevels = false;
    const std::optional<mob::MobSkillSlot> slot = mob::MakeMobSkillSlot(
        mob->mob_template(), index, kAfterDeadAllowsFieldScriptLevels);
    if (!slot.has_value()) {
      continue;
    }
    if (Encounter* encounter = running_encounter()) {
      EncounterContext context(*instance_, now);
      if (!encounter->AllowAfterDeadSkill(context, *mob, field_id(),
                                          slot->skill, slot->level)) {
        util::LogDebug(
            "[Field {}] mob {} ({}) afterDead {} level {} held by the "
            "encounter",
            field_id(), mob_id, mob->template_id(), slot->skill, slot->level);
        continue;
      }
      mob = pools_->mob_pool.Find(mob_id);
      if (mob == nullptr) {
        return;
      }
    }
    const mob::MobSkillCast cast{.slot = *slot,
                                 .left = mob->facing_left(),
                                 .x = mob->x(),
                                 .y = mob->y()};
    const mob::MobSkillPlan plan =
        mob::PlanMobSkill(*mob, cast, mob::MobSkillTargets{}, rng());
    static_cast<void>(SpawnSummons(0, plan));
  }
}

void Field::ExpireMob(const ObjectId mob_id, const FieldClock::time_point now) {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  if (mob->remove_leave() == mob::MobLeaveType::kSelfDestruct) {
    static_cast<void>(RemoveMob(mob_id, mob::MobLeaveType::kSelfDestruct, now));
    return;
  }
  // removeAfter is a death with revives, but no killer and no reward
  HandleMobDeath(mob_id,
                 mob::MobDeathEvent{.last_hitter = 0,
                                    .source = mob::MobDamageSource::kExpired,
                                    .dealt = 0},
                 now, false);
}

bool Field::RemoveMob(const ObjectId mob_id, const mob::MobLeaveType leave,
                      const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  if (pools_->mob_pool.Find(mob_id) == nullptr) {
    return false;
  }
  RemoveMobFromPool(mob_id, leave, now);
  return true;
}

size_t Field::RemoveMobs(const int32_t template_id,
                         const mob::MobLeaveType leave,
                         const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  std::vector<ObjectId> ids;
  ids.reserve(pools_->mob_pool.size());
  for (const mob::Mob& mob : pools_->mob_pool.mobs()) {
    if (template_id == 0 || mob.template_id() == template_id) {
      ids.push_back(mob.object_id());
    }
  }
  for (const ObjectId id : ids) {
    RemoveMobFromPool(id, leave, now);
  }
  return ids.size();
}

void Field::RunMobAction(const mob::MobAction& action,
                         const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  if (!pools_->mob_actions.Push(action)) {
    pools_->mob_actions.NoteRefused(action.behavior);
  }
}

void Field::SetClock(const int32_t seconds, const FieldClock::time_point now) {
  if (seconds <= 0) {
    ClearClock();
    return;
  }
  clock_end_ = now + std::chrono::seconds(seconds);
  user_pool_.Broadcast(net::packets::field::Clock(seconds), nullptr);
}

void Field::ClearClock() {
  if (!clock_end_) {
    return;
  }
  clock_end_.reset();
  user_pool_.Broadcast(net::packets::field::DestroyClock(), nullptr);
}

void Field::ShowInstanceClock(const FieldClock::time_point now) {
  if (clock_end_ || instance_ == nullptr || empty()) {
    return;
  }
  const std::optional<FieldClock::time_point> end =
      instance_->clock_end_in(field_id());
  if (!end || *end <= now) {
    return;
  }
  user_pool_.Broadcast(
      net::packets::field::Clock(static_cast<int32_t>(
          std::chrono::ceil<std::chrono::seconds>(*end - now).count())),
      nullptr);
}

std::optional<FieldClock::time_point> Field::ClockEnd() const {
  if (clock_end_) {
    return clock_end_;
  }
  return instance_ != nullptr ? instance_->clock_end_in(field_id())
                              : std::nullopt;
}

bool Field::OnMobSelfDestruct(const user::User& user, const ObjectId mob_id,
                              const FieldClock::time_point now) {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || user.dead() ||
      !mob->mob_template().has_self_destruction() ||
      !mob->mob_template().first_self_destruction()) {
    return false;
  }
  const user::FieldPosition& at = user.position();
  if (std::abs(at.x - mob->x()) > constants::kMobSelfDestructRangeX ||
      std::abs(at.y - mob->y()) > constants::kMobSelfDestructRangeY) {
    return false;
  }
  return RemoveMob(mob_id, mob::MobLeaveType::kSelfDestruct, now);
}

bool Field::OnMobSelfDestructCollisionGroup(const ObjectId mob_id,
                                            const ObjectId other_mob_id,
                                            const FieldClock::time_point now) {
  if (mob_id == other_mob_id) {
    return false;
  }
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  const mob::Mob* other = pools_->mob_pool.Find(other_mob_id);
  if (mob == nullptr || other == nullptr || mob->dead() || other->dead() ||
      !mob->mob_template().has_self_destruction() ||
      !other->mob_template().has_self_destruction()) {
    return false;
  }
  const int32_t group = mob->mob_template().self_destruction_collision_group();
  const int32_t other_group =
      other->mob_template().self_destruction_collision_group();
  if (group == 0 || other_group == 0 || group == other_group ||
      std::abs(mob->x() - other->x()) > constants::kMobCollisionGroupRangeX ||
      std::abs(mob->y() - other->y()) > constants::kMobCollisionGroupRangeY) {
    return false;
  }
  if (!RemoveMob(mob_id, mob::MobLeaveType::kSelfDestruct, now)) {
    return false;
  }
  if (pools_->mob_pool.Find(other_mob_id) != nullptr) {
    static_cast<void>(
        RemoveMob(other_mob_id, mob::MobLeaveType::kSelfDestruct, now));
  }
  return true;
}

bool Field::OnMobAfterDead(const user::User& controller, const ObjectId mob_id,
                           const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() ||
      mob->controller() != controller.character_id() ||
      !mob::HasAfterDeadAttack(mob->mob_template())) {
    return false;
  }
  HandleMobDeath(mob_id,
                 mob::MobDeathEvent{.last_hitter = 0,
                                    .source = mob::MobDamageSource::kExpired,
                                    .dealt = 0},
                 now, false);
  return true;
}

bool Field::OnMobDamageShareInfo(const user::User& user, const ObjectId mob_id,
                                 const bool inside,
                                 const FieldClock::time_point now) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  mob::DamageSharingInfo* sharing = mob == nullptr || mob->dead()
                                        ? nullptr
                                        : mob->mutable_damage_sharing_info();
  if (sharing == nullptr ||
      now > sharing->end() + constants::kDamageShareReportGrace) {
    return false;
  }
  const mob::DamageShareReport report =
      sharing->Report(user.character_id(), inside, now);
  user.socket().SendPacket(
      net::packets::mob_pool::MobDamageShareInfoToLocal(mob_id, report));
  if (report.count_changed) {
    SendDamageShareCount(*mob, user.character_id());
  }
  return report.accepted;
}

void Field::SendDamageShareCount(const mob::Mob& mob,
                                 const uint32_t reporter) const {
  const mob::DamageSharingInfo* sharing = mob.damage_sharing_info();
  if (sharing == nullptr) {
    return;
  }
  const net::OutPacket packet =
      net::packets::mob_pool::MobDamageShareInfoToRemote(
          mob.object_id(), sharing->inside_count());
  const user::User* first = nullptr;
  size_t recipients = 0;
  for (const mob::DamageSharingInfo::Share& share : sharing->shares()) {
    const user::User* member = share.inside && share.character_id != reporter
                                   ? user_pool_.Find(share.character_id)
                                   : nullptr;
    if (member != nullptr) {
      member->socket().SendBroadcastPacket(packet);
      first = first == nullptr ? member : first;
      ++recipients;
    }
  }
  if (first != nullptr) {
    first->socket().LogBroadcast(packet, recipients);
  }
}

bool Field::OnMobHitByMob(const ObjectId attacker_id, const ObjectId target_id,
                          const FieldClock::time_point now) {
  const mob::Mob* attacker = pools_->mob_pool.Find(attacker_id);
  mob::Mob* target = pools_->mob_pool.Find(target_id);
  if (attacker == nullptr || target == nullptr || attacker == target ||
      attacker->dead() || target->dead()) {
    return false;
  }
  const wz::MobTemplate& attacker_template = attacker->mob_template();
  const wz::MobTemplate& target_template = target->mob_template();
  if (attacker_template.damaged_by_mob() != 0 ||
      attacker_template.ally_mob() != 0 ||
      IsEscortMobTemplate(attacker_template) ||
      IsEscortMobTemplate(target_template) ||
      !IsDamagedByMobTemplate(target_template, attacker->template_id()) ||
      !MobsWithin(*attacker, *target, constants::kMobTouchMobRangeX,
                  constants::kMobTouchMobRangeY) ||
      now < target->last_hit_by_mob() + (constants::kMobTouchMobInterval -
                                         constants::kMobHitByMobSlack)) {
    return false;
  }
  target->set_last_hit_by_mob(now);
  const int32_t damage = RollMobDamageForMvM(attacker_template, target_template,
                                             false, NextMobHitRandom(rng()));
  const MobDamageOutcome outcome = DamageMob(
      target_id,
      MobDamageRequest{.amount = damage, .source = mob::MobDamageSource::kMob},
      now);
  if (!outcome.applied || outcome.gated || outcome.killed) {
    return outcome.applied;
  }
  if (const mob::Mob* damaged = pools_->mob_pool.Find(target_id);
      damaged != nullptr && !damaged->dead()) {
    user_pool_.Broadcast(net::packets::mob_pool::MobDamaged(
        *damaged, util::ClampToInt32(outcome.dealt)));
  }
  return true;
}

bool Field::OnMobAttackMob(const user::User& user,
                           const MobAttackMobRequest& request,
                           const FieldClock::time_point now) {
  const mob::Mob* attacker = pools_->mob_pool.Find(request.attacker);
  mob::Mob* target = pools_->mob_pool.Find(request.target);
  if (attacker == nullptr || target == nullptr || attacker == target ||
      attacker->dead() || target->dead() ||
      request.attack < kMobBodyTouchAttack) {
    return false;
  }
  const wz::MobTemplate& attacker_template = attacker->mob_template();
  const wz::MobTemplate& target_template = target->mob_template();
  const bool hostile =
      request.minion
          ? mob::IsMinionTemplate(attacker->template_id()) &&
                mob::IsMinionTemplate(target->template_id())
          : AreHostileMobTemplates(attacker_template, target_template);
  const std::chrono::milliseconds interval =
      IsEscortMobTemplate(target_template) ? constants::kMobAttackEscortInterval
                                           : constants::kMobAttackMobInterval;
  if (!hostile ||
      (request.attack >= 0 && static_cast<size_t>(request.attack) >=
                                  attacker_template.attacks().size()) ||
      !MobsWithin(*attacker, *target, constants::kMobAttackMobRangeX,
                  constants::kMobAttackMobRangeY) ||
      now < target->last_hit_by_mob() +
                (interval - constants::kMobHitByMobSlack)) {
    return false;
  }
  target->set_last_hit_by_mob(now);
  const bool magic = IsMagicMobAttack(attacker_template, request.attack);
  int32_t damage = 0;
  if (request.minion) {
    damage = RollMobDamageForMvM(attacker_template, target_template, magic,
                                 NextMobHitRandom(rng()));
  } else {
    const int32_t max_damage =
        MaxMobDamageForMvM(attacker_template, target_template, magic);
    if (request.damage > max_damage) {
      util::LogDebug(
          "[Field {}] {} sent mob {} hitting mob {} for {}, capped at {}",
          field_id(), user.character_id(), request.attacker, request.target,
          request.damage, max_damage);
    }
    damage = std::clamp(request.damage, 1, max_damage);
  }
  const int32_t attacker_template_id = attacker->template_id();
  const bool shows_hp = target_template.damaged_by_mob() != 0 ||
                        mob::IsMinionTemplate(target->template_id());
  const MobDamageOutcome outcome = DamageMob(
      request.target,
      MobDamageRequest{.amount = damage, .source = mob::MobDamageSource::kMob},
      now);
  if (!outcome.applied || outcome.gated || outcome.killed) {
    return outcome.applied;
  }
  const mob::Mob* damaged = pools_->mob_pool.Find(request.target);
  if (damaged == nullptr || damaged->dead()) {
    return true;
  }
  const int32_t dealt = util::ClampToInt32(outcome.dealt);
  user_pool_.Broadcast(net::packets::mob_pool::MobAttackedByMob(
                           request.target, request.attack, dealt,
                           attacker_template_id, request.left),
                       request.minion ? nullptr : &user);
  if (shows_hp) {
    user_pool_.Broadcast(net::packets::mob_pool::MobDamaged(
        *damaged, dealt, net::packets::mob_pool::MobDamagedType::kHpOnly));
  }
  return true;
}

bool Field::OnMobExplosionStart(user::User& user, const ObjectId mob_id,
                                const uint32_t character_id,
                                const int32_t skill_id) {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (character_id != user.character_id() || skill_id < 0 || mob == nullptr ||
      mob->dead()) {
    return false;
  }
  skill::SkillEventData data;
  data.subject_skill_id = skill_id;
  data.mob_explosion_start = {
      .mob_id = mob_id, .skill_id = skill_id, .accepted = false};
  skill::RunSkillEvents(user, skill::SkillEvent::kMobExplosionStart, data);
  return data.mob_explosion_start.accepted;
}

size_t Field::CountMobs(const int32_t template_id) const {
  if (template_id == 0) {
    return pools_->mob_pool.size() -
           std::min(pools_->mob_pool.seperate_souls().dummy_count(),
                    pools_->mob_pool.size());
  }
  return static_cast<size_t>(std::ranges::count_if(
      pools_->mob_pool.mobs(), [template_id](const mob::Mob& m) {
        return m.template_id() == template_id && !m.dead() &&
               !mob::IsSeperateSoulDummy(m);
      }));
}

size_t Field::RemoveMobs(const FieldClock::time_point now) {
  std::vector<ObjectId> ids;
  ids.reserve(pools_->mob_pool.size());
  for (const mob::Mob& mob : pools_->mob_pool.mobs()) {
    ids.push_back(mob.object_id());
  }
  for (const ObjectId id : ids) {
    RemoveMobFromPool(id, mob::MobLeaveType::kRemove, now);
  }
  return ids.size();
}

void Field::OnUserHitByMob(user::User& user, const combat::HitRequest& hit,
                           const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  // The client drew CalcDamage +0x40 for every CP 111 it sent
  const combat::HitReplay replay = user.combat().ReplayMobHit(hit, now);
  bool guarded_cast = false;
  if (hit.by_mob()) {
    const mob::Mob* attacker = pools_->mob_pool.Find(hit.mob_id);
    const bool guarded = attacker != nullptr
                             ? attacker->geometry() != nullptr
                             : mob::FindMobGeometry(hit.template_id) != nullptr;
    if (guarded) {
      if (attacker == nullptr || attacker->dead() ||
          attacker->template_id() != hit.template_id) {
        return;
      }
      if (hit.attack_index < 0) {
        if (attacker->mob_template().body_attack() == 0) {
          return;
        }
      } else if (mob_attack_guard_ == nullptr ||
                 !mob_attack_guard_->TakeHit(*attacker, hit.attack_index, user,
                                             *this, now)) {
        return;
      } else {
        guarded_cast = true;
      }
    }
  }
  if (user.dead()) {
    return;
  }
  if (IgnoresRefusedMobAttack(user, hit, now)) {
    return;
  }
  if (hit.attack_index == combat::kHitByObstacleAtom) {
    OnUserHitByObtacleAtom(user, hit, now);
    return;
  }
  if (hit.attack_index == combat::kHitByOnekill) {
    OnUserHitByOnekill(user, hit, now);
    return;
  }
  if (hit.attack_index == combat::kHitBySkillObject) {
    OnUserHitBySkillObject(user, hit, now);
    return;
  }
  if (hit.attack_index == combat::kHitByHekatonFieldSkill) {
    RefuseUnsourcedHit(user, hit, "index -7 has no creator here", now);
    return;
  }
  if (hit.attack_index == combat::kHitByClientTick &&
      hit.tick_source ==
          std::to_underlying(combat::ClientTickSource::kMobSkill211Area)) {
    OnUserInDebuffArea(user, hit, now);
    return;
  }
  if (hit.attack_index == combat::kHitByClientTick &&
      hit.tick_source ==
          std::to_underlying(
              combat::ClientTickSource::kMobAffectedAreaSkill221Or222)) {
    RefuseUnsourcedHit(user, hit, "tick source 6 has no creator here", now);
    return;
  }
  if (hit.damage < kMissDamage) {
    util::LogWarn("[Field {}] {} hit refused: damage {} (index {})", field_id(),
                  user.character_id(), hit.damage, hit.attack_index);
    return;
  }
  if (hit.damage <= 0) {
    if (hit.by_mob()) {
      const bool matched = replay.verdict == combat::HitReplayVerdict::kMatched;
      const bool guard_replayed = matched && replay.guard;
      // A hit whose randoms were never drawn takes a named evasion as the roll
      const bool add_evasion_rolled = replay.add_evasion_rolled.value_or(
          hit.damage == kMissDamage && hit.evasion_skill_id != 0);
      game::skill::SkillEventData missed;
      missed.mob_hit_missed = {.mob_id = hit.mob_id,
                               .damage = hit.damage,
                               .page_guard = hit.page_guard,
                               .guard = hit.guard,
                               .guard_replayed = guard_replayed,
                               .update_time = hit.update_time,
                               .evasion_skill_id = hit.evasion_skill_id,
                               .add_evasion_rolled = add_evasion_rolled};
      game::skill::RunSkillEvents(user, game::skill::SkillEvent::kMobHitMissed,
                                  missed);
    }
    if (hit.attack_index != combat::kHitBySkillObject &&
        user.combat().TakeRemoteRelay(now, false)) {
      // Viewers show the evasion skill's effect, so only a learned one goes
      combat::HitRequest relayed = hit;
      if (!user.skills().GetLearnedSkill(hit.evasion_skill_id).learned()) {
        relayed.evasion_skill_id = 0;
      }
      user_pool_.BroadcastCoalesced(
          net::packets::user_remote::UserHit(user.character_id(), relayed,
                                             relayed.damage,
                                             GetRemoteHitStanceSkill(user)),
          &user);
    }
    return;
  }
  int64_t max_damage = user.stat().basic_stat().mhp;
  if (hit.attack_index == combat::kHitByHekatonFieldSkill) {
    const auto skill_id = static_cast<int32_t>(hit.field_object_id);
    const wz::HekatonFieldSkillEntry* skill =
        wz::FieldSkillInfo::Get().Find(skill_id);
    if (skill == nullptr) {
      util::LogWarn("[Field {}] {} hit by unknown field skill {} for {}",
                    field_id(), user.character_id(), skill_id, hit.damage);
    } else {
      max_damage = wz::MaxFieldSkillDamage(*skill, max_damage);
    }
    if (Encounter* encounter = running_encounter()) {
      EncounterContext context(*instance_, now);
      encounter->OnUserFieldSkillHit(context, user.character_id(), field_id(),
                                     skill_id);
    }
  }
  bool relay = hit.attack_index != combat::kHitBySkillObject;
  bool mob_in_reach = true;
  if (hit.by_mob()) {
    const mob::Mob* mob = pools_->mob_pool.Find(hit.mob_id);
    const wz::MobTemplate* mob_template =
        pools_->mob_pool.HitTemplateOf(mob, hit.template_id);
    const auto in_attack_range = [&](const mob::Mob& attacker) {
      const std::span<const wz::MobAttackInfo> attacks =
          attacker.mob_template().attacks();
      if (hit.attack_index < 0 ||
          std::cmp_greater_equal(hit.attack_index, attacks.size())) {
        return false;
      }
      const wz::MobAttackRange& range =
          attacks[static_cast<size_t>(hit.attack_index)].range;
      if (range.left >= range.right || range.top >= range.bottom) {
        return false;
      }
      return mob::PlaceMobBody(attacker, {.left = range.left,
                                          .top = range.top,
                                          .right = range.right,
                                          .bottom = range.bottom})
          .Contains(user.position().x, user.position().y);
    };
    const auto in_hit_range = [&](const mob::Mob& attacker) {
      const FieldPoint at = mob::GetMobTargetPoint(
          attacker, {.x = user.position().x, .y = user.position().y});
      return (std::abs(at.x - user.position().x) <= constants::kHitRangeX &&
              std::abs(at.y - user.position().y) <= constants::kHitRangeY) ||
             in_attack_range(attacker);
    };
    if (mob_template == nullptr ||
        (!guarded_cast && mob != nullptr && !mob->dead() &&
         (mob->template_id() != hit.template_id || !in_hit_range(*mob)))) {
      util::LogWarn(
          "[Field {}] {} hit by mob {} ({}) for {} not relayed: the mob is {} "
          "at ({}, {}), the user at ({}, {})",
          field_id(), user.character_id(), hit.mob_id, hit.template_id,
          hit.damage, mob == nullptr ? 0 : mob->template_id(),
          mob == nullptr ? 0 : mob->x(), mob == nullptr ? 0 : mob->y(),
          user.position().x, user.position().y);
      relay = false;
      mob_in_reach = false;
    }
    if (mob_template != nullptr) {
      max_damage = combat::GetMaxMobDamage(*mob_template, hit.attack_index);
    }
  }
  // Applied even above the bound, since the client already took the HP
  const bool verified =
      replay.verdict != combat::HitReplayVerdict::kNotReplayed &&
      replay.verdict != combat::HitReplayVerdict::kLost;
  if (!verified && hit.damage > max_damage) {
    util::LogWarn("[Field {}] {} hit for {} above the bound {} (index {})",
                  field_id(), user.character_id(), hit.damage, max_damage,
                  hit.attack_index);
  }
  std::optional<int32_t> obstacle_damage;
  if (hit.attack_index == combat::kHitByObstacle) {
    obstacle_damage = TakeFireBombTickDamage(user, hit, now);
    if (!obstacle_damage) {
      return;
    }
  }
  std::optional<combat::MobHitLoss> tick_loss;
  if (hit.attack_index == combat::kHitByClientTick) {
    if (!CheckClientTickHit(user, hit, now)) {
      return;
    }
    tick_loss = ClientTickLoss(user, hit);
  }
  const int32_t hp_before_hit = user.character_data().character_stat().hp;
  const uint32_t hitting_mob = hit.by_mob() ? hit.mob_id : 0;
  if (tick_loss) {
    user.combat().OnMobHit(*tick_loss, hitting_mob);
  } else if (obstacle_damage && *obstacle_damage < hit.damage) {
    user.combat().OnHit(*obstacle_damage, 0, false, 0, hitting_mob);
  } else if (replay.loss) {
    user.combat().OnMobHit(*replay.loss, hitting_mob);
    if (replay.deadly) {
      DrainMpAfterDeadlyHit(user, hp_before_hit);
    }
  } else {
    user.combat().OnHit(hit.damage, 0, false, 0, hitting_mob);
  }
  if ((hit.attack_index == combat::kHitByObstacle ||
       hit.attack_index == combat::kHitByObstacleSelf) &&
      hit.obstacle != 0 && !user.dead()) {
    ApplyObstacleDisease(user, hit, now);
  }
  // A counter guard reflects 0, yet its client attacks back on its own
  const bool countered =
      verified ? replay.loss && replay.loss->counter
               : combat::IsCounterGuardSkill(hit.power_guard_skill_id);
  if (hit.by_mob() && mob_in_reach && (hit.reflect_damage > 0 || countered) &&
      !user.dead()) {
    game::skill::SkillEventData reflected;
    reflected.mob_hit_reflected = {
        .mob_id = hit.mob_id,
        .skill_id = hit.power_guard_skill_id,
        .damage = hit.reflect_damage,
        .hp_before_hit = hp_before_hit,
        .hit_damage =
            static_cast<int32_t>(std::min<int64_t>(hit.damage, max_damage)),
        .countered = !verified || !replay.loss || replay.loss->counter};
    game::skill::RunSkillEvents(user, game::skill::SkillEvent::kMobHitReflected,
                                reflected);
  }
  if (hit.by_mob() && relay && user.field() == this) {
    if (field_template().field_type() == constants::kDojangFieldType &&
        !user.dead() &&
        (replay.verdict == combat::HitReplayVerdict::kMatched ||
         replay.verdict == combat::HitReplayVerdict::kReduced)) {
      if (const mob::Mob* attacker = pools_->mob_pool.Find(hit.mob_id);
          attacker != nullptr && !attacker->dead() &&
          attacker->template_id() == hit.template_id) {
        AddDojangBossEnergy(user, hit.mob_id, constants::kDojangEnergyPerHit);
      }
    }
    RunSummonedAllyHits(
        user, hit.mob_id,
        static_cast<int32_t>(std::min<int64_t>(hit.damage, max_damage)));
  }
  if (relay && user.combat().TakeRemoteRelay(now, false)) {
    user_pool_.BroadcastCoalesced(
        net::packets::user_remote::UserHit(user.character_id(), hit,
                                           replay.RelayDamage(hit.damage),
                                           GetRemoteHitStanceSkill(user)),
        &user);
  }
  if ((hit.attack_index < 0 &&
       (hit.attack_index != constants::kMobBodyAttackIndex || !mob_in_reach)) ||
      user.dead()) {
    return;
  }
  if (const mob::Mob* attacker = pools_->mob_pool.Find(hit.mob_id);
      attacker != nullptr && !attacker->dead() &&
      attacker->template_id() == hit.template_id) {
    const std::span<const wz::MobAttackInfo> attacks =
        attacker->mob_template().attacks();
    const wz::MobAttackInfo* showing_attack =
        hit.attack_index >= 0 && std::cmp_less(hit.attack_index, attacks.size())
            ? &attacks[static_cast<size_t>(hit.attack_index)]
            : nullptr;
    if (showing_attack != nullptr &&
        !IsReportedMobAttackShowing(*attacker, hit.attack_index,
                                    *showing_attack, now)) {
      showing_attack = nullptr;
    }
    const int32_t attack_disease =
        showing_attack != nullptr ? showing_attack->disease : 0;
    const int32_t attack_disease_level =
        showing_attack != nullptr ? showing_attack->level : 0;
    mob::MobBehaviorContext context = MakeMobContext(*attacker, now);
    mob::OnAttackHitUser(*attacker, context,
                         mob::MobAttackHit{.character_id = user.character_id(),
                                           .attack_index = hit.attack_index,
                                           .damage = hit.damage});
    DouseFireBomb(user, attack_disease, attack_disease_level, now);
  } else if (hit.attack_index >= 0) {
    ApplyDepartedSelfDestructDisease(user, hit, now);
  }
}

void Field::OnUserHitByObtacleAtom(user::User& user,
                                   const combat::HitRequest& hit,
                                   const FieldClock::time_point now) {
  const std::optional<ObtacleAtomHit> atom = pools_->obtacle_atom_pool.TakeHit(
      hit.field_object_id, user.character_id(), now);
  if (!atom) {
    if (TakeHazardRefusalLog(now)) {
      util::LogWarn(
          "[Field {}] {} hit by obstacle atom {} for {} refused: not live or "
          "already reported",
          field_id(), user.character_id(), hit.field_object_id, hit.damage);
    }
    return;
  }
  const auto damage = static_cast<int32_t>(std::min<int64_t>(
      int64_t{atom->damage_r} * user.stat().basic_stat().mhp / util::kPercent,
      std::numeric_limits<int32_t>::max()));
  if (damage != hit.damage && TakeHazardRefusalLog(now)) {
    util::LogWarn(
        "[Field {}] {} obstacle atom {} hit for {}, the server's is {} ({}% of "
        "{})",
        field_id(), user.character_id(), hit.field_object_id, hit.damage,
        damage, atom->damage_r, user.stat().basic_stat().mhp);
  }
  user.combat().OnHit(damage);
  if (user.field() == this && user.combat().TakeRemoteRelay(now, false)) {
    combat::HitRequest relayed = hit;
    relayed.damage = damage;
    user_pool_.BroadcastCoalesced(
        net::packets::user_remote::UserHit(user.character_id(), relayed, damage,
                                           GetRemoteHitStanceSkill(user)),
        &user);
  }
  Encounter* encounter = running_encounter();
  if (encounter == nullptr || !instance_->IsMember(user.character_id())) {
    return;
  }
  EncounterContext context(*instance_, now);
  encounter->OnObtacleAtomHit(context, user.character_id(), field_id(),
                              atom->type);
}

void Field::ApplySkillObjectHit(user::User& user, const combat::HitRequest& hit,
                                const int32_t damage_percent,
                                const std::string_view source,
                                const FieldClock::time_point now) {
  const int32_t max_hp = user.stat().basic_stat().mhp;
  const auto damage = static_cast<int32_t>(std::clamp<int64_t>(
      ((int64_t{std::max(damage_percent, 0)} * max_hp) + util::kPercent - 1) /
          util::kPercent,
      0, std::numeric_limits<int32_t>::max()));
  if (damage != hit.damage && TakeHazardRefusalLog(now)) {
    util::LogWarn(
        "[Field {}] {} {} hit {}/{} for {}, the server's is {} ({}% of {})",
        field_id(), user.character_id(), source, hit.mob_skill_id,
        hit.mob_skill_level, hit.damage, damage, damage_percent, max_hp);
  }
  const int32_t hp_before = user.character_data().character_stat().hp;
  user.combat().OnHit(damage);
  if (user.character_data().character_stat().hp == hp_before) {
    user.stat().SendStatChanged(character::cs::kHp);
  }
  if (user.field() == this && user.combat().TakeRemoteRelay(now, true)) {
    combat::HitRequest relayed = hit;
    relayed.damage = damage;
    user_pool_.BroadcastCoalesced(
        net::packets::user_remote::UserHit(user.character_id(), relayed, damage,
                                           GetRemoteHitStanceSkill(user)),
        &user);
  }
}

void Field::RunSummonedAllyHits(const user::User& user, const ObjectId mob_id,
                                const int32_t damage) {
  struct AllyHitSummoned {
    uint32_t owner_id = 0;
    int32_t skill_id = 0;
    ObjectId id = 0;
  };
  std::array<AllyHitSummoned, constants::kMaxAllyHitSummoned> found{};
  size_t count = 0;
  const uint32_t party_id = user.party().party_members().party_id;
  for (const summoned::Summoned& placed : pools_->summoned_pool.summoned()) {
    if (count == found.size()) {
      break;
    }
    if (!skill::HasSkillEvent(placed.skill_id(),
                              skill::SkillEvent::kSummonedAllyHit)) {
      continue;
    }
    const user::User* owner = user_pool_.Find(placed.owner_id());
    const summoned::SummonedAttackInfo* info =
        summoned::GetSummonedAttackInfo(placed.skill_id());
    if (owner == nullptr || info == nullptr || !info->has_range ||
        (owner != &user &&
         (party_id == 0 ||
          owner->party().party_members().party_id != party_id))) {
      continue;
    }
    // The summon's lt / rb face left, mirrored for a summon facing right
    const int32_t left = placed.left() ? info->lt_x : -info->rb_x;
    const int32_t right = placed.left() ? info->rb_x : -info->lt_x;
    const int32_t dx = user.position().x - placed.x();
    const int32_t dy = user.position().y - placed.y();
    if (dx < left || dx > right || dy < info->lt_y || dy > info->rb_y) {
      continue;
    }
    found[count++] = {.owner_id = placed.owner_id(),
                      .skill_id = placed.skill_id(),
                      .id = placed.id()};
  }
  for (const AllyHitSummoned& ally : std::span(found).first(count)) {
    user::User* owner = user_pool_.Find(ally.owner_id);
    if (owner == nullptr || owner->field() != this) {
      continue;
    }
    skill::SkillEventData event;
    event.subject_skill_id = ally.skill_id;
    event.summoned_ally_hit = {.summoned_id = ally.id,
                               .character_id = user.character_id(),
                               .mob_id = mob_id,
                               .damage = damage};
    skill::RunSkillEvents(*owner, skill::SkillEvent::kSummonedAllyHit, event);
  }
}

bool Field::CheckClientTickHit(user::User& user, const combat::HitRequest& hit,
                               const FieldClock::time_point now) {
  if (IsMobAreaTickSource(hit.tick_source)) {
    return CheckMobAreaTickHit(user, hit, now);
  }
  if (hit.tick_source ==
      std::to_underlying(combat::ClientTickSource::kDarkTornado)) {
    return CheckDarkTornadoTickHit(user, hit, now);
  }
  if (hit.tick_source !=
      std::to_underlying(combat::ClientTickSource::kPoison)) {
    util::LogDebug("[Field {}] {} tick damage {} from source {}", field_id(),
                   user.character_id(), hit.damage, hit.tick_source);
    return true;
  }
  const stat::TemporaryStatEntry* poison =
      user.buffs().temporary_stats().Get(stat::CharacterTemporaryStat::kPoison);
  const FieldClock::time_point last = user.buffs().last_poison_tick();
  user.buffs().set_last_poison_tick(now);
  if (poison == nullptr ||
      !mob::IsMobSkillReason(poison->reason, mob::MobSkillId::kPoison)) {
    util::LogWarn("[Field {}] {} poison tick of {} with no mob skill poison",
                  field_id(), user.character_id(), hit.damage);
    return true;
  }
  const int32_t hp = user.character_data().character_stat().hp;
  const wz::MobSkillLevelData* poison_level =
      wz::SkillInfo::Get().GetMobSkillLevelData(
          mob::MobSkillIdValue(mob::MobSkillId::kPoison),
          mob::MobSkillReasonLevel(poison->reason));
  const mob::MobPoisonOption option =
      poison_level != nullptr ? mob::GetMobPoisonOption(*poison_level)
                              : mob::MobPoisonOption{};
  const int32_t cap = mob::GetMobPoisonTickCap(poison->value, option, hp,
                                               user.stat().basic_stat().mhp);
  if (hit.damage > cap) {
    util::LogWarn(
        "[Field {}] {} poison tick of {} above {} (n {}, HP {}, kill {})",
        field_id(), user.character_id(), hit.damage, cap, poison->value, hp,
        option.kill);
  }
  if (now - last <
      constants::kPoisonTickInterval - constants::kMobSkillCastSlack) {
    util::LogWarn(
        "[Field {}] {} poison tick {} ms after the last one", field_id(),
        user.character_id(),
        std::chrono::duration_cast<std::chrono::milliseconds>(now - last)
            .count());
  }
  return true;
}

bool Field::CheckMobAreaTickHit(const user::User& user,
                                const combat::HitRequest& hit,
                                const FieldClock::time_point now) {
  const int32_t skill = MobAreaTickSkill(hit);
  const int32_t level = MobAreaTickLevel(hit);
  const wz::MobSkillLevelData* data =
      wz::SkillInfo::Get().GetMobSkillLevelData(skill, level);
  const mob::MobSkillFamily family = mob::GetMobSkillFamily(skill);
  if (data == nullptr || (family != mob::MobSkillFamily::kAreaPoison &&
                          family != mob::MobSkillFamily::kAreaForce)) {
    util::LogWarn("[Field {}] {} area tick of {} names mob skill {} level {}",
                  field_id(), user.character_id(), hit.damage, skill, level);
    return false;
  }
  const FieldPoint at{.x = user.position().x, .y = user.position().y};
  const AffectedArea* area = pools_->affected_area_pool.FindMobAreaAt(
      at, skill, level, kMobAreaTickPositionSlack);
  if (area == nullptr) {
    util::LogWarn(
        "[Field {}] {} area tick of {} for mob skill {} level {} at ({}, {}) "
        "outside every live mob area",
        field_id(), user.character_id(), hit.damage, skill, level, at.x, at.y);
    return false;
  }
  if (family == mob::MobSkillFamily::kAreaForce) {
    const std::optional<FieldClock::time_point> arrived =
        user.field_arrived_at();
    if (!arrived || *arrived >= area->created) {
      if (TakeHazardRefusalLog(now)) {
        util::LogWarn(
            "[Field {}] {} area tick of {} refused: entered after force area "
            "{} was made",
            field_id(), user.character_id(), hit.damage, area->id);
      }
      return false;
    }
  }
  const int64_t bound = MobAreaTickBound(*data, user.stat().basic_stat().mhp);
  if (hit.damage > bound) {
    util::LogWarn(
        "[Field {}] {} area tick of {} above {} (mob skill {} level {})",
        field_id(), user.character_id(), hit.damage, bound, skill, level);
    return false;
  }
  if (!pools_->affected_area_pool.TakeUserTick(area->id, user.character_id(),
                                               kMobAreaTickMinInterval, now)) {
    util::LogWarn("[Field {}] {} area tick of {} again within {} ms of area {}",
                  field_id(), user.character_id(), hit.damage,
                  kMobAreaTickMinInterval.count(), area->id);
    return false;
  }
  return true;
}

void Field::OnUserInDebuffArea(user::User& user, const combat::HitRequest& hit,
                               const FieldClock::time_point now) {
  const int32_t skill = MobAreaTickSkill(hit);
  const int32_t level = MobAreaTickLevel(hit);
  const wz::MobSkillLevelData* data =
      skill == mob::MobSkillIdValue(mob::MobSkillId::kDebuffArea)
          ? wz::SkillInfo::Get().GetMobSkillLevelData(skill, level)
          : nullptr;
  if (data == nullptr) {
    RefuseUnsourcedHit(user, hit, "a debuff area tick names no 211 level", now);
    return;
  }
  if (hit.damage != 0) {
    RefuseUnsourcedHit(user, hit, "a debuff area tick carries damage", now);
    return;
  }
  const FieldPoint at{.x = user.position().x, .y = user.position().y};
  const AffectedArea* area = pools_->affected_area_pool.FindMobAreaAt(
      at, skill, level, kMobAreaTickPositionSlack);
  if (area == nullptr) {
    if (TakeHazardRefusalLog(now)) {
      util::LogWarn(
          "[Field {}] {} debuff area tick {}/{} at ({}, {}) outside every live "
          "area",
          field_id(), user.character_id(), skill, level, at.x, at.y);
    }
    return;
  }
  if (!pools_->affected_area_pool.TakeUserTick(
          area->id, user.character_id(), kDebuffAreaReportMinInterval, now)) {
    return;
  }
  const AffectedArea placed = *area;
  ApplyDebuffAreaDiseases(user, placed, *data, now);
}

void Field::ApplyDebuffAreaDiseases(user::User& user, const AffectedArea& area,
                                    const wz::MobSkillLevelData& data,
                                    const FieldClock::time_point now) {
  const wz::WzProperty linked = data.property[kAffectedOtherSkillNode];
  if (!linked.valid()) {
    return;
  }
  const auto apply = [&](const wz::WzProperty& entry) {
    const int32_t skill = entry[kAffectedOtherSkillIdKey].GetInt(0);
    const int32_t level = entry[kAffectedOtherSkillLevelKey].GetInt(0);
    if (skill <= 0 || level <= 0 || user.dead()) {
      return;
    }
    if (skill == mob::MobSkillIdValue(mob::MobSkillId::kUnknownMobSkill229)) {
      NoteUnknownMobSkill229Skipped();
      return;
    }
    static_cast<void>(
        ApplyMobDisease(user, skill, level, now, false, area.owner_id));
  };
  if (linked[kAffectedOtherSkillIdKey].valid()) {
    apply(linked);
    return;
  }
  for (const wz::WzProperty entry : linked) {
    apply(entry);
  }
}

bool Field::CheckDarkTornadoTickHit(user::User& user,
                                    const combat::HitRequest& hit,
                                    const FieldClock::time_point now) const {
  const stat::TemporaryStatEntry* tornado = user.buffs().temporary_stats().Get(
      stat::CharacterTemporaryStat::kDarkTornado);
  if (tornado == nullptr ||
      !mob::IsMobSkillReason(tornado->reason, mob::MobSkillId::kDarkTornado)) {
    util::LogWarn(
        "[Field {}] {} DarkTornado tick of {} refused: no mob DarkTornado",
        field_id(), user.character_id(), hit.damage);
    return false;
  }
  const int32_t hp = user.character_data().character_stat().hp;
  const int32_t cap =
      std::min(std::max(tornado->value, 0), std::max(hp - 1, 0));
  if (hit.damage > cap) {
    util::LogWarn(
        "[Field {}] {} DarkTornado tick of {} refused: above {} (n {}, HP {})",
        field_id(), user.character_id(), hit.damage, cap, tornado->value, hp);
    return false;
  }
  const FieldClock::time_point last = user.buffs().last_dark_tornado_tick();
  if (now - last < constants::kDarkTornadoTickMinInterval) {
    util::LogWarn(
        "[Field {}] {} DarkTornado tick of {} refused: {} ms after the last",
        field_id(), user.character_id(), hit.damage,
        std::chrono::duration_cast<std::chrono::milliseconds>(now - last)
            .count());
    return false;
  }
  user.buffs().set_last_dark_tornado_tick(now);
  return true;
}

std::optional<int64_t> Field::FindFireBombTickCap(
    const user::User& user) const {
  int32_t most_stacks = 0;
  int32_t most_tick_damage = 0;
  for (const user::User* burner : user_pool_.users()) {
    if (burner != &user &&
        (burner->dead() ||
         std::abs(burner->position().x - user.position().x) > kFireBombReachX ||
         std::abs(burner->position().y - user.position().y) >
             kFireBombReachY)) {
      continue;
    }
    const stat::TemporaryStatEntry* fire_bomb =
        burner->buffs().temporary_stats().Get(
            stat::CharacterTemporaryStat::kFireBomb);
    if (fire_bomb == nullptr || fire_bomb->value <= 0 ||
        !mob::IsMobSkillReason(fire_bomb->reason, mob::MobSkillId::kFireBomb)) {
      continue;
    }
    const wz::MobSkillLevelData* data =
        wz::SkillInfo::Get().GetMobSkillLevelData(
            mob::MobSkillIdValue(mob::MobSkillId::kFireBomb),
            mob::MobSkillReasonLevel(fire_bomb->reason));
    if (data == nullptr) {
      continue;
    }
    most_stacks = std::max(most_stacks, fire_bomb->value);
    most_tick_damage = std::max(most_tick_damage, data->x);
  }
  if (most_stacks == 0) {
    return std::nullopt;
  }
  return int64_t{most_stacks} * std::max(most_tick_damage, 0);
}

std::optional<int32_t> Field::TakeFireBombTickDamage(
    user::User& user, const combat::HitRequest& hit,
    const FieldClock::time_point now) {
  const std::optional<int64_t> cap = FindFireBombTickCap(user);
  if (!cap) {
    return hit.damage;
  }
  const FieldClock::time_point last = user.buffs().last_fire_bomb_tick();
  if (now - last < constants::kFireBombTickMinMs) {
    if (TakeHazardRefusalLog(now)) {
      util::LogWarn(
          "[Field {}] {} FireBomb tick of {} refused: {} ms after the last",
          field_id(), user.character_id(), hit.damage,
          std::chrono::duration_cast<std::chrono::milliseconds>(now - last)
              .count());
    }
    return std::nullopt;
  }
  user.buffs().set_last_fire_bomb_tick(now);
  if (hit.damage <= *cap) {
    return hit.damage;
  }
  if (TakeHazardRefusalLog(now)) {
    util::LogWarn("[Field {}] {} FireBomb tick of {} clamped to {}", field_id(),
                  user.character_id(), hit.damage, *cap);
  }
  return static_cast<int32_t>(*cap);
}

void Field::DouseFireBomb(user::User& user, const int32_t disease,
                          const int32_t level,
                          const FieldClock::time_point now) const {
  const std::optional<int32_t> doused =
      mob::GetFireBombCureStacks(disease, level);
  if (!doused) {
    return;
  }
  const stat::TemporaryStatEntry* fire_bomb =
      user.buffs().temporary_stats().Get(
          stat::CharacterTemporaryStat::kFireBomb);
  if (fire_bomb == nullptr ||
      !mob::IsMobSkillReason(fire_bomb->reason, mob::MobSkillId::kFireBomb)) {
    return;
  }
  stat::TemporaryStatEntry lowered = *fire_bomb;
  lowered.value -= *doused;
  util::LogDebug("[Field {}] {} FireBomb doused by {} to {}", field_id(),
                 user.character_id(), *doused, std::max(lowered.value, 0));
  if (lowered.value <= 0) {
    user.buffs().ResetTemporaryStat(lowered.reason);
    return;
  }
  const int64_t remaining_ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(lowered.expire -
                                                            now)
          .count();
  lowered.duration_ms = static_cast<int32_t>(std::clamp<int64_t>(
      remaining_ms, 1, std::numeric_limits<int32_t>::max()));
  user.buffs().SetTemporaryStat(std::span(&lowered, 1));
}

bool Field::IgnoresRefusedMobAttack(const user::User& user,
                                    const combat::HitRequest& hit,
                                    const FieldClock::time_point now) {
  if (!hit.by_mob() || hit.attack_index < 0) {
    return false;
  }
  const mob::Mob* mob = pools_->mob_pool.Find(hit.mob_id);
  if (mob == nullptr || mob->template_id() != hit.template_id) {
    return false;
  }
  const std::string_view reason =
      RefusedMobHitReason(*mob, hit.attack_index, now);
  if (reason.empty()) {
    return false;
  }
  const RefusedMobAttackLog& logged = refused_mob_attack_log_;
  if (logged.mob_id != hit.mob_id || logged.attack_index != hit.attack_index ||
      now >= logged.quiet_until) {
    const std::span<const wz::MobAttackInfo> attacks =
        mob->mob_template().attacks();
    const std::chrono::milliseconds quiet =
        std::cmp_less(hit.attack_index, attacks.size())
            ? ReportedMobAttackWindow(
                  attacks[static_cast<size_t>(hit.attack_index)])
            : constants::kAreaAttackSlack;
    refused_mob_attack_log_ =
        RefusedMobAttackLog{.mob_id = hit.mob_id,
                            .attack_index = hit.attack_index,
                            .quiet_until = now + quiet};
    util::LogWarn("[Field {}] {} hit by mob {} attack {} for {} ignored: {}",
                  field_id(), user.character_id(), hit.mob_id, hit.attack_index,
                  hit.damage, reason);
  }
  return true;
}

std::string_view Field::RefusedMobHitReason(const mob::Mob& mob,
                                            const int32_t attack_index,
                                            const FieldClock::time_point now) {
  if (mob.IsAttackRefused(attack_index, now)) {
    return "the server refused the attack at its move";
  }
  const std::span<const wz::MobAttackInfo> attacks =
      mob.mob_template().attacks();
  if (!std::cmp_less(attack_index, attacks.size())) {
    return {};
  }
  const wz::MobAttackInfo& attack = attacks[static_cast<size_t>(attack_index)];
  const mob::MobAttackWindow& shown = mob.reported_attack();
  const bool shown_before_block =
      shown.attack_index == attack_index &&
      shown.opened_at <= mob.attack_block_set_at() &&
      now < shown.opened_at + ReportedMobAttackWindow(attack) +
                constants::kMobChainStepHitSlack;
  if (mob.IsAttackBlocked(attack_index) && !shown_before_block) {
    return "the attack is blocked";
  }
  if (attack.only_after_attack != 0 &&
      !mob.IsAttackStepHitOpen(attack_index, now) &&
      !mob.HasForcedAttack(attack_index, now)) {
    return "an onlyAfterAttack attack the server never queued";
  }
  return {};
}

combat::MobHitLoss Field::ClientTickLoss(const user::User& user,
                                         const combat::HitRequest& hit) const {
  if (IsMobAreaTickSource(hit.tick_source)) {
    if (const wz::MobSkillLevelData* data =
            wz::SkillInfo::Get().GetMobSkillLevelData(MobAreaTickSkill(hit),
                                                      MobAreaTickLevel(hit));
        data != nullptr && IsFixDamRMobArea(*data)) {
      combat::MobHitLoss loss;
      loss.hp = std::max(hit.damage, 0);
      return loss;
    }
  }
  const combat::CharacterDataSkillSource skills(user.character_data());
  const bool mirrored_target_out =
      pools_->summoned_pool.FindOwned(
          user.character_id(),
          skill::SkillIdValue(skill::SkillId::kDual5MirroredTarget)) != nullptr;
  return combat::ClientTickHitLoss(
      combat::ClientTickUser{.job = user.character_data().character_stat().job,
                             .temporary = &user.buffs().temporary_stats(),
                             .skills = &skills,
                             .mirrored_target_out = mirrored_target_out},
      hit.damage);
}

bool Field::ApplyMobDisease(user::User& user, const int32_t skill,
                            const int32_t level,
                            const FieldClock::time_point now,
                            const bool ignore_resist, const ObjectId caster) {
  const wz::MobSkillLevelData* data = mob::GetUsableDiseaseLevel(skill, level);
  if (data == nullptr) {
    return false;
  }
  if (mob::IsEncounterDisease(skill, level)) {
    Encounter* encounter = running_encounter();
    const std::optional<stat::CharacterTemporaryStat> stat =
        mob::GetMobDiseaseStat(skill);
    if (encounter == nullptr || !stat ||
        !MobDiseaseLands(user, skill, level, *data, *stat, ignore_resist)) {
      return false;
    }
    EncounterContext context(*instance_, now);
    const bool applied = encounter->ApplyUserDisease(
        context, {.field_id = field_id(),
                  .character_id = user.character_id(),
                  .caster = caster,
                  .skill = skill,
                  .level = level});
    if (applied) {
      if (user.buffs().user_bomb().has_value()) {
        has_active_user_bomb_ = true;
      }
      if (user.buffs().venom_snake().has_value()) {
        has_active_venom_snake_ = true;
      }
    }
    return applied;
  }
  const std::optional<stat::TemporaryStatEntry> entry = mob::MakeDiseaseStat(
      skill, level, *data, user.buffs().temporary_stats(), now);
  if (!entry.has_value() ||
      !MobDiseaseLands(user, skill, level, *data, entry->stat, ignore_resist)) {
    return false;
  }
  user.buffs().SetTemporaryStat(std::span(&*entry, 1));
  if (user.buffs().venom_snake().has_value()) {
    has_active_venom_snake_ = true;
  }
  if (user.buffs().user_bomb().has_value()) {
    has_active_user_bomb_ = true;
  }
  return true;
}

bool Field::MobDiseaseLands(user::User& user, const int32_t skill,
                            const int32_t level,
                            const wz::MobSkillLevelData& data,
                            const stat::CharacterTemporaryStat stat,
                            const bool ignore_resist) {
  if ((user.dead() && !mob::IsCapDebuffDisease(skill)) ||
      user.field() != this || !mob::RollMobSkillProp(data, rng())) {
    return false;
  }
  const stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  const int32_t resist =
      user.stat().passive_skill_data().asr_r +
      user.stat().secondary_stat().inc_asr_r() +
      temporary.GetExtra(stat::CharacterTemporaryStat::kElementalCharge,
                         stat::kElementalChargeAsrExtra) +
      temporary.GetValue(stat::CharacterTemporaryStat::kAsrR) +
      temporary.GetValue(stat::CharacterTemporaryStat::kIndieAsrR) +
      GetConcentrationAsrR(user) + game::skill::GetOnyxDragonAsrR(user) +
      game::skill::GetAdvancedComboAbilityAsrR(user) +
      game::skill::GetVitalitySiphonAsrR(user);
  if (!ignore_resist && data.ignore_resist == 0 && resist > 0 &&
      (rng() == nullptr || rng()->NextInt(0, util::kPercent32 - 1) < resist)) {
    util::LogDebug("[Field {}] {} resisted mob skill {}/{} at ASR {}",
                   field_id(), user.character_id(), skill, level, resist);
    game::skill::SkillEventData resisted;
    resisted.disease_resisted = {.mob_skill_id = skill,
                                 .mob_skill_level = level};
    game::skill::RunSkillEvents(user, game::skill::SkillEvent::kDiseaseResisted,
                                resisted);
    return false;
  }
  if (mob::IsCapDebuffDisease(skill)) {
    return true;
  }
  game::skill::SkillEventData incoming;
  incoming.disease_incoming = {.mob_skill_id = skill,
                               .mob_skill_level = level,
                               .stat = stat,
                               .prevented = false};
  game::skill::RunSkillEvents(user, game::skill::SkillEvent::kDiseaseIncoming,
                              incoming);
  return !incoming.disease_incoming.prevented;
}

bool Field::ApplyMobMagnet(user::User& user, const mob::MobSkillCast& cast,
                           const wz::MobSkillLevelData& data,
                           const FieldClock::time_point now) {
  if (!MobDiseaseLands(user, cast.slot.skill, cast.slot.level, data,
                       stat::CharacterTemporaryStat::kMagnet)) {
    return false;
  }
  const mob::MagnetStats stats =
      mob::MakeMagnetStats(cast.slot.level, data, cast.x, now);
  user.buffs().SetTemporaryStat(stats);
  return true;
}

bool Field::ApplyMobVampDeath(user::User& user, const ObjectId caster,
                              const int32_t level,
                              const wz::MobSkillLevelData& data,
                              const FieldClock::time_point now) {
  const int32_t skill = mob::MobSkillIdValue(mob::MobSkillId::kVampDeath);
  if (vamp_death_bindings_.full()) {
    util::LogDebug("[Field {}] VampDeath of mob {} on {} refused: {} bound",
                   field_id(), caster, user.character_id(),
                   vamp_death_bindings_.size());
    return false;
  }
  if (FindVampDeathBinding(user.character_id()) != nullptr ||
      !MobDiseaseLands(user, skill, level, data,
                       stat::CharacterTemporaryStat::kVampDeath)) {
    return false;
  }
  const user::FieldPosition at = user.position();
  const std::optional<ObjectId> chalice = SpawnMob(data.z, at.x, at.y);
  if (!chalice) {
    util::LogWarn("[Field {}] VampDeath of mob {} on {}: mob {} not spawned",
                  field_id(), caster, user.character_id(), data.z);
    return false;
  }
  const mob::VampDeathStats stats = mob::MakeVampDeathStats(level, data, now);
  VampDeathBinding binding;
  binding.character_id = user.character_id();
  binding.chalice = *chalice;
  binding.caster = caster;
  binding.level = level;
  binding.heal = std::max(data.y, 0);
  binding.deadline = now + std::chrono::milliseconds(stats[0].duration_ms);
  vamp_death_bindings_.TryPush(binding);
  user.buffs().SetTemporaryStat(stats);
  return true;
}

const VampDeathBinding* Field::FindVampDeathBinding(
    const uint32_t character_id) const {
  return util::FindPtr(vamp_death_bindings_, character_id,
                       &VampDeathBinding::character_id);
}

bool Field::EraseVampDeathBinding(const uint32_t character_id) {
  VampDeathBinding* found = util::FindPtr(vamp_death_bindings_, character_id,
                                          &VampDeathBinding::character_id);
  if (found == nullptr) {
    return false;
  }
  vamp_death_bindings_.EraseUnordered(found);
  return true;
}

void Field::FreeVampDeathUser(const VampDeathBinding& binding) {
  if (user::User* user = user_pool_.Find(binding.character_id)) {
    user->buffs().ResetTemporaryStat(mob::MobSkillReason(
        mob::MobSkillIdValue(mob::MobSkillId::kVampDeath), binding.level));
  }
}

void Field::ReleaseVampDeath(const uint32_t character_id,
                             const FieldClock::time_point now) {
  const VampDeathBinding* found = FindVampDeathBinding(character_id);
  if (found == nullptr) {
    return;
  }
  const VampDeathBinding binding = *found;
  static_cast<void>(EraseVampDeathBinding(character_id));
  FreeVampDeathUser(binding);
  if (pools_->mob_pool.Find(binding.chalice) != nullptr) {
    RemoveMobFromPool(binding.chalice, mob::MobLeaveType::kDie, now);
  }
}

void Field::FreeVampDeathByChalice(const ObjectId chalice) {
  if (vamp_death_bindings_.empty()) {
    return;
  }
  const VampDeathBinding* found =
      util::FindPtr(vamp_death_bindings_, chalice, &VampDeathBinding::chalice);
  if (found == nullptr) {
    return;
  }
  const VampDeathBinding binding = *found;
  static_cast<void>(EraseVampDeathBinding(binding.character_id));
  FreeVampDeathUser(binding);
}

size_t Field::ReleaseVampDeathBindings(const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  std::array<uint32_t, constants::kMaxVampDeathBindings> bound{};
  const size_t count = vamp_death_bindings_.size();
  for (size_t index = 0; index < count; ++index) {
    bound[index] = vamp_death_bindings_[index].character_id;
  }
  for (const uint32_t character_id : std::span(bound).first(count)) {
    ReleaseVampDeath(character_id, now);
  }
  return count;
}

void Field::UpdateVampDeathBindings(const FieldClock::time_point now) {
  if (vamp_death_bindings_.empty()) {
    return;
  }
  const auto snapshot = vamp_death_bindings_;
  for (const VampDeathBinding& seen : snapshot) {
    const VampDeathBinding* current = FindVampDeathBinding(seen.character_id);
    if (current == nullptr || current->chalice != seen.chalice) {
      continue;
    }
    const VampDeathBinding binding = *current;
    const mob::Mob* chalice = pools_->mob_pool.Find(binding.chalice);
    const mob::Mob* caster = pools_->mob_pool.Find(binding.caster);
    const user::User* bound = user_pool_.Find(binding.character_id);
    const bool held = chalice != nullptr && !chalice->dead() &&
                      caster != nullptr && !caster->dead() &&
                      bound != nullptr && !bound->dead();
    if (held && now < binding.deadline) {
      continue;
    }
    ReleaseVampDeath(binding.character_id, now);
    if (!held) {
      continue;
    }
    if (binding.heal > 0) {
      static_cast<void>(HealMob(binding.caster, binding.heal, 0, 0, now));
    }
    if (user::User* user = user_pool_.Find(binding.character_id);
        user != nullptr && !user->dead()) {
      util::LogDebug("[Field {}] VampDeath of mob {} ran out on {}", field_id(),
                     binding.caster, binding.character_id);
      user->stat().IncHp(-user->character_data().character_stat().hp);
    }
  }
}

void Field::ApplyMobDispel(user::User& user, const int32_t skill,
                           const int32_t level) const {
  const size_t ended = user.buffs().ResetPlayerSkillTemporaryStats();
  util::LogDebug("[Field {}] mob skill {} level {} dispelled {} buffs of {}",
                 field_id(), skill, level, ended, user.character_id());
}

bool Field::ApplyMobBan(user::User& user, const mob::Mob& caster,
                        const int32_t skill, const int32_t level,
                        const FieldClock::time_point now) {
  if (user.combat().pending_onekill().has_value()) {
    util::LogDebug(
        "[Field {}] mob {} ({}) skill {} level {}: {} holds a one-kill, no ban",
        field_id(), caster.object_id(), caster.template_id(), skill, level,
        user.character_id());
    return false;
  }
  std::optional<TransferTarget> target;
  if (Encounter* encounter = running_encounter()) {
    EncounterContext context(*instance_, now);
    const EncounterBanRoute route = encounter->RouteMobBan(
        context, caster,
        EncounterBanRequest{.field_id = field_id(),
                            .character_id = user.character_id(),
                            .skill = skill,
                            .level = level,
                            .lapidified = FieldUserIsLapidified(user)});
    if (route.decision == EncounterBanDecision::kRefuse) {
      util::LogDebug(
          "[Field {}] mob {} ({}) skill {} level {}: the encounter kept {}",
          field_id(), caster.object_id(), caster.template_id(), skill, level,
          user.character_id());
      return false;
    }
    if (route.decision == EncounterBanDecision::kRoute) {
      if (wz::FieldInfo::Get().GetField(route.field_id) == nullptr) {
        util::LogWarn(
            "[Field {}] mob {} ({}) skill {} level {}: the encounter routed {} "
            "to unknown field {}",
            field_id(), caster.object_id(), caster.template_id(), skill, level,
            user.character_id(), route.field_id);
        return false;
      }
      TransferTarget routed;
      routed.field_id = route.field_id;
      routed.portal = route.portal;
      target = routed;
    }
  }
  if (!target.has_value()) {
    target = MobBanTarget(caster.mob_template());
  }
  if (!target.has_value()) {
    util::LogWarn("[Field {}] mob {} ({}) skill {} level {}: no ban target",
                  field_id(), caster.object_id(), caster.template_id(), skill,
                  level);
    return false;
  }
  // CTS BanMap has no client reader, so it only shows the icon
  const wz::MobSkillLevelData* data =
      wz::SkillInfo::Get().GetMobSkillLevelData(skill, level);
  const int64_t duration_ms =
      data == nullptr
          ? 0
          : int64_t{std::max(data->time, 0)} * util::kMillisPerSecond;
  if (duration_ms > 0) {
    const stat::TemporaryStatEntry icon{
        .stat = stat::CharacterTemporaryStat::kBanMap,
        .value = kBanMapIconValue,
        .reason = mob::MobSkillReason(skill, level),
        .duration_ms = util::ClampToInt32(duration_ms),
        .expire = now + std::chrono::milliseconds(duration_ms)};
    user.buffs().SetTemporaryStat(std::span(&icon, 1));
  }
  QueueUserWarp(user.character_id(), *target);
  if (const std::string_view message = caster.mob_template().ban_msg();
      !message.empty()) {
    user.socket().SendPacket(net::packets::user::UserChatMsg(
        net::packets::user::ChatLogType::kNotice, message));
  }
  return true;
}

std::optional<TransferTarget> Field::MobBanTarget(
    const wz::MobTemplate& mob_template) const {
  const wz::FieldInfo& fields = wz::FieldInfo::Get();
  for (const wz::MobBanMap& ban : mob_template.ban_maps()) {
    if (ban.instance_field != 0 && ban.instance_field != field_id()) {
      continue;
    }
    const wz::FieldTemplate* destination = fields.GetField(ban.field);
    if (destination == nullptr) {
      continue;
    }
    const wz::Portal* portal = destination->GetPortalByName(ban.portal);
    TransferTarget target;
    target.field_id = ban.field;
    target.portal = static_cast<uint8_t>(
        portal != nullptr ? portal->sn : FirstStartPoint(*destination));
    return target;
  }
  // With no Mob.wz ban map the user goes to the field's returnMap, inferred
  const int32_t return_field = field_template_->return_map();
  if (return_field <= 0 || return_field == kNoTargetField ||
      return_field == field_id()) {
    return std::nullopt;
  }
  const wz::FieldTemplate* destination = fields.GetField(return_field);
  if (destination == nullptr) {
    return std::nullopt;
  }
  TransferTarget target;
  target.field_id = return_field;
  target.portal = static_cast<uint8_t>(FirstStartPoint(*destination));
  return target;
}

void Field::QueueDeathReturn(const user::User& user) {
  QueueUserWarp(user.character_id(), DeathReturnTarget(user));
}

void Field::QueueUserWarp(const uint32_t character_id,
                          const TransferTarget& target) {
  if (instance_ != nullptr) {
    instance_->QueueWarp(InstanceWarp{.character_id = character_id,
                                      .field_id = target.field_id,
                                      .portal = target.portal,
                                      .inside = true});
    return;
  }
  if (pending_warps_.TryPush(PendingFieldWarp{.character_id = character_id,
                                              .target = target}) == nullptr) {
    util::LogWarn("[Field {}] warp of {} to {} dropped, {} already queued",
                  field_id(), character_id, target.field_id,
                  constants::kMaxPendingFieldWarps);
    return;
  }
  if (channel_->manager != nullptr) {
    channel_->manager->NotePendingWarp(*this);
  }
}

size_t Field::TakePendingWarps(
    const std::span<PendingFieldWarp, constants::kMaxPendingFieldWarps> out) {
  return pending_warps_.Take(out);
}

size_t Field::TakePendingReactorScripts(
    const std::span<PendingReactorScript, kMaxPendingReactorScripts> out) {
  const size_t count = pools_->pending_reactor_scripts.Take(out);
  has_pending_reactor_scripts_ = !pools_->pending_reactor_scripts.empty();
  return count;
}

size_t Field::TakePendingMobScripts(
    const std::span<PendingMobScript, kMaxPendingMobScripts> out) {
  return pending_mob_scripts_.Take(out);
}

void Field::QueueMobScripts(const int32_t template_id,
                            const std::span<const uint32_t> killers) {
  if (!runs_field_scripts() || channel_->script_engine == nullptr ||
      channel_->script_engine->snapshot().FindMob(template_id) == nullptr) {
    return;
  }
  for (const uint32_t killer : killers) {
    if (pending_mob_scripts_.TryPush(
            {.character_id = killer, .template_id = template_id}) == nullptr) {
      util::LogWarn("[Field {}] Mob {} script dropped, the queue is full",
                    field_id(), template_id);
      return;
    }
  }
}

void Field::RunFindItemChecks(const FieldClock::time_point now) {
  std::array<PendingFindItem, kMaxPendingFindItems> due{};
  const size_t due_count = pools_->reactor_pool.TakeDueFindItems(now, due);
  for (const PendingFindItem& pending : std::span(due).first(due_count)) {
    const Drop* drop = pools_->drop_pool.Find(pending.drop_id);
    if (drop == nullptr || !drop->item.has_value()) {
      continue;
    }
    const auto* bundle = std::get_if<item::ItemSlotBundle>(&*drop->item);
    const int32_t count = bundle != nullptr ? bundle->number : 1;
    const std::optional<ReactorHitResult> hit =
        pools_->reactor_pool.OnItemFound(drop->item_id(), count, drop->x,
                                         drop->y, now, user_pool_);
    if (!hit) {
      continue;
    }
    util::LogInfo("[Field {}] Reactor {} took item {} x{} dropped by {}",
                  field_id(), hit->template_id, drop->item_id(), count,
                  pending.dropper_id);
    const int32_t taken_item_id = drop->item_id();
    pools_->drop_pool.Remove(pending.drop_id, DropLeaveType::kByTimeOut, 0,
                             user_pool_);
    if (user::User* dropper = user_pool_.Find(pending.dropper_id);
        dropper != nullptr && instance_ != nullptr &&
        instance_->owner() != nullptr) {
      instance_->owner()->OnItemDrop(*instance_, *dropper, hit->template_id,
                                     taken_item_id);
    }
    if (ReportReactorChange(*hit, pending.dropper_id) || !hit->destroyed) {
      continue;
    }
    if (pools_->pending_reactor_scripts.TryPush(
            {.character_id = pending.dropper_id, .hit = *hit}) == nullptr) {
      util::LogWarn("[Field {}] Reactor {} script dropped, the queue is full",
                    field_id(), hit->template_id);
    } else {
      has_pending_reactor_scripts_ = true;
      if (channel_->manager != nullptr) {
        channel_->manager->MarkFieldActive(*this);
      }
    }
  }
}

bool Field::OnUserBanMapByMob(const user::User& user,
                              const int32_t template_id) {
  const wz::MobTemplate* mob_template =
      wz::MobInfo::Get().GetMobTemplate(template_id);
  if (mob_template == nullptr || user.dead() ||
      mob_template->ban_type() != kBanTypeBodyContact) {
    return false;
  }
  // UpdateAboutBodyAttack 0x151EBA0 sends it on touching such a mob
  const user::FieldPosition& at = user.position();
  const bool touching =
      std::ranges::any_of(pools_->mob_pool.mobs(), [&](const mob::Mob& mob) {
        return !mob.dead() && mob.template_id() == template_id &&
               std::abs(mob.x() - at.x) <= kBanContactRangeX &&
               std::abs(mob.y() - at.y) <= kBanContactRangeY;
      });
  if (!touching) {
    return false;
  }
  if (RunBanMapHook(user, template_id, FieldClock::now())) {
    return true;
  }
  const std::optional<TransferTarget> target = MobBanTarget(*mob_template);
  if (!target) {
    return false;
  }
  QueueUserWarp(user.character_id(), *target);
  return true;
}

bool Field::RunBanMapHook(const user::User& user, const int32_t template_id,
                          const FieldClock::time_point now) {
  if (instance_ == nullptr || !instance_->open() ||
      instance_->party_quest() != nullptr || instance_->owner() == nullptr) {
    return false;
  }
  const auto find_call = [this, &user] {
    return std::ranges::find(ban_map_hook_calls_, user.character_id(),
                             &BanMapHookCall::character_id);
  };
  if (const auto recent = find_call(); recent != ban_map_hook_calls_.end() &&
                                       now - recent->at < kBanMapHookInterval) {
    return recent->handled;
  }
  const bool handled = instance_->owner()->OnBanMap(
      *instance_, user.character_id(), template_id, field_id());
  const BanMapHookCall made{
      .character_id = user.character_id(), .at = now, .handled = handled};
  if (const auto call = find_call(); call != ban_map_hook_calls_.end()) {
    *call = made;
  } else {
    ban_map_hook_calls_.push_back(made);
  }
  return handled;
}

size_t Field::SelectUsers(const mob::Mob* source,
                          const mob::MobUserSelector& selector,
                          mob::MobSkillUserIds& out) const {
  using Kind = mob::MobUserSelectorKind;
  if (selector.kind == Kind::kCharacter) {
    const user::User* user = user_pool_.Find(selector.character_id);
    if (user == nullptr) {
      return 0;
    }
    out[0] = user->character_id();
    return 1;
  }
  const bool needs_source = selector.kind != Kind::kAll;
  if (needs_source && source == nullptr) {
    return 0;
  }
  const mob::MobRect rect =
      selector.kind == Kind::kRect
          ? mob::MakeMobRect(selector.rect, source->x(), source->y(),
                             source->facing_left())
          : mob::MobRect{};
  mob::MobSkillTargets found;
  for (const user::User* user : user_pool_.users()) {
    if (found.user_count == found.users.size()) {
      break;
    }
    const user::FieldPosition& at = user->position();
    if (selector.kind == Kind::kRect && !rect.Contains(at.x, at.y)) {
      continue;
    }
    const int64_t dx = source == nullptr ? 0 : at.x - source->x();
    const int64_t dy = source == nullptr ? 0 : at.y - source->y();
    found.users[found.user_count++] =
        mob::MobSkillTargetUser{.character_id = user->character_id(),
                                .distance = (dx * dx) + (dy * dy)};
  }
  const size_t limit =
      selector.kind == Kind::kRandom || selector.kind == Kind::kNearest
          ? selector.count
          : found.user_count;
  return mob::SelectMobSkillUsers(found.user_list(), limit,
                                  selector.kind == Kind::kRandom, rng(), out);
}

void Field::CountMobBuffStageDeath(const FieldClock::time_point now) {
  std::array<ObjectId, constants::kMaxBuffStageMobsPerDeath> counting{};
  size_t count = 0;
  for (const mob::Mob& mob : pools_->mob_pool.mobs()) {
    if (count < counting.size() && !mob.dead() &&
        mob::HasKillBuffStages(mob.mob_template())) {
      counting[count++] = mob.object_id();
    }
  }
  for (const ObjectId id : std::span(counting).first(count)) {
    mob::Mob* mob = pools_->mob_pool.Find(id);
    if (mob == nullptr || mob->dead()) {
      continue;
    }
    mob->mutable_buff_stage().AddKill();
    RefreshMobBuffStage(id, now);
  }
}

void Field::RefreshMobHpBandBuffStage(const mob::Mob& mob,
                                      const FieldClock::time_point now) {
  if (!mob.mob_template().buff_stages().empty() &&
      mob::HasHpBandBuffStages(mob.mob_template())) {
    RefreshMobBuffStage(mob.object_id(), now);
  }
}

void Field::RefreshMobBuffStage(const ObjectId mob_id,
                                const FieldClock::time_point now) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() ||
      mob->mob_template().buff_stages().empty()) {
    return;
  }
  const mob::MobBuffStageView view = mob::ComputeMobBuffStage(
      mob->mob_template(), mob->buff_stage().kills(), mob->hp_percent());
  const mob::MobBuffStageView shown = mob->buff_stage().shown();
  if (view == shown) {
    return;
  }
  std::array<mob::MobTemporaryStatEntry, 2> entries{};
  size_t entry_count = 0;
  if (view.stage > 0 && view.stage != shown.stage) {
    mob::MobTemporaryStatEntry& effect = entries[entry_count++];
    effect.stat = mob::MobStatFlag::kAddEffect;
    effect.value = view.stage;
    effect.expire = mob::kIndefiniteMobStatExpiry;
  }
  if (view.has_stats && (view.stats != shown.stats || !shown.has_stats)) {
    mob::MobTemporaryStatEntry& buff = entries[entry_count++];
    buff.stat = mob::MobStatFlag::kAddBuffStat;
    buff.expire = mob::kIndefiniteMobStatExpiry;
    std::ranges::copy(view.stats, buff.extra.begin());
  }
  if (entry_count > 0 &&
      !SetMobTemporaryStat(mob_id, std::span(entries).first(entry_count),
                           now)) {
    return;
  }
  mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  mob->mutable_buff_stage().set_shown(view);
  if (!view.has_stats && shown.has_stats) {
    mob = pools_->mob_pool.Find(mob_id);
    if (mob != nullptr && !mob->dead()) {
      if (const mob::MobStatFlags cleared = mob->ClearAddBuffStat();
          !cleared.IsEmpty()) {
        user_pool_.Broadcast(
            net::packets::mob_pool::MobStatSet(*mob, cleared, now), nullptr);
        NotifyMobStatus(mob_id, cleared, {}, now);
      }
    }
  }
  if (view.stage == 0 && shown.stage > 0) {
    mob::MobStatFlags effect;
    effect.Set(mob::MobStatFlag::kAddEffect);
    static_cast<void>(ResetMobTemporaryStat(mob_id, effect, now));
  }
}

void Field::ForceUserDeath(user::User& user, const uint8_t effect,
                           const FieldClock::time_point now) {
  if (user.dead() || user.field() != this || user.combat().invulnerable()) {
    return;
  }
  FieldClock::time_point deadline = now + constants::kOnekillAnswerWindow;
  if (const std::optional<user::PendingOnekill>& held =
          user.combat().pending_onekill();
      held.has_value() && held->deadline < deadline) {
    deadline = held->deadline;
  }
  user.combat().ArmOnekill(user::PendingOnekill{
      .mob_object_id = kForcedDeathOnekillMob, .deadline = deadline});
  has_active_onekill_ = true;
  user.socket().SendPacket(net::packets::user::SetDead(effect));
  util::LogDebug("[Field {}] {} forced to die (effect {})", field_id(),
                 user.character_id(), effect);
}

void Field::OnUserHitByOnekill(user::User& user, const combat::HitRequest& hit,
                               const FieldClock::time_point now) {
  const std::optional<user::PendingOnekill>& pending =
      user.combat().pending_onekill();
  const int32_t max_hp = user.stat().basic_stat().mhp;
  if (!pending.has_value() || now > pending->deadline || hit.damage != max_hp) {
    util::LogDebug(
        "[Field {}] {} one-kill hit for {} refused: token {}, max HP {}",
        field_id(), user.character_id(), hit.damage, pending.has_value(),
        max_hp);
    return;
  }
  util::LogDebug("[Field {}] {} answered the one-kill of mob {}", field_id(),
                 user.character_id(), pending->mob_object_id);
  user.combat().ClearOnekill();
  KillUserByMobSkill(user);
  if (user.field() == this && user.combat().TakeRemoteRelay(now, false)) {
    user_pool_.BroadcastCoalesced(
        net::packets::user_remote::UserHit(user.character_id(), hit, hit.damage,
                                           GetRemoteHitStanceSkill(user)),
        &user);
  }
}

void Field::KillUserByMobSkill(user::User& user) {
  const int32_t hp = user.character_data().character_stat().hp;
  if (user.dead() || hp <= 0) {
    return;
  }
  user.stat().IncHp(-hp);
}

void Field::UpdateOnekillDeadlines(const FieldClock::time_point now) {
  if (!has_active_onekill_) {
    return;
  }
  util::FixedVector<uint32_t, kMaxOnekillDeathsPerTick> due;
  bool any_active = false;
  for (const user::User* user : user_pool_.users()) {
    if (const std::optional<user::PendingOnekill>& pending =
            user->combat().pending_onekill();
        pending.has_value()) {
      any_active = true;
      if (!due.full() && now > pending->deadline) {
        due.TryPush(user->character_id());
      }
    }
  }
  if (!any_active) {
    has_active_onekill_ = false;
    return;
  }
  for (const uint32_t character_id : due) {
    user::User* user = user_pool_.Find(character_id);
    if (user == nullptr) {
      continue;
    }
    const std::optional<user::PendingOnekill>& onekill =
        user->combat().pending_onekill();
    if (!onekill.has_value()) {
      continue;
    }
    const uint32_t mob_object_id = onekill->mob_object_id;
    user->combat().ClearOnekill();
    if (user->dead()) {
      continue;
    }
    util::LogInfo(
        "[Field {}] {} did not answer the one-kill of mob {} in time: killed",
        field_id(), character_id, mob_object_id);
    KillUserByMobSkill(*user);
  }
}

void Field::UpdateVenomSnakes(const FieldClock::time_point now) {
  if (!has_active_venom_snake_) {
    return;
  }
  util::FixedVector<uint32_t, kMaxVenomSnakeCarriersPerTick> carriers;
  bool any_active = false;
  for (const user::User* user : user_pool_.users()) {
    if (const std::optional<user::VenomSnakeState>& venom =
            user->buffs().venom_snake();
        venom.has_value()) {
      any_active = true;
      if (!carriers.full() && now < venom->expire && now >= venom->next_tick) {
        carriers.TryPush(user->character_id());
      }
    }
  }
  if (!any_active) {
    has_active_venom_snake_ = false;
    return;
  }
  for (const uint32_t carrier_id : carriers) {
    TickVenomSnake(carrier_id, now);
  }
}

void Field::TickVenomSnake(const uint32_t carrier_id,
                           const FieldClock::time_point now) {
  user::User* carrier = user_pool_.Find(carrier_id);
  if (carrier == nullptr) {
    return;
  }
  const std::optional<user::VenomSnakeState>& carried =
      carrier->buffs().venom_snake();
  if (!carried.has_value()) {
    return;
  }
  user::VenomSnakeState venom = *carried;
  const int32_t skill = mob::MobSkillIdValue(mob::MobSkillId::kVenomSnake);
  const wz::MobSkillLevelData* data =
      venom.level >= kFirstMobSkillLevel
          ? wz::SkillInfo::Get().GetMobSkillLevelData(skill, venom.level)
          : nullptr;
  if (data == nullptr) {
    util::LogWarn("[Field {}] {} VenomSnake level {} has no data: dropped",
                  field_id(), carrier_id, venom.level);
    carrier->buffs().set_venom_snake(std::nullopt);
    return;
  }
  const std::chrono::seconds interval =
      std::max(std::chrono::seconds(data->y), kMinVenomSnakeTickInterval);
  venom.next_tick += interval;
  if (venom.next_tick <= now) {
    venom.next_tick = now + interval;
  }
  carrier->buffs().set_venom_snake(venom);
  if (carrier->dead()) {
    return;
  }
  const user::FieldPosition at = carrier->position();
  const mob::MobRect bomb =
      mob::MakeMobRect(mob::MobRect{.left = data->bomb_lt.x,
                                    .top = data->bomb_lt.y,
                                    .right = data->bomb_rb.x,
                                    .bottom = data->bomb_rb.y},
                       at.x, at.y, FieldUserFacesLeft(*carrier));
  const auto loss = static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{carrier->stat().basic_stat().mhp} *
                              std::max(data->x, 0) / util::kPercent,
                          0, std::numeric_limits<int32_t>::max()));
  std::array<net::packets::user::ExplodeVictim, kMaxVenomSnakeVictims>
      victims{};
  size_t victim_count = 0;
  for (const user::User* user : user_pool_.users()) {
    if (victim_count == victims.size()) {
      break;
    }
    if (user == carrier || user->dead() ||
        !bomb.Contains(user->position().x, user->position().y)) {
      continue;
    }
    victims[victim_count++] = net::packets::user::ExplodeVictim{
        .character_id = user->character_id(), .damage = loss};
  }
  if (victim_count == 0) {
    return;
  }
  const std::span<const net::packets::user::ExplodeVictim> hit =
      std::span(victims).first(victim_count);
  user_pool_.Broadcast(net::packets::user::UserExplode(
      carrier_id, mob::MobSkillReason(skill, venom.level), at.x, at.y, hit));
  for (const net::packets::user::ExplodeVictim& victim : hit) {
    if (user::User* user = user_pool_.Find(victim.character_id);
        user != nullptr && !user->dead()) {
      user->stat().IncHp(-victim.damage);
    }
  }
}

void Field::QueueMobScreenDamage(const mob::Mob& caster,
                                 const mob::MobSkillCast& cast,
                                 const FieldClock::time_point now) {
  if (cast.slot.level < kFirstMobSkillLevel) {
    return;
  }
  const std::span<const wz::MobSkillInfo> skills =
      caster.mob_template().skills();
  if (cast.slot.index >= skills.size()) {
    util::LogWarn(
        "[Field {}] mob {} screen damage {} level {} dropped: slot {} is not "
        "in its {} skills",
        field_id(), caster.object_id(), cast.slot.skill, cast.slot.level,
        cast.slot.index, skills.size());
    return;
  }
  const wz::MobSkillLevelData* data = wz::SkillInfo::Get().GetMobSkillLevelData(
      cast.slot.skill, cast.slot.level);
  const wz::MobSkillInfo& entry = skills[cast.slot.index];
  const int32_t action = mob::GetMobSkillEntryAction(entry);
  int32_t wind_up_ms =
      std::max(caster.mob_template().skill_action_duration(action), 0);
  if (data != nullptr && data->screen_duration_ms > 0) {
    wind_up_ms = data->screen_duration_ms;
  } else if (data != nullptr && data->supplied && entry.skill_after > 0) {
    wind_up_ms = entry.skill_after;
  }
  if (pending_mob_screen_damages_.TryPush(PendingMobScreenDamage{
          .caster_id = caster.object_id(),
          .skill = cast.slot.skill,
          .level = cast.slot.level,
          .due = now + std::chrono::milliseconds(wind_up_ms)}) == nullptr) {
    util::LogWarn(
        "[Field {}] mob {} screen damage {} level {} dropped: {} waves pending",
        field_id(), caster.object_id(), cast.slot.skill, cast.slot.level,
        kMaxPendingMobScreenDamages);
  }
}

void Field::UpdatePendingMobScreenDamages(const FieldClock::time_point now) {
  if (pending_mob_screen_damages_.empty()) {
    return;
  }
  const auto due = pending_mob_screen_damages_.TakeIf(
      [now](const PendingMobScreenDamage& pending) {
        return pending.due <= now;
      });
  for (const PendingMobScreenDamage& pending : due) {
    ApplyMobScreenDamage(pending, now);
  }
}

void Field::ForgetMobScreenDamages(const ObjectId caster_id) {
  pending_mob_screen_damages_.EraseIf(
      [caster_id](const PendingMobScreenDamage& pending) {
        return pending.caster_id == caster_id;
      });
}

void Field::ApplyMobScreenDamage(const PendingMobScreenDamage& pending,
                                 const FieldClock::time_point now) {
  const mob::Mob* caster = pools_->mob_pool.Find(pending.caster_id);
  const wz::MobSkillLevelData* data =
      wz::SkillInfo::Get().GetMobSkillLevelData(pending.skill, pending.level);
  if (caster == nullptr || caster->dead() || data == nullptr) {
    util::LogDebug(
        "[Field {}] screen damage {} level {} of mob {} dropped: the caster "
        "is gone",
        field_id(), pending.skill, pending.level, pending.caster_id);
    return;
  }
  const size_t victim_count =
      HitUsersByMobScreenDamage(*caster, pending, *data, now);
  util::LogDebug("[Field {}] mob {} screen damage {} level {}: {} users armed",
                 field_id(), pending.caster_id, pending.skill, pending.level,
                 victim_count);
  Encounter* encounter = running_encounter();
  if (encounter == nullptr) {
    return;
  }
  if (const mob::Mob* still = pools_->mob_pool.Find(pending.caster_id);
      still != nullptr && !still->dead()) {
    EncounterContext context(*instance_, now);
    encounter->OnMobSkillUsed(context, *still, field_id(), pending.skill,
                              pending.level);
  }
}

void Field::FlushMobScreenDamages(const FieldClock::time_point now) {
  const auto flushed = pending_mob_screen_damages_.Take();
  for (const PendingMobScreenDamage& pending : flushed) {
    ApplyMobScreenDamage(pending, now);
  }
}

size_t Field::HitUsersByMobScreenDamage(const mob::Mob& caster,
                                        const PendingMobScreenDamage& pending,
                                        const wz::MobSkillLevelData& data,
                                        const FieldClock::time_point now) {
  if (user_pool_.empty()) {
    return 0;
  }
  user_pool_.Broadcast(net::packets::mob_pool::MobLtrbDamageSkill(
      pending.caster_id, pending.skill, pending.level));
  RecordLtrbDamageSkill(caster, pending, data, now);
  size_t victim_count = 0;
  if (data.fix_dam_r == 0 && data.x >= constants::kOnekillScreenDamageX) {
    const mob::MobRect rect = mob::MakeMobSkillRect(
        data, caster.x(), caster.y(), caster.facing_left());
    std::array<uint32_t, kMaxScreenDamageVictims> victims{};
    for (const user::User* user : user_pool_.users()) {
      if (victim_count == victims.size()) {
        break;
      }
      if (user->dead() || FieldUserIsLapidified(*user) ||
          user->combat().pending_onekill().has_value() ||
          !rect.Contains(user->position().x, user->position().y)) {
        continue;
      }
      victims[victim_count++] = user->character_id();
    }
    const FieldClock::time_point deadline =
        now + constants::kOnekillAnswerWindow;
    for (const uint32_t character_id : std::span(victims).first(victim_count)) {
      user::User* user = user_pool_.Find(character_id);
      if (user == nullptr) {
        continue;
      }
      user->combat().ArmOnekill(user::PendingOnekill{
          .mob_object_id = pending.caster_id, .deadline = deadline});
      has_active_onekill_ = true;
      user->socket().SendPacket(
          net::packets::mob_pool::MobOnekillDamage(pending.caster_id));
    }
  }
  return victim_count;
}

size_t Field::SetQuestRecordOfUsers(const uint32_t character_id,
                                    const uint16_t quest,
                                    const std::string_view value) {
  size_t set = 0;
  for (user::User* user : user_pool_.users()) {
    if (character_id != 0 && user->character_id() != character_id) {
      continue;
    }
    user->quests().SetQuestRecord(quest, value);
    ++set;
  }
  return set;
}

size_t Field::CreditQuestMobKillOfUsers(const int32_t template_id) {
  size_t credited = 0;
  for (user::User* user : user_pool_.users()) {
    user->quests().CountQuestMobKills(template_id, 1);
    ++credited;
  }
  return credited;
}

void Field::BlowWeather(const int32_t item_id, const std::string_view text,
                        const std::chrono::milliseconds duration) {
  weather_ = FieldWeather{};
  user_pool_.Broadcast(net::packets::field::BlowWeather(item_id, text));
  if (item_id == 0 || duration <= std::chrono::milliseconds::zero()) {
    return;
  }
  const size_t kept = std::min(text.size(), weather_.text.size());
  if (kept < text.size()) {
    util::LogWarn("[Field {}] weather {} text of {} bytes cut to {}",
                  field_id(), item_id, text.size(), kept);
  }
  std::ranges::copy(text.substr(0, kept), weather_.text.begin());
  weather_.item_id = item_id;
  weather_.text_size = kept;
  weather_.until = FieldClock::now() + duration;
}

void Field::UpdateWeather(const FieldClock::time_point now) {
  if (weather_.item_id != 0 && weather_.until.has_value() &&
      now >= *weather_.until) {
    BlowWeather(0, {});
  }
}

bool Field::ForceMobAttack(const ObjectId mob_id, const int32_t attack_index,
                           const FieldClock::time_point now) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || mob->controller() == 0 ||
      mob::IsMobSkillCastDisabled(*mob) || mob->casting_bar().running() ||
      mob->AwaitsCastingBarAttack(now) ||
      mob->skill_state().pending().has_value() || attack_index < 0 ||
      !std::cmp_less(attack_index, mob->mob_template().attacks().size())) {
    return false;
  }
  const user::User* controller = user_pool_.Find(mob->controller());
  if (controller == nullptr) {
    return false;
  }
  mob->ArmForcedAttack(attack_index, now + constants::kForcedMobAttackWindow);
  controller->socket().SendPacket(
      net::packets::mob_pool::MobNextAttack(mob_id, attack_index));
  return true;
}

void Field::ExpectMobForcedSkill(const ObjectId mob_id,
                                 const FieldClock::time_point now) {
  if (mob::Mob* mob = pools_->mob_pool.Find(mob_id)) {
    mob->ArmForcedSkill(now + constants::kForcedMobSkillWindow);
  }
}

bool Field::PlayMobForcedAction(const ObjectId mob_id) const {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  if (mob->template_id() != kFieldCygnusTemplateId) {
    util::LogWarn(
        "[Field {}] forced action of mob {} ({}) refused: the client plays it "
        "only for {}",
        field_id(), mob_id, mob->template_id(), kFieldCygnusTemplateId);
    return false;
  }
  user_pool_.Broadcast(net::packets::mob_pool::MobForcedAction(mob_id));
  return true;
}

bool Field::PlayMobSkillAction(const ObjectId mob_id, const int32_t skill,
                               const int32_t level) const {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() ||
      std::ranges::none_of(
          mob->mob_template().skills(), [&](const wz::MobSkillInfo& entry) {
            return entry.skill == skill && entry.level == level;
          })) {
    return false;
  }
  user_pool_.Broadcast(
      net::packets::mob_pool::MobForcedSkillAction(mob_id, skill, level));
  return true;
}

void Field::SendSmartMobNotice(const std::string_view text) const {
  user_pool_.Broadcast(net::packets::field::SmartMobNotice(
      constants::kSmartMobNoticeDefaultType, constants::kSmartMobNoticeShowNow,
      0, text));
}

void Field::OnMobAreaAttackDisease(const user::User& user,
                                   const MobAreaAttackReport& report,
                                   const FieldClock::time_point now) {
  mob::Mob* mob = pools_->mob_pool.Find(report.mob_id);
  if (mob == nullptr || mob->dead() ||
      mob->controller() != user.character_id()) {
    return;
  }
  const std::span<const wz::MobAttackInfo> attacks =
      mob->mob_template().attacks();
  if (report.attack_index < 0 ||
      !std::cmp_less(report.attack_index, attacks.size())) {
    return;
  }
  const wz::MobAttackInfo& attack =
      attacks[static_cast<size_t>(report.attack_index)];
  if (!SendsMobAreaAttackReport(mob->mob_template(), report.attack_index,
                                attack)) {
    return;
  }
  const std::chrono::milliseconds window = ReportedMobAttackWindow(attack);
  const std::optional<FootholdExtent>& extent = foothold_index_.extent();
  if (!extent || !MobAreaReportInReach(*mob, attack, *extent, report) ||
      report.delay_ms < 0 ||
      std::chrono::milliseconds(report.delay_ms) > window) {
    return;
  }
  if (mob::GetMobSkillFamily(attack.disease) !=
      mob::MobSkillFamily::kAreaPoison) {
    return;
  }
  const wz::MobSkillLevelData* data =
      wz::SkillInfo::Get().GetMobSkillLevelData(attack.disease, attack.level);
  if (data == nullptr || data->time <= 0) {
    return;
  }
  if (!mob->TakeAreaAttackReport(
          report.attack_index,
          std::max(attack.attack_count, kMinMobAreaReportsPerAttack), window,
          now)) {
    util::LogDebug(
        "[Field {}] mob {} attack {} area report at ({}, {}) refused: over "
        "the attack's count or after another attack",
        field_id(), report.mob_id, report.attack_index, report.x, report.y);
    return;
  }
  if (pending_mob_area_attacks_.full()) {
    NoteMobAreaAttackRefusal(report.mob_id, "the pending queue is full");
    return;
  }
  pending_mob_area_attacks_.TryPush(PendingMobAreaAttack{
      .mob_id = report.mob_id,
      .skill = attack.disease,
      .level = attack.level,
      .at = FieldPoint{.x = report.x, .y = report.y},
      .facing_left = MobAreaFacesLeft(mob->mob_template(), mob->facing_left()),
      .due = now + std::chrono::milliseconds(report.delay_ms)});
}

void Field::UpdatePendingMobAreaAttacks(const FieldClock::time_point now) {
  if (pending_mob_area_attacks_.empty()) {
    return;
  }
  const auto due = pending_mob_area_attacks_.TakeIf(
      [now](const PendingMobAreaAttack& pending) {
        return pending.due <= now;
      });
  for (const PendingMobAreaAttack& pending : due) {
    CreateReportedMobArea(pending, now);
  }
}

void Field::ForgetMobAreaAttacks(const ObjectId mob_id) {
  pending_mob_area_attacks_.EraseIf(
      [mob_id](const PendingMobAreaAttack& pending) {
        return pending.mob_id == mob_id;
      });
}

void Field::CreateReportedMobArea(const PendingMobAreaAttack& pending,
                                  const FieldClock::time_point now) {
  const mob::Mob* mob = pools_->mob_pool.Find(pending.mob_id);
  const wz::MobSkillLevelData* data =
      wz::SkillInfo::Get().GetMobSkillLevelData(pending.skill, pending.level);
  if (mob == nullptr || mob->dead() || data == nullptr) {
    return;
  }
  if (pools_->affected_area_pool.mob_area_count() >= kMaxMobAffectedAreas) {
    NoteMobAreaAttackRefusal(pending.mob_id, "the field's mob areas are full");
    return;
  }
  if (pools_->affected_area_pool.CreateMobSkillArea(
          pending.mob_id, pending.skill, pending.level, *data, pending.at,
          pending.facing_left, now, user_pool_) == nullptr) {
    NoteMobAreaAttackRefusal(pending.mob_id, "the area was refused");
  }
}

void Field::NoteMobAreaAttackRefusal(const ObjectId mob_id,
                                     const std::string_view reason) {
  if (mob_area_attack_refusal_logged_) {
    return;
  }
  mob_area_attack_refusal_logged_ = true;
  util::LogWarn(
      "[Field {}] mob {} reported area dropped: {} (logged once per field)",
      field_id(), mob_id, reason);
}

void Field::UpdateUserBombs(const FieldClock::time_point now) {
  if (!has_active_user_bomb_) {
    return;
  }
  std::array<uint32_t, kMaxUserBombBearersPerTick> bearers{};
  size_t bearer_count = 0;
  bool any_active = false;
  for (const user::User* user : user_pool_.users()) {
    if (const std::optional<user::UserBombState>& bomb =
            user->buffs().user_bomb();
        bomb.has_value()) {
      any_active = true;
      if (bearer_count < bearers.size() && now >= bomb->explode_at) {
        bearers[bearer_count++] = user->character_id();
      }
    }
  }
  if (!any_active) {
    has_active_user_bomb_ = false;
    return;
  }
  for (const uint32_t bearer_id : std::span(bearers).first(bearer_count)) {
    ExplodeUserBomb(bearer_id, now);
  }
}

void Field::ExplodeUserBomb(const uint32_t bearer_id,
                            const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  user::User* bearer = user_pool_.Find(bearer_id);
  if (bearer == nullptr) {
    return;
  }
  const std::optional<user::UserBombState>& armed = bearer->buffs().user_bomb();
  if (!armed.has_value()) {
    return;
  }
  const user::UserBombState bomb = *armed;
  bearer->buffs().set_user_bomb(std::nullopt);
  const int32_t skill = mob::MobSkillIdValue(mob::MobSkillId::kUserBomb);
  const int32_t reason = mob::MobSkillReason(skill, bomb.level);
  const stat::TemporaryStatEntry* held = bearer->buffs().temporary_stats().Get(
      stat::CharacterTemporaryStat::kExplosion);
  if (bearer->dead() || held == nullptr || held->reason != reason) {
    util::LogDebug("[Field {}] {} UserBomb level {} dropped: no longer held",
                   field_id(), bearer_id, bomb.level);
    return;
  }
  const wz::MobSkillLevelData* data =
      bomb.level >= kFirstMobSkillLevel
          ? wz::SkillInfo::Get().GetMobSkillLevelData(skill, bomb.level)
          : nullptr;
  if (data == nullptr) {
    util::LogWarn("[Field {}] {} UserBomb level {} has no data: dropped",
                  field_id(), bearer_id, bomb.level);
    bearer->buffs().ResetTemporaryStatByStat(
        stat::CharacterTemporaryStat::kExplosion);
    return;
  }
  const user::FieldPosition at = bearer->position();
  const mob::MobRect blast =
      mob::MakeMobRect(mob::MobRect{.left = data->bomb_lt.x,
                                    .top = data->bomb_lt.y,
                                    .right = data->bomb_rb.x,
                                    .bottom = data->bomb_rb.y},
                       at.x, at.y, FieldUserFacesLeft(*bearer));
  const int32_t blast_damage = std::max(data->x, 0);
  std::array<net::packets::user::ExplodeVictim,
             constants::kMaxUserExplodeTargets>
      victims{};
  size_t victim_count = 0;
  for (const user::User* user : user_pool_.users()) {
    if (victim_count == victims.size()) {
      break;
    }
    if (user->dead() ||
        !blast.Contains(user->position().x, user->position().y)) {
      continue;
    }
    victims[victim_count++] = net::packets::user::ExplodeVictim{
        .character_id = user->character_id(),
        .damage =
            std::min(blast_damage, user->character_data().character_stat().hp)};
  }
  const std::span<const net::packets::user::ExplodeVictim> hit =
      std::span(victims).first(victim_count);
  user_pool_.Broadcast(
      net::packets::user::UserExplode(bearer_id, reason, at.x, at.y, hit));
  bearer->buffs().ResetTemporaryStatByStat(
      stat::CharacterTemporaryStat::kExplosion);
  for (const net::packets::user::ExplodeVictim& victim : hit) {
    if (user::User* user = user_pool_.Find(victim.character_id);
        user != nullptr && !user->dead() && victim.damage > 0) {
      user->stat().IncHp(-victim.damage);
    }
  }
}

bool Field::CanStartCashWeather() const {
  return !cash_weather_ && weather_.item_id == 0 &&
         running_encounter() == nullptr;
}

void Field::StartCashWeather(const int32_t item_id,
                             const std::string_view speaker,
                             const std::string_view message,
                             const FieldClock::time_point now) {
  cash_weather_ = CashWeather{
      .item_id = item_id,
      .text = FormatCashWeatherText(
          wz::StringInfo::Get().GetItemMessage(item_id), speaker, message),
      .end = now + constants::kCashWeatherDuration};
  BlowWeather(item_id, cash_weather_->text,
              std::chrono::duration_cast<std::chrono::milliseconds>(
                  constants::kCashWeatherDuration));
  const wz::ItemTemplate* weather = wz::ItemInfo::Get().GetItem(item_id);
  const int32_t state_item_id =
      weather != nullptr ? weather->state_change_item() : 0;
  const wz::ItemTemplate* state_item =
      state_item_id != 0 ? wz::ItemInfo::Get().GetItem(state_item_id) : nullptr;
  if (state_item == nullptr) {
    return;
  }
  const item::StatChangeEffect effect = item::GetStatChangeEffect(*state_item);
  if (effect.RefusedWhole() || effect.buff.empty() ||
      effect.buff.duration_ms <= 0 || !effect.buff.AllowsField(field_id())) {
    util::LogWarn("[Field {}] weather {} buff {} is not applied", field_id(),
                  item_id, state_item_id);
    return;
  }
  for (user::User* user : user_pool_.users()) {
    if (!user->dead()) {
      user->buffs().ApplyItemBuff(effect.buff, state_item_id, now);
    }
  }
}

void Field::OnUserDied(user::User& user) {
  const FieldClock::time_point now = FieldClock::now();
  const MobActionScope scope(*this, now);
  CountMobBuffStageDeath(now);
  ReleaseVampDeath(user.character_id(), now);
  ReleaseGather(user, now);
  if (instance_ != nullptr) {
    instance_->OnUserDied(user, field_id());
  }
}

TransferTarget Field::DeathReturnTarget(const user::User& user) const {
  const auto death_return_override = [this,
                                      &user] -> std::optional<TransferTarget> {
    const std::optional<int32_t> override_field =
        instance_->DeathReturnOverride(field_id());
    if (!override_field || !instance_->Contains(*override_field) ||
        instance_->IsOutOfLivesIn(user.character_id(), *override_field)) {
      return std::nullopt;
    }
    const wz::FieldTemplate* destination =
        wz::FieldInfo::Get().GetField(*override_field);
    if (destination == nullptr) {
      return std::nullopt;
    }
    return TransferTarget{
        .field_id = *override_field,
        .instance = instance_->id(),
        .portal = static_cast<uint8_t>(FirstStartPoint(*destination)),
        .spawn_position = std::nullopt,
        .revive = true,
        .white_fade_in_out = false,
        .overlap_screen = false};
  };
  if (instance_ != nullptr &&
      (instance_->lives() == nullptr ||
       instance_->lives()->LivesLeft(user.character_id()) > 0)) {
    if (std::optional<TransferTarget> override_target =
            death_return_override()) {
      return *override_target;
    }
  }
  const int32_t return_field = field_template_->return_map();
  const bool current_field =
      field_template_->revive_cur_field() != 0 &&
      (instance_ == nullptr || instance_->lives() == nullptr);
  if (current_field || (instance_ != nullptr && RespawnsInRoom(user))) {
    return TransferTarget{
        .field_id = field_id(),
        .instance = instance_ != nullptr ? instance_->id() : kSharedInstance,
        .portal = static_cast<uint8_t>(FirstStartPoint(*field_template_)),
        .spawn_position = std::nullopt,
        .revive = true,
        .white_fade_in_out = false,
        .overlap_screen = false};
  }
  if (instance_ != nullptr) {
    if (std::optional<TransferTarget> override_target =
            death_return_override()) {
      return *override_target;
    }
    const wz::FieldTemplate* abode =
        instance_->boss_entry() != nullptr && return_field != field_id() &&
                instance_->Contains(return_field) &&
                !instance_->IsOutOfLivesIn(user.character_id(), return_field)
            ? wz::FieldInfo::Get().GetField(return_field)
            : nullptr;
    if (abode == nullptr) {
      TransferTarget exit = instance_->ExitTarget();
      exit.revive = true;
      return exit;
    }
    return TransferTarget{
        .field_id = return_field,
        .instance = instance_->id(),
        .portal = static_cast<uint8_t>(FirstStartPoint(*abode)),
        .spawn_position = std::nullopt,
        .revive = true,
        .white_fade_in_out = false,
        .overlap_screen = false};
  }
  if (return_field > 0 && return_field != kNoTargetField &&
      return_field != field_id()) {
    if (const wz::FieldTemplate* destination =
            wz::FieldInfo::Get().GetField(return_field)) {
      return TransferTarget{
          .field_id = return_field,
          .instance = kSharedInstance,
          .portal = static_cast<uint8_t>(FirstStartPoint(*destination)),
          .spawn_position = std::nullopt,
          .revive = true,
          .white_fade_in_out = false,
          .overlap_screen = false};
    }
  }
  return TransferTarget{
      .field_id = field_id(),
      .instance = kSharedInstance,
      .portal = static_cast<uint8_t>(NearestStartPoint(user.position(), 0)),
      .spawn_position = std::nullopt,
      .revive = true,
      .white_fade_in_out = false,
      .overlap_screen = false};
}

bool Field::RespawnsInRoom(const user::User& user) const {
  const InstanceLives* lives = instance_->lives();
  return lives != nullptr && lives->config().respawn_in_room &&
         lives->IsLivesField(field_id()) &&
         lives->LivesLeft(user.character_id()) > 0;
}

TransferTarget Field::UpgradeTombReviveTarget(const user::User& user) const {
  return TransferTarget{
      .field_id = field_id(),
      .instance = instance_ != nullptr ? instance_->id() : kSharedInstance,
      .portal = static_cast<uint8_t>(NearestStartPoint(user.position(), 0)),
      .spawn_position = std::nullopt,
      .revive = true,
      .white_fade_in_out = false,
      .overlap_screen = false};
}

reward::RewardRates Field::UserRewardRates(user::User* const user,
                                           const int32_t mob_drop_r) const {
  reward::UserRewardBonus bonus;
  if (user != nullptr) {
    const int64_t now_millis = util::NowUnixMillis();
    bonus = reward::GetUserRewardBonus(user->buffs().temporary_stats(),
                                       user->stat().passive_skill_data(),
                                       user->stat().secondary_stat());
    bonus.drop_r += donor::ItemDropBonus(*user) +
                    (user->donor().Has(donor::Perk::kDrop) ? 2 : 0);
    bonus.meso_r += user->donor().Has(donor::Perk::kMeso) ? 7 : 0;
    const int32_t coupon = user->stat().mutable_exp_coupon().DropBonusRate(
        user->character_data(), now_millis);
    bonus.meso_r += coupon;
    bonus.drop_r += coupon;
  }
  bonus.drop_r += mob_drop_r;
  reward::RewardRates rates =
      reward::MakeRewardRates(server::GetServerSettings().drop_rate,
                              server::GetServerSettings().meso_rate, bonus);
  rates.field = reward_modifiers_;
  return rates;
}

FieldMobProfile Field::ResolveMobProfile(const int32_t template_id) const {
  const mob::Mob* live = nullptr;
  for (const mob::Mob& mob : mob_pool_->mobs()) {
    if (mob.dead() || mob::IsSeperateSoulDummy(mob) ||
        mob.template_id() != template_id) {
      continue;
    }
    if (live == nullptr || (live->elite_grade() != mob::kNotElite &&
                            mob.elite_grade() == mob::kNotElite)) {
      live = &mob;
      if (mob.elite_grade() == mob::kNotElite) {
        break;
      }
    }
  }
  const server::ServerSettings& settings = server::GetServerSettings();
  const mob::MobSpawnStats spawn_stats =
      mob::GetMobSpawnStats(field_id_, template_id, mob_pool_->buffed());
  const bool buffed = mob_pool_->buffed() && spawn_stats.forced_stat != nullptr;
  if (live != nullptr) {
    const int32_t maple_points =
        live->maple_point_reward() > 0
            ? settings.ApplyNxRate(live->maple_point_reward())
            : 0;
    return {.mob_template = &live->mob_template(),
            .max_hp = live->max_hp(),
            .maple_points = maple_points,
            .buffed = buffed};
  }
  const wz::MobTemplate* mob_template =
      mob_pool_->HitTemplateOf(nullptr, template_id);
  if (mob_template == nullptr) {
    return {};
  }
  const int64_t max_hp = mob_template->final_max_hp() > 0
                             ? mob_template->final_max_hp()
                             : mob_template->max_hp();
  const int32_t base_maple_points =
      mob_template != mob_pool_->ChannelTemplateOf(template_id)
          ? mob::MobMaplePoints(*mob_template)
          : spawn_stats.maple_points;
  const int32_t maple_points =
      settings.mob_maple_points_enabled && base_maple_points > 0
          ? settings.ApplyNxRate(base_maple_points)
          : 0;
  return {.mob_template = mob_template,
          .max_hp = max_hp,
          .maple_points = maple_points,
          .buffed = buffed};
}

size_t Field::CollectMobTemplates(const std::span<int32_t> out) const {
  size_t count = 0;
  const auto add = [&](const int32_t template_id) {
    if (template_id <= 0 || count == out.size() ||
        std::ranges::contains(out.first(count), template_id)) {
      return;
    }
    if (ResolveMobProfile(template_id).mob_template == nullptr) {
      return;
    }
    out[count++] = template_id;
  };
  for (const mob::Mob& mob : mob_pool_->mobs()) {
    if (!mob.dead() && !mob::IsSeperateSoulDummy(mob)) {
      add(mob.template_id());
    }
  }
  for (const MobGen& gen : mob_pool_->gens()) {
    if (gen.life != nullptr) {
      add(gen.life->id);
    }
  }
  std::ranges::sort(
      out.first(count), [&](const int32_t left, const int32_t right) {
        const FieldMobProfile left_profile = ResolveMobProfile(left);
        const FieldMobProfile right_profile = ResolveMobProfile(right);
        const int32_t left_level = left_profile.mob_template != nullptr
                                       ? left_profile.mob_template->level()
                                       : 0;
        const int32_t right_level = right_profile.mob_template != nullptr
                                        ? right_profile.mob_template->level()
                                        : 0;
        return std::pair(left_level, left) < std::pair(right_level, right);
      });
  return count;
}

size_t Field::DropRewards(const wz::MobTemplate& mob, const int16_t x,
                          const int16_t y, const uint32_t source_id,
                          const std::span<const uint32_t> killers,
                          const std::chrono::milliseconds delay,
                          const FieldClock::time_point now,
                          const int32_t mob_drop_r) {
  const std::shared_ptr<const reward::RewardInfo> rewards = channel_->rewards;
  if (rewards == nullptr || channel_->rng == nullptr) {
    return 0;
  }
  util::Rng& rng = *channel_->rng;
  std::array<uint16_t, constants::kMaxRewardsPerKill> quests{};
  size_t quest_count = 0;
  const auto add_quest = [&](const uint16_t quest_id) {
    if (quest_id == 0 || quest_count == quests.size() ||
        std::ranges::contains(std::span(quests).first(quest_count), quest_id)) {
      return;
    }
    for (const uint32_t killer : killers) {
      if (const user::User* user = user_pool_.Find(killer);
          user != nullptr &&
          quest::GetQuestState(user->character_data(), quest_id) ==
              quest::QuestState::kPerform) {
        quests[quest_count++] = quest_id;
        return;
      }
    }
  };
  if (const reward::MobReward* table = rewards->GetMob(mob.template_id())) {
    for (const reward::RewardEntry& entry : rewards->entries(*table)) {
      add_quest(entry.quest_id);
    }
  }
  for (const reward::GlobalReward& global : rewards->globals()) {
    add_quest(global.entry.quest_id);
  }

  const uint32_t owner = killers.empty() ? 0 : killers.front();
  const int64_t now_millis = util::NowUnixMillis();
  // The owner's buffs and items raise the whole kill's drops
  const reward::RewardRates rates =
      UserRewardRates(user_pool_.Find(owner), mob_drop_r);
  reward::RewardRollList rolls;
  reward::Roll(*rewards, mob, rates, std::span(quests).first(quest_count), rng,
               rolls);
  const auto count = static_cast<int32_t>(rolls.size);
  constexpr size_t kMaxBatchedViewers = 32;
  std::array<std::optional<net::ClientSocket::SendBatch>, kMaxBatchedViewers>
      sends;
  if (count > 1) {
    const auto viewers = user_pool_.users();
    for (size_t i = 0; i < std::min(viewers.size(), sends.size()); ++i) {
      sends[i].emplace(viewers[i]->socket());
    }
  }
  const wz::StaticFoothold* drop_floor = nullptr;
  if (count > 0) {
    if (const std::optional<FootholdPoint> floor =
            foothold_index_.GetFootholdUnderneath(
                x, y - constants::kDropFloorSearchRise)) {
      drop_floor = field_template_->GetFoothold(floor->foothold);
    }
  }
  size_t dropped = 0;
  for (int32_t i = 0; i < count; ++i) {
    const reward::RewardRoll& roll = rolls.rolls[i];
    Drop drop;
    if (item::IsMonsterCard(roll.item_id)) {
      for (const uint32_t killer : killers) {
        const user::User* user = user_pool_.Find(killer);
        if (user != nullptr && drop.visible_count < kMaxDropViewers &&
            monster_book::GetCount(user->character_data(), roll.item_id) <
                constants::kMonsterCardMaxCount) {
          drop.visible_to[drop.visible_count++] = killer;
        }
      }
      if (drop.visible_count == 0 && !killers.empty()) {
        continue;
      }
    }
    if (roll.item_id != 0) {
      std::expected<item::ItemSlot, item::ItemCreateError> created =
          item::CreateItem(
              item::ItemGrant{
                  .item_id = roll.item_id,
                  .count = roll.count,
                  .source = item::ItemSource::kMobDrop,
                  .period_millis = 0,
                  .variance = item::ItemVariance::kNormal,
                  .potential = reward_modifiers_ != nullptr &&
                                       reward_modifiers_->guaranteed_potential
                                   ? item::ItemPotential::kGuaranteedDropRoll
                                   : item::ItemPotential::kDropRoll},
              now_millis, rng);
      if (!created) {
        util::LogError("[Field {}] Mob {} reward {} x{} not created: {}",
                       field_id(), mob.template_id(), roll.item_id, roll.count,
                       item::ItemCreateErrorName(created.error()));
        continue;
      }
      drop.item = std::move(*created);
      drop.period_minutes = roll.period_minutes;
      drop.share_with_party =
          runs_party_quest() &&
          std::ranges::contains(
              instance_->party_quest()->definition().shared_pickups,
              roll.item_id);
    } else {
      drop.meso = roll.meso;
    }
    drop.owner_id = item::IsMonsterCard(roll.item_id) && drop.visible_count != 0
                        ? drop.visible_to.front()
                        : owner;
    drop.own_type = RewardOwnType(mob, owner);
    drop.explosive = drop.own_type == DropOwnType::kExplosive;
    if (roll.quest_id != 0) {
      for (const uint32_t killer : killers) {
        const user::User* user = user_pool_.Find(killer);
        if (user != nullptr && drop.visible_count < kMaxDropViewers &&
            quest::GetQuestState(user->character_data(), roll.quest_id) ==
                quest::QuestState::kPerform) {
          drop.visible_to[drop.visible_count++] = killer;
        }
      }
    }
    drop.source_id = source_id;
    drop.from_mob = true;
    const DropPoint end = GetDropEndPointFromFoothold(
        *field_template_, drop_floor, y,
        x + ((2 * i - (count - 1)) * constants::kDropSpacing / 2));
    drop.x = end.x;
    drop.y = end.y;
    drop.start_x = x;
    drop.start_y = y;
    drop.created = now + delay;
    drop.expires = drop.created + constants::kDropExpireTime;
    pools_->drop_pool.Spawn(std::move(drop), now, user_pool_);
    ++dropped;
  }
  return dropped;
}

std::optional<ObjectId> Field::DropFromCharacter(
    std::optional<item::ItemSlot> item, const int32_t meso,
    const uint32_t character_id, const int16_t x, const int16_t y,
    const FieldClock::time_point now, const int64_t inventory_sn) {
  Drop drop;
  drop.item = std::move(item);
  drop.inventory_sn = inventory_sn;
  drop.meso = meso;
  drop.source_id = character_id;
  drop.pet_may_pick_up = false;
  const DropPoint end =
      GetDropEndPoint(*field_template_, foothold_index_, x, y, x);
  drop.x = end.x;
  drop.y = end.y;
  drop.start_x = x;
  drop.start_y = y;
  drop.created = now;
  drop.expires = now + constants::kDropExpireTime;
  if (drop.item && inventory_sn == 0) {
    const wz::ItemTemplate* source =
        wz::ItemInfo::Get().GetItem(item::Base(*drop.item).item_id);
    if (source != nullptr && item::IsErasedWhenDropped(*drop.item, *source)) {
      drop.fading_out = true;
      drop.pickable = false;
      drop.expires = now + constants::kFadingOutDropLifetime;
    } else {
      item::ClearStorableAfterTrade(*drop.item);
    }
  }
  const bool item_drop = drop.item.has_value();
  const ObjectId id = pools_->drop_pool.Spawn(std::move(drop), now, user_pool_);
  if (item_drop && pools_->reactor_pool.has_find_item_events()) {
    pools_->reactor_pool.QueueFindItem({.drop_id = id,
                                        .dropper_id = character_id,
                                        .at = now + kReactorFindItemDelay});
  }
  return id;
}

int32_t Field::GetDamageReduceAreaX(const user::User& user) const {
  // 0x14AA350 asks GetAffectAreaByPoint 0x4BBB20 for 42111004 both times
  constexpr int32_t kDamageReduceAreaSkill =
      skill::SkillIdValue(skill::SkillId::kKanna3BlossomBarrier);
  const FieldPoint at{.x = user.position().x, .y = user.position().y};
  const world::party::PartyMembers& party = user.party().party_members();
  int32_t best = 0;
  for (const AffectedArea& area : pools_->affected_area_pool.areas()) {
    if (area.skill_id != kDamageReduceAreaSkill || !area.rect.Contains(at) ||
        (area.owner_id != user.character_id() &&
         (party.party_id == 0 || !party.FindSlot(area.owner_id)))) {
      continue;
    }
    if (const wz::SkillEntry* skill =
            wz::SkillInfo::Get().GetSkill(area.skill_id)) {
      best = std::max(best, skill->GetLevelData(area.level).x());
    }
  }
  return best;
}

int32_t Field::GetSmokescreenY(const user::User& user) const {
  constexpr int32_t kSmokescreen =
      skill::SkillIdValue(skill::SkillId::kShadowerSmokescreen);
  const FieldPoint at{.x = user.position().x, .y = user.position().y};
  const world::party::PartyMembers& party = user.party().party_members();
  int32_t best = 0;
  for (const AffectedArea& area : pools_->affected_area_pool.areas()) {
    if (area.skill_id != kSmokescreen ||
        !area.rect.Contains(at, constants::kAreaDotRectSlack) ||
        (area.owner_id != user.character_id() &&
         (party.party_id == 0 || !party.FindSlot(area.owner_id)))) {
      continue;
    }
    if (const wz::SkillEntry* skill =
            wz::SkillInfo::Get().GetSkill(area.skill_id)) {
      best = std::max(best, skill->GetLevelData(area.level).y());
    }
  }
  return best;
}

Ar01AreaPad Field::GetAr01AreaPad(const user::User& user,
                                  const FieldClock::time_point now) const {
  const world::party::PartyMembers& party = user.party().party_members();
  return pools_->affected_area_pool.GetAr01AreaPad(Ar01AreaQuery{
      .character_id = user.character_id(),
      .team = static_cast<uint32_t>(user.remote_state().team),
      .party_ids = party.party_id != 0
                       ? std::span<const uint32_t>(party.character_ids)
                       : std::span<const uint32_t>(),
      .point = {.x = user.position().x, .y = user.position().y},
      .now = now});
}

std::optional<ObjectId> Field::SpawnSkillDrop(
    const user::User& owner, const int32_t item_id, const int32_t skill_id,
    const int16_t x, const int16_t y, const std::chrono::milliseconds lifetime,
    const FieldClock::time_point now) {
  if (channel_->rng == nullptr) {
    return std::nullopt;
  }
  std::expected<item::ItemSlot, item::ItemCreateError> created =
      item::CreateItem(item::ItemGrant{.item_id = item_id,
                                       .count = 1,
                                       .source = item::ItemSource::kMobDrop,
                                       .period_millis = 0,
                                       .variance = item::ItemVariance::kNormal},
                       util::NowUnixMillis(), *channel_->rng);
  if (!created) {
    util::LogWarn("[Field {}] {} skill {} drop {} not created: {}", field_id(),
                  owner.character_id(), skill_id, item_id,
                  item::ItemCreateErrorName(created.error()));
    return std::nullopt;
  }
  Drop drop;
  drop.item = std::move(*created);
  drop.owner_id = owner.character_id();
  drop.own_type = DropOwnType::kUser;
  drop.visible_to[0] = owner.character_id();
  drop.visible_count = 1;
  drop.source_id = static_cast<uint32_t>(skill_id);
  drop.pet_may_pick_up = false;
  drop.pickable = false;
  const DropPoint end =
      GetDropEndPoint(*field_template_, foothold_index_, x, y, x);
  drop.x = end.x;
  drop.y = end.y;
  drop.start_x = x;
  drop.start_y = y;
  drop.created = now;
  drop.expires = now + lifetime;
  return pools_->drop_pool.Spawn(std::move(drop), now, user_pool_);
}

void Field::AbsorbSoulOrb(const user::User& killer, const DeadMob& mob,
                          const FieldClock::time_point now) {
  if (pools_->drop_pool.size() >= constants::kMaxDropsPerField) {
    return;
  }
  item::ItemSlotBundle orb;
  orb.base.item_id = constants::kSoulOrbItemId;
  Drop drop;
  drop.item = std::move(orb);
  drop.owner_id = killer.character_id();
  drop.own_type = DropOwnType::kUser;
  drop.source_id = mob.object_id;
  drop.pet_may_pick_up = false;
  drop.pickable = false;
  const DropPoint end =
      GetDropEndPoint(*field_template_, foothold_index_, mob.x, mob.y, mob.x);
  drop.x = end.x;
  drop.y = end.y;
  drop.start_x = mob.x;
  drop.start_y = mob.y;
  // OnDropLeaveField 0x6F1B60 waits for DROP +80 before the orb flies
  drop.created = now + GetMobDropDelay(*mob.mob_template, mob.hit_delay);
  drop.expires = drop.created;
  const ObjectId id = pools_->drop_pool.Spawn(std::move(drop), now, user_pool_);
  pools_->drop_pool.Remove(id, DropLeaveType::kPickedUpByUser,
                           killer.character_id(), user_pool_);
}

bool Field::ExplodeSkillDrop(const user::User& owner, const ObjectId drop_id,
                             const std::chrono::milliseconds delay) {
  const Drop* drop = pools_->drop_pool.Find(drop_id);
  if (drop == nullptr || drop->owner_id != owner.character_id() ||
      drop->pickable) {
    return false;
  }
  pools_->drop_pool.Explode(drop_id, owner.character_id(), delay, user_pool_);
  return true;
}

void Field::RemoveSkillDrop(const ObjectId drop_id) {
  pools_->drop_pool.Remove(drop_id, DropLeaveType::kByTimeOut, 0, user_pool_);
}

std::optional<ObjectId> Field::DropReactorItem(
    const int32_t item_id, const int32_t count, const int16_t x,
    const int16_t y, const uint32_t reactor_id, const uint32_t owner_id,
    const FieldClock::time_point now, const std::optional<int32_t> target_x,
    const ReactorDropKind kind) {
  if (channel_->rng == nullptr) {
    return std::nullopt;
  }
  item::ItemPotential potential = item::ItemPotential::kNone;
  if (kind == ReactorDropKind::kBossBox) {
    potential =
        reward_modifiers_ != nullptr && reward_modifiers_->guaranteed_potential
            ? item::ItemPotential::kGuaranteedDropRoll
            : item::ItemPotential::kDropRoll;
  }
  std::expected<item::ItemSlot, item::ItemCreateError> created =
      item::CreateItem(item::ItemGrant{.item_id = item_id,
                                       .count = count,
                                       .source = item::ItemSource::kReactorDrop,
                                       .period_millis = 0,
                                       .variance = item::ItemVariance::kNormal,
                                       .potential = potential},
                       util::NowUnixMillis(), *channel_->rng);
  if (!created) {
    util::LogWarn("[Field {}] Reactor {} item {} x{} not created: {}",
                  field_id(), reactor_id, item_id, count,
                  item::ItemCreateErrorName(created.error()));
    return std::nullopt;
  }
  Drop drop;
  drop.item = std::move(*created);
  drop.owner_id = owner_id;
  drop.own_type = owner_id != 0 ? DropOwnType::kUser : DropOwnType::kFreeForAll;
  if (kind == ReactorDropKind::kBossBox) {
    drop.own_type = DropOwnType::kExplosive;
    drop.explosive = true;
  }
  if (kind == ReactorDropKind::kOwnerOnly && owner_id != 0) {
    drop.visible_to[0] = owner_id;
    drop.visible_count = 1;
  }
  drop.source_id = kNoDropSource;
  const DropPoint end = GetDropEndPoint(*field_template_, foothold_index_, x, y,
                                        target_x.value_or(x));
  drop.x = end.x;
  drop.y = end.y;
  drop.start_x = x;
  drop.start_y = y;
  drop.created = now;
  drop.expires = now + constants::kDropExpireTime;
  return pools_->drop_pool.Spawn(std::move(drop), now, user_pool_);
}

bool Field::DropReactorReward(const ObjectId reactor_id, const uint32_t owner,
                              const FieldClock::time_point now) {
  const Reactor* reactor = pools_->reactor_pool.Find(reactor_id);
  if (reactor == nullptr || reactor->reactor_template == nullptr ||
      channel_->rewards == nullptr || channel_->rng == nullptr) {
    util::LogWarn("[Field {}] reactor {} reward refused: no such reactor",
                  field_id(), reactor_id);
    return false;
  }
  const int32_t template_id = reactor->reactor_template->template_id();
  if (channel_->rewards->GetReactor(template_id) == nullptr) {
    util::LogWarn("[Field {}] reactor {} ({}) has no reactor reward table",
                  field_id(), reactor_id, template_id);
    return false;
  }
  const int16_t x = reactor->x;
  const int16_t y = reactor->y;
  reward::RewardRollList drops;
  reward::RollReactor(*channel_->rewards, template_id, {}, {}, *channel_->rng,
                      drops);
  const std::span<const reward::RewardRoll> rolled = drops.view();
  const auto total = static_cast<int32_t>(rolled.size());
  size_t dropped = 0;
  for (int32_t position = 0; position < total; ++position) {
    if (pools_->drop_pool.size() >= constants::kMaxDropsPerField) {
      break;
    }
    const int32_t target_x =
        x + (2 * position - (total - 1)) * constants::kDropSpacing / 2;
    const reward::RewardRoll& roll = rolled[static_cast<size_t>(position)];
    if (DropReactorItem(roll.item_id, roll.count, x, y, reactor_id, owner, now,
                        target_x, ReactorDropKind::kBossBox)) {
      ++dropped;
    }
  }
  util::LogInfo("[Field {}] reactor {} ({}) reward: {} rolled, {} dropped",
                field_id(), reactor_id, template_id, rolled.size(), dropped);
  return true;
}

std::optional<ObjectId> Field::SpawnMobDrop(const user::User& user,
                                            const ObjectId mob_id, Drop drop,
                                            const FieldClock::time_point now) {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return std::nullopt;
  }
  drop.owner_id = user.character_id();
  drop.own_type = DropOwnType::kUser;
  drop.source_id = mob_id;
  drop.from_mob = true;
  const DropPoint end = GetDropEndPoint(*field_template_, foothold_index_,
                                        mob->x(), mob->y(), mob->x());
  drop.x = end.x;
  drop.y = end.y;
  drop.start_x = mob->x();
  drop.start_y = mob->y();
  drop.created = now;
  drop.expires = now + constants::kDropExpireTime;
  return pools_->drop_pool.Spawn(std::move(drop), now, user_pool_);
}

std::optional<ObjectId> Field::DropMesoFromMob(
    const user::User& user, const ObjectId mob_id, const int32_t meso,
    const FieldClock::time_point now) {
  if (meso <= 0) {
    return std::nullopt;
  }
  Drop drop;
  drop.meso = meso;
  drop.pickable = false;
  drop.pet_may_pick_up = false;
  return SpawnMobDrop(user, mob_id, std::move(drop), now);
}

std::optional<ObjectId> Field::DropStolenItem(
    const user::User& user, const ObjectId mob_id,
    const FieldClock::time_point now) {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || channel_->rewards == nullptr ||
      channel_->rng == nullptr) {
    return std::nullopt;
  }
  const std::optional<reward::RewardRoll> roll = reward::RollStealItem(
      *channel_->rewards, mob->template_id(), *channel_->rng);
  if (!roll) {
    return std::nullopt;
  }
  return DropItemFromMob(user, mob_id, roll->item_id, roll->count,
                         roll->period_minutes, now);
}

std::optional<ObjectId> Field::DropItemFromMob(
    const user::User& user, const ObjectId mob_id, const int32_t item_id,
    const int32_t count, const int32_t period_minutes,
    const FieldClock::time_point now) {
  if (channel_->rng == nullptr) {
    return std::nullopt;
  }
  std::expected<item::ItemSlot, item::ItemCreateError> created =
      item::CreateItem(
          item::ItemGrant{.item_id = item_id,
                          .count = count,
                          .source = item::ItemSource::kMobDrop,
                          .period_millis = 0,
                          .variance = item::ItemVariance::kNormal,
                          .potential = item::ItemPotential::kDropRoll},
          util::NowUnixMillis(), *channel_->rng);
  if (!created) {
    util::LogWarn("[Field {}] Mob item {} x{} not created: {}", field_id(),
                  item_id, count, item::ItemCreateErrorName(created.error()));
    return std::nullopt;
  }
  Drop drop;
  drop.item = std::move(*created);
  drop.period_minutes = period_minutes;
  drop.share_with_party =
      runs_party_quest() &&
      std::ranges::contains(
          instance_->party_quest()->definition().shared_pickups, item_id);
  return SpawnMobDrop(user, mob_id, std::move(drop), now);
}

size_t Field::FindMesoDrops(const user::User& user,
                            const AffectedAreaRect& rect,
                            const FieldClock::time_point now,
                            const std::span<ObjectId> out) const {
  std::array<int64_t, constants::kMaxMovedMesoDrops> distances{};
  const size_t limit = std::min(out.size(), distances.size());
  size_t count = 0;
  for (const Drop& drop : pools_->drop_pool.drops()) {
    if (limit == 0) {
      break;
    }
    if (!drop.is_money() || !drop.IsShown(now) ||
        !drop.IsVisibleTo(user.character_id()) ||
        (drop.owner_id != user.character_id() &&
         !drop.CanPickUp(user.character_id(), now)) ||
        !rect.Contains(FieldPoint{.x = drop.x, .y = drop.y})) {
      continue;
    }
    const int64_t dx = int64_t{drop.x} - user.position().x;
    const int64_t dy = int64_t{drop.y} - user.position().y;
    const int64_t distance = (dx * dx) + (dy * dy);
    size_t index = 0;
    while (index < count && distances[index] <= distance) {
      ++index;
    }
    if (index == limit) {
      continue;
    }
    for (size_t move = std::min(count, limit - 1); move > index; --move) {
      distances[move] = distances[move - 1];
      out[move] = out[move - 1];
    }
    distances[index] = distance;
    out[index] = drop.id;
    count = std::min(count + 1, limit);
  }
  return count;
}

size_t Field::TakeMesoDrops(const user::User& user,
                            const AffectedAreaRect& rect, const size_t limit,
                            const FieldClock::time_point now) {
  std::array<ObjectId, constants::kMaxMovedMesoDrops> found{};
  const size_t count = FindMesoDrops(
      user, rect, now, std::span(found).first(std::min(limit, found.size())));
  for (const ObjectId id : std::span(found).first(count)) {
    pools_->drop_pool.Remove(id, DropLeaveType::kExplode, user.character_id(),
                             user_pool_);
  }
  return count;
}

size_t Field::PushMesoDrops(const user::User& user,
                            const AffectedAreaRect& rect, const size_t limit,
                            const int32_t dx,
                            const FieldClock::time_point now) {
  std::array<ObjectId, constants::kMaxMovedMesoDrops> found{};
  const size_t count = FindMesoDrops(
      user, rect, now, std::span(found).first(std::min(limit, found.size())));
  for (const ObjectId id : std::span(found).first(count)) {
    const Drop* old = pools_->drop_pool.Find(id);
    if (old == nullptr) {
      continue;
    }
    Drop pushed = *old;
    pools_->drop_pool.Remove(id, DropLeaveType::kByScreenScroll,
                             user.character_id(), user_pool_);
    const DropPoint end = GetDropEndPoint(*field_template_, foothold_index_,
                                          pushed.x, pushed.y, pushed.x + dx);
    pushed.start_x = pushed.x;
    pushed.start_y = pushed.y;
    pushed.x = end.x;
    pushed.y = end.y;
    pushed.source_id = kNoDropSource;
    pushed.pet_may_pick_up = false;
    pools_->drop_pool.Spawn(std::move(pushed), now, user_pool_);
  }
  return count;
}

std::optional<ReactorHitResult> Field::OnReactorHit(
    const user::User& user, const ReactorHitRequest& request,
    const FieldClock::time_point now) {
  if (OnGatherHit(user, request, now)) {
    return std::nullopt;
  }
  std::optional<ReactorHitResult> result =
      pools_->reactor_pool.OnHit(user, request, now, user_pool_);
  if (result) {
    static_cast<void>(ReportReactorChange(*result, user.character_id()));
  }
  return result;
}

std::shared_ptr<const wz::MobTemplate> Field::ScaleInheritedRevive(
    const DeadMob& dead, const wz::MobTemplate& revive) const {
  const wz::MobTemplate& dying = *dead.mob_template;
  if (!dying.revive_inherits_changeable() || dead.owned_template == nullptr ||
      dying.changeable_mob() == 0 || dying.level() <= 0) {
    return nullptr;
  }
  return mob::ScaleChangeableMob(
      revive, dying.level(), FieldSpawnScaleModifiers(pools_->mob_pool), true);
}

bool Field::runs_party_quest() const {
  return instance_ != nullptr && instance_->party_quest() != nullptr;
}

InstanceReactorChanged Field::MakeInstanceReactorChanged(
    const ReactorHitResult& hit, const uint32_t character_id) const {
  return InstanceReactorChanged{.template_id = hit.template_id,
                                .object_id = hit.object_id,
                                .name = hit.name,
                                .field_id = field_id(),
                                .character_id = character_id,
                                .old_state = hit.old_state,
                                .state = hit.state,
                                .x = hit.x,
                                .y = hit.y,
                                .destroyed = hit.destroyed,
                                .broken = hit.broken};
}

bool Field::ReportReactorChange(const ReactorHitResult& hit,
                                const uint32_t character_id) {
  if (instance_ == nullptr) {
    return false;
  }
  const InstanceReactorChanged changed =
      MakeInstanceReactorChanged(hit, character_id);
  instance_->DeliverEncounterReactorChange(changed, FieldClock::now());
  if (instance_->ReportsReactorChanges()) {
    instance_->OnReactorChanged(changed);
  }
  return runs_party_quest();
}

void Field::UpdateTimedReactors(const FieldClock::time_point now) {
  std::array<ReactorHitResult, kMaxReactorTimers> timed{};
  const size_t count = pools_->reactor_pool.Update(now, user_pool_, timed);
  if (instance_ == nullptr) {
    return;
  }
  for (const ReactorHitResult& hit : std::span(timed).first(count)) {
    instance_->DeliverEncounterReactorChange(MakeInstanceReactorChanged(hit, 0),
                                             now);
  }
}

void Field::ShuffleReactors(util::Rng& rng) {
  pools_->reactor_pool.Shuffle(rng, field_template().reactor_shuffle_name());
}

bool Field::SetTaggedObjectVisible(const std::string_view tag,
                                   const bool visible, const bool smooth) {
  if (!pools_->tagged_object_pool.RememberScriptTag(*field_template_, tag,
                                                    visible)) {
    return false;
  }
  const net::packets::field::TaggedObjectVisible change{.tag = tag,
                                                        .visible = visible};
  user_pool_.Broadcast(
      smooth ? net::packets::field::SetMapTaggedObjectSmoothVisible(
                   std::span(&change, 1))
             : net::packets::field::SetMapTagedObjectVisible(
                   std::span(&change, 1)));
  return true;
}

bool Field::SetFootholdOff(const int32_t serial_number, const bool off) {
  if (serial_number <= 0 || !std::in_range<int16_t>(serial_number) ||
      field_template_->GetFoothold(serial_number) == nullptr ||
      !pools_->tagged_object_pool.RememberScriptFoothold(
          static_cast<int16_t>(serial_number), off)) {
    return false;
  }
  SetFootholdsActive(std::span(&serial_number, 1), !off);
  const net::packets::field::FootholdOnOff change{.foothold_id = serial_number,
                                                  .off = off};
  user_pool_.Broadcast(
      net::packets::field::FootHoldOnOff(std::span(&change, 1)));
  return true;
}

bool Field::SetObjectState(const std::string_view name, const int32_t state) {
  const auto found =
      std::ranges::find(object_states_, name, &ObjectState::name);
  if (found != object_states_.end()) {
    found->state = state;
  } else if (object_states_.size() < kMaxFieldObjectStates) {
    object_states_.push_back({.name = std::string(name), .state = state});
  } else {
    return false;
  }
  user_pool_.Broadcast(net::packets::field::SetObjectState(name, state));
  return true;
}

void Field::ResetObjectStates() {
  object_states_.clear();
  user_pool_.Broadcast(net::packets::field::ResetChangingObjectStates());
}

bool Field::SetReactorStateByName(const std::string_view name,
                                  const int32_t state) {
  const Reactor* reactor = pools_->reactor_pool.FindByName(name);
  return reactor != nullptr &&
         pools_->reactor_pool.SetState(reactor->object_id, state, user_pool_);
}

std::optional<ObjectId> Field::DropItemAt(const int32_t item_id,
                                          const int32_t count, const int16_t x,
                                          const int16_t y,
                                          const FieldClock::time_point now) {
  const std::optional<ObjectId> id =
      DropReactorItem(item_id, count, x, y, 0, 0, now);
  if (id && pools_->reactor_pool.has_find_item_events()) {
    pools_->reactor_pool.QueueFindItem(
        {.drop_id = *id, .dropper_id = 0, .at = now + kReactorFindItemDelay});
  }
  return id;
}

std::optional<ObjectId> Field::DropMesoAt(const int32_t meso, const int16_t x,
                                          const int16_t y,
                                          const FieldClock::time_point now) {
  if (meso <= 0) {
    return std::nullopt;
  }
  Drop drop;
  drop.meso = meso;
  drop.own_type = DropOwnType::kFreeForAll;
  drop.source_id = kNoDropSource;
  const DropPoint end =
      GetDropEndPoint(*field_template_, foothold_index_, x, y, x);
  drop.x = end.x;
  drop.y = end.y;
  drop.start_x = x;
  drop.start_y = y;
  drop.created = now;
  drop.expires = now + constants::kDropExpireTime;
  return pools_->drop_pool.Spawn(std::move(drop), now, user_pool_);
}

bool Field::IsUserAtPortal(const user::User& user, const wz::Portal& portal) {
  return IsServerPositionNearPortal(user.position(), portal);
}

bool Field::TeleportUserToPortal(user::User& user,
                                 const wz::Portal& portal) const {
  const int32_t probe_y = portal.y - kTryRegisterTeleportFootholdProbeRise;
  if (!std::in_range<int16_t>(portal.x) || !std::in_range<int16_t>(probe_y)) {
    return false;
  }
  const std::optional<FootholdPoint> floor =
      foothold_index_.GetFootholdUnderneath(portal.x, probe_y);
  if (!floor || !std::in_range<int16_t>(floor->y)) {
    return false;
  }
  const int32_t client_stored_y = probe_y - kTryRegisterTeleportStoredRise;
  user::FieldPosition landing = user.position();
  landing.x = static_cast<int16_t>(portal.x);
  if (std::in_range<int16_t>(client_stored_y) &&
      floor->y - client_stored_y >= kRopeTeleportMinDropToFloor &&
      LadderOrRopeCoversPoint(field_template(), portal.x, client_stored_y)) {
    landing.y = static_cast<int16_t>(client_stored_y);
    landing.foothold = 0;
  } else {
    landing.y = static_cast<int16_t>(floor->y);
    landing.foothold = IsFootholdActive(floor->foothold)
                           ? static_cast<uint16_t>(floor->foothold)
                           : 0;
  }
  user.OnMove(landing);
  user.socket().SendPacket(net::packets::user::UserTeleportByCalling(
      false, net::packets::user::TeleportCallingType::kNoEcho,
      user.character_id(), landing.x, static_cast<int16_t>(probe_y)));
  return true;
}

void Field::HideInstanceClock() {
  if (clock_end_ || empty()) {
    return;
  }
  user_pool_.Broadcast(net::packets::field::DestroyClock(), nullptr);
}

std::optional<ReactorHitResult> Field::OnReactorClick(
    user::User& user, const ObjectId object_id,
    const FieldClock::time_point now) {
  const std::expected<ReactorClickPermit, ReactorClickRefusal> permit =
      pools_->reactor_pool.CheckClick(user, object_id, now);
  if (!permit) {
    pools_->reactor_pool.ResyncClick(user, object_id, now);
    return std::nullopt;
  }
  if (Encounter* encounter =
          instance_ != nullptr ? instance_->reactor_encounter() : nullptr) {
    const Reactor* reactor = pools_->reactor_pool.Find(object_id);
    EncounterContext context(*instance_, now);
    if (reactor != nullptr && reactor->reactor_template != nullptr &&
        !encounter->AllowReactorClick(
            context, user.character_id(), field_id(),
            {.object_id = reactor->object_id,
             .template_id = reactor->reactor_template->template_id(),
             .x = reactor->x,
             .y = reactor->y,
             .state = reactor->state})) {
      pools_->reactor_pool.ResyncClick(user, object_id, now);
      return std::nullopt;
    }
  }
  std::array<user::ItemDelta, kMaxReactorClickItemPairs> taken{};
  size_t taken_count = 0;
  const std::span<const int32_t> pairs = permit->consumed_items;
  for (size_t index = 0; index + 1 < pairs.size() && taken_count < taken.size();
       index += 2) {
    if (pairs[index + 1] > 0 && pairs[index + 1] <= kMaxClickItemCount) {
      taken[taken_count++] = {.item_id = pairs[index],
                              .count = -pairs[index + 1]};
    }
  }
  if (taken_count > 0 && user.inventory().ExchangeItems(
                             std::span(taken.data(), taken_count), 0, true)) {
    util::LogInfo(
        "[Reactor] {} refused for character {}: the items could "
        "not be taken",
        object_id, user.character_id());
    pools_->reactor_pool.ResyncClick(user, object_id, now);
    return std::nullopt;
  }
  std::optional<ReactorHitResult> result =
      pools_->reactor_pool.ApplyClick(*permit, now, user_pool_);
  if (!result) {
    pools_->reactor_pool.ResyncClick(user, object_id, now);
    return result;
  }
  static_cast<void>(ReportReactorChange(*result, user.character_id()));
  return result;
}

void Field::ResyncReactorClick(const user::User& user, const ObjectId object_id,
                               const FieldClock::time_point now) const {
  pools_->reactor_pool.ResyncClick(user, object_id, now);
}

std::optional<int32_t> Field::OnDropPickUp(user::User& user,
                                           const DropPickUpRequest& request,
                                           const FieldClock::time_point now) {
  using net::packets::message::DropPickUpMessageType;
  const Drop* drop = pools_->drop_pool.Find(request.drop_id);
  const user::FieldPosition& known = user.position();
  std::optional<DropPickUpMessageType> message;
  const char* refusal = nullptr;
  if (request.field_key != user.field_key()) {
    refusal = "stale field key";
  } else if (drop == nullptr || !drop->IsVisibleTo(user.character_id())) {
    refusal = "no such drop";
    message = DropPickUpMessageType::kUnavailable;
  } else if (drop->is_flowing()) {
    refusal = CheckFlowingPickUp(user, *drop, request, now);
  } else if (!drop->IsShown(now)) {
    // The pickup loop 0x6F0907 needs nState 3, landed after the delay and arc
    refusal = "the drop has not appeared yet";
    message = DropPickUpMessageType::kUnavailable;
  } else if (!drop->pickable) {
    user.inventory().RefusePickUp(DropPickUpMessageType::kCannotPickUp);
    return std::nullopt;
  } else if (!drop->CanPickUp(user.character_id(), now)) {
    refusal = "the drop belongs to another character";
    message = DropPickUpMessageType::kCannotPickUp;
  } else if (std::abs(request.x - drop->x) > constants::kDropPickUpRangeX ||
             std::abs(request.y - drop->y) > constants::kDropPickUpRangeY ||
             std::abs(known.x - drop->x) > constants::kDropPickUpRangeX ||
             std::abs(known.y - drop->y) > constants::kDropPickUpRangeY) {
    refusal = "user is not at the drop";
  }
  if (refusal != nullptr) {
    // A flowing drop is touched every frame, so its misses are expected
    const bool flowing = drop != nullptr && drop->is_flowing();
    util::WriteLogLine(
        flowing ? util::LogLevel::kDebug : util::LogLevel::kWarn,
        std::format("[Field {}] Refused pickup of drop {} by character {} at "
                    "({}, {}), server position ({}, {}): {}.",
                    field_id(), request.drop_id, user.character_id(), request.x,
                    request.y, known.x, known.y, refusal));
    user.inventory().RefusePickUp(message);
    return std::nullopt;
  }
  return CollectDrop(user, *drop, std::nullopt);
}

std::optional<int32_t> Field::OnPetDropPickUp(
    user::User& user, const pet::PetDropPickUpRequest& request,
    const FieldClock::time_point now) {
  namespace constants = game::constants;
  pet::Pet* pet = user.pets().FindPet(request.pet_index);
  const item::ItemSlotPet* owner_item =
      user.pets().FindOutPetItem(request.pet_index);
  const Drop* drop = pools_->drop_pool.Find(request.drop_id);
  const user::FieldPosition& known = user.position();
  const char* refusal = nullptr;
  if (pet == nullptr || owner_item == nullptr ||
      request.field_key != user.field_key()) {
    refusal = "no such pet";
  } else if ((owner_item->attribute & pet::kPetAttributePickUpOff) != 0) {
    refusal = "pick-up is off";
  } else if (drop == nullptr || !drop->IsShown(now) || !drop->pet_may_pick_up) {
    refusal = "no such drop";
  } else if (!drop->CanPickUp(user.character_id(), now) ||
             (!pet::HasSkill(*owner_item, pet::PetSkill::kPickUpAll) &&
              drop->own_type == DropOwnType::kUser && drop->owner_id != 0 &&
              drop->owner_id != user.character_id())) {
    refusal = "the drop belongs to another character";
  } else if (std::abs(request.x - drop->x) > constants::kPetPickUpRangeX ||
             std::abs(request.y - drop->y) > constants::kPetPickUpRangeY ||
             std::abs(request.x - known.x) > constants::kPetPickUpOwnerRangeX ||
             std::abs(request.y - known.y) > constants::kPetPickUpOwnerRangeY) {
    refusal = "out of range";
  }
  if (refusal == nullptr && drop->item.has_value()) {
    const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(drop->item_id());
    if (item == nullptr || !pet::CanPickUpItem(*owner_item, *item)) {
      refusal = "the pet cannot take the item";
    }
  }
  if (refusal != nullptr) {
    util::LogDebug("[Pet] {} pick-up of drop {} by pet {} refused: {}",
                   user.character_id(), request.drop_id, request.pet_index,
                   refusal);
    return std::nullopt;
  }
  return CollectDrop(user, *drop, pet->slot);
}

namespace {

class PartyMoneyPickUp {
 public:
  enum class Mode { kUser, kPet, kVacuum };

  PartyMoneyPickUp(user::User& picker, const UserPool& users) {
    recipients_[count_++] = &picker;
    const auto& party = picker.party().party_members();
    if (party.party_id == 0) {
      return;
    }
    for (const uint32_t id : party.character_ids) {
      if (id == 0 || id == picker.character_id() ||
          count_ == recipients_.size()) {
        continue;
      }
      auto* member = users.Find(id);
      if (member != nullptr && !member->dead() &&
          member->party().party_members().party_id == party.party_id) {
        recipients_[count_++] = member;
      }
    }
  }

  [[nodiscard]] bool Reserve(const int32_t meso) {
    if (meso <= 0) {
      return false;
    }
    const int32_t share = meso / static_cast<int32_t>(count_);
    int32_t remainder = meso;
    std::array<bool, world::party::kMaxPartyMembers> accepts{};
    for (size_t index = 1; share > 0 && index < count_; ++index) {
      accepts[index] =
          recipients_[index]->inventory().CanIncMoney(amounts_[index] + share);
      if (accepts[index]) {
        remainder -= share;
      }
    }
    if (!recipients_.front()->inventory().CanIncMoney(amounts_.front() +
                                                      remainder)) {
      return false;
    }
    amounts_.front() += remainder;
    for (size_t index = 1; index < count_; ++index) {
      if (accepts[index]) {
        amounts_[index] += share;
      }
    }
    return true;
  }

  void Credit(const Mode mode) const {
    for (size_t index = 0; index < count_; ++index) {
      if (amounts_[index] == 0) {
        continue;
      }
      auto& inventory = recipients_[index]->inventory();
      if (mode == Mode::kVacuum) {
        std::ignore = inventory.IncMoney(amounts_[index], false);
      } else {
        std::ignore =
            inventory.PickUpMoney(static_cast<int32_t>(amounts_[index]),
                                  index == 0 && mode == Mode::kUser);
      }
    }
  }

 private:
  std::array<user::User*, world::party::kMaxPartyMembers> recipients_{};
  std::array<int64_t, world::party::kMaxPartyMembers> amounts_{};
  size_t count_ = 0;
};

using VacuumPets =
    std::array<const item::ItemSlotPet*, constants::kPetSlotCount>;

VacuumPets GetVacuumPets(user::User& user) {
  VacuumPets pets{};
  const int64_t now = util::NowUnixMillis();
  for (const auto& active : user.pets().slots()) {
    if (active) {
      const auto* item = user.pets().FindOutPetItem(active->slot);
      if (item != nullptr && !item->base.IsExpired(now) &&
          !pet::IsDead(*item, now) &&
          (item->attribute & pet::kPetAttributePickUpOff) == 0) {
        pets[active->slot] = item;
      }
    }
  }
  return pets;
}

std::optional<uint8_t> VacuumPetSlot(const VacuumPets& pets, const Drop& drop,
                                     const uint32_t character_id,
                                     const FieldClock::time_point now,
                                     const wz::ItemTemplate* const info) {
  if (!drop.IsShown(now) || now >= drop.expires || drop.fading_out ||
      !drop.pet_may_pick_up || !drop.CanPickUp(character_id, now) ||
      (drop.item && info == nullptr)) {
    return std::nullopt;
  }
  for (size_t slot = 0; slot < pets.size(); ++slot) {
    const auto* candidate = pets[slot];
    if (candidate != nullptr &&
        (drop.own_type != DropOwnType::kUser || drop.owner_id == 0 ||
         drop.owner_id == character_id ||
         pet::HasSkill(*candidate, pet::PetSkill::kPickUpAll)) &&
        (info == nullptr || pet::CanPickUpItem(*candidate, *info)) &&
        !std::ranges::contains(
            candidate->exception_list(),
            info == nullptr ? constants::kPetExceptionMesos : drop.item_id())) {
      return static_cast<uint8_t>(slot);
    }
  }
  return std::nullopt;
}

}  // namespace

void Field::CollectPetVacuum(
    user::User& user, const FieldClock::time_point now,
    const std::function<void(user::User&, int32_t)>& on_script) {
  const uint32_t owner = user.character_id();
  if (pools_->drop_pool.size() == 0 || user.dead() ||
      now < user.donor().next_pet_vacuum ||
      !donor::PetVacIsActive(user, util::NowUnixMillis())) {
    return;
  }
  user.donor().next_pet_vacuum = now + std::chrono::milliseconds(500);
  struct Candidate {
    ObjectId id;
    uint8_t pet_slot;
  };
  util::FixedVector<Candidate, constants::kMaxDropsPerField> items;
  util::FixedVector<Candidate, constants::kMaxDropsPerField> scripts;
  util::FixedVector<Candidate, constants::kMaxDropsPerField> mesos;
  PartyMoneyPickUp money(user, user_pool_);
  const auto pets = GetVacuumPets(user);
  for (const auto& drop : pools_->drop_pool.drops()) {
    const auto* info =
        drop.item ? wz::ItemInfo::Get().GetItem(drop.item_id()) : nullptr;
    const auto slot = VacuumPetSlot(pets, drop, owner, now, info);
    if (!slot) {
      continue;
    }
    if (drop.is_money()) {
      if (money.Reserve(drop.meso)) {
        mesos.TryPush({.id = drop.id, .pet_slot = *slot});
      }
    } else {
      auto& destination =
          drop.inventory_sn == 0 && info->spec_run_on_pickup() != 0 ? scripts
                                                                    : items;
      destination.TryPush({.id = drop.id, .pet_slot = *slot});
    }
  }
  if (mesos.empty() && items.empty() && scripts.empty()) {
    return;
  }
  auto& owner_socket = user.socket();
  const net::ClientSocket::FlushScope flush;
  const net::ClientSocket::SendBatch owner_sends(owner_socket);
  constexpr size_t kVacuumBatchedViewers = 32;
  std::array<std::optional<net::ClientSocket::SendBatch>, kVacuumBatchedViewers>
      sends;
  const auto viewers = user_pool_.users();
  for (size_t i = 0; i < std::min(viewers.size(), sends.size()); ++i) {
    if (viewers[i] != &user) {
      sends[i].emplace(viewers[i]->socket());
    }
  }
  money.Credit(PartyMoneyPickUp::Mode::kVacuum);
  for (const auto& candidate : mesos) {
    pools_->drop_pool.Remove(candidate.id, DropLeaveType::kPickedUpByPet, owner,
                             user_pool_, candidate.pet_slot);
  }
  net::packets::wvs_context::InventoryPickupBatch batch;
  const util::ScopeExit flush_inventory([&] { batch.Flush(owner_socket); });
  const bool has_hook = instance_ != nullptr && instance_->owner() != nullptr &&
                        instance_->owner()->HasPickUpHook();
  for (const auto& candidate : items) {
    const auto* drop = pools_->drop_pool.Find(candidate.id);
    if (drop == nullptr) {
      continue;
    }
    std::optional<uint8_t> slot = candidate.pet_slot;
    if (has_hook) {
      if (!donor::PetVacIsActive(user, util::NowUnixMillis())) {
        break;
      }
      slot = VacuumPetSlot(GetVacuumPets(user), *drop, owner, FieldClock::now(),
                           wz::ItemInfo::Get().GetItem(drop->item_id()));
      if (!slot) {
        continue;
      }
    }
    std::ignore = CollectDrop(user, *drop, slot, &batch);
    if (user_pool_.Find(owner) != &user || user.dead()) {
      return;
    }
  }
  batch.Flush(user.socket());
  for (const auto& candidate : scripts) {
    constexpr user::UserActivities kPickupScriptBlockers{
        user::UserActivity::kMiniRoom, user::UserActivity::kStoreBank,
        user::UserActivity::kDirectionMode,
        user::UserActivity::kInGameDirectionMode};
    if (!on_script || channel_->script_engine == nullptr ||
        user.Busy(kPickupScriptBlockers) ||
        !std::holds_alternative<std::monostate>(
            user.conversation().npc_dialog()) ||
        !donor::PetVacIsActive(user, util::NowUnixMillis())) {
      break;
    }
    const auto& conversation = user.conversation().handle();
    if (conversation && channel_->script_engine->IsOpen(*conversation)) {
      break;
    }
    const auto* drop = pools_->drop_pool.Find(candidate.id);
    if (drop == nullptr) {
      continue;
    }
    const auto* info = wz::ItemInfo::Get().GetItem(drop->item_id());
    if (info == nullptr || info->spec_script().empty() ||
        channel_->script_engine->snapshot().Find(
            {.type = script::ScriptType::kItem, .name = info->spec_script()}) ==
            nullptr) {
      continue;
    }
    const auto slot = VacuumPetSlot(GetVacuumPets(user), *drop, owner,
                                    FieldClock::now(), info);
    if (slot) {
      if (const auto script_item = CollectDrop(user, *drop, slot, &batch);
          script_item && user_pool_.Find(owner) == &user) {
        on_script(user, *script_item);
      }
      if (user_pool_.Find(owner) != &user || user.dead()) {
        break;
      }
    }
  }
}

std::optional<int32_t> Field::CollectDrop(
    user::User& user, const Drop& drop, const std::optional<uint8_t> pet_slot,
    net::packets::wvs_context::InventoryPickupBatch* const pickup_batch) {
  using net::packets::message::DropPickUpMessageType;
  const ObjectId id = drop.id;
  const bool by_user = !pet_slot.has_value();
  const bool from_mob = drop.from_mob;
  const auto remove = [&] {
    const auto type = by_user ? DropLeaveType::kPickedUpByUser
                              : DropLeaveType::kPickedUpByPet;
    pools_->drop_pool.Remove(id, type, user.character_id(), user_pool_,
                             pet_slot.value_or(0));
  };
  if (!drop.item.has_value()) {
    if (!PickUpPartyMoney(user, drop.meso, by_user)) {
      if (by_user) {
        user.inventory().RefusePickUp(std::nullopt);
      }
      return std::nullopt;
    }
    remove();
    return std::nullopt;
  }
  if (drop.inventory_sn != 0) {
    const int64_t expire = item::Base(*drop.item).date_expire;
    if (expire != 0 && expire <= util::NowUnixMillis()) {
      pools_->drop_pool.Remove(id, DropLeaveType::kByTimeOut, 0, user_pool_);
      if (by_user) {
        user.inventory().RefusePickUp(DropPickUpMessageType::kUnavailable);
      }
      return std::nullopt;
    }
    const auto plan = inventory::PlanPlaceMany(user.character_data(),
                                               std::span(&*drop.item, 1));
    if (!plan) {
      if (by_user) {
        user.inventory().RefusePickUp(DropPickUpMessageType::kInventoryFull);
      }
      return std::nullopt;
    }
    const inventory::InventoryItem restored{.sn = drop.inventory_sn,
                                            .item = *drop.item};
    remove();
    user.inventory().ApplyPickUp(*plan, restored.item, by_user,
                                 std::span(&restored, 1), pickup_batch);
    return std::nullopt;
  }
  const int32_t item_id = item::Base(*drop.item).item_id;
  const wz::ItemTemplate* pickup = wz::ItemInfo::Get().GetItem(item_id);
  if (pickup_batch != nullptr &&
      (evolving::IsCoreItem(item_id) || item::IsMonsterCard(item_id) ||
       (pickup != nullptr && (pickup->spec_run_on_pickup() != 0 ||
                              pickup->spec_consume_on_pickup() != 0)))) {
    pickup_batch->Flush(user.socket());
  }
  const auto notify_script = [&] {
    if (pickup_batch == nullptr) {
      user.inventory().PickUpScriptItem(item_id, by_user);
    }
  };
  if (evolving::IsCoreItem(item_id)) {
    const auto* bundle = std::get_if<item::ItemSlotBundle>(&*drop.item);
    if (bundle != nullptr &&
        user.evolving().GainCore(item_id, bundle->number)) {
      remove();
    }
    if (by_user) {
      user.inventory().ApplyInventoryChange({}, true);
    }
    return std::nullopt;
  }
  // A card is recorded, never carried, so a full bag can still collect it
  if (item::IsMonsterCard(item_id)) {
    if (user.monster_book().PickUpMonsterCard(item_id, by_user)) {
      remove();
    }
    return std::nullopt;
  }
  // spec/runOnPickup: the item runs its script and is never carried
  if (pickup != nullptr && pickup->spec_run_on_pickup() != 0) {
    remove();
    notify_script();
    if (instance_ != nullptr && instance_->owner() != nullptr) {
      instance_->owner()->OnPickUp(*instance_, user, item_id, from_mob);
    }
    return item_id;
  }
  if (pickup != nullptr && pickup->spec_consume_on_pickup() != 0 &&
      constants::IsDojangPotion(item_id) && GetDojangMode(user).has_value()) {
    const auto now = FieldClock::now();
    const uint32_t source_id = drop.from_mob ? drop.source_id : kNoDropSource;
    if (!user.item_use().ApplyStatChangeItemEffect(item_id, now)) {
      if (by_user) {
        user.inventory().RefusePickUp(std::nullopt);
      }
      return std::nullopt;
    }
    remove();
    if (pickup->spec_party() != 0 &&
        user.party().party_members().party_id != 0) {
      for (user::User* member : user_pool_.users()) {
        if (member != &user && !member->dead() &&
            member->party().party_members().party_id ==
                user.party().party_members().party_id) {
          member->item_use().ApplyStatChangeItemEffect(item_id, now);
        }
      }
    }
    CountDojangBonusItem(user, source_id);
    notify_script();
    return std::nullopt;
  }
  if (pickup != nullptr && pickup->spec_consume_on_pickup() != 0 &&
      pickup->spec_deathmark() != 0) {
    remove();
    static_cast<void>(
        user.item_use().ApplyStatChangeItemEffect(item_id, FieldClock::now()));
    notify_script();
    return std::nullopt;
  }
  item::ItemSlot item = *drop.item;
  if (drop.period_minutes != 0) {
    std::visit(
        [&](auto& slot) {
          slot.base.date_expire =
              util::NowUnixMillis() +
              (int64_t{drop.period_minutes} * util::kMillisPerMinute);
        },
        item);
  }
  std::expected<inventory::InventoryChange, inventory::InventoryError> plan =
      user.inventory().PlanPickUp(item);
  if (!plan) {
    if (by_user) {
      user.inventory().RefusePickUp(DropPickUpMessageType::kInventoryFull);
    }
    return std::nullopt;
  }
  const bool share = drop.share_with_party;
  const auto viewers = drop.visible_to;
  const size_t viewer_count = drop.visible_count;
  remove();
  user.inventory().ApplyPickUp(*plan, item, by_user, {}, pickup_batch);
  if (share) {
    SharePartyQuestDrop(user, item, std::span(viewers).first(viewer_count));
  }
  if (instance_ != nullptr && instance_->owner() != nullptr) {
    if (pickup_batch != nullptr && instance_->owner()->HasPickUpHook()) {
      pickup_batch->Flush(user.socket());
    }
    instance_->owner()->OnPickUp(*instance_, user, item_id, from_mob);
  }
  return std::nullopt;
}

void Field::SharePartyQuestDrop(const user::User& picker,
                                const item::ItemSlot& item,
                                const std::span<const uint32_t> viewers) const {
  const world::party::PartyMembers& party = picker.party().party_members();
  if (!runs_party_quest() || party.party_id == 0 ||
      party.party_id != instance_->party_quest()->party_id() ||
      !instance_->IsMember(picker.character_id())) {
    return;
  }
  for (const uint32_t id : party.character_ids) {
    if (id == 0 || id == picker.character_id() ||
        (!viewers.empty() && !std::ranges::contains(viewers, id)) ||
        !instance_->IsMember(id)) {
      continue;
    }
    user::User* member = user_pool_.Find(id);
    if (member == nullptr || member->dead() ||
        member->party().party_members().party_id != party.party_id) {
      continue;
    }
    if (const auto plan = member->inventory().PlanPickUp(item)) {
      member->inventory().ApplyPickUp(*plan, item, false);
    }
  }
}

bool Field::PickUpPartyMoney(user::User& user, const int32_t meso,
                             const bool by_user) {
  PartyMoneyPickUp money(user, user_pool_);
  if (!money.Reserve(meso)) {
    return false;
  }
  money.Credit(by_user ? PartyMoneyPickUp::Mode::kUser
                       : PartyMoneyPickUp::Mode::kPet);
  return true;
}

void Field::OnPetMove(user::User& user, const uint32_t pet_index,
                      const std::span<const uint8_t> raw_path,
                      const MovePath& path) {
  pet::Pet* pet = user.pets().FindPet(pet_index);
  if (pet == nullptr) {
    return;
  }
  if (const MovePathElem* last = path.LastPositioned(); last != nullptr) {
    if (std::abs(last->x - user.position().x) >
            constants::kPetMaxOwnerDistanceX ||
        std::abs(last->y - user.position().y) >
            constants::kPetMaxOwnerDistanceY) {
      util::LogDebug("[Pet] {} move to ({}, {}) refused: far from owner",
                     user.character_id(), last->x, last->y);
      return;
    }
    pet->x = last->x;
    pet->y = last->y;
    pet->foothold = last->fh;
    pet->move_action = last->move_action;
  }
  user_pool_.BroadcastCoalesced(
      net::packets::pet::PetMove(user.character_id(), pet->slot, raw_path),
      &user);
  if (!path.elems().empty() && pools_->drop_pool.size() != 0 && !user.dead() &&
      FieldClock::now() >= user.donor().next_pet_vacuum &&
      donor::PetVacIsActive(user, util::NowUnixMillis()) &&
      !pending_pet_vacuum_.Contains(user.character_id())) {
    pending_pet_vacuum_.TryPush(user.character_id());
  }
}

void Field::OnUserMove(user::User& user,
                       const std::span<const uint8_t> raw_path,
                       const MovePath& path) const {
  if (inactive_foothold_count_ != 0 &&
      std::ranges::any_of(path.elems(), [this](const MovePathElem& elem) {
        return elem.fh != 0 && !IsFootholdActive(elem.fh);
      })) {
    return;
  }
  if (const MovePathElem* last = path.LastPositioned(); last != nullptr) {
    user.OnMove(user::FieldPosition{.x = last->x,
                                    .y = last->y,
                                    .foothold = last->fh,
                                    .move_action = last->move_action});
    if (const MultiRideDriver* seats = user.multi_ride().driver()) {
      for (const uint32_t passenger_id : seats->passengers) {
        if (user::User* passenger = passenger_id != kEmptyMultiRideSeat
                                        ? user_pool_.Find(passenger_id)
                                        : nullptr) {
          passenger->mutable_position() = user.position();
        }
      }
    }
  }
  static_cast<void>(user.combat().TakeRemoteRelay(FieldClock::now(), true));
  const auto remote_path = raw_path.first(path.size_without_trailer());
  user_pool_.BroadcastCoalesced(
      net::packets::user_pool::UserMove(user.character_id(), remote_path),
      &user);
  if (user.follow().phase == FollowPhase::kDriver) {
    user::User& passenger = *user.follow().peer;
    user_pool_.BroadcastCoalesced(net::packets::user_pool::UserMove(
                                      passenger.character_id(), remote_path),
                                  &passenger);
    const net::ClientSocket::SendBatch batch(passenger.socket());
    user_pool_.FlushBroadcasts();
    passenger.socket().SendPacket(
        net::packets::user::UserPassiveMove(raw_path));
  }
}

void Field::OnMobMove(const user::User& controller,
                      const MobMoveRequest& request,
                      const bool next_attack_possible,
                      const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  mob::Mob* mob = pools_->mob_pool.Find(request.object_id);
  if (mob == nullptr || mob->controller() != controller.character_id() ||
      request.path == nullptr) {
    return;
  }
  mob->NoteControllerMoveSn(request.ctrl_sn);
  // CMob::IsPosFixed 0xA97D40: a dummy never moves, casts or attacks
  if (mob::IsSeperateSoulDummy(*mob)) {
    controller.socket().SendPacket(net::packets::mob_pool::MobCtrlAck(
        *mob,
        net::packets::mob_pool::MobCtrlAckInfo{
            .ctrl_sn = request.ctrl_sn,
            .next_attack_possible = next_attack_possible,
            .skill_command = net::packets::mob_pool::kNoMobSkillCommand,
            .skill_level = net::packets::mob_pool::kNoMobSkillLevel,
            .forced_attack_index = net::packets::mob_pool::kNoForcedAttack}));
    return;
  }
  const std::optional<int32_t> attack =
      mob::GetMobAttackIndex(request.action >> 1);
  const bool anchored = mob->move_control() == mob::MobMoveControl::kAnchored;
  const bool guarded = mob->geometry() != nullptr;
  bool allowed = !attack || (!mob->sealed() && !mob->IsAttackBlocked(*attack));
  if (allowed && attack && guarded) {
    allowed = MobAttackGuardOf().Start(*mob, *attack, request, *this, now);
    if (allowed) {
      pools_->mob_pool.RefreshDeadline(request.object_id);
    }
    if (Encounter* encounter = running_encounter();
        allowed && encounter != nullptr) {
      EncounterContext context(*instance_, now);
      encounter->OnMobAttack(context, *mob, field_id(), *attack);
    }
  }
  if (const MovePathElem* last = request.path->LastPositioned();
      allowed && last != nullptr) {
    if (anchored) {
      const auto action = static_cast<uint8_t>((mob->move_action() & ~1U) |
                                               (last->move_action & 1U));
      mob->OnMove(mob->x(), mob->y(), action, mob->foothold());
    } else {
      mob->OnMove(last->x, last->y, last->move_action,
                  static_cast<int16_t>(last->fh));
    }
  }
  static_cast<void>(mob->ExpireStaleAttackChain(now));
  std::optional<MobSpeakPick> speak;
  if (allowed && attack) {
    const bool refusal_logged = mob->IsAttackRefused(*attack, now);
    if (guarded || AcceptsReportedMobAttack(*mob, *attack, now)) {
      if (!IsMobAttackCooling(controller, *mob, *attack, now) &&
          AcceptsMobAttackStep(controller, *mob, *attack, now)) {
        StartMobAttackCooltime(*mob, *attack, now);
        const bool attack_left = (request.action & 1U) != 0;
        static_cast<void>(mob->StartDamageSharing(*attack, now));
        speak = PickMobSpeak(mob->mob_template(), request.action >> 1, rng());
        ChainMobAttack(controller, *mob, *attack, attack_left, now);
        QueueMobCallSkills(*mob, *attack, attack_left, now);
      }
    } else if (!refusal_logged) {
      util::LogWarn(
          "[Field {}] mob {} ({}) onlyFsm attack {} by {} refused: not forced",
          field_id(), request.object_id, mob->template_id(), *attack,
          controller.character_id());
    }
  }
  std::optional<mob::MobSkillCast> cast;
  mob::MobSkillEffectMode mode = mob::MobSkillEffectMode::kWz;
  if (!mob->sealed() && static_cast<int8_t>(request.action) >= 0 &&
      mob::IsMobSkillMoveAction(request.action >> 1) &&
      !mob->PlaysForcedSkill(now)) {
    const std::expected<mob::MobSkillCast, mob::MobSkillCastRefusal> accepted =
        mob::AcceptMobSkillCast(
            *mob, mob::MobSkillCastReport{.ctrl_sn = request.ctrl_sn,
                                          .action = request.action,
                                          .target_info = request.target_info});
    const wz::MobSkillLevelData* data =
        accepted ? wz::SkillInfo::Get().GetMobSkillLevelData(
                       accepted->slot.skill, accepted->slot.level)
                 : nullptr;
    if (!accepted) {
      util::LogWarn(
          "[MobSkill] Field {} mob {} ({}) cast of target {:#x} by {} "
          "refused: {}",
          field_id(), request.object_id, mob->template_id(),
          request.target_info, controller.character_id(),
          mob::MobSkillCastRefusalName(accepted.error()));
    } else if (data != nullptr) {
      mob->mutable_skill_state().OnCast(
          accepted->slot, mob->mob_template().skills()[accepted->slot.index],
          *data, now);
      util::LogDebug(
          "[MobSkill] Field {} mob {} ({}) cast {}/{} at ctrl sn {} by {}",
          field_id(), request.object_id, mob->template_id(),
          accepted->slot.skill, accepted->slot.level, request.ctrl_sn,
          controller.character_id());
      mob->DrainMp(data->mp_con, now);
      pools_->mob_pool.RefreshDeadline(request.object_id);
      // The bomb's onlyFsm attack follows once its stat ran out on the user
      if (guarded && accepted->slot.skill ==
                         mob::MobSkillIdValue(mob::MobSkillId::kUserBomb)) {
        const auto& entry = mob->mob_template().skills()[accepted->slot.index];
        MobAttackGuardOf().ArmFsmAttack(
            *mob, now + std::chrono::seconds(data->time) +
                      std::chrono::milliseconds(entry.after_delay));
      }
      cast = *accepted;
      ChainMobSkill(controller, *mob,
                    mob->mob_template().skills()[accepted->slot.index],
                    (request.action & 1U) != 0, now);
      speak = PickMobSpeak(mob->mob_template(), request.action >> 1, rng());
      if (mob->behavior() != nullptr) {
        mob::MobBehaviorContext context = MakeMobContext(*mob, now);
        mode = mob->behavior()->OnSkillCast(*mob, context, *cast);
      }
    }
  }
  if (next_attack_possible) {
    static_cast<void>(mob->mutable_skill_state().ExpirePending(now));
    if (!mob->skill_state().pending().has_value() &&
        !mob->casting_bar().running() && !mob->AwaitsCastingBarAttack(now) &&
        now >= mob->skill_state().next_command_at()) {
      mob::MobBehaviorContext context = MakeMobContext(*mob, now);
      const std::optional<mob::MobSkillCommand> command = mob::PickNextSkill(
          *mob, context,
          mob::MobSkillPickContext{
              .now = now,
              .field_has_teleport_points =
                  !field_template_->mob_teleport_points().empty() ||
                  EncounterPlacesMobTeleports(),
              .field_teleport_point_count =
                  field_template_->mob_teleport_points().size(),
              .field_runs_encounter = running_encounter() != nullptr});
      if (command.has_value() &&
          mob::IsMobCastingBarSkill(command->slot.skill)) {
        static_cast<void>(
            StartWzMobCastingBar(request.object_id, command->slot, now));
      } else if (command.has_value() &&
                 (mob->behavior() == nullptr ||
                  mob::MakeMobSkillSlot(mob->mob_template(),
                                        command->slot.index,
                                        command->scripted) == command->slot)) {
        mob->mutable_skill_state().SetPending(
            mob::MobSkillCommand{.slot = command->slot,
                                 .issued = now,
                                 .forced = command->forced,
                                 .scripted = command->scripted});
        pools_->mob_pool.RefreshDeadline(request.object_id);
      } else if (command.has_value()) {
        util::LogWarn(
            "[MobAI] Field {} mob {} ({}): {} picked slot {}, which "
            "it cannot command",
            field_id(), request.object_id, mob->template_id(),
            context.behavior(), command->slot.index);
      }
    }
  }
  const std::optional<mob::MobSkillCommand>& pending =
      mob->skill_state().pending();
  const mob::MobSkillSlot* live_slot =
      pending.has_value() && !pending->sent_by_casting_bar &&
              mob->skill_state().HasLivePending(now)
          ? &pending->slot
          : nullptr;
  controller.socket().SendPacket(net::packets::mob_pool::MobCtrlAck(
      *mob,
      net::packets::mob_pool::MobCtrlAckInfo{
          .ctrl_sn = request.ctrl_sn,
          .next_attack_possible = next_attack_possible,
          .skill_command = live_slot != nullptr
                               ? live_slot->skill
                               : net::packets::mob_pool::kNoMobSkillCommand,
          .skill_level = live_slot != nullptr
                             ? live_slot->level
                             : net::packets::mob_pool::kNoMobSkillLevel,
          .forced_attack_index = net::packets::mob_pool::kNoForcedAttack}));
  mob->SetClientMp(controller.character_id(), mob->mp());
  if (live_slot != nullptr) {
    mob->mutable_skill_state().MarkSent(request.ctrl_sn);
  }
  if (!allowed) {
    return;
  }
  const auto relay = [&](const MovePath& path) {
    user_pool_.BroadcastCoalesced(
        net::packets::mob_pool::MobMove(
            request.object_id,
            net::packets::mob_pool::MobMoveInfo{
                .flags = kMobMoveRelayFlags,
                .action = request.action,
                .target_info = request.target_info,
                .multi_target = request.multi_target,
                .rand_times = request.rand_times,
                .unknown_after_path = kMobMoveRelayUnknownAfterPath},
            path),
        &controller);
  };
  if (anchored) {
    const MovePathElem step{.x = mob->x(),
                            .y = mob->y(),
                            .fh = static_cast<uint16_t>(mob->foothold()),
                            .move_action = mob->move_action()};
    relay(MovePath::GroundStep(step.x, step.y, step));
  } else {
    relay(*request.path);
  }
  if (speak.has_value()) {
    user_pool_.BroadcastCoalesced(net::packets::mob_pool::MobSpeaking(
        request.object_id, speak->speak_index, speak->string_index));
  }
  if (!cast.has_value()) {
    return;
  }
  user_pool_.FlushBroadcasts();
  mob::MobSkillEffectResult result{
      .cast = *cast,
      .family = mob::GetMobSkillFamily(cast->slot.skill),
      .applied = false};
  // After the relay, so every viewer plays the cast before its effect
  if (mode == mob::MobSkillEffectMode::kWz) {
    result = OnMobSkill(request.object_id, *cast, now);
  }
  if (const mob::Mob* caster = pools_->mob_pool.Find(request.object_id);
      caster != nullptr && caster->behavior() != nullptr) {
    mob::MobBehaviorContext context = MakeMobContext(*caster, now);
    caster->behavior()->OnSkillEffect(*caster, context, result);
  }
  if (!result.applied || result.family == mob::MobSkillFamily::kScreenDamage) {
    return;
  }
  if (Encounter* encounter = running_encounter()) {
    if (const mob::Mob* caster = pools_->mob_pool.Find(request.object_id)) {
      EncounterContext context(*instance_, now);
      encounter->OnMobSkillUsed(context, *caster, field_id(), cast->slot.skill,
                                cast->slot.level);
    }
  }
}

mob::MobSkillEffectResult Field::OnMobSkill(const ObjectId mob_id,
                                            const mob::MobSkillCast& cast,
                                            const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  mob::MobSkillEffectResult result{
      .cast = cast,
      .family = mob::GetMobSkillFamily(cast.slot.skill),
      .applied = false};
  const mob::Mob* caster = pools_->mob_pool.Find(mob_id);
  const wz::MobSkillLevelData* data = wz::SkillInfo::Get().GetMobSkillLevelData(
      cast.slot.skill, cast.slot.level);
  if (caster == nullptr || caster->dead() || data == nullptr) {
    return result;
  }
  if (caster->temporary_flags().Test(mob::MobStatFlag::kMagicCrash) &&
      mob::IsMobBuffSkillFamily(result.family)) {
    return result;
  }
  if (result.family == mob::MobSkillFamily::kLaser) {
    result.applied = StartMobLaserFromCast(mob_id, cast, *data, now);
    return result;
  }
  if (result.family == mob::MobSkillFamily::kEncounterEffect) {
    result.applied = true;
    return result;
  }
  const mob::MobSkillPlan plan = mob::PlanMobSkill(
      *caster, cast, FindMobSkillTargets(*caster, cast, *data), rng());
  result.applied = true;
  const auto count_mob = [&result] {
    if (result.mobs_affected < std::numeric_limits<uint8_t>::max()) {
      ++result.mobs_affected;
    }
  };
  if (plan.family == mob::MobSkillFamily::kSummon) {
    std::array<ObjectId, constants::kMaxMobSkillPlanSummons> spawned_ids{};
    const size_t spawned = SpawnSummons(mob_id, plan, spawned_ids);
    for (size_t index = 0; index < spawned; ++index) {
      count_mob();
    }
    if (plan.exchange_attack) {
      SleepForExchangeSummons(
          mob_id,
          std::span(spawned_ids).first(std::min(spawned, spawned_ids.size())),
          now);
    }
    return result;
  }
  if (plan.family == mob::MobSkillFamily::kTeleport) {
    QueueMobTeleport(*caster, cast, now);
    return result;
  }
  if (plan.family == mob::MobSkillFamily::kAreaPoison) {
    static_cast<void>(CreateMobAreaPoison(*caster, cast, *data, now));
    return result;
  }
  if (plan.family == mob::MobSkillFamily::kAreaForce) {
    static_cast<void>(CreateMobAreaForce(*caster, cast, *data, now));
    return result;
  }
  if (plan.family == mob::MobSkillFamily::kAreaTimeZone) {
    static_cast<void>(CreateMobTimeZone(*caster, cast, *data, now));
    return result;
  }
  if (plan.family == mob::MobSkillFamily::kReturnTeleport) {
    ApplyMobReturnTeleports(plan, cast, *data, now, result);
    return result;
  }
  if (plan.family == mob::MobSkillFamily::kScriptedOnly) {
    return result;
  }
  if (plan.family == mob::MobSkillFamily::kMobConsume) {
    ApplyMobConsume(mob_id, cast, *data, now, result);
    return result;
  }
  if (plan.family == mob::MobSkillFamily::kScreenDamage) {
    QueueMobScreenDamage(*caster, cast, now);
    return result;
  }
  if (plan.family == mob::MobSkillFamily::kHeal) {
    for (const mob::MobSkillPlanTarget& target : plan.mob_list()) {
      const int64_t healed = HealMob(target.mob_id, target.heal,
                                     cast.slot.skill, cast.slot.level, now);
      if (healed >= 0) {
        count_mob();
        result.hp_healed += healed;
      }
    }
    return result;
  }
  if (plan.family == mob::MobSkillFamily::kUserDisease ||
      plan.family == mob::MobSkillFamily::kDispel ||
      plan.family == mob::MobSkillFamily::kUserSkillCall ||
      plan.family == mob::MobSkillFamily::kBanMap) {
    for (const uint32_t character_id : plan.user_list()) {
      user::User* target = user_pool_.Find(character_id);
      if (target == nullptr || target->dead()) {
        continue;
      }
      bool affected = true;
      if (plan.family == mob::MobSkillFamily::kUserDisease &&
          cast.slot.skill ==
              mob::MobSkillIdValue(mob::MobSkillId::kVampDeath)) {
        affected =
            ApplyMobVampDeath(*target, mob_id, cast.slot.level, *data, now);
      } else if (plan.family == mob::MobSkillFamily::kUserDisease &&
                 cast.slot.skill ==
                     mob::MobSkillIdValue(mob::MobSkillId::kMagnet)) {
        affected = ApplyMobMagnet(*target, cast, *data, now);
      } else if (plan.family == mob::MobSkillFamily::kUserDisease) {
        affected = ApplyMobDisease(*target, cast.slot.skill, cast.slot.level,
                                   now, false, mob_id);
      } else if (plan.family == mob::MobSkillFamily::kUserSkillCall) {
        affected = ApplyMobUserSkillCall(*target, mob_id, *data, now);
      } else if (plan.family == mob::MobSkillFamily::kDispel) {
        ApplyMobDispel(*target, cast.slot.skill, cast.slot.level);
      } else if (const mob::Mob* still = pools_->mob_pool.Find(mob_id)) {
        affected =
            ApplyMobBan(*target, *still, cast.slot.skill, cast.slot.level, now);
      }
      if (affected &&
          result.users_affected < std::numeric_limits<uint8_t>::max()) {
        ++result.users_affected;
      }
    }
    return result;
  }
  if (plan.stat_count == 0) {
    return result;
  }
  std::array<mob::MobTemporaryStatEntry, constants::kMaxMobSkillPlanStats>
      entries{};
  for (size_t index = 0; index < plan.stat_count; ++index) {
    const mob::MobSkillStatEffect& effect = plan.stats[index];
    entries[index] = mob::MobTemporaryStatEntry{.stat = effect.stat,
                                                .value = effect.value,
                                                .reason = effect.reason,
                                                .expire = now + effect.duration,
                                                .extra = effect.extra};
  }
  const std::span<const mob::MobTemporaryStatEntry> set =
      std::span(entries).first(plan.stat_count);
  if (plan.family == mob::MobSkillFamily::kMobStat && plan.stat_target != 0) {
    if (SetMobTemporaryStat(plan.stat_target, set, now)) {
      count_mob();
    }
    return result;
  }
  for (const mob::MobSkillPlanTarget& target : plan.mob_list()) {
    if (SetMobTemporaryStat(target.mob_id, set, now)) {
      count_mob();
    }
  }
  return result;
}

void Field::QueueMobTeleport(const mob::Mob& caster,
                             const mob::MobSkillCast& cast,
                             const FieldClock::time_point now) {
  const std::span<const wz::MobSkillInfo> skills =
      caster.mob_template().skills();
  if (cast.slot.index >= skills.size()) {
    return;
  }
  const int32_t action = mob::GetMobSkillEntryAction(skills[cast.slot.index]);
  const int32_t hold_ms =
      std::max(caster.mob_template().skill_action_duration(action), 0);
  const mob::PendingMobTeleport pending{
      .mob_id = caster.object_id(),
      .skill = cast.slot.skill,
      .level = cast.slot.level,
      .due = now + std::chrono::milliseconds(hold_ms),
      .target_character = cast.target_character};
  if (!pools_->pending_mob_teleports.Schedule(pending)) {
    util::LogWarn(
        "[Field {}] mob {} teleport {} level {} dropped: {} teleports pending",
        field_id(), caster.object_id(), cast.slot.skill, cast.slot.level,
        mob::kMaxPendingMobTeleports);
  }
}

void Field::UpdatePendingMobTeleports(const FieldClock::time_point now) {
  if (pools_->pending_mob_teleports.empty()) {
    return;
  }
  std::array<mob::PendingMobTeleport, mob::kMaxPendingMobTeleports> due{};
  const size_t count = pools_->pending_mob_teleports.TakeDue(now, due);
  for (const mob::PendingMobTeleport& pending : std::span(due).first(count)) {
    ApplyMobTeleport(pending);
  }
}

mob::MobTeleportBounds Field::MobTeleportBoundsOfField() const {
  const std::optional<FootholdExtent>& extent = foothold_index_.extent();
  if (!extent) {
    return mob::MobTeleportBounds{.left = 0, .right = -1};
  }
  return mob::MobTeleportBounds{.left = extent->left, .right = extent->right};
}

bool Field::EncounterPlacesMobTeleports() const {
  const Encounter* encounter = running_encounter();
  return encounter != nullptr && encounter->PlacesMobTeleports();
}

std::optional<FieldPoint> Field::SnapMobTeleportPoint(
    const FieldPoint point, const mob::MobTeleportBounds& bounds) const {
  const int32_t x = bounds.left <= bounds.right
                        ? std::clamp(point.x, bounds.left, bounds.right)
                        : point.x;
  if (!std::in_range<int16_t>(x) || !std::in_range<int16_t>(point.y)) {
    return std::nullopt;
  }
  std::optional<FootholdPoint> floor =
      foothold_index_.GetFootholdUnderneath(x, point.y);
  if (const std::optional<FootholdExtent>& extent = foothold_index_.extent();
      !floor && extent) {
    floor = foothold_index_.GetFootholdUnderneath(x, extent->top);
  }
  if (!floor || !std::in_range<int16_t>(floor->y)) {
    return std::nullopt;
  }
  return FieldPoint{.x = x, .y = floor->y};
}

FieldPoint Field::PlaceEncounterMobTeleport(
    const mob::Mob& mob, const mob::PendingMobTeleport& pending,
    const mob::MobTeleportBounds& bounds) {
  const FieldPoint own{.x = mob.x(), .y = mob.y()};
  Encounter* encounter = running_encounter();
  if (encounter == nullptr) {
    return own;
  }
  EncounterContext context(*instance_, FieldClock::now());
  const std::optional<FieldPoint> placed = encounter->PlaceMobTeleport(
      context, mob, field_id(), pending.skill, pending.level);
  if (!placed) {
    util::LogDebug(
        "[Field {}] mob {} teleport {} level {}: the encounter placed no "
        "point, sent to its own point",
        field_id(), pending.mob_id, pending.skill, pending.level);
    return own;
  }
  if (const std::optional<FieldPoint> snapped =
          SnapMobTeleportPoint(*placed, bounds)) {
    return *snapped;
  }
  util::LogDebug(
      "[Field {}] mob {} teleport {} level {}: placed point ({}, {}) has no "
      "floor, sent to its own point",
      field_id(), pending.mob_id, pending.skill, pending.level, placed->x,
      placed->y);
  return own;
}

void Field::ApplyMobTeleport(const mob::PendingMobTeleport& pending) {
  mob::Mob* mob = pools_->mob_pool.Find(pending.mob_id);
  if (mob == nullptr || mob->dead()) {
    util::LogDebug("[Field {}] teleport of mob {} dropped: the mob is gone",
                   field_id(), pending.mob_id);
    return;
  }
  const wz::MobSkillLevelData* data =
      wz::SkillInfo::Get().GetMobSkillLevelData(pending.skill, pending.level);
  const mob::MobTeleportBounds bounds = MobTeleportBoundsOfField();
  const std::optional<mob::MobTeleportRequest> request =
      data == nullptr ? std::nullopt
                      : mob::MobTeleportRequest::FromSkillLevel(
                            *data, mob->x(), mob->y(), bounds);
  if (!request) {
    return;
  }
  mob::MobTeleportRequest sent = *request;
  if (mob::IsMobTeleportIndexedPointType(request->type)) {
    const std::optional<wz::MobTeleportPoint> indexed =
        mob::FindIndexedMobTeleportPoint(field_template_->mob_teleport_points(),
                                         data->y);
    FieldPoint point{.x = mob->x(), .y = mob->y()};
    if (indexed.has_value()) {
      point = FieldPoint{.x = indexed->x, .y = indexed->y};
    } else if (EncounterPlacesMobTeleports()) {
      point = PlaceEncounterMobTeleport(*mob, pending, bounds);
      mob = pools_->mob_pool.Find(pending.mob_id);
      if (mob == nullptr || mob->dead()) {
        return;
      }
    } else {
      util::LogDebug(
          "[Field {}] teleport {} level {} of mob {}: no mobTeleport point {}, "
          "sent to its own point",
          field_id(), pending.skill, pending.level, pending.mob_id, data->y);
    }
    sent.x = point.x;
    sent.y = point.y;
    sent.server_x = point.x;
    sent.server_y = point.y;
  } else if (mob::IsMobTeleportFieldPointType(request->type) &&
             field_template_->mob_teleport_points().empty() &&
             EncounterPlacesMobTeleports()) {
    const FieldPoint placed = PlaceEncounterMobTeleport(*mob, pending, bounds);
    mob = pools_->mob_pool.Find(pending.mob_id);
    if (mob == nullptr || mob->dead()) {
      return;
    }
    sent.x = placed.x;
    sent.y = placed.y;
    sent.server_x = placed.x;
    sent.server_y = placed.y;
  } else if (mob::IsMobTeleportFieldPointType(request->type)) {
    const std::optional<wz::MobTeleportPoint> point = mob::PickMobTeleportPoint(
        field_template_->mob_teleport_points(), mob->x(), mob->y(), rng());
    if (!point) {
      util::LogDebug(
          "[Field {}] teleport {} level {} of mob {} dropped: no mobTeleport "
          "point",
          field_id(), pending.skill, pending.level, pending.mob_id);
      return;
    }
    sent.x = point->x;
    sent.y = point->y;
    sent.server_x = point->x;
    sent.server_y = point->y;
  }
  std::optional<int32_t> x = sent.server_x;
  std::optional<int32_t> y = sent.server_y;
  const user::User* target = nullptr;
  if (request->moves_to_receiving_user() && pending.target_character != 0) {
    target = user_pool_.Find(pending.target_character);
    if (target == nullptr || target->dead()) {
      util::LogDebug(
          "[Field {}] mob {} teleport {} level {}: target {} is not alive "
          "here, falling back to the controller",
          field_id(), pending.mob_id, pending.skill, pending.level,
          pending.target_character);
      target = nullptr;
    }
  }
  if (target != nullptr) {
    sent.type = mob::kMobTeleportToPoint;
    sent.x = target->position().x;
    sent.y = target->position().y;
    x = sent.x;
    y = sent.y;
    util::LogDebug(
        "[Field {}] mob {} teleport {} level {} onto character {} at ({}, {})",
        field_id(), pending.mob_id, pending.skill, pending.level,
        pending.target_character, sent.x, sent.y);
  } else if (request->moves_to_receiving_user()) {
    if (const user::User* controller = user_pool_.Find(mob->controller())) {
      x = controller->position().x;
      y = controller->position().y;
    }
  } else if (mob::IsMobTeleportToPointType(request->type)) {
    x = sent.x;
    y = sent.y;
  }
  user_pool_.Broadcast(
      net::packets::mob_pool::MobTeleport(pending.mob_id, sent), nullptr);
  user_pool_.Broadcast(
      net::packets::mob_pool::MobSkillAfterAction(pending.mob_id), nullptr);
  if (!x || !y) {
    return;
  }
  const int32_t clamped_x = bounds.left <= bounds.right
                                ? std::clamp(*x, bounds.left, bounds.right)
                                : *x;
  if (!std::in_range<int16_t>(clamped_x) || !std::in_range<int16_t>(*y)) {
    return;
  }
  const std::optional<FootholdPoint> floor =
      foothold_index_.GetFootholdUnderneath(clamped_x, *y);
  mob->OnMove(static_cast<int16_t>(clamped_x), static_cast<int16_t>(*y),
              mob->facing_left() ? kMobTeleportFacingLeftAction
                                 : kMobTeleportFacingRightAction,
              floor ? static_cast<int16_t>(floor->foothold) : mob->foothold());
}

void Field::ApplyMobConsume(const ObjectId caster_id,
                            const mob::MobSkillCast& cast,
                            const wz::MobSkillLevelData& data,
                            const FieldClock::time_point now,
                            mob::MobSkillEffectResult& result) {
  const mob::Mob* caster = pools_->mob_pool.Find(caster_id);
  if (caster == nullptr || caster->dead()) {
    return;
  }
  const std::span<const int32_t> templates =
      cast.consume_template != 0 ? std::span(&cast.consume_template, 1)
                                 : data.summons;
  const mob::MobRect rect =
      mob::MakeMobSkillRect(data, caster->x(), caster->y(), cast.left);
  struct ConsumeCandidate {
    ObjectId mob_id = 0;
    int64_t distance = 0;
  };
  std::array<ConsumeCandidate, constants::kMaxMobSkillMobTargets> candidates{};
  size_t candidate_count = 0;
  for (const mob::Mob& other : pools_->mob_pool.mobs()) {
    if (candidate_count == candidates.size()) {
      break;
    }
    if (other.object_id() == caster_id || other.dead() ||
        mob::IsSeperateSoulDummy(other) ||
        std::ranges::find(templates, other.template_id()) == templates.end() ||
        !rect.Contains(other.x(), other.y())) {
      continue;
    }
    const int64_t dx = int64_t{other.x()} - caster->x();
    const int64_t dy = int64_t{other.y()} - caster->y();
    candidates[candidate_count++] = ConsumeCandidate{
        .mob_id = other.object_id(), .distance = (dx * dx) + (dy * dy)};
  }
  const std::span<ConsumeCandidate> found =
      std::span(candidates).first(candidate_count);
  std::ranges::sort(found, std::ranges::less{}, &ConsumeCandidate::distance);
  const size_t take = std::min(found.size(), mob::GetMobConsumeLimit(data));
  int64_t consumed = 0;
  for (const ConsumeCandidate& candidate : found.first(take)) {
    const mob::Mob* eaten = pools_->mob_pool.Find(candidate.mob_id);
    if (eaten == nullptr || eaten->dead()) {
      continue;
    }
    RemoveMobFromPool(candidate.mob_id, mob::MobLeaveType::kDie, now);
    ++consumed;
    if (result.mobs_affected < std::numeric_limits<uint8_t>::max()) {
      ++result.mobs_affected;
    }
  }
  int64_t healed = 0;
  if (consumed > 0) {
    healed = std::max<int64_t>(HealMob(caster_id, int64_t{data.x} * consumed,
                                       cast.slot.skill, cast.slot.level, now),
                               0);
    result.hp_healed += healed;
  }
  util::LogInfo(
      "[Field {}] mob {} MobConsume {} level {}: {} of {} in range consumed, "
      "healed {}",
      field_id(), caster_id, cast.slot.skill, cast.slot.level, consumed,
      found.size(), healed);
}

bool Field::CreateMobAreaPoison(const mob::Mob& caster,
                                const mob::MobSkillCast& cast,
                                const wz::MobSkillLevelData& data,
                                const FieldClock::time_point now) {
  const bool facing_left = MobAreaFacesLeft(caster.mob_template(), cast.left);
  const AffectedArea* area = pools_->affected_area_pool.CreateMobSkillArea(
      caster.object_id(), cast.slot.skill, cast.slot.level, data,
      FieldPoint{.x = cast.x, .y = cast.y}, facing_left, now, user_pool_);
  if (area == nullptr) {
    util::LogWarn("[Field {}] mob {} cast {} level {} with no area", field_id(),
                  caster.object_id(), cast.slot.skill, cast.slot.level);
    return false;
  }
  return true;
}

bool Field::CreateMobAreaForce(const mob::Mob& caster,
                               const mob::MobSkillCast& cast,
                               const wz::MobSkillLevelData& data,
                               const FieldClock::time_point now) {
  bool facing_left = MobAreaFacesLeft(caster.mob_template(), cast.left);
  FieldPoint center{.x = cast.x, .y = cast.y};
  if (mob::IsMobAreaForceAtTargetUser(data)) {
    const user::User* target = PickMobAreaForceTarget(cast.target_character);
    if (target == nullptr) {
      util::LogDebug(
          "[Field {}] mob {} force {} level {} has no living user to target",
          field_id(), caster.object_id(), cast.slot.skill, cast.slot.level);
      return false;
    }
    constexpr bool kTargetUserAreaUnmirrored = true;
    facing_left = kTargetUserAreaUnmirrored;
    center = FieldPoint{.x = target->position().x, .y = target->position().y};
  }
  const AffectedArea* area = pools_->affected_area_pool.CreateMobAreaForce(
      caster.object_id(), cast.slot.skill, cast.slot.level, data, center,
      facing_left, FieldViewRect(), mob::MakeMobAreaForce(data, center.x), now,
      user_pool_);
  if (area == nullptr) {
    util::LogWarn("[Field {}] mob {} force {} level {} with no area",
                  field_id(), caster.object_id(), cast.slot.skill,
                  cast.slot.level);
    return false;
  }
  return true;
}

const user::User* Field::PickMobAreaForceTarget(
    const uint32_t commanded_target) {
  if (const user::User* commanded = user_pool_.Find(commanded_target);
      commanded_target != 0 && commanded != nullptr && !commanded->dead()) {
    return commanded;
  }
  std::array<const user::User*, constants::kMaxMobSkillUserTargets> living{};
  size_t count = 0;
  for (const user::User* user : user_pool_.users()) {
    if (count == living.size()) {
      break;
    }
    if (!user->dead()) {
      living[count++] = user;
    }
  }
  if (count == 0) {
    return nullptr;
  }
  util::Rng* random = rng();
  const size_t pick = random != nullptr
                          ? static_cast<size_t>(random->NextInt(
                                0, static_cast<int32_t>(count) - 1))
                          : 0;
  return living[pick];
}

AffectedAreaRect Field::FieldViewRect() const {
  const wz::FieldTemplate& field = *field_template_;
  if (field.vr_left() < field.vr_right() &&
      field.vr_top() < field.vr_bottom()) {
    return AffectedAreaRect{.left = field.vr_left(),
                            .top = field.vr_top(),
                            .right = field.vr_right(),
                            .bottom = field.vr_bottom()};
  }
  const std::optional<FootholdExtent>& extent = foothold_index_.extent();
  if (!extent) {
    return {};
  }
  return AffectedAreaRect{.left = extent->left,
                          .top = extent->top,
                          .right = extent->right,
                          .bottom = extent->bottom};
}

mob::MobBehaviorContext Field::MakeMobContext(
    const mob::Mob& mob, const FieldClock::time_point now) {
  const bool has_behavior = mob.behavior() != nullptr;
  return {*this,
          &pools_->mob_actions,
          mob.object_id(),
          now,
          has_behavior ? mob.behavior()->name() : kWzBehaviorName,
          has_behavior};
}

mob::MobSkillTargets Field::FindMobSkillTargets(
    const mob::Mob& caster, const mob::MobSkillCast& cast,
    const wz::MobSkillLevelData& data) const {
  mob::MobSkillTargets targets;
  targets.summoned_alive = mob::CountMobSkillLevelSummons(
      data, [this, &caster](const std::span<const int32_t> templates) {
        return pools_->mob_pool.CountSummoned(caster.object_id(), templates);
      });
  targets.mobs[targets.mob_count++] =
      mob::MobSkillTargetMob{.mob_id = caster.object_id(), .caster = true};
  const mob::MobRect rect =
      mob::MakeMobRect(mob::MobSkillTargetRect(cast.slot.skill, data), cast.x,
                       cast.y, cast.left);
  for (const mob::Mob& other : pools_->mob_pool.mobs()) {
    if (targets.mob_count == targets.mobs.size()) {
      break;
    }
    if (other.object_id() != caster.object_id() && !other.dead() &&
        !mob::IsSeperateSoulDummy(other) &&
        rect.Contains(other.x(), other.y())) {
      targets.mobs[targets.mob_count++] =
          mob::MobSkillTargetMob{.mob_id = other.object_id(), .caster = false};
    }
  }
  for (const user::User* user : user_pool_.users()) {
    if (targets.user_count == targets.users.size()) {
      break;
    }
    const user::FieldPosition& at = user->position();
    if (user->dead() || !rect.Contains(at.x, at.y)) {
      continue;
    }
    const int64_t dx = at.x - cast.x;
    const int64_t dy = at.y - cast.y;
    targets.users[targets.user_count++] =
        mob::MobSkillTargetUser{.character_id = user->character_id(),
                                .distance = (dx * dx) + (dy * dy)};
  }
  return targets;
}

bool Field::HealsPierrotHit(const mob::Mob& mob,
                            const MobDamageRequest& request) const {
  if (request.amount <= 0 ||
      (request.source != mob::MobDamageSource::kAttack &&
       request.source != mob::MobDamageSource::kSummonAttack) ||
      !mob::IsPierrotMob(mob.template_id())) {
    return false;
  }
  const user::User* attacker = user_pool_.Find(request.attacker);
  if (attacker == nullptr) {
    return false;
  }
  const stat::TemporaryStats& temporary = attacker->buffs().temporary_stats();
  return temporary.GetValue(stat::CharacterTemporaryStat::kCapDebuff) != 0 &&
         mob::IsMatchPierrotDebuff(
             mob.template_id(),
             temporary.GetReason(stat::CharacterTemporaryStat::kCapDebuff) &
                 mob::kPierrotReasonMask);
}

int64_t Field::HealMob(const ObjectId mob_id, const int64_t amount,
                       const int32_t skill, const int32_t level,
                       const FieldClock::time_point now,
                       const MobHealNumber number) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return -1;
  }
  if (mob::IsSeperateSoulDummy(*mob)) {
    return 0;
  }
  const uint8_t percent_before = mob->hp_percent();
  const int64_t healed = mob->Heal(amount);
  MirrorSeperateSoulHp(*mob, nullptr);
  if (skill != 0) {
    user_pool_.Broadcast(
        net::packets::mob_pool::MobAffected(mob_id, skill, level), nullptr);
  }
  if (healed <= 0) {
    return 0;
  }
  if (number == MobHealNumber::kShown) {
    user_pool_.Broadcast(
        net::packets::mob_pool::MobDamaged(*mob, -util::ClampToInt32(healed)),
        nullptr);
  }
  BroadcastMobHpTag(*mob);
  if (!ShowsMobHpIndicatorToField(mob->mob_template())) {
    for (const mob::DamageLogEntry& entry : mob->damage_log()) {
      if (const user::User* attacker = user_pool_.Find(entry.character_id)) {
        attacker->socket().SendPacket(
            net::packets::mob_pool::MobHpIndicator(*mob));
      }
    }
  } else if (mob->hp_percent() != percent_before) {
    user_pool_.Broadcast(net::packets::mob_pool::MobHpIndicator(*mob), nullptr);
  }
  RefreshMobHpBandBuffStage(*mob, now);
  mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return healed;
  }
  if (Encounter* encounter = running_encounter()) {
    EncounterContext context(*instance_, now);
    encounter->OnMobHealed(context, *mob, field_id(), healed);
  }
  return healed;
}

bool Field::ResetMobSuspend(const ObjectId mob_id) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() ||
      mob->enter_appear_type() != mob::MobAppearType::kTrembleRegen) {
    return false;
  }
  mob->set_enter_appear_type(mob::MobAppearType::kNormal);
  user_pool_.Broadcast(net::packets::mob_pool::MobSuspendReset(mob_id),
                       nullptr);
  return true;
}

bool Field::ShowMobHpTag(const ObjectId mob_id) const {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() ||
      mob->mob_template().hp_tag_color() == 0) {
    return false;
  }
  BroadcastMobHpTag(*mob);
  return true;
}

void Field::BroadcastMobHpTag(const mob::Mob& mob) const {
  if (mob.mob_template().hp_tag_color() == 0 || mob.dead()) {
    return;
  }
  user_pool_.Broadcast(MakeLiveMobHpTagPacket(mob), nullptr);
}

void Field::QueueMobHpTagOnEnter(const mob::Mob& mob,
                                 const FieldClock::time_point now) {
  if (mob.mob_template().hp_tag_color() == 0 || mob.dead()) {
    return;
  }
  pending_mob_hp_tag_ = PendingMobHpTag{.mob_id = mob.object_id(),
                                        .at = std::max(now, mob.active_at())};
  newest_hp_tag_mob_ = mob.object_id();
}

void Field::QueueNewMobHpTags(const size_t first_new_mob,
                              const FieldClock::time_point now) {
  const std::span<const mob::Mob> mobs = pools_->mob_pool.mobs();
  for (size_t index = first_new_mob; index < mobs.size(); ++index) {
    QueueMobHpTagOnEnter(mobs[index], now);
  }
}

void Field::UpdatePendingMobHpTag(const FieldClock::time_point now) {
  if (pending_mob_hp_tag_.mob_id == 0 || pending_mob_hp_tag_.at > now) {
    return;
  }
  const ObjectId mob_id = pending_mob_hp_tag_.mob_id;
  pending_mob_hp_tag_ = PendingMobHpTag{};
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  if (mob->active_at() > now) {
    QueueMobHpTagOnEnter(*mob, now);
    return;
  }
  BroadcastMobHpTag(*mob);
}

void Field::SendNewestMobHpTag(const user::User& user,
                               const FieldClock::time_point now) const {
  const auto shown = [now](const mob::Mob& mob) {
    return !mob.dead() && mob.mob_template().hp_tag_color() != 0 &&
           mob.active_at() <= now && !mob::IsSeperateSoulDummy(mob);
  };
  const mob::Mob* newest = pools_->mob_pool.Find(newest_hp_tag_mob_);
  if (newest == nullptr || !shown(*newest)) {
    newest = nullptr;
    for (const mob::Mob& mob : pools_->mob_pool.mobs()) {
      if (shown(mob)) {
        newest = &mob;
      }
    }
  }
  if (newest != nullptr) {
    user.socket().SendPacket(MakeLiveMobHpTagPacket(*newest));
  }
}

void Field::NotifyMobStatus(const ObjectId mob_id, const mob::MobStatFlags& set,
                            const mob::MobStatFlags& reset,
                            const FieldClock::time_point now) {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->behavior() == nullptr) {
    return;
  }
  mob::MobBehaviorContext context = MakeMobContext(*mob, now);
  mob->behavior()->OnStatusChanged(*mob, context, set, reset);
}

bool Field::UpdateMob(const ObjectId mob_id, const FieldClock::time_point now) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  if (mob->remove_at() <= now) {
    return true;
  }
  if (mob->has_temporary_stat()) {
    if (const mob::MobStatFlags reset = mob->ResetExpiredTemporaryStats(now);
        !reset.IsEmpty()) {
      user_pool_.Broadcast(net::packets::mob_pool::MobStatReset(*mob, reset),
                           nullptr);
      NotifyMobStatus(mob_id, {}, reset, now);
    }
  }
  static_cast<void>(mob->RegenMp(now));
  if (const int64_t recovery =
          now < mob->active_at() ? 0 : mob->TakeHpRecovery(now);
      recovery > 0) {
    static_cast<void>(HealMob(mob_id, recovery, 0, 0, now));
    mob = pools_->mob_pool.Find(mob_id);
    if (mob == nullptr || mob->dead()) {
      return false;
    }
  }
  static_cast<void>(mob->mutable_skill_state().ExpirePending(now));
  if (mob->behavior() != nullptr && mob->behavior()->wake_at() <= now) {
    mob::MobBehaviorContext context = MakeMobContext(*mob, now);
    mob->behavior()->Wake(*mob, context);
  }
  UpdateMobCastingBar(mob_id, now);
  return false;
}

// Found again each tick: a burn can kill the mob
void Field::TickMobBurns(const ObjectId mob_id,
                         const FieldClock::time_point now) {
  while (true) {
    mob::Mob* mob = pools_->mob_pool.Find(mob_id);
    if (mob == nullptr || mob->dead() || mob->total_dot_count() == 0) {
      return;
    }
    const std::optional<mob::BurnTick> tick = mob->TakeDueBurnTick(now);
    if (!tick) {
      return;
    }
    const int64_t amount = tick->keep_one_hp
                               ? std::min<int64_t>(tick->damage, mob->hp() - 1)
                               : tick->damage;
    if (amount <= 0) {
      continue;
    }
    user::User* owner = user_pool_.Find(tick->character_id);
    const MobDamageOutcome outcome =
        DamageMob(mob_id,
                  MobDamageRequest{.attacker = tick->character_id,
                                   .amount = amount,
                                   .source = mob::MobDamageSource::kBurn,
                                   .show_hp_to = owner},
                  now);
    if (owner != nullptr && outcome.dealt > 0) {
      skill::SkillEventData data;
      data.subject_skill_id = tick->skill_id;
      data.mob_burn_tick = {
          .mob_id = mob_id, .skill_id = tick->skill_id, .dealt = outcome.dealt};
      skill::RunSkillEvents(*owner, skill::SkillEvent::kMobBurnTick, data);
    }
  }
}

void Field::ApplyMobAction(const mob::MobAction& action,
                           const FieldClock::time_point now) {
  const auto refuse = [&](const std::string_view what, const ObjectId target) {
    util::LogWarn("[MobAI] Field {}: {} {} on mob {} refused", field_id(),
                  action.behavior, what, target);
  };
  if (ApplyMobCastingBarAction(action, now)) {
    return;
  }
  if (const auto* command =
          std::get_if<mob::CommandSkillAction>(&action.body)) {
    mob::Mob* mob = pools_->mob_pool.Find(action.source);
    const std::optional<mob::MobSkillSlot> slot =
        mob == nullptr
            ? std::nullopt
            : mob::MakeMobSkillSlot(mob->mob_template(), command->slot,
                                    command->scripted);
    const wz::MobSkillLevelData* data =
        slot.has_value() ? wz::SkillInfo::Get().GetMobSkillLevelData(
                               slot->skill, slot->level)
                         : nullptr;
    const bool lacks_teleport_point =
        slot.has_value() && data != nullptr &&
        mob::GetMobSkillFamily(slot->skill) == mob::MobSkillFamily::kTeleport &&
        data->x > 0 &&
        mob::IsMobTeleportFieldPointType(static_cast<uint32_t>(data->x)) &&
        field_template_->mob_teleport_points().empty() &&
        !EncounterPlacesMobTeleports();
    const bool lacks_indexed_teleport_point =
        slot.has_value() && data != nullptr &&
        mob::GetMobSkillFamily(slot->skill) == mob::MobSkillFamily::kTeleport &&
        data->x > 0 &&
        mob::IsMobTeleportIndexedPointType(static_cast<uint32_t>(data->x)) &&
        (data->y < 0 ||
         !std::cmp_less(data->y,
                        field_template_->mob_teleport_points().size()));
    if (lacks_indexed_teleport_point) {
      util::LogDebug(
          "[Field {}] mob {} teleport {}/{}: no mobTeleport point {}",
          field_id(), action.source, slot->skill, slot->level, data->y);
    }
    if (mob == nullptr || mob->dead() || !slot.has_value() ||
        lacks_teleport_point || lacks_indexed_teleport_point) {
      refuse(std::format("CommandSkill slot {}", command->slot), action.source);
      return;
    }
    mob->mutable_skill_state().SetPending(
        mob::MobSkillCommand{.slot = *slot,
                             .issued = now,
                             .forced = true,
                             .target_character = command->target_character,
                             .consume_template = command->consume_template,
                             .scripted = command->scripted});
    pools_->mob_pool.RefreshDeadline(action.source);
    return;
  }
  if (const auto* set = std::get_if<mob::SetMobStatsAction>(&action.body)) {
    const std::span<const mob::MobTemporaryStatEntry> entries =
        std::span(set->entries)
            .first(std::min<size_t>(set->count, set->entries.size()));
    if (entries.empty() ||
        !std::ranges::all_of(entries,
                             [](const mob::MobTemporaryStatEntry& e) {
                               return mob::IsSupportedMobTemporaryStat(e.stat);
                             }) ||
        !SetMobTemporaryStat(set->target, entries, now)) {
      refuse("SetMobStats", set->target);
    }
    return;
  }
  if (const auto* reset = std::get_if<mob::ResetMobStatsAction>(&action.body)) {
    if (!ResetMobTemporaryStat(reset->target, reset->flags, now)) {
      refuse("ResetMobStats", reset->target);
    }
    return;
  }
  if (const auto* heal = std::get_if<mob::HealMobAction>(&action.body)) {
    if (heal->amount <= 0 || HealMob(heal->target, heal->amount, heal->skill,
                                     heal->level, now) < 0) {
      refuse("HealMob", heal->target);
    }
    return;
  }
  if (const auto* zone = std::get_if<mob::SetZoneAction>(&action.body)) {
    if (!SetMobZone(action.source, zone->zone)) {
      refuse(std::format("SetZone {}", zone->zone), action.source);
    }
    return;
  }
  if (const auto* signal = std::get_if<mob::SignalMobAction>(&action.body)) {
    const mob::Mob* target = pools_->mob_pool.Find(signal->target);
    if (target == nullptr || target->dead() || target->behavior() == nullptr) {
      refuse("SignalMob", signal->target);
      return;
    }
    mob::MobBehaviorContext context = MakeMobContext(*target, now);
    target->behavior()->OnSignal(*target, context, signal->signal,
                                 signal->value);
    return;
  }
  if (const auto* signal =
          std::get_if<mob::SignalEncounterAction>(&action.body)) {
    Encounter* encounter = running_encounter();
    if (encounter == nullptr) {
      util::LogDebug("[MobAI] Field {}: {} signal {} has no encounter",
                     field_id(), action.behavior, signal->signal);
      return;
    }
    EncounterContext context(*instance_, now);
    encounter->OnSignal(context, action.source, field_id(), signal->signal,
                        signal->value);
    return;
  }
  if (const auto* spawn = std::get_if<mob::SpawnMobAction>(&action.body)) {
    const wz::MobTemplate* spawn_template =
        wz::MobInfo::Get().GetMobTemplate(spawn->template_id);
    if (spawn_template == nullptr) {
      refuse(std::format("SpawnMob {}", spawn->template_id), action.source);
      return;
    }
    if (!spawn->as_summon) {
      if (!SpawnMob(spawn->template_id, spawn->x, spawn->y, spawn->appear)) {
        refuse(std::format("SpawnMob {}", spawn->template_id), action.source);
      }
      return;
    }
    mob::MobSkillPlan plan;
    plan.summons[plan.summon_count++] =
        mob::MobSkillPlanSummon{.template_id = spawn->template_id,
                                .x = spawn->x,
                                .y = spawn->y,
                                .fallback_x = spawn->x,
                                .fallback_y = spawn->y};
    plan.summon_effect =
        static_cast<int8_t>(std::to_underlying(spawn->appear)) >= 0
            ? static_cast<int8_t>(std::to_underlying(spawn->appear))
            : mob::kNoSummonEffect;
    if (SpawnSummons(action.source, plan) == 0) {
      refuse(std::format("SpawnMob {}", spawn->template_id), action.source);
    }
    return;
  }
  if (const auto* remove = std::get_if<mob::RemoveMobsAction>(&action.body)) {
    if (remove->target != 0) {
      if (!RemoveMob(remove->target, remove->leave, now)) {
        refuse("RemoveMobs", remove->target);
      }
    } else if (remove->template_id != 0) {
      static_cast<void>(RemoveMobs(remove->template_id, remove->leave, now));
    } else {
      refuse("RemoveMobs of no template", action.source);
    }
    return;
  }
  if (const auto* damage = std::get_if<mob::DamageMobAction>(&action.body)) {
    if (damage->amount <= 0 ||
        !DamageMob(
             damage->target,
             MobDamageRequest{.attacker = damage->attacker,
                              .amount = damage->amount,
                              .source = mob::MobDamageSource::kBehavior,
                              .show_hp_to = user_pool_.Find(damage->attacker)},
             now)
             .applied) {
      refuse("DamageMob", damage->target);
    }
    return;
  }
  if (const auto* destroy = std::get_if<mob::DestroyAction>(&action.body)) {
    if (!RemoveMob(action.source, destroy->leave, now)) {
      refuse("Destroy", action.source);
    }
    return;
  }
  if (std::holds_alternative<mob::ResetSuspendAction>(action.body)) {
    if (!ResetMobSuspend(action.source)) {
      refuse("ResetSuspend", action.source);
    }
    return;
  }
  if (const auto* teleport =
          std::get_if<mob::TeleportToMapPointAction>(&action.body)) {
    if (!TeleportMobToMapPoint(action.source, teleport->point)) {
      refuse(std::format("TeleportToMapPoint {}", teleport->point),
             action.source);
    }
    return;
  }
  if (const auto* banban =
          std::get_if<mob::SetBanbanCastingAction>(&action.body)) {
    if (!SetMobBanbanCasting(action.source, banban->casting)) {
      refuse("SetBanbanCasting", action.source);
    }
    return;
  }
  if (const auto* delay =
          std::get_if<mob::DelaySkillSlotAction>(&action.body)) {
    mob::Mob* mob = pools_->mob_pool.Find(action.source);
    if (mob == nullptr || mob->dead() ||
        delay->slot >= mob->mob_template().skills().size() ||
        delay->delay.count() < 0) {
      refuse(std::format("DelaySkillSlot {}", delay->slot), action.source);
      return;
    }
    mob->mutable_skill_state().DelaySlot(delay->slot, now + delay->delay);
    return;
  }
  if (const auto* window =
          std::get_if<mob::SetSkillHpWindowAction>(&action.body)) {
    mob::Mob* mob = pools_->mob_pool.Find(action.source);
    if (mob == nullptr || mob->dead() || !window->window.valid()) {
      refuse(std::format("SetSkillHpWindow {}/{}", window->skill_id,
                         window->level),
             action.source);
      return;
    }
    const std::span<const wz::MobSkillInfo> skills =
        mob->mob_template().skills();
    size_t windowed = 0;
    for (size_t slot = 0;
         slot < std::min(skills.size(), constants::kMaxMobSkillSlots); ++slot) {
      if (skills[slot].skill == window->skill_id &&
          skills[slot].level == window->level) {
        mob->mutable_skill_state().SetHpWindow(slot, window->window);
        ++windowed;
      }
    }
    if (windowed == 0) {
      refuse(std::format("SetSkillHpWindow {}/{} (no such slot)",
                         window->skill_id, window->level),
             action.source);
    }
    return;
  }
  if (const auto* summon_limit =
          std::get_if<mob::SetSkillSummonLimitAction>(&action.body)) {
    mob::Mob* mob = pools_->mob_pool.Find(action.source);
    if (mob == nullptr || mob->dead() || summon_limit->limit <= 0) {
      refuse(std::format("SetSkillSummonLimit {}/{}", summon_limit->skill_id,
                         summon_limit->level),
             action.source);
      return;
    }
    const std::span<const wz::MobSkillInfo> skills =
        mob->mob_template().skills();
    size_t limited = 0;
    for (size_t slot = 0;
         slot < std::min(skills.size(), constants::kMaxMobSkillSlots); ++slot) {
      if (skills[slot].skill == summon_limit->skill_id &&
          skills[slot].level == summon_limit->level) {
        mob->mutable_skill_state().SetSummonLimit(slot, summon_limit->limit);
        ++limited;
      }
    }
    if (limited == 0) {
      refuse(std::format("SetSkillSummonLimit {}/{} (no such slot)",
                         summon_limit->skill_id, summon_limit->level),
             action.source);
    }
    return;
  }
  if (const auto* gap = std::get_if<mob::SetSkillGapAction>(&action.body)) {
    mob::Mob* mob = pools_->mob_pool.Find(action.source);
    if (mob == nullptr || mob->dead() || gap->gap.count() < 0 ||
        gap->gap > kMaxMobSkillCommandGap) {
      refuse(std::format("SetSkillGap {} ms", gap->gap.count()), action.source);
      return;
    }
    mob->mutable_skill_state().SetSkillGap(gap->gap);
    return;
  }
  if (const auto* laser = std::get_if<mob::StartLaserAction>(&action.body)) {
    if (!StartMobLaser(action.source, laser->skill, laser->level, laser->step,
                       laser->increasing, laser->angle, now)) {
      refuse(std::format("StartLaser {}/{}", laser->skill, laser->level),
             action.source);
    }
    return;
  }
  if (const auto* motion = std::get_if<mob::LaserMotionAction>(&action.body)) {
    if (!SetMobLaserMotion(action.source, motion->angle, motion->step,
                           motion->increasing, now)) {
      refuse("LaserMotion", action.source);
    }
    return;
  }
  if (const auto* obstacle =
          std::get_if<mob::CreateObstacleAtomsAction>(&action.body)) {
    const std::span<const net::packets::field::ObtacleAtomInfo> atoms =
        std::span(obstacle->atoms)
            .first(std::min<size_t>(obstacle->count, obstacle->atoms.size()));
    if (atoms.empty() || CreateObstacleAtoms(atoms, now) == 0) {
      refuse("CreateObstacleAtoms", action.source);
    }
    return;
  }
  const mob::Mob* source = pools_->mob_pool.Find(action.source);
  mob::MobSkillUserIds users{};
  if (const auto* disease =
          std::get_if<mob::ApplyUserDiseaseAction>(&action.body)) {
    if (mob::GetUsableDiseaseLevel(disease->skill, disease->level) == nullptr) {
      refuse(std::format("ApplyUserDisease {} level {}", disease->skill,
                         disease->level),
             action.source);
      return;
    }
    const size_t count = SelectUsers(source, disease->users, users);
    for (const uint32_t character_id : std::span(users).first(count)) {
      if (user::User* user = user_pool_.Find(character_id)) {
        static_cast<void>(ApplyMobDisease(*user, disease->skill, disease->level,
                                          now, false, action.source));
      }
    }
    return;
  }
  if (const auto* warp = std::get_if<mob::WarpUsersAction>(&action.body)) {
    if (wz::FieldInfo::Get().GetField(warp->field_id) == nullptr) {
      refuse(std::format("WarpUsers to {}", warp->field_id), action.source);
      return;
    }
    TransferTarget target;
    target.field_id = warp->field_id;
    target.portal = warp->portal;
    const size_t count = SelectUsers(source, warp->users, users);
    for (const uint32_t character_id : std::span(users).first(count)) {
      QueueUserWarp(character_id, target);
    }
    return;
  }
  refuse(std::format("action {} with no handler", action.body.index()),
         action.source);
}

size_t Field::SignalMobs(const int32_t template_id, const int32_t signal,
                         const int64_t value,
                         const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  size_t signaled = 0;
  // OnSignal only queues actions, which the scope applies after this loop
  for (const mob::Mob& mob : pools_->mob_pool.mobs()) {
    if (mob.template_id() != template_id || mob.dead() ||
        mob.behavior() == nullptr) {
      continue;
    }
    mob::MobBehaviorContext context = MakeMobContext(mob, now);
    mob.behavior()->OnSignal(mob, context, signal, value);
    ++signaled;
  }
  return signaled;
}

void Field::DispatchMobBehaviorEvents(const FieldClock::time_point now) {
  std::vector<MobBehaviorEvent>& events = pools_->mob_pool.behavior_events();
  // A hook only queues actions, so the list does not grow while it is walked
  for (const MobBehaviorEvent& event : events) {
    const mob::Mob* mob = pools_->mob_pool.Find(event.mob_id);
    if (mob == nullptr || mob->dead()) {
      continue;
    }
    if (event.type == MobBehaviorEventType::kSpawn) {
      QueueMobHpTagOnEnter(*mob, now);
      NoteStalkingMobSpawned(*mob);
      if (Encounter* encounter = running_encounter()) {
        EncounterContext context(*instance_, now);
        encounter->OnMobSpawn(context, *mob, field_id());
      }
    }
    if (mob->behavior() == nullptr) {
      continue;
    }
    mob::MobBehaviorContext context = MakeMobContext(*mob, now);
    if (event.type == MobBehaviorEventType::kSpawn) {
      mob->behavior()->OnSpawn(*mob, context);
    } else {
      mob->behavior()->OnControllerChange(*mob, context, event.old_controller);
    }
  }
  events.clear();
  if (!stalking_chases_.empty()) {
    UpdateStalkingChases(now);
  }
}

void Field::DrainMobActions(const FieldClock::time_point now) {
  size_t applied = 0;
  while (true) {
    DispatchMobBehaviorEvents(now);
    const std::optional<mob::MobAction> action = pools_->mob_actions.Pop();
    if (!action.has_value()) {
      // The encounter's actions share the budget, then their hooks drain here
      if (instance_ != nullptr && applied < constants::kMaxMobActionsPerDrain) {
        if (const size_t drained = instance_->DrainEncounterActions(now);
            drained > 0) {
          applied += drained;
          continue;
        }
      }
      break;
    }
    if (applied >= constants::kMaxMobActionsPerDrain) {
      util::LogWarn(
          "[MobAI] Field {}: {} actions dropped past the {} one drain applies "
          "(the next from {})",
          field_id(), 1 + pools_->mob_actions.Clear(),
          constants::kMaxMobActionsPerDrain, action->behavior);
      break;
    }
    ++applied;
    ApplyMobAction(*action, now);
  }
  std::string_view refused_by;
  if (const size_t refused = pools_->mob_actions.TakeRefused(refused_by);
      refused > 0) {
    util::LogWarn(
        "[MobAI] Field {}: {} actions refused, the queue was full (the first "
        "from {})",
        field_id(), refused, refused_by);
  }
}

MobApplyControlResult Field::OnMobApplyControl(
    const user::User& user, const ObjectId mob_id,
    const int32_t reported_priority, const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  if (const mob::Mob* mob = pools_->mob_pool.Find(mob_id); mob != nullptr) {
    const int32_t server_priority = mob::GetMobControlPriority(
        *mob, user.position().x, user.position().y, user.dead());
    if (reported_priority < server_priority - kMobControlPrioritySlack) {
      util::LogDebug(
          "[Field {}] {} claims priority {} for mob {}, the server finds {}",
          field_id(), user.character_id(), reported_priority, mob_id,
          server_priority);
    }
  }
  return pools_->mob_pool.ApplyControl(mob_id, user, user_pool_, now);
}

void Field::OnNpcMove(const user::User& controller,
                      const NpcMoveRequest& request) {
  npc::Npc* npc = pools_->npc_pool.Find(request.object_id);
  if (npc == nullptr || npc->controller() != controller.character_id() ||
      (npc->moves() && request.path == nullptr)) {
    return;
  }
  const MovePath* path = npc->moves() ? request.path : nullptr;
  if (const MovePathElem* last =
          path == nullptr ? nullptr : path->LastPositioned();
      last != nullptr) {
    npc->OnMove(last->x, last->y, last->move_action,
                static_cast<int16_t>(last->fh));
  }
  user_pool_.BroadcastCoalesced(net::packets::npc_pool::NpcMove(
      *npc, request.action, request.chat, request.duration, path));
}

void Field::OnFamiliarMove(user::User& user, const uint8_t slot,
                           const uint32_t familiar_id,
                           const std::span<const uint8_t> raw_path,
                           const MovePath& path) const {
  familiar::Familiar* summoned = user.familiars().mutable_summoned_familiar();
  if (slot != familiar::kFamiliarSlot || summoned == nullptr ||
      summoned->familiar_id != familiar_id) {
    return;
  }
  const MovePathElem* last = path.LastPositioned();
  if (last != nullptr) {
    if (std::abs(last->x - user.position().x) >
            constants::kFamiliarMaxOwnerDistanceX ||
        std::abs(last->y - user.position().y) >
            constants::kFamiliarMaxOwnerDistanceY) {
      util::LogDebug("[Familiar] {} move to ({}, {}) refused: far from owner",
                     user.character_id(), last->x, last->y);
      return;
    }
    summoned->x = last->x;
    summoned->y = last->y;
    summoned->foothold = last->fh;
    summoned->move_action = last->move_action;
  }
  user_pool_.BroadcastCoalesced(
      net::packets::familiar::FamiliarMove(user.character_id(), raw_path),
      &user);
}

void Field::OnDragonMove(user::User& user,
                         const std::span<const uint8_t> raw_path,
                         const MovePath& path) const {
  if (!user.companion().placed()) {
    return;
  }
  if (const MovePathElem* last = path.LastPositioned(); last != nullptr) {
    if (std::abs(last->x - user.position().x) >
            constants::kCompanionMaxOwnerDistanceX ||
        std::abs(last->y - user.position().y) >
            constants::kCompanionMaxOwnerDistanceY) {
      util::LogDebug("[Dragon] {} move to ({}, {}) refused: far from owner",
                     user.character_id(), last->x, last->y);
      return;
    }
    user.companion().MoveCompanion(last->x, last->y, last->fh,
                                   last->move_action);
  }
  user_pool_.BroadcastCoalesced(
      net::packets::dragon::DragonMove(user.character_id(), raw_path), &user);
}

void Field::OnAndroidMove(user::User& user,
                          const std::span<const uint8_t> raw_path,
                          const MovePath& path) const {
  if (!user.android().placed()) {
    return;
  }
  if (const MovePathElem* last = path.LastPositioned(); last != nullptr) {
    if (std::abs(last->x - user.position().x) >
            constants::kAndroidMaxOwnerDistanceX ||
        std::abs(last->y - user.position().y) >
            constants::kAndroidMaxOwnerDistanceY) {
      util::LogDebug("[Android] {} move to ({}, {}) refused: far from owner",
                     user.character_id(), last->x, last->y);
      return;
    }
    user.android().MoveAndroid(last->x, last->y, last->fh, last->move_action);
  }
  user_pool_.BroadcastCoalesced(
      net::packets::android::AndroidMove(user.character_id(), raw_path), &user);
}

void Field::OnFoxManMove(user::User& user,
                         const std::span<const uint8_t> raw_path,
                         const MovePath& path) const {
  if (!user.companion().placed() ||
      !user.buffs().temporary_stats().IsSet(
          stat::CharacterTemporaryStat::kChangeFoxMan)) {
    return;
  }
  if (const MovePathElem* last = path.LastPositioned(); last != nullptr) {
    if (std::abs(last->x - user.position().x) >
            constants::kCompanionMaxOwnerDistanceX ||
        std::abs(last->y - user.position().y) >
            constants::kCompanionMaxOwnerDistanceY) {
      util::LogDebug("[FoxMan] {} move to ({}, {}) refused: far from owner",
                     user.character_id(), last->x, last->y);
      return;
    }
    user.companion().MoveCompanion(last->x, last->y, last->fh,
                                   last->move_action);
  }
  user_pool_.BroadcastCoalesced(
      net::packets::fox_man::FoxManMove(user.character_id(), raw_path), &user);
}

void Field::OnSkillPetMove(user::User& user, const uint32_t key,
                           const uint8_t field_key,
                           const std::span<const uint8_t> raw_path,
                           const MovePath& path) const {
  const std::optional<skill_pet::SkillPet>& pet = user.companion().skill_pet();
  if (!pet || pet->key != key || field_key != user.field_key()) {
    return;
  }
  if (const MovePathElem* last = path.LastPositioned(); last != nullptr) {
    if (std::abs(last->x - user.position().x) >
            constants::kSkillPetMaxOwnerDistanceX ||
        std::abs(last->y - user.position().y) >
            constants::kSkillPetMaxOwnerDistanceY) {
      util::LogDebug("[SkillPet] {} move to ({}, {}) refused: far from owner",
                     user.character_id(), last->x, last->y);
      return;
    }
    user.companion().MoveSkillPet(
        last->x, last->y, static_cast<int16_t>(last->fh), last->move_action);
  }
  user_pool_.BroadcastCoalesced(
      net::packets::skill_pet::SkillPetMove(user.character_id(), key, raw_path),
      &user);
}

void Field::OnSkillPetAction(
    user::User& user, const uint32_t key, const uint8_t type,
    const uint8_t action, const std::string_view chat,
    const std::chrono::steady_clock::time_point now) const {
  const std::optional<skill_pet::SkillPet>& pet = user.companion().skill_pet();
  if (!pet || pet->key != key ||
      chat.size() > constants::kSkillPetChatMaxLength ||
      !user.companion().TakeSkillPetAction(now)) {
    return;
  }
  user_pool_.Broadcast(net::packets::skill_pet::SkillPetAction(
                           user.character_id(), key, type, action, chat),
                       &user);
}

void Field::OnSkillPetState(const user::User& user, const uint32_t key,
                            const uint8_t state) const {
  const std::optional<skill_pet::SkillPet>& pet = user.companion().skill_pet();
  if (!pet || pet->key != key) {
    return;
  }
  if (state != std::to_underlying(pet->state)) {
    util::LogDebug("[SkillPet] {} state {} dropped: the server holds {}",
                   user.character_id(), state, std::to_underlying(pet->state));
    return;
  }
  user_pool_.Broadcast(net::packets::skill_pet::SkillPetState(
                           user.character_id(), key, pet->state),
                       &user);
}

void Field::BroadcastRemoteView(const user::User& user) const {
  job::RemoteViewPackets view;
  job::BuildRemoteView(user, job::RemoteView::kEnter, view);
  view.ForEach(
      [this](const net::OutPacket& packet) { user_pool_.Broadcast(packet); });
}

void Field::OnFamiliarSingleTargetAttack(
    user::User& user,
    const familiar::FamiliarSingleTargetAttackRequest& request,
    const FieldClock::time_point now) {
  familiar::Familiar* summoned = user.familiars().FindActiveFamiliar(
      request.slot, request.familiar_id, request.field_key);
  if (summoned == nullptr || now - summoned->last_single_attack <
                                 constants::kMinFamiliarSingleAttackInterval) {
    return;
  }
  const wz::FamiliarTemplate* familiar_template =
      wz::FamiliarInfo::Get().GetFamiliar(
          static_cast<int32_t>(summoned->familiar_id));
  const mob::Mob* mob = pools_->mob_pool.Find(request.mob_id);
  if (familiar_template == nullptr || mob == nullptr || mob->dead()) {
    return;
  }
  const auto point =
      mob::GetMobTargetPoint(*mob, {.x = summoned->x, .y = summoned->y});
  if (std::abs(point.x - summoned->x) >
          (familiar_template->range / 2) +
              constants::kFamiliarAttackReachSlackX ||
      std::abs(point.y - summoned->y) >
          familiar::kFamiliarSearchRangeY +
              constants::kFamiliarAttackReachSlackY) {
    util::LogDebug("[Familiar] {} attack on mob {} skipped: out of reach",
                   user.character_id(), request.mob_id);
    user.combat().NotifyCombatNotice(
        combat::CombatNotice::kSkipped,
        std::format("familiar on mob {} skipped: out of reach",
                    mob->template_id()),
        now);
    return;
  }
  summoned->last_single_attack = now;
  familiar::FamiliarSingleTargetAttackRequest accepted = request;
  const int64_t max_damage = familiar::GetFamiliarMaxDamage(
      *familiar_template, *mob, user.character_data().character_stat().job,
      true);
  if (std::cmp_greater(accepted.damage, max_damage)) {
    util::LogWarn("[Familiar] {} line {} above the bound {}, clamped",
                  user.character_id(), accepted.damage, max_damage);
    user.combat().NotifyCombatNotice(
        combat::CombatNotice::kClamped,
        std::format("familiar line {} cut to {}", accepted.damage, max_damage),
        now);
    accepted.damage = static_cast<uint32_t>(max_damage);
  }
  if (user.combat().TakeRemoteRelay(now, false)) {
    user_pool_.BroadcastCoalesced(
        net::packets::familiar::FamiliarHit(user.character_id(), accepted),
        &user);
  }
  static_cast<void>(DamageMob(
      accepted.mob_id,
      MobDamageRequest{.attacker = user.character_id(),
                       .amount = accepted.damage,
                       .source = mob::MobDamageSource::kFamiliarAttack,
                       .show_hp_to = &user},
      now));
  user.familiars().IncFamiliarFatigue(constants::kFamiliarFatiguePerAttack);
}

void Field::OnFamiliarAttack(user::User& user,
                             const familiar::FamiliarAttackRequest& request,
                             const FieldClock::time_point now) {
  familiar::Familiar* summoned = user.familiars().FindActiveFamiliar(
      request.slot, request.familiar_id, request.field_key);
  if (summoned == nullptr) {
    return;
  }
  const wz::FamiliarInfo& familiars = wz::FamiliarInfo::Get();
  const wz::FamiliarTemplate* familiar_template =
      familiars.GetFamiliar(static_cast<int32_t>(summoned->familiar_id));
  const wz::FamiliarSkill* skill =
      familiar_template != nullptr
          ? familiars.GetSkill(familiar_template->skill_id)
          : nullptr;
  if (skill == nullptr ||
      std::cmp_not_equal(request.skill_id, skill->skill_id) ||
      std::cmp_greater(request.target_count, skill->target_count) ||
      (request.target_count > 0 &&
       std::cmp_not_equal(request.line_count, skill->attack_count)) ||
      now - summoned->last_skill_attack <
          std::chrono::seconds(skill->interval) -
              constants::kFamiliarSkillIntervalSlack) {
    util::LogDebug("[Familiar] {} attack with skill {} refused",
                   user.character_id(), request.skill_id);
    user.combat().NotifyCombatNotice(
        combat::CombatNotice::kRefused,
        std::format("familiar skill {} refused, see the log", request.skill_id),
        now);
    return;
  }
  const std::span<const familiar::FamiliarAttackTarget> targets =
      request.target_list();
  for (size_t index = 0; index < targets.size(); ++index) {
    if (std::ranges::contains(targets.first(index), targets[index].mob_id,
                              &familiar::FamiliarAttackTarget::mob_id)) {
      util::LogDebug("[Familiar] {} attack lists mob {} twice",
                     user.character_id(), targets[index].mob_id);
      return;
    }
  }
  if (const uint32_t crc = familiar::GetFamiliarSkillCrc(*skill);
      crc != request.skill_crc) {
    util::LogDebug("[Familiar] skill {} CRC {:#x}, the client sent {:#x}",
                   skill->skill_id, crc, request.skill_crc);
  }
  summoned->last_skill_attack = now;
  const int32_t reach_x =
      std::max(std::abs(skill->lt.x), std::abs(skill->rb.x)) +
      constants::kFamiliarAttackReachSlackX;
  const int32_t reach_y =
      std::max(std::abs(skill->lt.y), std::abs(skill->rb.y)) +
      constants::kFamiliarAttackReachSlackY;
  const int32_t job = user.character_data().character_stat().job;
  familiar::FamiliarAttackRequest accepted = request;
  accepted.target_count = 0;
  for (const familiar::FamiliarAttackTarget& target : targets) {
    const mob::Mob* mob = pools_->mob_pool.Find(target.mob_id);
    if (mob == nullptr || mob->dead()) {
      continue;
    }
    const auto point =
        mob::GetMobTargetPoint(*mob, {.x = summoned->x, .y = summoned->y});
    if (std::abs(point.x - summoned->x) > reach_x ||
        std::abs(point.y - summoned->y) > reach_y) {
      continue;
    }
    const int64_t max_damage =
        familiar::GetFamiliarMaxDamage(*familiar_template, *mob, job, false);
    familiar::FamiliarAttackTarget& kept =
        accepted.targets[accepted.target_count++];
    kept = target;
    for (uint32_t& damage : std::span(kept.damage).first(request.line_count)) {
      if (std::cmp_greater(damage, max_damage)) {
        util::LogWarn("[Familiar] {} line {} above the bound {}, clamped",
                      user.character_id(), damage, max_damage);
        user.combat().NotifyCombatNotice(
            combat::CombatNotice::kClamped,
            std::format("familiar line {} cut to {}", damage, max_damage), now);
        damage = static_cast<uint32_t>(max_damage);
      }
    }
  }
  if (accepted.target_count == 0) {
    return;
  }
  if (user.combat().TakeRemoteRelay(now, false)) {
    user_pool_.BroadcastCoalesced(
        net::packets::familiar::FamiliarAttack(user.character_id(), accepted),
        &user);
  }
  for (const familiar::FamiliarAttackTarget& target : accepted.target_list()) {
    int64_t total = 0;
    for (const uint32_t damage :
         std::span(target.damage).first(accepted.line_count)) {
      total += damage;
    }
    static_cast<void>(DamageMob(
        target.mob_id,
        MobDamageRequest{.attacker = user.character_id(),
                         .amount = total,
                         .source = mob::MobDamageSource::kFamiliarAttack,
                         .show_hp_to = &user},
        now));
  }
  user.familiars().IncFamiliarFatigue(constants::kFamiliarFatiguePerAttack);
}

void Field::OnUserEmotion(const user::User& user, const int32_t emotion,
                          const int32_t duration,
                          const bool by_item_option) const {
  user_pool_.BroadcastCoalesced(
      net::packets::user_pool::UserEmotion(user.character_id(), emotion,
                                           duration, by_item_option),
      &user);
}

bool Field::OnUserPortalTeleport(user::User& user,
                                 const PortalTeleportRequest& request) const {
  const wz::Portal* portal =
      field_template_->GetPortalByName(request.portal_name);
  const wz::Portal* target =
      portal == nullptr ? nullptr
                        : field_template_->GetPortalByName(portal->target_name);
  const user::FieldPosition& known = user.position();
  const auto encounter_closed = [&](const wz::Portal& asked) {
    Encounter* encounter = running_encounter();
    if (encounter == nullptr) {
      return false;
    }
    EncounterContext context(*instance_, FieldClock::now());
    return !encounter->AllowPortalTeleport(context, user.character_id(),
                                           field_id(), asked);
  };
  const char* refusal = nullptr;
  if (request.field_key != user.field_key()) {
    refusal = "stale field key";
  } else if (portal == nullptr) {
    refusal = "no such portal";
  } else if ((!PortalLeadsIntoField(*portal, *field_template_) &&
              !IsInFieldLinkPortal(*portal, *field_template_)) ||
             target == nullptr) {
    refusal = "portal does not lead into this field";
  } else if (encounter_closed(*portal)) {
    refusal = "the encounter closed the portal";
  } else if (request.target_position.x != target->x ||
             request.target_position.y != target->y) {
    refusal = "target position is not the target portal";
  } else if (!IsNearPortal(request.position.x, request.position.y, *portal) ||
             !IsServerPositionNearPortal(known, *portal)) {
    refusal = "user is not at the portal";
  }
  if (refusal != nullptr) {
    util::LogWarn(
        "[Field {}] Refused portal teleport of character {} through '{}' at "
        "({}, {}), server position ({}, {}): {}.",
        field_id(), user.character_id(), request.portal_name,
        request.position.x, request.position.y, known.x, known.y, refusal);
    return false;
  }
  user.OnMove(user::FieldPosition{.x = static_cast<int16_t>(target->x),
                                  .y = static_cast<int16_t>(target->y),
                                  .foothold = 0,
                                  .move_action = known.move_action});
  return true;
}

void Field::TeleportUserInField(user::User& user, const int16_t x,
                                const int16_t y,
                                const bool excl_request_reset) const {
  user::FieldPosition at = user.position();
  at.x = x;
  at.y = y;
  const std::optional<FootholdPoint> ground =
      GetFootholdUnderneath(*field_template_, at.x, at.y);
  at.foothold =
      ground && ground->y == at.y && IsFootholdActive(ground->foothold)
          ? static_cast<uint16_t>(ground->foothold)
          : 0;
  user.OnMove(at);
  user.socket().SendPacket(net::packets::user::UserTeleportByCalling(
      excl_request_reset, net::packets::user::TeleportCallingType::kNoEcho,
      user.character_id(), at.x, at.y));
}

bool Field::TakeInFieldLinkPortal(user::User& user,
                                  const TransferFieldRequest& request) const {
  const wz::Portal* portal =
      field_template_->GetPortalByName(request.portal_name);
  if (portal == nullptr || !IsInFieldLinkPortal(*portal, *field_template_)) {
    return false;
  }
  const wz::Portal* target =
      field_template_->GetPortalByName(portal->target_name);
  const user::FieldPosition& known = user.position();
  const char* refusal = nullptr;
  if (request.field_key != user.field_key()) {
    refusal = "stale field key";
  } else if (user.conversation().in_game_direction_mode() ||
             user.conversation().direction_mode()) {
    refusal = "a direction scene is active";
  } else if (!IsNearPortal(request.position.x, request.position.y, *portal) ||
             !IsServerPositionNearPortal(known, *portal)) {
    refusal = "user is not at the portal";
  } else if (Encounter* encounter = running_encounter()) {
    EncounterContext context(*instance_, FieldClock::now());
    if (!encounter->AllowPortalTeleport(context, user.character_id(),
                                        field_id(), *portal)) {
      refusal = "the encounter closed the portal";
    }
  }
  if (refusal != nullptr) {
    util::LogWarn(
        "[Field {}] Refused link portal of character {} through '{}' at "
        "({}, {}), server position ({}, {}): {}.",
        field_id(), user.character_id(), request.portal_name,
        request.position.x, request.position.y, known.x, known.y, refusal);
    user.socket().SendPacket(net::packets::field::TransferFieldReqIgnored(
        net::packets::field::TransferFieldReqIgnoredCode::kCannotGoThere));
    return true;
  }
  TeleportUserInField(user, static_cast<int16_t>(target->x),
                      static_cast<int16_t>(target->y), true);
  return true;
}

std::optional<TransferTarget> Field::OnUserTransferFieldRequest(
    const user::User& user, const TransferFieldRequest& request) const {
  const wz::Portal* portal =
      field_template_->GetPortalByName(request.portal_name);
  const wz::FieldTemplate* destination =
      portal == nullptr ? nullptr
                        : wz::FieldInfo::Get().GetField(portal->target_field);
  const user::FieldPosition& known = user.position();
  const char* refusal = nullptr;
  if (request.field_key != user.field_key()) {
    refusal = "stale field key";
  } else if (user.conversation().in_game_direction_mode() ||
             user.conversation().direction_mode()) {
    refusal = "a direction scene is active";
  } else if (portal == nullptr) {
    refusal = "no such portal";
  } else if (portal->target_field == kNoTargetField ||
             portal->target_field == field_id() ||
             PortalLeadsIntoField(*portal, *field_template_)) {
    refusal = "portal does not lead to another field";
  } else if (destination == nullptr) {
    refusal = "target field does not exist";
  } else if (!IsNearPortal(request.position.x, request.position.y, *portal) ||
             !IsServerPositionNearPortal(known, *portal)) {
    refusal = "user is not at the portal";
  }
  if (refusal != nullptr) {
    util::LogWarn(
        "[Field {}] Refused transfer of character {} through '{}' at "
        "({}, {}), server position ({}, {}): {}.",
        field_id(), user.character_id(), request.portal_name,
        request.position.x, request.position.y, known.x, known.y, refusal);
    return std::nullopt;
  }
  if (instance_ != nullptr && instance_->exit_portals_return() &&
      !instance_->Contains(portal->target_field)) {
    return instance_->ExitTarget();
  }
  TransferTarget target;
  target.field_id = portal->target_field;
  target.follow_portal = portal;
  if (instance_ != nullptr && instance_->Contains(portal->target_field)) {
    target.instance = instance_->id();
  }
  if (const wz::Portal* arrival =
          destination->GetPortalByName(portal->target_name);
      arrival != nullptr) {
    target.portal = static_cast<uint8_t>(arrival->sn);
  } else if (NoteMissingPortalWarning(portal->name)) {
    util::LogWarn(
        "[Field {}] Portal '{}' leads to missing portal '{}' of field {}, "
        "using a start point.",
        field_id(), portal->name, portal->target_name, portal->target_field);
  } else {
    util::LogDebug(
        "[Field {}] Portal '{}' leads to missing portal '{}' of field {}, "
        "using a start point.",
        field_id(), portal->name, portal->target_name, portal->target_field);
  }
  return target;
}

bool Field::NoteMissingPortalWarning(const std::string_view portal_name) const {
  if (warned_missing_portals_.size() >= kMaxWarnedMissingPortals ||
      std::ranges::contains(warned_missing_portals_, portal_name)) {
    return false;
  }
  warned_missing_portals_.emplace_back(portal_name);
  return true;
}

bool Field::SetNpcEnabled(const int32_t template_id, const bool enabled) {
  const std::optional<ObjectId> object_id =
      pools_->npc_pool.SetEnabledByTemplate(template_id, enabled);
  if (!object_id) {
    return false;
  }
  user_pool_.Broadcast(
      net::packets::npc_pool::NpcUpdateLimitedInfo(*object_id, enabled),
      nullptr);
  return true;
}

bool Field::CancelUserDisease(
    const uint32_t character_id, const int32_t skill,
    [[maybe_unused]] const FieldClock::time_point now) {
  if (skill <= 0) {
    return false;
  }
  const auto mob_skill = static_cast<mob::MobSkillId>(skill);
  if (character_id != kEveryFieldUser) {
    user::User* user = user_pool_.Find(character_id);
    return user != nullptr && CancelMobDiseaseOfUser(*user, mob_skill);
  }
  bool cancelled = false;
  for (user::User* user : user_pool_.users()) {
    cancelled = CancelMobDiseaseOfUser(*user, mob_skill) || cancelled;
  }
  return cancelled;
}

bool Field::SetMobController(const ObjectId mob_id, const uint32_t character_id,
                             const FieldClock::time_point pin_until,
                             const FieldClock::time_point now) {
  const MobActionScope scope(*this, now);
  const user::User* user = user_pool_.Find(character_id);
  if (user == nullptr || user->dead()) {
    return false;
  }
  return pools_->mob_pool.ForceController(mob_id, *user, user_pool_, pin_until,
                                          now);
}

namespace {

// A route walks from its first node to a second one at the least
constexpr size_t kMinEscortRouteNodes = 2;
// CField::OnBlowWeather 0x7B7510: item 0 reads no text and ends the weather
constexpr int32_t kEscortWeatherCleared = 0;

}  // namespace

const mob::Escort* Field::FindEscort(const ObjectId mob_id) const {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  return mob == nullptr || mob->dead() ? nullptr : mob->escort();
}

mob::Escort* Field::FindMutableEscort(const ObjectId mob_id) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  return mob == nullptr || mob->dead() ? nullptr : mob->mutable_escort();
}

Field::FieldEscort* Field::FindFieldEscort(const ObjectId mob_id) {
  return util::FindPtr(pools_->escorts, mob_id, &FieldEscort::mob_id);
}

std::optional<ObjectId> Field::FirstEscortMob() const {
  for (const FieldEscort& escort : pools_->escorts) {
    if (FindEscort(escort.mob_id) != nullptr) {
      return escort.mob_id;
    }
  }
  return std::nullopt;
}

size_t Field::StartEscort(const ObjectId mob_id, const mob::EscortStart& start,
                          const FieldClock::time_point now) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || !mob::IsEscortMob(mob->mob_template())) {
    util::LogWarn("[Escort] Field {} mob {} is no live escort mob", field_id(),
                  mob_id);
    return 0;
  }
  const wz::EscortNodeInfo& info = field_template_->escort_node_info();
  const int32_t start_key = start.start_key.value_or(info.start);
  const int32_t finish_key = start.finish_key.value_or(info.end);
  std::optional<mob::EscortRoute> route =
      info.empty() ? std::nullopt
                   : mob::EscortRoute::Build(info, start_key, finish_key,
                                             start.choice, channel_->rng);
  if (!route || route->size() < kMinEscortRouteNodes) {
    util::LogWarn("[Escort] Field {} mob {} has no route from node {} to {}",
                  field_id(), mob_id, start_key, finish_key);
    return 0;
  }
  FieldEscort* entry = FindFieldEscort(mob_id);
  if (entry == nullptr && pools_->escorts.full()) {
    UpdateEscorts(now);
  }
  if (entry == nullptr && pools_->escorts.full()) {
    util::LogWarn("[Escort] Field {} walks {} escorts, mob {} refused",
                  field_id(), pools_->escorts.size(), mob_id);
    return 0;
  }
  if (entry == nullptr) {
    entry = pools_->escorts.TryPush(
        FieldEscort{.mob_id = mob_id, .weather_shown = false});
  } else {
    ClearEscortWeather(*entry);
  }
  auto escort = std::make_unique<mob::Escort>();
  escort->route = *route;
  escort->progress.Start(escort->route, now);
  const size_t count = escort->route.size();
  const size_t stops = escort->route.CountStops();
  const bool stopped = escort->progress.phase() == mob::EscortPhase::kStopped;
  mob->SetEscort(std::move(escort));
  util::LogInfo(
      "[Escort] Field {} mob {} walks {} nodes from node {} to {}, {} stops",
      field_id(), mob_id, count, start_key, finish_key, stops);
  SendEscortPath(*mob, now);
  if (stopped) {
    SayEscortStopLine(mob_id, now);
  }
  RefreshEscortDeadline();
  return count;
}

void Field::SendEscortPath(const mob::Mob& mob,
                           const FieldClock::time_point now) const {
  const user::User* controller = user_pool_.Find(mob.controller());
  if (controller == nullptr || mob.escort() == nullptr) {
    return;
  }
  user_pool_.FlushBroadcasts();
  controller->socket().SendPacket(
      net::packets::mob_pool::MobRequestResultEscortInfo(mob, *mob.escort(),
                                                         now));
}

bool Field::OnMobRequestEscortInfo(const user::User& user,
                                   const ObjectId mob_id,
                                   const FieldClock::time_point now) {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() ||
      mob->controller() != user.character_id() || mob->escort() == nullptr ||
      mob->escort()->progress.phase() == mob::EscortPhase::kArrived) {
    return false;
  }
  SendEscortPath(*mob, now);
  return true;
}

bool Field::OnMobEscortCollision(const user::User& user, const ObjectId mob_id,
                                 const uint32_t dest_index,
                                 const FieldClock::time_point now) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() ||
      mob->controller() != user.character_id() ||
      mob->mutable_escort() == nullptr) {
    return false;
  }
  mob::Escort& escort = *mob->mutable_escort();
  const mob::EscortCollisionCheck check =
      escort.progress.Check(escort.route, dest_index, now);
  if (check == mob::EscortCollisionCheck::kAlreadyArrived) {
    return false;
  }
  const int32_t saved = escort.progress.dest_index();
  if (check != mob::EscortCollisionCheck::kAccepted &&
      check != mob::EscortCollisionCheck::kArrived) {
    util::LogInfo("[Escort] Field {} mob {} node {} refused ({}), back to {}",
                  field_id(), mob_id, dest_index, std::to_underlying(check),
                  saved);
    if (check == mob::EscortCollisionCheck::kStopped ||
        dest_index >= escort.route.size()) {
      SendEscortPath(*mob, now);
    } else {
      user_pool_.FlushBroadcasts();
      user.socket().SendPacket(
          net::packets::mob_pool::MobEscortReturnBefore(mob_id, saved));
    }
    return false;
  }
  escort.progress.Reach(escort.route, now);
  const bool arrived = escort.progress.phase() == mob::EscortPhase::kArrived;
  const bool stopped = escort.progress.phase() == mob::EscortPhase::kStopped;
  std::string_view reached_note;
  if (arrived) {
    reached_note = ", arrived";
  } else if (stopped) {
    reached_note = ", stops";
  }
  util::LogInfo("[Escort] Field {} mob {} reached index {} (node {}) of {}{}",
                field_id(), mob_id, saved,
                escort.route.node(static_cast<size_t>(saved)).key,
                escort.route.size(), reached_note);
  if (stopped) {
    SayEscortStopLine(mob_id, now);
  }
  RefreshEscortDeadline();
  NotifyEscortNode(mob_id, saved, arrived);
  return true;
}

bool Field::OnMobEscortStopEndRequest(const user::User& user,
                                      const ObjectId mob_id,
                                      const FieldClock::time_point now) {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() ||
      mob->controller() != user.character_id() || mob->escort() == nullptr) {
    return false;
  }
  const mob::EscortProgress& progress = mob->escort()->progress;
  if (progress.phase() != mob::EscortPhase::kStopped ||
      now < progress.stop_end()) {
    return false;
  }
  EndEscortStop(mob_id);
  RefreshEscortDeadline();
  return true;
}

bool Field::ReturnEscort(const ObjectId mob_id, const int32_t dest_index,
                         const FieldClock::time_point now) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  mob::Escort* escort =
      mob != nullptr && !mob->dead() ? mob->mutable_escort() : nullptr;
  if (escort == nullptr || dest_index < 0 ||
      std::cmp_greater_equal(dest_index, escort->route.size())) {
    return false;
  }
  if (FieldEscort* entry = FindFieldEscort(mob_id)) {
    ClearEscortWeather(*entry);
  }
  escort->progress.Return(dest_index, now);
  if (const user::User* controller = user_pool_.Find(mob->controller())) {
    SendEscortPath(*mob, now);
    controller->socket().SendPacket(
        net::packets::mob_pool::MobEscortReturnBefore(mob_id, dest_index));
  }
  util::LogInfo("[Escort] Field {} mob {} returned to index {}", field_id(),
                mob_id, dest_index);
  RefreshEscortDeadline();
  return true;
}

bool Field::AdvanceEscort(const ObjectId mob_id,
                          const FieldClock::time_point now) {
  const mob::Escort* escort = FindEscort(mob_id);
  if (escort == nullptr ||
      escort->progress.phase() == mob::EscortPhase::kArrived) {
    return false;
  }
  const int32_t reached = escort->progress.dest_index();
  if (std::cmp_greater_equal(reached + 1, escort->route.size())) {
    return FinishEscort(mob_id, now);
  }
  if (!ReturnEscort(mob_id, reached + 1, now)) {
    return false;
  }
  NotifyEscortNode(mob_id, reached, false);
  return true;
}

bool Field::FinishEscort(const ObjectId mob_id,
                         const FieldClock::time_point now) {
  const mob::Escort* walking = FindEscort(mob_id);
  if (walking == nullptr ||
      walking->progress.phase() == mob::EscortPhase::kArrived) {
    return false;
  }
  const auto last = static_cast<int32_t>(walking->route.size() - 1);
  if (!ReturnEscort(mob_id, last, now)) {
    return false;
  }
  mob::Escort* escort = FindMutableEscort(mob_id);
  escort->progress.Finish(escort->route);
  util::LogInfo("[Escort] Field {} mob {} finished at index {}", field_id(),
                mob_id, last);
  RefreshEscortDeadline();
  NotifyEscortNode(mob_id, last, true);
  return true;
}

bool Field::EscortSay(
    const ObjectId mob_id,
    const net::packets::mob_pool::MobEscortStopSayInfo& line) {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  user_pool_.Broadcast(net::packets::mob_pool::MobEscortStopSay(mob_id, line));
  return true;
}

void Field::SayEscortStopLine(const ObjectId mob_id,
                              const FieldClock::time_point now) {
  mob::Escort* escort = FindMutableEscort(mob_id);
  const wz::EscortNode* node =
      escort != nullptr ? escort->progress.stop_node() : nullptr;
  if (node == nullptr) {
    return;
  }
  const wz::EscortSayLine* line =
      escort->progress.TakeSayLine(now, channel_->rng);
  if (line == nullptr) {
    return;
  }
  const wz::EscortStopInfo& stop = node->stop;
  const bool weather = stop.is_weather &&
                       IsBlowWeatherItem(stop.chat_balloon) &&
                       CanStartCashWeather();
  net::packets::mob_pool::MobEscortStopSayInfo say;
  say.time = mob::EscortSayTime(stop);
  say.chat_balloon =
      stop.is_weather ? mob::kDefaultEscortChatBalloon : stop.chat_balloon;
  say.no_balloon = weather;
  say.say = line->say;
  say.act = mob::EscortSayActOf(line->act);
  EscortSay(mob_id, say);
  if (weather) {
    BlowWeather(stop.chat_balloon, line->say);
    if (FieldEscort* entry = FindFieldEscort(mob_id)) {
      entry->weather_shown = true;
    }
  }
}

void Field::EndEscortStop(const ObjectId mob_id) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  mob::Escort* escort =
      mob != nullptr && !mob->dead() ? mob->mutable_escort() : nullptr;
  if (escort == nullptr) {
    return;
  }
  const int32_t index = escort->progress.dest_index();
  escort->progress.EndStop();
  if (FieldEscort* entry = FindFieldEscort(mob_id)) {
    ClearEscortWeather(*entry);
  }
  if (const user::User* controller = user_pool_.Find(mob->controller())) {
    user_pool_.FlushBroadcasts();
    controller->socket().SendPacket(
        net::packets::mob_pool::MobEscortStopEndPermmision(mob_id));
  }
  util::LogDebug("[Escort] Field {} mob {} walks on to index {}", field_id(),
                 mob_id, index);
}

void Field::ClearEscortWeather(FieldEscort& escort) {
  if (!escort.weather_shown) {
    return;
  }
  escort.weather_shown = false;
  if (!cash_weather_) {
    BlowWeather(kEscortWeatherCleared, {});
  }
}

void Field::UpdateEscorts(const FieldClock::time_point now) {
  pools_->escorts.EraseIf([this](FieldEscort& entry) {
    if (FindEscort(entry.mob_id) != nullptr) {
      return false;
    }
    ClearEscortWeather(entry);
    return true;
  });
  for (const FieldEscort& entry : pools_->escorts) {
    const ObjectId mob_id = entry.mob_id;
    const mob::Escort* escort = FindEscort(mob_id);
    if (escort == nullptr ||
        escort->progress.phase() != mob::EscortPhase::kStopped) {
      continue;
    }
    if (now >= escort->progress.stop_end()) {
      EndEscortStop(mob_id);
    } else if (now >= escort->progress.next_say()) {
      SayEscortStopLine(mob_id, now);
    }
  }
  RefreshEscortDeadline();
}

void Field::RefreshEscortDeadline() {
  next_escort_deadline_ = FieldClock::time_point::max();
  for (const FieldEscort& entry : pools_->escorts) {
    const mob::Escort* escort = FindEscort(entry.mob_id);
    next_escort_deadline_ =
        std::min(next_escort_deadline_, escort != nullptr
                                            ? escort->progress.next_deadline()
                                            : FieldClock::time_point::min());
  }
}

void Field::NotifyEscortNode(const ObjectId mob_id, const int32_t index,
                             const bool arrived) {
  if (instance_ != nullptr && instance_->owner() != nullptr) {
    instance_->owner()->OnEscortNode(*instance_, mob_id, index, arrived);
  }
}

namespace {

// Map.wz decHP with no decInterval drains this often
constexpr std::chrono::milliseconds kDefaultFieldDecHpInterval{10000};

// Field::SkillInfo::IsSkill 0x880F80: allowed only in fieldType 14 and 18
constexpr auto kNoviceEventSkills = std::to_array<int32_t>(
    {skill::SkillIdValue(skill::SkillId::kNoviceBambooRain),
     skill::SkillIdValue(skill::SkillId::kNoviceInvincibility),
     skill::SkillIdValue(skill::SkillId::kNovicePowerExplosion)});
constexpr auto kNoviceEventSkillFieldTypes = std::to_array<int32_t>({14, 18});
// Field::SkillInfo::IsSkill 0x880F80: Rage of Pharaoh only in fieldType 23
constexpr int32_t kRageOfPharaohFieldType = 23;

struct NoSkillLevelBand {
  int32_t low = 0;
  int32_t high = 0;
};

// Field::SkillInfo::IsSkill 0x880F80: noSkill class 1-4 as Evan job levels
constexpr auto kEvanNoSkillBands =
    std::to_array<NoSkillLevelBand>({{.low = 1, .high = 2},
                                     {.low = 3, .high = 6},
                                     {.low = 7, .high = 8},
                                     {.low = 9, .high = 10}});
// Field::SkillInfo::IsSkill 0x880F80: class 1-4 as Dual Blade jobs past 430
constexpr auto kDualNoSkillBands =
    std::to_array<NoSkillLevelBand>({{.low = 0, .high = 0},
                                     {.low = 1, .high = 2},
                                     {.low = 3, .high = 3},
                                     {.low = 4, .high = 4}});
// Field::SkillInfo::IsSkill 0x880F80: class 1-4 as Beast Tamer reqLevel
constexpr auto kBeastTamerNoSkillBands = std::to_array<NoSkillLevelBand>(
    {{.low = 10, .high = 29},
     {.low = 30, .high = 59},
     {.low = 60, .high = 99},
     {.low = 100, .high = std::numeric_limits<int32_t>::max()}});
// Field::SkillInfo::IsSkill 0x880F80: a skill with no entry counts as level 1
constexpr int32_t kNoSkillEntryReqLevel = 1;

[[nodiscard]] bool InNoSkillBand(const std::span<const NoSkillLevelBand> bands,
                                 const int32_t no_skill_class,
                                 const int32_t value) {
  if (no_skill_class < 1 || std::cmp_greater(no_skill_class, bands.size())) {
    return false;
  }
  const NoSkillLevelBand& band = bands[static_cast<size_t>(no_skill_class - 1)];
  return value >= band.low && value <= band.high;
}

[[nodiscard]] bool IsNoSkillClass(const int32_t no_skill_class,
                                  const int32_t skill_id) {
  const int32_t root = skill_id / skill::kSkillsPerRoot;
  if (job::IsEvanJob(root)) {
    return InNoSkillBand(kEvanNoSkillBands, no_skill_class,
                         skill::GetStealSkillJobLevel(skill_id));
  }
  if (job::IsDualJob(root)) {
    return InNoSkillBand(kDualNoSkillBands, no_skill_class,
                         root - job::JobId(job::Job::kDual1));
  }
  if (job::IsBeastTamerJob(root)) {
    const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
    return InNoSkillBand(kBeastTamerNoSkillBands, no_skill_class,
                         skill != nullptr ? skill->req_user_level().level
                                          : kNoSkillEntryReqLevel);
  }
  return no_skill_class == skill::GetStealSkillJobLevel(skill_id);
}

// Field::SkillInfo::IsSkill 0x880F80 matches these in either list
[[nodiscard]] bool IsNoviceSkillOutsideItsFieldType(const int32_t field_type,
                                                    const int32_t skill_id) {
  const int32_t novice = skill::GetNoviceSkillFromRace(skill_id);
  return (!std::ranges::contains(kNoviceEventSkillFieldTypes, field_type) &&
          std::ranges::contains(kNoviceEventSkills, novice)) ||
         (field_type != kRageOfPharaohFieldType &&
          novice == skill::SkillIdValue(skill::SkillId::kNoviceRageOfPharaoh));
}

[[nodiscard]] bool IsEveryJobForFieldSkillGate(
    [[maybe_unused]] const int32_t job) {
  return true;
}

// CField::IsMoveSkillOnly 0x7826C0 tests CField+860 for this bit
constexpr int32_t kFieldOptMoveSkillOnly = 0x10000000;
// is_moving_skill 0xCD9070 accepts these IDs regardless of info/type
constexpr auto kFieldMovingSkills = std::to_array<int32_t>(
    {skill::SkillIdValue(skill::SkillId::kCitizenMechanicDash),
     skill::SkillIdValue(skill::SkillId::kFlameWizard2Flashfire),
     skill::SkillIdValue(skill::SkillId::kWindBreakerWindWalk),
     skill::SkillIdValue(skill::SkillId::kHidden2BackStep),
     skill::SkillIdValue(skill::SkillId::kDSlayer2ChaosLock),
     skill::SkillIdValue(skill::SkillId::kZeroJrBurstStep),
     skill::SkillIdValue(skill::SkillId::kBeastTamer3Fly)});
constexpr int32_t kFirstMovingSkillType = 40;
constexpr int32_t kLastMovingSkillType = 42;
// is_vehicle_skill 0xC6DE60
constexpr auto kFieldVehicleSkills = std::to_array<int32_t>(
    {skill::SkillIdValue(skill::SkillId::kNoviceSuperTransformation),
     skill::SkillIdValue(skill::SkillId::kNoviceBattleship),
     skill::SkillIdValue(skill::SkillId::kMercedesJrSylvidia1160),
     skill::SkillIdValue(skill::SkillId::kMercedesJrSylvidia1161),
     skill::SkillIdValue(skill::SkillId::kPhantomJrRolls),
     skill::SkillIdValue(skill::SkillId::kPhantomJrRoyce),
     skill::SkillIdValue(skill::SkillId::kDSlayerJrDemonWings1109),
     skill::SkillIdValue(skill::SkillId::kDSlayerJrDemonWings1159),
     skill::SkillIdValue(skill::SkillId::kWildHunterJaguarRider),
     skill::SkillIdValue(skill::SkillId::kMechanicHumanoidMech),
     skill::SkillIdValue(skill::SkillId::kMechanic3TankMech),
     skill::SkillIdValue(skill::SkillId::kCommonMonsterRiding)});
// The Skill.wz images that hold the event riding skills
constexpr auto kEventVehicleSkillRoots = std::to_array<int32_t>({8000, 8001});

}  // namespace

bool IsEventVehicleSkill(const int32_t skill_id) {
  if (!std::ranges::contains(kEventVehicleSkillRoots,
                             skill::GetSkillRoot(skill_id))) {
    return false;
  }
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  return skill != nullptr &&
         (skill->vehicle_id() != 0 || skill->taming_mob() != 0);
}

bool Field::IsMoveSkillOnly(const int32_t skill_id) const {
  if ((field_template_->field_limit() & kFieldOptMoveSkillOnly) == 0 ||
      std::ranges::contains(kFieldMovingSkills, skill_id) ||
      std::ranges::contains(kFieldVehicleSkills, skill_id) ||
      IsEventVehicleSkill(skill_id)) {
    return false;
  }
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  return skill == nullptr || skill->info_type() < kFirstMovingSkillType ||
         skill->info_type() > kLastMovingSkillType;
}

bool Field::IsOnlyUseSkill(const int32_t skill_id) const {
  if (field_template_->star_planet() != 0 &&
      constants::IsDanceSkill(skill_id)) {
    return true;
  }
  const wz::NoSkillInfo& only_use = field_template_->only_use_skill();
  if (only_use.empty()) {
    return false;
  }
  if (IsNoviceSkillOutsideItsFieldType(field_template_->field_type(),
                                       skill_id)) {
    return true;
  }
  return std::ranges::any_of(only_use.classes,
                             [&](const int32_t only_use_class) {
                               return IsNoSkillClass(only_use_class, skill_id);
                             }) ||
         std::ranges::contains(only_use.skills, skill_id);
}

bool Field::IsUsableQuarterViewRiding(const int32_t skill_id) const {
  if (field_template_->quarter_view() == 0 ||
      field_template_->usable_quarter_view_riding() == 0) {
    return false;
  }
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  return skill != nullptr && skill->quarter_view_riding();
}

bool Field::IsUsableQuarterViewAction(const int32_t skill_id) const {
  if (field_template_->star_planet() == 0) {
    return false;
  }
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  return skill != nullptr && skill->quarter_view_action();
}

bool Field::IsSkillForbidden(const int32_t skill_id) const {
  if (IsNoviceSkillOutsideItsFieldType(field_template_->field_type(),
                                       skill_id)) {
    return true;
  }
  if (const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
      skill != nullptr && skill->is_forbidden() &&
      !field_template_->IsSkillPermitted(skill_id)) {
    return true;
  }
  const wz::NoSkillInfo& no_skill = field_template_->no_skill();
  return std::ranges::any_of(no_skill.classes,
                             [&](const int32_t no_skill_class) {
                               return IsNoSkillClass(no_skill_class, skill_id);
                             }) ||
         std::ranges::contains(no_skill.skills, skill_id);
}

// CField::IsSkillForbidden 0x790350 stops the cast in the client
LONEMS_JOB_SKILL_GATE(JobScope::Predicate(&IsEveryJobForFieldSkillGate)) {
  const Field* field = user.field();
  if (field != nullptr && !field->field_template().only_use_skill().empty() &&
      !field->IsOnlyUseSkill(skill_id)) {
    return "the field's onlyUseSkill list leaves the skill out";
  }
  if (field != nullptr && field->IsSkillForbidden(skill_id) &&
      !field->IsUsableQuarterViewRiding(skill_id) &&
      !field->IsUsableQuarterViewAction(skill_id)) {
    return "the field forbids the skill";
  }
  if (field != nullptr && field->IsMoveSkillOnly(skill_id)) {
    return "the field allows move skills only";
  }
  return std::nullopt;
}

bool Field::TeleportMobToMapPoint(const ObjectId mob_id, const int32_t point) {
  const std::span<const wz::MobTeleportPoint> points =
      field_template_->mob_teleport_points();
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || points.empty() ||
      std::cmp_greater_equal(point, points.size())) {
    return false;
  }
  const int32_t last = static_cast<int32_t>(points.size()) - 1;
  int32_t index = point;
  if (index < 0) {
    index = channel_->rng != nullptr ? channel_->rng->NextInt(0, last) : 0;
  }
  const wz::MobTeleportPoint& target = points[static_cast<size_t>(index)];
  if (!std::in_range<int16_t>(target.x) || !std::in_range<int16_t>(target.y)) {
    return false;
  }
  mob::MobTeleportRequest sent;
  sent.type = mob::kMobTeleportToPoint;
  sent.x = target.x;
  sent.y = target.y;
  user_pool_.Broadcast(net::packets::mob_pool::MobTeleport(mob_id, sent),
                       nullptr);
  const std::optional<FootholdPoint> floor =
      GetFootholdUnderneath(*field_template_, target.x, target.y);
  mob->OnMove(static_cast<int16_t>(target.x), static_cast<int16_t>(target.y),
              mob->facing_left() ? kMobTeleportFacingLeftAction
                                 : kMobTeleportFacingRightAction,
              floor ? static_cast<int16_t>(floor->foothold) : mob->foothold());
  util::LogDebug("[Field {}] mob {} to mobTeleport point {} ({}, {})",
                 field_id(), mob_id, index, target.x, target.y);
  return true;
}

void Field::SetWitchtowerScore(const uint8_t score) {
  witchtower_score_ = score;
  user_pool_.Broadcast(net::packets::field::WitchtowerScore(score));
}

namespace {

[[nodiscard]] int32_t FlatFieldDecHpLoss(const user::User& user,
                                         const int32_t dec_hp,
                                         const bool spares_life) {
  const int64_t thaw = std::abs(int64_t{user.buffs().temporary_stats().GetValue(
      stat::CharacterTemporaryStat::kThaw)});
  const int64_t hp = user.character_data().character_stat().hp;
  const int64_t hp_it_may_take =
      spares_life ? hp - constants::kNonLethalFieldDrainMinHpLeft : hp;
  return static_cast<int32_t>(std::clamp<int64_t>(
      int64_t{dec_hp} - thaw, 0, std::max<int64_t>(hp_it_may_take, 0)));
}

}  // namespace

void Field::UpdateFieldDecHp(const FieldClock::time_point now) {
  const int32_t dec_hp = field_template_->dec_hp();
  const int32_t dec_hp_rate =
      instance_ != nullptr && instance_->DrainsPercentHpIn(field_id())
          ? std::clamp(field_template_->dec_hp_r(), 0,
                       constants::kMaxFieldDecHpRate)
          : 0;
  if ((dec_hp <= 0 && dec_hp_rate <= 0) || user_pool_.empty()) {
    next_field_dec_hp_.reset();
    return;
  }
  const int32_t interval_ms = field_template_->dec_interval();
  const std::chrono::milliseconds interval =
      interval_ms > 0 ? std::chrono::milliseconds(interval_ms)
                      : kDefaultFieldDecHpInterval;
  if (!next_field_dec_hp_) {
    next_field_dec_hp_ = now + interval;
    return;
  }
  if (now < *next_field_dec_hp_) {
    return;
  }
  next_field_dec_hp_ = now + interval;
  const bool drain_spares_life =
      instance_ != nullptr && instance_->DrainsNonLethallyIn(field_id());
  const int32_t protect_item = field_template_->protect_item();
  const bool protect_is_equip =
      protect_item != 0 &&
      item::GetInventoryType(protect_item) == inventory::InventoryType::kEquip;
  field_dec_hp_targets_.clear();
  for (const user::User* user : user_pool_.users()) {
    const bool protected_by_item =
        protect_item != 0 &&
        (protect_is_equip
             ? inventory::IsItemWorn(user->character_data(), protect_item)
             : inventory::GetItemCount(user->character_data(), protect_item) >
                   0);
    if (!user->dead() && !protected_by_item) {
      field_dec_hp_targets_.push_back(user->character_id());
    }
  }
  for (const uint32_t character_id : field_dec_hp_targets_) {
    user::User* user = user_pool_.Find(character_id);
    if (user == nullptr || user->dead()) {
      continue;
    }
    const int32_t hp = user->character_data().character_stat().hp;
    const int32_t lost =
        dec_hp_rate > 0
            ? static_cast<int32_t>(std::min<int64_t>(
                  int64_t{user->stat().basic_stat().mhp} * dec_hp_rate /
                      constants::kFieldDecHpRatePercent,
                  int64_t{hp} - constants::kNonLethalFieldDrainMinHpLeft))
            : FlatFieldDecHpLoss(*user, dec_hp, drain_spares_life);
    if (lost <= 0) {
      continue;
    }
    if (field_template_->is_dec_view() != 0) {
      user->socket().SendPacket(
          net::packets::user::UserEffectLocalIncDecHpEx(-lost));
      user_pool_.BroadcastCoalesced(
          net::packets::user::UserEffectRemoteIncDecHpEx(character_id, -lost),
          user);
    }
    user->stat().IncHp(-lost);
  }
}

void Field::OnPlayerHitMob(user::User& user, const ObjectId mob_id,
                           const int32_t skill_id, const int64_t dealt,
                           const FieldClock::time_point now) {
  BreakMobCastingBarOnHit(mob_id, skill_id, now);
  BanUserOnMobHit(user, mob_id, dealt, now);
}

void Field::ApplyObstacleDisease(user::User& user,
                                 const combat::HitRequest& hit,
                                 const FieldClock::time_point now) {
  const int32_t disease = hit.obstacle >> combat::kObstacleDiseaseShift;
  const int32_t level = hit.obstacle & combat::kObstacleLevelMask;
  if (disease == 0) {
    return;
  }
  const bool declared = std::ranges::any_of(
      field_template_->obstacles(), [&](const wz::ObstacleInfo& obstacle) {
        return obstacle.disease == disease && obstacle.level == level &&
               int64_t{hit.damage} * util::kPercent <=
                   int64_t{obstacle.damage} *
                       (util::kPercent + combat::kObstacleDamageSpreadPercent);
      });
  if (!declared) {
    util::LogWarn(
        "[Hit] {} obstacle pair not in field {}: disease {} level {} for {}",
        user.character_id(), field_id(), disease, level, hit.damage);
    return;
  }
  std::ignore = ApplyMobDisease(user, disease, level, now);
}

}  // namespace lonems::game::field
