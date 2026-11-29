#include "game/mob/mob.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "game/constants/mob/mob_constants.h"
#include "game/constants/mob/mob_skill_constants.h"
#include "game/job/job.h"
#include "game/mob/escort.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_geometry.h"
#include "game/mob/mob_skill.h"
#include "game/skill/skill_id.h"
#include "net/packet.h"
#include "util/find.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"
#include "wz/wz_package.h"

namespace lonems::game::mob {

namespace {

// CMob::Init move action is (action << 1) | facing. Stand is action 2
constexpr uint8_t kMobStandAction = 2;
// CMob::RawAction2MoveAction 0xAA9DB0 -> default action for flying mobs
constexpr uint8_t kMobFlyAction = 6;

// CMob::DotDamageUpdate 0xAD4240 shows these burns apart from the multiplier
constexpr auto kUnmarkedBurnSkills = std::to_array<skill::SkillId>({
    skill::SkillId::kNightLordToxicVenom,
    skill::SkillId::kNightLordBleedDart,
    skill::SkillId::kShadowerToxicVenom,
    skill::SkillId::kDual5ToxicVenom,
    skill::SkillId::kHayato3MercilessBlade,
    skill::SkillId::kHayato4Bloodletter,
    skill::SkillId::kCommon2MercilessBlade,
    skill::SkillId::kBeastTamer3RaptorTalons,
});

// MobStat::SetFrom 0xD0FD10 keeps +152 when forced nSpeed is not positive
constexpr uint32_t kUseTemplateMobSpeed = 0;

uint8_t StandMoveAction(const bool flip) {
  return static_cast<uint8_t>((kMobStandAction << 1) | (flip ? 0 : 1));
}

[[nodiscard]] bool IsMobLifetimeStat(const MobStatFlag stat) {
  return stat == MobStatFlag::kLaser;
}

[[nodiscard]] int32_t NormalizeMobLaserAngle(const int64_t angle) {
  constexpr int64_t kFullTurn = constants::kMobLaserFullTurnDegrees;
  return static_cast<int32_t>(((angle % kFullTurn) + kFullTurn) % kFullTurn);
}

[[nodiscard]] int32_t MobLaserDirectionParity(const bool increasing) {
  return increasing ? constants::kMobLaserIncreasingParity
                    : constants::kMobLaserDecreasingParity;
}

// CMob::OnHPIndicator 0xAE90E0 stores the u8 as a percent of the gauge
constexpr int64_t kHpPercentFull = 100;

// MobStat::DecodeTemporary 0xD29020 expires a block at now + 500 * t
constexpr int64_t kMobStatTimeUnitMillis = 500;

constexpr uint8_t kFlaggedExtrasSet = 1;

bool HasAppearOption(const MobAppearType appear) {
  return appear == MobAppearType::kRevived || std::to_underlying(appear) >= 0;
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
      gen_index_(gen_index),
      x_(spawn.x),
      y_(spawn.y),
      move_action_(StandMoveAction(spawn.flip)),
      foothold_(spawn.foothold),
      home_foothold_(spawn.foothold),
      geometry_(FindMobGeometry(mob_template.template_id())),
      hp_(max_hp()),
      mp_(mob_template.max_mp()) {}

Mob::~Mob() = default;
Mob::Mob(Mob&& other) noexcept = default;
Mob& Mob::operator=(Mob&& other) noexcept = default;

int32_t Mob::template_id() const { return template_->template_id(); }

bool Mob::IsRefImgMobId(const int32_t id) const {
  return (ref_image_mob_id_ != 0 && ref_image_mob_id_ == id) ||
         template_->IsRefImgMobId(id);
}

void Mob::ApplyForcedStat(const wz::MobTemplate& mob_template) {
  template_ = &mob_template;
  has_forced_stat_ = true;
  hp_ = max_hp();
  mp_ = template_->max_mp();
  if (carried_spawn_hp_ > 0) {
    SetCarriedSpawnHp(carried_spawn_hp_);
  }
}

void Mob::SetCarriedSpawnHp(const int64_t hp) {
  if (hp <= 0) {
    return;
  }
  carried_spawn_hp_ = hp;
  hp_ = std::clamp<int64_t>(hp, 1, std::max<int64_t>(max_hp(), 1));
}

void Mob::SetOwnedTemplate(std::shared_ptr<const wz::MobTemplate> owned) {
  if (owned == nullptr) {
    return;
  }
  owned_template_ = std::move(owned);
  ApplyForcedStat(*owned_template_);
}

void Mob::SetController(const uint32_t character_id) {
  const uint32_t leaving_controller = controller_;
  const MobAttackChain leaving_chain = attack_chain_;
  ClearAttackChain();
  if (character_id != 0 && parked_attack_chain_controller_ == character_id) {
    attack_chain_ = parked_attack_chain_;
    ForgetParkedAttackChain(character_id);
  }
  if (leaving_controller != 0 && leaving_chain.queued != kNoMobChainStep) {
    parked_attack_chain_ = leaving_chain;
    parked_attack_chain_controller_ = leaving_controller;
  }
  controller_ = character_id;
  controller_pinned_until_ = {};
  ++ctrl_sn_;
  controller_move_sn_.reset();
  skill_state_.KeepCastingBarPendingOnly();
}

void Mob::ForgetParkedAttackChain(const uint32_t character_id) {
  if (parked_attack_chain_controller_ != character_id) {
    return;
  }
  parked_attack_chain_ = MobAttackChain{};
  parked_attack_chain_controller_ = 0;
}

std::optional<int32_t> Mob::GetClientMp(const uint32_t character_id) const {
  if (const ClientMp* found =
          util::FindPtr(client_mps_, character_id, &ClientMp::character_id)) {
    return found->mp;
  }
  // CMob::Init 0xAE4762 starts every viewer's copy at 0
  if (client_mp_overflow_) {
    return std::nullopt;
  }
  return 0;
}

void Mob::SetClientMp(const uint32_t character_id, const int32_t mp) {
  if (ClientMp* found =
          util::FindPtr(client_mps_, character_id, &ClientMp::character_id)) {
    found->mp = mp;
    return;
  }
  if (client_mps_.TryPush(ClientMp{.character_id = character_id, .mp = mp}) ==
      nullptr) {
    client_mp_overflow_ = true;
  }
}

void Mob::ForgetClientMp(const uint32_t character_id) {
  if (ClientMp* found =
          util::FindPtr(client_mps_, character_id, &ClientMp::character_id)) {
    client_mps_.EraseUnordered(found);
  }
}

void Mob::set_behavior(std::unique_ptr<MobBehavior> behavior) {
  behavior_ = std::move(behavior);
}

std::unique_ptr<MobBehavior> Mob::TakeBehavior() {
  return std::move(behavior_);
}

void Mob::SetEscort(std::unique_ptr<Escort> escort) {
  escort_ = std::move(escort);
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
  MobStatClock::time_point deadline =
      std::min({next_mp_regen_, next_hp_recovery_,
                skill_state_.pending_deadline(), remove_at_});
  for (const MobTemporaryStatEntry& entry : temporary_stats()) {
    deadline = std::min(deadline, entry.expire);
  }
  if (behavior_ != nullptr) {
    deadline = std::min(deadline, behavior_->wake_at());
  }
  deadline = std::min(deadline, casting_bar_.deadline());
  return std::min(deadline, next_burn_tick());
}

MobStatClock::time_point Mob::next_burn_tick() const {
  MobStatClock::time_point next = MobStatClock::time_point::max();
  for (const BurnedInfo& burn : burned_infos()) {
    if (burn.interval > 0 && burn.damage > 0 && burn.next_tick <= burn.end) {
      next = std::min(next, burn.next_tick);
    }
  }
  return next;
}

int64_t Mob::Heal(const int64_t amount) {
  if (dead_ || sealed_instead_of_dead_ || amount <= 0) {
    return 0;
  }
  const int64_t healed = std::min(amount, max_hp() - hp_);
  hp_ += std::max<int64_t>(healed, 0);
  return std::max<int64_t>(healed, 0);
}

void Mob::MirrorHp(const int64_t hp) {
  if (!dead_) {
    hp_ = std::clamp<int64_t>(hp, 1, std::max<int64_t>(max_hp(), 1));
  }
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

bool Mob::ArmHpRecovery(const MobStatClock::time_point now) {
  if (dead_ || hp_ >= max_hp() || template_->hp_recovery() <= 0 ||
      next_hp_recovery_ != MobStatClock::time_point::max()) {
    return false;
  }
  next_hp_recovery_ = now + constants::kMobHpRecoveryInterval;
  return true;
}

int64_t Mob::TakeHpRecovery(const MobStatClock::time_point now) {
  if (now < next_hp_recovery_) {
    return 0;
  }
  if (dead_ || hp_ >= max_hp()) {
    next_hp_recovery_ = MobStatClock::time_point::max();
    return 0;
  }
  next_hp_recovery_ = now + constants::kMobHpRecoveryInterval;
  return template_->hp_recovery();
}

MobStatFlags Mob::ResetTemporaryStat(const MobStatFlags& flags) {
  MobStatFlags reset;
  const auto now = MobStatClock::now();
  temporary_stats_.EraseIf([&](const MobTemporaryStatEntry& entry) {
    if (!flags.Test(entry.stat) || IsMobLifetimeStat(entry.stat)) {
      return false;
    }
    RecordStatChange(entry.stat, &entry, now);
    temporary_flags_.Reset(entry.stat);
    reset.Set(entry.stat);
    ClearTrailerData(entry.stat);
    return true;
  });
  if (!reset.IsEmpty()) {
    AdvanceCalcDamageStatIndex(false);
  }
  return reset;
}

void Mob::RecordStatChange(const MobStatFlag stat,
                           const MobTemporaryStatEntry* const before,
                           const MobStatClock::time_point now) {
  if (stat_changes_.full()) {
    stat_changes_from_ =
        static_cast<uint8_t>(stat_changes_[0].index_before + 1);
    stat_changes_.Erase(stat_changes_.begin());
  }
  stat_changes_.TryPush(MobStatChange{
      .before = before == nullptr
                    ? std::nullopt
                    : std::optional<MobTemporaryStatEntry>(*before),
      .at = now,
      .stat = stat,
      .index_before = calc_damage_stat_index_});
}

void Mob::AdvanceCalcDamageStatIndex(const bool refresh_only) {
  ++calc_damage_stat_index_;
  calc_damage_stat_refreshes_ =
      refresh_only
          ? static_cast<uint8_t>(std::min<int>(calc_damage_stat_refreshes_ + 1,
                                               kCalcDamageStatIndexMask))
          : uint8_t{0};
  const auto distance = [this](const uint8_t index) {
    return static_cast<uint8_t>(calc_damage_stat_index_ - index);
  };
  // The 7-bit target byte cannot name an index further back than this
  if (distance(stat_changes_from_) > kCalcDamageStatIndexMask) {
    stat_changes_from_ = static_cast<uint8_t>(calc_damage_stat_index_ -
                                              kCalcDamageStatIndexMask);
    stat_changes_.EraseIf([&](const MobStatChange& change) {
      return distance(change.index_before) > kCalcDamageStatIndexMask;
    });
  }
}

std::optional<std::span<const MobStatChange>> Mob::StatChangesSince(
    const uint8_t sent) const {
  const auto lag = static_cast<uint8_t>((calc_damage_stat_index_ - sent) &
                                        kCalcDamageStatIndexMask);
  if (lag >
      static_cast<uint8_t>(calc_damage_stat_index_ - stat_changes_from_)) {
    return std::nullopt;
  }
  const std::span<const MobStatChange> held = stat_changes_.span();
  const auto first =
      std::ranges::find_if(held, [&](const MobStatChange& change) {
        return static_cast<uint8_t>(calc_damage_stat_index_ -
                                    change.index_before) <= lag;
      });
  return held.subspan(static_cast<size_t>(first - held.begin()));
}

int64_t Mob::max_hp() const {
  return template_->final_max_hp() > 0 ? template_->final_max_hp()
                                       : template_->max_hp();
}

int32_t Mob::client_max_hp() const {
  if (template_->wz_max_hp_hidden() && max_hp() > 0) {
    return constants::kHidingMobClientMaxHp;
  }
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

void Mob::Unseal(const int64_t hp) {
  sealed_instead_of_dead_ = false;
  if (hp > 0) {
    hp_ = std::min(hp, std::max<int64_t>(max_hp(), 1));
  } else if (hp_ <= 0) {
    hp_ = std::max<int64_t>(max_hp(), 1);
  }
}

DamageResult Mob::Damage(const uint32_t attacker, const int64_t amount) {
  if (dead_ || sealed_instead_of_dead_ || amount <= 0) {
    return DamageResult{.dealt = 0, .killed = false, .hp_after = hp_};
  }
  const int64_t dealt = std::min(amount, hp_);
  hp_ -= dealt;
  if (DamageLogEntry* entry =
          util::FindPtr(damage_log_, attacker, &DamageLogEntry::character_id)) {
    entry->damage += dealt;
  } else if (damage_log_.TryPush(DamageLogEntry{.character_id = attacker,
                                                .damage = dealt}) == nullptr) {
    unlogged_damage_ += dealt;
  }
  if (hp_ == 0 && seal_on_death_) {
    sealed_instead_of_dead_ = true;
    return DamageResult{
        .dealt = dealt, .killed = false, .hp_after = hp_, .sealed = true};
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

std::optional<int32_t> GetMobAttackIndex(const uint8_t move_action) {
  if (move_action < kFirstMobAttackMoveAction ||
      move_action > kLastMobAttackMoveAction) {
    return std::nullopt;
  }
  return static_cast<int32_t>(move_action - kFirstMobAttackMoveAction);
}

void DamageSharingInfo::Init(const int32_t attack_index,
                             const MobStatClock::time_point end) {
  attack_index_ = attack_index;
  end_ = end;
  shares_.clear();
  inside_count_ = 0;
}

const DamageSharingInfo::Share* DamageSharingInfo::Find(
    const uint32_t character_id) const {
  return util::FindPtr(shares_, character_id, &Share::character_id);
}

DamageShareReport DamageSharingInfo::Report(
    const uint32_t character_id, const bool inside,
    const MobStatClock::time_point now) {
  Share* share = util::FindPtr(shares_, character_id, &Share::character_id);
  DamageShareReport report{.accepted = false,
                           .inside = share != nullptr && share->inside,
                           .count = inside_count_,
                           .count_changed = false};
  if (share != nullptr &&
      now - share->reported_at < constants::kMinDamageShareReportInterval) {
    return report;
  }
  if (share == nullptr && inside) {
    share = shares_.TryPush(Share{});
    if (share == nullptr) {
      share = util::FindPtr(shares_, false, &Share::inside);
    }
    if (share == nullptr) {
      return report;
    }
    *share = Share{};
    share->character_id = character_id;
  }
  report.accepted = true;
  if (share == nullptr) {
    return report;
  }
  share->reported_at = now;
  if (share->inside != inside) {
    share->inside = inside;
    if (inside) {
      ++inside_count_;
    } else {
      --inside_count_;
    }
    RecordNewCount();
    report.count_changed = true;
  }
  report.inside = share->inside;
  report.count = inside_count_;
  return report;
}

bool DamageSharingInfo::Remove(const uint32_t character_id) {
  Share* found = util::FindPtr(shares_, character_id, &Share::character_id);
  if (found == nullptr) {
    return false;
  }
  const bool was_inside = found->inside;
  shares_.EraseUnordered(found);
  if (!was_inside) {
    return false;
  }
  --inside_count_;
  RecordNewCount();
  return true;
}

void DamageSharingInfo::RecordNewCount() {
  for (Share& share : shares_) {
    if (share.inside) {
      share.previous_count = share.count;
      share.count = inside_count_;
    }
  }
}

bool Mob::StartDamageSharing(const int32_t attack_index,
                             const MobStatClock::time_point now) {
  const std::span<const wz::MobAttackInfo> attacks = template_->attacks();
  if (attack_index < 0 || static_cast<size_t>(attack_index) >= attacks.size()) {
    return false;
  }
  const int32_t duration =
      attacks[static_cast<size_t>(attack_index)].damage_sharing_time;
  if (duration == 0) {
    return false;
  }
  if (damage_sharing_info_ == nullptr) {
    damage_sharing_info_ = std::make_unique<DamageSharingInfo>();
  }
  damage_sharing_info_->Init(attack_index,
                             now + std::chrono::milliseconds(duration));
  return true;
}

DamageShareCounts GetDamageShareCounts(const Mob& mob,
                                       const uint32_t character_id,
                                       const int32_t attack_index) {
  const DamageSharingInfo* sharing = mob.damage_sharing_info();
  if (sharing == nullptr || sharing->attack_index() != attack_index) {
    return {};
  }
  const DamageSharingInfo::Share* share = sharing->Find(character_id);
  if (share == nullptr) {
    return {};
  }
  return DamageShareCounts{.count = share->count,
                           .previous_count = share->previous_count};
}

void Mob::EncodeEnterData(net::OutPacket& packet) const {
  packet.Encode1(sealed_instead_of_dead_ ? 1 : 0);
  packet.Encode4(object_id_);
  EncodeStatData(packet);
}

void Mob::EncodeStatData(net::OutPacket& packet) const {
  packet.Encode1(calc_damage_stat_index_);
  packet.Encode4(static_cast<uint32_t>(template_id()));
  packet.Encode1(has_forced_stat_ ? 1 : 0);
  // ForcedMobStat::Decode 0xD078A0
  if (has_forced_stat_) {
    packet.Encode4(static_cast<uint32_t>(client_max_hp()));
    packet.Encode4(static_cast<uint32_t>(template_->max_mp()));
    packet.Encode4(static_cast<uint32_t>(template_->exp()));
    packet.Encode4(static_cast<uint32_t>(template_->pa_damage()));
    packet.Encode4(static_cast<uint32_t>(template_->ma_damage()));
    packet.Encode4(static_cast<uint32_t>(template_->pd_rate()));
    packet.Encode4(static_cast<uint32_t>(template_->md_rate()));
    packet.Encode4(static_cast<uint32_t>(template_->acc()));
    packet.Encode4(static_cast<uint32_t>(template_->eva()));
    packet.Encode4(static_cast<uint32_t>(template_->pushed()));
    packet.Encode4(kUseTemplateMobSpeed);
    packet.Encode4(static_cast<uint32_t>(template_->level()));
  }
  EncodeTemporary(packet);
}

void Mob::EncodeTemporary(net::OutPacket& packet) const {
  EncodeTemporary(packet, temporary_flags_, MobStatClock::now());
}

void Mob::EncodeTemporary(net::OutPacket& packet, const MobStatFlags& flags,
                          const MobStatClock::time_point now) const {
  flags.Encode(packet);
  for (size_t bit = 0;
       bit < static_cast<size_t>(std::to_underlying(layout::kFirstTrailerOnly));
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
    const bool live_laser =
        step.stat == MobStatFlag::kLaser && laser_.has_value();
    const std::array<int32_t, layout::kMaxMobStatExtras>& held_extra =
        entry != nullptr ? entry->extra : kNoExtra;
    const std::array<int32_t, layout::kMaxMobStatExtras> stored =
        live_laser ? laser_->StatExtras(now) : held_extra;
    const std::span<const int32_t> extra = std::span(stored).first(step.count);
    switch (step.kind) {
      case layout::TrailerKind::kExtras:
        for (size_t index = 0; index < extra.size(); ++index) {
          EncodeTrailerValue(packet, step.widths[index], extra[index]);
        }
        break;
      case layout::TrailerKind::kCounter:
        packet.Encode4(static_cast<uint32_t>(counter_prob_));
        packet.Encode4(static_cast<uint32_t>(aggro_rank_));
        break;
      case layout::TrailerKind::kFlaggedExtras:
        packet.Encode1(kFlaggedExtrasSet);
        for (size_t index = 0; index < extra.size(); ++index) {
          EncodeTrailerValue(packet, step.widths[index], extra[index]);
        }
        break;
      case layout::TrailerKind::kBurned:
        // DecodeTemporary 0xD2A14A stores the count as MobStat +692
        packet.Encode1(static_cast<uint8_t>(burned_infos_.size()));
        for (const BurnedInfo& burn : burned_infos()) {
          EncodeBurnedInfo(packet, burn, now);
        }
        break;
      case layout::TrailerKind::kString:
        packet.EncodeStr(link_team_);
        break;
    }
  }
}

bool IsSupportedMobTemporaryStat(const MobStatFlag stat) {
  return static_cast<size_t>(std::to_underlying(stat)) < kMobStatFlagCount &&
         stat != MobStatFlag::kStatResetSkill &&
         !std::ranges::contains(layout::kUnsupported, stat);
}

bool HasMovementAffectingMobStat(const MobStatFlags& flags) {
  return std::ranges::any_of(
      kMovementAffectingMobStats,
      [&](const MobStatFlag stat) { return flags.Test(stat); });
}

const MobTemporaryStatEntry* Mob::GetTemporaryStat(
    const MobStatFlag stat) const {
  return util::FindPtr(temporary_stats_, stat, &MobTemporaryStatEntry::stat);
}

bool Mob::RefusesTemporaryStat(const MobTemporaryStatEntry& entry) const {
  const bool stun = entry.stat == MobStatFlag::kStun;
  // A bind stops the afterDead attack whose end is the mob's only death
  const bool refused = (stun && IsBanbanBossMob(template_id())) ||
                       ((stun || entry.stat == MobStatFlag::kFreeze) &&
                        HasAfterDeadAttack(mob_template()));
  return refused && wz::SkillInfo::Get().GetSkill(entry.reason) != nullptr;
}

MobStatFlags Mob::SetTemporaryStat(
    const std::span<const MobTemporaryStatEntry> entries) {
  return StoreTemporaryStats(entries, false);
}

MobStatFlags Mob::StoreTemporaryStats(
    const std::span<const MobTemporaryStatEntry> entries,
    const bool lifetime_allowed) {
  MobStatFlags changed;
  bool refresh_only = true;
  const auto now = MobStatClock::now();
  for (const MobTemporaryStatEntry& entry : entries) {
    if (!lifetime_allowed && IsMobLifetimeStat(entry.stat)) {
      util::LogDebug("[Mob] {} ({}) refused a stat set of lifetime stat {}",
                     object_id_, template_id(),
                     std::to_underlying(entry.stat));
      continue;
    }
    if (RefusesTemporaryStat(entry)) {
      util::LogDebug("[Mob] {} ({}) refused player skill {} stat {}",
                     object_id_, template_id(), entry.reason,
                     std::to_underlying(entry.stat));
      continue;
    }
    if (!IsSupportedMobTemporaryStat(entry.stat)) {
      util::LogWarn("[Mob] cannot store temporary stat {}",
                    static_cast<int>(std::to_underlying(entry.stat)));
      continue;
    }
    if (MobTemporaryStatEntry* held = util::FindPtr(
            temporary_stats_, entry.stat, &MobTemporaryStatEntry::stat)) {
      if (held->value != entry.value || held->reason != entry.reason ||
          held->extra != entry.extra) {
        refresh_only = false;
        RecordStatChange(entry.stat, held, now);
      }
      *held = entry;
    } else if (temporary_stats_.TryPush(entry) != nullptr) {
      refresh_only = false;
      RecordStatChange(entry.stat, nullptr, now);
    } else {
      continue;
    }
    temporary_flags_.Set(entry.stat);
    changed.Set(entry.stat);
  }
  if (!changed.IsEmpty()) {
    AdvanceCalcDamageStatIndex(refresh_only);
  }
  return changed;
}

MobStatFlags Mob::ResetExpiredTemporaryStats(
    const MobStatClock::time_point now) {
  MobStatFlags reset;
  temporary_stats_.EraseIf([&](const MobTemporaryStatEntry& entry) {
    if (entry.expire > now || IsMobLifetimeStat(entry.stat)) {
      return false;
    }
    RecordStatChange(entry.stat, &entry, now);
    temporary_flags_.Reset(entry.stat);
    reset.Set(entry.stat);
    ClearTrailerData(entry.stat);
    return true;
  });
  if (!reset.IsEmpty()) {
    AdvanceCalcDamageStatIndex(false);
  }
  return reset;
}

MobStatFlags Mob::ClearAddBuffStat() {
  if (GetTemporaryStat(MobStatFlag::kAddBuffStat) == nullptr) {
    return {};
  }
  const MobTemporaryStatEntry cleared{.stat = MobStatFlag::kAddBuffStat,
                                      .value = 0,
                                      .reason = 0,
                                      .expire = kIndefiniteMobStatExpiry,
                                      .extra = {}};
  return SetTemporaryStat(std::span(&cleared, 1));
}

size_t Mob::AddExchangeSummons(const std::span<const uint32_t> summons) {
  size_t added = 0;
  for (const uint32_t summon : summons) {
    if (exchange_summons_.TryPush(summon) == nullptr) {
      break;
    }
    ++added;
  }
  return added;
}

bool Mob::ForgetExchangeSummon(const uint32_t summon) {
  uint32_t* found = util::FindPtr(exchange_summons_, summon);
  if (found == nullptr) {
    return false;
  }
  exchange_summons_.EraseUnordered(found);
  return true;
}

MobStatFlags Mob::SetBurned(const BurnedInfo& burn) {
  BurnedInfo* same =
      util::FindPtrIf(burned_infos_, [&burn](const BurnedInfo& info) {
        return info.character_id == burn.character_id &&
               info.skill_id == burn.skill_id;
      });
  if (same != nullptr) {
    BurnedInfo next = burn;
    // A refresh keeps the running cadence, or reapplying faster starves ticks
    if (same->next_tick <= same->end) {
      next.next_tick = same->next_tick;
      if (burn.max_super_pos > 0) {
        next.super_pos = std::min(same->super_pos + 1, burn.max_super_pos);
      }
    }
    *same = next;
  } else if (burned_infos_.TryPush(burn) == nullptr) {
    return {};
  }
  total_dot_count_ = static_cast<int32_t>(burned_infos_.size());
  MobTemporaryStatEntry entry{.stat = MobStatFlag::kBurned,
                              .value = 0,
                              .reason = 0,
                              .expire = burn.end,
                              .extra = {}};
  for (const BurnedInfo& info : burned_infos()) {
    entry.expire = std::max(entry.expire, info.end);
  }
  return SetTemporaryStat(std::span(&entry, 1));
}

std::optional<BurnTick> Mob::TakeDueBurnTick(
    const MobStatClock::time_point now) {
  for (BurnedInfo& burn : burned_infos_) {
    if (burn.interval <= 0 || burn.damage <= 0 || burn.next_tick > now ||
        burn.next_tick > burn.end) {
      continue;
    }
    burn.next_tick += std::chrono::milliseconds(burn.interval);
    const int64_t stacks =
        burn.max_super_pos > 0 ? std::max(burn.super_pos, 1) : 1;
    return BurnTick{
        .character_id = burn.character_id,
        .skill_id = burn.skill_id,
        .damage = util::ClampToInt32(burn.damage * stacks *
                                     GetBurnDarknessMultiplier(burn.skill_id)),
        .keep_one_hp = burn.keep_one_hp};
  }
  return std::nullopt;
}

// CMob::DotDamageUpdate 0xAD4240 multiplies an ordinary burn by CMob +0x610
int64_t Mob::GetBurnDarknessMultiplier(const int32_t skill_id) const {
  const MobTemporaryStatEntry* mark =
      GetTemporaryStat(MobStatFlag::kElementDarkness);
  if (mark == nullptr || mark->value <= 0 ||
      std::ranges::contains(kUnmarkedBurnSkills,
                            static_cast<skill::SkillId>(skill_id))) {
    return 1;
  }
  return mark->value;
}

const BurnedInfo* Mob::FindBurn(const uint32_t character_id,
                                const int32_t skill_id,
                                const MobStatClock::time_point now) const {
  return util::FindPtrIf(burned_infos_, [&](const BurnedInfo& burn) {
    return burn.character_id == character_id && burn.skill_id == skill_id &&
           burn.end > now;
  });
}

MobStatFlags Mob::RemoveBurn(const uint32_t character_id,
                             const int32_t skill_id) {
  BurnedInfo* found =
      util::FindPtrIf(burned_infos_, [&](const BurnedInfo& burn) {
        return burn.character_id == character_id && burn.skill_id == skill_id;
      });
  if (found == nullptr) {
    return {};
  }
  burned_infos_.Erase(found);
  if (burned_infos_.empty()) {
    MobStatFlags burned;
    burned.Set(MobStatFlag::kBurned);
    return ResetTemporaryStat(burned);
  }
  total_dot_count_ = static_cast<int32_t>(burned_infos_.size());
  MobTemporaryStatEntry entry{.stat = MobStatFlag::kBurned,
                              .value = 0,
                              .reason = 0,
                              .expire = MobStatClock::time_point::min(),
                              .extra = {}};
  for (const BurnedInfo& info : burned_infos()) {
    entry.expire = std::max(entry.expire, info.end);
  }
  return SetTemporaryStat(std::span(&entry, 1));
}

bool Mob::TrySetStolen(const StealKind kind) {
  const auto bit = std::to_underlying(kind);
  if ((steal_flags_ & bit) != 0) {
    return false;
  }
  steal_flags_ |= bit;
  return true;
}

int32_t Mob::GetRewardBonusRate() const {
  // Showdown's n is a reward bonus only for the skills whose text gives one
  constexpr std::array kRewardShowdownSkills = {
      skill::SkillIdValue(skill::SkillId::kNightLordShowdown)};
  const MobTemporaryStatEntry* showdown =
      GetTemporaryStat(MobStatFlag::kShowdown);
  int32_t rate = 0;
  if (showdown != nullptr &&
      std::ranges::contains(kRewardShowdownSkills, showdown->reason)) {
    rate = std::max(showdown->value, 0);
  }
  for (const MobTemporaryStatEntry& entry : temporary_stats()) {
    rate = std::max(rate, entry.reward_bonus_r);
  }
  return rate;
}

int32_t Mob::GetExpBonusRate() const {
  int32_t rate = 0;
  for (const MobTemporaryStatEntry& entry : temporary_stats()) {
    rate = std::max(rate, entry.exp_bonus_r);
  }
  return rate;
}

MobStatClock::time_point Mob::GetTimeResistEnd(const int32_t skill_id) const {
  const auto* const found =
      std::ranges::find(time_resists_, skill_id, &TimeResist::skill_id);
  return found == time_resists_.end() ? MobStatClock::time_point::min()
                                      : found->end;
}

void Mob::SetTimeResist(const int32_t skill_id,
                        const MobStatClock::time_point end) {
  auto* slot =
      std::ranges::find(time_resists_, skill_id, &TimeResist::skill_id);
  if (slot == time_resists_.end()) {
    slot = std::ranges::min_element(time_resists_, {}, &TimeResist::end);
  }
  *slot = TimeResist{.skill_id = skill_id, .end = end};
}

void Mob::ClearTrailerData(const MobStatFlag stat) {
  if (stat == MobStatFlag::kBurned) {
    burned_infos_.clear();
    total_dot_count_ = 0;
  } else if (stat == MobStatFlag::kLinkTeam) {
    link_team_.clear();
  }
}

void Mob::SetElite(const int32_t grade, const std::span<const int32_t> skills,
                   const EliteType type) {
  elite_grade_ = std::max(grade, kNotElite);
  elite_skills_.assign(skills.begin(), skills.end());
  elite_type_ = type;
}

bool Mob::IsBossMob() const {
  return IsBossTemplate(*template_) || elite_type_ > EliteType::kNone;
}

std::shared_ptr<const wz::MobTemplate> MakeOwnedMobTemplate(
    const wz::MobTemplate& stat,
    const std::span<const wz::MobSkillInfo> extra) {
  struct Owned {
    wz::MobTemplate stat;
    std::vector<wz::MobSkillInfo> skills;
  };
  auto owned = std::make_shared<Owned>();
  const std::span<const wz::MobSkillInfo> own = stat.skills();
  owned->skills.reserve(
      std::min(own.size() + extra.size(), constants::kMaxMobSkillSlots));
  for (const std::span<const wz::MobSkillInfo> list : {own, extra}) {
    for (const wz::MobSkillInfo& skill : list) {
      if (owned->skills.size() < constants::kMaxMobSkillSlots) {
        owned->skills.push_back(skill);
      }
    }
  }
  owned->stat = stat.WithSkills(owned->skills);
  const wz::MobTemplate* view = &owned->stat;
  return {std::move(owned), view};
}

bool IsBossTemplate(const wz::MobTemplate& mob_template) {
  return mob_template.boss() != 0 ||
         mob_template.template_id() == kForcedBossMobId;
}

bool IsMinionTemplate(const int32_t template_id) {
  constexpr int32_t kMinionCategoryDivisor = 10000;
  constexpr int32_t kFirstMinionCategory = 250;
  constexpr int32_t kLastMinionCategory = 251;
  const int32_t category = template_id / kMinionCategoryDivisor;
  return category == kFirstMinionCategory || category == kLastMinionCategory;
}

bool IsBanbanBossMob(const int32_t template_id) {
  return std::ranges::contains(constants::kBanbanBossMobTemplates, template_id);
}

bool HasAfterDeadAttack(const wz::MobTemplate& mob_template) {
  return std::ranges::any_of(
      mob_template.attacks(),
      [](const wz::MobAttackInfo& attack) { return attack.after_dead != 0; });
}

bool ShouldSelfDestructAt(const wz::MobTemplate& mob_template,
                          const int64_t hp) {
  const int64_t threshold = mob_template.self_destruction_hp();
  return mob_template.has_self_destruction() && threshold > 0 && hp > 0 &&
         hp <= threshold;
}

const wz::MobDamageModification* FindDamageModification(
    const wz::MobTemplate& mob_template, const int32_t job) {
  return FindDamageModification(mob_template.damage_modifications(), job);
}

const wz::MobDamageModification* FindDamageModification(
    const std::span<const wz::MobDamageModification> rules, const int32_t job) {
  const int32_t category = job::GetJobCategory(job);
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
         std::to_underlying(mob.elite_type()) > 0;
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
  uint8_t action = move_action_;
  // CVecCtrl::SetActive resolves facing-only actions before mob init finishes
  if ((action >> 1) == 0) {
    const auto idle = template_->move_ability() == wz::MobMoveAbility::kFly
                          ? kMobFlyAction
                          : kMobStandAction;
    action = static_cast<uint8_t>((idle << 1) | action);
  }
  packet.Encode1(action);
  if (IsBanbanBossMob(template_id())) {
    packet.Encode1(banban_casting_ ? 1 : 0);
  }
  packet.Encode2(static_cast<uint16_t>(foothold_));
  packet.Encode2(static_cast<uint16_t>(home_foothold_));
  packet.Encode1(static_cast<uint8_t>(std::to_underlying(appear)));
  if (HasAppearOption(appear)) {
    packet.Encode4(static_cast<uint32_t>(appear_option_));
  }
  packet.Encode1(carnival_team_);
  packet.Encode4(static_cast<uint32_t>(client_hp()));
  packet.Encode4(static_cast<uint32_t>(effect_item_id_));
  if (const wz::WzProperty patrol = template_->info()["patrol"]) {
    const int32_t range = patrol.GetInt("range", 0);
    packet.Encode4(static_cast<uint32_t>(x_ - range));
    packet.Encode4(static_cast<uint32_t>(x_ + range));
    packet.Encode4(static_cast<uint32_t>(patrol.GetInt("detectX", 0)));
    packet.Encode4(static_cast<uint32_t>(patrol.GetInt("senseX", 0)));
  }
  packet.Encode4(static_cast<uint32_t>(phase_));
  packet.Encode4(static_cast<uint32_t>(current_zone_data_type_));
  packet.Encode4(static_cast<uint32_t>(ref_image_mob_id_));
  packet.Encode4(wander_left_ ? 1 : 0);
  packet.Encode1(has_life_release_owner_ ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(after_attack_));
  packet.Encode4(static_cast<uint32_t>(after_attack_action_));
  packet.Encode1(after_attack_left_);
  EncodeAttackCooltimes(packet, MobStatClock::now());
  packet.Encode4(static_cast<uint32_t>(elite_grade_));
  if (elite_grade_ != kNotElite) {
    packet.Encode4(static_cast<uint32_t>(elite_skills_.size()));
    for (const int32_t skill : elite_skills_) {
      packet.Encode4(static_cast<uint32_t>(skill));
    }
    packet.Encode4(static_cast<uint32_t>(std::to_underlying(elite_type_)));
  }
  packet.Encode1(has_shooting_mob_stat_ ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(unknown_team_1804_));
}

void Mob::ArmForcedAttack(const int32_t attack_index,
                          const MobStatClock::time_point until) {
  forced_attack_ = MobAttackWindow{};
  forced_attack_.attack_index = attack_index;
  forced_attack_.until = until;
}

bool Mob::HasForcedAttack(const int32_t attack_index,
                          const MobStatClock::time_point now) const {
  return forced_attack_.attack_index == attack_index &&
         now < forced_attack_.until;
}

bool Mob::AwaitsCastingBarAttack(const MobStatClock::time_point now) const {
  return now < casting_bar_.follow_up_attack_until() &&
         HasForcedAttack(casting_bar_.follow_up_attack(), now);
}

bool Mob::TakeForcedAttack(const int32_t attack_index,
                           const MobStatClock::time_point now) {
  if (!HasForcedAttack(attack_index, now)) {
    return false;
  }
  forced_attack_ = MobAttackWindow{};
  if (refused_attack_.attack_index == attack_index) {
    refused_attack_ = MobAttackWindow{};
  }
  ++forced_attacks_taken_;
  return true;
}

void Mob::MarkRefusedAttack(const int32_t attack_index,
                            const MobStatClock::time_point until) {
  refused_attack_ = MobAttackWindow{};
  refused_attack_.attack_index = attack_index;
  refused_attack_.until = until;
}

bool Mob::IsAttackRefused(const int32_t attack_index,
                          const MobStatClock::time_point now) const {
  return refused_attack_.attack_index == attack_index &&
         now < refused_attack_.until;
}

void Mob::NoteReportedAttack(const int32_t attack_index,
                             const MobStatClock::time_point now) {
  reported_attack_ = MobAttackWindow{};
  reported_attack_.attack_index = attack_index;
  reported_attack_.opened_at = now;
}

std::chrono::milliseconds MobAttackShowLength(const wz::MobAttackInfo& attack) {
  const int32_t showing_ms = std::max(
      {attack.attack_after, attack.action_duration, attack.art_repeat_time, 0});
  return std::chrono::milliseconds(showing_ms) +
         std::chrono::milliseconds(std::max(attack.rand_delay_attack, 0));
}

MobStatClock::time_point Mob::ReportedAttackShownUntil() const {
  const std::span<const wz::MobAttackInfo> attacks = mob_template().attacks();
  const int32_t index = reported_attack_.attack_index;
  if (index < 0 || !std::cmp_less(index, attacks.size())) {
    return MobStatClock::time_point::min();
  }
  return reported_attack_.opened_at +
         MobAttackShowLength(attacks[static_cast<size_t>(index)]);
}

void Mob::QueueAttackChain(const int32_t attack_index,
                           const MobStatClock::time_point now) {
  attack_chain_ = MobAttackChain{.queued = attack_index, .queued_at = now};
}

bool Mob::TakeAttackChainStep(const int32_t attack_index,
                              const MobStatClock::time_point hits_until) {
  if (attack_chain_.queued == kNoMobChainStep ||
      attack_chain_.queued != attack_index) {
    return false;
  }
  OpenAttackStepHits(attack_index, hits_until);
  ClearAttackChain();
  return true;
}

bool Mob::ExpireStaleAttackChain(const MobStatClock::time_point now) {
  if (attack_chain_.queued == kNoMobChainStep ||
      now - attack_chain_.queued_at < constants::kMobChainStaleMs) {
    return false;
  }
  ClearAttackChain();
  return true;
}

void Mob::OpenAttackStepHits(const int32_t attack_index,
                             const MobStatClock::time_point until) {
  if (attack_index < 0 || attack_index >= kMaxBlockedMobAttacks) {
    return;
  }
  MobStatClock::time_point& hits_until =
      attack_step_hits_until_[static_cast<size_t>(attack_index)];
  hits_until = std::max(hits_until, until);
  if (refused_attack_.attack_index == attack_index) {
    refused_attack_ = MobAttackWindow{};
  }
}

bool Mob::IsAttackStepHitOpen(const int32_t attack_index,
                              const MobStatClock::time_point now) const {
  return attack_index >= 0 && attack_index < kMaxBlockedMobAttacks &&
         now < attack_step_hits_until_[static_cast<size_t>(attack_index)];
}

bool Mob::SetAttackBlock(const uint32_t mask,
                         const MobStatClock::time_point now) {
  if (mask == blocked_attacks_) {
    return false;
  }
  blocked_attacks_ = mask;
  attack_block_set_at_ = now;
  return true;
}

bool Mob::IsAttackCooling(const int32_t attack_index,
                          const MobStatClock::time_point now) const {
  return attack_index >= 0 && attack_index < kMaxBlockedMobAttacks &&
         now + constants::kMobSkillCastSlack <
             attack_ready_at_[static_cast<size_t>(attack_index)];
}

void Mob::StartAttackCooltime(const int32_t attack_index,
                              const MobStatClock::duration cooltime,
                              const MobStatClock::time_point now) {
  if (attack_index < 0 || attack_index >= kMaxBlockedMobAttacks) {
    return;
  }
  attack_ready_at_[static_cast<size_t>(attack_index)] = now + cooltime;
}

void Mob::EncodeAttackCooltimes(net::OutPacket& packet,
                                const MobStatClock::time_point now) const {
  const auto cooling = [now](const MobStatClock::time_point ready_at) {
    return ready_at > now;
  };
  packet.Encode4(
      static_cast<uint32_t>(std::ranges::count_if(attack_ready_at_, cooling)));
  for (size_t index = 0; index < attack_ready_at_.size(); ++index) {
    if (!cooling(attack_ready_at_[index])) {
      continue;
    }
    const auto remaining = std::chrono::ceil<std::chrono::milliseconds>(
        attack_ready_at_[index] - now);
    packet.Encode4(kFirstMobAttackMoveAction + static_cast<uint32_t>(index));
    packet.Encode4(static_cast<uint32_t>(remaining.count()));
  }
}

bool Mob::TakeAreaAttackReport(const int32_t attack_index,
                               const int32_t max_reports,
                               const MobStatClock::duration window,
                               const MobStatClock::time_point now) {
  const bool window_open = area_attack_reports_.attack_index == attack_index &&
                           now < area_attack_reports_.until;
  const bool other_attack_since_opened =
      window_open && reported_attack_.attack_index != kNoMobAttackIndex &&
      reported_attack_.attack_index != attack_index &&
      reported_attack_.opened_at >= area_attack_reports_.opened_at;
  if (other_attack_since_opened) {
    return false;
  }
  if (!window_open) {
    area_attack_reports_ = MobAttackWindow{};
    area_attack_reports_.attack_index = attack_index;
    area_attack_reports_.opened_at = now;
    area_attack_reports_.until = now + window;
  }
  if (area_attack_reports_.reports >= max_reports) {
    return false;
  }
  ++area_attack_reports_.reports;
  return true;
}

int32_t MobLaserState::AngleAt(const MobStatClock::time_point now) const {
  const MobStatClock::duration elapsed =
      std::max(now - changed_at, MobStatClock::duration::zero());
  const int64_t steps_taken = elapsed / constants::kMobLaserStepPeriod;
  const int64_t turned = int64_t{step} * steps_taken;
  const int64_t signed_turn = increasing ? turned : -turned;
  return NormalizeMobLaserAngle(int64_t{angle_at_change} + signed_turn);
}

std::array<int32_t, layout::kMaxMobStatExtras> MobLaserState::StatExtras(
    const MobStatClock::time_point now) const {
  std::array<int32_t, layout::kMaxMobStatExtras> extra{};
  extra[kMobLaserStepExtra] = step;
  extra[kMobLaserSkillExtra] = MobSkillReason(skill, level);
  extra[kMobLaserUnreadExtra] = constants::kUnknownLaserStat988;
  extra[kMobLaserDirectionExtra] = MobLaserDirectionParity(increasing);
  extra[kMobLaserAngleExtra] = AngleAt(now);
  return extra;
}

MobStatFlags Mob::StartLaser(const int32_t skill, const int32_t level,
                             const int32_t step, const bool increasing,
                             const int32_t angle,
                             const MobStatClock::time_point now) {
  if (laser_.has_value() || dead_ || skill <= 0 || level <= 0) {
    return {};
  }
  const MobLaserState state{.skill = skill,
                            .level = level,
                            .step = std::max(step, 0),
                            .increasing = increasing,
                            .angle_at_change = NormalizeMobLaserAngle(angle),
                            .started_at = now,
                            .changed_at = now};
  const MobTemporaryStatEntry entry{.stat = MobStatFlag::kLaser,
                                    .value = 0,
                                    .reason = MobSkillReason(skill, level),
                                    .expire = kIndefiniteMobStatExpiry,
                                    .extra = state.StatExtras(now)};
  MobStatFlags changed = StoreTemporaryStats(std::span(&entry, 1), true);
  if (!changed.Test(MobStatFlag::kLaser)) {
    return {};
  }
  laser_ = state;
  return changed;
}

void Mob::SetLaserMotion(const int32_t angle, const int32_t step,
                         const bool increasing,
                         const MobStatClock::time_point now) {
  if (!laser_.has_value()) {
    return;
  }
  laser_->angle_at_change = NormalizeMobLaserAngle(angle);
  laser_->step = std::max(step, 0);
  laser_->increasing = increasing;
  laser_->changed_at = now;
  if (MobTemporaryStatEntry* held =
          util::FindPtr(temporary_stats_, MobStatFlag::kLaser,
                        &MobTemporaryStatEntry::stat)) {
    held->extra = laser_->StatExtras(now);
  }
}

}  // namespace lonems::game::mob
