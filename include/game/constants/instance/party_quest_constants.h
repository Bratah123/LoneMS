#ifndef LONEMS_GAME_CONSTANTS_INSTANCE_PARTY_QUEST_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_INSTANCE_PARTY_QUEST_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// SetToolTip_PartyQuestInfo 0x1373940 shows max(5 - QR, 0) entries left
inline constexpr int32_t kDailyChallengeLimit = 5;
// SetToolTip_PartyQuestInfo 0x1373940 uses 3 for this dailyChallenge quest
inline constexpr uint16_t kDailyChallengeShortQuest = 7216;
inline constexpr int32_t kDailyChallengeShortLimit = 3;
// QuestEx key of a dailyChallenge quest holding the day its count is for
inline constexpr std::string_view kDailyChallengeDayKey = "day";
// CTextAnalyzer::AnalyzeText 0x15E43E0 #jcmp# -> QuestEx <quest> cmp
inline constexpr std::string_view kPartyQuestClearKey = "cmp";
// CTextAnalyzer::AnalyzeText 0x15E43E0 #jmin# -> QuestEx <quest> min
inline constexpr std::string_view kPartyQuestBestMinKey = "min";
// CTextAnalyzer::AnalyzeText 0x15E43E0 #jsec# -> QuestEx <quest> sec
inline constexpr std::string_view kPartyQuestBestSecKey = "sec";
// CTextAnalyzer::AnalyzeText 0x15E43E0 prints #jdate# raw from QuestEx date
inline constexpr std::string_view kPartyQuestBestDateKey = "date";
// GetDiscountPointByGuildSkill 0xC57000 discounts only this point quest
inline constexpr uint16_t kPartyQuestPointQuest = 7907;
inline constexpr int32_t kMaxPartyQuestPointGrant = 1'000'000;
// Seconds a run may hold stat change items apart
inline constexpr int32_t kMaxPartyQuestConsumeItemCoolTime = 60;
// Of NX Credit or Maple Points in a clearReward, before the NX rate
inline constexpr int32_t kMaxPartyQuestCashGrant = 1'000'000;
// Timed record prefix of a PQ whose PQuest.img has no dailyChallenge
inline constexpr std::string_view kPartyQuestDailyRecordPrefix = "pq.";
inline constexpr std::string_view kPqEntryDataFile =
    "timed_entries/pq_entry.toml";
inline constexpr size_t kMaxPqEntryGroupKeyLength = 32;
inline constexpr size_t kMaxPqEntryGroups = 64;
inline constexpr int32_t kMaxPqEntryLimit = 100;

// Map.wz Effect.img quest/party/clear, the stage clear screen
inline constexpr std::string_view kPartyQuestClearScreen = "quest/party/clear";
// Map.wz Effect.img quest/party/wrong_kor, the fail screen
inline constexpr std::string_view kPartyQuestFailScreen =
    "quest/party/wrong_kor";
// Sound.wz Party1.img Clear
inline constexpr std::string_view kPartyQuestClearSound = "Party1/Clear";
// Sound.wz Party1.img Failed
inline constexpr std::string_view kPartyQuestFailSound = "Party1/Failed";

// How long a failed or finished run shows its effects before everyone leaves
inline constexpr std::chrono::seconds kPartyQuestEndGrace{5};
inline constexpr size_t kMaxPartyQuestStages = 16;
inline constexpr size_t kMaxPartyQuestEntryFields = 8;
inline constexpr size_t kMaxPartyQuestClosedPortals = 32;
inline constexpr size_t kMaxPartyQuestStripItems = 16;
inline constexpr size_t kMaxPartyQuestSharedPickups = 16;
inline constexpr size_t kMaxPartyQuestRewardItems = 8;
inline constexpr size_t kMaxPartyQuestStageExits = 4;
inline constexpr size_t kMaxPartyQuestStageGoals = 8;
inline constexpr size_t kMaxPartyQuestReveals = 16;
inline constexpr size_t kMaxPartyQuestSignalArgs = 4;
inline constexpr size_t kMaxPartyQuestSignalName = 32;
inline constexpr size_t kMaxPartyQuestSignalText = 64;
inline constexpr size_t kMaxPartyQuestNameLength = 32;
// A stage clearScreen / clearSound Map.wz or Sound.wz path
inline constexpr size_t kMaxPartyQuestEffectPathLength = 128;
// CField_KillCount's counter draws three digits
inline constexpr uint16_t kMaxPartyQuestKillCount = 999;
// Map.wz spawn rects one field copy may switch off
inline constexpr size_t kMaxDisabledSpawnRects = 16;
// Templates a respawn filter may list
inline constexpr size_t kMaxRespawnTemplates = 16;
inline constexpr int32_t kMaxPartyQuestLevel = 250;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_INSTANCE_PARTY_QUEST_CONSTANTS_H_
