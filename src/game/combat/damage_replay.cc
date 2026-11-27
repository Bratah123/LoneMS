#include "game/combat/damage_replay.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/new_character.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/combat.h"
#include "game/constants/skill/combat_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/warrior/dark_knight.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/find.h"
#include "util/fixed_vector.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

namespace {

struct ReplayVariantsRegistration {
  int32_t skill_id;
  ReplayVariantsFunction function;
};

std::vector<ReplayVariantsRegistration>& ReplayVariantsRegistry() {
  static std::vector<ReplayVariantsRegistration> registry;
  return registry;
}

using skill::SkillId;

// The callers pass P/MDamageForPvM bSoulDungeon in field type 96
constexpr int32_t kSoulDungeonFieldType = 96;
// TryDoingMeleeAttack 0x14E54F9: nAttackDistance when it computes none
constexpr int32_t kNoAttackDistance = -1;
// TryDoingJaguarSkill and AttackToTargetMob 0xD58C50 push nAttackDistance 0
constexpr int32_t kJaguarAttackDistance = 0;
// TryDoingBodyAttack 0x151BC05: the nAction both P/MDamageForPvM calls get
constexpr int32_t kBodyAttackAction = 0;
// TryDoingBodyAttack pushes tKeyDown 0 at 0x151C2E1 and 0x151C16D
constexpr int32_t kBodyAttackKeyDown = 0;
// TryDoingAttackManual 0xD5B932 pushes MDamageForPvM nAction 0
constexpr int32_t kSummonedManualAction = 0;
// TryDoingMeleeAttackOnMob 0x152151F pushes nMobCount 1 whatever it hit
constexpr int32_t kBeastTamerHawkMobCount = 1;
// 0x151FDD3 pushes MDamageForPvM tKeyDown 0
constexpr int32_t kBeastTamerHawkMagicKeyDown = 0;
// TryDoingForceAtomAttack_NonTarget 0x151811A pushes nMobCount 1 per mob
constexpr int32_t kNonTargetForceAtomMobCount = 1;
// is_admin_job 0x6A0380: get_job_category 9
constexpr int32_t kAdminJobCategory = 9;
// Job_IsIn61To63 0xD43920: jobs 61 to 63 attack as bInvincible too
constexpr int32_t kInvincibleJobFirst = 61;
constexpr int32_t kInvincibleJobLast = 63;
// CAvatar::NotifyAvatarModified 0x576FE0 reads this one with no weapon worn
constexpr int32_t kDefaultAvatarWeapon = 1392000;
// An equip's category is its id / 10000
constexpr int32_t kEquipCategoryDivisor = 10'000;

// CSkillInfo::IsPropDeathSkill 0xC691A0: hit 1 on a normal mob is its max HP
constexpr std::array kInstantKillSkills = {
    SkillId::kKaiser4DragonBarrage,
    SkillId::kKaiser4DragonBarrageTransfiguration,
    SkillId::kZero4AdvancedEarthBreak,
    SkillId::kZero4AdvancedStormBreak,
    SkillId::kMercedes3AerialBarrage,
    SkillId::kCrossbowMasterSnipe,
    SkillId::kCaptainBrainScrambler,
};

// The melee (0x14E5960), body (0x151C2E0) and box (0x154A27C) senders pass it
bool PassesReincarnation(const AttackRequest& request) {
  return request.type == AttackType::kMelee ||
         request.type == AttackType::kBody || request.box_attack;
}

// TryDoingMeleeAttack 0x14E5874: is_admin_job or Job_IsIn61To63 -> bInvincible
bool IsInvincibleAttacker(const int32_t job) {
  return job::GetJobCategory(job) == kAdminJobCategory ||
         (job >= kInvincibleJobFirst && job <= kInvincibleJobLast);
}

bool HasLearned(const CalcDamageSkillSource& skills, const SkillId id) {
  return skills.GetSkill(skill::SkillIdValue(id)).learned();
}

// Job 322, one target, 3220016 learned: 0x14F6FB2 sets bAlone only then
bool MayAttackAlone(const AttackRequest& request,
                    const CalcDamageSkillSource& skills, const int32_t job) {
  return job == job::JobId(job::Job::kCrossbowMaster) &&
         request.target_count == 1 &&
         HasLearned(skills, SkillId::kCrossbowMasterLastManStanding);
}

// DecodeTemporary 0xD2A37D: SeperateSoulC extra 0 / 1 land in +908 / +912
constexpr size_t kSeperateSoulCReduceRExtra = 0;
constexpr size_t kSeperateSoulCReduceExtra = 1;

// CalcDamage_ApplyShimadaHeart 0xD2ADA0: no shield, reincarnation or MDD term
constexpr bool kTotalPddShield = false;
constexpr int32_t kTotalPddReincarnation = 0;
constexpr int32_t kTotalPddMddToPdd = 0;

// PDamageForPvM reads total_pdd only in its Hayato block (0xD328FB)
bool ReadsTotalPdd(const int32_t job) {
  return job::IsJobBranch(job, job::Job::kHayato) ||
         job == job::JobId(job::Job::kHayatoJr);
}

// CalcDamage_ApplyShimadaHeart 0xD2ADA0: GetPDD of SetFromPSD, SetFromAPSD only
int32_t GetTotalPdd(const character::CharacterData& character,
                    const stat::BasicStat& basic,
                    const stat::SecondaryStat& secondary,
                    const stat::PassiveSkillData& psd,
                    const stat::TemporaryStats& temporary,
                    const int32_t skill_id) {
  PsdDamageParam param;
  param.SetFromPsd(psd);
  param.SetFromApsd(psd, skill_id);
  return secondary.GetPdd(stat::CalcBasePdd(basic), character, temporary,
                          param.pdd_r, param.pdd_x, kTotalPddShield,
                          kTotalPddReincarnation, kTotalPddMddToPdd);
}

// CUserLocal::SetTrueDamaged 0x150E1A0: no MvP, no +0x104 draw, HP only
void ReplayFixDamRHit(const MobHitInput& input, const MobHitAttack& attack,
                      const uint32_t random0, HitReplay& replay) {
  const HitRequest& hit = *input.hit;
  replay.add_evasion_rolled = false;
  MobHitLoss& loss = replay.loss.emplace();
  loss.hp = std::max(hit.damage, 0);
  if (attack.attack_success_prop > 0 &&
      random0 % 100U > static_cast<uint32_t>(attack.attack_success_prop)) {
    replay.missed = true;
    replay.verdict = hit.damage == 0 ? HitReplayVerdict::kMatched
                                     : HitReplayVerdict::kMismatched;
    return;
  }
  int32_t lowest = 0;
  int32_t highest = 0;
  bool first = true;
  bool matched = false;
  const int32_t share = input.fix_dam_r.damage_share_count;
  const int32_t previous_share = input.fix_dam_r_previous_share_count;
  for (const bool lagged : {false, true}) {
    if (lagged && (previous_share <= 0 || previous_share == share)) {
      continue;
    }
    for (const bool smoke : {false, true}) {
      if (smoke && input.fix_dam_r.smokescreen_y <= 0) {
        continue;
      }
      FixDamRHit variant = input.fix_dam_r;
      variant.smokescreen_y = smoke ? input.fix_dam_r.smokescreen_y : 0;
      variant.damage_share_count = lagged ? previous_share : share;
      const int32_t damage =
          GetFixDamRHitDamage(input.user, input.mob, attack, variant);
      lowest = first ? damage : std::min(lowest, damage);
      highest = first ? damage : std::max(highest, damage);
      first = false;
      matched = matched || damage == hit.damage;
    }
  }
  replay.expected = highest;
  if (matched) {
    replay.verdict = HitReplayVerdict::kMatched;
    replay.expected = hit.damage;
  } else if (hit.damage < lowest) {
    replay.verdict = HitReplayVerdict::kReduced;
  } else {
    replay.verdict = HitReplayVerdict::kMismatched;
    util::LogWarn(
        "[Damage] {} ({}) fixDamR hit by mob {} ({}) attack {}: client {}, "
        "server {} (type {}, fixDamR {}, fixDamage {}, max HP {}, shared by "
        "{} or {})",
        input.character_name, input.character_id, hit.template_id, hit.mob_id,
        hit.attack_index, hit.damage, highest, attack.fix_dam_r_type,
        attack.fix_dam_r, attack.fix_damage, input.user.max_hp, share,
        previous_share);
  }
}

// CUser +0x7C0: AvatarLook::LoadFromEquips 0x6BEEE0 gives a beta look Lapis
int32_t GetFormWeaponItemId(const character::CharacterData& character,
                            const bool zero_sub) {
  const int32_t weapon =
      character.GetNormalEquipItemId(item::BodyPart::kWeapon);
  if (!job::IsZeroJob(character.character_stat().job) ||
      character.zero_info().is_beta == zero_sub) {
    return weapon;
  }
  const int32_t sub_weapon =
      character.GetNormalEquipItemId(item::BodyPart::kShield);
  const bool lazuli =
      item::IsZeroWeaponItem(weapon) && !item::IsZeroSubWeaponItem(weapon);
  return lazuli || item::IsZeroSubWeaponItem(sub_weapon) ? sub_weapon : weapon;
}

int32_t GetAttackWeaponItemId(const character::CharacterData& character,
                              const AttackRequest& request) {
  return GetFormWeaponItemId(character, request.zero_tag != 0);
}

// IsEquipedDualDagger reads aEquipped[11] dagger and aEquipped[10] katara
bool IsEquippedDualDagger(const int32_t weapon_id, const int32_t shield_id) {
  return character::WeaponTypeOf(weapon_id) ==
             std::to_underlying(item::WeaponType::kDagger) &&
         character::WeaponTypeOf(shield_id) ==
             std::to_underlying(item::WeaponType::kSubDagger);
}

// The bShieldEquiped flag the PvM callers pass SecondaryStat::GetPAD 0xD0C610
bool IsShieldEquipped(const int32_t shield_id) {
  return shield_id / 10000 == std::to_underlying(item::EquipCategory::kShield);
}

// PDamageForPvM's SecondaryStat::GetPAD 0xD0C610: BlessingArmorIncPAD, Ignite
int32_t GetIncPad(const stat::TemporaryStats& temporary) {
  int32_t inc = 0;
  if (temporary.GetValue(stat::CharacterTemporaryStat::kBlessingArmor) > 0) {
    inc +=
        temporary.GetValue(stat::CharacterTemporaryStat::kBlessingArmorIncPAD);
  }
  const int32_t ignite =
      temporary.GetValue(stat::CharacterTemporaryStat::kIncPAD);
  return ignite > 0 ? inc + ignite : inc;
}

int32_t BulletPad(const character::CharacterData& character,
                  const AttackRequest& request) {
  const int32_t bullet_id = GetBulletItemId(character, request);
  if (bullet_id == 0) {
    return 0;
  }
  const wz::ItemTemplate* bullet = wz::ItemInfo::Get().GetItem(bullet_id);
  return bullet == nullptr ? 0 : bullet->inc_pad();
}

// The item totals a sender passes PDamageForPvM args 22 to 26
void SetItemOptionTotals(CalcDamageUser& user,
                         const stat::AttackItemOption& option) {
  user.critical_prob = option.critical_prob;
  user.critical_damage = option.critical_damage;
  user.total_dam_r = option.total_dam_r;
  user.boss_dam_r = option.boss_dam_r;
  user.item_ignore_target_def = option.ignore_target_def();
}

// Senders calling ApplySocketOption: not the box, Zero sub, Eka or CP 575
bool AddsSocketItemOptions(const AttackRequest& request) {
  return !request.box_attack && request.zero_tag == 0 &&
         !request.non_target_force_atom &&
         !IsBeastTamerHawkAttackSkill(request.skill_id);
}

// The attack as the sender passes it for one packet target
CalcDamageAttack TargetAttack(const AttackReplayInput& input,
                              const size_t index) {
  CalcDamageAttack attack = input.attack;
  attack.attack_distance =
      GetAttackDistance(input, index).value_or(kNoAttackDistance);
  // TryDoingBodyAttack 0x151C2AD and TryDoingBox2DAttack 0x154A247 push 0
  attack.alone =
      !input.magic && input.request->type != AttackType::kBody &&
      !input.request->box_attack && index < input.request->targets.size() &&
      input.request->targets[index].alone != 0 && input.skills != nullptr &&
      MayAttackAlone(*input.request, *input.skills, input.user.job);
  return attack;
}

// The summon senders pass each target a local bNextAttackCritical of 0
bool TakesLocalNextAttackCritical(const AttackReplayInput& input) {
  // CUserZeroSub 0x1583883 zeroes its own, which only 3110007's indie sets
  return input.site == CalcDamageCallSite::kJaguar ||
         input.site == CalcDamageCallSite::kSummonedManual ||
         input.request->zero_tag != 0;
}

bool IsBeastTamerHawkCallSite(const CalcDamageCallSite site) {
  return site == CalcDamageCallSite::kBeastTamerHawk ||
         site == CalcDamageCallSite::kBeastTamerHawkMagic;
}

bool IsSoulCallSite(const CalcDamageCallSite site) {
  return site == CalcDamageCallSite::kSoulBomb ||
         site == CalcDamageCallSite::kSoulShear;
}

void RunPvM(const AttackReplayInput& input, const CalcDamageAttack& attack,
            const CalcDamageRandoms& randoms, const ReplayTarget& target,
            CalcDamageLines& out) {
  out = {};
  CalcDamageMob mob;
  MDamageInput extra;
  MakeReplayTargetInputs(target, input.magic_input, input.basic, mob, extra);
  if (input.previous_mob_statuses && target.previous_stat_index &&
      input.request->targets[target.index].calc_damage_stat_index ==
          *target.previous_stat_index) {
    const int32_t set_item_damage_r = mob.set_item_damage_r;
    mob = target.previous_mob;
    mob.set_item_damage_r = set_item_damage_r;
    extra.mob.freeze_count = target.previous_freeze_count;
    extra.mob.ember = target.previous_ember;
  }
  // The shoot M call, TryDoingMeleeAttackOnMob and soul senders push bBoss 0
  if (input.site == CalcDamageCallSite::kShootMagic ||
      IsBeastTamerHawkCallSite(input.site) || IsSoulCallSite(input.site)) {
    mob.boss = false;
  }
  CalcDamageAttack sent = attack;
  if (const int32_t count = GetTargetAttackCount(input, target.mob.boss);
      count != attack.attack_count) {
    sent.attack_count = count;
    sent.lines = GetAttackCountLines(input.count, count);
  }
  DamageBranchState local_state;
  if (sent.branch_state == nullptr) {
    sent.branch_state = &local_state;
  }
  sent.branch_state->cached_skill_id = input.skill.skill_id;
  sent.branch_state->cached_skill_entry = input.skill_entry;
  sent.branch_state->cached_branches = input.damage_branches;
  if (input.magic) {
    MDamageForPvM(randoms, input.user, input.skill, mob, sent, extra, out);
    return;
  }
  PDamageForPvM(randoms, input.user, input.skill, mob, sent, extra, out);
}

// The lines the sender puts in the packet: the formula's, then its post steps
void RunSentLines(const AttackReplayInput& input,
                  const CalcDamageAttack& attack,
                  const CalcDamageRandoms& randoms, const ReplayTarget& target,
                  CalcDamageLines& out) {
  RunPvM(input, attack, randoms, target, out);
  ApplyAttackPostStep(MakeAttackPostStep(input, target), out.damage);
  // 0x15237E2 keeps only the lines of the fragments that cover this mob
  if (input.site == CalcDamageCallSite::kSoulShear &&
      target.index < input.request->targets.size()) {
    const size_t kept = std::min<size_t>(
        input.request->targets[target.index].line_count, out.damage.size());
    std::ranges::fill(std::span(out.damage).subspan(kept), 0);
    std::ranges::fill(std::span(out.critical).subspan(kept), false);
  }
}

// TryDoingMeleeAttack 0x14E5B6C: Combo Tempest's Freeze ends the share
bool IsFrozenByComboTempest(const CalcDamageMob& mob) {
  const CalcDamageMobStatus* freeze = mob.FindStatus(mob::MobStatFlag::kFreeze);
  return freeze != nullptr && freeze->value != 0 &&
         freeze->reason == skill::SkillIdValue(SkillId::kAran4ComboTempest);
}

// Writes a variant's inputs over a copy of the base input
void ApplyVariant(AttackReplayInput& scratch, const AttackReplayInput& base,
                  const ReplayVariant& variant) {
  scratch.user = variant.user != nullptr ? *variant.user : base.user;
  scratch.magic_input.guided_bullet_before = variant.guided_bullet_before;
  scratch.user.reincarnation = variant.reincarnation;
  scratch.user.total_mad = variant.total_mad;
  if (variant.total_pad) {
    scratch.user.total_pad = *variant.total_pad;
  }
  scratch.previous_mob_statuses = variant.previous_mob_statuses;
  scratch.attack.dragon_fury = variant.dragon_fury;
  scratch.attack.clone_skill_id = variant.clone_skill_id;
  scratch.attack.ar01_pad = variant.ar01_pad;
}

void SetKeptVariant(AttackReplay& replay, const AttackReplayInput& input,
                    const size_t kept) {
  replay.variant = kept;
  if (kept == 0 || kept > input.variant_count) {
    replay.variant_kind = ReplayVariantKind::kBase;
    replay.variant_tag = 0;
    return;
  }
  replay.variant_kind = input.variants[kept - 1].kind;
  replay.variant_tag = input.variants[kept - 1].tag;
}

void FillBlocks(Rand32 rand, std::span<CalcDamageRandoms> blocks) {
  CalcDamage stream;
  stream.set_rand(rand);
  for (CalcDamageRandoms& block : blocks) {
    stream.Draw(block);
  }
}

Rand32 AdvanceBlocks(const Rand32 rand, const size_t blocks) {
  CalcDamage stream;
  stream.set_rand(rand);
  stream.Skip(blocks);
  return stream.rand();
}

std::string FormatLines(const AttackRequest& request,
                        const std::span<const int32_t> damage,
                        const std::span<const bool> critical) {
  std::string text;
  for (uint8_t hit = 0; hit < request.hit_count && hit < damage.size(); ++hit) {
    if (hit != 0) {
      text += ' ';
    }
    text += std::to_string(damage[hit]);
    if (!critical.empty() && critical[hit]) {
      text += '*';
    }
  }
  return text;
}

// TryDoingMeleeAttack 0x14E583A gives every line of the target one value
std::array<int32_t, kMaxAttackHits> VoyageSentLines(
    const size_t hits, const int32_t value, const AttackPostStep& step) {
  std::array<int32_t, kMaxAttackHits> lines{};
  std::fill_n(lines.begin(), hits, value);
  ApplyAttackPostStep(step, lines);
  return lines;
}

std::array<int32_t, kMaxAttackHits> VoyageLineBounds(
    const AttackReplayInput& input, const VoyageSkillDamageInput& voyage,
    const ReplayTarget& target) {
  const size_t hits =
      std::min<size_t>(input.request->hit_count, kMaxAttackHits);
  const AttackPostStep step = MakeAttackPostStep(input, target);
  std::array<int32_t, kMaxAttackHits> bounds{};
  for (const int32_t value :
       GetVoyageSkillDamage(voyage, target.mob.boss).value_list()) {
    const std::array<int32_t, kMaxAttackHits> lines =
        VoyageSentLines(hits, value, step);
    for (size_t line = 0; line < hits; ++line) {
      bounds[line] = std::max(bounds[line], lines[line]);
    }
  }
  return bounds;
}

// The voyage lines take no CalcDamage block, so the stream stays where it is
AttackReplay ReplayVoyageSkill(const AttackReplayInput& input,
                               const VoyageSkillDamageInput& voyage,
                               const std::span<const ReplayTarget> targets) {
  AttackReplay replay;
  const AttackRequest& request = *input.request;
  const size_t hits = std::min<size_t>(request.hit_count, kMaxAttackHits);
  if (hits == 0) {
    return replay;
  }
  size_t matched = 0;
  for (const ReplayTarget& target : targets) {
    if (target.index >= request.target_count) {
      continue;
    }
    const AttackTarget& sent = request.targets[target.index];
    const auto sent_lines = std::span(sent.damage).first(hits);
    const AttackPostStep step = MakeAttackPostStep(input, target);
    const VoyageSkillDamage damage =
        GetVoyageSkillDamage(voyage, target.mob.boss);
    const bool found =
        std::ranges::any_of(damage.value_list(), [&](const int32_t value) {
          const std::array<int32_t, kMaxAttackHits> lines =
              VoyageSentLines(hits, value, step);
          return std::ranges::equal(sent_lines, std::span(lines).first(hits));
        });
    if (found) {
      replay.matched[target.index] = true;
      ++matched;
      continue;
    }
    const std::array<int32_t, kMaxAttackHits> bounds =
        VoyageLineBounds(input, voyage, target);
    const auto differs =
        std::ranges::mismatch(sent_lines, std::span(bounds).first(hits));
    const auto line = static_cast<uint8_t>(
        differs.in1 == sent_lines.end() ? 0 : differs.in1 - sent_lines.begin());
    ++replay.mismatched_targets;
    if (!replay.first_mismatch) {
      replay.first_mismatch = DamageMismatch{.mob_id = sent.mob_id,
                                             .template_id = sent.template_id,
                                             .line = line,
                                             .client = sent_lines[line],
                                             .server = bounds[line]};
    }
    util::LogWarn(
        "[Damage] {} ({}) voyage skill {} mob {} ({}) line {}: client {}, "
        "highest {} (vessel PAD {}, power {}, field type {}, level {}, boss "
        "{})",
        input.character_name, input.character_id, request.skill_id,
        sent.template_id, sent.mob_id, line, sent_lines[line], bounds[line],
        voyage.vessel_pad, voyage.power_up, voyage.field_type,
        voyage.character_level, target.mob.boss);
  }
  if (replay.mismatched_targets != 0) {
    replay.verdict = ReplayVerdict::kMismatched;
  } else if (matched != 0) {
    replay.verdict = ReplayVerdict::kMatched;
  }
  return replay;
}

}  // namespace

bool TakeReplayLog(ReplayLogLimit& limit,
                   const std::chrono::steady_clock::time_point now,
                   uint32_t& suppressed) {
  if (limit.last.time_since_epoch().count() != 0 &&
      now - limit.last < constants::kDamageReplayLogInterval) {
    ++limit.suppressed;
    return false;
  }
  limit.last = now;
  suppressed = limit.suppressed;
  limit.suppressed = 0;
  return true;
}

CalcDamageSupport GetLiveInputSupport(const stat::BasicStat& basic) {
  if (basic.item_addition) {
    return CalcDamageSupport::kItemAddition;
  }
  return CalcDamageSupport::kExact;
}

EquippedWeapon GetEquippedWeapon(const character::CharacterData& character) {
  EquippedWeapon equipped;
  const int32_t slot_weapon_id =
      character.GetNormalEquipItemId(item::BodyPart::kWeapon);
  // TryDoingAttack 0xD57CEF: the summon takes the main form's CUser +0x7C0
  equipped.weapon_id = GetFormWeaponItemId(character, false);
  equipped.shield_id = character.GetNormalEquipItemId(item::BodyPart::kShield);
  equipped.weapon_type = character::WeaponTypeOf(equipped.weapon_id);
  equipped.dual_dagger =
      IsEquippedDualDagger(slot_weapon_id, equipped.shield_id);
  equipped.shield_equipped = IsShieldEquipped(equipped.shield_id);
  return equipped;
}

int32_t GetAttackActionType(const character::CharacterData& character) {
  const inventory::InventoryItem* weapon =
      character.inventory(inventory::InventoryType::kEquip)
          .Find(static_cast<int16_t>(
              -std::to_underlying(item::BodyPart::kWeapon)));
  // AvatarLook aEquipped[11] is the weapon's look, never a cash cover
  int32_t weapon_id = kDefaultAvatarWeapon;
  if (weapon != nullptr) {
    const auto* equip = std::get_if<item::ItemSlotEquip>(&weapon->item);
    weapon_id = equip != nullptr ? equip->LookItemId()
                                 : item::Base(weapon->item).item_id;
  }
  int32_t action_item = weapon_id;
  const int32_t sub_weapon_id =
      character.GetNormalEquipItemId(item::BodyPart::kShield);
  const int32_t sub_type = character::WeaponTypeOf(sub_weapon_id);
  // 0x576FE0 skips the secondary items, every one of them 135xxxx
  if (sub_type != 0 &&
      sub_weapon_id / kEquipCategoryDivisor !=
          std::to_underlying(item::EquipCategory::kSecondary) &&
      (sub_type != std::to_underlying(item::WeaponType::kSubDagger) ||
       character::WeaponTypeOf(weapon_id) ==
           std::to_underlying(item::WeaponType::kDagger))) {
    action_item = sub_weapon_id;
  }
  const wz::ItemTemplate* entry = wz::ItemInfo::Get().GetItem(action_item);
  return entry == nullptr ? 0 : entry->attack();
}

AttackCountInput MakeAttackCountInput(
    const character::CharacterData& character, const stat::BasicStat& basic,
    const stat::PassiveSkillData& psd, const stat::TemporaryStats& temporary,
    const CalcDamageSkillSource& skills, const AttackRequest& request,
    const wz::SkillEntry* skill, const int32_t skill_level,
    const int32_t field_type) {
  const character::CharacterStat& stat = character.character_stat();
  AttackCountInput input{
      .type = request.type,
      .skill_id = request.skill_id,
      .skill_level = skill == nullptr ? 0 : skill_level,
      .entry = skill,
      .job = stat.job,
      .level = stat.level,
      .field_type = field_type,
      .weapon_type =
          character::WeaponTypeOf(GetAttackWeaponItemId(character, request)),
      .attack_action_type = GetAttackActionType(character),
      .inc_attack_count = basic.attack_count_inc_by_equip,
      .target_plus = psd.target_plus,
      .area_dot = request.area_dot,
      .box_attack = request.box_attack,
      .zero_sub = request.zero_tag != 0,
      .non_target_force_atom = request.non_target_force_atom,
      .skills = &skills,
      .temporary = &temporary,
  };
  if (const stat::AdditionPsd* addition =
          psd.FindAdditionPsd(request.skill_id)) {
    input.target_plus += addition->target_plus;
  }
  return input;
}

void FillAttackTotals(CalcDamageUser& user,
                      const character::CharacterData& character,
                      const stat::BasicStat& basic,
                      const stat::SecondaryStat& secondary,
                      const stat::TemporaryStats& temporary,
                      const int32_t bullet_id, const bool shield_equipped,
                      const int32_t dragon_fury) {
  user.total_acc = secondary.GetAcc(character, temporary, user.psd.acc_r,
                                    user.psd.acc_x, stat::CalcBasePacc(basic));
  user.total_pad = secondary.GetPad(
      character, temporary, bullet_id, user.psd.pad_x, user.psd.pad_r,
      user.psd.lv2pad, GetIncPad(temporary), shield_equipped);
  user.total_mad =
      secondary.GetMad(character, temporary, user.psd.mad_x, user.psd.mad_r,
                       user.psd.lv2mad, dragon_fury);
}

void FillStatToDamage(CalcDamageUser& user,
                      const character::CharacterData& character,
                      const stat::BasicStat& basic,
                      const stat::SecondaryStat& secondary,
                      const stat::TemporaryStats& temporary) {
  const PsdDamageParam& param = user.psd;
  if (param.acc2dam != 0) {
    user.stat_to_damage_acc = stat::GetTotalAccuracyForStatToDamage(
        secondary, character, temporary, param.acc_r, param.acc_x,
        stat::CalcBasePacc(basic), stat::CalcBaseMacc(basic));
  }
  if (param.pdd2dam != 0) {
    user.basic_pdd = secondary.GetBasicPdd(stat::CalcBasePdd(basic), character,
                                           temporary, param.pdd_r, param.pdd_x);
  }
  if (param.mdd2dam != 0) {
    user.basic_mdd = secondary.GetBasicMdd(stat::CalcBaseMdd(basic), character,
                                           temporary, param.mdd_r, param.mdd_x);
  }
  user.stat_to_damage_known = true;
}

MDamageInput MakeMDamageInput(const character::CharacterData& character,
                              const stat::PassiveSkillData& psd,
                              const int32_t skill_id) {
  MDamageInput magic;
  magic.weapon_item_id =
      character.GetNormalEquipItemId(item::BodyPart::kWeapon);
  magic.stolen_skill = skill::GetStealSkillBySkill(character, skill_id) != 0;
  magic.target_plus = psd.target_plus;
  if (const stat::AdditionPsd* addition = psd.FindAdditionPsd(skill_id)) {
    magic.target_plus += addition->target_plus;
  }
  return magic;
}

CalcDamageUser MakeCalcDamageUser(const character::CharacterData& character,
                                  const stat::BasicStat& basic,
                                  const stat::SecondaryStat& secondary,
                                  const stat::PassiveSkillData& psd,
                                  const stat::TemporaryStats& temporary,
                                  const int32_t skill_id,
                                  const int32_t weapon_type) {
  const character::CharacterStat& character_stat = character.character_stat();
  const stat::AttackItemOption& option = secondary.attack_item_option();
  CalcDamageUser user;
  user.character_level = character_stat.level;
  user.job = character_stat.job;
  user.max_hp = character_stat.max_hp;
  user.max_mp = character_stat.max_mp;
  user.basic_max_hp = basic.mhp;
  user.basic_max_mp = basic.mmp;
  user.level = basic.level;
  user.str = basic.str;
  user.dex = basic.dex;
  user.int_ = basic.int_;
  user.luk = basic.luk;
  user.charisma = basic.charisma;
  user.insight = basic.insight;
  user.pad = secondary.pad();
  user.item_pad_r = secondary.item_pad_r();
  user.mad = secondary.mad();
  user.item_mad_r = secondary.item_mad_r();
  user.acc = secondary.acc();
  user.item_acc_r = secondary.item_acc_r();
  user.inc_max_damage = secondary.inc_max_damage();
  user.inc_critical_damage_min = secondary.inc_critical_dam_min();
  user.inc_critical_damage_max = secondary.inc_critical_dam_max();
  user.temporary_pad = temporary.GetValue(stat::CharacterTemporaryStat::kPAD);
  user.temporary_acc = temporary.GetValue(stat::CharacterTemporaryStat::kACC);
  user.temporary_mad = temporary.GetValue(stat::CharacterTemporaryStat::kMAD);
  SetItemOptionTotals(user, option);
  user.unsupported_temporary_stat = HasUnsupportedTemporaryStat(temporary);
  user.mechanic_vehicle = stat::IsMechanicVehicle(temporary);
  user.temporary_stats = &temporary;
  user.zero_beta = character.zero_info().is_beta;
  user.multilateral_damage_r =
      stat::GetMultilateralBuff(character, stat::MultilateralBuff::kDamage);
  user.psd.SetFromPsd(psd);
  user.psd.SetFromApsd(psd, skill_id);
  user.psd.SetFromWpsd(psd, weapon_type);
  return user;
}

CalcDamageCallSite GetCalcDamageCallSite(const AttackType type,
                                         const bool magic) {
  switch (type) {
    case AttackType::kMelee:
    case AttackType::kBody:
      return magic ? CalcDamageCallSite::kMeleeMagic
                   : CalcDamageCallSite::kMeleePhysical;
    case AttackType::kShoot:
      return magic ? CalcDamageCallSite::kShootMagic
                   : CalcDamageCallSite::kShootPhysical;
    case AttackType::kMagic:
      return CalcDamageCallSite::kMagic;
  }
  return CalcDamageCallSite::kMeleePhysical;
}

CalcDamageAttack MakeCalcDamageAttack(
    const character::CharacterData& character,
    const CalcDamageSkillSource& skills, const stat::TemporaryStats& temporary,
    const AttackRequest& request, [[maybe_unused]] const wz::SkillEntry* skill,
    const CalcDamageCallSite site, const ReplaySession& session) {
  const bool magic = site == CalcDamageCallSite::kMeleeMagic ||
                     site == CalcDamageCallSite::kShootMagic ||
                     site == CalcDamageCallSite::kMagic ||
                     site == CalcDamageCallSite::kNonTargetForceAtom ||
                     site == CalcDamageCallSite::kBeastTamerHawkMagic ||
                     IsSoulCallSite(site);
  const bool literal_site =
      site == CalcDamageCallSite::kShootMagic || IsSoulCallSite(site);
  const int32_t job = character.character_stat().job;
  const int32_t weapon_id = GetAttackWeaponItemId(character, request);
  const int32_t shield_id =
      character.GetNormalEquipItemId(item::BodyPart::kShield);
  const int32_t weapon_type = character::WeaponTypeOf(weapon_id);
  const int32_t attack_type = GetCalcDamageAttackType(request.type);
  const bool dual_dagger = IsEquippedDualDagger(weapon_id, shield_id);
  CalcDamageAttack attack;
  attack.weapon_type = weapon_type;
  attack.action = request.action;
  attack.attack_type = attack_type;
  attack.lines = request.hit_count;
  attack.mob_count = request.target_count;
  attack.soul_dungeon =
      !literal_site && session.field_type == kSoulDungeonFieldType;
  attack.star_force_class = literal_site ? CalcDamageAttack::kMaxStarForceClass
                                         : session.star_force_class;
  attack.shadow_partner =
      temporary.IsSet(stat::CharacterTemporaryStat::kShadowPartner);
  attack.attack_count =
      attack.shadow_partner ? request.hit_count / 2 : request.hit_count;
  attack.key_down = static_cast<int32_t>(request.keydown);
  attack.attack_time = literal_site ? 0 : request.update_time;
  if (request.type == AttackType::kBody) {
    attack.action = kBodyAttackAction;
    attack.key_down = kBodyAttackKeyDown;
  }
  // TryDoingShootAttack 0x14F8005 passes 0 for both
  if (request.type == AttackType::kMelee) {
    attack.add_attack = request.add_attack_proc != 0;
    attack.invincible = IsInvincibleAttacker(job);
  }
  // CUserZeroSub 0x157EC1A / 0x1583B0B: tKeyDown and bAddAttack 0
  if (request.zero_tag != 0) {
    attack.key_down = 0;
    attack.add_attack = false;
  }
  // TryDoingAreaDot 0x15420C0 and 0x154A279 set bInvincible like the melee
  if ((request.area_dot || request.box_attack) && !magic) {
    attack.invincible = IsInvincibleAttacker(job);
  }
  // 0x151811A / 0x1518118: MDamageForPvM nMobCount 1 and tKeyDown 0
  if (site == CalcDamageCallSite::kNonTargetForceAtom) {
    attack.mob_count = kNonTargetForceAtomMobCount;
    attack.key_down = 0;
  }
  if (site == CalcDamageCallSite::kBeastTamerHawkMagic) {
    attack.key_down = kBeastTamerHawkMagicKeyDown;
  }
  if (IsBeastTamerHawkCallSite(site)) {
    attack.mob_count = kBeastTamerHawkMobCount;
    attack.soul_dungeon = false;
    attack.star_force_class = CalcDamageAttack::kMaxStarForceClass;
    attack.add_attack = false;
  }
  attack.ar01_pad = session.ar01_pad;
  if (magic) {
    return attack;
  }
  const bool shield_equipped = IsShieldEquipped(shield_id);
  attack.bullet_pad = BulletPad(character, request);
  attack.shield_mastery_pad =
      GetShieldMasteryPad(skills, job, shield_equipped, shield_id);
  attack.mastery = GetWeaponMasteryForWT(skills, job, weapon_type, attack_type,
                                         request.skill_id, dual_dagger);
  GetCriticalSkillLevel(skills, job, weapon_type, attack_type, request.skill_id,
                        dual_dagger, attack.critical_rate,
                        attack.critical_damage);
  attack.boss_critical_rate = GetBossCriticalRate(skills);
  return attack;
}

AttackReplayInput MakeAttackReplayInput(
    const ReplaySession& session, const character::CharacterData& character,
    const stat::BasicStat& basic, const stat::SecondaryStat& secondary,
    const stat::PassiveSkillData& psd, const stat::TemporaryStats& temporary,
    const CalcDamageSkillSource& skills, const AttackRequest& request,
    const wz::SkillEntry* skill, const AttackCount& count) {
  // 0x1542BDC: an area dot off is_mad_skill is PDamageForPvM, type 0
  const AttackType formula_type =
      request.area_dot ? AttackType::kMelee : request.type;
  const bool magic = IsMDamageAttack(
      formula_type, character.character_stat().job, request.skill_id);
  // 0x154A1CE: a box attack's M call passes star, soul, boss and party
  CalcDamageCallSite site = (request.area_dot || request.box_attack) && magic
                                ? CalcDamageCallSite::kMagic
                                : GetCalcDamageCallSite(formula_type, magic);
  if (IsBeastTamerHawkAttackSkill(request.skill_id)) {
    site = magic ? CalcDamageCallSite::kBeastTamerHawkMagic
                 : CalcDamageCallSite::kBeastTamerHawk;
  }
  if (magic && IsSkill(request.skill_id, SkillId::kKanna2SoulBomb)) {
    site = CalcDamageCallSite::kSoulBomb;
  }
  if (magic && IsSoulShearSkill(request.skill_id)) {
    site = CalcDamageCallSite::kSoulShear;
  }
  if (magic && request.non_target_force_atom) {
    site = CalcDamageCallSite::kNonTargetForceAtom;
  }
  const CalcDamageAttack attack = MakeCalcDamageAttack(
      character, skills, temporary, request, skill, site, session);
  AttackReplayInput input{
      .character_id = session.character_id,
      .character_name = character.character_stat().character_name,
      .request = &request,
      .skills = &skills,
      .skill_entry = skill,
      .damage_branches = &FindDamageBranchSet(request.skill_id),
      .magic = magic,
      .site = site,
      .user = MakeCalcDamageUser(character, basic, secondary, psd, temporary,
                                 request.skill_id, attack.weapon_type),
      .skill = MakeCalcDamageSkill(skill, request.skill_level),
      .attack = attack,
      .magic_input = MakeMDamageInput(character, psd, request.skill_id),
      .support = GetLiveInputSupport(basic),
  };
  input.magic_input.weapon_item_id = GetAttackWeaponItemId(character, request);
  input.basic = &basic;
  input.item_option = &secondary.attack_item_option();
  if (AddsSocketItemOptions(request)) {
    SetItemOptionTotals(input.user, secondary.attack_socket_item_option());
  }
  if (session.additional != nullptr) {
    input.magic_input.additional =
        MakeCalcDamageAdditional(*session.additional);
    input.equip_upgrade = &session.additional->equip_upgrade;
  }
  input.user.skills = &skills;
  input.user.character_id = static_cast<int32_t>(session.character_id);
  input.user.party_id =
      site == CalcDamageCallSite::kShootMagic || IsSoulCallSite(site)
          ? 0
          : session.party_id;
  if (session.skill_values != nullptr && PassesReincarnation(request)) {
    input.user.reincarnation =
        skill::GetReincarnationDamage(*session.skill_values);
  }
  if (ReadsTotalPdd(input.user.job)) {
    input.user.total_pdd = GetTotalPdd(character, basic, secondary, psd,
                                       temporary, request.skill_id);
  }
  FillStatToDamage(input.user, character, basic, secondary, temporary);
  input.attack.next_attack_critical = session.next_attack_critical;
  if (session.skill_values != nullptr) {
    input.attack.dragon_fury = skill::GetDragonFury(*session.skill_values);
  }
  FillAttackTotals(
      input.user, character, basic, secondary, temporary,
      GetBulletItemId(character, request),
      IsShieldEquipped(character.GetNormalEquipItemId(item::BodyPart::kShield)),
      input.attack.dragon_fury);
  input.count = count;
  input.final_attack_source_skill = session.final_attack_source_skill;
  input.attack.shadow_partner = count.shadow_partner;
  input.attack.clone_skill_id = static_cast<int32_t>(request.by_summoned_id);
  input.attack.attack_count = count.attack_count;
  const auto lines = static_cast<size_t>(count.lines);
  // 0x15006D5 appends Mana Burn's line only after the formula's call
  const int32_t job = character.character_stat().job;
  const std::optional<ManaBurn> burn =
      GetManaBurn(skills, request.type, job, request.skill_id);
  if (burn && lines < kMaxAttackHits && request.hit_count == lines + 1) {
    input.mana_burn = burn;
    input.attack.lines = count.lines;
  } else if (IsForceAtomAttackSkill(request.skill_id) &&
             !request.non_target_force_atom &&
             GetForceAtomBatchAtoms(count, request.hit_count) > 0) {
    // 0x1516350 passes nAttackCount as the batch's atoms x attack_count
    input.attack.attack_count = request.hit_count;
  } else if (input.site == CalcDamageCallSite::kSoulShear) {
    // 0x15236FB computes every attackCount line, then keeps the mob's own
    input.attack.lines = count.lines;
  } else if (request.hit_count != lines &&
             (request.hit_count != 1 ||
              !IsSingleLineOnNonBossFirst(request.type, request.skill_id))) {
    // A count the server's state does not give, so its line split is unknown
    input.attack.attack_count =
        input.attack.shadow_partner ? request.hit_count / 2 : request.hit_count;
    if (input.support == CalcDamageSupport::kExact) {
      input.support = CalcDamageSupport::kLineCount;
    }
  }
  // TryDoingBodyAttack 0x151C1C5 gives MDamageForPvM nAttackCount as lines
  if (request.type == AttackType::kBody && magic) {
    input.attack.lines = std::min(input.attack.attack_count,
                                  static_cast<int32_t>(kMaxAttackHits));
  }
  if (session.ar01_alternative && input.support == CalcDamageSupport::kExact) {
    ReplayVariant ar01 =
        MakeBaseVariant(input, ReplayVariantKind::kAr01Area, 0);
    ar01.ar01_pad = *session.ar01_alternative;
    std::ignore = AddReplayVariant(input, ar01);
  }
  return input;
}

void SetJaguarCallSite(AttackReplayInput& input) {
  input.site = CalcDamageCallSite::kJaguar;
  input.magic = false;
  input.mana_burn.reset();
  input.attack.shadow_partner = false;
  input.attack.next_attack_critical = false;
  input.attack.add_attack = false;
  input.attack.key_down = 0;
  input.attack.bullet_pad = 0;
  input.attack.clone_skill_id = 0;
  input.attack.ar01_pad = 0;
  for (ReplayVariant& variant :
       std::span(input.variants).first(input.variant_count)) {
    variant.ar01_pad = 0;
  }
  input.final_attack_source_skill = 0;
  if (input.item_option != nullptr) {
    SetItemOptionTotals(input.user, *input.item_option);
  }
}

void SetSummonedManualCallSite(AttackReplayInput& input) {
  input.site = CalcDamageCallSite::kSummonedManual;
  input.mana_burn.reset();
  input.attack.action = kSummonedManualAction;
  input.attack.shadow_partner = false;
  input.attack.next_attack_critical = false;
  input.attack.add_attack = false;
  input.attack.key_down = 0;
  input.attack.clone_skill_id = 0;
  input.final_attack_source_skill = 0;
  if (input.item_option != nullptr) {
    SetItemOptionTotals(input.user, *input.item_option);
  }
}

void RegisterReplayVariants(const int32_t skill_id,
                            const ReplayVariantsFunction function) {
  ReplayVariantsRegistry().push_back(
      {.skill_id = skill_id, .function = function});
}

void AddSkillReplayVariants(const user::User& user, AttackReplayInput& input) {
  const int32_t job = user.character_data().character_stat().job;
  const bool is_phantom = job::IsPhantomJob(job);
  for (const auto& registration : ReplayVariantsRegistry()) {
    const int32_t root = skill::GetSkillRoot(registration.skill_id);
    if (!is_phantom && root != 8000 && root != 8001 &&
        !job::IsBeginnerJob(root) &&
        !skill::CheckSkillRoot(job, registration.skill_id)) {
      continue;
    }
    if (user.skills().GetLearnedSkill(registration.skill_id).learned()) {
      registration.function(user, input);
    }
  }
}

ReplayVariant MakeBaseVariant(const AttackReplayInput& input,
                              const ReplayVariantKind kind, const int32_t tag) {
  return ReplayVariant{.kind = kind,
                       .tag = tag,
                       .reincarnation = input.user.reincarnation,
                       .dragon_fury = input.attack.dragon_fury,
                       .total_mad = input.user.total_mad,
                       .clone_skill_id = input.attack.clone_skill_id,
                       .ar01_pad = input.attack.ar01_pad,
                       .check_on_match = false};
}

ReplayVariant MakeAddAttackCountVariant(const AttackReplayInput& input,
                                        const user::User& user,
                                        const int32_t count) {
  ReplayVariant variant =
      MakeBaseVariant(input, ReplayVariantKind::kTemporaryStepBack, count);
  const EquippedWeapon weapon = GetEquippedWeapon(user.character_data());
  variant.total_pad = user.stat().secondary_stat().GetPad(
      user.character_data(), user.buffs().temporary_stats(),
      GetBulletItemId(user.character_data(), *input.request),
      input.user.psd.pad_x, input.user.psd.pad_r, input.user.psd.lv2pad,
      GetIncPad(user.buffs().temporary_stats()), weapon.shield_equipped, count);
  return variant;
}

ReplayVariant MakeCalcDamageValuesVariant(
    const AttackReplayInput& input, const character::CharacterData& character,
    const stat::SecondaryStat& secondary, const stat::TemporaryStats& temporary,
    const skill::SkillValues& values, const ReplayVariantKind kind,
    const int32_t tag) {
  ReplayVariant variant = MakeBaseVariant(input, kind, tag);
  if (input.request != nullptr && PassesReincarnation(*input.request)) {
    variant.reincarnation = skill::GetReincarnationDamage(values);
  }
  variant.dragon_fury = skill::GetDragonFury(values);
  if (variant.dragon_fury != input.attack.dragon_fury) {
    variant.total_mad = secondary.GetMad(
        character, temporary, input.user.psd.mad_x, input.user.psd.mad_r,
        input.user.psd.lv2mad, variant.dragon_fury);
  }
  return variant;
}

bool AddReplayVariant(AttackReplayInput& input, const ReplayVariant& variant) {
  const auto same_inputs = [&variant](const ReplayVariant& other) {
    return other.reincarnation == variant.reincarnation &&
           other.dragon_fury == variant.dragon_fury &&
           other.total_mad == variant.total_mad &&
           other.total_pad == variant.total_pad &&
           other.previous_mob_statuses == variant.previous_mob_statuses &&
           other.proven_skill_id == variant.proven_skill_id &&
           other.clone_skill_id == variant.clone_skill_id &&
           other.guided_bullet_before == variant.guided_bullet_before &&
           other.user == variant.user && other.ar01_pad == variant.ar01_pad;
  };
  if (input.variant_count == input.variants.size() ||
      same_inputs(MakeBaseVariant(input, ReplayVariantKind::kBase, 0)) ||
      std::ranges::any_of(input.variant_list(), same_inputs)) {
    return false;
  }
  input.variants[input.variant_count++] = variant;
  return true;
}

std::string_view ReplayVariantKindName(const ReplayVariantKind kind) {
  switch (kind) {
    case ReplayVariantKind::kBase:
      return "base";
    case ReplayVariantKind::kAppliedValues:
      return "applied values";
    case ReplayVariantKind::kStepBack:
      return "step back";
    case ReplayVariantKind::kTemporaryAcknowledged:
      return "temporary acknowledged";
    case ReplayVariantKind::kGuidedBulletBefore:
      return "guided bullet before";
    case ReplayVariantKind::kTemporaryStepBack:
      return "temporary step back";
    case ReplayVariantKind::kMobStatusStepBack:
      return "mob status step back";
    case ReplayVariantKind::kAr01Area:
      return "ar01 area";
  }
  return "unknown";
}

namespace {

using MobStatusList =
    util::FixedVector<mob::MobTemporaryStatEntry, mob::kMaxMobTemporaryStats>;

struct RewoundMobStatuses {
  MobStatusList statuses;
  mob::MobStatFlags flags;
};

// The statuses the mob held at the client's target byte sent
std::optional<RewoundMobStatuses> RewindMobStatuses(
    const mob::Mob& mob, const uint8_t sent,
    const std::chrono::steady_clock::time_point now) {
  const std::optional<std::span<const mob::MobStatChange>> changes =
      mob.StatChangesSince(sent);
  if (!changes || (!changes->empty() && now - changes->front().at >
                                            constants::kFreshMobStatusWindow)) {
    return std::nullopt;
  }
  RewoundMobStatuses rewound{.statuses = {}, .flags = mob.temporary_flags()};
  for (const mob::MobTemporaryStatEntry& entry : mob.temporary_stats()) {
    rewound.statuses.TryPush(entry);
  }
  for (const mob::MobStatChange& change : std::views::reverse(*changes)) {
    rewound.statuses.EraseIf([&](const mob::MobTemporaryStatEntry& entry) {
      return entry.stat == change.stat;
    });
    if (change.before) {
      rewound.statuses.TryPush(*change.before);
      rewound.flags.Set(change.stat);
    } else {
      rewound.flags.Reset(change.stat);
    }
  }
  return rewound;
}

CalcDamageMob MakeCalcDamageMobFromStatuses(
    const mob::Mob& mob, const std::span<const mob::MobTemporaryStatEntry> held,
    const bool has_temporary_stat, const std::span<CalcDamageMobStatus> storage,
    const std::span<const FreshMobStatus> previous) {
  CalcDamageMob live = MakeCalcDamageMob(
      mob.mob_template(), mob.client_max_hp(), has_temporary_stat);
  live.mob_id = static_cast<int32_t>(mob.object_id());
  live.boss = mob.IsBossMob();
  live.total_dot_count = mob.total_dot_count();
  live.hp_percent = mob.hp_percent();
  // MobStat::SetFrom 0xD0FD10 copies the template's PImmune to MobStat +696
  live.unknown_immune_696 = mob.mob_template().p_immune() != 0;
  size_t count = 0;
  const auto now = std::chrono::steady_clock::now();
  for (const mob::MobTemporaryStatEntry& current : held) {
    const auto found =
        std::ranges::find_if(previous, [&](const FreshMobStatus& before) {
          return before.mob_id == mob.object_id() &&
                 before.stat == current.stat &&
                 now - before.at <= constants::kFreshMobStatusWindow;
        });
    const mob::MobTemporaryStatEntry* source = &current;
    if (found != previous.end()) {
      if (!found->before.has_value()) {
        continue;
      }
      source = &found->before.value();
    }
    const auto& entry = *source;
    if (count >= storage.size()) {
      break;
    }
    storage[count++] = CalcDamageMobStatus{
        .stat = entry.stat, .value = entry.value, .reason = entry.reason};
    switch (entry.stat) {
      case mob::MobStatFlag::kPDR:
        live.pdr_rate = entry.value;
        break;
      case mob::MobStatFlag::kMDR:
        live.mdr_rate = entry.value;
        break;
      case mob::MobStatFlag::kAddBuffStat:
        live.add_buff_pdr = entry.extra[mob::kAddBuffStatPdrExtra];
        live.add_buff_mdr = entry.extra[mob::kAddBuffStatMdrExtra];
        break;
      case mob::MobStatFlag::kSeperateSoulC:
        live.damage_reduce_r = entry.extra[kSeperateSoulCReduceRExtra];
        live.damage_reduce = entry.extra[kSeperateSoulCReduceExtra] != 0;
        break;
      case mob::MobStatFlag::kAddDamParty:
        storage[count - 1].owner_character_id =
            entry.extra[mob::kAddDamPartyOwnerExtra];
        storage[count - 1].party_id = entry.extra[mob::kAddDamPartyPartyExtra];
        break;
      case mob::MobStatFlag::kDeadlyCharge:
        storage[count - 1].owner_character_id =
            entry.extra[mob::kDeadlyChargeOwnerExtra];
        storage[count - 1].party_id = entry.extra[mob::kDeadlyChargePartyExtra];
        break;
      case mob::MobStatFlag::kFatality:
        storage[count - 1].owner_character_id =
            entry.extra[mob::kFatalityOwnerExtra];
        storage[count - 1].damage_over = entry.extra[mob::kFatalityCapExtra];
        storage[count - 1].party_id = entry.extra[mob::kFatalityPartyExtra];
        storage[count - 1].party_value =
            entry.extra[mob::kFatalityPartyValueExtra];
        break;
      case mob::MobStatFlag::kTrueSight:
        live.owned_element = CalcDamageOwnedElement{
            .value = entry.extra[mob::kTrueSightValueExtra],
            .owner_character_id = entry.extra[mob::kTrueSightOwnerExtra],
            .party_id = entry.extra[mob::kTrueSightPartyExtra],
            .party_rate = entry.extra[mob::kTrueSightPartyRateExtra],
            .mode = entry.extra[mob::kTrueSightModeExtra]};
        break;
      default:
        break;
    }
  }
  const bool holds_invincible = std::ranges::any_of(
      storage.first(count), [](const CalcDamageMobStatus& status) {
        return status.stat == mob::MobStatFlag::kInvincible;
      });
  if (mob.mob_template().invincible() != 0 && !holds_invincible &&
      count < storage.size()) {
    storage[count++] =
        CalcDamageMobStatus{.stat = mob::MobStatFlag::kInvincible,
                            .value = mob.mob_template().invincible(),
                            .reason = 0};
  }
  live.statuses = storage.first(count);
  return live;
}

}  // namespace

CalcDamageMob MakeLiveCalcDamageMob(
    const mob::Mob& mob, const std::span<CalcDamageMobStatus> storage,
    const std::span<const FreshMobStatus> previous) {
  return MakeCalcDamageMobFromStatuses(
      mob, mob.temporary_stats(), mob.has_temporary_stat(), storage, previous);
}

void FillReplayTarget(ReplayTarget& target, const size_t index,
                      const uint8_t sent_stat_index, const mob::Mob& mob,
                      const stat::TemporaryStats& temporary, const int32_t job,
                      const uint32_t attacker_id,
                      const std::span<const FreshMobStatus> previous) {
  target.index = index;
  target.calc_damage_stat_index = mob.calc_damage_stat_index();
  target.calc_damage_stat_refreshes = mob.calc_damage_stat_refreshes();
  const auto now = std::chrono::steady_clock::now();
  // The client computed the hit before an LP 768 / 769 it had not handled
  std::optional<RewoundMobStatuses> rewound;
  if (!IsMobStatInStep(sent_stat_index, target)) {
    rewound = RewindMobStatuses(mob, sent_stat_index, now);
  }
  const std::span<const mob::MobTemporaryStatEntry> held =
      rewound ? rewound->statuses.span() : mob.temporary_stats();
  if (rewound) {
    target.calc_damage_stat_index = sent_stat_index;
    target.calc_damage_stat_refreshes = 0;
    target.mob = MakeCalcDamageMobFromStatuses(
        mob, held, !rewound->flags.IsEmpty(), target.statuses, {});
  } else {
    target.mob = MakeLiveCalcDamageMob(mob, target.statuses);
    for (const auto& before : previous) {
      if (before.mob_id == mob.object_id() &&
          now - before.at <= constants::kFreshMobStatusWindow) {
        target.previous_stat_index = before.stat_index;
        target.previous_mob =
            MakeLiveCalcDamageMob(mob, target.previous_statuses, previous);
        break;
      }
    }
  }
  const wz::MobTemplate& mob_template = mob.mob_template();
  const wz::MobZoneInfo& zone_info = wz::MobZoneInfo::Get();
  target.has_mob_zone = mob_template.has_mob_zone() &&
                        zone_info.IsHaveMobZoneInfo(mob.template_id());
  target.mob_zone_in_rate =
      zone_info.GetMobZoneInInfo(mob.template_id()).damage;
  target.mob_zone_out_rate =
      zone_info.GetMobZoneOutInfo(mob.template_id()).damage;
  target.mob_zone = mob.current_zone_data_type();
  target.in_mob_zone_state =
      temporary.mob_zone_state().Contains(mob.object_id());
  target.guided_bullet =
      temporary.GetValue(stat::CharacterTemporaryStat::kGuidedBullet) != 0 &&
      static_cast<uint32_t>(
          temporary.GetExtra(stat::CharacterTemporaryStat::kGuidedBullet,
                             stat::kGuidedBulletMobExtra)) == mob.object_id();
  if (const wz::MobDamageModification* rule =
          mob::FindDamageModification(mob_template, job)) {
    target.mob.job_fixed_damage =
        rule->type == wz::MobDamageModificationType::kFixed;
    target.mob.job_fixed_damage_value = rule->value;
    target.previous_mob.job_fixed_damage = target.mob.job_fixed_damage;
    target.previous_mob.job_fixed_damage_value = rule->value;
  }
  const mob::MobTemporaryStatEntry* speed = util::FindPtr(
      held, mob::MobStatFlag::kSpeed, &mob::MobTemporaryStatEntry::stat);
  target.freeze_count =
      speed == nullptr ? 0 : speed->extra[mob::kIceCountExtra];
  const mob::MobTemporaryStatEntry* ember = util::FindPtr(
      held, mob::MobStatFlag::kEmber, &mob::MobTemporaryStatEntry::stat);
  target.ember = ember != nullptr && ember->extra[mob::kEmberValueExtra] != 0;
  target.previous_freeze_count = target.freeze_count;
  target.previous_ember = target.ember;
  for (const auto& before : previous) {
    if (rewound || before.mob_id != mob.object_id() ||
        now - before.at > constants::kFreshMobStatusWindow) {
      continue;
    }
    if (before.stat == mob::MobStatFlag::kSpeed) {
      target.previous_freeze_count =
          before.before ? before.before->extra[mob::kIceCountExtra] : 0;
    } else if (before.stat == mob::MobStatFlag::kEmber) {
      target.previous_ember =
          before.before && before.before->extra[mob::kEmberValueExtra] != 0;
    }
  }
  target.client_mp = mob.GetClientMp(attacker_id);
  target.mob_template = &mob_template;
  target.mob_job_category = mob_template.mob_job_category();
  target.mob_category = GetMobCategory(mob_template);
  target.hp_tag_color = mob_template.hp_tag_color();
  target.fixed_damage = GetMobFixedDamage(mob_template, target.mob.max_hp);
  target.equip_upgrade_group =
      wz::ItemInfo::Get().FindDamageByEquipUpgrade(mob.template_id());
  target.support = CalcDamageSupport::kExact;
}

void MakeReplayTargetInputs(const ReplayTarget& target,
                            const MDamageInput& base,
                            const stat::BasicStat* basic, CalcDamageMob& mob,
                            MDamageInput& extra) {
  mob = target.mob;
  // PDamageForPvM 0xD3354B: +204 via BasicStat::GetDamRToSomeMob 0xD08080
  if (basic != nullptr) {
    mob.set_item_damage_r = basic->GetSetItemMobDamR(mob.template_id);
  }
  extra = base;
  extra.mob_zone = target.mob_zone;
  extra.in_mob_zone_state = target.in_mob_zone_state;
  // PDamageForPvM: ApplyGuidedBulletDamage 0xD08120 == the target's object id
  extra.guided_bullet = base.guided_bullet_before == kGuidedBulletAsLive
                            ? target.guided_bullet
                            : base.guided_bullet_before == mob.mob_id;
  extra.guided_bullet_mob_id = mob.mob_id;
  if (target.mob_template != nullptr) {
    extra.mob.mob_job_category = target.mob_job_category;
    extra.mob.category = target.mob_category;
    extra.mob.hp_tag_color = target.hp_tag_color;
  } else if (const wz::MobTemplate* mob_template =
                 wz::MobInfo::Get().GetMobTemplate(mob.template_id);
             mob_template != nullptr) {
    extra.mob.mob_job_category = mob_template->mob_job_category();
    extra.mob.category = GetMobCategory(*mob_template);
    extra.mob.hp_tag_color = mob_template->hp_tag_color();
  }
  extra.mob.has_mob_zone = target.has_mob_zone;
  extra.mob.mob_zone_in_rate = target.mob_zone_in_rate;
  extra.mob.mob_zone_out_rate = target.mob_zone_out_rate;
  extra.mob.freeze_count = target.freeze_count;
  extra.mob.ember = target.ember;
}

std::optional<int32_t> GetAttackDistance(const AttackReplayInput& input,
                                         const size_t index) {
  if (input.site == CalcDamageCallSite::kJaguar) {
    return kJaguarAttackDistance;
  }
  const AttackRequest& request = *input.request;
  const int32_t job = input.user.job;
  // TryDoingMeleeAttack 0x14E54F9 and TryDoingShootAttack 0x14F7D88
  const bool melee = request.type == AttackType::kMelee;
  // TryDoingBox2DAttack 0x154A24B, TryDoingMeleeAttackOnMob 0x15214A6 push -1
  const bool computed =
      !input.magic && !request.box_attack &&
      !IsBeastTamerHawkCallSite(input.site) &&
      ((melee && request.skill_id ==
                     skill::SkillIdValue(SkillId::kSpearmanPiercingDrive)) ||
       ((melee || request.type == AttackType::kShoot) &&
        job::IsCrossbowJob(job)));
  if (!computed) {
    return kNoAttackDistance;
  }
  if (!request.has_user_position || index >= request.target_count) {
    return std::nullopt;
  }
  return std::abs(static_cast<int32_t>(request.user_x) -
                  static_cast<int32_t>(request.targets[index].x));
}

CalcDamageSupport GetReplaySupport(const AttackReplayInput& input,
                                   const ReplayTarget& target) {
  if (input.support != CalcDamageSupport::kExact) {
    return input.support;
  }
  if (target.support != CalcDamageSupport::kExact) {
    return target.support;
  }
  if (!GetAttackDistance(input, target.index)) {
    return CalcDamageSupport::kAttackDistance;
  }
  if (input.mana_burn && !target.client_mp) {
    return CalcDamageSupport::kManaBurnMobMp;
  }
  // The client read the statuses of the last LP 768 / 769 it had handled
  if (target.index < input.request->target_count &&
      !IsMobStatInStep(
          input.request->targets[target.index].calc_damage_stat_index,
          target) &&
      (!target.previous_stat_index ||
       input.request->targets[target.index].calc_damage_stat_index !=
           *target.previous_stat_index)) {
    return CalcDamageSupport::kMobStatOutOfStep;
  }
  return GetCalcDamageSupport(*input.skills, input.request->type, input.user,
                              input.skill, target.mob,
                              TargetAttack(input, target.index));
}

// An LP 768 that only refreshed a status changed no CalcDamage input
bool IsMobStatInStep(const uint8_t sent, const ReplayTarget& target) {
  const auto behind = static_cast<uint8_t>(
      (target.calc_damage_stat_index - sent) & mob::kCalcDamageStatIndexMask);
  return behind <= target.calc_damage_stat_refreshes;
}

void ReplayTargetLines(const AttackReplayInput& input,
                       const CalcDamageRandoms& randoms,
                       const ReplayTarget& target, DamageBranchState& state,
                       CalcDamageLines& out) {
  CalcDamageAttack attack = TargetAttack(input, target.index);
  attack.branch_state = &state;
  RunPvM(input, attack, randoms, target, out);
}

int32_t GetTargetAttackCount(const AttackReplayInput& input, const bool boss) {
  if (input.support != CalcDamageSupport::kLineCount && !boss &&
      IsSingleCountOnNonBoss(input.request->type, input.request->skill_id)) {
    return 1;
  }
  return input.attack.attack_count;
}

AttackPostStep MakeAttackPostStep(const AttackReplayInput& input,
                                  const ReplayTarget& target) {
  const AttackRequest& request = *input.request;
  const wz::MobTemplate* const cached_mob =
      target.mob_template != nullptr
          ? target.mob_template
          : wz::MobInfo::Get().GetMobTemplate(target.mob.template_id);
  if (input.site == CalcDamageCallSite::kJaguar) {
    // TryDoingJaguarSkill, AttackToTargetMob: fixed damage, then vulnerable
    AttackPostStep step;
    step.hit_count = request.hit_count;
    if (cached_mob != nullptr) {
      step.fixed_damage =
          target.mob_template != nullptr
              ? target.fixed_damage
              : GetMobFixedDamage(*cached_mob, target.mob.max_hp);
      step.vulnerable = IsVulnerableTo(*cached_mob, request.skill_id);
    }
    return step;
  }
  if (input.site == CalcDamageCallSite::kSummonedManual) {
    // TryDoingAttackManual: fixed damage, vulnerable, then 0xD44070's weapon
    AttackPostStep step;
    step.hit_count = request.hit_count;
    if (cached_mob != nullptr) {
      step.fixed_damage =
          target.mob_template != nullptr
              ? target.fixed_damage
              : GetMobFixedDamage(*cached_mob, target.mob.max_hp);
      step.vulnerable = IsVulnerableTo(*cached_mob, request.skill_id);
      step.weapon_refused =
          cached_mob->weapon() != 0 &&
          cached_mob->weapon() != input.magic_input.weapon_item_id;
    }
    return step;
  }
  // TryDoingBodyAttack 0x151C421 passes AdjustDamageDecRate bByTarget 0
  const bool melee = request.type == AttackType::kMelee;
  const bool shoot = input.site == CalcDamageCallSite::kShootPhysical ||
                     input.site == CalcDamageCallSite::kShootMagic;
  // 0x1516350 0x15420C0 0x1549670 0x1520C30: no dec rate, upgrade, 0xD44070
  const bool bare_sender = IsForceAtomAttackSkill(request.skill_id) ||
                           request.area_dot || request.box_attack ||
                           IsBeastTamerHawkCallSite(input.site);
  // 0x1545172 and 0x1523827: fixed damage, IsVulnerableTo and the upgrade
  const bool soul_bomb = IsSoulCallSite(input.site);
  // CUserZeroSub 0x157F533 / 0x1583EA8: no equip upgrade or weapon check
  const bool zero_sub = request.zero_tag != 0;
  AttackPostStep step;
  // Each other sender calls AdjustDamageDecRate only with a SKILLENTRY
  step.dec_rate = input.skill.skill_id != 0 && !bare_sender && !soul_bomb;
  step.skill_id = input.skill.skill_id;
  step.skill_x = input.skill.data.x();
  step.target_index = target.index;
  step.hit_count = request.hit_count;
  // CUserZeroSub 0x157EDAC pushes AdjustDamageDecRate bByTarget 0
  if (melee && !zero_sub) {
    step.by_target_rate = IsMeleeDamageDecRateByTarget(
        request.skill_id, input.skill.skill_type, input.user.job,
        input.final_attack_source_skill);
  }
  // TryDoingMagicAttack 0x1500813: Reflection Spread turns it off
  if (input.site == CalcDamageCallSite::kMagic &&
      IsSkill(request.skill_id, SkillId::kLuminous4Reflection) &&
      HasLearned(*input.skills, SkillId::kLuminous4ReflectionSpread)) {
    step.dec_rate = false;
  }
  if (melee && IsDamageSharedSkillForAran(request.skill_id, input.user.job) &&
      request.target_count > 1 && !IsFrozenByComboTempest(target.mob)) {
    const LearnedSkill cleaving = input.skills->GetSkill(
        skill::SkillIdValue(SkillId::kAran3CleavingBlows));
    step.shared_rate = GetSharedDamageRate(
        input.user.level, static_cast<int32_t>(request.target_count),
        cleaving.learned() ? cleaving.data().x() : 0);
    step.shared_lines = static_cast<size_t>(
        std::max(GetTargetAttackCount(input, target.mob.boss), 0));
  }
  const wz::MobTemplate* mob = cached_mob;
  if (mob == nullptr) {
    return step;
  }
  if (input.mana_burn) {
    step.mana_burn_line = true;
    // CMobTemplate::GetMobTemplateMaxMP 0x1488090: +0x30, the Mob.wz maxMP
    step.mana_burn_damage =
        GetManaBurnLine(*input.mana_burn, target.client_mp.value_or(0),
                        mob->max_mp())
            .value_or(0);
  }
  // 0x15451B2: CMobTemplate::GetBaseFixedDamage 0x7384A0, no nFixedDamageR
  if (soul_bomb) {
    step.fixed_damage = mob->fixed_damage();
  } else if (target.mob_template != nullptr) {
    step.fixed_damage = target.fixed_damage;
  } else {
    step.fixed_damage = GetMobFixedDamage(*mob, target.mob.max_hp);
  }
  step.vulnerable = IsVulnerableTo(*mob, request.skill_id);
  // The shoot sender never calls CalcDamage_ApplyDamageByEquipUpgrade 0x95C9F0
  if (!shoot && !bare_sender && !zero_sub) {
    const wz::ItemInfo& items = wz::ItemInfo::Get();
    const std::optional<uint8_t> group =
        target.mob_template != nullptr
            ? target.equip_upgrade_group
            : items.FindDamageByEquipUpgrade(target.mob.template_id);
    if (group) {
      step.equip_upgrade = items.damage_by_equip_upgrades()[*group].attack;
      if (input.equip_upgrade != nullptr) {
        step.equip_upgrade_count = input.equip_upgrade->Find(*group);
      }
    }
  }
  step.weapon_refused = !bare_sender && !soul_bomb && !zero_sub &&
                        mob->weapon() != 0 &&
                        mob->weapon() != input.magic_input.weapon_item_id;
  return step;
}

void GetFallbackLineBounds(const AttackReplayInput& input,
                           const ReplayTarget& target, const int64_t max_damage,
                           const std::span<int64_t, kMaxAttackHits> bounds) {
  if (input.voyage) {
    std::ranges::copy(VoyageLineBounds(input, *input.voyage, target),
                      bounds.begin());
    return;
  }
  // A fixed damageModification rule gives every line its value
  const int64_t bound = target.mob.job_fixed_damage
                            ? target.mob.job_fixed_damage_value
                            : max_damage;
  const AttackPostStep step = MakeAttackPostStep(input, target);
  std::ranges::fill(bounds,
                    std::max<int64_t>(bound, GetForcedAttackLine(step)));
  if (!target.mob.boss &&
      std::ranges::contains(kInstantKillSkills,
                            static_cast<SkillId>(input.request->skill_id))) {
    bounds[0] = std::max<int64_t>(
        bounds[0], util::TruncateToInt32(
                       GetStarForceDamageRate(input.attack.star_force_class) *
                       static_cast<double>(target.mob.max_hp)));
  }
  const size_t hit_count = std::min(step.hit_count, kMaxAttackHits);
  if (!step.mana_burn_line || !target.client_mp || hit_count == 0) {
    return;
  }
  // Mana Burn's line reads the mob's MP, never the formula's lines
  std::array<int32_t, kMaxAttackHits> lines{};
  ApplyAttackPostStep(step, lines);
  bounds[hit_count - 1] =
      std::max<int64_t>(bounds[hit_count - 1], lines[hit_count - 1]);
}

std::string_view ReplayVerdictName(const ReplayVerdict verdict) {
  switch (verdict) {
    case ReplayVerdict::kNotReplayed:
      return "not replayed";
    case ReplayVerdict::kMatched:
      return "matched";
    case ReplayVerdict::kUnconfirmed:
      return "unconfirmed";
    case ReplayVerdict::kMismatched:
      return "mismatched";
  }
  return "unknown";
}

void DamageReplay::Seed(const std::array<uint32_t, 3>& seeds) {
  calc_damage_.SetSeed(seeds[0], seeds[1], seeds[2]);
  calc_damage_.set_in_step(true);
  seeded_ = true;
  block_ = 0;
  history_size_ = 0;
  history_next_ = 0;
  candidate_count_ = 0;
  unmatched_attacks_ = 0;
  confirmations_needed_ = 0;
  last_replay_ = {};
  stats_ = {};
  branch_state_ = {};
  next_attack_critical_ = false;
}

void DamageReplay::DrawBlock(CalcDamageRandoms& randoms) {
  history_[history_next_] = calc_damage_.rand();
  history_next_ = (history_next_ + 1) % kHistory;
  history_size_ = std::min(history_size_ + 1, kHistory);
  calc_damage_.Draw(randoms);
  ++block_;
}

const Rand32& DamageReplay::HistoryAt(const size_t age) const {
  return history_[(history_next_ + kHistory - age) % kHistory];
}

AttackDraws DamageReplay::Draw(const AttackRequest& request) {
  return DrawTargets(
      IsCalcDamageFreeSkill(request.skill_id) ? 0 : request.target_count);
}

AttackDraws DamageReplay::DrawTargets(const size_t targets) {
  AttackDraws draws;
  draws.before = calc_damage_.rand();
  draws.first_block = block_;
  draws.candidate_count = candidate_count_;
  std::copy_n(candidates_.begin(), candidate_count_,
              draws.candidates_before.begin());
  if (!seeded_) {
    return draws;
  }
  draws.count = std::min(targets, kMaxAttackTargets);
  for (size_t index = 0; index < draws.count; ++index) {
    DrawBlock(draws.randoms[index]);
  }
  for (size_t candidate = 0; candidate < candidate_count_; ++candidate) {
    candidates_[candidate] = AdvanceBlocks(candidates_[candidate], draws.count);
    candidate_blocks_[candidate] += draws.count;
  }
  return draws;
}

void DamageReplay::DrawUnseen(const size_t targets) {
  if (!seeded_) {
    return;
  }
  CalcDamageRandoms ignored{};
  for (size_t index = 0; index < targets; ++index) {
    DrawBlock(ignored);
  }
  for (size_t candidate = 0; candidate < candidate_count_; ++candidate) {
    candidates_[candidate] = AdvanceBlocks(candidates_[candidate], targets);
    candidate_blocks_[candidate] += targets;
  }
}

std::optional<size_t> DamageReplay::Match(
    const AttackReplayInput& input, std::span<const CalcDamageRandoms> blocks,
    std::span<const Check> checks, std::span<CalcDamageLines> lines,
    Trial& trial) {
  const AttackRequest& request = *input.request;
  for (size_t check = 0; check < checks.size(); ++check) {
    const size_t index = checks[check].index;
    if (index >= blocks.size()) {
      return check;
    }
    CalcDamageAttack attack = TargetAttack(input, index);
    attack.branch_state = &trial.branch_state;
    const bool local_critical = TakesLocalNextAttackCritical(input);
    attack.next_attack_critical = !local_critical && trial.next_attack_critical;
    RunSentLines(input, attack, blocks[index], *checks[check].target,
                 lines[check]);
    if (!local_critical) {
      trial.next_attack_critical = lines[check].next_attack_critical;
    }
    const AttackTarget& target = request.targets[index];
    for (uint8_t hit = 0; hit < request.hit_count; ++hit) {
      if (lines[check].damage[hit] != target.damage[hit]) {
        return check;
      }
    }
  }
  return std::nullopt;
}

std::optional<size_t> DamageReplay::MatchAny(
    const AttackReplayInput& input, AttackReplayInput* scratch,
    std::span<const CalcDamageRandoms> blocks, std::span<const Check> checks,
    std::span<CalcDamageLines> lines, Trial& trial, uint32_t& ruled_out) {
  const Trial start = trial;
  if (!Match(input, blocks, checks, lines, trial)) {
    return 0;
  }
  if (scratch == nullptr) {
    return std::nullopt;
  }
  for (size_t index = 0; index < input.variant_count; ++index) {
    ApplyVariant(*scratch, input, input.variants[index]);
    trial = start;
    if (!Match(*scratch, blocks, checks, lines, trial)) {
      return index + 1;
    }
    ruled_out |= 1U << index;
  }
  trial = start;
  return std::nullopt;
}

void DamageReplay::Search(const AttackDraws& draws,
                          const AttackReplayInput& input,
                          AttackReplayInput* scratch,
                          std::span<const Check> checks) {
  candidate_count_ = 0;
  if (draws.count == 0 || checks.empty()) {
    return;
  }
  const size_t behind = std::min(constants::kDamageReplayBehindBlocks,
                                 history_size_ - draws.count);
  constexpr size_t kTapeBlocks = constants::kDamageReplayBehindBlocks +
                                 constants::kDamageReplayAheadBlocks +
                                 kMaxAttackTargets;
  const size_t tape_size =
      behind + constants::kDamageReplayAheadBlocks + draws.count;
  std::array<CalcDamageRandoms, kTapeBlocks> tape{};
  std::array<Rand32, kTapeBlocks + 1> starts{};
  CalcDamage stream;
  stream.set_rand(HistoryAt(draws.count + behind));
  for (size_t block = 0; block < tape_size; ++block) {
    starts[block] = stream.rand();
    stream.Draw(tape[block]);
  }
  starts[tape_size] = stream.rand();
  std::array<CalcDamageLines, kMaxAttackTargets> lines{};
  const auto ahead = static_cast<int64_t>(constants::kDamageReplayAheadBlocks);
  const auto back = static_cast<int64_t>(behind);
  for (int64_t step = 1;
       step <= std::max(ahead, back) && candidate_count_ < candidates_.size();
       ++step) {
    for (const int64_t offset : {step, -step}) {
      if (offset > ahead || -offset > back ||
          candidate_count_ >= candidates_.size()) {
        continue;
      }
      const auto first = static_cast<size_t>(back + offset);
      Trial trial = StartTrial();
      uint32_t ignored = 0;
      if (!MatchAny(input, scratch, std::span(tape).subspan(first, draws.count),
                    checks, lines, trial, ignored)) {
        continue;
      }
      candidates_[candidate_count_] = starts[first + draws.count];
      candidate_blocks_[candidate_count_] =
          static_cast<uint64_t>(static_cast<int64_t>(draws.first_block) +
                                offset + static_cast<int64_t>(draws.count));
      candidate_offsets_[candidate_count_] = static_cast<int32_t>(offset);
      ++candidate_count_;
    }
  }
}

AttackReplay DamageReplay::Resolve(
    const AttackDraws& draws, const AttackReplayInput& input,
    std::span<const ReplayTarget> targets,
    const std::chrono::steady_clock::time_point now) {
  last_replay_ = Replay(draws, input, targets, now);
  switch (last_replay_.verdict) {
    case ReplayVerdict::kNotReplayed:
      ++stats_.not_replayed;
      break;
    case ReplayVerdict::kMatched:
      ++stats_.matched;
      break;
    case ReplayVerdict::kUnconfirmed:
      ++stats_.unconfirmed;
      break;
    case ReplayVerdict::kMismatched:
      ++stats_.mismatched;
      break;
  }
  if (last_replay_.resync_blocks != 0) {
    ++stats_.resyncs;
  }
  return last_replay_;
}

AttackReplay DamageReplay::Replay(
    const AttackDraws& draws, const AttackReplayInput& input,
    std::span<const ReplayTarget> targets,
    const std::chrono::steady_clock::time_point now) {
  if (input.voyage) {
    return ReplayVoyageSkill(input, *input.voyage, targets);
  }
  AttackReplay replay;
  std::array<Check, kMaxAttackTargets> check_storage{};
  size_t check_count = 0;
  for (const ReplayTarget& target : targets) {
    if (target.index >= draws.count || check_count >= check_storage.size()) {
      continue;
    }
    const CalcDamageSupport support = GetReplaySupport(input, target);
    if (support != CalcDamageSupport::kExact) {
      if (replay.skipped == CalcDamageSupport::kExact) {
        replay.skipped = support;
      }
      LogNotReplayed(input, target, support, now);
      continue;
    }
    check_storage[check_count++] =
        Check{.index = target.index, .target = &target};
  }
  if (check_count == 0) {
    return replay;
  }
  const std::span<const Check> checks =
      std::span(check_storage).first(check_count);
  // One copy whose variant fields each try overwrites
  std::optional<AttackReplayInput> scratch_storage;
  AttackReplayInput* scratch = nullptr;
  if (input.variant_count != 0) {
    scratch = &scratch_storage.emplace(input);
    scratch->variant_count = 0;
  }
  std::array<CalcDamageLines, kMaxAttackTargets> lines{};
  Trial kept = StartTrial();
  std::optional<size_t> kept_variant = MatchAny(
      input, scratch, draws.blocks(), checks, lines, kept, replay.ruled_out);
  std::optional<size_t> mismatch;
  if (!kept_variant) {
    mismatch = 0;
  } else {
    SetKeptVariant(replay, input, *kept_variant);
    if (*kept_variant == 0 && scratch != nullptr) {
      CheckVariantsOnMatch(input, *scratch, draws.blocks(), checks, replay);
    }
  }
  if (!mismatch) {
    branch_state_ = kept.branch_state;
    next_attack_critical_ = kept.next_attack_critical;
    candidate_count_ = 0;
    unmatched_attacks_ = 0;
    if (confirmations_needed_ > 0) {
      --confirmations_needed_;
    }
    if (confirmations_needed_ > 0) {
      replay.verdict = ReplayVerdict::kUnconfirmed;
      return replay;
    }
    if (!calc_damage_.in_step()) {
      util::LogWarn("[Damage] {} ({}) back in step at block {}",
                    input.character_name, input.character_id, block_);
      calc_damage_.set_in_step(true);
    }
  } else {
    std::array<CalcDamageRandoms, kMaxAttackTargets> blocks{};
    const std::span<CalcDamageRandoms> candidate_blocks =
        std::span(blocks).first(draws.count);
    std::array<CalcDamageLines, kMaxAttackTargets> candidate_lines{};
    for (size_t candidate = 0;
         candidate < draws.candidate_count && candidate < candidate_count_;
         ++candidate) {
      FillBlocks(draws.candidates_before[candidate], candidate_blocks);
      Trial trial = StartTrial();
      uint32_t ruled_out = 0;
      kept_variant = MatchAny(input, scratch, candidate_blocks, checks,
                              candidate_lines, trial, ruled_out);
      if (!kept_variant) {
        continue;
      }
      replay.ruled_out = ruled_out;
      SetKeptVariant(replay, input, *kept_variant);
      branch_state_ = trial.branch_state;
      next_attack_critical_ = trial.next_attack_critical;
      const int32_t offset = candidate_offsets_[candidate];
      calc_damage_.set_rand(candidates_[candidate]);
      calc_damage_.set_in_step(true);
      block_ = candidate_blocks_[candidate];
      history_size_ = 0;
      history_next_ = 0;
      CalcDamage replayed;
      replayed.set_rand(draws.candidates_before[candidate]);
      for (CalcDamageRandoms& block : candidate_blocks) {
        history_[history_next_] = replayed.rand();
        history_next_ = (history_next_ + 1) % kHistory;
        history_size_ = std::min(history_size_ + 1, kHistory);
        replayed.Draw(block);
      }
      lines = candidate_lines;
      mismatch.reset();
      candidate_count_ = 0;
      unmatched_attacks_ = 0;
      confirmations_needed_ = 0;
      replay.resync_blocks = offset;
      util::LogWarn("[Damage] {} ({}) resynced by {} blocks, now at block {}",
                    input.character_name, input.character_id, offset, block_);
      break;
    }
  }
  if (mismatch) {
    replay.verdict = ReplayVerdict::kMismatched;
    LogMismatches(draws, input, checks, replay);
    candidate_count_ = 0;
    ++unmatched_attacks_;
    if (unmatched_attacks_ >= constants::kDamageReplayLostAfter &&
        calc_damage_.in_step()) {
      calc_damage_.set_in_step(false);
      confirmations_needed_ = constants::kDamageReplayConfirmations;
      util::LogWarn("[Damage] {} ({}) out of step after {} mismatched attacks",
                    input.character_name, input.character_id,
                    unmatched_attacks_);
    }
    if (now - last_search_ >= constants::kDamageReplaySearchInterval) {
      last_search_ = now;
      Search(draws, input, scratch, checks);
    }
    return replay;
  }
  replay.verdict = ReplayVerdict::kMatched;
  for (size_t check = 0; check < checks.size(); ++check) {
    const size_t index = checks[check].index;
    replay.matched[index] = true;
    std::copy_n(lines[check].critical.begin(), kMaxAttackHits,
                replay.critical[index].begin());
  }
  return replay;
}

void DamageReplay::CheckVariantsOnMatch(
    const AttackReplayInput& input, AttackReplayInput& scratch,
    const std::span<const CalcDamageRandoms> blocks,
    const std::span<const Check> checks, AttackReplay& replay) const {
  std::array<CalcDamageLines, kMaxAttackTargets> lines{};
  for (size_t index = 0; index < input.variant_count; ++index) {
    if (!input.variants[index].check_on_match) {
      continue;
    }
    ApplyVariant(scratch, input, input.variants[index]);
    Trial trial = StartTrial();
    if (Match(scratch, blocks, checks, lines, trial)) {
      replay.ruled_out |= 1U << index;
    }
  }
}

void DamageReplay::LogMismatches(const AttackDraws& draws,
                                 const AttackReplayInput& input,
                                 const std::span<const Check> checks,
                                 AttackReplay& replay) const {
  const AttackRequest& request = *input.request;
  const std::array<uint32_t, 3> state = draws.before.state();
  Trial trial = StartTrial();
  for (const Check& check : checks) {
    if (check.index >= draws.count) {
      continue;
    }
    CalcDamageAttack attack = TargetAttack(input, check.index);
    attack.branch_state = &trial.branch_state;
    const bool local_critical = TakesLocalNextAttackCritical(input);
    attack.next_attack_critical = !local_critical && trial.next_attack_critical;
    CalcDamageLines lines;
    RunSentLines(input, attack, draws.randoms[check.index], *check.target,
                 lines);
    if (!local_critical) {
      trial.next_attack_critical = lines.next_attack_critical;
    }
    const AttackTarget& target = request.targets[check.index];
    const auto sent = std::span(target.damage).first(request.hit_count);
    const auto computed = std::span(lines.damage).first(request.hit_count);
    const auto differs = std::ranges::mismatch(sent, computed);
    if (differs.in1 == sent.end()) {
      continue;
    }
    const auto line = static_cast<uint8_t>(differs.in1 - sent.begin());
    ++replay.mismatched_targets;
    if (!replay.first_mismatch) {
      replay.first_mismatch = DamageMismatch{.mob_id = target.mob_id,
                                             .template_id = target.template_id,
                                             .line = line,
                                             .client = *differs.in1,
                                             .server = *differs.in2};
    }
    util::LogWarn(
        "[Damage] {} ({}) skill {} level {} mob {} ({}) line {}: client {}, "
        "server {}. Client [{}] server [{}], support {}, block {} (rand "
        "{:08X} {:08X} {:08X} at block {}, in step {}, mismatches {}, level "
        "{} job {} weapon type {} pad {} mastery {} crit {} / {}, distance "
        "{}, mob level {} pdr {} eva {} statuses {})",
        input.character_name, input.character_id, request.skill_id,
        request.skill_level, target.template_id, target.mob_id, line,
        *differs.in1, *differs.in2,
        FormatLines(request, target.damage, std::span<const bool>()),
        FormatLines(request, lines.damage, lines.critical),
        CalcDamageSupportName(input.support), draws.first_block + check.index,
        state[0], state[1], state[2], draws.first_block, calc_damage_.in_step(),
        unmatched_attacks_ + 1, input.user.level, input.user.job,
        input.attack.weapon_type, input.user.pad, input.attack.mastery,
        input.attack.critical_rate, input.attack.critical_damage,
        attack.attack_distance, check.target->mob.level, check.target->mob.pdr,
        check.target->mob.eva, check.target->mob.statuses.size());
  }
}

void DamageReplay::LogNotReplayed(
    const AttackReplayInput& input, const ReplayTarget& target,
    const CalcDamageSupport support,
    const std::chrono::steady_clock::time_point now) {
  uint32_t suppressed = 0;
  if (!TakeReplayLog(support_log_, now, suppressed)) {
    return;
  }
  util::LogDebug(
      "[Damage] Character {} skill {} target {} (mob {}) relays no "
      "critical: {}, {} suppressed",
      input.character_id, input.request->skill_id, target.index,
      target.mob.template_id, CalcDamageSupportName(support), suppressed);
}

std::string_view HitReplayVerdictName(const HitReplayVerdict verdict) {
  switch (verdict) {
    case HitReplayVerdict::kNotReplayed:
      return "not replayed";
    case HitReplayVerdict::kMatched:
      return "matched";
    case HitReplayVerdict::kReduced:
      return "reduced";
    case HitReplayVerdict::kMismatched:
      return "mismatched";
    case HitReplayVerdict::kLost:
      return "lost";
  }
  return "unknown";
}

MobHitInput MakeMobHitInput(
    const uint32_t character_id, const character::CharacterData& character,
    const stat::BasicStat& basic, const stat::SecondaryStat& secondary,
    const stat::PassiveSkillData& psd, const stat::TemporaryStats& temporary,
    const CalcDamageSkillSource& skills,
    const skill::SkillValues* const skill_values,
    const int32_t star_force_class, const HitRequest& hit) {
  MobHitInput input{.character_id = character_id,
                    .character_name = character.character_stat().character_name,
                    .hit = &hit,
                    .mob_template = nullptr,
                    .user = {},
                    .mob = {},
                    .set_damaged = {},
                    .set_damaged_mob = {},
                    .fix_dam_r = {},
                    .fix_dam_r_previous_share_count = 0};
  if (!hit.by_mob()) {
    return input;
  }
  input.mob_template = wz::MobInfo::Get().GetMobTemplate(hit.template_id);
  if (input.mob_template != nullptr) {
    input.mob = MakeMobHitMob(*input.mob_template);
    // CWvsContext +28760, the PDD rate GetPDD adds
    const int32_t reincarnation_pdd_r =
        skill_values == nullptr ? 0
                                : skill::GetReincarnationPddR(*skill_values);
    input.user = MakeMobHitUser(character, basic, secondary, psd, temporary,
                                skills, reincarnation_pdd_r, star_force_class);
  }
  return input;
}

MobHitMob MakeMobHitMob(const wz::MobTemplate& mob, const bool forced) {
  MobHitMob hit;
  hit.level = mob.level();
  hit.pad = mob.pa_damage();
  hit.mad = mob.ma_damage();
  hit.acc = mob.acc();
  hit.forced = forced;
  hit.forced_pad = hit.pad;
  hit.forced_mad = hit.mad;
  return hit;
}

MobHitMob MakeMobHitMob(const mob::Mob& mob) {
  MobHitMob hit = MakeMobHitMob(mob.mob_template(), mob.has_forced_stat());
  using mob::MobStatFlag;
  if (const mob::MobTemporaryStatEntry* pad =
          mob.GetTemporaryStat(MobStatFlag::kPAD)) {
    hit.pad_n = pad->value;
    hit.pad_reason = pad->reason;
  }
  if (const mob::MobTemporaryStatEntry* mad =
          mob.GetTemporaryStat(MobStatFlag::kMAD)) {
    hit.mad_n = mad->value;
    hit.mad_reason = mad->reason;
  }
  if (const mob::MobTemporaryStatEntry* acc =
          mob.GetTemporaryStat(MobStatFlag::kACC)) {
    hit.acc_n = acc->value;
  }
  if (const mob::MobTemporaryStatEntry* power =
          mob.GetTemporaryStat(MobStatFlag::kPowerUp)) {
    hit.power_up_n = power->value;
  }
  if (const mob::MobTemporaryStatEntry* magic =
          mob.GetTemporaryStat(MobStatFlag::kMagicUp)) {
    hit.magic_up_n = magic->value;
  }
  if (const mob::MobTemporaryStatEntry* add =
          mob.GetTemporaryStat(MobStatFlag::kAddBuffStat)) {
    hit.add_buff_pad = add->extra[mob::kAddBuffStatPadExtra];
    hit.add_buff_mad = add->extra[mob::kAddBuffStatMadExtra];
  }
  return hit;
}

CounterMob MakeCounterMob(const mob::Mob& mob,
                          const mob::MobStatClock::time_point now) {
  CounterMob counter;
  counter.counter_prob = mob.counter_prob();
  counter.aggro_rank = mob.aggro_rank();
  if (const mob::MobTemporaryStatEntry* physical =
          mob.GetTemporaryStat(mob::MobStatFlag::kPCounter)) {
    counter.pcounter_n = physical->value;
    counter.pcounter_reason = physical->reason;
    counter.pcounter_w = physical->extra[mob::kCounterSpreadExtra];
    counter.pcounter_expired = now >= physical->expire;
  }
  if (const mob::MobTemporaryStatEntry* magic =
          mob.GetTemporaryStat(mob::MobStatFlag::kMCounter)) {
    counter.mcounter_n = magic->value;
    counter.mcounter_w = magic->extra[mob::kCounterSpreadExtra];
  }
  return counter;
}

int32_t HitReplay::RelayDamage(const int32_t sent) const {
  if (verdict == HitReplayVerdict::kMismatched && !missed) {
    return std::min(sent, expected);
  }
  return sent;
}

void MobHitReplay::Seed(const std::array<uint32_t, 3>& seeds) {
  rand_.SetSeed(seeds[0], seeds[1], seeds[2]);
  seeded_ = true;
  last_search_ = {};
  last_replay_ = {};
  stats_ = {};
}

HitReplay MobHitReplay::ReplaySummonedHit(const MobHitInput& input) {
  HitReplay replay;
  const HitRequest& hit = *input.hit;
  if (!seeded_ || hit.damage <= 0) {
    return replay;
  }
  if (input.mob_template == nullptr) {
    rand_.SkipMobDamage();
    return replay;
  }
  const MobHitAttack attack =
      MakeMobHitAttack(*input.mob_template, hit.attack_index);
  const Rand32 before = rand_.mob_damage_rand();
  Rand32 first = before;
  const MobDamage expected =
      LandedDamageForMvP(attack.magic, first, input.user, input.mob, attack);
  if (expected.unsupported) {
    rand_.set_mob_damage_rand(first);
    return replay;
  }
  replay.expected = expected.damage;
  Rand32 probe = before;
  for (size_t skipped = 0; skipped <= constants::kMobDamageSearchRandoms;
       ++skipped) {
    if (skipped != 0) {
      static_cast<void>(probe.Random());
    }
    Rand32 trial = probe;
    if (LandedDamageForMvP(attack.magic, trial, input.user, input.mob, attack)
            .damage != hit.damage) {
      continue;
    }
    rand_.set_mob_damage_rand(trial);
    replay.verdict = HitReplayVerdict::kMatched;
    replay.expected = hit.damage;
    replay.resync_randoms = static_cast<int32_t>(skipped);
    if (skipped != 0) {
      util::LogWarn(
          "[Damage] {} ({}) mob damage stream resynced by {} randoms on a "
          "summon hit",
          input.character_name, input.character_id, skipped);
    }
    return replay;
  }
  rand_.set_mob_damage_rand(first);
  replay.verdict = hit.damage < expected.damage ? HitReplayVerdict::kReduced
                                                : HitReplayVerdict::kMismatched;
  if (replay.verdict == HitReplayVerdict::kMismatched) {
    util::LogWarn(
        "[Damage] {} ({}) summon hit by mob {} attack {}: client {}, server {}",
        input.character_name, input.character_id, hit.template_id,
        hit.attack_index, hit.damage, expected.damage);
  }
  return replay;
}

HitReplay MobHitReplay::Resolve(
    const MobHitInput& input, const std::chrono::steady_clock::time_point now) {
  last_replay_ = Replay(input, now);
  switch (last_replay_.verdict) {
    case HitReplayVerdict::kNotReplayed:
      ++stats_.not_replayed;
      break;
    case HitReplayVerdict::kMatched:
      ++stats_.matched;
      break;
    case HitReplayVerdict::kReduced:
      ++stats_.reduced;
      break;
    case HitReplayVerdict::kMismatched:
      ++stats_.mismatched;
      break;
    case HitReplayVerdict::kLost:
      ++stats_.lost;
      break;
  }
  if (last_replay_.skipped_hit_randoms != 0) {
    ++stats_.hit_skips;
  }
  if (last_replay_.resync_randoms != 0) {
    ++stats_.resyncs;
  }
  return last_replay_;
}

HitReplay MobHitReplay::Replay(
    const MobHitInput& input, const std::chrono::steady_clock::time_point now) {
  HitReplay replay;
  if (!seeded_) {
    return replay;
  }
  const HitRequest& hit = *input.hit;
  if (!rand_.in_step() &&
      now - last_search_ < constants::kDamageReplaySearchInterval) {
    replay.verdict = HitReplayVerdict::kLost;
    return replay;
  }
  MobHitRandoms randoms{};
  const std::optional<size_t> skipped =
      rand_.DrawMatching(hit.rand, constants::kMobHitSearchRandoms, randoms);
  if (!skipped.has_value()) {
    last_search_ = now;
    replay.verdict = HitReplayVerdict::kLost;
    if (rand_.in_step()) {
      rand_.set_in_step(false);
      util::LogWarn(
          "[Damage] {} ({}) hit rand {:08X} is not within {} randoms of "
          "CalcDamage +0x40, out of step",
          input.character_name, input.character_id, hit.rand,
          constants::kMobHitSearchRandoms);
    }
    return replay;
  }
  replay.skipped_hit_randoms = *skipped;
  if (!rand_.in_step()) {
    rand_.set_in_step(true);
    util::LogWarn("[Damage] {} ({}) hit stream back in step after {} randoms",
                  input.character_name, input.character_id, *skipped);
  }
  if (input.mob_template == nullptr) {
    return replay;
  }
  const MobHitAttack attack =
      MakeMobHitAttack(*input.mob_template, hit.attack_index);
  if (IsFixDamRAttack(attack)) {
    ReplayFixDamRHit(input, attack, randoms[0], replay);
    return replay;
  }
  const std::span<const wz::MobAttackInfo> attacks =
      input.mob_template->attacks();
  const wz::MobAttackInfo* attack_info =
      hit.attack_index >= 0 &&
              static_cast<size_t>(hit.attack_index) < attacks.size()
          ? &attacks[static_cast<size_t>(hit.attack_index)]
          : nullptr;
  const MobHitMob& mob = input.mob;
  const Rand32 before = rand_.mob_damage_rand();
  Rand32 after = before;
  const MobDamage damage =
      DamageForMvP(attack.magic, randoms[0], after, input.user, mob, attack);
  if (damage.mob_random_drawn) {
    rand_.set_mob_damage_rand(after);
  }
  const SetDamagedResult set_damaged =
      SetDamaged(damage, randoms, attack, attack_info, input.set_damaged,
                 input.set_damaged_mob);
  replay.set_damaged_support = set_damaged.support;
  replay.meso_guard_reduce = damage.meso_guard_reduce;
  replay.missed = set_damaged.missed;
  replay.guard = set_damaged.guard;
  replay.add_evasion_rolled = set_damaged.add_evasion_rolled;
  replay.expected = replay.missed ? 0 : std::max(set_damaged.highest(), 0);
  if (set_damaged.support != SetDamagedSupport::kExact) {
    return replay;
  }
  const auto split = [&](const SetDamagedResult& outcome,
                         const MobDamage& mvp) {
    const bool burns =
        attack.has_attack_info && attack.mp_burn != 0 && !outcome.missed;
    replay.deadly = outcome.deadly && !outcome.missed;
    replay.loss = GetMobHitLoss(
        input.set_damaged, input.set_damaged_mob,
        MobHitLossInput{.damage = hit.damage,
                        .before_attr = outcome.BeforeAttrOf(hit.damage),
                        .element = outcome.element,
                        .meso_guard = mvp.meso_guard_reduce,
                        .mp_burn = burns ? attack.mp_burn : 0,
                        .randoms = &randoms});
  };
  if (set_damaged.Allows(hit.damage)) {
    replay.verdict = HitReplayVerdict::kMatched;
    split(set_damaged, damage);
  } else if (hit.damage < set_damaged.lowest()) {
    replay.verdict = HitReplayVerdict::kReduced;
  } else {
    replay.verdict = HitReplayVerdict::kMismatched;
    Rand32 probe = before;
    for (size_t skipped = 1; skipped <= constants::kMobDamageSearchRandoms;
         ++skipped) {
      static_cast<void>(probe.Random());
      Rand32 trial = probe;
      const MobDamage resynced = DamageForMvP(attack.magic, randoms[0], trial,
                                              input.user, mob, attack);
      const SetDamagedResult outcome =
          SetDamaged(resynced, randoms, attack, attack_info, input.set_damaged,
                     input.set_damaged_mob);
      if (!outcome.Allows(hit.damage)) {
        continue;
      }
      rand_.set_mob_damage_rand(trial);
      replay.verdict = HitReplayVerdict::kMatched;
      replay.missed = outcome.missed;
      replay.guard = outcome.guard;
      replay.add_evasion_rolled = outcome.add_evasion_rolled;
      replay.expected = hit.damage;
      replay.meso_guard_reduce = resynced.meso_guard_reduce;
      replay.resync_randoms = static_cast<int32_t>(skipped);
      split(outcome, resynced);
      util::LogWarn("[Damage] {} ({}) mob damage stream resynced by {} randoms",
                    input.character_name, input.character_id, skipped);
      break;
    }
  }
  if (replay.verdict == HitReplayVerdict::kMismatched) {
    LogMismatch(input, replay);
  }
  return replay;
}

void MobHitReplay::LogMismatch(const MobHitInput& input,
                               const HitReplay& replay) const {
  const HitRequest& hit = *input.hit;
  const std::array<uint32_t, 3> state = rand_.mob_damage_rand().state();
  util::LogWarn(
      "[Damage] {} ({}) hit by mob {} ({}) attack {}: client {}, server {} "
      "(rand {:08X}, +0x104 at {:08X} {:08X} {:08X}, level {} pdd {} mdd {} "
      "eva {} / {})",
      input.character_name, input.character_id, hit.template_id, hit.mob_id,
      hit.attack_index, hit.damage,
      replay.missed ? std::string("a miss") : std::to_string(replay.expected),
      hit.rand, state[0], state[1], state[2], input.user.level, input.user.pdd,
      input.user.mdd, input.user.eva_physical, input.user.eva_magic);
}

}  // namespace lonems::game::combat
