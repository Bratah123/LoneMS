#ifndef LONEMS_GAME_CONSTANTS_SCRIPT_SCRIPT_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_SCRIPT_SCRIPT_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// The most NPCs scripts may add to one field at a time
inline constexpr size_t kMaxScriptNpcsPerField = 32;
// The client's node rect is 20 px each way. The rest covers a second of lag
inline constexpr int32_t kDirectionNodeSlack = 300;
// Added to a delay or a key pattern before its answer counts as lost
inline constexpr std::chrono::seconds kDirectionAnswerSlack{5};
// The longest delay or key pattern a script may ask for
inline constexpr int32_t kMaxDirectionWaitMs = 10 * 60 * 1000;
// The most items one forced look may hold
inline constexpr size_t kMaxForcedLookItems = 16;
// The most images one sayImage dialog shows
inline constexpr size_t kMaxSayImages = 16;
// The longest WZ path a script may send as an effect, sound or image
inline constexpr size_t kMaxScriptPathLength = 256;
// The longest chat log line a script may send
inline constexpr size_t kMaxScriptMessageLength = 1024;
// quest_records.value is a VARCHAR(255)
inline constexpr size_t kMaxQuestRecordLength = 255;
// The most mesos one script drop may hold
inline constexpr int32_t kMaxScriptDropMeso = 1'000'000;
// How long playVideo waits for the end. DemonSlayer1.avi plays 88 s
inline constexpr std::chrono::minutes kVideoAnswerTimeout{3};
inline constexpr std::chrono::seconds kMinDirectionInputWait{5};
inline constexpr std::chrono::seconds kMaxDirectionInputWait{300};
inline constexpr int32_t kMaxScriptEmotion = 63;
inline constexpr int32_t kMaxScriptEmotionMs = 60'000;
inline constexpr int64_t kMaxScriptMobMaxHp = int64_t{1} << 53;
inline constexpr size_t kMinBalloonTextLength = 1;
inline constexpr size_t kMaxBalloonTextLength = 255;
inline constexpr int32_t kMinBalloonSeconds = 1;
inline constexpr int32_t kMaxBalloonSeconds = 30;
inline constexpr int32_t kDefaultBalloonWidth = 150;
inline constexpr int32_t kMaxBalloonWidth = 1024;
inline constexpr size_t kMaxMazeAreaLength = 16;
inline constexpr int32_t kMaxMazeCoordinate = 99;
inline constexpr int32_t kMaxHonorExpGrant = 100'000;
inline constexpr int32_t kMaxTaughtSkillDays = 365;
inline constexpr size_t kMinTimedRecordPrefixLength = 6;
inline constexpr size_t kMaxQuestExKeyLength = 32;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_SCRIPT_SCRIPT_CONSTANTS_H_
