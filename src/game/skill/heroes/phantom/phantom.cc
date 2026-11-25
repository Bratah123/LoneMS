#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/constants/job/phantom_constants.h"
#include "game/donor/donor.h"
#include "game/field/field.h"
#include "game/field/pool/user_pool.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/skill/heroes/phantom/steal.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/basic_stat.h"
#include "net/client_socket.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using job::Job;
using job::JobEvent;
using job::JobScope;
namespace packets = net::packets::wvs_context;

// is_phantom_steal_skill 0x6A07D0, the memory of job levels 1-4 in order
constexpr auto kStealMemorySkills = std::to_array<SkillId>({
    SkillId::kPhantomImpeccableMemoryI,
    SkillId::kPhantom2ImpeccableMemoryIi,
    SkillId::kPhantom3ImpeccableMemoryIii,
    SkillId::kPhantom4ImpeccableMemoryIv,
});
// IsAbleSameTimeStealSlotSet 0x1531270: one of these across all memories
constexpr auto kSameTimeStealSkills = std::to_array<int32_t>({
    1101006,
    2001002,
    2301003,
    4201011,
    5111010,
});
// OnRequestTargetStealSkillList 0x15330B0 refuses get_job_category 9
constexpr int32_t kNotStealableJobCategory = 9;
// The SkillValues of Skill Swipe: the target of the last LP 53, and when
constexpr size_t kStealTicketTargetValue = 0;
constexpr size_t kStealTicketTimeValue = 1;
constexpr int32_t kSkillSwipe = SkillIdValue(SkillId::kPhantomJrSkillSwipe);

// The target test OnRequestTargetStealSkillList 0x15330B0 runs first
[[nodiscard]] bool IsStealableTargetJob(const int32_t job) {
  return job / 1000 == 0 && !job::IsBeginnerJob(job) &&
         job::GetJobCategory(job) != kNotStealableJobCategory &&
         !job::IsJettJob(job);
}

[[nodiscard]] int32_t MemorySkillOfJobLevel(const int32_t job_level) {
  if (job_level < 1 || job_level > constants::kMaxStealJobLevel) {
    return 0;
  }
  return SkillIdValue(kStealMemorySkills[static_cast<size_t>(job_level - 1)]);
}

[[nodiscard]] int32_t StealMemoryAt(const character::CharacterData& character,
                                    const int32_t job_level,
                                    const int32_t slot) {
  for (const character::StealMemory& row : character.records().steal_memories) {
    if (std::cmp_equal(row.job_level, job_level) &&
        std::cmp_equal(row.slot, slot)) {
      return row.skill_id;
    }
  }
  return 0;
}

[[nodiscard]] int32_t EquippedStolenSkill(
    const character::CharacterData& character, const int32_t memory_skill_id) {
  for (const character::StealSkill& pair : character.records().steal_skills) {
    if (pair.skill_id == memory_skill_id) {
      return pair.stolen_skill_id;
    }
  }
  return 0;
}

[[nodiscard]] const user::User* FindStealTarget(const user::User& user,
                                                const uint32_t target_id) {
  const field::Field* field = user.field();
  if (field == nullptr || target_id == user.character_id()) {
    return nullptr;
  }
  return field->user_pool().Find(target_id);
}

void ClearStealTicket(user::User& user) {
  user.skills().ClearSkillValues(kSkillSwipe);
}

[[nodiscard]] bool HoldsStealTicket(const user::User& user,
                                    const uint32_t target_id) {
  const int64_t target =
      user.skills().skill_values().Get(kSkillSwipe, kStealTicketTargetValue);
  const int64_t issued =
      user.skills().skill_values().Get(kSkillSwipe, kStealTicketTimeValue);
  return target != 0 && target == int64_t{target_id} &&
         util::NowSteadyMillis() - issued <=
             std::chrono::duration_cast<std::chrono::milliseconds>(
                 constants::kStealListTicketWindow)
                 .count();
}

void RefuseStealList(user::User& user, const uint32_t target_id,
                     const StealSkillListResult result,
                     const std::string_view why) {
  util::LogDebug("[Skill] {} steal list of {} refused: {}", user.character_id(),
                 target_id, why);
  user.socket().SendPacket(
      packets::ResultStealSkillListRefused(target_id, result));
}

void RefuseStealMemory(user::User& user, const int32_t skill_id,
                       const ChangeStealMemoryType type,
                       const std::string_view why) {
  util::LogDebug("[Skill] {} steal of {} refused: {}", user.character_id(),
                 skill_id, why);
  user.socket().SendPacket(packets::ChangeStealMemoryRefused(type));
}

void StealSkill(user::User& user, const int32_t skill_id,
                const uint32_t target_id) {
  if (!HoldsStealTicket(user, target_id)) {
    RefuseStealMemory(user, skill_id, ChangeStealMemoryType::kFailed,
                      "no steal list of that target in its window");
    return;
  }
  ClearStealTicket(user);
  const user::User* target = FindStealTarget(user, target_id);
  if (target == nullptr) {
    RefuseStealMemory(user, skill_id, ChangeStealMemoryType::kNoTarget,
                      "the target left the field");
    return;
  }
  const character::SkillRecord* record =
      target->character_data().GetSkillRecord(skill_id);
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  const int32_t target_job = JobOf(*target);
  const int32_t skill_tier = job::GetJobLevelDetail(skill_id / 10000);
  if (!IsStealableTargetJob(target_job) || record == nullptr ||
      record->level <= 0 || entry == nullptr ||
      !combat::IsStealableSkill(skill_id) || skill_tier <= 0 ||
      skill_tier > job::GetJobLevelDetail(target_job)) {
    RefuseStealMemory(user, skill_id, ChangeStealMemoryType::kFailed,
                      "the target holds no such stealable skill");
    return;
  }
  const int32_t job_level = GetStealSkillJobLevel(skill_id);
  if (job_level < 1 || job_level > constants::kMaxStealJobLevel ||
      !user.skills()
           .GetLearnedSkill(MemorySkillOfJobLevel(job_level))
           .learned()) {
    RefuseStealMemory(user, skill_id, ChangeStealMemoryType::kFailed,
                      "no Impeccable Memory of the skill's tier");
    return;
  }
  const character::CharacterData& character = user.character_data();
  int32_t slot = GetSkillPosStealMemory(character, job_level, skill_id);
  if (slot < 0) {
    slot = GetEmptyPosStealMemory(character, job_level);
  }
  if (slot < 0) {
    RefuseStealMemory(user, skill_id, ChangeStealMemoryType::kFailed,
                      "every slot of the tier is taken");
    return;
  }
  const packets::StealMemorySet set{
      .job_level = job_level,
      .slot = slot,
      .skill_id = skill_id,
      .level = std::min(record->level, entry->max_level()),
      .master_level = std::max(record->master_level, 0)};
  user.skills().SetStealMemory(static_cast<uint8_t>(job_level),
                               static_cast<uint8_t>(slot), skill_id, set.level,
                               set.master_level);
  util::LogInfo("[Skill] {} stole {} level {} from {} into tier {} slot {}",
                user.character_id(), skill_id, set.level, target_id, job_level,
                slot);
  user.socket().SendPacket(packets::ChangeStealMemorySet(set));
}

void SendPurchasedTeleportRecord(user::User& user) {
  if (!donor::OwnsPurchasedSkill(user, donor::PurchasedSkill::kTeleport)) {
    return;
  }
  const auto& data = user.character_data();
  const auto* record = data.GetSkillRecord(
      donor::PurchasedSkillId(donor::PurchasedSkill::kTeleport));
  if (record != nullptr) {
    user.socket().SendPacket(packets::ChangeSkillRecordResult(
        data, std::span(record, 1), false, false));
  }
}

void ThrowAwayStealSkill(user::User& user, const int32_t skill_id) {
  const character::CharacterData& character = user.character_data();
  const int32_t job_level = GetStealSkillJobLevel(skill_id);
  const int32_t slot = GetSkillPosStealMemory(character, job_level, skill_id);
  if (slot < 0) {
    RefuseStealMemory(user, skill_id, ChangeStealMemoryType::kFailed,
                      "the skill is in no steal memory");
    return;
  }
  std::ignore = user.skills().RemoveStealMemory(static_cast<uint8_t>(job_level),
                                                static_cast<uint8_t>(slot));
  util::LogInfo("[Skill] {} threw away stolen {} from tier {} slot {}",
                user.character_id(), skill_id, job_level, slot);
  user.socket().SendPacket(packets::ChangeStealMemoryRemove(job_level, slot));
  if (skill_id == donor::PurchasedSkillId(donor::PurchasedSkill::kTeleport)) {
    SendPurchasedTeleportRecord(user);
  }
  user.buffs().ResetTemporaryStat(skill_id);
}

[[nodiscard]] std::string_view CheckSetStealSkill(
    const user::User& user, const int32_t memory_skill_id,
    const int32_t stolen_skill_id) {
  if (!IsPhantomLineJob(JobOf(user))) {
    return "not a Phantom";
  }
  if (!IsPhantomStealSkill(memory_skill_id) ||
      !user.skills().GetLearnedSkill(memory_skill_id).learned()) {
    return "not a learned Impeccable Memory";
  }
  if (stolen_skill_id == 0) {
    return {};
  }
  const character::CharacterData& character = user.character_data();
  if (!combat::IsStealableSkill(stolen_skill_id) ||
      GetStealSkillJobLevel(memory_skill_id) <
          GetStealSkillJobLevel(stolen_skill_id) ||
      !IsSetStealMemory(character, memory_skill_id, stolen_skill_id)) {
    return "the skill is in no memory at or below this tier";
  }
  const int32_t equipped_on = GetStealSkillBySkill(character, stolen_skill_id);
  if (equipped_on != 0 && equipped_on != memory_skill_id) {
    return "the skill is already equipped on another memory";
  }
  if (!IsAbleSameTimeStealSlotSet(character, stolen_skill_id)) {
    return "a skill of its group is already equipped";
  }
  return {};
}

[[nodiscard]] bool IsNotPhantomLineJob(const int32_t job) {
  return !IsPhantomLineJob(job);
}

}  // namespace

bool IsPhantomLineJob(const int32_t job) {
  return job::IsJobBranch(job, Job::kPhantom);
}

bool IsPhantomStealSkill(const int32_t skill_id) {
  return std::ranges::contains(kStealMemorySkills,
                               static_cast<SkillId>(skill_id));
}

std::expected<bool, std::string_view> PreparePurchasedStealSkill(
    user::User& user, const int32_t skill_id, const bool apply) {
  const auto& data = user.character_data();
  if (!job::IsPhantomJob(data.character_stat().job) ||
      !combat::IsStealableSkill(skill_id)) {
    return false;
  }
  const int32_t tier = GetStealSkillJobLevel(skill_id);
  if (tier < 1 || tier > constants::kMaxStealJobLevel) {
    return std::unexpected("This skill has no usable Impeccable Memory tier.");
  }
  const int32_t selected = GetStealSkillBySkill(data, skill_id);
  const int32_t existing = GetSkillPosStealMemory(data, tier, skill_id);
  if (existing >= 0 && selected != 0 &&
      user.skills().GetLearnedSkill(selected).learned()) {
    return false;
  }
  const int32_t slot =
      existing >= 0 ? existing : GetEmptyPosStealMemory(data, tier);
  if (slot < 0) {
    return std::unexpected(
        "Free a slot in your first row of stolen skills, then speak to me "
        "again.");
  }
  int32_t memory_skill = 0;
  for (int32_t i = tier; i <= constants::kMaxStealJobLevel; ++i) {
    const int32_t memory = MemorySkillOfJobLevel(i);
    if (memory != 0 && user.skills().GetLearnedSkill(memory).learned() &&
        (EquippedStolenSkill(data, memory) == 0 || memory == selected)) {
      memory_skill = memory;
      break;
    }
  }
  if (memory_skill == 0 || (selected != 0 && memory_skill != selected)) {
    return std::unexpected(
        "Learn Impeccable Memory and free an active memory slot in Skill "
        "Management, then speak to me again.");
  }
  const auto* record = data.GetSkillRecord(skill_id);
  if (existing < 0 && record != nullptr && record->level > 1 &&
      record->date_expire > util::NowUnixMillis()) {
    return std::unexpected(
        "Your stronger temporary skill must expire before it can be stored in "
        "Impeccable Memory.");
  }
  if (!apply) {
    return true;
  }
  if (existing < 0) {
    if (record == nullptr || record->level <= 0) {
      return std::unexpected(
          "Learn the skill before preparing it in Impeccable Memory.");
    }
    const packets::StealMemorySet set{.job_level = tier,
                                      .slot = slot,
                                      .skill_id = skill_id,
                                      .level = record->level,
                                      .master_level = record->master_level};
    user.skills().SetStealMemory(static_cast<uint8_t>(tier),
                                 static_cast<uint8_t>(slot), skill_id,
                                 set.level, set.master_level);
    user.socket().SendPacket(packets::ChangeStealMemorySet(set));
  }
  user.skills().SetStealSkill(memory_skill, skill_id);
  user.socket().SendPacket(
      packets::ResultSetStealSkill(memory_skill, skill_id));
  return true;
}

int32_t GetStealMemorySlotCount(const int32_t job_level) {
  if (job_level < 1 || job_level > constants::kMaxStealJobLevel) {
    return 0;
  }
  return constants::kStealMemorySlotCounts[static_cast<size_t>(job_level - 1)];
}

int32_t GetStealSkillJobLevel(const int32_t skill_id) {
  const int32_t level = job::GetJobLevel(skill_id / 10000);
  return level == 0 ? -1 : level;
}

bool IsSetStealMemory(const character::CharacterData& character,
                      const int32_t memory_skill_id,
                      const int32_t stolen_skill_id) {
  const int32_t tier = GetStealSkillJobLevel(memory_skill_id);
  if (tier <= 0 || tier > constants::kMaxStealJobLevel) {
    return false;
  }
  for (int32_t job_level = 1; job_level <= tier; ++job_level) {
    if (GetSkillPosStealMemory(character, job_level, stolen_skill_id) >= 0) {
      return true;
    }
  }
  return false;
}

bool IsAbleSameTimeStealSlotSet(const character::CharacterData& character,
                                const int32_t stolen_skill_id) {
  if (!std::ranges::contains(kSameTimeStealSkills, stolen_skill_id)) {
    return true;
  }
  return std::ranges::none_of(character.records().steal_skills,
                              [](const character::StealSkill& pair) {
                                return std::ranges::contains(
                                    kSameTimeStealSkills, pair.stolen_skill_id);
                              });
}

int32_t GetEmptyPosStealMemory(const character::CharacterData& character,
                               const int32_t job_level) {
  const int32_t count = GetStealMemorySlotCount(job_level);
  for (int32_t slot = 0; slot < count; ++slot) {
    if (StealMemoryAt(character, job_level, slot) == 0) {
      return slot;
    }
  }
  return -1;
}

int32_t GetSkillPosStealMemory(const character::CharacterData& character,
                               const int32_t job_level,
                               const int32_t skill_id) {
  const int32_t count = GetStealMemorySlotCount(job_level);
  for (int32_t slot = 0; slot < count; ++slot) {
    if (skill_id != 0 &&
        StealMemoryAt(character, job_level, slot) == skill_id) {
      return slot;
    }
  }
  return -1;
}

void OnRequestStealSkillList(user::User& user, const uint32_t target_id) {
  ClearStealTicket(user);
  const user::User* target = FindStealTarget(user, target_id);
  if (target == nullptr) {
    RefuseStealList(user, target_id, StealSkillListResult::kNoTarget,
                    "no such user in the field");
    return;
  }
  const int32_t target_job = JobOf(*target);
  if (!IsPhantomLineJob(JobOf(user)) || !IsStealableTargetJob(target_job)) {
    RefuseStealList(user, target_id, StealSkillListResult::kNotStealable,
                    "not a Phantom or not an explorer target");
    return;
  }
  std::array<int32_t, constants::kMaxStealListSkills> skills{};
  size_t count = 0;
  for (const character::SkillRecord& record :
       target->character_data().skill_records()) {
    if (count >= skills.size()) {
      break;
    }
    if (record.level > 0 && combat::IsStealableSkill(record.skill_id)) {
      skills[count++] = record.skill_id;
    }
  }
  if (count == 0) {
    RefuseStealList(user, target_id, StealSkillListResult::kNoSkill,
                    "the target has no stealable skill");
    return;
  }
  std::ignore = user.skills().SetSkillValue(kSkillSwipe,
                                            kStealTicketTargetValue, target_id);
  std::ignore = user.skills().SetSkillValue(kSkillSwipe, kStealTicketTimeValue,
                                            util::NowSteadyMillis());
  user.socket().SendPacket(packets::ResultStealSkillList(
      target_id, target_job, std::span(skills).first(count)));
}

void OnRequestStealSkillMemory(user::User& user, const int32_t skill_id,
                               const uint32_t target_id, const bool remove) {
  if (!IsPhantomLineJob(JobOf(user)) || user.field() == nullptr) {
    RefuseStealMemory(user, skill_id, ChangeStealMemoryType::kFailed,
                      "not a Phantom in a field");
    return;
  }
  if (remove) {
    ThrowAwayStealSkill(user, skill_id);
    return;
  }
  StealSkill(user, skill_id, target_id);
}

void OnRequestSetStealSkillSlot(user::User& user, const int32_t memory_skill_id,
                                const int32_t stolen_skill_id) {
  const std::string_view refused =
      CheckSetStealSkill(user, memory_skill_id, stolen_skill_id);
  if (!refused.empty()) {
    util::LogDebug("[Skill] {} equip of {} on {} refused: {}",
                   user.character_id(), stolen_skill_id, memory_skill_id,
                   refused);
    user.socket().SendPacket(packets::ResultSetStealSkill(
        memory_skill_id,
        EquippedStolenSkill(user.character_data(), memory_skill_id)));
    return;
  }
  user.skills().SetStealSkill(memory_skill_id, stolen_skill_id);
  util::LogInfo("[Skill] {} equipped stolen {} on {}", user.character_id(),
                stolen_skill_id, memory_skill_id);
  user.socket().SendPacket(
      packets::ResultSetStealSkill(memory_skill_id, stolen_skill_id));
  if (stolen_skill_id == 0) {
    return;
  }
  const stat::LearnedSkill memory =
      user.skills().GetLearnedSkill(memory_skill_id);
  const int32_t cooltime = memory.data().cooltime();
  if (cooltime > 0) {
    user.skills().SetSkillCooltime(memory_skill_id, cooltime,
                                   std::chrono::steady_clock::now());
  }
}

// OnChangeStealMemoryResult 0x16DEA40 type 5 clears what the job lost
LONEMS_JOB_EVENT(JobScope::Predicate(&IsNotPhantomLineJob),
                 JobEvent::kJobChanged) {
  if (user.skills().ClearStealMemories() == 0) {
    return;
  }
  util::LogInfo("[Skill] {} left the Phantom line, steal memories cleared",
                user.character_id());
  user.socket().SendPacket(packets::ChangeStealMemoryClearAll());
  SendPurchasedTeleportRecord(user);
}

}  // namespace lonems::game::skill
