#include "wz/mob_info.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "util/ascii.h"
#include "util/find.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/wz_loader.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

struct MobRanges {
  Range skills;
  Range attacks;
  Range revives;
  Range prev_link_mobs;
  Range selected_mobs;
  Range selected_skills;
  Range ban_maps;
  Range mob_zones;
  Range change_images;
  Range buff_stages;
  Range damage_modifications;
  Range trans;
  Range link_mob;
  Range passives;
};

template <typename T, typename Add>
Range CollectAdded(std::vector<T>& values, WzProperty dir, Add add) {
  const size_t before = values.size();
  for (const WzProperty entry : dir) {
    add(entry);
  }
  return {.offset = before, .count = values.size() - before};
}

[[noreturn]] void ThrowMobFormData(const int32_t template_id,
                                   const std::string_view what) {
  throw std::runtime_error(std::format("Mob.wz mob {}: {}", template_id, what));
}

Range CollectMobTrans(std::vector<MobTransInfo>& out, const WzProperty dir,
                      const int32_t template_id) {
  const size_t before = out.size();
  if (!dir.valid()) {
    return {.offset = before, .count = 0};
  }
  MobTransInfo trans;
  for (int32_t index = 0;; ++index) {
    const WzProperty target = dir[std::to_string(index)];
    if (!target.valid()) {
      break;
    }
    if (trans.target_count == trans.targets.size()) {
      ThrowMobFormData(template_id, "trans names too many targets");
    }
    trans.targets[trans.target_count++] = target.GetInt(0);
  }
  for (const WzProperty entry : dir["skill"]) {
    if (trans.skill_count == trans.skills.size()) {
      ThrowMobFormData(template_id, "trans names too many skills");
    }
    trans.skills[trans.skill_count++] = {.skill = entry.GetInt("skill", 0),
                                         .level = entry.GetInt("level", 0)};
  }
  trans.time_s = dir.GetInt("time", 0);
  trans.cooltime_s = dir.GetInt("cooltime", 0);
  trans.link_hp = dir.GetInt("linkHP", 0) != 0;
  trans.hp_trigger_on = dir.GetInt("hpTriggerOn", 0);
  trans.hp_trigger_off = dir.GetInt("hpTriggerOff", 0);
  trans.with_mob = dir.GetInt("withMob", 0);
  if (trans.target_count == 0 || trans.time_s <= 0 || trans.cooltime_s <= 0) {
    ThrowMobFormData(template_id, "trans has no target, time or cooltime");
  }
  out.push_back(trans);
  return {.offset = before, .count = 1};
}

Range CollectMobLink(std::vector<MobLinkInfo>& out, const WzProperty dir) {
  const size_t before = out.size();
  if (!dir.valid()) {
    return {.offset = before, .count = 0};
  }
  out.push_back({.mob = dir.GetInt("mob", 0),
                 .skill = dir.GetInt("skill", 0),
                 .level = dir.GetInt("level", 0),
                 .range = dir.GetInt("range", 0),
                 .link_revive = dir.GetInt("linkRevive", 0) != 0,
                 .revive_delay_s = dir.GetInt("reviveDelay", 0),
                 .revive_hp = dir.GetInt("reviveHP", 0),
                 .hp_trigger_on = dir.GetInt("hpTriggerOn", 0),
                 .hp_trigger_off = dir.GetInt("hpTriggerOff", 0)});
  return {.offset = before, .count = 1};
}

Range CollectMobPassives(std::vector<MobSkillRef>& out, const WzProperty dir,
                         const int32_t template_id) {
  const size_t before = out.size();
  for (const WzProperty entry : dir) {
    if (out.size() - before == game::constants::kMaxMobPassiveSkills) {
      ThrowMobFormData(template_id, "passive names too many skills");
    }
    out.push_back(
        {.skill = entry.GetInt("skill", 0), .level = entry.GetInt("level", 0)});
  }
  return {.offset = before, .count = out.size() - before};
}

void CheckMobFormTemplates(const MobInfo& info, const MobTemplate& mob) {
  const auto require = [&info, &mob](const int32_t id,
                                     const std::string_view key) {
    if (info.GetMobTemplate(id) == nullptr) {
      ThrowMobFormData(mob.template_id(),
                       std::format("{} names {}, no Mob.wz template", key, id));
    }
  };
  if (const MobTransInfo* trans = mob.trans()) {
    for (const int32_t target : trans->target_list()) {
      require(target, "trans");
    }
    if (trans->with_mob != 0) {
      require(trans->with_mob, "trans/withMob");
    }
  }
  if (const MobLinkInfo* link = mob.link_mob()) {
    require(link->mob, "linkMob/mob");
  }
}

// info/mobZone/1, 2, ... in order, up to the first missing number
Range CollectMobZones(std::vector<MobZoneRect>& zones, WzProperty dir) {
  const size_t before = zones.size();
  for (int32_t zone = 1;; ++zone) {
    const WzProperty entry = dir[std::to_string(zone)];
    if (!entry) {
      break;
    }
    const WzVector lt = entry["lt"].GetVector();
    const WzVector rb = entry["rb"].GetVector();
    zones.push_back({.lt_x = lt.x, .lt_y = lt.y, .rb_x = rb.x, .rb_y = rb.y});
  }
  return {.offset = before, .count = zones.size() - before};
}

// A rule before its categories are sliced: the range into job_categories_
struct DamageModificationRange {
  Range job_categories;
  MobDamageModificationType type = MobDamageModificationType::kUnknown;
  int32_t value = 0;
};

// MobDamageModification::ParseValue 0x581240: "unknown" or "fixed", any case
MobDamageModificationType ParseDamageModificationType(
    const std::string_view type) {
  return util::EqualsIgnoreCase(type, "fixed")
             ? MobDamageModificationType::kFixed
             : MobDamageModificationType::kUnknown;
}

// MobDamageModification::Parse 0x581400 per rule, false fails the template
bool CollectDamageModifications(std::vector<DamageModificationRange>& rules,
                                std::vector<int32_t>& categories,
                                const WzProperty dir) {
  for (const WzProperty rule : dir) {
    if (rule.type() != WzNodeType::kDirectory) {
      continue;
    }
    const WzProperty cond = rule["cond"];
    const WzProperty value = rule["value"];
    if (!cond || !value) {
      return false;
    }
    const size_t before = categories.size();
    for (const WzProperty category : cond["jobCategory"]) {
      categories.push_back(category.GetInt(0));
    }
    rules.push_back(
        {.job_categories = {.offset = before,
                            .count = categories.size() - before},
         .type = ParseDamageModificationType(value["type"].GetString()),
         .value = value.GetInt("value", 0)});
  }
  return true;
}

Range CollectBuffStages(std::vector<MobBuffStage>& stages,
                        const WzProperty dir) {
  const size_t before = stages.size();
  if (dir.type() != WzNodeType::kDirectory) {
    return {.offset = before, .count = 0};
  }
  for (const WzProperty row : dir) {
    if (row.type() != WzNodeType::kDirectory) {
      continue;
    }
    MobBuffStage stage;
    stage.con_kill_count = row.GetInt("conKillCount", 0);
    stage.hp_band = row["conHpMin"].valid() || row["conHpMax"].valid();
    stage.con_hp_min = row.GetInt("conHpMin", 0);
    stage.con_hp_max = row.GetInt("conHpMax", 0);
    stage.pad_rate = row.GetInt("PADRate", 0);
    stage.mad_rate = row.GetInt("MADRate", 0);
    stage.pa_damage = row.GetInt("PADamage", 0);
    stage.ma_damage = row.GetInt("MADamage", 0);
    stage.pd_rate = row.GetInt("PDRate", 0);
    stage.md_rate = row.GetInt("MDRate", 0);
    if (stage.con_kill_count > 0 || stage.hp_band) {
      stages.push_back(stage);
    }
  }
  return {.offset = before, .count = stages.size() - before};
}

constexpr std::array<std::string_view, 80> kMobSpeakActionNames = {
    "move",
    "stand",
    "jump",
    "fly",
    "rope",
    "regen",
    "bomb",
    "hit1",
    "hit2",
    "hitF",
    "die1",
    "die2",
    "dieF",
    "attack1",
    "attack2",
    "attack3",
    "attack4",
    "attack5",
    "attack6",
    "attack7",
    "attack8",
    "attack9",
    "attack10",
    "attack11",
    "attack12",
    "attack13",
    "attack14",
    "attack15",
    "attack16",
    "attackF",
    "skill1",
    "skill2",
    "skill3",
    "skill4",
    "skill5",
    "skill6",
    "skill7",
    "skill8",
    "skill9",
    "skill10",
    "skill11",
    "skill12",
    "skill13",
    "skill14",
    "skill15",
    "skill16",
    "skillF",
    "chase",
    "miss",
    "say",
    "eye",
    "skillAfter1",
    "skillAfter2",
    "skillAfter3",
    "skillAfter4",
    "skillAfter5",
    "skillAfter6",
    "skillAfter7",
    "skillAfter8",
    "skillAfter9",
    "skillAfter10",
    "skillAfter11",
    "skillAfter12",
    "skillAfter13",
    "skillAfter14",
    "skillAfter15",
    "skillAfter16",
    "sleep",
    "wakeup",
    "patrolSense",
    "patrolUserdetect",
    "patrolAttractdetect",
    "patrolAttractarrive",
    "transform",
    "skillUse",
    "skillFail",
    "revive",
    "sealed",
    "runaway",
    "be_absolbed"};

constexpr int32_t kMobSpeakDefaultProb = 100;
// CMobTemplate::RegisterMob 0xB08E77 -> bFirstSelfDestruction
constexpr int32_t kSelfDestructionFirstBit = 1 << 1;
// CMobTemplate::RegisterMob 0xB08EAD reads collisionGroup only with it
constexpr int32_t kSelfDestructionCollisionGroupBit = 1 << 3;

int32_t CountMobSpeakStrings(const WzProperty speak) {
  int32_t count = 0;
  while (!speak[std::to_string(count)].GetString().empty()) {
    ++count;
  }
  return count;
}

void AddMobSpeak(std::vector<MobSpeak>& speaks, const WzProperty speak,
                 const int32_t action) {
  MobSpeak entry;
  entry.action = action;
  entry.prob = speak.GetInt("prob", kMobSpeakDefaultProb);
  entry.float_notice = speak.GetInt("floatNotice", 0);
  entry.string_count = CountMobSpeakStrings(speak);
  speaks.push_back(entry);
}

Range CollectMobSpeaks(std::vector<MobSpeak>& speaks, const WzProperty image,
                       const WzProperty link_image) {
  const size_t before = speaks.size();
  const WzProperty info_speak = image["info"]["speak"];
  if (!info_speak.valid()) {
    return {.offset = before, .count = 0};
  }
  for (int32_t index = 0;; ++index) {
    const WzProperty entry = info_speak[std::to_string(index)];
    if (!entry.valid() || entry.type() != WzNodeType::kDirectory) {
      break;
    }
    AddMobSpeak(speaks, entry, kMobSpeakInfoAction);
  }
  for (size_t action = 0; action < kMobSpeakActionNames.size(); ++action) {
    WzProperty node = image[kMobSpeakActionNames[action]];
    if (!node.valid() && link_image.valid()) {
      node = link_image[kMobSpeakActionNames[action]];
    }
    if (const WzProperty speak = node["speak"]; speak.valid()) {
      AddMobSpeak(speaks, speak, static_cast<int32_t>(action));
    }
  }
  return {.offset = before, .count = speaks.size() - before};
}

MobZoneRate LoadMobZoneRate(WzProperty entry, const std::string_view side) {
  return {.damage = entry["damage"].GetInt(side, 0),
          .consume = entry["consume"].GetInt(side, 0),
          .auto_dec = entry["autoDec"].GetInt(side, 0),
          .heal_rate = entry["healRate"].GetInt(side, 0)};
}

// LoadMobActionWithLock 0x48F23C: frame +0x80 tDelay when the canvas has none
constexpr int32_t kDefaultMobFrameDelay = 120;
// LoadMobActionWithLock 0x48F2C6 / 0x48F373: frame a0 +0x84 and a1 +0x88 unset
constexpr int32_t kUnsetFrameAlpha = -1;
// PrepareActionLayer 0xADF8C0 hands a0 / a1 to InsertCanvas, 255 is opaque
constexpr int32_t kOpaqueFrameAlpha = 255;
// An info/link or action link chain is followed at most this many mobs deep
constexpr int32_t kMaxLinkHops = 8;
constexpr std::string_view kReviveInheritChangeableKey = "inheritChangaeble";
constexpr int32_t kDefaultMobSkillEntryActionNumber = 1;
constexpr int32_t kMaxMobSkillEntryActionNumber = 17;

constexpr std::string_view kMobSourcePathPrefix = "Mob/";

struct OwnDie1 {
  int32_t template_id = 0;
  bool present = false;
  int32_t action_link = 0;
  int32_t info_link = 0;
  int32_t fade_start = 0;
  int32_t duration = 0;
};

bool IsTranslucentAlpha(const int32_t alpha) {
  return alpha >= 0 && alpha < kOpaqueFrameAlpha;
}

// LoadMobActionWithLock 0x48EBC0 takes every canvas child in order
int32_t GetFadeStart(const WzProperty action) {
  int32_t elapsed = 0;
  for (const WzProperty child : action) {
    const WzProperty frame = child.ResolveUol();
    if (!frame.valid() || frame.type() != WzNodeType::kCanvas) {
      continue;
    }
    if (IsTranslucentAlpha(frame.GetInt("a0", kUnsetFrameAlpha)) ||
        IsTranslucentAlpha(frame.GetInt("a1", kUnsetFrameAlpha))) {
      return elapsed;
    }
    elapsed += frame.GetInt("delay", kDefaultMobFrameDelay);
  }
  return elapsed;
}

struct MobImageEntry {
  std::string_view name;
  WzProperty image;
};

WzProperty ResolveMobSourceCanvas(const std::span<const MobImageEntry> images,
                                  const std::string_view source) {
  if (!source.starts_with(kMobSourcePathPrefix)) {
    return {};
  }
  const std::string_view path = source.substr(kMobSourcePathPrefix.size());
  const size_t slash = path.find('/');
  const std::string_view image_name =
      slash == std::string_view::npos ? path : path.substr(0, slash);
  const MobImageEntry* found =
      util::FindSorted(images, image_name, &MobImageEntry::name);
  if (found == nullptr) {
    return {};
  }
  const WzProperty target = slash == std::string_view::npos
                                ? found->image
                                : found->image.Resolve(path.substr(slash + 1));
  return target.ResolveUol();
}

constexpr int32_t kUncountedMobFrameDelay = 0;

int32_t GetMobFrameDelay(const std::span<const MobImageEntry> images,
                         const WzProperty frame, const int32_t missing_delay) {
  if (const WzProperty delay = frame["delay"]; delay.valid()) {
    return delay.GetInt(0);
  }
  const WzProperty source = frame["source"];
  if (!source.valid()) {
    return missing_delay;
  }
  const WzProperty canvas = ResolveMobSourceCanvas(images, source.GetString());
  return canvas.valid() ? canvas.GetInt("delay", missing_delay) : missing_delay;
}

int32_t GetActionDuration(const std::span<const MobImageEntry> images,
                          const WzProperty action,
                          const int32_t missing_delay) {
  int32_t elapsed = 0;
  for (const WzProperty child : action) {
    const WzProperty frame = child.ResolveUol();
    if (frame.valid() && frame.type() == WzNodeType::kCanvas) {
      elapsed += GetMobFrameDelay(images, frame, missing_delay);
    }
  }
  return elapsed;
}

constexpr std::array<std::string_view, 2> kMobAttackRepeatingArts = {"screen",
                                                                     "effect"};

void LoadMobAttackHitTimes(MobAttackInfo& attack,
                           const std::span<const MobImageEntry> images,
                           const WzProperty action, const WzProperty node) {
  if (action.valid()) {
    attack.action_duration =
        GetActionDuration(images, action, kDefaultMobFrameDelay);
    attack.art_repeat_time = std::max(action.GetInt("repeatFrameTime", 0), 0);
  }
  if (!node.valid()) {
    return;
  }
  for (const std::string_view art : kMobAttackRepeatingArts) {
    attack.art_repeat_time =
        std::max(attack.art_repeat_time,
                 node[art].ResolveUol().GetInt("repeatFrameTime", 0));
  }
}

OwnDie1 LoadOwnDie1(const std::span<const MobImageEntry> images,
                    const int32_t template_id, const WzProperty image,
                    const int32_t info_link) {
  const WzProperty die1 = image["die1"].ResolveUol();
  if (!die1.valid()) {
    return {.template_id = template_id, .info_link = info_link};
  }
  return {.template_id = template_id,
          .present = true,
          .action_link = die1.GetInt("link", 0),
          .info_link = info_link,
          .fade_start = GetFadeStart(die1),
          .duration = GetActionDuration(images, die1, kUncountedMobFrameDelay)};
}

void OverlayMobAttackNodeInt(int32_t& value, const WzProperty node,
                             const std::string_view key) {
  if (const WzProperty found = node[key]; found.valid()) {
    value = std::max(found.GetInt(0), 0);
  }
}

void LoadMobAttackNodeInfo(MobAttackInfo& attack, const WzProperty node) {
  if (!node.valid()) {
    return;
  }
  OverlayMobAttackNodeInt(attack.only_fsm, node, "onlyFsm");
  OverlayMobAttackNodeInt(attack.attack_after, node, "attackAfter");
  OverlayMobAttackNodeInt(attack.effect_after, node, "effectAfter");
  OverlayMobAttackNodeInt(attack.attack_count, node, "attackCount");
  OverlayMobAttackNodeInt(attack.rand_delay_attack, node, "randDelayAttack");
  const WzProperty range = node["range"];
  if (!range.valid()) {
    return;
  }
  OverlayMobAttackNodeInt(attack.attack_count, range, "attackCount");
  OverlayMobAttackNodeInt(attack.range.area_count, range, "areaCount");
  attack.range.start = range.GetInt("start", 0);
  const WzProperty lt = range["lt"];
  const WzProperty rb = range["rb"];
  if (lt.valid() && rb.valid()) {
    const WzVector top_left = lt.GetVector();
    const WzVector bottom_right = rb.GetVector();
    attack.range.left = top_left.x;
    attack.range.top = top_left.y;
    attack.range.right = bottom_right.x;
    attack.range.bottom = bottom_right.y;
  }
}

constexpr int32_t kMaxMobCallSkillValue = 0x7FFF;
constexpr int32_t kMaxMobCallSkillLevel = 0xFF;

void LoadMobAttackCallSkills(MobAttackInfo& attack, const WzProperty dir,
                             const int32_t template_id) {
  if (!dir.valid()) {
    return;
  }
  for (const WzProperty entry : dir) {
    if (entry.type() != WzNodeType::kDirectory) {
      continue;
    }
    const int32_t skill = entry.GetInt("skill", 0);
    const int32_t level = entry.GetInt("level", 0);
    const int32_t delay = entry.GetInt("delay", 0);
    if (skill <= 0 || skill > kMaxMobCallSkillValue || level <= 0 ||
        level > kMaxMobCallSkillLevel || delay < 0) {
      util::LogWarn(
          "[WZ] Mob {} attack callSkill {} dropped: skill {} level {} delay {}",
          template_id, entry.name(), skill, level, delay);
      continue;
    }
    if (attack.call_skill_count == attack.call_skills.size()) {
      util::LogWarn(
          "[WZ] Mob {} attack callSkill {} dropped: past the {} an attack "
          "keeps",
          template_id, entry.name(), attack.call_skills.size());
      continue;
    }
    attack.call_skills[attack.call_skill_count++] =
        MobAttackCallSkill{.skill = static_cast<int16_t>(skill),
                           .level = static_cast<uint8_t>(level),
                           .delay_ms = delay};
  }
}

bool ClampMobAfterAttack(int32_t& after_attack, const size_t attack_count) {
  if (after_attack == kNoMobAfterAttack ||
      (after_attack >= 0 && std::cmp_less(after_attack, attack_count))) {
    return true;
  }
  after_attack = kNoMobAfterAttack;
  return false;
}

void CheckMobAfterAttacks(const int32_t template_id,
                          const std::span<MobAttackInfo> attacks,
                          const std::span<MobSkillInfo> skills) {
  bool clamped = false;
  for (MobAttackInfo& attack : attacks) {
    clamped |= !ClampMobAfterAttack(attack.after_attack, attacks.size());
  }
  for (MobSkillInfo& skill : skills) {
    clamped |= !ClampMobAfterAttack(skill.after_attack, attacks.size());
  }
  if (clamped) {
    util::LogWarn(
        "[WZ] Mob {}: an afterAttack names no attack of its {}, it chains to "
        "nothing",
        template_id, attacks.size());
  }
  constexpr size_t kAttackBlockMaskBits = std::numeric_limits<uint32_t>::digits;
  if (attacks.size() > kAttackBlockMaskBits) {
    util::LogWarn(
        "[WZ] Mob {} has {} attacks: attacks from {} on are never blocked",
        template_id, attacks.size(), kAttackBlockMaskBits);
  }
}

// GetVariantLinkData 0xAFB400 takes the action from the image, else the link
bool HasMobAction(const WzProperty image, const WzProperty link_image,
                  const std::string_view action) {
  return image[action].valid() ||
         (link_image.valid() && link_image[action].valid());
}

// CMobTemplate::RegisterMob 0xB05D63
MobMoveAbility GetMoveAbility(const MobTemplate& mob,
                              const WzProperty link_image) {
  const WzProperty image = mob.property();
  const bool jump = HasMobAction(image, link_image, "jump");
  const bool move = HasMobAction(image, link_image, "move");
  MobMoveAbility ability = MobMoveAbility::kStop;
  if (HasMobAction(image, link_image, "fly")) {
    ability = MobMoveAbility::kFly;
  } else if (jump || mob.user_controll() != 0) {
    ability = MobMoveAbility::kJump;
  } else if (move) {
    ability = MobMoveAbility::kWalk;
  }
  if (mob.forward() != 0) {
    ability = MobMoveAbility::kForward;
  }
  if (mob.escort() != 0) {
    ability = MobMoveAbility::kEscort;
  }
  return ability;
}

}  // namespace

MobTemplate MobTemplate::WithCombatStats(const int32_t level,
                                         const int64_t max_hp,
                                         const int32_t exp,
                                         const int32_t pd_rate,
                                         const int32_t md_rate) const {
  MobTemplate result = *this;
  result.level_ = level;
  result.max_hp_ =
      std::min<int64_t>(max_hp, std::numeric_limits<int32_t>::max());
  result.final_max_hp_ = max_hp;
  const int64_t wz_max_hp = final_max_hp_ > 0 ? final_max_hp_ : max_hp_;
  if (hp_recovery_ > 0 && wz_max_hp > 0) {
    // A rescaled mob regenerates the same share of its max HP as in Mob.wz
    const double scaled = static_cast<double>(hp_recovery_) *
                          static_cast<double>(max_hp) /
                          static_cast<double>(wz_max_hp);
    result.hp_recovery_ = static_cast<int32_t>(std::clamp(
        scaled, 0.0, static_cast<double>(std::numeric_limits<int32_t>::max())));
  }
  result.exp_ = exp;
  result.pd_rate_ = pd_rate;
  result.md_rate_ = md_rate;
  return result;
}

MobTemplate MobTemplate::WithScaledStats(const MobScaledStats& stats) const {
  MobTemplate result = WithCombatStats(stats.level, stats.max_hp, stats.exp,
                                       stats.pd_rate, stats.md_rate);
  result.max_mp_ = stats.max_mp;
  result.pa_damage_ = stats.pa_damage;
  result.ma_damage_ = stats.ma_damage;
  result.acc_ = stats.acc;
  result.eva_ = stats.eva;
  return result;
}

MobTemplate MobTemplate::WithSkills(
    const std::span<const MobSkillInfo> skills) const {
  MobTemplate result = *this;
  result.skills_ = skills;
  return result;
}

bool MobTemplate::IsRefImgMobId(const int32_t mob_id) const {
  return mob_id == template_id_ ||
         std::ranges::any_of(change_images_, [mob_id](const MobChangeImg& e) {
           return e.mob_id == mob_id;
         });
}

void MobInfo::LoadInfo(MobTemplate& mob, WzProperty info) {
  struct MobFieldAssign {
    std::string_view key;
    void (*apply)(MobTemplate&, WzProperty);
  };
  static const auto kFields = [] {
    auto entries = std::to_array<MobFieldAssign>({
#define LONEMS_MOB_LOAD_INT(accessor, key) \
  {key, +[](MobTemplate& m, WzProperty p) { m.accessor##_ = p.GetInt(0); }},
        LONEMS_MOB_INFO_INTS(LONEMS_MOB_LOAD_INT)
#undef LONEMS_MOB_LOAD_INT
#define LONEMS_MOB_LOAD_LONG(accessor, key) \
  {key, +[](MobTemplate& m, WzProperty p) { m.accessor##_ = p.GetLong(0); }},
            LONEMS_MOB_INFO_LONGS(LONEMS_MOB_LOAD_LONG)
#undef LONEMS_MOB_LOAD_LONG
#define LONEMS_MOB_LOAD_DOUBLE(accessor, key) \
  {key, +[](MobTemplate& m, WzProperty p) { m.accessor##_ = p.GetDouble(0); }},
                LONEMS_MOB_INFO_DOUBLES(LONEMS_MOB_LOAD_DOUBLE)
#undef LONEMS_MOB_LOAD_DOUBLE
#define LONEMS_MOB_LOAD_STRING(accessor, key) \
  {key, +[](MobTemplate& m, WzProperty p) { m.accessor##_ = p.GetString(); }},
                    LONEMS_MOB_INFO_STRINGS(LONEMS_MOB_LOAD_STRING)
#undef LONEMS_MOB_LOAD_STRING
                        {.key = "ban",
                         .apply =
                             +[](MobTemplate& m, WzProperty p) {
                               m.ban_type_ = p.GetInt("banType", 0);
                               m.ban_msg_type_ = p.GetInt("banMsgType", 0);
                               m.ban_msg_ = p["banMsg"].GetString();
                             }},
        {.key = "selfDestruction",
         .apply =
             +[](MobTemplate& m, WzProperty p) {
               m.has_self_destruction_ = true;
               m.self_destruction_action_ = p.GetInt("action", 0);
               m.self_destruction_hp_ = p.GetInt("hp", 0);
               m.self_destruction_remove_after_ = p.GetInt("removeAfter", 0);
               m.first_self_destruction_ =
                   (m.self_destruction_action_ & kSelfDestructionFirstBit) != 0;
               if ((m.self_destruction_action_ &
                    kSelfDestructionCollisionGroupBit) != 0) {
                 m.self_destruction_collision_group_ =
                     p.GetInt("collisionGroup", 0);
               }
             }},
        {.key = "copyCharacter",
         .apply =
             +[](MobTemplate& m, WzProperty p) {
               m.has_copy_character_ = true;
               m.copy_character_hp_ratio_ = p.GetInt("hpRatio", 0);
               m.copy_character_mp_ratio_ = p.GetInt("mpRatio", 0);
             }},
        {.key = "mobJobCategory",
         .apply =
             +[](MobTemplate& m, WzProperty p) {
               m.mob_job_category_ = p.GetInt(kNoMobJobCategory);
             }},
        {.key = "mobZone",
         .apply = +[](MobTemplate& m, WzProperty) { m.has_mob_zone_ = true; }},
    });
    std::ranges::stable_sort(entries, {}, &MobFieldAssign::key);
    return entries;
  }();
  std::bitset<kFields.size()> seen;
  for (const WzProperty child : info) {
    const auto [first, last] = std::ranges::equal_range(
        kFields, child.name(), {}, &MobFieldAssign::key);
    for (const auto* it = first; it != last; ++it) {
      const auto slot = static_cast<size_t>(it - kFields.begin());
      if (!seen.test(slot)) {
        seen.set(slot);
        it->apply(mob, child);
      }
    }
  }
}

MobInfo MobInfo::Load(const WzPackage& mob_wz) {
  MobInfo info;
  const WzProperty mob_root = mob_wz.root();
  std::vector<MobImageEntry> mob_images;
  mob_images.reserve(mob_root.child_count());
  for (const WzProperty image : mob_root) {
    mob_images.push_back({.name = image.name(), .image = image});
  }
  std::ranges::stable_sort(mob_images, {}, &MobImageEntry::name);
  std::vector<MobRanges> ranges;
  std::vector<DamageModificationRange> rules;
  std::vector<OwnDie1> own_die1;
  for (const WzProperty image : mob_root) {
    const std::optional<int32_t> template_id = ParseImageId(image.name());
    if (!template_id) {
      continue;
    }
    MobTemplate mob;
    mob.template_id_ = *template_id;
    mob.property_ = image;
    const WzProperty mob_info = image["info"];
    LoadInfo(mob, mob_info);
    mob.wz_max_hp_hidden_ = mob.max_hp_ <= 0 && mob.final_max_hp_ <= 0 &&
                            mob_info["maxHP"].type() == WzNodeType::kString;
    own_die1.push_back(LoadOwnDie1(mob_images, *template_id, image, mob.link_));

    MobRanges range;
    range.skills =
        CollectAdded(info.skills_, mob_info["skill"], [&](WzProperty e) {
          MobSkillInfo skill;
#define LONEMS_MOB_LOAD(accessor, key) skill.accessor = e.GetInt(key, 0);
          LONEMS_MOB_SKILL_INTS(LONEMS_MOB_LOAD)
#undef LONEMS_MOB_LOAD
          skill.after_attack = e.GetInt("afterAttack", kNoMobAfterAttack);
          info.skills_.push_back(skill);
        });
    range.attacks =
        CollectAdded(info.attacks_, mob_info["attack"], [&](WzProperty e) {
          MobAttackInfo attack;
#define LONEMS_MOB_LOAD(accessor, key) attack.accessor = e.GetInt(key, 0);
          LONEMS_MOB_ATTACK_INTS(LONEMS_MOB_LOAD)
#undef LONEMS_MOB_LOAD
          attack.after_attack = e.GetInt("afterAttack", kNoMobAfterAttack);
          attack.elem_attr = e["elemAttr"].GetString();
          LoadMobAttackCallSkills(attack, e["callSkill"], *template_id);
          info.attacks_.push_back(attack);
        });
    const auto add_id = [&](WzProperty e) { info.ids_.push_back(e.GetInt(0)); };
    const WzProperty revive_dir = mob_info["revive"];
    mob.revive_inherits_changeable_ =
        revive_dir[kReviveInheritChangeableKey].GetInt(0) != 0;
    range.revives = CollectAdded(info.ids_, revive_dir, [&](WzProperty e) {
      if (e.name() != kReviveInheritChangeableKey) {
        add_id(e);
      }
    });
    range.prev_link_mobs =
        CollectAdded(info.ids_, mob_info["prevLinkMob"], add_id);
    range.selected_mobs =
        CollectAdded(info.ids_, mob_info["damagedBySelectedMob"], add_id);
    range.selected_skills =
        CollectAdded(info.ids_, mob_info["damagedBySelectedSkill"], add_id);
    range.ban_maps = CollectAdded(
        info.ban_maps_, mob_info["ban"]["banMap"], [&](WzProperty e) {
          info.ban_maps_.push_back(
              {.field = e.GetInt("field", 0),
               .portal = e["portal"].GetString(),
               .instance_field = e.GetInt("instanceField", 0)});
        });
    range.mob_zones = CollectMobZones(info.mob_zones_, mob_info["mobZone"]);
    if (mob.boss_ != 0) {
      range.change_images = CollectAdded(
          info.change_images_, mob_info["changeImg"], [&](WzProperty e) {
            info.change_images_.push_back({.hp_min = e.GetInt("hpMin", 0),
                                           .hp_max = e.GetInt("hpMax", 0),
                                           .mob_id = e.GetInt("mobID", 0)});
          });
    }
    range.buff_stages = CollectBuffStages(info.buff_stages_, mob_info["buff"]);
    const size_t rules_before = rules.size();
    const size_t categories_before = info.job_categories_.size();
    if (!CollectDamageModifications(rules, info.job_categories_,
                                    mob_info["damageModification"])) {
      util::LogWarn(
          "[WZ] Mob {} dropped: a damageModification rule has no cond or "
          "value, so the client fails to register it",
          *template_id);
      rules.resize(rules_before);
      info.job_categories_.resize(categories_before);
      info.buff_stages_.resize(range.buff_stages.offset);
      continue;
    }
    range.damage_modifications = {.offset = rules_before,
                                  .count = rules.size() - rules_before};
    range.trans = CollectMobTrans(info.trans_, mob_info["trans"], *template_id);
    range.link_mob = CollectMobLink(info.link_mobs_, mob_info["linkMob"]);
    range.passives =
        CollectMobPassives(info.passives_, mob_info["passive"], *template_id);
    ranges.push_back(range);
    info.mobs_.push_back(mob);
  }

  info.mobs_.shrink_to_fit();
  info.skills_.shrink_to_fit();
  info.attacks_.shrink_to_fit();
  info.ids_.shrink_to_fit();
  info.ban_maps_.shrink_to_fit();
  info.mob_zones_.shrink_to_fit();
  info.change_images_.shrink_to_fit();
  info.buff_stages_.shrink_to_fit();
  info.job_categories_.shrink_to_fit();
  info.damage_modifications_.reserve(rules.size());
  for (const DamageModificationRange& rule : rules) {
    info.damage_modifications_.push_back(
        {.job_categories = Slice(info.job_categories_, rule.job_categories),
         .type = rule.type,
         .value = rule.value});
  }
  size_t chained_templates = 0;
  for (size_t i = 0; i < info.mobs_.size(); ++i) {
    MobTemplate& mob = info.mobs_[i];
    const MobRanges& range = ranges[i];
    const std::span<MobAttackInfo> own_attacks =
        std::span(info.attacks_)
            .subspan(range.attacks.offset, range.attacks.count);
    CheckMobAfterAttacks(mob.template_id_, own_attacks,
                         std::span(info.skills_)
                             .subspan(range.skills.offset, range.skills.count));
    if (std::ranges::any_of(own_attacks, [](const MobAttackInfo& attack) {
          return attack.after_attack != kNoMobAfterAttack;
        })) {
      ++chained_templates;
    }
    mob.skills_ = Slice(info.skills_, range.skills);
    mob.attacks_ = Slice(info.attacks_, range.attacks);
    mob.revives_ = Slice(info.ids_, range.revives);
    mob.prev_link_mobs_ = Slice(info.ids_, range.prev_link_mobs);
    mob.damaged_by_selected_mobs_ = Slice(info.ids_, range.selected_mobs);
    mob.damaged_by_selected_skills_ = Slice(info.ids_, range.selected_skills);
    mob.ban_maps_ = Slice(info.ban_maps_, range.ban_maps);
    mob.mob_zones_ = Slice(info.mob_zones_, range.mob_zones);
    mob.change_images_ = Slice(info.change_images_, range.change_images);
    mob.buff_stages_ = Slice(info.buff_stages_, range.buff_stages);
    mob.damage_modifications_ =
        Slice(info.damage_modifications_, range.damage_modifications);
    mob.trans_ = Slice(info.trans_, range.trans);
    mob.link_mob_ = Slice(info.link_mobs_, range.link_mob);
    mob.passives_ = Slice(info.passives_, range.passives);
  }
  util::LogInfo("[WZ] Mob.wz: {} templates chain attacks by afterAttack",
                chained_templates);
  std::ranges::sort(info.mobs_, {}, &MobTemplate::template_id_);
  for (size_t i = 0; i + 1 < info.mobs_.size(); ++i) {
    if (info.mobs_[i].template_id_ == info.mobs_[i + 1].template_id_) {
      throw std::runtime_error(std::format("Mob.wz mob {} appears twice",
                                           info.mobs_[i].template_id_));
    }
  }
  info.mob_index_.Build(info.mobs_, &MobTemplate::template_id_);
  for (const MobTemplate& mob : info.mobs_) {
    CheckMobFormTemplates(info, mob);
  }
  std::ranges::sort(own_die1, {}, &OwnDie1::template_id);
  const auto find_own_die1 = [&own_die1](const int32_t id) -> const OwnDie1* {
    if (id == 0) {
      return nullptr;
    }
    return util::FindSorted(own_die1, id, &OwnDie1::template_id);
  };
  for (MobTemplate& mob : info.mobs_) {
    const OwnDie1* image = find_own_die1(mob.template_id_);
    for (int32_t hop = 0; hop <= kMaxLinkHops && image != nullptr; ++hop) {
      if (image->present && image->action_link == 0) {
        mob.die1_fade_start_ = image->fade_start;
        mob.die1_duration_ = image->duration;
        break;
      }
      image =
          find_own_die1(image->present ? image->action_link : image->info_link);
    }
  }
  std::vector<Range> speak_ranges;
  speak_ranges.reserve(info.mobs_.size());
  for (MobTemplate& mob : info.mobs_) {
    const MobTemplate* linked = info.GetMobTemplate(mob.link_);
    const WzProperty link_image =
        linked != nullptr ? linked->property_ : WzProperty{};
    mob.move_ability_ = GetMoveAbility(mob, link_image);
    speak_ranges.push_back(
        CollectMobSpeaks(info.speaks_, mob.property_, link_image));
  }
  info.speaks_.shrink_to_fit();
  for (size_t i = 0; i < info.mobs_.size(); ++i) {
    info.mobs_[i].speaks_ = Slice(info.speaks_, speak_ranges[i]);
  }
  const auto find_attack_node_info = [&info](const MobTemplate& mob,
                                             const size_t index) {
    const std::string name = std::format("attack{}", index + 1);
    const MobTemplate* image = &mob;
    for (int32_t hop = 0; hop <= kMaxLinkHops && image != nullptr; ++hop) {
      const WzProperty action = image->property_[name].ResolveUol();
      if (const WzProperty node = action["info"]; node.valid()) {
        return node;
      }
      const int32_t action_link = action.GetInt("link", 0);
      image =
          info.GetMobTemplate(action_link != 0 ? action_link : image->link_);
    }
    return WzProperty{};
  };
  const auto find_mob_action = [&info](const MobTemplate& mob,
                                       const std::string& action_name) {
    const MobTemplate* image = &mob;
    for (int32_t hop = 0; hop <= kMaxLinkHops && image != nullptr; ++hop) {
      const WzProperty action = image->property_[action_name].ResolveUol();
      if (!action.valid()) {
        image = info.GetMobTemplate(image->link_);
        continue;
      }
      const int32_t action_link = action.GetInt("link", 0);
      if (action_link == 0) {
        return action;
      }
      image = info.GetMobTemplate(action_link);
    }
    return WzProperty{};
  };
  for (const MobTemplate& mob : info.mobs_) {
    if (mob.attacks_.empty()) {
      continue;
    }
    const auto first =
        static_cast<size_t>(mob.attacks_.data() - info.attacks_.data());
    for (size_t index = 0; index < mob.attacks_.size(); ++index) {
      MobAttackInfo& attack = info.attacks_[first + index];
      const WzProperty node = find_attack_node_info(mob, index);
      LoadMobAttackNodeInfo(attack, node);
      LoadMobAttackHitTimes(
          attack, mob_images,
          find_mob_action(mob, std::format("attack{}", index + 1)), node);
    }
  }
  const auto skill_action_duration = [&find_mob_action, &mob_images](
                                         const MobTemplate& mob,
                                         const std::string& action_name) {
    const WzProperty action = find_mob_action(mob, action_name);
    return action.valid()
               ? GetActionDuration(mob_images, action, kUncountedMobFrameDelay)
               : 0;
  };
  std::vector<Range> action_ranges;
  action_ranges.reserve(info.mobs_.size());
  for (const MobTemplate& mob : info.mobs_) {
    int32_t last_action = 0;
    for (const MobSkillInfo& skill : mob.skills_) {
      last_action = std::max(
          last_action,
          skill.action > 0 ? skill.action : kDefaultMobSkillEntryActionNumber);
    }
    last_action = std::min(last_action, kMaxMobSkillEntryActionNumber);
    const size_t before = info.skill_action_durations_.size();
    for (int32_t action = 1; action <= last_action; ++action) {
      info.skill_action_durations_.push_back(
          skill_action_duration(mob, std::format("skill{}", action)));
    }
    action_ranges.push_back(
        {.offset = before,
         .count = info.skill_action_durations_.size() - before});
  }
  info.skill_action_durations_.shrink_to_fit();
  for (MobTemplate& mob : info.mobs_) {
    mob.transform_duration_ = skill_action_duration(mob, "transform");
    mob.regen_duration_ = skill_action_duration(mob, "regen");
  }
  for (size_t i = 0; i < info.mobs_.size(); ++i) {
    info.mobs_[i].skill_action_durations_ =
        Slice(info.skill_action_durations_, action_ranges[i]);
  }
  info.stats_.mobs = info.mobs_.size();
  info.stats_.skills = info.skills_.size();
  info.stats_.attacks = info.attacks_.size();
  info.stats_.revives = 0;
  for (const MobTemplate& mob : info.mobs_) {
    info.stats_.revives += mob.revives_.size();
  }
  return info;
}

int32_t MobTemplate::skill_action_duration(const int32_t action) const {
  if (action <= 0 || std::cmp_greater(action, skill_action_durations_.size())) {
    return 0;
  }
  return skill_action_durations_[static_cast<size_t>(action - 1)];
}

const MobTemplate* MobInfo::GetMobTemplate(const int32_t template_id) const {
  return mob_index_.Lookup(mobs_, template_id);
}

const MobInfo& MobInfo::Get() { return GameData::Get().mob_info(); }

MobZoneInfo MobZoneInfo::Load(const WzPackage& etc_wz) {
  MobZoneInfo info;
  for (const WzProperty entry : etc_wz.root()["MobZoneInfo.img"]) {
    const std::optional<int32_t> template_id = util::ParseInt32(entry.name());
    if (!template_id) {
      continue;
    }
    info.entries_.push_back({.template_id = *template_id,
                             .in = LoadMobZoneRate(entry, "in"),
                             .out = LoadMobZoneRate(entry, "out")});
  }
  info.entries_.shrink_to_fit();
  std::ranges::sort(info.entries_, {}, &MobZoneInfoEntry::template_id);
  return info;
}

const MobZoneInfo& MobZoneInfo::Get() {
  return GameData::Get().mob_zone_info();
}

const MobZoneInfoEntry* MobZoneInfo::Find(const int32_t template_id) const {
  return util::FindSorted(entries_, template_id,
                          &MobZoneInfoEntry::template_id);
}

bool MobZoneInfo::IsHaveMobZoneInfo(const int32_t template_id) const {
  return Find(template_id) != nullptr;
}

MobZoneRate MobZoneInfo::GetMobZoneInInfo(const int32_t template_id) const {
  const MobZoneInfoEntry* entry = Find(template_id);
  return entry != nullptr ? entry->in : MobZoneRate{};
}

MobZoneRate MobZoneInfo::GetMobZoneOutInfo(const int32_t template_id) const {
  const MobZoneInfoEntry* entry = Find(template_id);
  return entry != nullptr ? entry->out : MobZoneRate{};
}

}  // namespace lonems::wz
