#ifndef LONEMS_USER_COMBAT_USER_SKILLS_H_
#define LONEMS_USER_COMBAT_USER_SKILLS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "game/combat/combat.h"
#include "game/field/field_state.h"
#include "game/field/pool/town_portal_pool.h"
#include "game/skill/skill_event.h"
#include "user/user.h"
#include "world/party/party.h"

namespace lonems::game::character {
struct SkillCooltime;
}  // namespace lonems::game::character

namespace lonems::game::combat {
struct ActiveSkillConsume;
}  // namespace lonems::game::combat

namespace lonems::game::field {
class Field;
class MovePath;
enum class OpenGateSlot : uint8_t;
}  // namespace lonems::game::field

namespace lonems::game::skill {
struct RequestSkillLevel;
struct SkillUseRequest;
}  // namespace lonems::game::skill

namespace lonems::game::stat {
struct LearnedSkill;
}  // namespace lonems::game::stat

namespace lonems::wz {
class SkillEntry;
class SkillLevelData;
}  // namespace lonems::wz

namespace lonems::user {

class UserSkills {
 public:
  explicit UserSkills(User& user);
  UserSkills(const UserSkills&) = delete;
  UserSkills& operator=(const UserSkills&) = delete;
  UserSkills(UserSkills&&) = delete;
  UserSkills& operator=(UserSkills&&) = delete;
  ~UserSkills() = default;
  // The skill event hooks this user runs, rebuilt with the stats
  [[nodiscard]] const game::skill::SkillEventSubscriptions& skill_events()
      const {
    return skill_events_;
  }
  // Hook values the client keeps in CWvsContext members no packet carries
  [[nodiscard]] const game::skill::SkillValues& skill_values() const {
    return skill_values_;
  }
  // False when full. A skill's first or last value rebuilds the subscriptions
  bool SetSkillValue(int32_t skill_id, size_t index, int64_t value);
  void ClearSkillValues(int32_t skill_id);
  // Sends LP 578 and LP 550 for each passive effect that changed
  void SyncPassiveEffects();
  // CheckConsumeForActiveSkill 0x14C1210 on the state User keeps
  [[nodiscard]] game::combat::ActiveSkillConsume CheckActiveSkillConsume(
      int32_t skill_id, int32_t level,
      std::chrono::steady_clock::time_point now, bool zero_keydown_mp,
      bool keydown_power_paid = false) const;
  // The client only compares powerCon, so the server spends the gauge (LP 45)
  void PaySurplusSupply(int32_t power);
  // A CP 227 whose database work has not answered yet
  [[nodiscard]] bool link_skill_request_pending() const {
    return link_skill_request_pending_;
  }
  void set_link_skill_request_pending(const bool pending) {
    link_skill_request_pending_ = pending;
  }
  void OnMovePathRelayed(const game::field::MovePath& path);
  // Always answers LP 49 so the client unlocks
  void OnSkillUpRequest(int32_t skill_id, int32_t count);
  // Always answers LP 49 so the client unlocks
  void OnHyperSkillUpRequest(int32_t skill_id);
  // Always answers LP 249, or LP 49 outside a field, so the client unlocks
  void OnHyperSkillResetRequest(uint8_t all, uint8_t type);
  // Sets a skill's level, and its master level when given, then LP 49
  [[nodiscard]] bool TeachSkill(int32_t skill_id, int32_t level,
                                std::optional<int32_t> master_level);
  [[nodiscard]] bool TeachSkillUntil(int32_t skill_id, int32_t level,
                                     int64_t date_expire);
  // Deletes the record, so the skill window no longer lists it. False if none
  [[nodiscard]] bool RemoveSkill(int32_t skill_id);
  // Every owned or job book skill, hyper included, to its max. One LP 49
  size_t MaxSkills();
  // CharacterData::SetStealMemory 0x16DD770: the row and a permanent record
  void SetStealMemory(uint8_t job_level, uint8_t slot, int32_t skill_id,
                      int32_t level, int32_t master_level);
  // CharacterData::RemoveStealMemory 0x16D9C90: the row, record and pairs
  bool RemoveStealMemory(uint8_t job_level, uint8_t slot);
  // Every row, record and pair, how many rows went
  size_t ClearStealMemories();
  // mStealSkillInfo of the memory skill, 0 erases the pair
  void SetStealSkill(int32_t memory_skill_id, int32_t stolen_skill_id);
  // CP 231 / 230 / 927: the keydown hold the attack packets are checked by
  void OnSkillPrepareRequest(const game::combat::SkillPrepareRequest& request,
                             std::chrono::steady_clock::time_point now);
  void OnSkillCancelRequest(int32_t skill_id);
  void OnSkillPrepareEnd();
  [[nodiscard]] bool TakeKeydownSteering(
      std::chrono::steady_clock::time_point now, uint8_t records);
  // CP 382 / 383 and a CP 230's kClear, run as kComboRequest
  void OnComboRequest(game::skill::ComboRequestKind kind, int32_t skill_id);
  [[nodiscard]] const std::optional<game::combat::KeydownHold>& keydown_hold()
      const {
    return keydown_hold_;
  }

  // Always answered. A field transfer returns where the caller sends it
  [[nodiscard]] std::optional<game::field::TransferTarget> OnSkillUseRequest(
      const game::skill::SkillUseRequest& request,
      std::chrono::steady_clock::time_point now);
  // Ends grenades (LP 563) and the door data past their time
  void UpdateSkillObjects(std::chrono::steady_clock::time_point now);
  // Heals the user and each valid member of the bits by percent of max HP
  void ApplyPartyHeal(const wz::SkillEntry& skill, int32_t level,
                      uint8_t affected_member_bits, int32_t percent);
  // Revives each valid dead member of the bits where it lies
  void ReviveParty(const wz::SkillEntry& skill, int32_t level,
                   uint8_t affected_member_bits) const;
  // The members of the bits in this field and the skill's range
  [[nodiscard]] size_t FindAffectedMembers(
      const wz::SkillLevelData& data, uint8_t affected_member_bits, bool dead,
      std::span<User*, world::party::kMaxPartyMembers> out) const;
  // Replaces the user's door with one at point in this field, to town
  void OpenTownPortal(int32_t skill_id, int32_t town_id,
                      game::field::FieldPoint point,
                      std::chrono::steady_clock::duration life);
  // The door leaves its field and the door data is cleared
  void CloseTownPortal(game::field::TownPortalRemoveType remove);
  [[nodiscard]] const std::optional<game::field::TownPortalRecord>&
  town_portal() const {
    return town_portal_;
  }
  // The door data the party or LP 107 carries, none without a door
  [[nodiscard]] world::party::TownPortal TownPortalData() const;
  // CP 343 against the owner's door record. Where it sends the user
  [[nodiscard]] std::optional<game::field::TransferTarget>
  OnEnterTownPortalRequest(
      uint32_t owner_id, game::field::TownPortalEnterMode mode,
      const std::optional<game::field::TownPortalRecord>& owner_portal);
  // Shows the skill's moveEffect on the user to the field it arrived in
  void ShowSkillMoveEffect(int32_t skill_id);
  // CP 344 at a gate of this field, LP 44 always. Accepted moves the user
  void OnEnterOpenGateRequest(uint32_t owner_id, game::field::FieldPoint gate,
                              game::field::OpenGateSlot from);
  // A super nova's effect opens the repeat once when no CP 229 did. No reply
  void OnSkillEffectRequest(const game::combat::SkillEffectRequest& request,
                            std::chrono::steady_clock::time_point now);
  // CP 474 on the open repeat: kRepeatSkillState, then LP 574 when accepted
  void OnRepeatSkillStateRequest(
      const game::combat::RepeatSkillStateRequest& request,
      std::chrono::steady_clock::time_point now);
  // False while the skill cools down, else starts its cooltime with LP 745
  [[nodiscard]] bool TakeSkillCooltime(
      const wz::SkillEntry& skill, int32_t level,
      std::chrono::steady_clock::time_point now);
  // Starts or replaces a cooltime with LP 745. 0 seconds ends it
  void SetSkillCooltime(int32_t skill_id, int32_t seconds,
                        std::chrono::steady_clock::time_point now);
  // Ends every running cooltime but except's with LP 745, returns how many
  void CutSkillCooltime(int32_t skill_id, std::chrono::milliseconds cut,
                        std::chrono::steady_clock::time_point now);
  size_t ResetSkillCooltimes(std::chrono::steady_clock::time_point now,
                             int32_t except);
  // Cuts every running cooltime but the excluded ones, one LP 745 each
  size_t ReduceSkillCooltimes(std::chrono::milliseconds cut,
                              std::span<const int32_t> excluded,
                              std::chrono::steady_clock::time_point now);
  [[nodiscard]] bool IsSkillCoolingDown(
      int32_t skill_id, std::chrono::steady_clock::time_point now) const;
  [[nodiscard]] std::chrono::steady_clock::duration SkillCooltimeLeft(
      int32_t skill_id, std::chrono::steady_clock::time_point now) const;
  // CSkillInfo::GetSkillLevel 0xCDA730 on this character, level 0 if unlearned
  [[nodiscard]] game::stat::LearnedSkill GetLearnedSkill(
      int32_t skill_id) const;
  // A migration carries the values a class registered for it
  [[nodiscard]] game::skill::SkillValues TakeMigratedSkillValues() const {
    return game::skill::CopyMigratedSkillValues(skill_values_);
  }
  // Before the first field entry, from the migration ticket
  void RestoreSkillValues(const game::skill::SkillValues& values);
  // Gives the job's master-level skills their Skill.wz masterLevel, LP 49
  void GrantJobMasterLevels(int16_t job);
  void RefreshOriginalLinkedSkill(uint16_t changed_quest = 0);
  void GrantNebuliteFusionSkill();
  [[nodiscard]] game::skill::RequestSkillLevel ResolveRequestSkillLevel(
      int32_t skill_id, int32_t sent,
      std::chrono::steady_clock::time_point now);
  // kSkillCostPaid after an accepted skill paid a forceCon from the gauge
  void RunSkillCostPaid(int32_t skill_id, int32_t force, int32_t combo,
                        bool attack);
  // The skill and held use gates of a CP 229, nullopt when none refuses
  [[nodiscard]] std::optional<std::string_view> CheckSkillUseGates(
      const wz::SkillEntry& skill, int32_t level,
      const game::skill::SkillUseRequest& request) const;
  // The held buffs' gates alone, which refuse skill attacks too
  [[nodiscard]] std::optional<std::string_view> CheckHeldSkillUseGates(
      const wz::SkillEntry& skill, int32_t level,
      const game::skill::SkillUseRequest& request) const;
  // The door data to the party when in one, else LP 107
  void PublishTownPortal() const;
  // The CharacterData mSkillCooltime record, which SetField sends, and back
  void LoadSkillCooltimes(std::chrono::steady_clock::time_point now);
  void StoreSkillCooltimes(std::chrono::steady_clock::time_point now);
  void StoreSkillCooltimesTo(
      std::vector<game::character::SkillCooltime>& stored,
      std::chrono::steady_clock::time_point now) const;
  // The plain resets of User::OnLeaveField
  void OnLeaveField();

  [[nodiscard]] int32_t& mutable_casting_skill_id() {
    return casting_skill_id_;
  }
  [[nodiscard]] std::optional<game::combat::KeydownHold>&
  mutable_keydown_hold() {
    return keydown_hold_;
  }
  [[nodiscard]] game::skill::SkillEventSubscriptions& mutable_skill_events() {
    return skill_events_;
  }
  [[nodiscard]] game::skill::SkillValues& mutable_skill_values() {
    return skill_values_;
  }

 private:
  User& user_;
  // Copies the party skill's stats to the members FindParty chose, in range
  void ApplyPartySkill(const wz::SkillEntry& skill, int32_t level,
                       uint8_t affected_member_bits);
  // An unchanged PoseType LP 45 whose recast bit fires the parked attack
  void SendQueuedSkillRecast();
  // A CP 229 tick of a held skill, always answered with LP 54
  void OnSkillUseTick(const wz::SkillEntry& skill,
                      const game::skill::SkillUseRequest& request,
                      std::chrono::steady_clock::time_point now);

  // A running skill cooltime. The record holds it while the user is away
  struct SkillCooltime {
    int32_t skill_id = 0;
    std::chrono::steady_clock::time_point ready;
  };
  std::optional<game::combat::KeydownHold> keydown_hold_;
  // The last CP 229 tick of the held IsSkillUseTickSkill
  std::chrono::steady_clock::time_point last_skill_tick_;
  std::optional<game::field::TownPortalRecord> town_portal_;
  std::vector<SkillCooltime> skill_cooltimes_;
  // The CP 229 skill being applied, whose entries take nBuffTimeR
  int32_t casting_skill_id_ = 0;
  game::skill::SkillValues skill_values_;
  // The kPassiveEffects bits already sent to the owner and the field
  uint8_t passive_effect_flags_ = 0;
  game::skill::SkillEventSubscriptions skill_events_;
  std::chrono::steady_clock::time_point last_skill_level_log_;
  int32_t last_skill_level_log_skill_ = 0;
  std::chrono::steady_clock::time_point last_field_transfer_skill_;
  bool link_skill_request_pending_ = false;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_COMBAT_USER_SKILLS_H_
