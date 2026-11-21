#include "game/combat/summoned_damage_replay.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "game/character/character_data.h"
#include "game/combat/calc_damage/attack_post_step.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/calc_damage/calc_damage_summon.h"
#include "game/combat/damage_replay.h"
#include "game/constants/skill/combat_constants.h"
#include "game/constants/skill/summoned_constants.h"
#include "game/skill/explorer/warrior/spearman.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

namespace {

using summoned::AssistType;

// TryDoingAttack 0xD55C80 a6 nAIType: 0 is a summon's own attack, 1 its die
constexpr int32_t kOwnAttackAiType = 0;
constexpr int32_t kDieAiType = 1;
// get_weapon_mastery_for_wt gets no skill from PDamageForSvM 0xD2B5AC
constexpr int32_t kNoMasterySkill = 0;
// SecondaryStat::GetPAD 0xD0C610: bShieldEquiped 0 from PDamageForSvM 0xD2B272
constexpr bool kSummonedShieldEquipped = false;
// The most SG-88 key taps the replay tries, a turbo key in its 2790 ms
constexpr int32_t kGiantRobotMaxChargeTaps = 60;
// 0x1505FD8 sets +0xBC1C to 1 on a siege key press, which SG-88 inherits
constexpr int32_t kSiegeKeyCharge = 1;

bool IsManualSummonedAttack(const summoned::Summoned& summoned) {
  return summoned.type().assist_type == AssistType::kAttackManual;
}

// TryDoingAttackManual 0xD5B905 adds CUserLocal+0xBC1C percent to the rate
int32_t GetChargedSummonedRate(const int32_t rate, const int32_t charge) {
  return rate + (rate * charge / util::kPercent32);
}

// CSummoned::Update 0xD63A60 sends every die attack by TryDoingAttack(1)
bool IsReplayedDieAttack(const summoned::Summoned& summoned,
                         const summoned::SummonedAttackRequest& request) {
  return summoned.die_attack_taken() &&
         request.action == constants::kDieAttackAction &&
         IsSelfDestructSummonedSkill(summoned.skill_id());
}

// TryDoingTaslaCoilAttack 0xD5D830: the holder's PDamageForSvM per target
bool IsTeslaTriangleAttack(const summoned::Summoned& summoned,
                           const summoned::SummonedAttackRequest& request) {
  return request.has_tesla_family &&
         summoned.skill_id() ==
             skill::SkillIdValue(skill::SkillId::kMechanic3RockNShock);
}

// The attacks whose sender has no unported input
bool IsReplayedSummonedAttack(const summoned::Summoned& summoned,
                              const summoned::SummonedAttackRequest& request,
                              const int32_t shock_skill) {
  if (IsReplayedDieAttack(summoned, request) ||
      IsTeslaTriangleAttack(summoned, request)) {
    return true;
  }
  const AssistType assist = summoned.type().assist_type;
  if (assist == AssistType::kAttackEx) {
    return summoned::IsTargetMobAttackSummonedSkill(summoned.skill_id());
  }
  if (assist == AssistType::kAttackManual) {
    return !IsBMageSummonedDeathSkill(summoned.skill_id());
  }
  const bool shock = assist == AssistType::kHeal && shock_skill != 0;
  if (assist != AssistType::kAttack && !shock) {
    return false;
  }
  return !IsFlameElementalSummonedSkill(summoned.skill_id());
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

std::span<const CalcDamageRandoms> TargetBlocks(
    const std::span<const CalcDamageRandoms> blocks, const size_t index,
    const size_t lines) {
  const size_t first = index * lines;
  if (first + lines > blocks.size()) {
    return {};
  }
  return blocks.subspan(first, lines);
}

std::string FormatSummonedLines(const std::span<const int32_t> lines) {
  std::string text;
  for (const int32_t line : lines) {
    if (!text.empty()) {
      text += ' ';
    }
    text += std::to_string(line);
  }
  return text;
}

}  // namespace

bool DrawsSummonedCalcDamage(const int32_t skill_id,
                             const AssistType assist_type) {
  return assist_type != AssistType::kAttackJaguar &&
         !DrawsOwnerCalcDamage(skill_id) &&
         !IsFlameElementalSummonedSkill(skill_id) &&
         !GetSummonedDirectLine(skill_id, 0).has_value();
}

bool DrawsOwnerCalcDamage(const int32_t summoned_skill_id) {
  return summoned::IsWildHunterSummonJaguar(summoned_skill_id) ||
         IsBMageSummonedDeathSkill(summoned_skill_id);
}

AttackRequest MakeOwnerStreamAttackRequest(
    const summoned::SummonedAttackRequest& request, const uint8_t skill_level,
    const AttackType type) {
  static_assert(summoned::kMaxSummonedAttackTargets <= kMaxAttackTargets &&
                summoned::kMaxSummonedAttackHits <= kMaxAttackHits);
  AttackRequest attack;
  attack.type = type;
  attack.target_count = request.target_count;
  attack.hit_count = request.hit_count;
  attack.skill_id = request.skill_id;
  attack.skill_level = skill_level;
  attack.action = request.action;
  attack.left = request.left;
  attack.update_time = request.update_time;
  attack.has_user_position = true;
  attack.user_x = request.user_x;
  attack.user_y = request.user_y;
  for (size_t index = 0; index < request.target_count; ++index) {
    const summoned::SummonedAttackTarget& sent = request.targets[index];
    AttackTarget& target = attack.targets[index];
    target.mob_id = sent.mob_id;
    target.hit_action = sent.hit_action;
    target.foreground_action = sent.lifting;
    target.alone = sent.alone;
    target.force_action = sent.fore_action;
    target.frame_index = sent.frame_index;
    target.template_id = sent.template_id;
    target.calc_damage_stat_index = sent.calc_damage_stat_index;
    target.x = sent.mob_x;
    target.y = sent.mob_y;
    target.delay = sent.delay;
    std::copy_n(sent.damage.begin(), request.hit_count, target.damage.begin());
    target.up_down_y_range = sent.up_down_y_range;
  }
  return attack;
}

SummonedReplayInput MakeSummonedReplayInput(
    const ReplaySession& session, const character::CharacterData& character,
    const stat::BasicStat& basic, const stat::SecondaryStat& secondary,
    const stat::PassiveSkillData& psd, const stat::TemporaryStats& temporary,
    const CalcDamageSkillSource& skills, const summoned::Summoned& summoned,
    const summoned::SummonedAttackRequest& request) {
  const int32_t skill_id = summoned.skill_id();
  const int32_t job = character.character_stat().job;
  const EquippedWeapon weapon = GetEquippedWeapon(character);
  SummonedReplayInput input;
  input.character_id = session.character_id;
  input.character_name = character.character_stat().character_name;
  input.request = &request;
  input.summoned_skill_id = skill_id;
  const bool die_attack = IsReplayedDieAttack(summoned, request);
  input.magic = IsMagicSummonedAttack(
      skill_id, die_attack ? kDieAiType : kOwnAttackAiType, job);
  // AttackToTargetMob 0xD5A156 and TryDoingAttackManual skip the 0x95C9F0 step
  input.upgrades_first_line =
      !IsTeslaTriangleAttack(summoned, request) &&
      !summoned::IsTargetMobAttackSummonedSkill(skill_id) &&
      !IsManualSummonedAttack(summoned);
  input.user = MakeCalcDamageUser(character, basic, secondary, psd, temporary,
                                  skill_id, weapon.weapon_type);
  input.user.skills = &skills;
  input.user.character_id = static_cast<int32_t>(session.character_id);
  input.user.party_id = session.party_id;
  FillStatToDamage(input.user, character, basic, secondary, temporary);
  if (session.skill_values != nullptr) {
    input.attack.dragon_fury = skill::GetDragonFury(*session.skill_values);
  }
  FillAttackTotals(input.user, character, basic, secondary, temporary,
                   summoned.bullet_id(), kSummonedShieldEquipped,
                   input.attack.dragon_fury);
  input.skill = MakeCalcDamageSkill(wz::SkillInfo::Get().GetSkill(skill_id),
                                    summoned.skill_level());
  if (IsManualSummonedAttack(summoned) &&
      skill_id ==
          skill::SkillIdValue(skill::SkillId::kMechanic4GiantRobotSg88)) {
    input.charge_step = input.skill.data.x();
    input.max_charge =
        kSiegeKeyCharge + (input.charge_step * kGiantRobotMaxChargeTaps);
  }
  input.attack.weapon_type = weapon.weapon_type;
  input.attack.star_force_class = session.star_force_class;
  input.attack.lines = request.hit_count;
  input.attack.mob_count = request.target_count;
  input.attack.mastery =
      GetWeaponMasteryForWT(skills, job, weapon.weapon_type,
                            GetSummonedMasteryAttackType(skill_id, job),
                            kNoMasterySkill, weapon.dual_dagger);
  input.magic_input = MakeMDamageInput(character, psd, skill_id);
  input.magic_input.weapon_item_id = weapon.weapon_id;
  input.basic = &basic;
  if (session.additional != nullptr) {
    input.equip_upgrade = &session.additional->equip_upgrade;
  }
  input.support = GetLiveInputSupport(basic);
  const int32_t shock_skill =
      skill::GetEvilEyeShockSkill(summoned.skill_id(), temporary);
  // get_summoned_attack_damage 0xCDE9D0 aiType 1: selfDestruction at +456
  const std::optional<int32_t> rate =
      die_attack
          ? std::optional<int32_t>(input.skill.data.self_destruction())
          : GetSummonedAttackDamage(skills, skill_id, summoned.attack_damage(),
                                    shock_skill, request.target_count);
  input.summoned = SummonedDamageInput{.damage_rate = rate.value_or(0),
                                       .lines = request.hit_count};
  input.direct_line = GetSummonedDirectLine(skill_id, summoned.attack_damage());
  if (input.support == CalcDamageSupport::kExact &&
      (!rate || !IsReplayedSummonedAttack(summoned, request, shock_skill))) {
    input.support = CalcDamageSupport::kSummonedAttack;
  }
  return input;
}

CalcDamageSupport GetSummonedReplaySupport(const SummonedReplayInput& input,
                                           const ReplayTarget& target) {
  if (input.support != CalcDamageSupport::kExact) {
    return input.support;
  }
  if (target.support != CalcDamageSupport::kExact) {
    return target.support;
  }
  if (target.index >= input.request->target_count ||
      !IsMobStatInStep(
          input.request->targets[target.index].calc_damage_stat_index,
          target)) {
    return CalcDamageSupport::kMobStatOutOfStep;
  }
  return GetCalcDamageInputSupport(input.user, input.skill, target.mob);
}

void ReplaySummonedTargetLines(const SummonedReplayInput& input,
                               const std::span<const CalcDamageRandoms> blocks,
                               const ReplayTarget& target,
                               const std::span<int32_t> out,
                               const int32_t guided_bullet_before) {
  CalcDamageMob mob;
  MDamageInput extra;
  MDamageInput base = input.magic_input;
  base.guided_bullet_before = guided_bullet_before;
  MakeReplayTargetInputs(target, base, input.basic, mob, extra);
  const wz::MobTemplate* mob_template =
      wz::MobInfo::Get().GetMobTemplate(mob.template_id);
  for (size_t line = 0; line < out.size(); ++line) {
    int32_t damage = 0;
    if (input.direct_line) {
      damage = *input.direct_line;
    } else if (line < blocks.size()) {
      damage = input.magic
                   ? MDamageForSvM(blocks[line], input.user, input.skill, mob,
                                   input.attack, extra, input.summoned)
                   : PDamageForSvM(blocks[line], input.user, input.skill, mob,
                                   input.attack, extra, input.summoned);
    }
    out[line] = mob_template == nullptr
                    ? damage
                    : ApplySummonedMobRules(*mob_template, mob.max_hp,
                                            input.summoned_skill_id, damage);
  }
  // CalcDamage_ApplyDamageByEquipUpgrade 0x95C9F0 at 0xD580C2: line 0, once
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const std::optional<uint8_t> group =
      items.FindDamageByEquipUpgrade(mob.template_id);
  if (out.empty() || !group || !input.upgrades_first_line) {
    return;
  }
  const std::optional<int32_t> count = input.equip_upgrade == nullptr
                                           ? std::nullopt
                                           : input.equip_upgrade->Find(*group);
  if (const std::optional<int32_t> upgraded = GetEquipUpgradeAttackLine(
          items.damage_by_equip_upgrades()[*group].attack, count, out[0])) {
    out[0] = *upgraded;
  }
}

void GetSummonedFallbackLineBounds(const SummonedReplayInput& input,
                                   const ReplayTarget& target,
                                   const int64_t max_damage,
                                   const std::span<int64_t> bounds) {
  // A fixed damageModification rule gives every line its value
  const int64_t bound = target.mob.job_fixed_damage
                            ? target.mob.job_fixed_damage_value
                            : max_damage;
  std::ranges::fill(bounds, bound);
  const wz::MobTemplate* mob_template =
      wz::MobInfo::Get().GetMobTemplate(target.mob.template_id);
  if (mob_template == nullptr || bounds.empty()) {
    return;
  }
  AttackPostStep step;
  step.fixed_damage = GetMobFixedDamage(*mob_template, target.mob.max_hp);
  step.vulnerable = IsVulnerableTo(*mob_template, input.summoned_skill_id);
  std::ranges::fill(bounds,
                    std::max<int64_t>(bound, GetForcedAttackLine(step)));
  // 0xD580C2 upgrades line 0 alone
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const std::optional<uint8_t> group =
      items.FindDamageByEquipUpgrade(target.mob.template_id);
  if (!group || !input.upgrades_first_line) {
    return;
  }
  step.equip_upgrade = items.damage_by_equip_upgrades()[*group].attack;
  if (input.equip_upgrade != nullptr) {
    step.equip_upgrade_count = input.equip_upgrade->Find(*group);
  }
  bounds[0] = std::max<int64_t>(bound, GetForcedAttackLine(step));
}

void SummonedDamageReplay::Seed(const std::array<uint32_t, 3>& seeds) {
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
}

void SummonedDamageReplay::DrawBlock(CalcDamageRandoms& randoms) {
  history_[history_next_] = calc_damage_.rand();
  history_next_ = (history_next_ + 1) % kHistory;
  history_size_ = std::min(history_size_ + 1, kHistory);
  calc_damage_.Draw(randoms);
  ++block_;
}

const Rand32& SummonedDamageReplay::HistoryAt(const size_t age) const {
  return history_[(history_next_ + kHistory - age) % kHistory];
}

void SummonedDamageReplay::Draw(const summoned::SummonedAttackRequest& request,
                                const bool draws_calc,
                                SummonedAttackDraws& out) {
  out.count = 0;
  out.lines = request.hit_count;
  out.before = calc_damage_.rand();
  out.first_block = block_;
  out.candidate_count = candidate_count_;
  std::copy_n(candidates_.begin(), candidate_count_,
              out.candidates_before.begin());
  if (!seeded_ || !draws_calc) {
    return;
  }
  out.count = std::min<size_t>(
      static_cast<size_t>(request.target_count) * request.hit_count,
      kMaxSummonedReplayBlocks);
  for (size_t index = 0; index < out.count; ++index) {
    DrawBlock(out.randoms[index]);
  }
  for (size_t candidate = 0; candidate < candidate_count_; ++candidate) {
    candidates_[candidate] = AdvanceBlocks(candidates_[candidate], out.count);
    candidate_blocks_[candidate] += out.count;
  }
}

bool SummonedDamageReplay::Match(
    const SummonedReplayInput& input,
    const std::span<const CalcDamageRandoms> blocks, const size_t lines,
    const std::span<const ReplayTarget* const> checks) {
  if (MatchSummonedLines(input, blocks, lines, checks)) {
    return true;
  }
  if (input.charge_step <= 0) {
    return false;
  }
  SummonedReplayInput charged = input;
  for (const int32_t start : {0, kSiegeKeyCharge}) {
    for (int32_t charge = start; charge <= input.max_charge;
         charge += input.charge_step) {
      if (charge == 0) {
        continue;
      }
      charged.summoned.damage_rate =
          GetChargedSummonedRate(input.summoned.damage_rate, charge);
      if (MatchSummonedLines(charged, blocks, lines, checks)) {
        return true;
      }
    }
  }
  return false;
}

bool SummonedDamageReplay::MatchSummonedLines(
    const SummonedReplayInput& input,
    const std::span<const CalcDamageRandoms> blocks, const size_t lines,
    const std::span<const ReplayTarget* const> checks) {
  return std::ranges::all_of(checks, [&](const ReplayTarget* target) {
    std::array<int32_t, summoned::kMaxSummonedAttackHits> computed{};
    const auto out = std::span(computed).first(lines);
    const std::span<const CalcDamageRandoms> own =
        TargetBlocks(blocks, target->index, lines);
    if (!input.direct_line && own.empty()) {
      return false;
    }
    ReplaySummonedTargetLines(input, own, *target, out);
    const auto sent =
        std::span(input.request->targets[target->index].damage).first(lines);
    if (std::ranges::equal(sent, out)) {
      return true;
    }
    if (input.guided_bullet_before == kGuidedBulletAsLive) {
      return false;
    }
    ReplaySummonedTargetLines(input, own, *target, out,
                              input.guided_bullet_before);
    return std::ranges::equal(sent, out);
  });
}

void SummonedDamageReplay::Search(
    const SummonedAttackDraws& draws, const SummonedReplayInput& input,
    const std::span<const ReplayTarget* const> checks) {
  candidate_count_ = 0;
  if (draws.count == 0 || checks.empty()) {
    return;
  }
  const size_t behind = std::min(constants::kDamageReplayBehindBlocks,
                                 history_size_ - draws.count);
  constexpr size_t kTapeBlocks = constants::kDamageReplayBehindBlocks +
                                 constants::kDamageReplayAheadBlocks +
                                 kMaxSummonedReplayBlocks;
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
      if (!Match(input, std::span(tape).subspan(first, draws.count),
                 draws.lines, checks)) {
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

SummonedAttackReplay SummonedDamageReplay::Resolve(
    const SummonedAttackDraws& draws, const SummonedReplayInput& input,
    const std::span<const ReplayTarget> targets,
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

SummonedAttackReplay SummonedDamageReplay::Replay(
    const SummonedAttackDraws& draws, const SummonedReplayInput& input,
    const std::span<const ReplayTarget> targets,
    const std::chrono::steady_clock::time_point now) {
  SummonedAttackReplay replay;
  std::array<const ReplayTarget*, summoned::kMaxSummonedAttackTargets>
      check_storage{};
  size_t check_count = 0;
  const bool drawn = draws.count != 0 || input.direct_line.has_value();
  for (const ReplayTarget& target : targets) {
    if (!drawn || check_count >= check_storage.size()) {
      continue;
    }
    const CalcDamageSupport support = GetSummonedReplaySupport(input, target);
    if (support != CalcDamageSupport::kExact) {
      if (replay.skipped == CalcDamageSupport::kExact) {
        replay.skipped = support;
      }
      LogNotReplayed(input, target, support, now);
      continue;
    }
    check_storage[check_count++] = &target;
  }
  if (check_count == 0) {
    return replay;
  }
  const std::span<const ReplayTarget* const> checks =
      std::span(check_storage).first(check_count);
  bool matched = Match(input, draws.blocks(), draws.lines, checks);
  // A summon with no CalcDamage call leaves the stream where it is
  if (input.direct_line) {
    if (!matched) {
      replay.verdict = ReplayVerdict::kMismatched;
      LogMismatches(draws, input, checks, replay);
      return replay;
    }
  } else if (matched) {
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
      util::LogWarn("[Damage] {} ({}) summon stream back in step at block {}",
                    input.character_name, input.character_id, block_);
      calc_damage_.set_in_step(true);
    }
  } else {
    std::array<CalcDamageRandoms, kMaxSummonedReplayBlocks> blocks{};
    const std::span<CalcDamageRandoms> candidate_blocks =
        std::span(blocks).first(draws.count);
    for (size_t candidate = 0;
         candidate < draws.candidate_count && candidate < candidate_count_;
         ++candidate) {
      FillBlocks(draws.candidates_before[candidate], candidate_blocks);
      if (!Match(input, candidate_blocks, draws.lines, checks)) {
        continue;
      }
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
      matched = true;
      candidate_count_ = 0;
      unmatched_attacks_ = 0;
      confirmations_needed_ = 0;
      replay.resync_blocks = offset;
      util::LogWarn(
          "[Damage] {} ({}) summon stream resynced by {} blocks, now at block "
          "{}",
          input.character_name, input.character_id, offset, block_);
      break;
    }
    if (!matched) {
      replay.verdict = ReplayVerdict::kMismatched;
      LogMismatches(draws, input, checks, replay);
      candidate_count_ = 0;
      ++unmatched_attacks_;
      if (unmatched_attacks_ >= constants::kDamageReplayLostAfter &&
          calc_damage_.in_step()) {
        calc_damage_.set_in_step(false);
        confirmations_needed_ = constants::kDamageReplayConfirmations;
        util::LogWarn(
            "[Damage] {} ({}) summon stream out of step after {} mismatched "
            "attacks",
            input.character_name, input.character_id, unmatched_attacks_);
      }
      if (now - last_search_ >= constants::kDamageReplaySearchInterval) {
        last_search_ = now;
        Search(draws, input, checks);
      }
      return replay;
    }
  }
  replay.verdict = ReplayVerdict::kMatched;
  for (const ReplayTarget* target : checks) {
    replay.matched[target->index] = true;
  }
  return replay;
}

void SummonedDamageReplay::LogMismatches(
    const SummonedAttackDraws& draws, const SummonedReplayInput& input,
    const std::span<const ReplayTarget* const> checks,
    SummonedAttackReplay& replay) const {
  const summoned::SummonedAttackRequest& request = *input.request;
  const std::array<uint32_t, 3> state = draws.before.state();
  std::array<int32_t, summoned::kMaxSummonedAttackHits> computed{};
  const auto out = std::span(computed).first(draws.lines);
  for (const ReplayTarget* check : checks) {
    ReplaySummonedTargetLines(
        input, TargetBlocks(draws.blocks(), check->index, draws.lines), *check,
        out);
    const summoned::SummonedAttackTarget& target =
        request.targets[check->index];
    const auto sent = std::span(target.damage).first(draws.lines);
    const auto differs = std::ranges::mismatch(sent, out);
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
        "[Damage] {} ({}) summon {} level {} attack {} mob {} ({}) line {}: "
        "client {}, server {}. Client [{}] server [{}], block {} (rand {:08X} "
        "{:08X} {:08X} at block {}, in step {}, mismatches {}, rate {}, "
        "magic {}, weapon type {} pad {} mad {} mastery {}, mob level {} eva "
        "{} statuses {})",
        input.character_name, input.character_id, input.summoned_skill_id,
        input.skill.level, request.skill_id, target.template_id, target.mob_id,
        line, *differs.in1, *differs.in2, FormatSummonedLines(sent),
        FormatSummonedLines(out),
        draws.first_block + check->index * draws.lines, state[0], state[1],
        state[2], draws.first_block, calc_damage_.in_step(),
        unmatched_attacks_ + 1, input.summoned.damage_rate, input.magic,
        input.attack.weapon_type, input.user.total_pad, input.user.total_mad,
        input.attack.mastery, check->mob.level, check->mob.eva,
        check->mob.statuses.size());
  }
}

void SummonedDamageReplay::LogNotReplayed(
    const SummonedReplayInput& input, const ReplayTarget& target,
    const CalcDamageSupport support,
    const std::chrono::steady_clock::time_point now) {
  uint32_t suppressed = 0;
  if (!TakeReplayLog(support_log_, now, suppressed)) {
    return;
  }
  util::LogDebug(
      "[Damage] Character {} summon {} target {} (mob {}) not replayed: {}, "
      "{} suppressed",
      input.character_id, input.summoned_skill_id, target.index,
      target.mob.template_id, CalcDamageSupportName(support), suppressed);
}

}  // namespace lonems::game::combat
