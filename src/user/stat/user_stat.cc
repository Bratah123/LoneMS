#include "user/stat/user_stat.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <chrono>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/alba/alba.h"
#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/level.h"
#include "game/character/non_combat_stat.h"
#include "game/combat/calc_damage/set_damaged.h"
#include "game/constants/character/level_constants.h"
#include "game/constants/profession/profession_constants.h"
#include "game/constants/social/guild_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/body_part.h"
#include "game/item/exp_coupon.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/mob/mob_skill.h"
#include "game/profession/profession.h"
#include "game/reward/reward.h"
#include "game/skill/skill_level.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "net/packets/wvs_context/zero_packet.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_android.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/look/user_look.h"
#include "user/social/user_guild.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_inner_ability.h"
#include "user/user.h"
#include "user/world_notifier.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/string_info.h"
#include "wz/wz_package.h"

namespace lonems::user {

namespace {

namespace cs = game::character::cs;

using game::character::CharacterStat;

using game::constants::kMinBasicStat;

// The lowest max HP or MP a character keeps
constexpr int32_t kMinMaxHpMp = 1;

// CWvsContext::SendAbilityUpRequest 0x16DA1F0 stats AP can go into
constexpr uint64_t kAbilityUpFlags =
    cs::kStr | cs::kDex | cs::kInt | cs::kLuk | cs::kMhp | cs::kMmp;

// StatChanged fields BasicStat::SetFrom 0xD22540 reads
constexpr uint64_t kValidateStatFlags =
    cs::kLev | cs::kJob | cs::kStr | cs::kDex | cs::kInt | cs::kLuk | cs::kMhp |
    cs::kMmp | cs::kPop | cs::kCharismaExp | cs::kInsightExp | cs::kWillExp |
    cs::kCraftExp | cs::kSenseExp | cs::kCharmExp;

// GetIdealStatUp 0xD217D0 gives every AP to STR, and DEX takes what STR cannot
uint64_t SpendApStrThenDex(CharacterStat& stat) {
  uint64_t flags = 0;
  for (const uint64_t flag : {cs::kStr, cs::kDex}) {
    int16_t& value = *game::character::BasicStatField(stat, flag);
    const int32_t added = std::min<int32_t>(
        stat.ap, std::max<int32_t>(game::constants::kMaxBasicStat - value, 0));
    if (added > 0) {
      value = static_cast<int16_t>(value + added);
      stat.ap = static_cast<int16_t>(stat.ap - added);
      flags |= flag;
    }
  }
  return flags == 0 ? 0 : flags | cs::kAp;
}

// Each AP goes to the lowest of `stats` below the cap, ties to the first
uint64_t SpendApOnLowestStat(CharacterStat& stat, const uint64_t stats) {
  uint64_t flags = 0;
  while (stat.ap > 0) {
    int16_t* lowest = nullptr;
    uint64_t lowest_flag = 0;
    for (const uint64_t flag : {cs::kStr, cs::kDex, cs::kInt, cs::kLuk}) {
      int16_t* const value = game::character::BasicStatField(stat, flag);
      if ((stats & flag) != 0 && *value < game::constants::kMaxBasicStat &&
          (lowest == nullptr || *value < *lowest)) {
        lowest = value;
        lowest_flag = flag;
      }
    }
    if (lowest == nullptr) {
      break;
    }
    ++*lowest;
    --stat.ap;
    flags |= lowest_flag;
  }
  return flags == 0 ? 0 : flags | cs::kAp;
}

using net::packets::wvs_context::ExclRequestAnswer;

}  // namespace

struct UserStat::Derived {
  game::item::ExpCouponCache exp_coupon;
  // Built against the old bonus, then swapped in, so no rebuild allocates
  game::character::SkillLevelBonus skill_level_bonus_scratch;
  // The real equip's ignoreDAM lines SetDamaged rolls on a mob hit
  game::combat::DefenseOptions defense_options;
};

uint64_t UserStat::OnLevelUp() {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const game::character::LevelUpGain gain =
      game::character::GetLevelUpGain(stat.job);
  ++stat.level;
  uint64_t flags = cs::kLev;
  if (gain.ap != 0) {
    stat.ap = static_cast<int16_t>(std::min<int32_t>(
        stat.ap + gain.ap, std::numeric_limits<int16_t>::max()));
    flags |= cs::kAp;
  }
  const game::character::LevelUpSp sp =
      game::character::GetLevelUpSp(stat.job, stat.sub_job, stat.level);
  if (sp.sp != 0 && game::character::IncSp(stat, sp.book, sp.sp)) {
    flags |= cs::kSp;
  }
  if (sp.sp != 0 && sp.split_book != 0 &&
      game::character::IncSp(stat, sp.split_book, sp.sp)) {
    flags |= cs::kSp;
  }
  if (gain.max_hp != 0) {
    stat.max_hp =
        std::min(stat.max_hp + gain.max_hp, game::constants::kMaxHpMp);
    flags |= cs::kMhp;
  }
  if (gain.max_mp != 0) {
    stat.max_mp =
        std::min(stat.max_mp + gain.max_mp, game::constants::kMaxHpMp);
    flags |= cs::kMmp;
  }
  return flags | AutoAssignBeginnerAp();
}

// CWvsContext::OnStatChanged 0x170E844 reruns UpdatePassiveSkillData
void UserStat::RecalcStatsForLevelChange(const uint8_t old_level) {
  const CharacterStat& stat = user_.character_data().character_stat();
  if ((old_level < game::skill::kLinkSkillTeachingLevel) !=
      (stat.level < game::skill::kLinkSkillTeachingLevel)) {
    user_.skills().RefreshOriginalLinkedSkill();
  }
  const bool tier_changed =
      game::skill::GetLinkedSkillLevelup(stat.job, stat.sub_job, old_level) !=
      game::skill::GetLinkedSkillLevelup(stat.job, stat.sub_job, stat.level);
  RecalcStats(tier_changed ? game::stat::StatLayer::kPassiveSkill
                           : game::stat::StatLayer::kBasic);
  user_.inner_ability().RefreshCoreAura(user_.character_data_sent());
}

uint64_t UserStat::AutoAssignBeginnerAp() const {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  if (stat.ap <= 0) {
    return 0;
  }
  switch (game::character::GetBeginnerApRule(stat.job, stat.level)) {
    case game::character::BeginnerApRule::kNone:
      return 0;
    case game::character::BeginnerApRule::kStrThenDex:
      return SpendApStrThenDex(stat);
    case game::character::BeginnerApRule::kLowestMainStat:
      return SpendApOnLowestStat(
          stat, game::character::GetBeginnerMainStats(stat.job));
  }
  return 0;
}

uint64_t UserStat::ClampHpMpToMax() {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  uint64_t flags = 0;
  const int32_t max_hp = std::max(basic_stat_.mhp, kMinMaxHpMp);
  if (stat.hp > max_hp) {
    stat.hp = max_hp;
    flags |= cs::kHp;
  }
  const int32_t max_mp = std::max(basic_stat_.mmp, 0);
  if (stat.mp > max_mp) {
    stat.mp = max_mp;
    flags |= cs::kMp;
  }
  if (flags != 0) {
    user_.MarkDirty();
  }
  return flags;
}

bool UserStat::IncExp(const int64_t delta, const bool show_message) {
  if (!show_message) {
    return IncExp(delta, nullptr);
  }
  return IncExp(delta, net::packets::message::IncExpMessage{.is_last_hit = true,
                                                            .inc_exp = 0});
}

bool UserStat::IncExp(const int64_t delta,
                      const net::packets::message::IncExpMessage& message) {
  return IncExp(delta, &message);
}

bool UserStat::GainMobExp(const int64_t share, const int64_t party_bonus,
                          const bool is_last_hit) {
  game::reward::UserRewardBonus reward_bonus =
      game::reward::GetUserRewardBonus(user_.buffs().mutable_temporary_stats(),
                                       passive_skill_data_, secondary_stat_);
  reward_bonus.item_exp_r = derived_->exp_coupon.BonusRate(
      user_.character_data(), util::NowUnixMillis());
  const game::reward::ExpBonus bonus =
      game::reward::GetExpBonus(share, reward_bonus);
  const int32_t party_bonus_exp = util::ClampToInt32(party_bonus);
  const int64_t gain = share + party_bonus_exp + bonus.Total();
  // Worn growth items share the kill's EXP, as the dungeon result shares its
  if (util::Rng* rng =
          user_.field() != nullptr ? user_.field()->rng() : nullptr) {
    user_.item_upgrade().GainEquipExp(gain, *rng);
  }
  return IncExp(gain, net::packets::message::IncExpMessage{
                          .is_last_hit = is_last_hit,
                          .inc_exp = 0,
                          .on_quest = false,
                          .quest_bonus_rate = 0,
                          .quest_bonus_remain_count = 0,
                          .party_bonus_exp = party_bonus_exp,
                          .potion_bonus_exp = bonus.potion,
                          .passive_bonus_exp = bonus.passive,
                          .buff_bonus_exp = bonus.buff,
                          .item_bonus_exp = bonus.item,
                          .item_option_bonus_exp = bonus.item_option});
}

bool UserStat::IncExp(const int64_t delta,
                      const net::packets::message::IncExpMessage* message) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  if (delta == 0 || (delta > 0 && stat.level >= game::character::kMaxLevel)) {
    return false;
  }
  int64_t exp = std::numeric_limits<int64_t>::max();
  if (delta < 0 || stat.exp <= std::numeric_limits<int64_t>::max() - delta) {
    exp = std::max<int64_t>(0, stat.exp + delta);
  }
  uint64_t flags = cs::kExp;
  int32_t levels = 0;
  const uint8_t old_level = stat.level;
  while (stat.level < game::character::kMaxLevel) {
    const int64_t next = game::character::GetNextLevelExp(stat.level);
    if (next <= 0 || exp < next) {
      break;
    }
    exp -= next;
    flags |= OnLevelUp();
    ++levels;
  }
  if (stat.level >= game::character::kMaxLevel) {
    exp = 0;
  }
  stat.exp = exp;
  if (levels > 0) {
    RecalcStatsForLevelChange(old_level);
    stat.hp = basic_stat_.mhp;
    stat.mp = basic_stat_.mmp;
    flags |= cs::kHp | cs::kMp;
  }
  user_.MarkDirty();
  if (delta > 0) {
    ReportExpGained(delta);
  }
  if (message != nullptr && delta > 0) {
    net::packets::message::IncExpMessage shown = *message;
    shown.inc_exp = util::ClampToInt32(delta - shown.bonus_exp());
    user_.socket().SendPacket(net::packets::message::IncExp(shown));
  }
  SendStatChanged(flags);
  if (levels > 0) {
    user_.socket().SendPacket(net::packets::user::UserEffectLocal(
        net::packets::user::UserEffectType::kLevelUp));
    if (user_.field() != nullptr) {
      user_.field()->user_pool().BroadcastCoalesced(
          net::packets::user::UserEffectRemote(
              user_.character_id(),
              net::packets::user::UserEffectType::kLevelUp),
          &user_);
    }
  }
  if (levels > 0) {
    user_.android().PlayAndroidAction(
        game::constants::AndroidActionSet::kLevelUp);
  }
  if (levels > 0 && user_.world_notifier() != nullptr) {
    user_.world_notifier()->OnLevelOrJobChanged(user_);
  }
  const int32_t first_level = stat.level - levels;
  for (int32_t level = first_level; level < first_level + levels; ++level) {
    game::job::RunJobEvent(
        user_, game::job::JobEvent::kLevelUp,
        {.level_up = {.old_level = level, .new_level = level + 1},
         .job_changed = {},
         .exp_gained = {}});
  }
  if (delta > 0) {
    game::job::RunJobEvent(
        user_, game::job::JobEvent::kExpGained,
        {.level_up = {},
         .job_changed = {},
         .exp_gained = {.amount = delta, .levels_gained = levels}});
  }
  return true;
}

// A guild counts EXP as commitment, reported in batches
void UserStat::ReportExpGained(const int64_t exp) {
  if (user_.guild().mutable_guild_membership().guild_id == 0) {
    return;
  }
  user_.guild().mutable_pending_guild_commitment() =
      std::min(user_.guild().pending_guild_commitment() + exp,
               int64_t{game::constants::kGuildMaxDayCommitment});
  const int64_t now = util::NowUnixMillis();
  if (user_.world_notifier() == nullptr ||
      now - user_.guild().last_guild_commitment_report() <
          game::constants::kGuildCommitmentFlushMillis) {
    return;
  }
  user_.guild().mutable_last_guild_commitment_report() = now;
  user_.world_notifier()->OnExpGained(user_,
                                      user_.guild().TakeGuildCommitment());
}

bool UserStat::IncPop(const int32_t delta, const bool show_message) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const int64_t pop = int64_t{stat.pop} + delta;
  if (delta == 0 || pop < game::constants::kMinPop ||
      pop > game::constants::kMaxPop) {
    return false;
  }
  stat.pop = static_cast<int32_t>(pop);
  user_.MarkDirty();
  if (show_message) {
    user_.socket().SendPacket(net::packets::message::IncPop(delta));
  }
  SendStatChanged(cs::kPop);
  return true;
}

void UserStat::IncHp(const int32_t delta, const HpRecoveryKind kind) {
  if (delta < 0 && user_.combat().invulnerable()) {
    return;
  }
  const bool heal = delta > 0 && !user_.dead();
  const int32_t applied = heal ? UndeadHpDelta(delta, kind) : delta;
  const bool died = ChangeHp(applied);
  if (heal && applied < 0) {
    ShowUndeadHeal(applied);
  }
  if (died) {
    user_.combat().Die(DeathHpSend::kAfterDeathCounted);
  }
}

bool UserStat::ChangeHp(const int32_t delta) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const int32_t before = stat.hp;
  const auto hp = static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{before} + delta, 0, basic_stat_.mhp));
  if (hp == before) {
    return false;
  }
  stat.hp = hp;
  user_.MarkDirty();
  const bool died = before > 0 && hp == 0;
  if (!died) {
    SendStatChanged(cs::kHp);
  }
  return died;
}

int32_t UserStat::UndeadHpDelta(const int32_t heal,
                                const HpRecoveryKind kind) const {
  const game::stat::TemporaryStatEntry* undead =
      user_.buffs().temporary_stats().Get(
          game::stat::CharacterTemporaryStat::kUndead);
  if (heal <= 0 || undead == nullptr || undead->value == 0 ||
      !game::mob::IsMobDiseaseActive(
          user_.buffs().temporary_stats(),
          game::stat::CharacterTemporaryStat::kUndead,
          std::chrono::steady_clock::now())) {
    return heal;
  }
  const int64_t n = undead->value;
  int64_t delta = 0;
  if (n < 0) {
    delta = -(int64_t{heal} * -n / util::kPercent);
  } else if (kind == HpRecoveryKind::kHealSkill) {
    delta = -int64_t{heal};
  } else {
    delta =
        heal - (int64_t{heal} * std::min(n, util::kPercent) / util::kPercent);
  }
  const int64_t most_taken =
      std::max<int64_t>(user_.character_data().character_stat().hp - 1, 0);
  return static_cast<int32_t>(std::max(delta, -most_taken));
}

void UserStat::ShowUndeadHeal(const int32_t delta) {
  util::LogDebug("[User] {} healed while undead: {} HP", user_.character_id(),
                 delta);
  user_.socket().SendPacket(
      net::packets::user::UserEffectLocalIncDecHpEx(delta));
  if (user_.field() != nullptr) {
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteIncDecHpEx(user_.character_id(),
                                                       delta),
        &user_);
  }
}

bool UserStat::IsVampDeath(
    const std::chrono::steady_clock::time_point now) const {
  return game::mob::IsMobDiseaseActive(
      user_.buffs().temporary_stats(),
      game::stat::CharacterTemporaryStat::kVampDeath, now);
}

void UserStat::IncMp(const int32_t delta) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const auto mp = static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{stat.mp} + delta, 0, basic_stat_.mmp));
  if (mp == stat.mp) {
    return;
  }
  stat.mp = mp;
  user_.MarkDirty();
  SendStatChanged(cs::kMp);
}

bool UserStat::IncMaxHp(const int32_t delta) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const int64_t max_hp = int64_t{stat.max_hp} + delta;
  if (delta == 0 || max_hp < kMinMaxHpMp ||
      max_hp > game::constants::kMaxHpMp) {
    return false;
  }
  stat.max_hp = static_cast<int32_t>(max_hp);
  RecalcStats(game::stat::StatLayer::kBasic);
  uint64_t flags = cs::kMhp;
  if (stat.hp > basic_stat_.mhp) {
    stat.hp = basic_stat_.mhp;
    flags |= cs::kHp;
  }
  user_.MarkDirty();
  SendStatChanged(flags);
  return true;
}

void UserStat::SetBaseMaxMp(const int32_t max_mp) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const int32_t clamped =
      std::clamp<int32_t>(max_mp, kMinMaxHpMp, game::constants::kMaxHpMp);
  if (clamped == stat.max_mp) {
    return;
  }
  stat.max_mp = clamped;
  RecalcStats(game::stat::StatLayer::kBasic);
  uint64_t flags = cs::kMmp;
  if (stat.mp > basic_stat_.mmp) {
    stat.mp = basic_stat_.mmp;
    flags |= cs::kMp;
  }
  user_.MarkDirty();
  SendStatChanged(flags);
}

void UserStat::ApplyClientHpMp(const int32_t hp, const int32_t mp) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const int32_t old_hp = stat.hp;
  stat.hp = std::clamp<int32_t>(hp, 0, basic_stat_.mhp);
  stat.mp = std::clamp<int32_t>(mp, 0, basic_stat_.mmp);
  user_.MarkDirty();
  if (stat.hp != old_hp) {
    user_.party().SendPartyHP();
  }
  if (old_hp > 0 && stat.hp == 0) {
    user_.combat().Die(DeathHpSend::kClientAlreadyKnows);
  }
}

void UserStat::SetZeroInfo(const game::character::ZeroInfo& zero_info,
                           const uint16_t send_fields) {
  user_.mutable_character_data().set_zero_info(zero_info);
  user_.MarkDirty();
  if (send_fields != 0) {
    user_.socket().SendPacket(
        net::packets::wvs_context::ZeroInfo(zero_info, send_fields));
  }
}

bool UserStat::IncWp(const int32_t delta) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const int64_t wp = int64_t{stat.wp} + delta;
  if (wp < 0 || wp > std::numeric_limits<int32_t>::max()) {
    return false;
  }
  if (delta == 0) {
    return true;
  }
  stat.wp = static_cast<int32_t>(wp);
  user_.MarkDirty();
  user_.socket().SendPacket(net::packets::wvs_context::ZeroWp(stat.wp));
  return true;
}

bool UserStat::IncMaxMp(const int32_t delta) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const int64_t max_mp = int64_t{stat.max_mp} + delta;
  if (delta == 0 || max_mp < kMinMaxHpMp ||
      max_mp > game::constants::kMaxHpMp ||
      game::character::IsNoManaJob(stat.job)) {
    return false;
  }
  stat.max_mp = static_cast<int32_t>(max_mp);
  RecalcStats(game::stat::StatLayer::kBasic);
  uint64_t flags = cs::kMmp;
  if (stat.mp > basic_stat_.mmp) {
    stat.mp = basic_stat_.mmp;
    flags |= cs::kMp;
  }
  user_.MarkDirty();
  SendStatChanged(flags);
  return true;
}

bool UserStat::IncAp(const int32_t delta) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const int64_t ap = int64_t{stat.ap} + delta;
  if (delta == 0 || ap < 0 || ap > std::numeric_limits<int16_t>::max()) {
    return false;
  }
  stat.ap = static_cast<int16_t>(ap);
  user_.MarkDirty();
  SendStatChanged(cs::kAp);
  return true;
}

bool UserStat::IncSp(const int32_t delta, const bool show_message) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  if (delta == 0 || !game::character::IncSp(
                        stat, game::character::GetSpBook(stat.job), delta)) {
    return false;
  }
  user_.MarkDirty();
  if (show_message && delta > 0) {
    user_.socket().SendPacket(net::packets::message::IncSp(
        stat.job, static_cast<uint8_t>(std::min<int32_t>(
                      delta, std::numeric_limits<uint8_t>::max()))));
  }
  SendStatChanged(cs::kSp);
  return true;
}

bool UserStat::IncBasicStat(const uint64_t flag, const int32_t delta) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  int16_t* value = game::character::BasicStatField(stat, flag);
  if (value == nullptr || delta == 0) {
    return false;
  }
  const int64_t next = int64_t{*value} + delta;
  if (next < kMinBasicStat || next > game::constants::kMaxBasicStat) {
    return false;
  }
  *value = static_cast<int16_t>(next);
  user_.MarkDirty();
  SendStatChanged(flag);
  return true;
}

bool UserStat::ResetAp(const uint64_t flag) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  int16_t* target = game::character::BasicStatField(stat, flag);
  if (target == nullptr) {
    return false;
  }
  int32_t moved = 0;
  uint64_t flags = 0;
  for (const uint64_t other : {cs::kStr, cs::kDex, cs::kInt, cs::kLuk}) {
    const int16_t value = *game::character::BasicStatField(stat, other);
    if (other != flag && value > kMinBasicStat) {
      moved += value - kMinBasicStat;
      flags |= other;
    }
  }
  if (moved == 0 || *target + moved > game::constants::kMaxBasicStat) {
    return false;
  }
  for (const uint64_t other : {cs::kStr, cs::kDex, cs::kInt, cs::kLuk}) {
    if ((flags & other) != 0) {
      *game::character::BasicStatField(stat, other) =
          static_cast<int16_t>(kMinBasicStat);
    }
  }
  *target = static_cast<int16_t>(*target + moved);
  user_.MarkDirty();
  SendStatChanged(flags | flag);
  return true;
}

bool UserStat::SetJob(const int16_t job) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  if (job == stat.job || job < 0 ||
      wz::StringInfo::Get().jobs().Find(job) == nullptr) {
    return false;
  }
  const int32_t old_job = stat.job;
  stat.job = job;
  user_.DropUnusedBeastTamerLayouts();
  uint64_t flags = cs::kJob;
  if (game::job::IsExtendSpJob(job)) {
    flags |= cs::kSp;
  }
  // Demon Fury is the MP of every Demon Slayer job, kept over an advancement
  const bool keeps_fury =
      game::job::IsDSlayerJob(old_job) && game::job::IsDSlayerJob(job);
  if (game::character::IsNoManaJob(job) && !keeps_fury &&
      (stat.mp != 0 || stat.max_mp != 0)) {
    stat.mp = 0;
    flags |= cs::kMp;
  }
  flags |= GrantJobAdvance(old_job);
  user_.MarkDirty();
  SendStatChanged(flags);
  user_.skills().GrantJobMasterLevels(job);
  user_.skills().RefreshOriginalLinkedSkill();
  if (user_.world_notifier() != nullptr) {
    user_.world_notifier()->OnLevelOrJobChanged(user_);
  }
  user_.socket().SendPacket(net::packets::user::UserEffectLocal(
      net::packets::user::UserEffectType::kJobChanged));
  if (user_.field() != nullptr) {
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemote(
            user_.character_id(),
            net::packets::user::UserEffectType::kJobChanged),
        &user_);
    user_.look().BroadcastAvatarModified();
  }
  user_.android().PlayAndroidAction(game::constants::AndroidActionSet::kJob);
  game::job::RunJobEvent(user_, game::job::JobEvent::kJobChanged,
                         {.level_up = {},
                          .job_changed = {.old_job = old_job, .new_job = job},
                          .exp_gained = {}});
  return true;
}

// The client grants no SP or AP on a job change, so the server gives them
uint64_t UserStat::GrantJobAdvance(const int32_t old_job) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const game::character::JobAdvanceGrants grants =
      game::character::GetJobAdvanceGrants(old_job, stat.job, stat.sub_job,
                                           stat.level);
  uint64_t flags = 0;
  int32_t shown_sp = 0;
  for (const game::character::JobAdvanceGrant& grant : grants.view()) {
    if (grant.sp > 0 && game::character::IncSp(stat, grant.book, grant.sp)) {
      shown_sp += grant.sp;
      flags |= cs::kSp;
    }
    const int32_t ap = int32_t{stat.ap} + grant.ap;
    if (grant.ap > 0 && ap <= std::numeric_limits<int16_t>::max()) {
      stat.ap = static_cast<int16_t>(ap);
      flags |= cs::kAp;
    }
  }
  if (shown_sp > 0) {
    user_.socket().SendPacket(net::packets::message::IncSp(
        stat.job, static_cast<uint8_t>(std::min<int32_t>(
                      shown_sp, std::numeric_limits<uint8_t>::max()))));
  }
  return flags;
}

// CWvsContext::SendAbilityUpRequest 0x16DA1F0 waits for an exclusive answer
void UserStat::OnAbilityUpRequest(const uint64_t flag) {
  const std::pair<uint64_t, int32_t> up{flag, 1};
  OnAbilityMassUpRequest(std::span(&up, 1));
}

// CWvsContext::SendAbilityUpRequest 0x16DA3F0. All or nothing
void UserStat::OnAbilityMassUpRequest(
    const std::span<const std::pair<uint64_t, int32_t>> ups) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  CharacterStat next = stat;
  uint64_t flags = 0;
  int64_t spent = 0;
  bool valid = !ups.empty() && !forced_stat_.IsForced();
  for (const auto& [flag, amount] : ups) {
    if (!valid) {
      break;
    }
    spent += amount;
    if (std::popcount(flag) != 1 || (flag & kAbilityUpFlags) == 0 ||
        amount < 0 || spent > stat.ap ||
        ((flag & (cs::kMhp | cs::kMmp)) != 0 &&
         !game::character::CanIncMhpOrMmp(stat.job, stat.level))) {
      valid = false;
      break;
    }
    // GetIdealStatUpNew 0xD21CF0 zeroes every pair, all AP to the last
    if (amount == 0) {
      continue;
    }
    if (int16_t* value = game::character::BasicStatField(next, flag);
        value != nullptr) {
      const int32_t raised = *value + amount;
      valid = raised <= game::constants::kMaxBasicStat;
      *value = static_cast<int16_t>(
          std::min<int32_t>(raised, game::constants::kMaxBasicStat));
    } else if (flag == cs::kMhp) {
      const int64_t raised =
          next.max_hp +
          int64_t{amount} * game::character::GetApMaxHpGain(stat.job);
      valid = raised <= game::constants::kMaxHpMp;
      next.max_hp = util::ClampToInt32(raised);
    } else {
      const int64_t raised =
          next.max_mp + int64_t{amount} * game::constants::kApMaxHpMpGain;
      valid = raised <= game::constants::kMaxHpMp &&
              !game::character::IsNoManaJob(stat.job);
      next.max_mp = util::ClampToInt32(raised);
    }
    flags |= flag;
  }
  if (!valid) {
    util::LogWarn("[User] {} AP request refused ({} AP)", user_.character_id(),
                  stat.ap);
    user_.socket().SendPacket(net::packets::wvs_context::StatChanged(
        user_.character_data(), 0, ExclRequestAnswer()));
    return;
  }
  next.ap = static_cast<int16_t>(stat.ap - spent);
  stat = next;
  user_.MarkDirty();
  RecalcStats(game::stat::StatLayer::kBasic);
  user_.socket().SendPacket(net::packets::wvs_context::StatChanged(
      user_.character_data(), flags | cs::kAp, ExclRequestAnswer()));
  RunStatChangedEvents(flags | cs::kAp);
  game::job::RunJobEvent(user_, game::job::JobEvent::kAbilityUp, {});
}

namespace {

// CWvsContext::TryRecovery 0x16848D8: a tick needs 10000 ms of 30 ms updates
constexpr auto kRecoveryInterval = std::chrono::milliseconds(10000);

// Network jitter may bring a tick this much early
constexpr auto kRecoveryJitter = std::chrono::milliseconds(1000);

// KMST CField::RestoreSwinArea reads info/recovery with 1.0 as the default
constexpr double kDefaultFieldRecovery = 1.0;

// CItemInfo::RegisterEquipItemInfo reads info/recovery with 1.0 too
constexpr double kDefaultEquipRecovery = 1.0;

// CWvsContext::TryRecovery 0x16848E9 HP is rate * 10
constexpr double kHpRecoveryPerRate = 10.0;

// CWvsContext::TryRecovery 0x1684A39 MP is rate * 3
constexpr double kMpRecoveryPerRate = 3.0;

// CWvsContext::TryRecovery 0x168472D: m_bSit multiplies the rate by 1.5
constexpr double kSitRecoveryMultiplier = 1.5;

// CWvsContext::TryRecovery 0x168471F: the CP 225 option byte is 2 when seated
enum class StatChangeOption : uint8_t {
  kStanding = 0,
  kSitting = 2,
};

struct RecoveryAmount {
  int32_t hp = 0;
  int32_t mp = 0;
};

// CWvsContext::TryRecovery 0x16845E0 field rate, top equip rate and seat
double RecoveryRate(const game::field::Field& field,
                    const game::character::CharacterData& character,
                    const bool sitting) {
  double rate = field.field_template().info()["recovery"].GetDouble(
      kDefaultFieldRecovery);
  if (rate > kDefaultFieldRecovery) {
    const game::item::ItemSlot* top = character.GetItem(
        game::inventory::InventoryType::kEquip,
        static_cast<int16_t>(-static_cast<int16_t>(
            std::to_underlying(game::item::BodyPart::kClothes))));
    const wz::ItemTemplate* item =
        top != nullptr
            ? wz::ItemInfo::Get().GetItem(game::item::Base(*top).item_id)
            : nullptr;
    if (item != nullptr) {
      rate *= item->info_doubles().Has(wz::ItemInfoDouble::kRecovery)
                  ? item->recovery()
                  : kDefaultEquipRecovery;
    }
  }
  return sitting ? rate * kSitRecoveryMultiplier : rate;
}

// CItemInfo::GetPortableChairRecoveryRate replaces the rate on a chair
RecoveryAmount MaxRecovery(const game::field::Field& field,
                           const game::character::CharacterData& character,
                           const int32_t portable_chair_id,
                           const bool sitting) {
  const double rate = RecoveryRate(field, character, sitting);
  RecoveryAmount amount{.hp = static_cast<int32_t>(rate * kHpRecoveryPerRate),
                        .mp = static_cast<int32_t>(rate * kMpRecoveryPerRate)};
  const wz::ItemTemplate* chair =
      portable_chair_id != 0 ? wz::ItemInfo::Get().GetItem(portable_chair_id)
                             : nullptr;
  if (chair != nullptr && chair->recovery_hp() != 0) {
    amount.hp = chair->recovery_hp();
  }
  if (chair != nullptr && chair->recovery_mp() != 0) {
    amount.mp = chair->recovery_mp();
  }
  return amount;
}

// The tick may come early by the jitter, but never more often on average
bool TakeRecoveryTick(std::chrono::steady_clock::time_point& ready,
                      const std::chrono::steady_clock::time_point now) {
  if (now + kRecoveryJitter < ready) {
    return false;
  }
  ready = std::max(ready, now) + kRecoveryInterval;
  return true;
}

}  // namespace

// CWvsContext::TryRecovery 0x16845E0 sends HP and MP in separate requests
void UserStat::OnStatChangeRequest(
    const int32_t hp, const int32_t mp, const uint8_t option,
    const std::chrono::steady_clock::time_point now) {
  const CharacterStat& stat = user_.character_data().character_stat();
  const bool sitting =
      option ==
      static_cast<uint8_t>(std::to_underlying(StatChangeOption::kSitting));
  if (user_.field() == nullptr || stat.hp <= 0 || (hp > 0) == (mp > 0) ||
      (!sitting && option != static_cast<uint8_t>(std::to_underlying(
                                 StatChangeOption::kStanding)))) {
    return;
  }
  const RecoveryAmount max =
      MaxRecovery(*user_.field(), user_.character_data(),
                  user_.mutable_remote_state().portable_chair_id, sitting);
  if (hp > max.hp || mp > max.mp ||
      (mp > 0 && game::character::IsNoManaJob(stat.job))) {
    util::LogWarn("[User] {} asked to recover {} HP {} MP, at most {} / {}",
                  user_.character_id(), hp, mp, max.hp, max.mp);
    return;
  }
  if (!TakeRecoveryTick(hp > 0 ? hp_recovery_ready_ : mp_recovery_ready_,
                        now)) {
    return;
  }
  if (hp > 0) {
    IncHp(hp);
  } else {
    IncMp(mp);
  }
}

void UserStat::RunStatChangedEvents(const uint64_t flags) {
  if (flags == 0) {
    return;
  }
  if ((flags & (cs::kHp | cs::kMhp)) != 0) {
    user_.party().SendPartyHP();
  }
  game::skill::SkillEventData data;
  data.stat_changed.flags = flags;
  game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kStatChanged,
                              data);
}

void UserStat::HealOverTime(const int64_t heal) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  if (heal <= 0 || stat.hp <= 0) {
    return;
  }
  const int32_t before = stat.hp;
  IncHp(util::ClampToInt32(heal));
  const int32_t healed = stat.hp - before;
  if (healed <= 0) {
    return;
  }
  user_.socket().SendPacket(
      net::packets::user::UserEffectLocalIncDecHpRegen(healed));
  if (user_.field() != nullptr) {
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteIncDecHpRegen(user_.character_id(),
                                                          healed),
        &user_);
  }
}

// CWvsContext::OnStatChanged 0x170D6F0 always reruns ValidateStat
void UserStat::SendStatChanged(const uint64_t flags) {
  uint64_t sent = flags;
  // Inferred resend: OnStatChanged 0x17109C0 reloads card skills on kCharCard
  if ((flags & (cs::kLev | cs::kJob)) != 0 &&
      user_.character_data().IsInCharacterCardDeck()) {
    sent |= cs::kCharCard;
  }
  if ((sent & cs::kCharCard) != 0) {
    RecalcStats(game::stat::StatLayer::kPassiveSkill);
    sent |= ClampHpMpToMax();
  } else if ((flags & kValidateStatFlags) != 0) {
    RecalcStats(game::stat::StatLayer::kBasic);
    sent |= ClampHpMpToMax();
  }
  user_.socket().SendPacket(net::packets::wvs_context::StatChanged(
      user_.character_data(), sent,
      net::packets::wvs_context::StatChangedExtra{}));
  RunStatChangedEvents(sent);
}

bool UserStat::SetLevel(const uint8_t level) {
  if (level < 1 || level > game::character::kMaxLevel) {
    return false;
  }
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const uint8_t old_level = stat.level;
  stat.level = level;
  stat.exp = 0;
  user_.MarkDirty();
  RecalcStatsForLevelChange(old_level);
  SendStatChanged(cs::kLev | cs::kExp);
  if (user_.world_notifier() != nullptr) {
    user_.world_notifier()->OnLevelOrJobChanged(user_);
  }
  if (level > old_level && user_.field() != nullptr) {
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemote(
            user_.character_id(), net::packets::user::UserEffectType::kLevelUp),
        &user_);
  }
  if (level > old_level) {
    user_.android().PlayAndroidAction(
        game::constants::AndroidActionSet::kLevelUp);
  }
  return true;
}

namespace {

int32_t* TraitExp(CharacterStat& stat, const uint64_t flag) {
  switch (flag) {
    case cs::kCharismaExp:
      return &stat.charisma_exp;
    case cs::kInsightExp:
      return &stat.insight_exp;
    case cs::kWillExp:
      return &stat.will_exp;
    case cs::kCraftExp:
      return &stat.craft_exp;
    case cs::kSenseExp:
      return &stat.sense_exp;
    case cs::kCharmExp:
      return &stat.charm_exp;
    default:
      return nullptr;
  }
}

}  // namespace

bool UserStat::IncNonCombatStatExp(
    const game::character::NonCombatStatExp& delta, const bool show_message) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  game::character::NonCombatStatExp gained{};
  uint64_t flags = 0;
  for (size_t i = 0; i < delta.size(); ++i) {
    const uint64_t flag = game::character::kNonCombatStatFlags[i];
    int32_t* exp = TraitExp(stat, flag);
    if (exp == nullptr || delta[i] == 0) {
      continue;
    }
    const auto next = static_cast<int32_t>(
        std::clamp<int64_t>(int64_t{*exp} + delta[i], 0,
                            game::character::kNonCombatStatNextLevel
                                [game::character::kNonCombatStatMaxLevel]));
    if (next == *exp) {
      continue;
    }
    gained[i] = next - *exp;
    *exp = next;
    flags |= flag;
  }
  if (flags == 0) {
    return false;
  }
  user_.MarkDirty();
  SendStatChanged(flags);
  if (show_message) {
    user_.socket().SendPacket(
        net::packets::message::IncNonCombatStatExp(gained));
  }
  return true;
}

namespace {

// Caps a flood of CP 233, the client itself waits 5 minutes between gives
constexpr auto kGivePopularityInterval = std::chrono::milliseconds(500);

}  // namespace

void UserStat::OnGivePopularityRequest(
    User* target, const bool raise,
    const std::chrono::steady_clock::time_point now) {
  using net::packets::wvs_context::GivePopularityFailed;
  using net::packets::wvs_context::GivePopularityFailType;
  namespace constants = game::constants;
  if (now - last_give_popularity_ < kGivePopularityInterval) {
    return;
  }
  last_give_popularity_ = now;
  if (target == nullptr || target == &user_) {
    user_.socket().SendPacket(
        GivePopularityFailed(GivePopularityFailType::kNoUser));
    return;
  }
  if (user_.character_data().character_stat().level <
      constants::kMinGivePopularityLevel) {
    user_.socket().SendPacket(
        GivePopularityFailed(GivePopularityFailType::kLevel));
    return;
  }
  const int64_t millis = util::NowUnixMillis();
  std::vector<game::character::FameRecord>& records =
      user_.mutable_character_data().mutable_records().fame_records;
  std::erase_if(records, [&](const game::character::FameRecord& record) {
    return millis - record.given_at >= constants::kGivePopularityMonthMillis;
  });
  if (std::ranges::any_of(records, [&](const auto& record) {
        return millis - record.given_at < constants::kGivePopularityDayMillis;
      })) {
    user_.socket().SendPacket(
        GivePopularityFailed(GivePopularityFailType::kToday));
    return;
  }
  const uint32_t target_id = target->character_id();
  if (std::ranges::any_of(records, [&](const auto& record) {
        return record.target_id == target_id;
      })) {
    user_.socket().SendPacket(
        GivePopularityFailed(GivePopularityFailType::kThisMonth));
    return;
  }
  if (!target->stat().IncPop(raise ? 1 : -1, false)) {
    user_.socket().SendPacket(
        GivePopularityFailed(GivePopularityFailType::kError));
    return;
  }
  records.push_back({.target_id = target_id, .given_at = millis});
  user_.MarkDirty();
  const auto& target_stat = target->character_data().character_stat();
  user_.socket().SendPacket(net::packets::wvs_context::GivePopularityDone(
      target_stat.character_name, raise, target_stat.pop));
  target->socket().SendPacket(net::packets::wvs_context::GivePopularityNotice(
      user_.character_data().character_stat().character_name, raise));
}

void UserStat::SetAlba(const game::alba::AlbaState& alba) {
  user_.mutable_character_data().mutable_character_stat().alba = alba;
  user_.MarkDirty();
  SendStatChanged(cs::kAlba);
}

void UserStat::OnEnterField() {
  // Every field builds a new CUserLocal, whose ctor reads the farm list again
  farm_potential_time_ = util::NowUnixMillis();
}

game::combat::DefenseOptions& UserStat::mutable_defense_options() {
  return derived_->defense_options;
}

game::item::ExpCouponCache& UserStat::mutable_exp_coupon() {
  return derived_->exp_coupon;
}

game::character::SkillLevelBonus& UserStat::skill_level_bonus_scratch() {
  return derived_->skill_level_bonus_scratch;
}

UserStat::UserStat(User& user)
    : user_(user),
      derived_(std::make_unique<Derived>()),
      farm_potential_time_(util::NowUnixMillis()) {}

UserStat::~UserStat() = default;

}  // namespace lonems::user

namespace lonems::game::alba {

AlbaRewardRoll PreviewAlbaReward(const user::User& user,
                                 const AlbaRewardTable& table) {
  const character::CharacterData& data = user.character_data();
  const AlbaState& state = data.character_stat().alba;
  if (GetAlbaPhase(state) != AlbaPhase::kCompleted) {
    return {};
  }
  const int32_t herbalism =
      profession::GetMakingSkillRecord(data, constants::profession::kHerbalism)
          .level;
  const int32_t mining =
      profession::GetMakingSkillRecord(data, constants::profession::kMining)
          .level;
  util::Rng rng = MakeAlbaRewardRng(user.character_id(), state);
  return RollAlbaReward(table, state, herbalism, mining, rng);
}

AlbaClaimResult ClaimAlbaReward(user::User& user,
                                const AlbaRewardTable& table) {
  const AlbaState state = user.character_data().character_stat().alba;
  if (GetAlbaPhase(state) != AlbaPhase::kCompleted) {
    return AlbaClaimResult::kNone;
  }
  const AlbaRewardRoll roll = PreviewAlbaReward(user, table);
  if (roll.size == 0) {
    return AlbaClaimResult::kNone;
  }
  std::array<inventory::ItemDelta, 2> deltas{};
  for (size_t i = 0; i < roll.size; ++i) {
    deltas[i] = {.item_id = roll.items[i].item_id,
                 .count = roll.items[i].count,
                 .date_expire = 0};
  }
  if (user.inventory()
          .ExchangeItems(std::span(deltas).first(roll.size), 0, true)
          .has_value()) {
    return AlbaClaimResult::kFull;
  }
  user.stat().SetAlba({});
  std::string item_summary;
  for (const AlbaRewardItem& item : roll.view()) {
    if (!item_summary.empty()) {
      item_summary += ", ";
    }
    item_summary += std::format("{}x{}", item.item_id, item.count);
  }
  util::LogInfo("[Alba] Character {} claimed {} {}h special={}: {}",
                user.character_id(), AlbaActivityName(state.activity_id),
                state.duration, state.special_reward, item_summary);
  return AlbaClaimResult::kClaimed;
}

}  // namespace lonems::game::alba
