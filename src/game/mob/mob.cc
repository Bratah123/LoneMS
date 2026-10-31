#include "game/mob/mob.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/combat/calc_damage_pvm.h"
#include "game/constants/mob_skill_constants.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "net/packet.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

namespace {

// CMob::Init sub_AE3090 reads one more u8 after the move action for these
constexpr std::array kExtraMoveActionTemplates = {8910000, 8910100, 9990033};

// CMob::Init move action is (action << 1) | facing. Stand is action 2
constexpr uint8_t kMobStandAction = 2;

uint8_t StandMoveAction(const bool flip) {
  return static_cast<uint8_t>((kMobStandAction << 1) | (flip ? 0 : 1));
}

// CMob::OnHPIndicator 0xAE90E0 stores the u8 as a percent of the gauge
constexpr int64_t kHpPercentFull = 100;

// MobStat::DecodeTemporary 0xD29020 expires a block at now + 500 * t
constexpr int64_t kMobStatTimeUnitMillis = 500;

bool HasAppearOption(const MobAppearType appear) {
  return appear == MobAppearType::kRevived || static_cast<int8_t>(appear) >= 0;
}

// CMob::ApplyControl 0xAB69E0 priority is |dx| / 10 + |dy| / 3
constexpr int32_t kControlPriorityXDivisor = 10;
constexpr int32_t kControlPriorityYDivisor = 3;
// CMob::ApplyControl 0xAB69E0 adds 100 while the user's action is 18 or 19
constexpr int32_t kControlPriorityDeadPenalty = 100;

void EncodeBurnedInfo(net::OutPacket& packet, const BurnedInfo& burn,
                      const MobStatClock::time_point now) {
  const int64_t remain =
      std::chrono::duration_cast<std::chrono::milliseconds>(burn.end - now)
          .count();
  packet.Encode4(burn.character_id);
  packet.Encode4(static_cast<uint32_t>(burn.skill_id));
  packet.Encode4(static_cast<uint32_t>(burn.damage));
  packet.Encode4(static_cast<uint32_t>(burn.interval));
  packet.Encode4(static_cast<uint32_t>(
      std::clamp<int64_t>(remain, 0, std::numeric_limits<int32_t>::max())));
  packet.Encode4(static_cast<uint32_t>(burn.dot_animation));
  packet.Encode4(static_cast<uint32_t>(burn.dot_count));
  packet.Encode4(static_cast<uint32_t>(burn.super_pos));
  packet.Encode4(static_cast<uint32_t>(burn.attack_delay));
  packet.Encode4(static_cast<uint32_t>(burn.unknown_burned_44));
}

void EncodeTrailerValue(net::OutPacket& packet, const layout::Width width,
                        const int32_t value) {
  switch (width) {
    case layout::Width::kU8:
      packet.Encode1(static_cast<uint8_t>(value));
      return;
    case layout::Width::kU16:
      packet.Encode2(static_cast<uint16_t>(value));
      return;
    case layout::Width::kU32:
      packet.Encode4(static_cast<uint32_t>(value));
      return;
  }
}

}  // namespace

Mob::Mob(const wz::MobTemplate& mob_template, const MobSpawn& spawn,
         const uint32_t gen_index)
    : template_(&mob_template),
      hp_(max_hp()),
      gen_index_(gen_index),
      mp_(mob_template.max_mp()),
      x_(spawn.x),
      y_(spawn.y),
      foothold_(spawn.foothold),
      home_foothold_(spawn.foothold),
      move_action_(StandMoveAction(spawn.flip)) {}

Mob::~Mob() = default;
Mob::Mob(Mob&& other) noexcept = default;
Mob& Mob::operator=(Mob&& other) noexcept = default;

Mob::MobStatusBox& Mob::EnsureStatus() {
  if (status_ == nullptr) {
    status_ = std::make_unique<MobStatusBox>();
  }
  return *status_;
}

Mob::MobCombatBox& Mob::EnsureCombat() {
  if (combat_ == nullptr) {
    combat_ = std::make_unique<MobCombatBox>();
  }
  return *combat_;
}

int32_t Mob::template_id() const { return template_->template_id(); }

void Mob::set_link_team(const std::string_view team) {
  if (status_ == nullptr && team.empty()) {
    return;
  }
  EnsureStatus().link_team = team;
}

const MobSkillState& Mob::skill_state() const {
  static const MobSkillState kEmpty{};
  return combat_ != nullptr ? combat_->skill_state : kEmpty;
}

MobSkillState& Mob::mutable_skill_state() {
  return EnsureCombat().skill_state;
}

void Mob::SetController(const uint32_t character_id) {
  controller_ = character_id;
  ++ctrl_sn_;
  if (combat_ != nullptr) {
    combat_->skill_state.ClearPending();
  }
}

std::optional<int32_t> Mob::GetClientMp(const uint32_t character_id) const {
  if (has_inline_client_mp_ && inline_client_mp_.character_id == character_id) {
    return inline_client_mp_.mp;
  }
  if (combat_ != nullptr) {
    if (const auto* const found = std::ranges::find(
            combat_->client_mps, character_id, &ClientMp::character_id);
        found != combat_->client_mps.end()) {
      return found->mp;
    }
    if (combat_->client_mp_overflow) {
      return std::nullopt;
    }
  }
  // CMob::Init 0xAE4762 starts every viewer's copy at 0
  return 0;
}

void Mob::SetClientMp(const uint32_t character_id, const int32_t mp) {
  if (has_inline_client_mp_ && inline_client_mp_.character_id == character_id) {
    inline_client_mp_.mp = mp;
    return;
  }
  if (combat_ != nullptr) {
    if (auto* const found = std::ranges::find(combat_->client_mps, character_id,
                                              &ClientMp::character_id);
        found != combat_->client_mps.end()) {
      found->mp = mp;
      return;
    }
  }
  if (!has_inline_client_mp_) {
    inline_client_mp_ = ClientMp{.character_id = character_id, .mp = mp};
    has_inline_client_mp_ = true;
    return;
  }
  MobCombatBox& combat = EnsureCombat();
  if (combat.client_mps.try_push_back(
          ClientMp{.character_id = character_id, .mp = mp}) == nullptr) {
    combat.client_mp_overflow = true;
  }
}

void Mob::ForgetClientMp(const uint32_t character_id) {
  if (has_inline_client_mp_ && inline_client_mp_.character_id == character_id) {
    if (combat_ != nullptr && !combat_->client_mps.empty()) {
      inline_client_mp_ = combat_->client_mps.back();
      combat_->client_mps.pop_back();
    } else {
      has_inline_client_mp_ = false;
    }
    return;
  }
  if (combat_ == nullptr) {
    return;
  }
  if (auto* const found = std::ranges::find(combat_->client_mps, character_id,
                                            &ClientMp::character_id);
      found != combat_->client_mps.end()) {
    *found = combat_->client_mps.back();
    combat_->client_mps.pop_back();
  }
}

void Mob::set_behavior(std::unique_ptr<MobBehavior> behavior) {
  behavior_ = std::move(behavior);
}

std::unique_ptr<MobBehavior> Mob::TakeBehavior() {
  return std::move(behavior_);
}

void Mob::set_summoner(const uint32_t summoner, const bool link_hp) {
  summoner_ = summoner;
  link_hp_target_ = link_hp ? summoner : 0;
}

void Mob::StartRemoveTimer(const MobStatClock::time_point spawned) {
  if (const int32_t seconds = template_->remove_after(); seconds > 0) {
    remove_at_ = spawned + std::chrono::seconds(seconds);
    remove_leave_ = MobLeaveType::kDie;
  }
  if (const int32_t seconds = template_->self_destruction_remove_after();
      template_->has_self_destruction() && seconds > 0 &&
      spawned + std::chrono::seconds(seconds) < remove_at_) {
    remove_at_ = spawned + std::chrono::seconds(seconds);
    remove_leave_ = MobLeaveType::kSelfDestruct;
  }
}

MobStatClock::time_point Mob::next_deadline() const {
  MobStatClock::time_point deadline = std::min(next_mp_regen_, remove_at_);
  if (combat_ != nullptr) {
    deadline = std::min(deadline, combat_->skill_state.pending_deadline());
  }
  if (status_ != nullptr) {
    for (const MobTemporaryStatEntry& entry : status_->temporary_stats) {
      deadline = std::min(deadline, entry.expire);
    }
  }
  if (behavior_ != nullptr) {
    deadline = std::min(deadline, behavior_->wake_at());
  }
  return deadline;
}

int64_t Mob::Heal(const int64_t amount) {
  if (dead_ || amount <= 0) {
    return 0;
  }
  const int64_t healed = std::min(amount, max_hp() - hp_);
  hp_ += std::max<int64_t>(healed, 0);
  return std::max<int64_t>(healed, 0);
}

bool Mob::UseMp(const int32_t amount, const MobStatClock::time_point now) {
  if (amount < 0 || amount > mp_) {
    return false;
  }
  DrainMp(amount, now);
  return true;
}

void Mob::DrainMp(const int32_t amount, const MobStatClock::time_point now) {
  if (amount <= 0) {
    return;
  }
  mp_ = std::max(mp_ - amount, 0);
  if (mp_ < template_->max_mp() && template_->mp_recovery() > 0 &&
      next_mp_regen_ == MobStatClock::time_point::max()) {
    next_mp_regen_ = now + constants::kMobMpRecoveryInterval;
  }
}

bool Mob::RegenMp(const MobStatClock::time_point now) {
  if (now < next_mp_regen_) {
    return false;
  }
  const int32_t before = mp_;
  mp_ = std::min(mp_ + template_->mp_recovery(), template_->max_mp());
  next_mp_regen_ = mp_ < template_->max_mp() && template_->mp_recovery() > 0
                       ? now + constants::kMobMpRecoveryInterval
                       : MobStatClock::time_point::max();
  return mp_ != before;
}

MobStatFlags Mob::ResetTemporaryStat(const MobStatFlags& flags) {
  if (status_ == nullptr) {
    return {};
  }
  MobStatFlags reset;
  size_t kept = 0;
  for (size_t index = 0; index < status_->temporary_stats.size(); ++index) {
    const MobTemporaryStatEntry& entry = status_->temporary_stats[index];
    if (flags.Test(entry.stat)) {
      status_->temporary_flags.Reset(entry.stat);
      reset.Set(entry.stat);
      ClearTrailerData(entry.stat);
    } else {
      if (kept != index) {
        status_->temporary_stats[kept] = entry;
      }
      ++kept;
    }
  }
  status_->temporary_stats.resize(kept);
  if (!reset.IsEmpty()) {
    ++calc_damage_stat_index_;
  }
  return reset;
}

int64_t Mob::max_hp() const {
  return template_->final_max_hp() > 0 ? template_->final_max_hp()
                                       : template_->max_hp();
}

int32_t Mob::client_max_hp() const {
  return util::ClampToInt32(template_->max_hp());
}

int32_t Mob::client_hp() const {
  // CMob::Init takes hp * 100 / GetMaxHP as the bar, so scale to that max
  const int64_t scaled =
      max_hp() > 0
          ? static_cast<int64_t>(static_cast<double>(hp_) * client_max_hp() /
                                 static_cast<double>(max_hp()))
          : 0;
  return util::ClampToInt32(scaled);
}

uint8_t Mob::hp_percent() const {
  const int64_t max = max_hp();
  if (max <= 0 || hp_ <= 0) {
    return 0;
  }
  return static_cast<uint8_t>(
      std::clamp<int64_t>(hp_ * kHpPercentFull / max, 1, kHpPercentFull));
}

DamageResult Mob::Damage(const uint32_t attacker, const int64_t amount) {
  if (dead_ || amount <= 0) {
    return DamageResult{.dealt = 0, .killed = false, .hp_after = hp_};
  }
  const int64_t dealt = std::min(amount, hp_);
  hp_ -= dealt;
  if (overflow_damage_log_ != nullptr) {
    auto* const entry = std::ranges::find(*overflow_damage_log_, attacker,
                                          &DamageLogEntry::character_id);
    if (entry != overflow_damage_log_->end()) {
      entry->damage += dealt;
    } else if (overflow_damage_log_->try_push_back(DamageLogEntry{
                   .character_id = attacker, .damage = dealt}) == nullptr) {
      unlogged_damage_ += dealt;
    }
  } else {
    auto* const entry = std::ranges::find(inline_damage_log_, attacker,
                                          &DamageLogEntry::character_id);
    if (entry != inline_damage_log_.end()) {
      entry->damage += dealt;
    } else if (inline_damage_log_.try_push_back(DamageLogEntry{
                   .character_id = attacker, .damage = dealt}) == nullptr) {
      overflow_damage_log_ = std::make_unique<OverflowDamageLog>();
      for (const DamageLogEntry& existing : inline_damage_log_) {
        overflow_damage_log_->push_back(existing);
      }
      inline_damage_log_.clear();
      overflow_damage_log_->push_back(
          DamageLogEntry{.character_id = attacker, .damage = dealt});
    }
  }
  const bool killed = hp_ == 0;
  dead_ = killed;
  return DamageResult{.dealt = dealt, .killed = killed, .hp_after = hp_};
}

void Mob::OnMove(const int16_t x, const int16_t y, const uint8_t move_action,
                 const int16_t foothold) {
  x_ = x;
  y_ = y;
  move_action_ = move_action;
  foothold_ = foothold;
}

void Mob::EncodeEnterData(net::OutPacket& packet) const {
  packet.Encode1(0);  // sealed_instead_of_dead
  packet.Encode4(object_id_);
  EncodeStatData(packet);
}

void Mob::EncodeStatData(net::OutPacket& packet) const {
  packet.Encode1(calc_damage_stat_index_);
  packet.Encode4(static_cast<uint32_t>(template_id()));
  packet.Encode1(0);  // has_forced_stat
  EncodeTemporary(packet);
}

void Mob::EncodeTemporary(net::OutPacket& packet) const {
  if (!has_temporary_stat()) {
    MobStatFlags{}.Encode(packet);
    return;
  }
  EncodeTemporary(packet, status_->temporary_flags, MobStatClock::now());
}

void Mob::EncodeTemporary(net::OutPacket& packet, const MobStatFlags& flags,
                          const MobStatClock::time_point now) const {
  flags.Encode(packet);
  if (flags.IsEmpty()) {
    return;
  }
  for (size_t bit = 0; bit < static_cast<size_t>(layout::kFirstTrailerOnly);
       ++bit) {
    const auto stat = static_cast<MobStatFlag>(bit);
    if (!flags.Test(stat)) {
      continue;
    }
    const MobTemporaryStatEntry* entry = GetTemporaryStat(stat);
    const int64_t remain =
        entry == nullptr
            ? 0
            : std::chrono::duration_cast<std::chrono::milliseconds>(
                  entry->expire - now)
                  .count();
    packet.Encode4(static_cast<uint32_t>(entry != nullptr ? entry->value : 0));
    packet.Encode4(static_cast<uint32_t>(entry != nullptr ? entry->reason : 0));
    packet.Encode2(static_cast<uint16_t>(
        std::clamp<int64_t>(remain / kMobStatTimeUnitMillis, 0,
                            std::numeric_limits<int16_t>::max())));
  }
  constexpr std::array<int32_t, layout::kMaxMobStatExtras> kNoExtra{};
  for (const layout::TrailerStep& step : layout::kTrailerSteps) {
    const bool has_stat = flags.Test(step.stat);
    if (!has_stat && !flags.Test(step.also)) {
      continue;
    }
    const MobTemporaryStatEntry* entry =
        GetTemporaryStat(has_stat ? step.stat : step.also);
    const std::span<const int32_t> extra =
        std::span(entry != nullptr ? entry->extra : kNoExtra).first(step.count);
    switch (step.kind) {
      case layout::TrailerKind::kExtras:
        for (size_t index = 0; index < extra.size(); ++index) {
          EncodeTrailerValue(packet, step.widths[index], extra[index]);
        }
        break;
      case layout::TrailerKind::kCounter:
        packet.Encode4(static_cast<uint32_t>(counter_prob()));
        packet.Encode4(static_cast<uint32_t>(aggro_rank()));
        break;
      case layout::TrailerKind::kFlaggedExtras: {
        const bool set = std::ranges::any_of(
            extra, [](const int32_t value) { return value != 0; });
        packet.Encode1(set ? 1 : 0);
        for (size_t index = 0; set && index < extra.size(); ++index) {
          EncodeTrailerValue(packet, step.widths[index], extra[index]);
        }
        break;
      }
      case layout::TrailerKind::kBurned: {
        // DecodeTemporary 0xD2A14A stores the count as MobStat +692
        const std::span<const BurnedInfo> burns = burned_infos();
        packet.Encode1(static_cast<uint8_t>(burns.size()));
        for (const BurnedInfo& burn : burns) {
          EncodeBurnedInfo(packet, burn, now);
        }
        break;
      }
      case layout::TrailerKind::kString:
        packet.EncodeStr(link_team());
        break;
    }
  }
}

bool IsSupportedMobTemporaryStat(const MobStatFlag stat) {
  return static_cast<size_t>(stat) < kMobStatFlagCount &&
         !std::ranges::contains(layout::kUnsupported, stat);
}

bool HasMovementAffectingMobStat(const MobStatFlags& flags) {
  return std::ranges::any_of(
      kMovementAffectingMobStats,
      [&](const MobStatFlag stat) { return flags.Test(stat); });
}

const MobTemporaryStatEntry* Mob::GetTemporaryStat(
    const MobStatFlag stat) const {
  const std::span<const MobTemporaryStatEntry> stats = temporary_stats();
  const auto found =
      std::ranges::find(stats, stat, &MobTemporaryStatEntry::stat);
  return found == stats.end() ? nullptr : &*found;
}

MobStatFlags Mob::SetTemporaryStat(
    const std::span<const MobTemporaryStatEntry> entries) {
  MobStatFlags changed;
  for (const MobTemporaryStatEntry& entry : entries) {
    if (!IsSupportedMobTemporaryStat(entry.stat)) {
      util::LogWarn("[Mob] the server does not write stat {}'s trailer",
                    static_cast<int>(entry.stat));
      continue;
    }
    MobStatusBox& status = EnsureStatus();
    auto* const found = std::ranges::find(status.temporary_stats, entry.stat,
                                          &MobTemporaryStatEntry::stat);
    if (found != status.temporary_stats.end()) {
      *found = entry;
    } else if (status.temporary_stats.try_push_back(entry) == nullptr) {
      continue;
    }
    status.temporary_flags.Set(entry.stat);
    changed.Set(entry.stat);
  }
  if (!changed.IsEmpty()) {
    ++calc_damage_stat_index_;
  }
  return changed;
}

MobStatFlags Mob::ResetExpiredTemporaryStats(
    const MobStatClock::time_point now) {
  if (status_ == nullptr) {
    return {};
  }
  MobStatFlags reset;
  size_t kept = 0;
  for (size_t index = 0; index < status_->temporary_stats.size(); ++index) {
    const MobTemporaryStatEntry& entry = status_->temporary_stats[index];
    if (entry.expire <= now) {
      status_->temporary_flags.Reset(entry.stat);
      reset.Set(entry.stat);
      ClearTrailerData(entry.stat);
    } else {
      if (kept != index) {
        status_->temporary_stats[kept] = entry;
      }
      ++kept;
    }
  }
  status_->temporary_stats.resize(kept);
  if (!reset.IsEmpty()) {
    ++calc_damage_stat_index_;
  }
  return reset;
}

MobStatFlags Mob::SetBurned(const BurnedInfo& burn) {
  MobStatusBox& status = EnsureStatus();
  auto* const same = std::ranges::find_if(
      status.burned_infos, [&burn](const BurnedInfo& info) {
        return info.character_id == burn.character_id &&
               info.skill_id == burn.skill_id;
      });
  if (same != status.burned_infos.end()) {
    *same = burn;
  } else if (status.burned_infos.try_push_back(burn) == nullptr) {
    return {};
  }
  status.total_dot_count = static_cast<int32_t>(status.burned_infos.size());
  MobTemporaryStatEntry entry{.stat = MobStatFlag::kBurned,
                              .value = 0,
                              .reason = 0,
                              .expire = burn.end,
                              .extra = {}};
  for (const BurnedInfo& info : status.burned_infos) {
    entry.expire = std::max(entry.expire, info.end);
  }
  return SetTemporaryStat(std::span(&entry, 1));
}

void Mob::ClearTrailerData(const MobStatFlag stat) {
  if (status_ == nullptr) {
    return;
  }
  if (stat == MobStatFlag::kBurned) {
    status_->burned_infos.clear();
    status_->total_dot_count = 0;
  } else if (stat == MobStatFlag::kLinkTeam) {
    status_->link_team = {};
  }
}

void Mob::SetElite(const int32_t grade, const std::span<const int32_t> skills,
                   const EliteType type) {
  const int32_t clamped = std::max(grade, kNotElite);
  if (combat_ == nullptr && clamped == kNotElite && skills.empty() &&
      type == EliteType::kNone) {
    return;
  }
  MobCombatBox& combat = EnsureCombat();
  combat.elite_grade = clamped;
  combat.elite_skills.assign(skills.begin(), skills.end());
  combat.elite_type = type;
}

bool Mob::IsBossMob() const {
  return IsBossTemplate(*template_) || elite_type() > EliteType::kNone;
}

bool IsBossTemplate(const wz::MobTemplate& mob_template) {
  return mob_template.boss() != 0 ||
         mob_template.template_id() == kForcedBossMobId;
}

const wz::MobDamageModification* FindDamageModification(
    const wz::MobTemplate& mob_template, const int32_t job) {
  return FindDamageModification(mob_template.damage_modifications(), job);
}

const wz::MobDamageModification* FindDamageModification(
    const std::span<const wz::MobDamageModification> rules, const int32_t job) {
  const int32_t category = combat::GetJobCategory(job);
  for (const wz::MobDamageModification& rule : rules) {
    if (rule.job_categories.empty() ||
        std::ranges::contains(rule.job_categories, category)) {
      return &rule;
    }
  }
  return nullptr;
}

bool IsInMobZone(const Mob& mob, const int32_t x, const int32_t y) {
  const int32_t zone = mob.current_zone_data_type();
  const std::span<const wz::MobZoneRect> zones = mob.mob_template().mob_zones();
  if (zone <= 0 || static_cast<size_t>(zone) > zones.size()) {
    return false;
  }
  const wz::MobZoneRect& rect = zones[static_cast<size_t>(zone) - 1];
  const int32_t left = rect.lt_x + mob.x();
  const int32_t top = rect.lt_y + mob.y();
  const int32_t right = rect.rb_x + mob.x();
  const int32_t bottom = rect.rb_y + mob.y();
  return left < right && top < bottom && x >= left && x < right && y >= top &&
         y < bottom;
}

// bFirstAttack or elite type above 0. bPickUpDrop has no v162.4 Mob.wz key
bool SendsApplyControl(const Mob& mob) {
  return mob.mob_template().first_attack() != 0 ||
         static_cast<int32_t>(mob.elite_type()) > 0;
}

int32_t GetMobControlPriority(const Mob& mob, const int32_t user_x,
                              const int32_t user_y, const bool user_dead) {
  const int32_t priority =
      (std::abs(user_x - mob.x()) / kControlPriorityXDivisor) +
      (std::abs(user_y - mob.y()) / kControlPriorityYDivisor);
  return user_dead ? priority + kControlPriorityDeadPenalty : priority;
}

void Mob::EncodeInitData(net::OutPacket& packet,
                         const MobAppearType appear) const {
  packet.Encode2(static_cast<uint16_t>(x_));
  packet.Encode2(static_cast<uint16_t>(y_));
  packet.Encode1(move_action_);
  if (std::ranges::contains(kExtraMoveActionTemplates, template_id())) {
    packet.Encode1(0);  // unknown_extra_move_action
  }
  packet.Encode2(static_cast<uint16_t>(foothold_));
  packet.Encode2(static_cast<uint16_t>(home_foothold_));
  packet.Encode1(static_cast<uint8_t>(appear));
  if (HasAppearOption(appear)) {
    packet.Encode4(static_cast<uint32_t>(appear_option_));
  }
  packet.Encode1(kNoCarnivalTeam);
  packet.Encode4(static_cast<uint32_t>(client_hp()));
  packet.Encode4(0);  // effect_item_id
  if (template_->has_patrol()) {
    const int32_t range = template_->patrol_scope();
    packet.Encode4(static_cast<uint32_t>(x_ - range));
    packet.Encode4(static_cast<uint32_t>(x_ + range));
    packet.Encode4(static_cast<uint32_t>(template_->patrol_detect_x()));
    packet.Encode4(static_cast<uint32_t>(template_->patrol_sense_x()));
  }
  packet.Encode4(0);  // phase
  packet.Encode4(static_cast<uint32_t>(current_zone_data_type_));
  packet.Encode4(0);  // ref_image_mob_id
  packet.Encode4(0);  // wander_left
  packet.Encode1(0);  // has_life_release_owner
  packet.Encode4(static_cast<uint32_t>(kNoAfterAttack));
  packet.Encode4(0);  // after_attack_action
  packet.Encode1(0);  // after_attack_left
  packet.Encode4(0);  // unknown_timed_values count
  const int32_t grade = elite_grade();
  packet.Encode4(static_cast<uint32_t>(grade));
  if (grade != kNotElite) {
    const std::span<const int32_t> skills = elite_skills();
    packet.Encode4(static_cast<uint32_t>(skills.size()));
    for (const int32_t skill : skills) {
      packet.Encode4(static_cast<uint32_t>(skill));
    }
    packet.Encode4(static_cast<uint32_t>(elite_type()));
  }
  packet.Encode1(0);  // has_shooting_mob_stat
  packet.Encode4(0);  // unknown_team_1804
}

}  // namespace lonems::game::mob
