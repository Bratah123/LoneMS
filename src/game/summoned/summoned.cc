#include "game/summoned/summoned.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "game/character/avatar_look.h"
#include "game/constants/summoned_constants.h"
#include "game/job/job.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/summoned/summoned_handler.h"
#include "net/packet.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/skill_info.h"
#include "wz/wz_package.h"

namespace lonems::game::summoned {

namespace {

using skill::SkillId;

// is_wildhunter_summon_jaguar 0x583730
constexpr int32_t kFirstJaguarSkill =
    skill::SkillIdValue(SkillId::kWildHunterSummonJaguar1007);
constexpr int32_t kLastJaguarSkill =
    skill::SkillIdValue(SkillId::kWildHunterSummonJaguar1015);

// DoActiveSkill 0x1553A40 casts these through DoActiveSkill_StatChange
constexpr auto kStatChangeCastSummonedSkills = std::to_array<SkillId>({
    SkillId::kBeastTamer2BroAttack,
});

// CSummoned::Init 0xD5FE80 sets the first heal and buff this long after
constexpr std::chrono::milliseconds kFirstSummonedSkillDelay{10'000};

// is_user_clone_summoned_skill 0x8D7DC0
constexpr auto kUserCloneSummonedSkills = std::to_array<SkillId>({
    SkillId::kNightWalker3DarkServant,
    SkillId::kNightWalker4ShadowIllusion1054,
    SkillId::kNightWalker4ShadowIllusion1055,
    SkillId::kNightWalker4ShadowIllusion1056,
});
// get_user_clone_summoned_delay_time 0xD439A0
constexpr uint32_t kDarkServantCloneDelay = 400;
constexpr uint32_t kShadowIllusion1055CloneDelay = 800;
constexpr uint32_t kShadowIllusion1056CloneDelay = 1200;
constexpr uint32_t kDefaultCloneDelay = 1000;

// DoActiveSkill_Summon 0x153DEC0 writes two Tesla ids after a count of 2
constexpr uint8_t kTeslaCountWithPositions = 2;
// TryDoingTaslaCoilAttack 0xD5D830 sends action 7, then the trio's ids
constexpr uint8_t kTeslaCoilAttackAction = 7;

// CSummoned::SendAction / TryDoingHeal put the facing in bit 7
constexpr uint8_t kLeftBit = 0x80;
constexpr uint8_t kActionMask = 0x7F;
// TryDoingJaguarSkill 0xD5E630 packs the hit count into the low nibble
constexpr uint8_t kCountNibbleBits = 4;
constexpr uint8_t kCountNibbleMask = 0x0F;

// LoadAttackInfo 0xD65110 names an AIType 0 action by its number: skill1 is 8
constexpr uint8_t kFirstSkillAction = 8;
// TryDoingJaguarSkill 0xD5E630 sends actions 8 to 13, skill1 to skill6
constexpr int32_t kSkillActionCount = 6;
// TryDoingHealingRobot 0xD5D410 loads summon/heal/info as action 14
constexpr uint8_t kHealSummonedAction = 14;
constexpr std::string_view kHealSummonedNode = "heal";

struct SummonedSkillEntry {
  int32_t skill_id = 0;
  SummonedType type;
  SummonedAttackInfo attack;
};

struct SummonedActionInfoEntry {
  int32_t skill_id = 0;
  uint8_t action = 0;
  SummonedAttackInfo attack;

  [[nodiscard]] auto key() const { return std::pair(skill_id, action); }
};

struct SummonedSkillTables {
  std::vector<SummonedSkillEntry> skills;
  std::vector<SummonedActionInfoEntry> action_infos;
};

// One summon/<action>/info: mobCount, attackCount (1 when absent) and range
SummonedAttackInfo ReadAttackInfo(const wz::WzProperty info) {
  SummonedAttackInfo attack{.mob_count = info.GetInt("mobCount", 0),
                            .attack_count = info.GetInt("attackCount", 1)};
  const wz::WzProperty range = info["range"];
  if (range["lt"].valid() && range["rb"].valid()) {
    const wz::WzVector lt = range["lt"].GetVector();
    const wz::WzVector rb = range["rb"].GetVector();
    attack.has_range = true;
    attack.lt_x = lt.x;
    attack.lt_y = lt.y;
    attack.rb_x = rb.x;
    attack.rb_y = rb.y;
  }
  return attack;
}

// summon/attack1/info, ..., die/info: the most mobs and the union range
SummonedAttackInfo AttackInfoFromSummonNode(const wz::WzProperty summon) {
  SummonedAttackInfo attack;
  for (const wz::WzProperty action : summon) {
    // LoadAttackInfo 0xD65110 reads die/info for an expiring summon's attack
    if (!action.name().starts_with("attack") && action.name() != "die") {
      continue;
    }
    const wz::WzProperty info = action["info"];
    if (!info.valid()) {
      continue;
    }
    const SummonedAttackInfo read = ReadAttackInfo(info);
    attack.mob_count = std::max(attack.mob_count, read.mob_count);
    attack.attack_count = std::max(attack.attack_count, read.attack_count);
    if (!read.has_range) {
      continue;
    }
    if (!attack.has_range) {
      attack = SummonedAttackInfo{.mob_count = attack.mob_count,
                                  .attack_count = attack.attack_count,
                                  .has_range = true,
                                  .lt_x = read.lt_x,
                                  .lt_y = read.lt_y,
                                  .rb_x = read.rb_x,
                                  .rb_y = read.rb_y};
      continue;
    }
    attack.lt_x = std::min(attack.lt_x, read.lt_x);
    attack.lt_y = std::min(attack.lt_y, read.lt_y);
    attack.rb_x = std::max(attack.rb_x, read.rb_x);
    attack.rb_y = std::max(attack.rb_y, read.rb_y);
  }
  return attack;
}

// The action of summon/skill1 .. skill6 and summon/heal
std::optional<uint8_t> SkillActionOf(const std::string_view name) {
  if (name == kHealSummonedNode) {
    return kHealSummonedAction;
  }
  constexpr std::string_view kSkillPrefix = "skill";
  if (!name.starts_with(kSkillPrefix)) {
    return std::nullopt;
  }
  const std::string_view digits = name.substr(kSkillPrefix.size());
  int32_t index = 0;
  const auto [end, error] =
      std::from_chars(digits.data(), digits.data() + digits.size(), index);
  if (error != std::errc{} || end != digits.data() + digits.size() ||
      index < 1 || index > kSkillActionCount) {
    return std::nullopt;
  }
  return static_cast<uint8_t>(kFirstSkillAction + index - 1);
}

void AddActionInfos(const int32_t skill_id, const wz::WzProperty summon,
                    std::vector<SummonedActionInfoEntry>& out) {
  for (const wz::WzProperty action : summon) {
    const std::optional<uint8_t> number = SkillActionOf(action.name());
    const wz::WzProperty info = action["info"];
    if (number && info.valid()) {
      out.push_back(SummonedActionInfoEntry{.skill_id = skill_id,
                                            .action = *number,
                                            .attack = ReadAttackInfo(info)});
    }
  }
}

std::optional<int32_t> ParseSkillId(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

// The move and assist a summon node's actions point to
SummonedType TypeFromSummonNode(const wz::WzProperty summon) {
  SummonedType type;
  if (summon["fly"].valid()) {
    type.move_ability = MoveAbility::kFly;
  } else if (summon["move"].valid()) {
    type.move_ability = MoveAbility::kWalk;
  }
  if (summon["attack1"].valid()) {
    type.assist_type = AssistType::kAttack;
  } else if (summon["heal"].valid()) {
    type.assist_type = AssistType::kHeal;
  }
  return type;
}

SummonedSkillTables BuildSummonedSkills() {
  SummonedSkillTables tables;
  const wz::WzPackage* package = wz::GameData::Get().package("Skill.wz");
  if (package == nullptr) {
    return tables;
  }
  for (const wz::WzProperty image : package->root()) {
    for (const wz::WzProperty skill : image["skill"]) {
      const wz::WzProperty summon = skill["summon"];
      if (!summon.valid()) {
        continue;
      }
      if (const std::optional<int32_t> id = ParseSkillId(skill.name())) {
        tables.skills.push_back(
            SummonedSkillEntry{.skill_id = *id,
                               .type = TypeFromSummonNode(summon),
                               .attack = AttackInfoFromSummonNode(summon)});
        AddActionInfos(*id, summon, tables.action_infos);
      }
    }
  }
  std::vector<SummonedSkillEntry>& skills = tables.skills;
  std::ranges::sort(skills, {}, &SummonedSkillEntry::skill_id);
  const auto [first, last] =
      std::ranges::unique(skills, {}, &SummonedSkillEntry::skill_id);
  skills.erase(first, last);
  skills.shrink_to_fit();
  std::vector<SummonedActionInfoEntry>& actions = tables.action_infos;
  std::ranges::sort(actions, {}, &SummonedActionInfoEntry::key);
  const auto [first_action, last_action] =
      std::ranges::unique(actions, {}, &SummonedActionInfoEntry::key);
  actions.erase(first_action, last_action);
  actions.shrink_to_fit();
  return tables;
}

const SummonedSkillTables& SummonedTables() {
  static const SummonedSkillTables tables = BuildSummonedSkills();
  return tables;
}

const SummonedSkillEntry* FindSummonedSkill(const int32_t skill_id) {
  const std::vector<SummonedSkillEntry>& skills = SummonedTables().skills;
  const auto found = std::ranges::lower_bound(skills, skill_id, {},
                                              &SummonedSkillEntry::skill_id);
  return found != skills.end() && found->skill_id == skill_id ? &*found
                                                              : nullptr;
}

bool ReadToEnd(const net::InPacket& packet) {
  return !packet.failed() && packet.remaining() == 0;
}

}  // namespace

bool IsSummonedSkill(const int32_t skill_id) {
  return FindSummonedSkill(skill_id) != nullptr;
}

bool IsCastSummonedSkill(const int32_t skill_id) {
  return IsSummonedSkill(skill_id) &&
         !std::ranges::contains(kStatChangeCastSummonedSkills,
                                static_cast<SkillId>(skill_id));
}

const SummonedAttackInfo* GetSummonedAttackInfo(const int32_t skill_id) {
  const SummonedSkillEntry* entry = FindSummonedSkill(skill_id);
  return entry != nullptr ? &entry->attack : nullptr;
}

const SummonedAttackInfo* GetSummonedActionAttackInfo(const int32_t skill_id,
                                                      const uint8_t action) {
  const std::vector<SummonedActionInfoEntry>& actions =
      SummonedTables().action_infos;
  const auto key = std::pair(skill_id, action);
  const auto found =
      std::ranges::lower_bound(actions, key, {}, &SummonedActionInfoEntry::key);
  return found != actions.end() && found->key() == key ? &found->attack
                                                       : nullptr;
}

bool IsSupportedSummonedSkill(const int32_t skill_id) {
  return IsSummonedSkill(skill_id);
}

bool IsWildHunterSummonJaguar(const int32_t skill_id) {
  return skill_id >= kFirstJaguarSkill && skill_id <= kLastJaguarSkill;
}

bool IsSummonedHitWithMobId(const int32_t skill_id) {
  return skill_id == skill::SkillIdValue(SkillId::kCrossbowMasterArrowIllusion);
}

bool IsSummonedAttackDoneSkill(const int32_t skill_id) {
  return skill_id == skill::SkillIdValue(SkillId::kMageFirePoisonViralSlime);
}

// CSummoned::Init 0xD5FE80 draws a user clone from the avatar unchecked
bool IsAvatarLookSummonedSkill(const int32_t skill_id) {
  return skill_id == skill::SkillIdValue(SkillId::kDual5MirroredTarget) ||
         IsUserCloneSummonedSkill(skill_id);
}

bool IsHpDecoySkill(const int32_t skill_id) {
  constexpr std::array kHpDecoySkills = {
      SkillId::kCrossbowMasterArrowIllusion, SkillId::kDual5MirroredTarget,
      SkillId::kWindBreaker3EmeraldFlower, SkillId::kWindBreaker4EmeraldDust,
      SkillId::kWildHunterWildLure};
  return std::ranges::contains(kHpDecoySkills, static_cast<SkillId>(skill_id));
}

void Summoned::SetMaxHp(const int32_t max_hp) {
  max_hp_ = std::max(max_hp, 0);
  hp_ = max_hp_;
}

int32_t Summoned::TakeDamage(const int32_t damage) {
  const int32_t taken = std::clamp(damage, 0, hp_);
  hp_ -= taken;
  return taken;
}

SummonedType GetDefaultSummonedType(const wz::SkillEntry& skill) {
  if (const SummonedType* registered = FindSummonedType(skill.skill_id())) {
    return *registered;
  }
  const SummonedSkillEntry* entry = FindSummonedSkill(skill.skill_id());
  return entry != nullptr ? entry->type : SummonedType{};
}

void LoadSummonedSkills() { static_cast<void>(SummonedTables()); }

bool IsTargetMobAttackSummonedSkill(const int32_t skill_id) {
  return skill_id ==
         skill::SkillIdValue(SkillId::kResHybrid4HypogramFieldPenetrate);
}

bool IsUserCloneSummonedSkill(const int32_t skill_id) {
  return std::ranges::contains(kUserCloneSummonedSkills,
                               static_cast<SkillId>(skill_id));
}

uint32_t GetUserCloneSummonedDelayTime(const int32_t skill_id) {
  switch (static_cast<SkillId>(skill_id)) {
    case SkillId::kNightWalker3DarkServant:
      return kDarkServantCloneDelay;
    case SkillId::kNightWalker4ShadowIllusion1055:
      return kShadowIllusion1055CloneDelay;
    case SkillId::kNightWalker4ShadowIllusion1056:
      return kShadowIllusion1056CloneDelay;
    default:
      return kDefaultCloneDelay;
  }
}

std::optional<uint32_t> CloneSkillElapsed(const CloneSkillRecord& record,
                                          const uint32_t update_time) {
  if (static_cast<int32_t>(update_time - record.update_time) < 0) {
    return std::nullopt;
  }
  return update_time - record.update_time;
}

Summoned::Summoned(const uint32_t owner_id, const int32_t skill_id,
                   const uint8_t skill_level, const SummonedPosition& position,
                   const SummonedType type, const SummonedClock::time_point now,
                   const std::chrono::milliseconds duration)
    : owner_id_(owner_id),
      skill_id_(skill_id),
      skill_level_(skill_level),
      x_(position.x),
      y_(position.y),
      foothold_(position.foothold),
      move_action_(position.left ? 1 : 0),
      type_(type),
      created_(now),
      expires_(duration.count() > 0),
      expire_(now + duration) {}

namespace {

struct SummonTimeHyper {
  skill::SkillId summon;
  skill::SkillId hyper;
};

constexpr auto kSummonTimeHypers = std::to_array<SummonTimeHyper>({
    {.summon = skill::SkillId::kCannonShooter4MonkeyMilitia,
     .hyper = skill::SkillId::kCannonShooter4MonkeyMilitiaPersist},
    {.summon = skill::SkillId::kUnknownCannonShooter4Skill11,
     .hyper = skill::SkillId::kCannonShooter4MonkeyMilitiaPersist},
    {.summon = skill::SkillId::kMechanic3SupportUnitHEx,
     .hyper = skill::SkillId::kMechanic4SupportUnitHExPersist},
    {.summon = skill::SkillId::kMechanic4EnhancedSupportUnit,
     .hyper = skill::SkillId::kMechanic4SupportUnitHExPersist},
    {.summon = skill::SkillId::kResHybrid4HypogramFieldPenetrate,
     .hyper = skill::SkillId::kResHybrid4HypogramFieldPersist},
    {.summon = skill::SkillId::kResHybrid4HypogramFieldForceField,
     .hyper = skill::SkillId::kResHybrid4HypogramFieldPersist},
    {.summon = skill::SkillId::kResHybrid4HypogramFieldSupport,
     .hyper = skill::SkillId::kResHybrid4HypogramFieldPersist},
});

// CSummoned::Init 0xD601BD adds its y% to every Mechanic summon's time
constexpr SkillId kSummonTimeRateSkill = SkillId::kMechanic4RobotMastery;
// CSummoned::Init 0xD5FE80 adds its y seconds to every Rock 'n Shock coil
constexpr SkillId kTeslaCoilTimeSkill = SkillId::kMechanic4RockNShockPersist;

}  // namespace

int32_t GetAdvancedSummonTimeByHyper(const character::CharacterData& character,
                                     const int32_t skill_id) {
  const auto* found = std::ranges::find_if(
      kSummonTimeHypers, [skill_id](const SummonTimeHyper& entry) {
        return skill::SkillIdValue(entry.summon) == skill_id;
      });
  if (found == kSummonTimeHypers.end() ||
      !stat::GetLearnedSkill(character, skill_id).learned()) {
    return 0;
  }
  const stat::LearnedSkill hyper =
      stat::GetLearnedSkill(character, skill::SkillIdValue(found->hyper));
  return hyper.learned() ? std::max(hyper.data().time(), 0) : 0;
}

std::chrono::milliseconds GetSummonedDuration(
    const character::CharacterData& character, const wz::SkillEntry& skill,
    const uint8_t skill_level) {
  const int32_t skill_id = skill.skill_id();
  if (IsSummonedNoTerm(skill_id)) {
    return std::chrono::milliseconds{0};
  }
  const std::chrono::milliseconds time =
      std::chrono::seconds(std::max(skill.GetLevelData(skill_level).time(), 0));
  int64_t rate = 0;
  if (job::IsJobBranch(skill::GetSkillRoot(skill_id), job::Job::kMechanic)) {
    const stat::LearnedSkill robot = stat::GetLearnedSkill(
        character, skill::SkillIdValue(kSummonTimeRateSkill));
    rate = robot.learned() ? robot.data().y() : 0;
  }
  int32_t added = GetAdvancedSummonTimeByHyper(character, skill_id);
  if (skill_id == skill::SkillIdValue(SkillId::kMechanic3RockNShock)) {
    const stat::LearnedSkill persist = stat::GetLearnedSkill(
        character, skill::SkillIdValue(kTeslaCoilTimeSkill));
    added = persist.learned() ? std::max(persist.data().y(), 0) : 0;
  }
  return time + time * rate / util::kPercent + std::chrono::seconds(added);
}

void Summoned::SetExpire(const SummonedClock::time_point expire) {
  expires_ = true;
  expire_ = expire;
}

bool Summoned::IsExpired(const SummonedClock::time_point now) const {
  return expires_ && now >= expire_;
}

void Summoned::OnMove(const int16_t x, const int16_t y, const uint16_t foothold,
                      const uint8_t move_action) {
  x_ = x;
  y_ = y;
  foothold_ = foothold;
  move_action_ = move_action;
}

void Summoned::ChangeType(const SummonedType type) { type_ = type; }

void Summoned::Reregister(const int16_t x, const int16_t y,
                          const uint16_t foothold) {
  x_ = x;
  y_ = y;
  foothold_ = foothold;
}

bool Summoned::TryAttack(const SummonedClock::time_point now) {
  if (attacked_ && now - last_attack_ < constants::kMinSummonedAttackInterval) {
    return false;
  }
  attacked_ = true;
  last_attack_ = now;
  before_first_attack_ = false;
  return true;
}

bool Summoned::TryHit(const SummonedClock::time_point now) {
  if (hit_ && now - last_hit_ < constants::kMinSummonedAttackInterval) {
    return false;
  }
  hit_ = true;
  last_hit_ = now;
  return true;
}

void Summoned::RecordCloneSkill(const CloneSkillRecord& record) {
  if (clone_history_count_ == clone_history_.size()) {
    clone_history_head_ = (clone_history_head_ + 1) % clone_history_.size();
    --clone_history_count_;
  }
  clone_history_[(clone_history_head_ + clone_history_count_) %
                 clone_history_.size()] = record;
  ++clone_history_count_;
}

const CloneSkillRecord* Summoned::FrontCloneSkill(
    const uint32_t update_time) const {
  const uint32_t expired_after = 2 * GetUserCloneSummonedDelayTime(skill_id_);
  for (size_t index = 0; index < clone_history_count_; ++index) {
    const CloneSkillRecord& record =
        clone_history_[(clone_history_head_ + index) % clone_history_.size()];
    const std::optional<uint32_t> elapsed =
        CloneSkillElapsed(record, update_time);
    if (!elapsed || *elapsed <= expired_after) {
      return &record;
    }
  }
  return nullptr;
}

void Summoned::PopCloneSkills(const uint32_t update_time, const bool fired) {
  const CloneSkillRecord* front = FrontCloneSkill(update_time);
  size_t popped = clone_history_count_;
  for (size_t index = 0; index < clone_history_count_; ++index) {
    if (&clone_history_[(clone_history_head_ + index) %
                        clone_history_.size()] == front) {
      popped = index + (fired ? 1 : 0);
      break;
    }
  }
  clone_history_head_ = (clone_history_head_ + popped) % clone_history_.size();
  clone_history_count_ -= popped;
}

bool Summoned::IsCloneSkillDue(const int32_t skill_id,
                               const uint32_t update_time) const {
  const CloneSkillRecord* front = FrontCloneSkill(update_time);
  if (front == nullptr || front->skill_id != skill_id) {
    return false;
  }
  const std::optional<uint32_t> elapsed =
      CloneSkillElapsed(*front, update_time);
  const uint32_t delay = GetUserCloneSummonedDelayTime(skill_id_);
  return elapsed && *elapsed > delay && *elapsed <= 2 * delay;
}

bool Summoned::TryUseSkill(const int32_t skill_id,
                           const std::chrono::milliseconds interval,
                           const SummonedClock::time_point now) {
  const std::span<SkillUse> uses =
      std::span(skill_uses_).first(skill_use_count_);
  const auto found = std::ranges::find(uses, skill_id, &SkillUse::skill_id);
  const SummonedClock::time_point earliest =
      found != uses.end()
          ? found->last + interval
          : created_ + std::min(interval,
                                FindSummonedFirstSkillDelay(skill_id_).value_or(
                                    kFirstSummonedSkillDelay));
  if (now + constants::kSummonedSkillIntervalSlack < earliest) {
    return false;
  }
  if (found != uses.end()) {
    found->last = now;
    return true;
  }
  if (skill_use_count_ == skill_uses_.size()) {
    return false;
  }
  skill_uses_[skill_use_count_++] = SkillUse{.skill_id = skill_id, .last = now};
  return true;
}

bool Summoned::TryHealCharacter(const uint32_t character_id,
                                const std::chrono::milliseconds interval,
                                const SummonedClock::time_point now) {
  const std::span<HealRecord> records =
      std::span(heal_records_).first(heal_record_count_);
  const auto found =
      std::ranges::find(records, character_id, &HealRecord::character_id);
  if (found != records.end()) {
    if (now + constants::kSummonedSkillIntervalSlack < found->last + interval) {
      return false;
    }
    found->last = now;
    return true;
  }
  if (heal_record_count_ < heal_records_.size()) {
    heal_records_[heal_record_count_++] =
        HealRecord{.character_id = character_id, .last = now};
    return true;
  }
  *std::ranges::min_element(heal_records_, {}, &HealRecord::last) =
      HealRecord{.character_id = character_id, .last = now};
  return true;
}

void Summoned::EncodeInitData(
    net::OutPacket& packet, const SummonedEnterType enter,
    const character::AvatarLook* const avatar_look) const {
  packet.Encode2(static_cast<uint16_t>(x_));
  packet.Encode2(static_cast<uint16_t>(y_));
  packet.Encode1(move_action_);
  packet.Encode2(foothold_);
  packet.Encode1(std::to_underlying(type_.move_ability));
  packet.Encode1(std::to_underlying(type_.assist_type));
  packet.Encode1(std::to_underlying(enter));
  packet.Encode4(show_mob_id_);
  packet.Encode1(fly_mob_ ? 1 : 0);
  packet.Encode1(before_first_attack_ ? 1 : 0);
  packet.Encode4(look_id_);
  packet.Encode4(bullet_id_);
  packet.Encode1(avatar_look != nullptr ? 1 : 0);
  if (avatar_look != nullptr) {
    avatar_look->Encode(packet);
  }
  // CSummoned::Init 0xD61B42 reads the rect for 42111003 unconditionally
  if (skill_id_ == skill::SkillIdValue(SkillId::kKanna3KishinShoukan)) {
    bounds_.value_or(SummonedBounds{}).Encode(packet);
  }
  if (skill_id_ == skill::SkillIdValue(SkillId::kMechanic3RockNShock)) {
    packet.Encode1(std::to_underlying(tesla_coil_.state));
    if (tesla_coil_.state == TeslaCoilState::kHolder) {
      for (const SummonedPoint& point : tesla_coil_.triangle) {
        packet.Encode2(static_cast<uint16_t>(point.x));
        packet.Encode2(static_cast<uint16_t>(point.y));
      }
    }
  }
  packet.Encode1(jaguar_active_ ? 1 : 0);
}

void SummonedBounds::Encode(net::OutPacket& packet) const {
  packet.Encode2(static_cast<uint16_t>(left));
  packet.Encode2(static_cast<uint16_t>(right));
  packet.Encode2(static_cast<uint16_t>(top));
  packet.Encode2(static_cast<uint16_t>(bottom));
}

bool SummonedBounds::Contains(const int32_t x, const int32_t y,
                              const int32_t slack) const {
  return x >= left - slack && x <= right + slack && y >= top - slack &&
         y <= bottom + slack;
}

bool SummonedSkillUse::Decode(net::InPacket& packet, const int32_t skill_id) {
  if (skill_id == skill::SkillIdValue(SkillId::kMechanic3RockNShock)) {
    tesla_count = packet.Decode1();
    if (tesla_count == kTeslaCountWithPositions) {
      for (uint32_t& tesla_id : tesla_ids) {
        tesla_id = packet.Decode4();
      }
    }
  }
  position.x = static_cast<int16_t>(packet.Decode2());
  position.y = static_cast<int16_t>(packet.Decode2());
  position.left = packet.Decode1() != 0;
  unknown_vec_ctrl = packet.Decode1();
  [[maybe_unused]] const uint8_t zero = packet.Decode1();
  if (skill_id == skill::SkillIdValue(SkillId::kFlameWizard3CinderMaelstrom)) {
    target_mob_id = packet.Decode4();
  }
  return ReadToEnd(packet);
}

int64_t SummonedAttackRequest::TotalDamage(
    const SummonedAttackTarget& target) const {
  int64_t total = 0;
  for (const int32_t damage : std::span(target.damage).first(hit_count)) {
    total += damage;
  }
  return total;
}

void SummonedAttackRequest::DecodeSummonedId(net::InPacket& packet) {
  summoned_id = packet.Decode4();
}

bool SummonedAttackRequest::DecodeBody(net::InPacket& packet,
                                       const int32_t summoned_skill_id) {
  update_time = packet.Decode4();
  skill_id = static_cast<int32_t>(packet.Decode4());
  const uint8_t action_byte = packet.Decode1();
  left = (action_byte & kLeftBit) != 0;
  action = action_byte & kActionMask;
  const uint8_t counts = packet.Decode1();
  hit_count = counts & kCountNibbleMask;
  target_count = static_cast<uint8_t>(counts >> kCountNibbleBits);
  has_tesla_family =
      summoned_skill_id == skill::SkillIdValue(SkillId::kMechanic3RockNShock) &&
      action == kTeslaCoilAttackAction;
  if (has_tesla_family) {
    for (uint32_t& coil : tesla_family) {
      coil = packet.Decode4();
    }
  }
  user_x = static_cast<int16_t>(packet.Decode2());
  user_y = static_cast<int16_t>(packet.Decode2());
  summoned_x = static_cast<int16_t>(packet.Decode2());
  summoned_y = static_cast<int16_t>(packet.Decode2());
  unknown_header = packet.Decode4();
  for (SummonedAttackTarget& target : std::span(targets).first(target_count)) {
    target.mob_id = packet.Decode4();
    target.template_id = static_cast<int32_t>(packet.Decode4());
    target.hit_action = packet.Decode1();
    target.lifting = packet.Decode1();
    target.alone = packet.Decode1();
    target.fore_action = packet.Decode1();
    target.frame_index = packet.Decode1();
    target.ref_img_mob_id = packet.Decode4();
    target.calc_damage_stat_index = packet.Decode1();
    target.mob_x = static_cast<int16_t>(packet.Decode2());
    target.mob_y = static_cast<int16_t>(packet.Decode2());
    target.unknown_mob_x = static_cast<int16_t>(packet.Decode2());
    target.unknown_mob_y = static_cast<int16_t>(packet.Decode2());
    target.delay = packet.Decode2();
    for (int32_t& damage : std::span(target.damage).first(hit_count)) {
      damage = static_cast<int32_t>(packet.Decode4());
    }
    target.up_down_y_range = packet.Decode4();
  }
  unknown_skill_value = packet.Decode4();
  return ReadToEnd(packet);
}

bool SummonedHitRequest::Decode(net::InPacket& packet) {
  summoned_id = packet.Decode4();
  attack_index = static_cast<int8_t>(packet.Decode1());
  damage = static_cast<int32_t>(packet.Decode4());
  if (attack_index > kSummonedHitNoMob) {
    mob_template_id = static_cast<int32_t>(packet.Decode4());
    left = packet.Decode1() != 0;
  }
  has_mob_id = packet.remaining() == sizeof(uint32_t);
  if (has_mob_id) {
    mob_id = packet.Decode4();
  }
  return ReadToEnd(packet);
}

bool SummonedSkillRequest::Decode(net::InPacket& packet) {
  summoned_id = packet.Decode4();
  skill_id = static_cast<int32_t>(packet.Decode4());
  const uint8_t action_byte = packet.Decode1();
  left = (action_byte & kLeftBit) != 0;
  action = action_byte & kActionMask;
  tail = packet.DecodeBuffer(packet.remaining());
  return !packet.failed();
}

bool SummonedActionRequest::Decode(net::InPacket& packet) {
  summoned_id = packet.Decode4();
  const uint8_t action_byte = packet.Decode1();
  left = (action_byte & kLeftBit) != 0;
  action = action_byte & kActionMask;
  return ReadToEnd(packet);
}

}  // namespace lonems::game::summoned
