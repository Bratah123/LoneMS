#include "wz/mob_info.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "util/ascii.h"
#include "util/log.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

struct MobInfo::ParsedInfoDirs {
  WzProperty skill;
  WzProperty attack;
  WzProperty revive;
  WzProperty selected_mobs;
  WzProperty selected_skills;
  WzProperty ban;
  WzProperty mob_zone;
  WzProperty damage_modification;
  WzProperty self_destruction;
  WzProperty patrol;
};

namespace {

std::optional<int32_t> ParseId(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

template <typename Narrow>
Narrow CheckedNarrow(const int32_t value, const std::string_view key,
                     const int32_t template_id) {
  if (!std::in_range<Narrow>(value)) {
    throw std::runtime_error(
        std::format("Mob.wz mob {}: {}={} overflows narrowed field",
                    template_id, key, value));
  }
  return static_cast<Narrow>(value);
}

uint8_t CheckedBit(const int32_t value, const std::string_view key,
                   const int32_t template_id) {
  if (value != 0 && value != 1) {
    throw std::runtime_error(std::format(
        "Mob.wz mob {}: {}={} is not a 0/1 flag", template_id, key, value));
  }
  return static_cast<uint8_t>(value);
}

uint32_t StringOffset(const std::string_view text, const char* string_base) {
  return text.empty() ? 0U : static_cast<uint32_t>(text.data() - string_base);
}

struct Range {
  uint32_t offset = 0;
  uint16_t count = 0;
};

template <typename T, typename Add>
Range Collect(std::vector<T>& values, const WzProperty dir,
              const int32_t template_id, const std::string_view what, Add add) {
  const auto before = static_cast<uint32_t>(values.size());
  for (const WzProperty entry : dir) {
    add(entry);
  }
  const size_t added = values.size() - before;
  if (added > std::numeric_limits<uint16_t>::max()) {
    throw std::runtime_error(std::format("Mob.wz mob {}: too many {} entries",
                                         template_id, what));
  }
  return {.offset = before, .count = static_cast<uint16_t>(added)};
}

// info/mobZone/1, 2, ... in order, up to the first missing number
Range CollectMobZones(std::vector<MobZoneRect>& zones, const WzProperty dir,
                      const int32_t template_id) {
  const auto before = static_cast<uint32_t>(zones.size());
  if (!dir) {
    return {.offset = before, .count = 0};
  }
  std::array<char, 16> buf{};
  for (int32_t zone = 1;; ++zone) {
    const auto [ptr, ec] =
        std::to_chars(buf.data(), buf.data() + buf.size(), zone);
    if (ec != std::errc{}) {
      break;
    }
    const WzProperty entry = dir[std::string_view(
        buf.data(), static_cast<size_t>(ptr - buf.data()))];
    if (!entry) {
      break;
    }
    WzVector lt{};
    WzVector rb{};
    for (const WzProperty child : entry) {
      const std::string_view key = child.name();
      if (key == "lt") {
        lt = child.GetVector();
      } else if (key == "rb") {
        rb = child.GetVector();
      }
    }
    zones.push_back({.lt_x = lt.x, .lt_y = lt.y, .rb_x = rb.x, .rb_y = rb.y});
  }
  const size_t added = zones.size() - before;
  if (added > std::numeric_limits<uint16_t>::max()) {
    throw std::runtime_error(
        std::format("Mob.wz mob {}: too many mobZone entries", template_id));
  }
  return {.offset = before, .count = static_cast<uint16_t>(added)};
}

// A rule before its categories are sliced: the range into job_categories_
struct DamageModificationRange {
  Range job_categories;
  MobDamageModificationType type = MobDamageModificationType::kUnknown;
  int32_t value = 0;
};

// sub_581240 matches value/type against "unknown" and "fixed" without case
MobDamageModificationType ParseDamageModificationType(
    const std::string_view type) {
  return util::EqualsIgnoreCase(type, "fixed")
             ? MobDamageModificationType::kFixed
             : MobDamageModificationType::kUnknown;
}

// sub_581400 per child of info/damageModification, false when the client's
// RegisterMob would fail the template (a rule without cond or value)
bool CollectDamageModifications(std::vector<DamageModificationRange>& rules,
                                std::vector<int32_t>& categories,
                                const WzProperty dir,
                                const int32_t template_id) {
  for (const WzProperty rule : dir) {
    if (rule.type() != WzNodeType::kDirectory) {
      continue;
    }
    WzProperty cond;
    WzProperty value;
    for (const WzProperty child : rule) {
      const std::string_view key = child.name();
      if (key == "cond") {
        cond = child;
      } else if (key == "value") {
        value = child;
      }
    }
    if (!cond.valid() || !value.valid()) {
      return false;
    }
    const auto before = static_cast<uint32_t>(categories.size());
    for (const WzProperty category : cond["jobCategory"]) {
      categories.push_back(category.GetInt(0));
    }
    const size_t added = categories.size() - before;
    if (added > std::numeric_limits<uint16_t>::max()) {
      throw std::runtime_error(std::format(
          "Mob.wz mob {}: too many jobCategory entries", template_id));
    }
    std::string_view type_str;
    int32_t rule_val = 0;
    for (const WzProperty child : value) {
      const std::string_view key = child.name();
      if (key == "type") {
        type_str = child.GetString();
      } else if (key == "value") {
        rule_val = child.GetInt(0);
      }
    }
    rules.push_back(
        {.job_categories = {.offset = before,
                            .count = static_cast<uint16_t>(added)},
         .type = ParseDamageModificationType(type_str),
         .value = rule_val});
  }
  return true;
}

MobSkillInfo ParseMobSkillInfo(const WzProperty entry,
                               const int32_t template_id) {
  MobSkillInfo skill;
  for (const WzProperty child : entry) {
    const std::string_view key = child.name();
    switch (key.size()) {
      case 5:
        if (key == "skill") {
          skill.skill = CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "level") {
          skill.level = CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "delay") {
          skill.delay = CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        }
        break;
      case 6:
        if (key == "action") {
          skill.action =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        }
        break;
      case 7:
        if (key == "onlyFsm") {
          skill.only_fsm = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "doFirst") {
          skill.do_first = CheckedBit(child.GetInt(0), key, template_id);
        }
        break;
      case 8:
        if (key == "priority") {
          skill.priority =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        } else if (key == "castTime") {
          skill.cast_time =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "cooltime") {
          skill.cooltime =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "useLimit") {
          skill.use_limit =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        }
        break;
      case 9:
        if (key == "afterDead") {
          skill.after_dead = CheckedBit(child.GetInt(0), key, template_id);
        }
        break;
      case 10:
        if (key == "skillAfter") {
          skill.skill_after =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "afterDelay") {
          skill.after_delay =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        }
        break;
      case 11:
        if (key == "effectAfter") {
          skill.effect_after =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "skillForbid") {
          skill.skill_forbid =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "afterAttack") {
          skill.after_attack =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        }
        break;
      case 13:
        if (key == "preSkillIndex") {
          skill.pre_skill_index =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        } else if (key == "preSkillCount") {
          skill.pre_skill_count =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        }
        break;
      case 14:
        if (key == "onlyOtherSkill") {
          skill.only_other_skill =
              CheckedBit(child.GetInt(0), key, template_id);
        }
        break;
      case 16:
        if (key == "afterAttackCount") {
          skill.after_attack_count =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        }
        break;
      default:
        break;
    }
  }
  return skill;
}

MobAttackInfo ParseMobAttackInfo(const WzProperty entry,
                                 const int32_t template_id) {
  MobAttackInfo attack;
  for (const WzProperty child : entry) {
    const std::string_view key = child.name();
    switch (key.size()) {
      case 1:
        if (key[0] == 'x') {
          attack.x = CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key[0] == 'y') {
          attack.y = CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        }
        break;
      case 4:
        if (key == "type") {
          attack.type =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "rush") {
          attack.rush = CheckedBit(child.GetInt(0), key, template_id);
        }
        break;
      case 5:
        if (key == "conMP") {
          attack.con_mp =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "level") {
          attack.level =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "magic") {
          attack.magic = CheckedBit(child.GetInt(0), key, template_id);
        }
        break;
      case 6:
        if (key == "action") {
          attack.action =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        } else if (key == "mpBurn") {
          attack.mp_burn =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "oneWay") {
          attack.one_way =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        }
        break;
      case 7:
        if (key == "disease") {
          attack.disease =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "fixDamR") {
          attack.fix_dam_r =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "doFirst") {
          attack.do_first = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "onlyFsm") {
          attack.only_fsm = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "tremble") {
          attack.tremble = CheckedBit(child.GetInt(0), key, template_id);
        }
        break;
      case 8:
        if (key == "cooltime") {
          attack.cooltime = child.GetInt(0);
        } else if (key == "elemAttr") {
          attack.elem_attr = child.GetString();
        }
        break;
      case 9:
        if (key == "knockback") {
          attack.knockback = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "fixDamage") {
          attack.fix_damage = child.GetInt(0);
        } else if (key == "fixAttack") {
          attack.fix_attack = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "afterDead") {
          attack.after_dead = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "ballAngle") {
          attack.ball_angle =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        } else if (key == "notToward") {
          attack.not_toward = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "addDamage") {
          attack.add_damage =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        }
        break;
      case 10:
        if (key == "jumpAttack") {
          attack.jump_attack = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "afterDelay") {
          attack.after_delay =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "fakeAttack") {
          attack.fake_attack = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "leapAttack") {
          attack.leap_attack = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "sideAttack") {
          attack.side_attack = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "damageType") {
          attack.damage_type =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        }
        break;
      case 11:
        if (key == "attackRatio") {
          attack.attack_ratio =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "fixDamRType") {
          attack.fix_dam_r_type =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        } else if (key == "attackAfter") {
          attack.attack_after =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "effectAfter") {
          attack.effect_after =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "attackCount") {
          attack.attack_count =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        } else if (key == "afterAttack") {
          attack.after_attack =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        } else if (key == "bulletSpeed") {
          attack.bullet_speed =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        } else if (key == "firstAttack") {
          attack.first_attack = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "ignoreRange") {
          attack.ignore_range = CheckedBit(child.GetInt(0), key, template_id);
        }
        break;
      case 12:
        if (key == "deadlyAttack") {
          attack.deadly_attack = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "bulletNumber") {
          attack.bullet_number =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        } else if (key == "ignoreStance") {
          attack.ignore_stance = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "movingAttack") {
          attack.moving_attack = CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "trembleForce") {
          attack.tremble_force =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        }
        break;
      case 13:
        if (key == "bulletPattern") {
          attack.bullet_pattern =
              CheckedBit(child.GetInt(0), key, template_id);
        } else if (key == "ignoreEvasion") {
          attack.ignore_evasion =
              CheckedNarrow<int8_t>(child.GetInt(0), key, template_id);
        } else if (key == "notMissAttack") {
          attack.not_miss_attack =
              CheckedBit(child.GetInt(0), key, template_id);
        }
        break;
      case 15:
        if (key == "onlyAfterAttack") {
          attack.only_after_attack =
              CheckedBit(child.GetInt(0), key, template_id);
        }
        break;
      case 16:
        if (key == "afterAttackCount") {
          attack.after_attack_count =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        }
        break;
      case 17:
        if (key == "damageSharingTime") {
          attack.damage_sharing_time =
              CheckedNarrow<int16_t>(child.GetInt(0), key, template_id);
        }
        break;
      default:
        break;
    }
  }
  return attack;
}

MobZoneRate LoadMobZoneRate(const WzProperty entry,
                            const std::string_view side) {
  MobZoneRate rate;
  for (const WzProperty child : entry) {
    const std::string_view key = child.name();
    if (key == "damage") {
      rate.damage = child.GetInt(side, 0);
    } else if (key == "consume") {
      rate.consume = child.GetInt(side, 0);
    } else if (key == "autoDec") {
      rate.auto_dec = child.GetInt(side, 0);
    } else if (key == "healRate") {
      rate.heal_rate = child.GetInt(side, 0);
    }
  }
  return rate;
}

// LoadMobActionWithLock 0x48F23C: frame +0x80 tDelay when the canvas has none
constexpr int32_t kDefaultMobFrameDelay = 120;
// LoadMobActionWithLock 0x48F2C6 / 0x48F373: frame a0 +0x84 and a1 +0x88 unset
constexpr int32_t kUnsetFrameAlpha = -1;
// PrepareActionLayer 0xADF8C0 hands a0 / a1 to InsertCanvas, 255 is opaque
constexpr int32_t kOpaqueFrameAlpha = 255;
// A uol that names another uol is followed at most this many times
constexpr int32_t kMaxUolHops = 8;
// An info/link or action link chain is followed at most this many mobs deep
constexpr int32_t kMaxLinkHops = 8;

// The die1 an image holds itself, before any link is followed
struct OwnDie1 {
  int32_t template_id = 0;
  bool present = false;
  int32_t action_link = 0;
  int32_t info_link = 0;
  int32_t fade_start = 0;
};

// A uol's path is relative to the directory that holds it
WzProperty ResolveUol(WzProperty node) {
  for (int32_t hop = 0;
       hop < kMaxUolHops && node.valid() && node.type() == WzNodeType::kUol;
       ++hop) {
    node = node.parent().Resolve(node.GetString());
  }
  return node;
}

bool IsTranslucentAlpha(const int32_t alpha) {
  return alpha >= 0 && alpha < kOpaqueFrameAlpha;
}

// LoadMobActionWithLock 0x48EBC0 takes every canvas child in order
int32_t GetFadeStart(const WzProperty action) {
  int32_t elapsed = 0;
  for (const WzProperty child : action) {
    const WzProperty frame = ResolveUol(child);
    if (!frame.valid() || frame.type() != WzNodeType::kCanvas) {
      continue;
    }
    int32_t a0 = kUnsetFrameAlpha;
    int32_t a1 = kUnsetFrameAlpha;
    int32_t delay = kDefaultMobFrameDelay;
    for (const WzProperty prop : frame) {
      const std::string_view key = prop.name();
      if (key == "a0") {
        a0 = prop.GetInt(kUnsetFrameAlpha);
      } else if (key == "a1") {
        a1 = prop.GetInt(kUnsetFrameAlpha);
      } else if (key == "delay") {
        delay = prop.GetInt(kDefaultMobFrameDelay);
      }
    }
    if (IsTranslucentAlpha(a0) || IsTranslucentAlpha(a1)) {
      return elapsed;
    }
    elapsed += delay;
  }
  return elapsed;
}

OwnDie1 LoadOwnDie1(const int32_t template_id, const WzProperty die1_raw,
                    const int32_t info_link) {
  const WzProperty die1 = ResolveUol(die1_raw);
  if (!die1.valid()) {
    return {.template_id = template_id, .info_link = info_link};
  }
  // LoadMobActionWithLock 0x48EE0F: an action's link names the image to use
  return {.template_id = template_id,
          .present = true,
          .action_link = die1.GetInt("link", 0),
          .info_link = info_link,
          .fade_start = GetFadeStart(die1)};
}

}  // namespace

void MobInfo::LoadInfo(MobTemplate& mob, detail::RareMobInfo& rare,
                       bool& has_rare, ParsedInfoDirs& dirs,
                       const WzProperty info, const char* string_base) {
  const int32_t id = mob.template_id_;
  auto set_flag = [&](const MobTemplate::FlagBit0 bit, const WzProperty child,
                      const std::string_view key) {
    const uint64_t mask = uint64_t{1} << std::to_underlying(bit);
    if (CheckedBit(child.GetInt(0), key, id) != 0) {
      mob.flags0_ |= mask;
    } else {
      mob.flags0_ &= ~mask;
    }
  };
  auto set_rare_int = [&](int32_t& dst, const WzProperty child,
                          const int32_t def = 0) {
    const int32_t v = child.GetInt(def);
    dst = v;
    if (v != def) {
      has_rare = true;
    }
  };
  using B = MobTemplate::FlagBit0;

  for (const WzProperty child : info) {
    const std::string_view key = child.name();
    switch (key.size()) {
      case 2:
        if (key == "fs") {
          mob.fs_ = child.GetDouble(0);
        } else if (key == "wp") {
          mob.wp_ = CheckedNarrow<int16_t>(child.GetInt(0), key, id);
        }
        break;
      case 3:
        if (key == "acc") {
          mob.acc_ = child.GetInt(0);
        } else if (key == "eva") {
          mob.eva_ = child.GetInt(0);
        } else if (key == "exp") {
          mob.exp_ = child.GetInt(0);
        } else if (key == "ban") {
          dirs.ban = child;
        }
        break;
      case 4:
        if (key == "boss") {
          set_flag(B::kBoss, child, key);
        } else if (key == "link") {
          mob.link_ = child.GetInt(0);
        }
        break;
      case 5:
        if (key == "level") {
          mob.level_ = CheckedNarrow<int16_t>(child.GetInt(0), key, id);
        } else if (key == "maxHP") {
          mob.max_hp_ = child.GetLong(0);
        } else if (key == "maxMP") {
          mob.max_mp_ = child.GetInt(0);
        } else if (key == "speed") {
          mob.speed_ = CheckedNarrow<int16_t>(child.GetInt(0), key, id);
        } else if (key == "skill") {
          dirs.skill = child;
        } else if (key == "point") {
          set_rare_int(rare.point, child);
        } else if (key == "getCP") {
          set_rare_int(rare.get_cp, child);
        } else if (key == "tower") {
          set_flag(B::kTower, child, key);
        } else if (key == "phase") {
          set_rare_int(rare.phase, child);
        }
        break;
      case 6:
        if (key == "PDRate") {
          mob.pd_rate_ = CheckedNarrow<int16_t>(child.GetInt(0), key, id);
        } else if (key == "MDRate") {
          mob.md_rate_ = CheckedNarrow<int16_t>(child.GetInt(0), key, id);
        } else if (key == "pushed") {
          mob.pushed_ = child.GetInt(0);
        } else if (key == "attack") {
          dirs.attack = child;
        } else if (key == "revive") {
          dirs.revive = child;
        } else if (key == "undead") {
          set_flag(B::kUndead, child, key);
        } else if (key == "noFlip") {
          set_flag(B::kNoFlip, child, key);
        } else if (key == "hideHP") {
          set_flag(B::kHideHp, child, key);
        } else if (key == "minion") {
          set_flag(B::kMinion, child, key);
        } else if (key == "escort") {
          set_flag(B::kEscort, child, key);
        } else if (key == "noDoom") {
          set_flag(B::kNoDoom, child, key);
        } else if (key == "weapon") {
          set_rare_int(rare.weapon, child);
        } else if (key == "patrol") {
          dirs.patrol = child;
        }
        break;
      case 7:
        if (key == "mobType") {
          mob.mob_type_offset_ = StringOffset(child.GetString(), string_base);
        } else if (key == "mbookID") {
          set_rare_int(rare.mbook_id, child);
        } else if (key == "willEXP") {
          mob.will_exp_ = CheckedNarrow<int8_t>(child.GetInt(0), key, id);
        } else if (key == "noregen") {
          set_flag(B::kNoregen, child, key);
        } else if (key == "forward") {
          set_flag(B::kForward, child, key);
        } else if (key == "minimap") {
          set_flag(B::kMinimap, child, key);
        } else if (key == "allyMob") {
          set_flag(B::kAllyMob, child, key);
        } else if (key == "PImmune") {
          set_flag(B::kPImmune, child, key);
        } else if (key == "disable") {
          set_flag(B::kDisable, child, key);
        } else if (key == "mobZone") {
          dirs.mob_zone = child;
          mob.flags0_ |= (uint64_t{1} << std::to_underlying(B::kHasMobZone));
        }
        break;
      case 8:
        if (key == "PADamage") {
          mob.pa_damage_ = child.GetInt(0);
        } else if (key == "PDDamage") {
          mob.pd_damage_ = child.GetInt(0);
        } else if (key == "MADamage") {
          mob.ma_damage_ = child.GetInt(0);
        } else if (key == "MDDamage") {
          mob.md_damage_ = child.GetInt(0);
        } else if (key == "category") {
          mob.category_ = CheckedNarrow<int8_t>(child.GetInt(0), key, id);
        } else if (key == "elemAttr") {
          mob.elem_attr_offset_ = StringOffset(child.GetString(), string_base);
        } else if (key == "flySpeed") {
          mob.fly_speed_ = CheckedNarrow<int16_t>(child.GetInt(0), key, id);
        } else if (key == "hideName") {
          set_flag(B::kHideName, child, key);
        } else if (key == "notChase") {
          set_flag(B::kNotChase, child, key);
        } else if (key == "hideMove") {
          set_flag(B::kHideMove, child, key);
        } else if (key == "stalking") {
          set_flag(B::kStalking, child, key);
        }
        break;
      case 9:
        if (key == "lifePoint") {
          mob.life_point_ = CheckedNarrow<int8_t>(child.GetInt(0), key, id);
        } else if (key == "notAttack") {
          set_flag(B::kNotAttack, child, key);
        } else if (key == "overSpeed") {
          set_flag(B::kOverSpeed, child, key);
        } else if (key == "dieHeight") {
          set_rare_int(rare.die_height, child);
        } else if (key == "dualGauge") {
          set_flag(B::kDualGauge, child, key);
        } else if (key == "knockback") {
          set_flag(B::kKnockback, child, key);
        } else if (key == "defaultHP") {
          const uint32_t off = StringOffset(child.GetString(), string_base);
          rare.default_hp_offset = off;
          if (off != 0) {
            has_rare = true;
          }
        } else if (key == "defaultMP") {
          const uint32_t off = StringOffset(child.GetString(), string_base);
          rare.default_mp_offset = off;
          if (off != 0) {
            has_rare = true;
          }
        }
        break;
      case 10:
        if (key == "summonType") {
          mob.summon_type_ = CheckedNarrow<int8_t>(child.GetInt(0), key, id);
        } else if (key == "bodyAttack") {
          set_flag(B::kBodyAttack, child, key);
        } else if (key == "hpRecovery") {
          mob.hp_recovery_ = child.GetInt(0);
        } else if (key == "mpRecovery") {
          mob.mp_recovery_ = child.GetInt(0);
        } else if (key == "hpTagColor") {
          mob.hp_tag_color_ = CheckedNarrow<int8_t>(child.GetInt(0), key, id);
        } else if (key == "chaseSpeed") {
          mob.chase_speed_ = CheckedNarrow<int16_t>(child.GetInt(0), key, id);
        } else if (key == "invincible") {
          set_flag(B::kInvincible, child, key);
        } else if (key == "defenseMob") {
          set_flag(B::kDefenseMob, child, key);
        } else if (key == "coolDamage") {
          set_rare_int(rare.cool_damage, child);
        } else if (key == "peddlerMob") {
          set_flag(B::kPeddlerMob, child, key);
        } else if (key == "AngerGauge") {
          set_flag(B::kAngerGauge, child, key);
        } else if (key == "smartPhase") {
          set_flag(B::kSmartPhase, child, key);
        } else if (key == "forcedFlip") {
          set_flag(B::kForcedFlip, child, key);
        } else if (key == "finalmaxHP") {
          const int64_t v = child.GetLong(0);
          rare.final_max_hp = v;
          if (v != 0) {
            has_rare = true;
          }
        }
        break;
      case 11:
        if (key == "firstAttack") {
          mob.first_attack_ = CheckedNarrow<int8_t>(child.GetInt(0), key, id);
        } else if (key == "HPgaugeHide") {
          set_flag(B::kHpGaugeHide, child, key);
        } else if (key == "removeAfter") {
          mob.remove_after_ = child.GetInt(0);
        } else if (key == "fixedDamage") {
          mob.fixed_damage_ = child.GetInt(0);
        } else if (key == "basicDamage") {
          set_rare_int(rare.basic_damage, child);
        } else if (key == "partyBonusR") {
          set_rare_int(rare.party_bonus_r, child);
        } else if (key == "charismaEXP") {
          mob.charisma_exp_ = CheckedNarrow<int16_t>(child.GetInt(0), key, id);
        } else if (key == "removeQuest") {
          set_flag(B::kRemoveQuest, child, key);
        } else if (key == "useReaction") {
          set_flag(B::kUseReaction, child, key);
        } else if (key == "bodyDisease") {
          set_rare_int(rare.body_disease, child);
        } else if (key == "cannotEvade") {
          set_flag(B::kCannotEvade, child, key);
        } else if (key == "doNotRemove") {
          set_flag(B::kDoNotRemove, child, key);
        } else if (key == "peddlerDamR") {
          set_rare_int(rare.peddler_dam_r, child);
        } else if (key == "ChargeCount") {
          set_rare_int(rare.charge_count, child);
        } else if (key == "chaseEffect") {
          set_flag(B::kChaseEffect, child, key);
        }
        break;
      case 12:
        if (key == "hpTagBgcolor") {
          mob.hp_tag_bgcolor_ =
              CheckedNarrow<int8_t>(child.GetInt(0), key, id);
        } else if (key == "fixedDamageR") {
          set_rare_int(rare.fixed_damage_r, child);
        } else if (key == "publicReward") {
          mob.public_reward_ = CheckedNarrow<int8_t>(child.GetInt(0), key, id);
        } else if (key == "damagedByMob") {
          set_flag(B::kDamagedByMob, child, key);
        } else if (key == "summonEffect") {
          mob.summon_effect_ = CheckedNarrow<int8_t>(child.GetInt(0), key, id);
        } else if (key == "fixedMoveDir") {
          mob.fixed_move_dir_ =
              CheckedNarrow<int8_t>(child.GetInt(0), key, id);
        } else if (key == "removeOnMiss") {
          set_flag(B::kRemoveOnMiss, child, key);
        } else if (key == "userControll") {
          set_flag(B::kUserControll, child, key);
        } else if (key == "peddlerCount") {
          set_rare_int(rare.peddler_count, child);
        }
        break;
      case 13:
        if (key == "partyBonusMob") {
          set_flag(B::kPartyBonusMob, child, key);
        } else if (key == "changeableMob") {
          mob.changeable_mob_ =
              CheckedNarrow<int8_t>(child.GetInt(0), key, id);
        } else if (key == "ignoreMovable") {
          set_flag(B::kIgnoreMovable, child, key);
        } else if (key == "isRemoteRange") {
          set_flag(B::kIsRemoteRange, child, key);
        } else if (key == "bodyKnockBack") {
          set_flag(B::kBodyKnockBack, child, key);
        } else if (key == "blockUserMove") {
          set_flag(B::kBlockUserMove, child, key);
        } else if (key == "dieHeightTime") {
          set_rare_int(rare.die_height_time, child);
        }
        break;
      case 14:
        if (key == "ignoreFieldOut") {
          set_flag(B::kIgnoreFieldOut, child, key);
        } else if (key == "dropItemPeriod") {
          set_rare_int(rare.drop_item_period, child);
        } else if (key == "coolDamageProb") {
          set_rare_int(rare.cool_damage_prob, child);
        } else if (key == "upperMostLayer") {
          set_flag(B::kUpperMostLayer, child, key);
        } else if (key == "sealedCooltime") {
          set_rare_int(rare.sealed_cooltime, child);
        } else if (key == "PassiveDisease") {
          set_rare_int(rare.passive_disease, child);
        } else if (key == "noReturnByDead") {
          set_flag(B::kNoReturnByDead, child, key);
        } else if (key == "rewardSprinkle") {
          set_flag(B::kRewardSprinkle, child, key);
        } else if (key == "firstShowHPTag") {
          set_flag(B::kFirstShowHpTag, child, key);
        } else if (key == "mobJobCategory") {
          set_rare_int(rare.mob_job_category, child, kNoMobJobCategory);
        }
        break;
      case 15:
        if (key == "explosiveReward") {
          set_flag(B::kExplosiveReward, child, key);
        } else if (key == "straightMoveDir") {
          set_flag(B::kStraightMoveDir, child, key);
        } else if (key == "useCreateScript") {
          set_flag(B::kUseCreateScript, child, key);
        } else if (key == "randomFlyingMob") {
          set_flag(B::kRandomFlyingMob, child, key);
        } else if (key == "selfDestruction") {
          dirs.self_destruction = child;
        }
        break;
      case 16:
        if (key == "invincibleAttack") {
          set_flag(B::kInvincibleAttack, child, key);
        } else if (key == "onlyNormalAttack") {
          set_flag(B::kOnlyNormalAttack, child, key);
        } else if (key == "ignoreMoveImpact") {
          set_flag(B::kIgnoreMoveImpact, child, key);
        } else if (key == "showNotRemoteDam") {
          set_flag(B::kShowNotRemoteDam, child, key);
        } else if (key == "bodyDiseaseLevel") {
          set_rare_int(rare.body_disease_level, child);
        } else if (key == "randomFlyingBoss") {
          set_flag(B::kRandomFlyingBoss, child, key);
        } else if (key == "onFieldSetSummon") {
          set_flag(B::kOnFieldSetSummon, child, key);
        }
        break;
      case 17:
        if (key == "rareItemDropLevel") {
          mob.rare_item_drop_level_ =
              CheckedNarrow<int8_t>(child.GetInt(0), key, id);
        } else if (key == "considerUserCount") {
          set_flag(B::kConsiderUserCount, child, key);
        }
        break;
      case 18:
        if (key == "cantPassByTeleport") {
          set_flag(B::kCantPassByTeleport, child, key);
        } else if (key == "changeableMob_Type") {
          mob.changeable_mob_type_offset_ =
              StringOffset(child.GetString(), string_base);
        } else if (key == "damageModification") {
          dirs.damage_modification = child;
        }
        break;
      case 19:
        if (key == "rewardSprinkleCount") {
          set_rare_int(rare.reward_sprinkle_count, child);
        } else if (key == "rewardSprinkleSpeed") {
          set_rare_int(rare.reward_sprinkle_speed, child);
        }
        break;
      case 20:
        if (key == "alwaysInAffectedRect") {
          set_flag(B::kAlwaysInAffectedRect, child, key);
        } else if (key == "damagedBySelectedMob") {
          dirs.selected_mobs = child;
        }
        break;
      case 22:
        if (key == "fixedBodyAttackDamageR") {
          mob.fixed_body_attack_damage_r_ =
              CheckedNarrow<int8_t>(child.GetInt(0), key, id);
        } else if (key == "damagedBySelectedSkill") {
          dirs.selected_skills = child;
        }
        break;
      case 24:
        if (key == "onlyHittedByCommonAttack") {
          set_flag(B::kOnlyHittedByCommonAttack, child, key);
        }
        break;
      default:
        break;
    }
  }

  if (dirs.ban.valid()) {
    for (const WzProperty child : dirs.ban) {
      const std::string_view key = child.name();
      if (key == "banType") {
        set_rare_int(rare.ban_type, child);
      } else if (key == "banMsgType") {
        set_rare_int(rare.ban_msg_type, child);
      } else if (key == "banMsg") {
        const uint32_t off = StringOffset(child.GetString(), string_base);
        rare.ban_msg_offset = off;
        if (off != 0) {
          has_rare = true;
        }
      }
    }
  }
  if (dirs.self_destruction.valid()) {
    mob.flags0_ |=
        (uint64_t{1} << std::to_underlying(B::kHasSelfDestruction));
    for (const WzProperty child : dirs.self_destruction) {
      const std::string_view key = child.name();
      if (key == "action") {
        set_rare_int(rare.self_destruction_action, child);
      } else if (key == "hp") {
        set_rare_int(rare.self_destruction_hp, child);
      } else if (key == "removeAfter") {
        set_rare_int(rare.self_destruction_remove_after, child);
      }
    }
  }
  if (dirs.patrol.valid()) {
    mob.flags1_ |= MobTemplate::kFlag1HasPatrol;
    for (const WzProperty child : dirs.patrol) {
      const std::string_view key = child.name();
      if (key == "range") {
        set_rare_int(rare.patrol_scope, child);
      } else if (key == "detectX") {
        set_rare_int(rare.patrol_detect_x, child);
      } else if (key == "senseX") {
        set_rare_int(rare.patrol_sense_x, child);
      }
    }
  }
}

MobInfo MobInfo::Load(const WzPackage& mob_wz) {
  MobInfo info;
  info.data_ = std::make_unique<detail::MobInfoData>();
  detail::MobInfoData& data = *info.data_;
  data.package = &mob_wz;
  data.rare.emplace_back();  // index 0 is the default RareMobInfo

  const char* const string_base =
      mob_wz.node_count() != 0 ? mob_wz.string(0).data() : nullptr;

  std::vector<DamageModificationRange> rules;
  std::vector<OwnDie1> own_die1;
  info.mobs_.reserve(5800);
  own_die1.reserve(5800);
  data.skills.reserve(3800);
  data.attacks.reserve(6000);
  data.list_ids.reserve(1500);
  data.rare.reserve(512);

  for (const WzProperty image : mob_wz.root()) {
    std::string_view name = image.name();
    if (!name.ends_with(".img")) {
      continue;
    }
    name.remove_suffix(4);
    const std::optional<int32_t> template_id = ParseId(name);
    if (!template_id) {
      continue;
    }

    WzProperty mob_info;
    WzProperty die1_prop;
    for (const WzProperty child : image) {
      const std::string_view key = child.name();
      if (key == "info") {
        mob_info = child;
      } else if (key == "die1") {
        die1_prop = child;
      }
    }

    MobTemplate mob;
    mob.data_ = &data;
    mob.template_id_ = *template_id;

    detail::RareMobInfo rare;
    bool has_rare = false;
    ParsedInfoDirs dirs;
    if (mob_info.valid()) {
      LoadInfo(mob, rare, has_rare, dirs, mob_info, string_base);
    }
    own_die1.push_back(LoadOwnDie1(*template_id, die1_prop, mob.link_));

    const size_t skills_before = data.skills.size();
    const size_t attacks_before = data.attacks.size();
    const size_t list_ids_before = data.list_ids.size();
    const size_t ban_maps_before = data.ban_maps.size();
    const size_t mob_zones_before = data.mob_zones.size();
    const size_t rules_before = rules.size();
    const size_t categories_before = data.job_categories.size();

    if (dirs.damage_modification.valid() &&
        !CollectDamageModifications(rules, data.job_categories,
                                    dirs.damage_modification, *template_id)) {
      util::LogWarn(
          "[WZ] Mob {} dropped: a damageModification rule has no cond or "
          "value, so the client fails to register it",
          *template_id);
      rules.resize(rules_before);
      data.job_categories.resize(categories_before);
      own_die1.pop_back();
      continue;
    }

    const Range skill_range = Collect(
        data.skills, dirs.skill, *template_id, "skill", [&](WzProperty e) {
          data.skills.push_back(ParseMobSkillInfo(e, *template_id));
        });
    if (skill_range.count > std::numeric_limits<uint8_t>::max()) {
      throw std::runtime_error(
          std::format("Mob.wz mob {}: skill count overflows uint8", *template_id));
    }
    mob.skill_offset_ = skill_range.offset;
    mob.skill_count_ = static_cast<uint8_t>(skill_range.count);

    const Range attack_range = Collect(
        data.attacks, dirs.attack, *template_id, "attack", [&](WzProperty e) {
          data.attacks.push_back(ParseMobAttackInfo(e, *template_id));
        });
    if (attack_range.count > std::numeric_limits<uint8_t>::max()) {
      throw std::runtime_error(std::format(
          "Mob.wz mob {}: attack count overflows uint8", *template_id));
    }
    mob.attack_offset_ = attack_range.offset;
    mob.attack_count_ = static_cast<uint8_t>(attack_range.count);

    auto add_id = [&](WzProperty e) { data.list_ids.push_back(e.GetInt(0)); };
    const Range revive_range =
        Collect(data.list_ids, dirs.revive, *template_id, "revive", add_id);
    mob.revive_offset_ = revive_range.offset;
    mob.revive_count_ = revive_range.count;

    const Range sel_mobs = Collect(data.list_ids, dirs.selected_mobs,
                                   *template_id, "selectedMob", add_id);
    const Range sel_skills = Collect(data.list_ids, dirs.selected_skills,
                                     *template_id, "selectedSkill", add_id);
    const Range ban_maps = Collect(
        data.ban_maps, dirs.ban.valid() ? dirs.ban["banMap"] : WzProperty{},
        *template_id, "banMap", [&](WzProperty e) {
          int32_t field = 0;
          std::string_view portal;
          for (const WzProperty child : e) {
            const std::string_view key = child.name();
            if (key == "field") {
              field = child.GetInt(0);
            } else if (key == "portal") {
              portal = child.GetString();
            }
          }
          data.ban_maps.push_back({.field = field, .portal = portal});
        });
    const Range mob_zones =
        CollectMobZones(data.mob_zones, dirs.mob_zone, *template_id);
    const size_t rules_added = rules.size() - rules_before;
    if (rules_added > std::numeric_limits<uint16_t>::max()) {
      throw std::runtime_error(std::format(
          "Mob.wz mob {}: too many damageModification rules", *template_id));
    }

    if (sel_mobs.count != 0) {
      rare.selected_mobs_offset = sel_mobs.offset;
      rare.selected_mobs_count = sel_mobs.count;
      has_rare = true;
    }
    if (sel_skills.count != 0) {
      rare.selected_skills_offset = sel_skills.offset;
      rare.selected_skills_count = sel_skills.count;
      has_rare = true;
    }
    if (ban_maps.count != 0) {
      rare.ban_maps_offset = ban_maps.offset;
      rare.ban_maps_count = ban_maps.count;
      has_rare = true;
    }
    if (mob_zones.count != 0) {
      rare.mob_zones_offset = mob_zones.offset;
      rare.mob_zones_count = mob_zones.count;
      has_rare = true;
    }
    if (rules_added != 0) {
      rare.damage_mods_offset = static_cast<uint32_t>(rules_before);
      rare.damage_mods_count = static_cast<uint16_t>(rules_added);
      has_rare = true;
    }

    static_cast<void>(skills_before);
    static_cast<void>(attacks_before);
    static_cast<void>(list_ids_before);
    static_cast<void>(ban_maps_before);
    static_cast<void>(mob_zones_before);

    if (has_rare) {
      if (data.rare.size() > std::numeric_limits<uint16_t>::max()) {
        throw std::runtime_error("Mob.wz rare side-table exceeded uint16");
      }
      mob.rare_index_ = static_cast<uint16_t>(data.rare.size());
      data.rare.push_back(rare);
    }
    info.mobs_.push_back(mob);
  }

  data.skills.shrink_to_fit();
  data.attacks.shrink_to_fit();
  data.list_ids.shrink_to_fit();
  data.ban_maps.shrink_to_fit();
  data.mob_zones.shrink_to_fit();
  data.job_categories.shrink_to_fit();
  data.rare.shrink_to_fit();
  data.damage_modifications.reserve(rules.size());
  for (const DamageModificationRange& rule : rules) {
    data.damage_modifications.push_back(
        {.job_categories = std::span(data.job_categories)
                               .subspan(rule.job_categories.offset,
                                        rule.job_categories.count),
         .type = rule.type,
         .value = rule.value});
  }
  data.damage_modifications.shrink_to_fit();

  info.mobs_.shrink_to_fit();
  std::ranges::sort(info.mobs_, {}, &MobTemplate::template_id_);
  for (size_t i = 0; i + 1 < info.mobs_.size(); ++i) {
    if (info.mobs_[i].template_id_ == info.mobs_[i + 1].template_id_) {
      throw std::runtime_error(std::format("Mob.wz mob {} appears twice",
                                           info.mobs_[i].template_id_));
    }
  }
  info.mob_ids_.resize(info.mobs_.size());
  for (size_t i = 0; i < info.mobs_.size(); ++i) {
    info.mob_ids_[i] = info.mobs_[i].template_id_;
  }
  info.mob_ids_.shrink_to_fit();

  std::ranges::sort(own_die1, {}, &OwnDie1::template_id);
  const auto find_own_die1 = [&own_die1](const int32_t id) -> const OwnDie1* {
    if (id == 0) {
      return nullptr;
    }
    const auto it =
        std::ranges::lower_bound(own_die1, id, {}, &OwnDie1::template_id);
    return it != own_die1.end() && it->template_id == id ? &*it : nullptr;
  };
  // GetMobImgEntry 0x48E200 fills the actions an image lacks from info/link
  for (MobTemplate& mob : info.mobs_) {
    const OwnDie1* image = find_own_die1(mob.template_id_);
    for (int32_t hop = 0; hop <= kMaxLinkHops && image != nullptr; ++hop) {
      if (image->present && image->action_link == 0) {
        mob.die1_fade_start_ = image->fade_start;
        break;
      }
      image =
          find_own_die1(image->present ? image->action_link : image->info_link);
    }
  }
  info.stats_.mobs = info.mobs_.size();
  info.stats_.skills = data.skills.size();
  info.stats_.attacks = data.attacks.size();
  info.stats_.revives = 0;
  for (const MobTemplate& mob : info.mobs_) {
    info.stats_.revives += mob.revive_count_;
  }
  return info;
}

const MobInfo& MobInfo::Get() { return GameData::Get().mob_info(); }

MobZoneInfo MobZoneInfo::Load(const WzPackage& etc_wz) {
  MobZoneInfo info;
  for (const WzProperty entry : etc_wz.root()["MobZoneInfo.img"]) {
    const std::optional<int32_t> template_id = ParseId(entry.name());
    if (!template_id) {
      continue;
    }
    info.entries_.push_back({.template_id = *template_id,
                             .in = LoadMobZoneRate(entry, "in"),
                             .out = LoadMobZoneRate(entry, "out")});
  }
  std::ranges::sort(info.entries_, {}, &MobZoneInfoEntry::template_id);
  info.entries_.shrink_to_fit();
  info.ids_.resize(info.entries_.size());
  for (size_t i = 0; i < info.entries_.size(); ++i) {
    info.ids_[i] = info.entries_[i].template_id;
  }
  info.ids_.shrink_to_fit();
  return info;
}

const MobZoneInfo& MobZoneInfo::Get() {
  return GameData::Get().mob_zone_info();
}

const MobZoneInfoEntry* MobZoneInfo::Find(const int32_t template_id) const {
  const auto found = std::ranges::lower_bound(ids_, template_id);
  if (found == ids_.end() || *found != template_id) {
    return nullptr;
  }
  return &entries_[static_cast<size_t>(found - ids_.begin())];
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
