#ifndef LONEMS_GAME_CONSTANTS_INSTANCE_MONSTER_PARK_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_INSTANCE_MONSTER_PARK_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// Map.wz 951000000, the lobby every run returns to
inline constexpr int32_t kMonsterParkLobby = 951000000;
// Map.wz 951000100 Hidden Treasure Vault, fieldType 44
inline constexpr int32_t kMonsterParkVaultField = 951000100;
// Map.wz: a course's stage s is its base field + 100 * s
inline constexpr int32_t kMonsterParkStageFieldStep = 100;
inline constexpr int32_t kMonsterParkStageCount = 6;

inline constexpr std::string_view kMonsterParkEventPrefix = "monster_park_";
inline constexpr std::string_view kMonsterParkExtremeEventPrefix =
    "monster_park_extreme_";

enum class MonsterParkTier : uint8_t {
  kBeginner,
  kIntermediate,
  kAdvanced,
};

struct MonsterParkTierInfo {
  MonsterParkTier tier = MonsterParkTier::kBeginner;
  std::string_view name;
  int32_t level_min = 0;
  int32_t level_max = 0;
  int32_t ticket = 0;
  int32_t piece = 0;
  // String.wz Mob 9101021-9101023, the kill quests 11181-11183 count
  int32_t virtual_mob = 0;
  int32_t ticket_price = 0;
};

// Bands from the Mob 9101021-9101023 names, prices from a 2011 KMS guide
inline constexpr std::array<MonsterParkTierInfo, 3> kMonsterParkTiers = {{
    {.tier = MonsterParkTier::kBeginner,
     .name = "beginner",
     .level_min = 60,
     .level_max = 114,
     .ticket = 4001514,
     .piece = 4001513,
     .virtual_mob = 9101021,
     .ticket_price = 50'000},
    {.tier = MonsterParkTier::kIntermediate,
     .name = "intermediate",
     .level_min = 115,
     .level_max = 159,
     .ticket = 4001516,
     .piece = 4001515,
     .virtual_mob = 9101022,
     .ticket_price = 100'000},
    {.tier = MonsterParkTier::kAdvanced,
     .name = "advanced",
     .level_min = 160,
     .level_max = 250,
     .ticket = 4001522,
     .piece = 4001521,
     .virtual_mob = 9101023,
     .ticket_price = 200'000},
}};

struct MonsterParkCourseInfo {
  std::string_view slug;
  std::string_view name;
  int32_t base_field = 0;
  MonsterParkTier tier = MonsterParkTier::kBeginner;
  // Shown in the Gate's list only
  int32_t level_min = 0;
  int32_t level_max = 0;
  // The last form of the stage 6 boss
  int32_t boss = 0;
};

// Map.wz 952-954 courses by level, bands from LevelUpGuide or the mobs
inline constexpr std::array<MonsterParkCourseInfo, 21> kMonsterParkCourses = {{
    {.slug = "temple_of_darkness",
     .name = "Temple of Darkness",
     .base_field = 952040000,
     .tier = MonsterParkTier::kBeginner,
     .level_min = 60,
     .level_max = 69,
     .boss = 9800031},
    {.slug = "snowy_mountain",
     .name = "Snowy Mountain Area",
     .base_field = 952020000,
     .tier = MonsterParkTier::kBeginner,
     .level_min = 70,
     .level_max = 79,
     .boss = 9800016},
    {.slug = "silent_sea",
     .name = "Silent Sea",
     .base_field = 952030000,
     .tier = MonsterParkTier::kBeginner,
     .level_min = 75,
     .level_max = 84,
     .boss = 9800025},
    {.slug = "black_mountain",
     .name = "Black Mountain Hill",
     .base_field = 953000000,
     .tier = MonsterParkTier::kBeginner,
     .level_min = 80,
     .level_max = 89,
     .boss = 9800037},
    {.slug = "grays_hideout",
     .name = "Gray's Hideout",
     .base_field = 953010000,
     .tier = MonsterParkTier::kBeginner,
     .level_min = 85,
     .level_max = 94,
     .boss = 9800044},
    {.slug = "scorching_sand",
     .name = "Scorching Sand Desert",
     .base_field = 952050000,
     .tier = MonsterParkTier::kBeginner,
     .level_min = 95,
     .level_max = 104,
     .boss = 9800149},
    {.slug = "auto_security",
     .name = "Auto Security Area",
     .base_field = 953020000,
     .tier = MonsterParkTier::kBeginner,
     .level_min = 105,
     .level_max = 114,
     .boss = 9800050},
    {.slug = "mossy_tree",
     .name = "Mossy Tree Forest",
     .base_field = 953030000,
     .tier = MonsterParkTier::kIntermediate,
     .level_min = 115,
     .level_max = 124,
     .boss = 9800058},
    {.slug = "sky_forest",
     .name = "Sky Forest Training Center",
     .base_field = 953040000,
     .tier = MonsterParkTier::kIntermediate,
     .level_min = 120,
     .level_max = 129,
     .boss = 9800066},
    {.slug = "pirate_hideout",
     .name = "Secret Pirate Hideout",
     .base_field = 953060000,
     .tier = MonsterParkTier::kIntermediate,
     .level_min = 125,
     .level_max = 134,
     .boss = 9800156},
    {.slug = "otherworld",
     .name = "Otherworld Battleground",
     .base_field = 953070000,
     .tier = MonsterParkTier::kIntermediate,
     .level_min = 135,
     .level_max = 144,
     .boss = 9800163},
    {.slug = "isolated_forest",
     .name = "Dangerously Isolated Forest",
     .base_field = 953080000,
     .tier = MonsterParkTier::kIntermediate,
     .level_min = 140,
     .level_max = 149,
     .boss = 9800171},
    {.slug = "forbidden_time",
     .name = "Forbidden Time",
     .base_field = 953050000,
     .tier = MonsterParkTier::kIntermediate,
     .level_min = 145,
     .level_max = 154,
     .boss = 9800072},
    {.slug = "clandestine_ruins",
     .name = "Clandestine Ruins",
     .base_field = 953090000,
     .tier = MonsterParkTier::kIntermediate,
     .level_min = 150,
     .level_max = 159,
     .boss = 9800178},
    {.slug = "ruined_city",
     .name = "Ruined City",
     .base_field = 954000000,
     .tier = MonsterParkTier::kAdvanced,
     .level_min = 160,
     .level_max = 169,
     .boss = 9800084},
    {.slug = "dead_tree",
     .name = "Dead Tree Forest",
     .base_field = 954010000,
     .tier = MonsterParkTier::kAdvanced,
     .level_min = 171,
     .level_max = 180,
     .boss = 9800091},
    {.slug = "watchmans_tower",
     .name = "Watchman's Tower",
     .base_field = 954020000,
     .tier = MonsterParkTier::kAdvanced,
     .level_min = 176,
     .level_max = 185,
     .boss = 9800099},
    {.slug = "dragon_nest",
     .name = "Dragon Nest",
     .base_field = 954030000,
     .tier = MonsterParkTier::kAdvanced,
     .level_min = 181,
     .level_max = 190,
     .boss = 9800105},
    {.slug = "temple_of_oblivion",
     .name = "Temple of Oblivion",
     .base_field = 954040000,
     .tier = MonsterParkTier::kAdvanced,
     .level_min = 186,
     .level_max = 195,
     .boss = 9800113},
    {.slug = "knight_stronghold",
     .name = "Knight Stronghold",
     .base_field = 954050000,
     .tier = MonsterParkTier::kAdvanced,
     .level_min = 191,
     .level_max = 200,
     .boss = 9800119},
    {.slug = "spirit_valley",
     .name = "Spirit Valley",
     .base_field = 954060000,
     .tier = MonsterParkTier::kAdvanced,
     .level_min = 201,
     .level_max = 210,
     .boss = 9800186},
}};

// Map.wz 954050500 onFirstUserEnter mPark_summonBoss: no life entry places it
inline constexpr int32_t kKnightStrongholdBoss = 9800119;
inline constexpr std::string_view kKnightStrongholdSlug = "knight_stronghold";

struct MonsterParkExtremeInfo {
  std::string_view slug;
  std::string_view name;
  int32_t field = 0;
  // Spawned by Spiegelette 9071007, the template the clear counts
  int32_t boss = 0;
  int32_t boss_last_form = 0;
};

// Map.wz 951000200-951000270, bosses from their changeableMob templates
inline constexpr std::array<MonsterParkExtremeInfo, 8> kMonsterParkExtremes = {{
    {.slug = "witch_snowfield",
     .name = "Witch's Snowfield",
     .field = 951000200,
     .boss = 9801002,
     .boss_last_form = 9801002},
    {.slug = "altar_of_darkness",
     .name = "Altar of Darkness",
     .field = 951000210,
     .boss = 9801005,
     .boss_last_form = 9801005},
    {.slug = "hunting_house",
     .name = "Hunting House",
     .field = 951000220,
     .boss = 9801009,
     .boss_last_form = 9801009},
    {.slug = "grays_hideout",
     .name = "Gray's Hideout",
     .field = 951000230,
     .boss = 9801012,
     .boss_last_form = 9801012},
    {.slug = "secret_laboratory",
     .name = "Secret Laboratory",
     .field = 951000240,
     .boss = 9801015,
     .boss_last_form = 9801015},
    {.slug = "mossy_tree",
     .name = "Deep Inside the Mossy Tree Forest",
     .field = 951000250,
     .boss = 9801018,
     .boss_last_form = 9801020},
    {.slug = "fog_path",
     .name = "Fog-Covered Path",
     .field = 951000260,
     .boss = 9801023,
     .boss_last_form = 9801023},
    {.slug = "forbidden_time",
     .name = "Forbidden Time",
     .field = 951000270,
     .boss = 9801026,
     .boss_last_form = 9801026},
}};

// Quest.wz 11197-11199 lvmin 100 lvmax 140
inline constexpr int32_t kMonsterParkExtremeLevelMin = 100;
inline constexpr int32_t kMonsterParkExtremeLevelMax = 140;
inline constexpr int32_t kMonsterParkExtremeTicket = 4001760;
inline constexpr std::string_view kMonsterParkExtremeName = "extreme";
// Npc.wz 9071007 Spiegelette, placed on every Extreme field
inline constexpr int32_t kMonsterParkExtremeBossNpc = 9071007;
// Kills of the field's own mobs before Spiegelette shows the boss
inline constexpr int32_t kMonsterParkExtremeBossKills = 150;
// The rest of an Extreme run once its boss is down, for its drops
inline constexpr std::chrono::seconds kMonsterParkExtremeClearTime{60};

// Mob.wz 9800126-9800140 Keynoceros, the in-stage special mob
inline constexpr int32_t kMonsterParkSpecialMobFirst = 9800126;
inline constexpr int32_t kMonsterParkSpecialMobLast = 9800140;
// Percent on the first entry into each of stages 1-5, at most once a run
inline constexpr int32_t kMonsterParkSpecialMobChance = 5;

inline constexpr int32_t kMonsterParkDailyEntries = 10;
inline constexpr std::string_view kMonsterParkPqEntryKey = "monster_park";
inline constexpr std::string_view kMonsterParkEntryRecord = "mpark.entry";
inline constexpr std::string_view kMonsterParkTicketBuyRecord =
    "mpark.ticket_buy";
inline constexpr std::string_view kMonsterParkExtremeExchangeRecord =
    "mpark.extreme_exchange";
// Mary sells this many tickets a day across the three kinds
inline constexpr int32_t kMonsterParkTicketBuysPerDay = 3;
// String.wz 4001513 / 4001515 / 4001521: collect 10 for one ticket
inline constexpr int32_t kMonsterParkPiecesPerTicket = 10;
inline constexpr int32_t kMonsterParkExtremeExchangePieces = 100;
inline constexpr int32_t kMonsterParkExtremeExchangesPerDay = 1;

// Quest 12027 Check infoNumber 11462, a decimal count of today's clears
inline constexpr uint16_t kMonsterParkClearRecord = 11462;
// Quest 26522 / 26523 count Monster Park clears in QuestEx 18273 count
inline constexpr uint16_t kMonsterParkRewardsRecord = 18273;
inline constexpr std::string_view kMonsterParkRewardsKey = "count";
inline constexpr std::array<uint16_t, 2> kMonsterParkRewardsQuests = {26522,
                                                                      26523};

// Map.wz Effect.img monsterPark, each a LP 380 type 4 screen path
inline constexpr std::string_view kMonsterParkStageScreen =
    "monsterPark/stageEff/stage";
inline constexpr std::string_view kMonsterParkStageNumberScreen =
    "monsterPark/stageEff/number/";
inline constexpr std::string_view kMonsterParkFinalStageScreen =
    "monsterPark/stageEff/final";
inline constexpr std::string_view kMonsterParkSpecialMobScreen =
    "monsterPark/specialMonster";
inline constexpr std::string_view kMonsterParkExtremeBossScreen =
    "monsterPark/extremeBoss";

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_INSTANCE_MONSTER_PARK_CONSTANTS_H_
