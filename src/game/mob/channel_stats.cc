#include "game/mob/channel_stats.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

#include "game/reward/reward.h"
#include "server/server_settings.h"
#include "util/find.h"
#include "util/flat_int_index.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

namespace {

struct MobStatObservation {
  int32_t field_id;
  int32_t template_id;
  int32_t level;
  int64_t max_hp;
  int32_t exp;
  int32_t defense_rate;
  int32_t maple_points;
};

constexpr std::array<MobStatObservation, 54> kMobStatObservations = {{
    {.field_id = 105030100,
     .template_id = 6230100,
     .level = 131,
     .max_hp = 4153459,
     .exp = 31043,
     .defense_rate = 95,
     .maple_points = 370},
    {.field_id = 105200900,
     .template_id = 7120114,
     .level = 198,
     .max_hp = 589160515,
     .exp = 960828,
     .defense_rate = 211,
     .maple_points = 2702},
    {.field_id = 105200900,
     .template_id = 7120115,
     .level = 209,
     .max_hp = 924946775,
     .exp = 1239570,
     .defense_rate = 218,
     .maple_points = 3206},
    {.field_id = 106030201,
     .template_id = 3300101,
     .level = 122,
     .max_hp = 9295724,
     .exp = 62459,
     .defense_rate = 104,
     .maple_points = 440},
    {.field_id = 106030300,
     .template_id = 3300102,
     .level = 124,
     .max_hp = 9898388,
     .exp = 64414,
     .defense_rate = 105,
     .maple_points = 456},
    {.field_id = 106030700,
     .template_id = 3300108,
     .level = 130,
     .max_hp = 13046573,
     .exp = 77222,
     .defense_rate = 109,
     .maple_points = 514},
    {.field_id = 141030100,
     .template_id = 3502004,
     .level = 115,
     .max_hp = 7347967,
     .exp = 55293,
     .defense_rate = 99,
     .maple_points = 386},
    {.field_id = 141030200,
     .template_id = 3502004,
     .level = 115,
     .max_hp = 7347967,
     .exp = 55293,
     .defense_rate = 99,
     .maple_points = 386},
    {.field_id = 141030200,
     .template_id = 3502005,
     .level = 115,
     .max_hp = 7347967,
     .exp = 55293,
     .defense_rate = 99,
     .maple_points = 386},
    {.field_id = 141030300,
     .template_id = 3502005,
     .level = 115,
     .max_hp = 7347967,
     .exp = 55293,
     .defense_rate = 99,
     .maple_points = 386},
    {.field_id = 211060830,
     .template_id = 8210005,
     .level = 159,
     .max_hp = 12557938,
     .exp = 57310,
     .defense_rate = 109,
     .maple_points = 600},
    {.field_id = 240093100,
     .template_id = 8147010,
     .level = 211,
     .max_hp = 2206781523,
     .exp = 2670007,
     .defense_rate = 205,
     .maple_points = 4074},
    {.field_id = 240093100,
     .template_id = 8147011,
     .level = 212,
     .max_hp = 2272825982,
     .exp = 2699527,
     .defense_rate = 206,
     .maple_points = 4128},
    {.field_id = 251010402,
     .template_id = 6130208,
     .level = 195,
     .max_hp = 45594701,
     .exp = 136276,
     .defense_rate = 127,
     .maple_points = 1052},
    {.field_id = 251010402,
     .template_id = 7130104,
     .level = 197,
     .max_hp = 48572164,
     .exp = 140778,
     .defense_rate = 128,
     .maple_points = 1082},
    {.field_id = 251010403,
     .template_id = 6130208,
     .level = 195,
     .max_hp = 45594701,
     .exp = 136276,
     .defense_rate = 127,
     .maple_points = 1052},
    {.field_id = 251010403,
     .template_id = 7130104,
     .level = 197,
     .max_hp = 48572164,
     .exp = 140778,
     .defense_rate = 128,
     .maple_points = 1082},
    {.field_id = 270030300,
     .template_id = 8200000,
     .level = 150,
     .max_hp = 47387281,
     .exp = 161764,
     .defense_rate = 130,
     .maple_points = 870},
    {.field_id = 270030300,
     .template_id = 8200011,
     .level = 180,
     .max_hp = 186551879,
     .exp = 410109,
     .defense_rate = 145,
     .maple_points = 1528},
    {.field_id = 271000100,
     .template_id = 8600004,
     .level = 212,
     .max_hp = 2889427442,
     .exp = 4439802,
     .defense_rate = 242,
     .maple_points = 4698},
    {.field_id = 271010400,
     .template_id = 8600003,
     .level = 218,
     .max_hp = 3742049682,
     .exp = 4035155,
     .defense_rate = 248,
     .maple_points = 5202},
    {.field_id = 272000300,
     .template_id = 8220019,
     .level = 193,
     .max_hp = 325075791,
     .exp = 594657,
     .defense_rate = 167,
     .maple_points = 2014},
    {.field_id = 272000400,
     .template_id = 8220017,
     .level = 199,
     .max_hp = 410584844,
     .exp = 690786,
     .defense_rate = 171,
     .maple_points = 2228},
    {.field_id = 272000400,
     .template_id = 8220018,
     .level = 208,
     .max_hp = 585912078,
     .exp = 837094,
     .defense_rate = 177,
     .maple_points = 2566},
    {.field_id = 272020000,
     .template_id = 8220020,
     .level = 246,
     .max_hp = 12584238943,
     .exp = 11084331,
     .defense_rate = 285,
     .maple_points = 8466},
    {.field_id = 272020100,
     .template_id = 8220021,
     .level = 250,
     .max_hp = 14745455940,
     .exp = 12567772,
     .defense_rate = 275,
     .maple_points = 8896},
    {.field_id = 273020000,
     .template_id = 8620000,
     .level = 238,
     .max_hp = 8900423521,
     .exp = 9912447,
     .defense_rate = 287,
     .maple_points = 7474},
    {.field_id = 273020300,
     .template_id = 8620000,
     .level = 238,
     .max_hp = 8900423521,
     .exp = 9912447,
     .defense_rate = 287,
     .maple_points = 7474},
    {.field_id = 273020300,
     .template_id = 8620001,
     .level = 239,
     .max_hp = 9317504069,
     .exp = 10350084,
     .defense_rate = 287,
     .maple_points = 7598},
    {.field_id = 273020300,
     .template_id = 8620002,
     .level = 240,
     .max_hp = 9746507487,
     .exp = 10796808,
     .defense_rate = 294,
     .maple_points = 7784},
    {.field_id = 273030100,
     .template_id = 8620003,
     .level = 240,
     .max_hp = 9746507487,
     .exp = 10796808,
     .defense_rate = 294,
     .maple_points = 7784},
    {.field_id = 273030100,
     .template_id = 8620004,
     .level = 241,
     .max_hp = 10187667460,
     .exp = 11253214,
     .defense_rate = 294,
     .maple_points = 7908},
    {.field_id = 273040100,
     .template_id = 8620007,
     .level = 244,
     .max_hp = 11586475643,
     .exp = 12625016,
     .defense_rate = 302,
     .maple_points = 8358},
    {.field_id = 273060300,
     .template_id = 8620011,
     .level = 248,
     .max_hp = 13636537120,
     .exp = 14655246,
     .defense_rate = 321,
     .maple_points = 9046},
    {.field_id = 300010410,
     .template_id = 5250003,
     .level = 161,
     .max_hp = 60768863,
     .exp = 188965,
     .defense_rate = 142,
     .maple_points = 1032},
    {.field_id = 301040000,
     .template_id = 8148008,
     .level = 206,
     .max_hp = 218094406,
     .exp = 371955,
     .defense_rate = 158,
     .maple_points = 1838},
    {.field_id = 401050200,
     .template_id = 2400113,
     .level = 177,
     .max_hp = 125050292,
     .exp = 283420,
     .defense_rate = 159,
     .maple_points = 1420},
    {.field_id = 401050201,
     .template_id = 2400114,
     .level = 181,
     .max_hp = 143605738,
     .exp = 303968,
     .defense_rate = 161,
     .maple_points = 1508},
    {.field_id = 401052000,
     .template_id = 2400118,
     .level = 184,
     .max_hp = 53098631,
     .exp = 145382,
     .defense_rate = 141,
     .maple_points = 1108},
    {.field_id = 401052102,
     .template_id = 2400118,
     .level = 184,
     .max_hp = 53098631,
     .exp = 145382,
     .defense_rate = 141,
     .maple_points = 1108},
    {.field_id = 401052102,
     .template_id = 2400119,
     .level = 188,
     .max_hp = 60769054,
     .exp = 157916,
     .defense_rate = 143,
     .maple_points = 1174},
    {.field_id = 401053001,
     .template_id = 2400115,
     .level = 221,
     .max_hp = 724863156,
     .exp = 527206,
     .defense_rate = 186,
     .maple_points = 2876},
    {.field_id = 541000300,
     .template_id = 9420510,
     .level = 217,
     .max_hp = 1776870249,
     .exp = 2033437,
     .defense_rate = 192,
     .maple_points = 3778},
    {.field_id = 541000300,
     .template_id = 9420511,
     .level = 218,
     .max_hp = 1833033543,
     .exp = 2085685,
     .defense_rate = 193,
     .maple_points = 3832},
    {.field_id = 541010050,
     .template_id = 9420512,
     .level = 218,
     .max_hp = 1833033543,
     .exp = 2085685,
     .defense_rate = 193,
     .maple_points = 3832},
    {.field_id = 541020400,
     .template_id = 9420517,
     .level = 224,
     .max_hp = 3410451405,
     .exp = 3634090,
     .defense_rate = 216,
     .maple_points = 4896},
    {.field_id = 550000400,
     .template_id = 9420533,
     .level = 203,
     .max_hp = 784065789,
     .exp = 1175213,
     .defense_rate = 171,
     .maple_points = 2728},
    {.field_id = 551030100,
     .template_id = 9420540,
     .level = 216,
     .max_hp = 1131880833,
     .exp = 1350682,
     .defense_rate = 181,
     .maple_points = 3214},
    {.field_id = 610020006,
     .template_id = 9400582,
     .level = 255,
     .max_hp = 175356168750,
     .exp = 140325762,
     .defense_rate = 274,
     .maple_points = 21462},
    {.field_id = 610040220,
     .template_id = 9400807,
     .level = 167,
     .max_hp = 17083931,
     .exp = 69508,
     .defense_rate = 113,
     .maple_points = 684},
    {.field_id = 683070400,
     .template_id = 9400658,
     .level = 235,
     .max_hp = 5198369573,
     .exp = 5118104,
     .defense_rate = 215,
     .maple_points = 5736},
    {.field_id = 683070400,
     .template_id = 9400661,
     .level = 231,
     .max_hp = 4404606888,
     .exp = 4468082,
     .defense_rate = 212,
     .maple_points = 5368},
    {.field_id = 860000032,
     .template_id = 9390016,
     .level = 221,
     .max_hp = 1334021474,
     .exp = 1546404,
     .defense_rate = 193,
     .maple_points = 3498},
    {.field_id = 863100101,
     .template_id = 9391013,
     .level = 235,
     .max_hp = 1926764145,
     .exp = 639648,
     .defense_rate = 192,
     .maple_points = 4034},
}};

struct JobLineFieldRange {
  int32_t first;
  int32_t last;
};

// evan_story forestOfTheDead, Decaying Coolie Zombie 9001027
constexpr JobLineFieldRange kEvanForestOfTheDead = {.first = 921110100,
                                                    .last = 921110100};
// evan_story deepInsideTheClocktower, Secret Master Soul Teddy 9001028
constexpr JobLineFieldRange kEvanDeepInsideTheClocktower = {.first = 922030002,
                                                            .last = 922030002};
// evan_story pirateHideout, quest 22587 Ship Captain and Ship Kru
constexpr JobLineFieldRange kEvanPirateHideout = {.first = 925110001,
                                                  .last = 925110001};
// Back Yard Jars, Evan quest 22409, Jar and Ginseng Jar 9300884 / 9300885
constexpr JobLineFieldRange kEvanBackYardJars = {.first = 925110010,
                                                 .last = 925110010};
// Dangerous Rocky Mountain, Aran quest 21752, Primitive Thief Boar 9001024
constexpr JobLineFieldRange kAranDangerousRockyMountain = {.first = 930010001,
                                                           .last = 930010001};
// Zero's Mirror World dungeons and story scenes, Kritias 329 excluded
constexpr JobLineFieldRange kZeroMirrorWorld = {.first = 321100000,
                                                .last = 328999999};
// Jett's Nautilus hidden streets: Blast Furnace, Black Barrier Cave
constexpr JobLineFieldRange kJettHiddenStreet = {.first = 552000000,
                                                 .last = 552999999};
// Beast Tamer's Arboren, Tournament of Heroes and Ossyria story fields
constexpr JobLineFieldRange kBeastTamerStory = {.first = 866000000,
                                                .last = 866999999};
// Xenon's tutorial, the Forgotten Laboratory Silo of quest 23691
constexpr JobLineFieldRange kXenonTutorial = {.first = 931060000,
                                              .last = 931060099};

constexpr auto kJobLineFields = std::to_array<JobLineFieldRange>({
    kEvanForestOfTheDead,
    kEvanDeepInsideTheClocktower,
    kEvanPirateHideout,
    kEvanBackYardJars,
    kAranDangerousRockyMountain,
    kZeroMirrorWorld,
    kJettHiddenStreet,
    kBeastTamerStory,
    kXenonTutorial,
});

struct NormalMobPoints {
  int32_t template_id;
  int32_t maple_points;
};

struct BuffedMobStats {
  int32_t template_id;
  wz::MobTemplate forced_stat;
  int32_t maple_points;
};

struct FieldMobStats {
  uint64_t key;
  wz::MobTemplate forced_stat;
  int32_t maple_points;
};

struct MobChannelCache {
  std::vector<NormalMobPoints> normal_mobs;
  util::FlatIntIndex normal_index;
  std::vector<BuffedMobStats> buffed_mobs;
  util::FlatIntIndex buffed_index;
  std::vector<FieldMobStats> field_mobs;
};

uint64_t FieldMobKey(const int32_t field_id, const int32_t template_id) {
  return (uint64_t{static_cast<uint32_t>(field_id)} << 32) |
         static_cast<uint32_t>(template_id);
}

int64_t ActualMaxHp(const wz::MobTemplate& mob) {
  return mob.final_max_hp() > 0 ? mob.final_max_hp() : mob.max_hp();
}

constexpr int32_t kMaxBuffedLevel = 255;
constexpr int64_t kMaxBuffedDefenseRate = 10000;
constexpr int64_t kMaxBuffedHp =
    std::numeric_limits<int64_t>::max() / kMaxBuffedDefenseRate;
constexpr int64_t kMaxBuffedExp = std::numeric_limits<int32_t>::max();
// The lowest final level in the Ellinia catalog, lower mobs stay stock
constexpr int32_t kMinBuffedLevel = 115;
// Ellinia catalog fit: final level = 11.86 * stock level ^ 0.58
constexpr double kBuffedLevelScale = 11.86024544401406;
constexpr double kBuffedLevelExponent = 0.58;
// Ellinia catalog fit: ln HP = a + b * level + c * level^2
constexpr double kBuffedHpLogBase = 17.802020396582282;
constexpr double kBuffedHpLogLevel = -0.054558277307653315;
constexpr double kBuffedHpLogLevelSquared = 0.00031817109185197705;
// Ellinia catalog fit: ln EXP = a + b * ln HP + c * ln level
constexpr double kBuffedExpLogBase = 7.754815515885784;
constexpr double kBuffedExpLogHp = 0.9584535673693624;
constexpr double kBuffedExpLogLevel = -2.510961463863994;
// Ellinia catalog fit: defense rate = a + b * ln HP + c * stock rate
constexpr double kBuffedDefenseBase = -270.6090274991772;
constexpr double kBuffedDefenseLogHp = 21.737886753481813;
constexpr double kBuffedDefenseStockRate = 1.3469023240111866;

int64_t ClampRounded(const double value, const int64_t lower_bound,
                     const int64_t upper_bound) {
  return static_cast<int64_t>(std::clamp(std::round(value),
                                         static_cast<double>(lower_bound),
                                         static_cast<double>(upper_bound)));
}

int32_t BuffedLevel(const wz::MobTemplate& mob) {
  return static_cast<int32_t>(
      ClampRounded(kBuffedLevelScale *
                       std::pow(static_cast<double>(std::max(mob.level(), 1)),
                                kBuffedLevelExponent),
                   1, kMaxBuffedLevel));
}

bool HasBuffedStat(const wz::MobTemplate& mob) {
  return mob.boss() == 0 && mob.exp() > 0 &&
         BuffedLevel(mob) >= kMinBuffedLevel;
}

int32_t BuffedDefenseRate(const double log_hp, const int32_t stock_rate) {
  return static_cast<int32_t>(
      ClampRounded(kBuffedDefenseBase + (kBuffedDefenseLogHp * log_hp) +
                       (kBuffedDefenseStockRate * std::max(stock_rate, 0)),
                   0, kMaxBuffedDefenseRate));
}

wz::MobTemplate MakeBuffedStat(const wz::MobTemplate& mob) {
  const int32_t level = BuffedLevel(mob);
  const double final_level = level;
  const int64_t max_hp = ClampRounded(
      std::exp(kBuffedHpLogBase + (kBuffedHpLogLevel * final_level) +
               (kBuffedHpLogLevelSquared * final_level * final_level)),
      1, kMaxBuffedHp);
  const double log_hp = std::log(static_cast<double>(max_hp));
  const auto exp = static_cast<int32_t>(
      ClampRounded(std::exp(kBuffedExpLogBase + (kBuffedExpLogHp * log_hp) +
                            (kBuffedExpLogLevel * std::log(final_level))),
                   1, kMaxBuffedExp));
  return mob.WithCombatStats(level, max_hp, exp,
                             BuffedDefenseRate(log_hp, mob.pd_rate()),
                             BuffedDefenseRate(log_hp, mob.md_rate()));
}

int32_t MaplePoints(const wz::MobTemplate& mob) {
  return mob.exp() > 0 ? reward::CalculateMobMaplePoints(
                             mob.level(), ActualMaxHp(mob), mob.pd_rate())
                       : 0;
}

MobChannelCache LoadMobChannelStats() {
  const auto& mob_info = wz::MobInfo::Get();
  const auto& settings = server::GetServerSettings();
  MobChannelCache cache;
  cache.normal_mobs.reserve(mob_info.mobs().size());
  if (settings.buffed_channels_enabled) {
    cache.buffed_mobs.reserve(mob_info.mobs().size());
    cache.field_mobs.reserve(kMobStatObservations.size());
  }
  for (const wz::MobTemplate& mob : mob_info.mobs()) {
    cache.normal_mobs.push_back(
        {.template_id = mob.template_id(), .maple_points = MaplePoints(mob)});
    if (settings.buffed_channels_enabled && HasBuffedStat(mob)) {
      const wz::MobTemplate forced_stat = MakeBuffedStat(mob);
      cache.buffed_mobs.push_back({.template_id = mob.template_id(),
                                   .forced_stat = forced_stat,
                                   .maple_points = MaplePoints(forced_stat)});
    }
  }
  if (settings.buffed_channels_enabled) {
    for (const MobStatObservation& observation : kMobStatObservations) {
      const wz::MobTemplate* mob =
          mob_info.GetMobTemplate(observation.template_id);
      if (mob == nullptr) {
        continue;
      }
      cache.field_mobs.push_back(
          {.key = FieldMobKey(observation.field_id, observation.template_id),
           .forced_stat = mob->WithCombatStats(
               observation.level, observation.max_hp, observation.exp,
               observation.defense_rate, observation.defense_rate),
           .maple_points = observation.maple_points});
    }
  }
  std::ranges::sort(cache.normal_mobs, {}, &NormalMobPoints::template_id);
  std::ranges::sort(cache.buffed_mobs, {}, &BuffedMobStats::template_id);
  std::ranges::sort(cache.field_mobs, {}, &FieldMobStats::key);
  cache.normal_index.Build(cache.normal_mobs, &NormalMobPoints::template_id);
  cache.buffed_index.Build(cache.buffed_mobs, &BuffedMobStats::template_id);
  return cache;
}

const MobChannelCache& GetMobChannelCache() {
  static const MobChannelCache cache = LoadMobChannelStats();
  return cache;
}

}  // namespace

void InitMobChannelStats() { static_cast<void>(GetMobChannelCache()); }

bool IsJobLineField(const int32_t field_id) {
  return std::ranges::any_of(
      kJobLineFields, [field_id](const JobLineFieldRange& range) {
        return field_id >= range.first && field_id <= range.last;
      });
}

MobSpawnStats GetMobSpawnStats(const int32_t field_id,
                               const int32_t mob_template_id,
                               const bool buffed) {
  const MobChannelCache& cache = GetMobChannelCache();
  if (buffed) {
    const uint64_t key = FieldMobKey(field_id, mob_template_id);
    if (const FieldMobStats* field =
            util::FindSorted(cache.field_mobs, key, &FieldMobStats::key)) {
      return {.forced_stat = &field->forced_stat,
              .maple_points = field->maple_points};
    }
    if (const BuffedMobStats* generic =
            cache.buffed_index.Lookup(cache.buffed_mobs, mob_template_id)) {
      return {.forced_stat = &generic->forced_stat,
              .maple_points = generic->maple_points};
    }
  }
  if (const NormalMobPoints* normal =
          cache.normal_index.Lookup(cache.normal_mobs, mob_template_id)) {
    return {.forced_stat = nullptr, .maple_points = normal->maple_points};
  }
  return {};
}

}  // namespace lonems::game::mob
