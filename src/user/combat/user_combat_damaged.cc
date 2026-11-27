#include <algorithm>
#include <cassert>
#include <chrono>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <string_view>
#include <tuple>
#include <utility>

#include "account/account.h"
#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/level.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/set_damaged.h"
#include "game/combat/combat.h"
#include "game/combat/damage_replay.h"
#include "game/constants/skill/combat_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/pool/field_attack_obj_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/the_seed/the_seed.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/body_part.h"
#include "game/item/item_use.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/mob/mob_skill.h"
#include "game/skill/skill.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/user/user_remote_packet.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_android.h"
#include "user/companion/user_summoned.h"
#include "user/field/user_rune_stone.h"
#include "user/inventory/user_inventory.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"

namespace lonems::user {

namespace {

namespace cs = game::character::cs;

using game::character::CharacterStat;

using game::inventory::InventoryType;

}  // namespace

game::combat::MobHitInput UserCombat::MakeMobHitInput(
    const game::combat::HitRequest& hit,
    const game::combat::CalcDamageSkillSource& skills) const {
  game::combat::MobHitInput input = game::combat::MakeMobHitInput(
      user_.character_id(), user_.character_data(), user_.stat().basic_stat(),
      user_.stat().secondary_stat(), user_.stat().passive_skill_data(),
      user_.buffs().temporary_stats(), skills,
      &client_calc_damage_values_.applied(), GetStarForceClass(), hit);
  if (user_.field() == nullptr || input.mob_template == nullptr) {
    return input;
  }
  const game::field::MobPool& pool = user_.field()->mob_pool();
  const game::mob::Mob* mob = hit.mob_id == 0 ? nullptr : pool.Find(hit.mob_id);
  if (mob != nullptr && mob->template_id() == hit.template_id) {
    input.mob_template = &mob->mob_template();
    input.mob = mob->dead() ? game::combat::MakeMobHitMob(
                                  *input.mob_template, mob->has_forced_stat())
                            : game::combat::MakeMobHitMob(*mob);
  } else if (const wz::MobTemplate* resolved =
                 pool.HitTemplateOf(nullptr, hit.template_id);
             resolved != nullptr && resolved != input.mob_template) {
    input.mob_template = resolved;
    input.mob = game::combat::MakeMobHitMob(*resolved, true);
  }
  return input;
}

game::combat::HitReplay UserCombat::ReplayMobHit(
    const game::combat::HitRequest& hit,
    const std::chrono::steady_clock::time_point now) {
  const game::combat::CharacterDataSkillSource skills(user_.character_data());
  game::combat::MobHitInput input = MakeMobHitInput(hit, skills);
  using game::stat::CharacterTemporaryStat;
  const CharacterStat& stat = user_.character_data().character_stat();
  input.set_damaged = game::combat::SetDamagedUser{
      .job = stat.job,
      .hp = stat.hp,
      .max_hp = stat.max_hp,
      .mp = stat.mp,
      .money = stat.money,
      .psd_dam_absorb_shield_r =
          user_.stat().mutable_passive_skill_data().dam_absorb_shield_r,
      .x = user_.position().x,
      .y = user_.position().y,
      .field_limit = user_.field() == nullptr
                         ? 0
                         : static_cast<uint32_t>(
                               user_.field()->field_template().field_limit()),
      .field_type = user_.field() == nullptr
                        ? 0
                        : user_.field()->field_template().field_type(),
      .psd_ter_r = user_.stat().mutable_passive_skill_data().ter_r,
      .psd_imd_r = user_.stat().mutable_passive_skill_data().imd_r,
      .multilateral_resistance = game::stat::GetMultilateralBuff(
          user_.character_data(), game::stat::MultilateralBuff::kResistance),
      .inc_ter_r = user_.stat().mutable_secondary_stat().inc_ter_r(),
      .defense_att = user_.buffs().mutable_temporary_stats().defense_att(),
      .shield_slot_item =
          user_.character_data()
              .inventory(game::inventory::InventoryType::kEquip)
              .Find(static_cast<int16_t>(-static_cast<int16_t>(
                  std::to_underlying(game::item::BodyPart::kShield)))) !=
          nullptr,
      .riding_vehicle = game::stat::IsVehicle(
          user_.buffs().mutable_temporary_stats().GetValue(
              CharacterTemporaryStat::kRideVehicle)),
      .weapon_type = static_cast<int32_t>(
          std::to_underlying(game::skill::GetWornWeaponType(
              user_.character_data(), game::item::BodyPart::kWeapon))),
      .sub_weapon_type = static_cast<int32_t>(
          std::to_underlying(game::skill::GetWornWeaponType(
              user_.character_data(), game::item::BodyPart::kShield))),
      .temporary = &user_.buffs().mutable_temporary_stats(),
      .skills = &skills,
      .defense = &user_.stat().mutable_defense_options(),
      .equip_upgrade =
          &user_.stat().mutable_additional_item_effect().equip_upgrade,
      .skill_values = &user_.skills().mutable_skill_values(),
      .steady_ms = util::NowSteadyMillis(),
      .blossom_barrier_x = user_.field() == nullptr
                               ? 0
                               : user_.field()->GetDamageReduceAreaX(user_)};
  input.set_damaged_mob = game::combat::SetDamagedMob{
      .mob_template = input.mob_template,
      .template_id = hit.template_id,
      .blind = 0,
      .boss = input.mob_template != nullptr &&
              game::mob::IsBossTemplate(*input.mob_template)};
  game::mob::DamageShareCounts share;
  if (const game::mob::Mob* mob =
          user_.field() == nullptr ? nullptr
                                   : user_.field()->mob_pool().Find(hit.mob_id);
      input.mob_template != nullptr && mob != nullptr && !mob->dead() &&
      mob->template_id() == hit.template_id) {
    input.set_damaged_mob.boss = mob->IsBossMob();
    input.set_damaged_mob.has_position = true;
    input.set_damaged_mob.x = mob->x();
    input.set_damaged_mob.y = mob->y();
    if (const game::mob::MobTemporaryStatEntry* blind =
            mob->GetTemporaryStat(game::mob::MobStatFlag::kBlind)) {
      input.set_damaged_mob.blind = blind->value;
    }
    share = game::mob::GetDamageShareCounts(*mob, user_.character_id(),
                                            hit.attack_index);
    input.set_damaged_mob.damage_share_count = share.count;
  }
  input.fix_dam_r = game::combat::FixDamRHit{
      .field_type = input.set_damaged.field_type,
      .template_id = hit.template_id,
      .smokescreen_y =
          user_.field() == nullptr ? 0 : user_.field()->GetSmokescreenY(user_),
      .zero_double = input.set_damaged.field_type ==
                         game::constants::kZeroFixDamRFieldType &&
                     input.mob_template != nullptr &&
                     input.mob_template->user_controll() != 0 &&
                     game::job::IsZeroJob(stat.job),
      .damage_share_count = share.count};
  input.fix_dam_r_previous_share_count = share.previous_count;
  game::combat::HitReplay replay = mutable_mob_hit_replay().Resolve(input, now);
  if (replay.verdict == game::combat::HitReplayVerdict::kMismatched) {
    NotifyDamageMismatch(std::format("hit by mob {}", hit.template_id),
                         hit.damage, replay.missed ? 0 : replay.expected, 0,
                         now);
  }
  if (!replay.loss) {
    const game::combat::MobHitAttack attack =
        input.mob_template == nullptr
            ? game::combat::MobHitAttack{}
            : game::combat::MakeMobHitAttack(*input.mob_template,
                                             hit.attack_index);
    if (game::combat::IsFixDamRAttack(attack)) {
      game::combat::MobHitLoss& loss = replay.loss.emplace();
      loss.hp = std::max(hit.damage, 0);
    } else {
      replay.loss = game::combat::GetUnreplayedMobHitLoss(
          input.set_damaged, input.set_damaged_mob, hit.damage, attack.mp_burn);
      replay.deadly =
          attack.has_attack_info && attack.deadly_attack && hit.damage > 0;
    }
  }
  if (replay.loss->support != game::combat::MobHitLossSupport::kExact) {
    util::LogDebug(
        "[Damage] {} ({}) hit by mob {}: guard share not computed "
        "({}), HP may drop more than the client counts",
        input.character_name, user_.character_id(), hit.template_id,
        game::combat::MobHitLossSupportName(replay.loss->support));
  }
  return replay;
}

game::combat::HitReplay UserCombat::ReplaySummonedHit(
    const game::combat::HitRequest& hit,
    const std::chrono::steady_clock::time_point now) {
  const game::combat::CharacterDataSkillSource skills(user_.character_data());
  const game::combat::MobHitInput input = MakeMobHitInput(hit, skills);
  game::combat::HitReplay replay =
      mutable_mob_hit_replay().ReplaySummonedHit(input);
  if (replay.verdict == game::combat::HitReplayVerdict::kMismatched) {
    NotifyDamageMismatch(std::format("summon hit by mob {}", hit.template_id),
                         hit.damage, replay.expected, 0, now);
  }
  return replay;
}

void UserCombat::OnMobHit(const game::combat::MobHitLoss& loss,
                          const uint32_t mob_id) {
  if (user_.dead()) {
    return;
  }
  const int32_t mp = loss.mp + loss.mp_burned;
  if (mp > 0) {
    user_.stat().IncMp(-mp);
  }
  if (loss.meso_cost > 0) {
    std::ignore = user_.inventory().IncMoney(
        -std::min(loss.meso_cost,
                  user_.character_data().character_stat().money),
        false);
  }
  const int32_t damage_before_guard = static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{loss.hp} + loss.mp + loss.reduced, 0,
                          std::numeric_limits<int32_t>::max()));
  OnHit(loss.hp, loss.power_transfer, loss.viper_revenge, damage_before_guard,
        mob_id);
}

namespace {

// KMST FIELDOPT_NOEXPDECREASE, a Map.wz fieldLimit bit the client never reads
constexpr uint32_t kFieldOptNoExpDecrease = 0x80000;

void ResetDeadUserFireBomb(User& user) {
  const game::stat::TemporaryStatEntry* fire_bomb =
      user.buffs().temporary_stats().Get(
          game::stat::CharacterTemporaryStat::kFireBomb);
  if (fire_bomb != nullptr &&
      game::mob::IsMobSkillReason(fire_bomb->reason,
                                  game::mob::MobSkillId::kFireBomb)) {
    const int32_t reason = fire_bomb->reason;
    user.buffs().ResetTemporaryStat(reason);
  }
}

}  // namespace

void UserCombat::OnHit(const int32_t damage, const int32_t power_transfer,
                       const bool viper_revenge,
                       const int32_t damage_before_guard,
                       const uint32_t mob_id) {
  if ((damage <= 0 && damage_before_guard <= 0 && power_transfer <= 0 &&
       !viper_revenge) ||
      user_.dead()) {
    return;
  }
  game::skill::SkillEventData hit;
  hit.hit = {.damage = std::max(damage, 0),
             .damage_before_guard = std::max({damage, damage_before_guard, 0}),
             .lethal = damage >= user_.character_data().character_stat().hp,
             .prevented = false,
             .power_transfer = std::max(power_transfer, 0),
             .viper_revenge = viper_revenge,
             .mob_id = mob_id};
  game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kHit, hit);
  const int32_t taken = std::min(damage, hit.hit.damage);
  if (hit.hit.prevented || taken <= 0) {
    return;
  }
  user_.stat().IncHp(-taken);
}

void UserCombat::Die(const DeathHpSend hp_send) {
  if (user_.field() != nullptr) {
    user_.field()->StopFollowing(user_);
  }
  user_.skills().mutable_keydown_hold().reset();
  death_protection_ = {};
  pending_onekill_.reset();
  user_.buffs().mutable_lapidification().reset();
  ResetDeadUserFireBomb(user_);
  const CharacterStat& stat = user_.character_data().character_stat();
  const bool keeps_exp =
      user_.field() != nullptr &&
      (static_cast<uint32_t>(user_.field()->field_template().field_limit()) &
       kFieldOptNoExpDecrease) != 0;
  int64_t exp_loss =
      keeps_exp
          ? 0
          : std::min(stat.exp, game::character::GetDeathExpLoss(stat.level));
  if (user_.donor().Has(game::donor::Perk::kDeathExp)) {
    exp_loss -= exp_loss * 7 / util::kPercent;
  }
  if (exp_loss > 0 && SpendSafetyCharm(util::NowUnixMillis())) {
    exp_loss = 0;
  }
  if (exp_loss > 0) {
    std::ignore = user_.stat().IncExp(-exp_loss, false);
  }
  user_.summoned().RemoveAllSummoned(
      game::summoned::SummonedLeaveType::kUserDead);
  ClearGrenades();
  user_.rune_stone().CancelRuneStoneUse();
  if (user_.field() != nullptr) {
    user_.field()->field_attack_obj_pool().RemoveOwned(
        user_.character_id(), user_.field()->user_pool());
    user_.field()->affected_area_pool().RemoveOwned(user_.character_id(),
                                                    user_.field()->user_pool());
  }
  const int64_t death_field_id = user_.field() != nullptr
                                     ? int64_t{user_.field()->field_id()}
                                     : int64_t{stat.pos_map};
  util::LogInfo("[User] {} died in field {} and lost {} EXP",
                user_.character_id(), death_field_id, exp_loss);
  user_.android().PlayAndroidAction(game::constants::AndroidActionSet::kDead);
  OnDied();
  if (hp_send == DeathHpSend::kAfterDeathCounted) {
    user_.stat().SendStatChanged(cs::kHp);
  }
  if (user_.field() != nullptr) {
    user_.field()->ReleaseMultiRide(user_);
  }
  game::job::RunJobEvent(user_, game::job::JobEvent::kDeath, {});
  game::skill::SkillEventData death;
  game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kDeath, death);
}

void UserCombat::ReturnIfRevivedWithoutLives() {
  if (user_.dead() || user_.field() == nullptr ||
      user_.field()->instance() == nullptr ||
      !user_.field()->instance()->IsOutOfLivesIn(user_.character_id(),
                                                 user_.field()->field_id())) {
    return;
  }
  util::LogInfo(
      "[User] {} revived in lives field {} with no lives left, sent back",
      user_.character_id(), user_.field()->field_id());
  user_.field()->QueueDeathReturn(user_);
}

int32_t UserCombat::OnCounterHit(const int32_t counter) {
  const game::combat::CharacterDataSkillSource skills(user_.character_data());
  const int32_t damage = game::combat::ReduceCounterByBlessOfDarkness(
      counter, user_.buffs().mutable_temporary_stats(), skills);
  // CUserLocal::ShowCounterDamage 0x1510F10 runs only for a non-admin account
  if (damage <= 0 || user_.mutable_account().IsAdminAccount() || user_.dead()) {
    return 0;
  }
  OnHit(damage);
  return damage;
}

void UserCombat::OnDied() {
  if (user_.field() != nullptr) {
    user_.field()->OnUserDied(user_);
  }
  if (user_.mutable_the_seed().has_value()) {
    game::field::OnTheSeedUserDied(user_, std::chrono::steady_clock::now());
  }
}

// CWvsContext::OnRevive 0x16CDC10 clears the client's buffs on the SetField
void UserCombat::Revive() {
  const game::stat::ClearSecondaryStatMode mode =
      death_protection_.buff_protector_item_id != 0
          ? game::stat::ClearSecondaryStatMode::kBuffProtectorRevive
          : game::stat::ClearSecondaryStatMode::kRevive;
  std::ignore = user_.buffs().mutable_temporary_stats().ClearSecondaryStat(
      mode, user_.field() != nullptr
                ? user_.field()->field_template().field_type()
                : 0);
  user_.buffs().ForgetEndedMobSkillVictimStates();
  // The client cleared them itself, so no LP 46 takes this change log
  std::ignore = user_.buffs().mutable_temporary_stats().TakeChanges();
  user_.stat().RecalcStats(game::stat::StatLayer::kBasic);
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const int32_t rate = death_protection_.recovery_rate;
  if (rate > 0) {
    stat.hp = util::ClampToInt32(
        std::max<int64_t>(int64_t{user_.stat().mutable_basic_stat().mhp} *
                              rate / kReviveFullHpPercent,
                          1));
  } else {
    stat.hp = std::clamp(game::constants::kDeathReturnHp, 1,
                         std::max(user_.stat().mutable_basic_stat().mhp, 1));
  }
  std::ignore = user_.stat().ClampHpMpToMax();
  user_.MarkDirty();
  user_.skills().mutable_keydown_hold().reset();
  repeat_skill_.reset();
  death_protection_ = {};
  if (rate > 0) {
    const int64_t mp = int64_t{user_.stat().mutable_basic_stat().mmp} * rate /
                       kReviveFullHpPercent;
    user_.stat().IncMp(util::ClampToInt32(std::max<int64_t>(mp - stat.mp, 0)));
  }
}

bool UserCombat::SpendSafetyCharm(const int64_t now) {
  const std::optional<game::revive::HeldItem> charm =
      game::revive::FindSafetyCharm(user_.character_data(), now);
  if (!charm) {
    return false;
  }
  const std::expected<game::inventory::InventoryChange,
                      game::inventory::InventoryError>
      change =
          game::inventory::PlanUse(user_.character_data(), InventoryType::kCash,
                                   charm->position, charm->item_id, 1, now);
  if (!change) {
    util::LogWarn("[User] {} Safety Charm {} at {} not spent",
                  user_.character_id(), charm->item_id, charm->position);
    return false;
  }
  user_.inventory().ApplyInventoryChange(*change, false);
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(charm->item_id);
  death_protection_.recovery_rate =
      item != nullptr ? std::max(item->recovery_rate(), 0) : 0;
  const int64_t days =
      charm->date_expire != 0
          ? (charm->date_expire - now + util::kMillisPerDay - 1) /
                util::kMillisPerDay
          : 0;
  user_.socket().SendPacket(
      net::packets::user::UserEffectLocalProtectOnDieItemUse(
          {.show_counts = charm->item_id == game::revive::kSafetyCharmItemId,
           .times_left = util::ClampToUint8(charm->count - 1),
           .days_left = util::ClampToUint8(util::ClampToInt32(days)),
           .item_id = charm->item_id}));
  util::LogInfo("[User] {} spent Safety Charm {} ({} left), no EXP lost",
                user_.character_id(), charm->item_id, charm->count - 1);
  return true;
}

bool UserCombat::IsUpgradeTombAllowedHere() const {
  if (user_.field() == nullptr ||
      !game::revive::IsUpgradeTombUsableField(
          user_.field()->field_template().field_type(),
          user_.field()->field_id())) {
    return false;
  }
  const game::field::FieldInstance* instance = user_.field()->instance();
  const game::revive::UpgradeTombDeathCount death_count{
      .death_count_info_open =
          death_count_ui_.kind == DeathCountUiKind::kDeathCountInfo,
      .remain_life_open = death_count_ui_.kind == DeathCountUiKind::kRemainLife,
      .remain_life_deaths = death_count_ui_.value,
      .out_of_lives = instance != nullptr &&
                      instance->IsOutOfLivesIn(user_.character_id(),
                                               user_.field()->field_id())};
  if (const std::optional<std::string_view> refused =
          game::revive::FindDeathCountUpgradeTombRefusal(
              death_count, user_.field()->field_template().field_type())) {
    util::LogInfo("[User] {} Wheel of Destiny refused in field {}: {}",
                  user_.character_id(), user_.field()->field_id(), *refused);
    return false;
  }
  return true;
}

bool UserCombat::UseUpgradeTomb() {
  if (!user_.dead() || !IsUpgradeTombAllowedHere()) {
    return false;
  }
  const int64_t now = util::NowUnixMillis();
  const std::optional<game::revive::HeldItem> tomb =
      game::revive::FindUpgradeTomb(user_.character_data(), now);
  if (!tomb) {
    return false;
  }
  if (tomb->item_id == game::revive::kPremiumUpgradeTombItemId) {
    user_.socket().SendPacket(
        net::packets::user::UserEffectLocalPremiumUpgradeTombItemUse(
            tomb->date_expire));
  } else {
    const std::expected<game::inventory::InventoryChange,
                        game::inventory::InventoryError>
        change = game::inventory::PlanUse(user_.character_data(),
                                          InventoryType::kCash, tomb->position,
                                          tomb->item_id, 1, now);
    if (!change) {
      return false;
    }
    user_.inventory().ApplyInventoryChange(*change, false);
    user_.socket().SendPacket(
        net::packets::user::UserEffectLocalUpgradeTombItemUse(
            util::ClampToUint8(tomb->count - 1)));
  }
  util::LogInfo("[User] {} revives in field {} with {}", user_.character_id(),
                user_.field()->field_id(), tomb->item_id);
  return true;
}

void UserCombat::OnProtectBuffOnDieItemRequest() {
  if (!user_.dead() || death_protection_.buff_protector_item_id != 0) {
    util::LogWarn("[User] {} buff protector refused: {}", user_.character_id(),
                  user_.dead() ? "already used" : "alive");
    return;
  }
  if (std::ranges::none_of(user_.buffs().mutable_temporary_stats().entries(),
                           [](const game::stat::TemporaryStatEntry& entry) {
                             return game::stat::IsBeneficialSecondaryStat(
                                 entry.reason);
                           })) {
    util::LogInfo("[User] {} buff protector refused: no buff to keep",
                  user_.character_id());
    return;
  }
  const int64_t now = util::NowUnixMillis();
  const std::optional<game::revive::HeldItem> protector =
      game::revive::FindBuffProtector(user_.character_data(), now);
  if (!protector) {
    util::LogWarn("[User] {} buff protector refused: none held",
                  user_.character_id());
    return;
  }
  const std::expected<game::inventory::InventoryChange,
                      game::inventory::InventoryError>
      change = game::inventory::PlanUse(
          user_.character_data(), InventoryType::kCash, protector->position,
          protector->item_id, 1, now);
  if (!change) {
    return;
  }
  user_.inventory().ApplyInventoryChange(*change, false);
  death_protection_.buff_protector_item_id = protector->item_id;
  user_.socket().SendPacket(
      net::packets::user::SetBuffProtector(protector->item_id));
  util::LogInfo("[User] {} spent buff protector {}", user_.character_id(),
                protector->item_id);
}

void UserCombat::OnUpgradeTombEffectRequest(const int32_t item_id,
                                            [[maybe_unused]] const int32_t x,
                                            [[maybe_unused]] const int32_t y) {
  if (!user_.dead() || user_.field() == nullptr ||
      death_protection_.upgrade_tomb_shown ||
      item_id != game::revive::kUpgradeTombItemId ||
      !IsUpgradeTombAllowedHere() ||
      !game::revive::FindUpgradeTomb(user_.character_data(),
                                     util::NowUnixMillis())) {
    util::LogInfo("[User] {} tomb effect of item {} not relayed",
                  user_.character_id(), item_id);
    return;
  }
  death_protection_.upgrade_tomb_shown = true;
  user_.field()->user_pool().Broadcast(
      net::packets::user_remote::UserShowUpgradeTombEffect(
          user_.character_id(), item_id, user_.mutable_position().x,
          user_.mutable_position().y),
      &user_);
}

void UserCombat::ReviveInPlace(const int32_t skill_id, const int32_t level,
                               const int32_t hp_percent) {
  if (!user_.dead()) {
    return;
  }
  user_.stat().IncHp(util::ClampToInt32(
      std::max<int64_t>(int64_t{user_.stat().mutable_basic_stat().mhp} *
                            hp_percent / kReviveFullHpPercent,
                        1)));
  user_.socket().SendPacket(net::packets::user::UserRespawn(
      user_.character_id(), net::packets::user::UserRespawnResult::kRevived));
  if (user_.buffs().temporary_stats().Get(
          game::stat::CharacterTemporaryStat::kCapDebuff) != nullptr) {
    user_.buffs().ResetTemporaryStatByStat(
        game::stat::CharacterTemporaryStat::kCapDebuff);
  }
  util::LogInfo("[User] {} revived in field {} by skill {}",
                user_.character_id(),
                user_.character_data().character_stat().pos_map, skill_id);
  user_.socket().SendPacket(
      net::packets::user::UserEffectLocalSkillAffected(skill_id, level));
  if (user_.field() != nullptr) {
    user_.field()->user_pool().Broadcast(
        net::packets::user::UserEffectRemoteSkillAffected(user_.character_id(),
                                                          skill_id, level),
        &user_);
  }
  ReturnIfRevivedWithoutLives();
}

}  // namespace lonems::user
