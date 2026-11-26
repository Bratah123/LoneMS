#ifndef LONEMS_GAME_SKILL_SKILL_H_
#define LONEMS_GAME_SKILL_SKILL_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "game/character/character_data.h"
#include "game/field/field_state.h"
#include "game/item/body_part.h"
#include "game/skill/skill_id.h"
#include "game/stat/temporary_stat.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

[[nodiscard]] constexpr bool IsSkillIn(const std::span<const SkillId> skills,
                                       const int32_t skill_id) {
  return std::ranges::contains(skills, skill_id, SkillIdValue);
}

[[nodiscard]] constexpr bool IsSkillInSorted(
    const std::span<const SkillId> sorted_skills, const int32_t skill_id) {
  return std::ranges::binary_search(sorted_skills,
                                    static_cast<SkillId>(skill_id));
}

// is_keydown_skill 0x6E7D20. Their CP 229 use belongs to the attack path
[[nodiscard]] bool IsKeydownSkill(int32_t skill_id);

// get_max_gauge_time 0x6E9CE0: the keydown milliseconds of a full gauge
[[nodiscard]] int32_t GetMaxGaugeTime(int32_t skill_id);

// is_mark_of_nightlord_skill 0xC6B370
[[nodiscard]] bool IsMarkOfNightLordSkill(int32_t skill_id);

// is_antirepeat_buff_skill 0xC6B9C0. CP 229 carries the caster's point
[[nodiscard]] bool IsAntiRepeatBuffSkill(int32_t skill_id);

// CChangeSkillIDMan::IsSetPoseSkill 0xC6D3A0. CP 229 carries a pose skill
[[nodiscard]] bool IsSetPoseSkill(int32_t skill_id);

// PoseType n, the pose GetPoseFromSkillID 0xC6D3E0 gives a skill
enum class Pose : int32_t {
  kNone = 0,
  kFallingMoon = 1,
  kRisingSun = 2,
};

// CChangeSkillIDMan::GetPoseFromSkillID 0xC6D3E0: 0 off the line, -1 above 2
[[nodiscard]] int32_t GetPoseFromSkillID(int32_t skill_id);

// CChangeSkillIDMan::IsSkillonlyIfInPose 0xC72B50
[[nodiscard]] bool IsSkillOnlyIfInPose(int32_t skill_id);

// CChangeSkillIDMan::GetPoseSkillFromAttackSkill 0xC73070, 0 for no pose
[[nodiscard]] int32_t GetPoseSkillFromAttackSkill(int32_t skill_id);

// TryDoingMeleeAttack 0x14DF595 sends this id for a hold at its full gauge
[[nodiscard]] int32_t GetKeydownFullGaugeSkill(int32_t skill_id);

// A skill whose CP 229 carries the bitmap of CUserLocal::FindParty 0x1531470
[[nodiscard]] bool IsPartyStatChangeSkill(int32_t skill_id);
[[nodiscard]] constexpr bool IsPartyStatChangeAdminSkill(const int32_t id) {
  return id == SkillIdValue(SkillId::kSuperGmBless) ||
         id == SkillIdValue(SkillId::kSuperGmHyperBody);
}

// FindParty 0x1531470 picks only dead members for these, never the caster
[[nodiscard]] bool IsPartyReviveSkill(int32_t skill_id);

// FindParty 0x1531470: a member inside the level's lt / rb rect, mirrored
// when the caster faces right, plus the slack for positions that lag
[[nodiscard]] bool IsInPartySkillRange(const wz::SkillLevelData& data,
                                       field::FieldPoint caster,
                                       bool caster_facing_left,
                                       field::FieldPoint member);

// is_heros_will_skill 0xC69590: castable through a Seal or a Stun
[[nodiscard]] bool IsHeroWillSkill(int32_t skill_id);
// DoActiveSkill 0x154D7C0 lets these through a Seal or a Stun as well
[[nodiscard]] bool IsSealExemptSkill(int32_t skill_id);
// DoActiveSkill 0x154EC0C lets these through a Seal only
[[nodiscard]] bool IsSealOnlyExemptSkill(int32_t skill_id);

// is_teleport_mastery_skill 0xC6B8F0
[[nodiscard]] bool IsTeleportMasterySkill(int32_t skill_id);
// The first learned one is the skill a Teleport Mastery hit sends
[[nodiscard]] std::span<const int32_t> GetTeleportMasteryLookupOrder();
// is_affectedarea_repeat_attack 0xC71FA0: the owner attacks in it with CP 109
[[nodiscard]] bool IsAreaDotSkill(int32_t skill_id);
// TryDoingAreaDot 0x1542182: the skill CP 109 sends for an area of this skill
[[nodiscard]] int32_t GetAreaDotAttackSkill(int32_t area_skill_id);
// is_distortion_field_skill 0xC6C690: LP 846 carries the area's flip u8
[[nodiscard]] bool IsDistortionFieldSkill(int32_t skill_id);
// is_final_attack_during_cooltime 0xC6D350
[[nodiscard]] bool IsFinalAttackDuringCooltimeSkill(int32_t skill_id);
// get_final_attack_during_cooltime_skill 0xC6D370, 0 for a job without one
[[nodiscard]] int32_t GetFinalAttackDuringCooltimeSkill(int32_t job);
// The final attack LP 672 names for a cooltime source, 0 for none
[[nodiscard]] int32_t GetCooltimeFinalAttack(int32_t cooltime_skill_id);

// DoActiveSkill_TownPortal 0x153B4B0, 0x1544020: CP 229 ends u16 x, u16 y, u8 0
[[nodiscard]] bool HasSkillUsePoint(int32_t skill_id);
// DoActiveSkill_Heal 0x1534EE0 and TryDoingMagicAttack 0x15035C6 always write
[[nodiscard]] bool HasSkillUsePartyBits(int32_t skill_id);
// 0x1540366 and DoActiveSkill_Heal 0x1534EE0: a u16 and a u8 before the mobs
[[nodiscard]] bool HasSkillUseInnerTrailer(int32_t skill_id);
// CUserLocal::Update 0x1529701: the hold sends CP 229 ticks, LP 54 each
[[nodiscard]] bool IsSkillUseTickSkill(int32_t skill_id);
// TryDoingPreparedSkill 0x1556C80: a CP 231 with no keydown hold
[[nodiscard]] bool IsPreparedSkill(int32_t skill_id);

// SKILLENTRY::IsCorrectWeaponType 0xCD9680 with both weapons always named
[[nodiscard]] bool IsCorrectWeaponType(const wz::SkillEntry& skill,
                                       int32_t weapon_type,
                                       int32_t sub_weapon_type);
// CUserLocal::IsEquippedCorrectWeaponForSkill 0x1530950 on the worn weapons
[[nodiscard]] bool IsEquippedCorrectWeaponForSkill(
    const character::CharacterData& character, const wz::SkillEntry& skill);
[[nodiscard]] item::WeaponType GetWornWeaponType(
    const character::CharacterData& character, item::BodyPart part);

// False keeps a member's job out of the party copy of the skill
[[nodiscard]] bool CanReceivePartySkill(int32_t skill_id, int32_t member_job);

// The percent of a potion's HP the character gets, 100 for most jobs
[[nodiscard]] int32_t GetPotionHpRate(
    const character::CharacterData& character);

// CUserLocal::DoActiveSkill 0x154B2B0 runs these as DoActiveSkill_FieldTransfer
[[nodiscard]] bool IsFieldTransferSkill(int32_t skill_id);

// SendSkillUseRequest 0x153FCF0 lists the mobs a skill found after its bits
[[nodiscard]] bool IsTargetMobSkill(int32_t skill_id);
// CP 229s with no cost of their own: 2321055, 42100010, Dominion's bat
[[nodiscard]] bool IsSkillUseWithoutConsume(int32_t skill_id);
// get_flashjump_skill_id 0xC71BB0: the client jumps and sends only the cost
[[nodiscard]] bool IsFlashJumpSkill(int32_t skill_id);

enum class FieldTransferError : uint8_t {
  kPortalScrollLimit,
  kSpecificPortalScrollLimit,
  kNoDestination,
};

[[nodiscard]] std::string_view FieldTransferErrorName(FieldTransferError error);

// DoActiveSkill_FieldTransfer 0x1536E40: the level's x field, after its gates
[[nodiscard]] std::expected<int32_t, FieldTransferError> PlanFieldTransfer(
    int32_t field_limit, const wz::SkillLevelData& data);

// get_novice_skill_root 0x8BC8E0: the beginner skill root of a job
[[nodiscard]] int32_t GetNoviceSkillRoot(int32_t job);
// get_novice_skill_as_race 0xC4C810: a root 0 beginner skill on the job's root
[[nodiscard]] int32_t GetNoviceSkillAsRace(int32_t skill_id, int32_t job);

// check_skill_root 0xCD99E0 without its stolen and making skill cases
[[nodiscard]] bool CheckSkillRoot(int32_t job, int32_t skill_id);
// The skill sits on a beginner, advancement or hyper tab of the job's book
[[nodiscard]] bool IsJobBookSkill(int32_t job, const wz::SkillEntry& skill);
// CSkillInfo::IsSkillVisible 0xCD6350: the Rogue 400 split by sub job
[[nodiscard]] bool IsSkillVisible(int32_t job, int32_t sub_job,
                                  int32_t skill_id);

// get_novice_skill_point 0xC77820: free beginner skill points
[[nodiscard]] int32_t GetNoviceSkillPoint(
    const character::CharacterData& character);

// get_novice_skill_from_race 0x4A1300: a beginner skill without its root
[[nodiscard]] int32_t GetNoviceSkillFromRace(int32_t skill_id);

// is_iceknight_skill 0xC70B80: the Ice Knight transformation's skills
[[nodiscard]] bool IsIceKnightSkill(int32_t skill_id);

// is_pvp_race_effect_skill 0xC6B570 or is_pvp_job_effect_skill 0xC6B5C0
[[nodiscard]] bool IsPvpEffectSkill(int32_t skill_id);

// SKILLENTRY::ReqUserLevel::GetNeedLevel 0x57DD50: the level for skill_level
[[nodiscard]] int32_t GetNeedLevel(const wz::ReqUserLevel& req,
                                   int32_t skill_level);

// The ExtendSP book a skill takes its SP from
[[nodiscard]] uint8_t GetSkillSpBook(int32_t job, const wz::SkillEntry& skill);

enum class SkillUpError : uint8_t {
  kUnknownSkill,
  kBadCount,
  kHyperSkill,
  kInvisible,
  kHiddenForSubJob,
  kWrongJob,
  kNotLearnable,
  kPvpSkill,
  kLevelTooLow,
  kRequiredSkill,
  kRequiredAmount,
  kMasterLevel,
  kMaxLevel,
  kNotEnoughSp,
};

[[nodiscard]] std::string_view SkillUpErrorName(SkillUpError error);

// OnChangeSkillRecordResult 0x16FF570 removes a record below level 0
inline constexpr int32_t kRemovedSkillRecordLevel = -1;

struct SkillUpPlan {
  character::SkillRecord record;
  // True when the beginner skill points pay, not the stored SP
  bool novice = false;
  uint8_t sp_book = 0;
  int32_t sp_cost = 0;
};

// The WZ fields PlanGenericBuff maps, one stat each
inline constexpr size_t kMaxBuffStats = 8;

// A tier 1 buff: the stats one skill level sets and for how long
struct BuffPlan {
  std::array<stat::TemporaryStatEntry, kMaxBuffStats> stats{};
  size_t count = 0;

  [[nodiscard]] std::span<const stat::TemporaryStatEntry> entries() const {
    return std::span(stats).first(count);
  }
};

// One stat a skill level sets, from its reason and Skill.wz time
[[nodiscard]] stat::TemporaryStatEntry MakeSkillTemporaryStat(
    stat::CharacterTemporaryStat temporary_stat, int32_t value,
    const wz::SkillEntry& skill, int32_t level,
    stat::TemporaryStatClock::time_point now);

// nullopt when the level data has a field no supported stat covers
[[nodiscard]] std::optional<BuffPlan> PlanGenericBuff(
    const wz::SkillEntry& skill, int32_t level,
    stat::TemporaryStatClock::time_point now);

// get_req_amount_sum 0xCD8D80: pure levels of the skills sorted before it
[[nodiscard]] int32_t ReqAmountSum(const character::CharacterData& character,
                                   const wz::SkillEntry& skill);
// GetSkillLevelUpState 0x16739A0 and OnSkillLevelUp 0x120F4E0, count levels
[[nodiscard]] std::expected<SkillUpPlan, SkillUpError> PlanSkillUp(
    const character::CharacterData& character, const wz::SkillEntry& skill,
    int32_t count);

// A mastery book's Item.wz info: its skill list, masterLevel, reqSkillLevel
struct SkillLearnItem {
  std::span<const int32_t> skill_ids;
  int32_t master_level = 0;
  int32_t req_skill_level = 0;
};
// The book's first listed skill whose master level it raises, if any
[[nodiscard]] std::optional<character::SkillRecord> PlanSkillLearnItem(
    const character::CharacterData& character, const SkillLearnItem& book);

// is_usable_hyperskill_job 0xC6F2A0
[[nodiscard]] bool IsUsableHyperSkillJob(int32_t job);
// get_hyper_skill_point 0xCE1F60: the points of one Skill.wz hyper type left
[[nodiscard]] int32_t GetHyperSkillPoint(
    const character::CharacterData& character, int32_t hyper_type);
// CP 413 from CUIHyperSkill::OnSkillLevelUpButton 0xFF2FE0: one level
[[nodiscard]] std::expected<SkillUpPlan, SkillUpError> PlanHyperSkillUp(
    const character::CharacterData& character, const wz::SkillEntry& skill);

// CWvsContext::GetCurrentHyperSkillResetCost 0x16893C0
[[nodiscard]] int32_t GetCurrentHyperSkillResetCost(
    const character::CharacterData& character);
struct HyperSkillResetPlan {
  std::vector<character::SkillRecord> records;
  int32_t cost = 0;
  // The reset count the client reads the next cost from
  int32_t reset_count = 0;
};
// CP 414 from CUIHyperSkill::OnButtonClicked 0xFF3630: every hyper to level 0
[[nodiscard]] std::expected<HyperSkillResetPlan, std::string_view>
PlanHyperSkillReset(const character::CharacterData& character);

// Air Riot's CP 145 point (0x141A9C8), which LP 672 echoes for Shock Wave
struct FinalAttackPoint {
  bool left = false;
  int16_t x = 0;
  int16_t y = 0;
};

// CP 145 from CUser::SendFinalAttackRequestPacket 0x141A7F0
struct FinalAttackRequest {
  // TryDoingMagicAttack 0x1503775 sends the cooltime skill first, 0 else
  int32_t cooltime_skill_id = 0;
  int32_t skill_id = 0;
  int32_t delay = 0;
  // CUser+35976, which LP 672 hands back for TryDoingFinalAttack 0x1548E50
  uint32_t target = 0;
  FinalAttackPoint point;
  // 0x141AA1C: CUser+172 slot 8, 1 when the Zero standby form sends it
  uint8_t zero_sub = 0;
};
// CP 145 adds the point only for this source (0x141A9C8)
[[nodiscard]] bool HasFinalAttackPoint(int32_t source_skill_id);

// What LP 672 tells TryRegisterFinalAttackBySvrRequest 0x1493990
struct FinalAttackGrant {
  int32_t source_skill_id = 0;
  int32_t skill_id = 0;
  int32_t level = 0;
  // TryDoingFinalAttack fires only with a weapon of this type
  int32_t weapon_type = 0;
  int32_t delay = 0;
  uint32_t target = 0;
  FinalAttackPoint point;
};
// CUserLocal::OnFinalAttackRequest 0x149CBA0 reads the point for this one
[[nodiscard]] bool HasFinalAttackGrantPoint(int32_t final_skill_id);

enum class FinalAttackError : uint8_t {
  kUnknownSkill,
  kFinalAttackSource,
  kNoFinalAttack,
  kFinalAttackStatOff,
  kSourceMissed,
  kWrongWeapon,
  kNoProc,
  kAutoAddAttack,
};

[[nodiscard]] std::string_view FinalAttackErrorName(FinalAttackError error);

// A final attack LP 672 names in place of one the source's list names
[[nodiscard]] bool IsFinalAttackUpgrade(int32_t skill_id);

// The entry SendFinalAttackRequestPacket picks, its weapon and its prop roll
[[nodiscard]] std::expected<FinalAttackGrant, FinalAttackError> PlanFinalAttack(
    const character::CharacterData& character,
    const stat::TemporaryStats& temporary, const FinalAttackRequest& request,
    bool source_hit, int64_t now_millis, util::Rng& rng);
// The 16-byte CP 145: prop roll at the cooltime skill's level
[[nodiscard]] std::expected<FinalAttackGrant, FinalAttackError>
PlanCooltimeFinalAttack(const character::CharacterData& character,
                        const FinalAttackRequest& request, bool source_hit,
                        util::Rng& rng);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_SKILL_H_
