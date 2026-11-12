#ifndef LONEMS_GAME_CONSTANTS_JOB_KANNA_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_KANNA_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// The base Max Mana of every Kanna job, CharacterStat max_mp
inline constexpr int32_t kKannaMaxMana = 100;
// 40020001's String.wz text: x Mana every 4 seconds
inline constexpr std::chrono::milliseconds kManaFontInterval{4000};
// Map.wz 807100100, the first field of the Kanna prologue
inline constexpr uint32_t kKannaStartFieldId = 807100100;
// Npc.wz conditions show the Sengoku NPCs to a Kanna by its state 2
inline constexpr uint16_t kKannaMarkerQuest = 57471;
// 40020000's text: Insight is permanently at least this level
inline constexpr int32_t kElementalBlessingInsightLevel = 30;

// The CSkillPet ZMap key of the fox, one skill pet per user
inline constexpr uint32_t kHakuFoxSkillPetKey = 1;
// String.wz Npc.img 9130081 Haku, the start NPC of 57461, never placed
inline constexpr int32_t kHakuNpcTemplateId = 9130081;
// CP 496 chat is the client's own WZ text, capped for the relay
inline constexpr size_t kSkillPetChatMaxLength = 64;
// The least time between two relayed CP 496 actions of one fox
inline constexpr std::chrono::milliseconds kSkillPetActionInterval{1000};
// A skill pet path may end this far from its owner's server position
inline constexpr int32_t kSkillPetMaxOwnerDistanceX = 600;
inline constexpr int32_t kSkillPetMaxOwnerDistanceY = 300;

// FoxManInfo::GetFoxManType 0x8B8C00 "default" -> CFoxMan+372 in 0x8B6F60
inline constexpr uint16_t kFoxManTypeDefault = 0;
// CFoxMan::CanSendExclRequest 0x8B0260 from CheckDemand waits 500 ms
inline constexpr std::chrono::milliseconds kFoxManActionSetInterval{500};
// 42101021's text: every 2 attacks defended against use up 1 fire
inline constexpr int64_t kFoxfireHitsPerFire = 2;
// CFoxMan::OnModified 0x8B68F0 bit 0: a u32 fan item id -> CFoxMan+384
inline constexpr uint8_t kFoxManModifiedFan = 0x01;
// OnFoxManPacket 0x141C7A0 LP 511 local u8: nonzero clears the excl flag
inline constexpr uint8_t kFoxManModifiedKeepExclRequest = 0;
// OnFoxManActionSetUsed 0x14468B0 u8: nonzero plays it on a local user too
inline constexpr uint8_t kFoxManActionSetNotForced = 0;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_KANNA_CONSTANTS_H_
