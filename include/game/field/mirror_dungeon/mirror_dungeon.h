#ifndef LONEMS_GAME_FIELD_MIRROR_DUNGEON_MIRROR_DUNGEON_H_
#define LONEMS_GAME_FIELD_MIRROR_DUNGEON_MIRROR_DUNGEON_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/field/field_instance.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::wz {
struct TimeGateVillage;
}  // namespace lonems::wz

namespace lonems::game::field {

class FieldManager;

// The Mirror World towns and dungeons. Zero's Temple 320000000 lies outside
inline constexpr int32_t kMirrorWorldFirstField = 321100000;
inline constexpr int32_t kMirrorWorldLastField = 329999999;
// A Zero gains this much WP for each mob it helps kill in the Mirror World
inline constexpr int32_t kWpPerMirrorWorldKill = 1;
// Clear EXP is the boss's Mob.wz exp times this
inline constexpr int64_t kMirrorDungeonClearExpMultiple = 20;
// The share of the clear EXP a user above the dungeon's level range keeps
inline constexpr int64_t kMirrorDungeonOverLevelExpPercent = 10;
inline constexpr int32_t kMirrorDungeonClearWp = 100;
// How long the party may stay in the cleared run before it closes
inline constexpr std::chrono::seconds kMirrorDungeonClearedStay{60};
// The n-th run of town 321 + t meets the n-th Mob.wz boss from 2600000 + 100t
inline constexpr int32_t kMirrorDungeonBossFirstId = 2600000;
inline constexpr int32_t kMirrorDungeonBossTownSpan = 100;
inline constexpr int32_t kMirrorDungeonFirstTown = 321000000;
inline constexpr int32_t kMirrorDungeonTownStep = 1000000;
// QuestEx keys of a dungeon's recordID: daily entries and the clear record
inline constexpr std::string_view kMirrorDungeonLastEnterDate = "lastEnterDate";
inline constexpr std::string_view kMirrorDungeonLastEnterCount =
    "lastEnterCount";
inline constexpr std::string_view kMirrorDungeonClearCount = "count";
inline constexpr std::string_view kMirrorDungeonBestSeconds = "best";
// CP 718 key and CP 446 village caps
inline constexpr size_t kMaxMirrorDungeonKeyLength = 32;
inline constexpr size_t kMaxTimeGateVillageLength = 8;
// The FieldInstanceConfig name of a run
inline constexpr std::string_view kMirrorDungeonRunName = "MirrorDungeonRun";

[[nodiscard]] bool IsMirrorWorldField(int32_t field_id);
// The kill WP of one attacker of a mob that died in field_id
void GainMirrorWorldKillWp(user::User& user, int32_t field_id);
// LP 425 when field_id is a town that lists dungeons, else nothing
void SendMirrorDungeonList(user::User& user, int32_t field_id);
// CP 718. Answers LP 678 on every refusal
void EnterMirrorDungeon(FieldManager& manager, user::User& user,
                        std::string_view key, FieldClock::time_point now);
// CP 719: out of the run, or out of a stage field to its town
void LeaveMirrorDungeon(FieldManager& manager, user::User& user,
                        FieldClock::time_point now);
// nextDungeonN is stage +N, beforeDungeonN stage -N. Forward needs the clear
[[nodiscard]] std::optional<int32_t> MirrorDungeonStageField(
    const user::User& user, int32_t offset);
// mirrorDungeonBossFirst1-3: the run's boss, once per boss stage
bool SpawnMirrorDungeonBoss(const user::User& user);
// _IsEnabledVillage 0x1332090: the village's quest gate
[[nodiscard]] bool IsTimeGateVillageEnabled(const user::User& user,
                                            const wz::TimeGateVillage& village);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_MIRROR_DUNGEON_MIRROR_DUNGEON_H_
