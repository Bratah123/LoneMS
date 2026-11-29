#include "user/combat/user_skills.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/level.h"
#include "game/combat/active_skill_consume.h"
#include "game/combat/combat.h"
#include "game/constants/item/nebulite_constants.h"
#include "game/constants/skill/combat_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/constants/skill/summoned_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/summoned_pool.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_use.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_zone_effects.h"
#include "game/quest/quest_demand.h"
#include "game/skill/explorer/magician/wizard_thunder_cold.h"
#include "game/skill/resistance/mechanic/mechanic.h"
#include "game/skill/resistance/xenon/xenon.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/skill/zero/zero.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/user/user_remote_packet.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/anti_macro/user_anti_macro.h"
#include "user/combat/user_combat.h"
#include "user/companion/user_pets.h"
#include "user/companion/user_summoned.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/quest/user_quests.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/scope_exit.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::user {

namespace {

namespace cs = game::character::cs;

using game::character::CharacterStat;

using game::skill::kRemovedSkillRecordLevel;

// CStage::OnSetField 0xCF6E09 reads Empress's Prayer's remain in minutes
constexpr int32_t kEmpressPrayerRemainSeconds = 60;

// The seconds one unit of a mSkillCooltime remain stands for
int32_t SkillCooltimeRemainUnit(const int32_t skill_id) {
  return skill_id == game::skill::SkillIdValue(
                         game::skill::SkillId::kNoblesseEmpressPrayer)
             ? kEmpressPrayerRemainSeconds
             : 1;
}

using net::packets::wvs_context::ExclRequestAnswer;

// CUser::TryDoingRush 0x142A2EB sends this as 51100006's level
constexpr uint8_t kRadiantDriverRushLevel = 1;

}  // namespace

// CUserLocal::DoActiveSkill_OpenFusionDlg 0x15337C0 needs a learned 80001152
void UserSkills::GrantNebuliteFusionSkill() {
  const int32_t skill_id =
      game::skill::SkillIdValue(game::skill::SkillId::kCommonNebuliteFusion);
  if (user_.character_data().GetSkillRecord(skill_id) != nullptr) {
    return;
  }
  user_.mutable_character_data().SetSkillRecord(
      {.skill_id = skill_id,
       .level = game::constants::kNebuliteFusionSkillLevel,
       .master_level = 0,
       .date_expire = 0});
  user_.MarkDirty();
}

void UserSkills::RefreshOriginalLinkedSkill(const uint16_t changed_quest) {
  const auto& stat = user_.character_data().character_stat();
  const int32_t original =
      game::skill::GetLinkedRaceEffectSkillForJob(stat.job, stat.sub_job);
  if (original <= 0 ||
      (changed_quest != 0 &&
       game::skill::GetLinkSkillTeachingQuest(original) != changed_quest)) {
    return;
  }
  if (user_.character_data().GetSkillRecord(original) == nullptr) {
    user_.mutable_character_data().SetSkillRecord(
        {.skill_id = original,
         .level = game::constants::kLinkedOriginalSkillLevel});
    user_.MarkDirty();
    if (user_.character_data_sent()) {
      user_.stat().RecalcStats();
    }
  }
  if (user_.character_data_sent()) {
    user_.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult(
            user_.character_data(),
            std::span(user_.character_data().GetSkillRecord(original), 1),
            false, false));
  }
}

// The client sets no master level on a job change, so the server gives them
void UserSkills::GrantJobMasterLevels(const int16_t job) {
  std::vector<game::character::SkillRecord> records;
  for (const wz::SkillEntry& skill : wz::SkillInfo::Get().skills()) {
    if (game::skill::GetSkillRoot(skill.skill_id()) != job ||
        skill.master_level() <= 0 || skill.invisible() || skill.hyper() != 0 ||
        !game::job::IsSkillNeedMasterLevel(skill.skill_id())) {
      continue;
    }
    const game::character::SkillRecord* current =
        user_.character_data().GetSkillRecord(skill.skill_id());
    if (current != nullptr && current->master_level >= skill.master_level()) {
      continue;
    }
    records.push_back(
        {.skill_id = skill.skill_id(),
         .level = current != nullptr ? current->level : 0,
         .master_level = skill.master_level(),
         .date_expire = current != nullptr ? current->date_expire : 0});
  }
  if (records.empty()) {
    return;
  }
  for (const game::character::SkillRecord& record : records) {
    user_.mutable_character_data().SetSkillRecord(record);
  }
  user_.MarkDirty();
  user_.stat().RecalcStats();
  user_.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      user_.character_data(), records, false, false));
}

// CWvsContext::SendSkillUpRequest 0x16DA630 waits for an exclusive answer
void UserSkills::OnSkillUpRequest(const int32_t skill_id, const int32_t count) {
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  const std::expected<game::skill::SkillUpPlan, game::skill::SkillUpError>
      plan =
          skill != nullptr
              ? game::skill::PlanSkillUp(user_.character_data(), *skill, count)
              : std::unexpected(game::skill::SkillUpError::kUnknownSkill);
  if (!plan) {
    util::LogWarn("[User] {} skill up {} x{} refused: {}", user_.character_id(),
                  skill_id, count, game::skill::SkillUpErrorName(plan.error()));
    user_.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult(
            user_.character_data(), {}, true, false));
    return;
  }
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  if (!plan->novice &&
      !game::character::IncSp(stat, plan->sp_book, -plan->sp_cost)) {
    user_.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult(
            user_.character_data(), {}, true, false));
    return;
  }
  user_.mutable_character_data().SetSkillRecord(plan->record);
  user_.MarkDirty();
  user_.stat().RecalcStats();
  if (!plan->novice) {
    user_.stat().SendStatChanged(cs::kSp);
  }
  user_.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      user_.character_data(), std::span(&plan->record, 1), true, false));
}

// CUIHyperSkill::OnSkillLevelUpButton 0xFF2FE0 refuses in a PvP field
void UserSkills::OnHyperSkillUpRequest(const int32_t skill_id) {
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  std::expected<game::skill::SkillUpPlan, game::skill::SkillUpError> plan =
      std::unexpected(game::skill::SkillUpError::kUnknownSkill);
  if (skill != nullptr) {
    plan = game::skill::PlanHyperSkillUp(user_.character_data(), *skill);
  }
  if (plan && user_.field() != nullptr &&
      user_.field()->field_template().field_type() ==
          game::stat::kFieldTypePvp) {
    plan = std::unexpected(game::skill::SkillUpError::kNotLearnable);
  }
  if (!plan) {
    util::LogWarn("[User] {} hyper skill up {} refused: {}",
                  user_.character_id(), skill_id,
                  game::skill::SkillUpErrorName(plan.error()));
    user_.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult(
            user_.character_data(), {}, true, false));
    return;
  }
  user_.mutable_character_data().SetSkillRecord(plan->record);
  user_.MarkDirty();
  user_.stat().RecalcStats();
  user_.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      user_.character_data(), std::span(&plan->record, 1), true, false));
}

namespace {

// CUIHyperSkill::OnButtonClicked 0xFF39D9 sends bAll 1, never another value
constexpr uint8_t kHyperSkillResetAll = 1;
// CUIHyperSkill::OnButtonClicked 0xFF39D9 sends nType 0, never another value
constexpr uint8_t kHyperSkillResetNoType = 0;

// CUIHyperSkill::OnButtonClicked 0xFF3820 refuses the reset under each n
constexpr auto kHyperSkillResetBlockingStats =
    std::to_array<game::stat::CharacterTemporaryStat>({
        game::stat::CharacterTemporaryStat::kFireAura,
        game::stat::CharacterTemporaryStat::kVengeanceOfAngel,
        game::stat::CharacterTemporaryStat::kZeroAuraStr,
        game::stat::CharacterTemporaryStat::kZeroAuraSpd,
        game::stat::CharacterTemporaryStat::kBlackheartedCurse,
    });
// 0xFF38AC refuses it while CUserLocal+0xBC00 holds one of these prepared
constexpr auto kHyperSkillResetBlockingKeydowns =
    std::to_array<game::skill::SkillId>({
        game::skill::SkillId::kWildHunter4WildArrowBlast1009,
        game::skill::SkillId::kCannonShooter4RollingRainbow,
        game::skill::SkillId::kWildHunter4WildArrowBlast1114,
        game::skill::SkillId::kWildHunter4WildArrowBlast1214,
    });
// 0xFF38D8 refuses it while the user has either summon out
constexpr auto kHyperSkillResetBlockingSummons =
    std::to_array<game::skill::SkillId>({
        game::skill::SkillId::kCannonShooter4MonkeyMilitia,
        game::skill::SkillId::kUnknownCannonShooter4Skill11,
    });

// Why CUIHyperSkill::OnButtonClicked 0xFF37EC would show notice 10774
std::optional<std::string_view> CheckHyperSkillResetBlocked(const User& user) {
  const game::stat::TemporaryStats& stats = user.buffs().temporary_stats();
  if (game::skill::IsIceAuraCaster(user) ||
      std::ranges::any_of(kHyperSkillResetBlockingStats,
                          [&](const game::stat::CharacterTemporaryStat stat) {
                            return stats.IsSet(stat);
                          })) {
    return "an aura or a buff the client blocks the reset under is on";
  }
  const std::optional<game::combat::KeydownHold>& hold =
      user.skills().keydown_hold();
  if (hold && !hold->released &&
      game::skill::IsSkillIn(kHyperSkillResetBlockingKeydowns,
                             hold->skill_id)) {
    return "a keydown skill the client blocks the reset during is held";
  }
  for (const game::skill::SkillId summon : kHyperSkillResetBlockingSummons) {
    if (user.summoned().FindSummoned(game::skill::SkillIdValue(summon)) !=
        nullptr) {
      return "a Monkey Militia is out";
    }
  }
  if (std::ranges::any_of(
          user.field()->affected_area_pool().areas(),
          [&](const game::field::AffectedArea& area) {
            return area.type == game::field::AffectedAreaType::kUserSkill &&
                   area.owner_id == user.character_id() &&
                   game::skill::IsAreaDotSkill(area.skill_id);
          })) {
    return "an attacking area of the user is out";
  }
  return std::nullopt;
}

}  // namespace

// LP 249 unlocks only a user CUserPool::GetUser finds, so LP 49 without one
void UserSkills::OnHyperSkillResetRequest(const uint8_t all,
                                          const uint8_t type) {
  if (user_.field() == nullptr) {
    util::LogWarn("[User] {} hyper skill reset refused: not in a field",
                  user_.character_id());
    user_.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult(
            user_.character_data(), {}, true, false));
    return;
  }
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} hyper skill reset (all {}, type {}) refused: {}",
                  user_.character_id(), all, type, reason);
    user_.socket().SendPacket(net::packets::wvs_context::HyperSkillResetResult(
        user_.character_id(), false));
  };
  if (all != kHyperSkillResetAll || type != kHyperSkillResetNoType) {
    refuse("a selection the client never sends");
    return;
  }
  if (const std::optional<std::string_view> blocked =
          CheckHyperSkillResetBlocked(user_)) {
    refuse(*blocked);
    return;
  }
  const std::expected<game::skill::HyperSkillResetPlan, std::string_view> plan =
      game::skill::PlanHyperSkillReset(user_.character_data());
  if (!plan) {
    refuse(plan.error());
    return;
  }
  if (!user_.inventory().IncMoney(-int64_t{plan->cost}, false)) {
    refuse("the cost cannot be taken");
    return;
  }
  for (const game::character::SkillRecord& record : plan->records) {
    user_.mutable_character_data().SetSkillRecord(record);
  }
  user_.MarkDirty();
  user_.stat().RecalcStats();
  user_.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      user_.character_data(), plan->records, false, false));
  user_.quests().SetQuestRecord(
      game::constants::kHyperSkillResetCountQuestRecord,
      std::to_string(plan->reset_count));
  util::LogInfo("[User] {} reset {} hyper skills for {} mesos, reset count {}",
                user_.character_id(), plan->records.size(), plan->cost,
                plan->reset_count);
  user_.socket().SendPacket(net::packets::wvs_context::HyperSkillResetResult(
      user_.character_id(), true));
}

bool UserSkills::TeachSkill(const int32_t skill_id, const int32_t level,
                            const std::optional<int32_t> master_level) {
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  if (skill == nullptr || level < 0 || level > skill->max_level() ||
      (master_level &&
       (*master_level < 0 || *master_level > skill->max_level()))) {
    return false;
  }
  const game::character::SkillRecord* current =
      user_.character_data().GetSkillRecord(skill_id);
  const game::character::SkillRecord record{
      .skill_id = skill_id,
      .level = level,
      .master_level =
          master_level.value_or(current != nullptr ? current->master_level : 0),
      .date_expire = current != nullptr ? current->date_expire : 0};
  user_.mutable_character_data().SetSkillRecord(record);
  user_.MarkDirty();
  user_.stat().RecalcStats();
  user_.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      user_.character_data(), std::span(&record, 1), false, false));
  return true;
}

bool UserSkills::TeachSkillUntil(const int32_t skill_id, const int32_t level,
                                 const int64_t date_expire) {
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  if (skill == nullptr || level < 1 || level > skill->max_level() ||
      date_expire <= 0) {
    return false;
  }
  const game::character::SkillRecord* current =
      user_.character_data().GetSkillRecord(skill_id);
  const bool held = current != nullptr && current->level > 0;
  const bool keeps_expiry =
      held && (current->date_expire == 0 || current->date_expire > date_expire);
  const game::character::SkillRecord record{
      .skill_id = skill_id,
      .level = held ? std::max(level, current->level) : level,
      .master_level = current != nullptr ? current->master_level : 0,
      .date_expire = keeps_expiry ? current->date_expire : date_expire};
  user_.mutable_character_data().SetSkillRecord(record);
  user_.MarkDirty();
  user_.stat().RecalcStats();
  user_.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      user_.character_data(), std::span(&record, 1), false, false));
  return true;
}

bool UserSkills::RemoveSkill(const int32_t skill_id) {
  if (user_.character_data().GetSkillRecord(skill_id) == nullptr) {
    return false;
  }
  user_.mutable_character_data().RemoveSkillRecord(skill_id);
  user_.MarkDirty();
  user_.stat().RecalcStats();
  const game::character::SkillRecord removed{.skill_id = skill_id,
                                             .level = kRemovedSkillRecordLevel,
                                             .master_level = 0,
                                             .date_expire = 0};
  user_.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      user_.character_data(), std::span(&removed, 1), false, false));
  return true;
}

void UserSkills::SetStealMemory(const uint8_t job_level, const uint8_t slot,
                                const int32_t skill_id, const int32_t level,
                                const int32_t master_level) {
  std::ignore = RemoveStealMemory(job_level, slot);
  user_.mutable_character_data().mutable_records().steal_memories.push_back(
      {.job_level = job_level, .slot = slot, .skill_id = skill_id});
  user_.mutable_character_data().SetSkillRecord(
      {.skill_id = skill_id,
       .level = level,
       .master_level = std::max(master_level, 0),
       .date_expire = 0});
  user_.MarkDirty();
  user_.stat().RecalcStats();
}

bool UserSkills::RemoveStealMemory(const uint8_t job_level,
                                   const uint8_t slot) {
  game::character::CharacterRecords& records =
      user_.mutable_character_data().mutable_records();
  const auto row = std::ranges::find_if(
      records.steal_memories, [&](const game::character::StealMemory& memory) {
        return memory.job_level == job_level && memory.slot == slot;
      });
  if (row == records.steal_memories.end()) {
    return false;
  }
  const int32_t skill_id = row->skill_id;
  records.steal_memories.erase(row);
  std::erase_if(records.steal_skills,
                [&](const game::character::StealSkill& pair) {
                  return pair.stolen_skill_id == skill_id;
                });
  user_.mutable_character_data().RemoveSkillRecord(skill_id);
  user_.MarkDirty();
  user_.stat().RecalcStats();
  return true;
}

size_t UserSkills::ClearStealMemories() {
  game::character::CharacterRecords& records =
      user_.mutable_character_data().mutable_records();
  const size_t count = records.steal_memories.size();
  if (count == 0 && records.steal_skills.empty()) {
    return 0;
  }
  for (const game::character::StealMemory& row : records.steal_memories) {
    user_.mutable_character_data().RemoveSkillRecord(row.skill_id);
  }
  records.steal_memories.clear();
  records.steal_skills.clear();
  user_.MarkDirty();
  user_.stat().RecalcStats();
  return count;
}

void UserSkills::SetStealSkill(const int32_t memory_skill_id,
                               const int32_t stolen_skill_id) {
  std::vector<game::character::StealSkill>& pairs =
      user_.mutable_character_data().mutable_records().steal_skills;
  std::erase_if(pairs, [&](const game::character::StealSkill& pair) {
    return pair.skill_id == memory_skill_id;
  });
  if (stolen_skill_id != 0) {
    pairs.push_back(
        {.skill_id = memory_skill_id, .stolen_skill_id = stolen_skill_id});
  }
  user_.MarkDirty();
  user_.stat().RecalcStats();
}

size_t UserSkills::MaxSkills() {
  const int32_t job = user_.character_data().character_stat().job;
  std::vector<game::character::SkillRecord> maxed;
  for (const wz::SkillEntry& skill : wz::SkillInfo::Get().skills()) {
    const int32_t skill_id = skill.skill_id();
    const game::character::SkillRecord* owned =
        user_.character_data().GetSkillRecord(skill_id);
    if (owned == nullptr && !game::skill::IsJobBookSkill(job, skill)) {
      continue;
    }
    game::character::SkillRecord record =
        owned != nullptr ? *owned
                         : game::character::SkillRecord{.skill_id = skill_id};
    record.level = skill.max_level();
    if (game::job::IsSkillNeedMasterLevel(skill_id)) {
      record.master_level = skill.max_level();
    }
    maxed.push_back(record);
  }
  if (maxed.empty()) {
    return 0;
  }
  for (const game::character::SkillRecord& record : maxed) {
    user_.mutable_character_data().SetSkillRecord(record);
  }
  user_.MarkDirty();
  user_.stat().RecalcStats();
  user_.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      user_.character_data(), maxed, false, false));
  return maxed.size();
}

game::skill::RequestSkillLevel UserSkills::ResolveRequestSkillLevel(
    const int32_t skill_id, const int32_t sent,
    const std::chrono::steady_clock::time_point now) {
  game::skill::RequestSkillLevel resolved =
      game::skill::ResolveRequestSkillLevel(user_.character_data(), skill_id,
                                            sent, util::NowUnixMillis());
  if (!resolved.mismatch ||
      (skill_id == last_skill_level_log_skill_ &&
       now - last_skill_level_log_ <
           game::constants::kSkillLevelMismatchLogInterval)) {
    return resolved;
  }
  last_skill_level_log_skill_ = skill_id;
  last_skill_level_log_ = now;
  const game::character::SkillLevelBonus& bonus =
      user_.character_data().skill_level_bonus();
  const std::string_view source =
      game::skill::SkillLevelSourceName(resolved.server.source);
  if (resolved.sent > resolved.server.level &&
      resolved.server.source != game::skill::SkillLevelSource::kUnported) {
    util::LogWarn(
        "[SkillLevel] {} skill {} sent {} server {} ({}, bonus {}, combat "
        "orders {}), bounds use {}",
        user_.character_id(), skill_id, resolved.sent, resolved.server.level,
        source, bonus.skill_level_bonus, bonus.combat_orders, resolved.level);
  } else {
    util::LogInfo(
        "[SkillLevel] {} skill {} sent {} server {} ({}, bonus {}, combat "
        "orders {}), bounds use {}",
        user_.character_id(), skill_id, resolved.sent, resolved.server.level,
        source, bonus.skill_level_bonus, bonus.combat_orders, resolved.level);
  }
  return resolved;
}

namespace {

// CUserLocal::SendSkillUseRequest 0x153FCF0: no event vehicle on this bit
constexpr int32_t kFieldOptVehicleSkillLimit = 0x200;

// Why a CP 229 summon cannot be placed, before any cost is taken
std::optional<std::string_view> CheckSummonedSkillUse(
    const User& user, const game::field::Field& field,
    const game::skill::SkillUseRequest& request) {
  if (!game::summoned::IsSupportedSummonedSkill(request.skill_id)) {
    return "a summon whose packets are not built";
  }
  if (!request.summon) {
    return "no summon spot";
  }
  const game::summoned::SummonedPosition& spot = request.summon->position;
  if (std::abs(spot.x - user.position().x) >
          game::constants::kSummonedCreateRangeX ||
      std::abs(spot.y - user.position().y) >
          game::constants::kSummonedCreateRangeY) {
    return "summon spot out of range";
  }
  const game::field::SummonedPool& pool = field.summoned_pool();
  const size_t others =
      pool.CountOwned(user.character_id(), game::field::kAllSummonedSkills) -
      pool.CountOwned(user.character_id(), request.skill_id);
  if (others >= game::constants::kMaxSummonedPerUser) {
    return "too many summons out";
  }
  return std::nullopt;
}

// DoActiveSkill_FieldTransfer 0x1536ECA: CanSendExclRequest(500)
constexpr auto kFieldTransferSkillInterval = std::chrono::milliseconds(500);

// The spirits whose v CheckConsumeForActiveSkill 0x14C1210 scales MP by
constexpr auto kFlameSpiritSummons = std::to_array<game::skill::SkillId>({
    game::skill::SkillId::kFlameWizard4FiresOfCreation13,
    game::skill::SkillId::kFlameWizard4FiresOfCreation14,
});

using game::mob::IsInMobDarkTornado;

using game::mob::IsMobSkillMorphed;

// The itemCon copies a cost takes, nullopt for a cost with none
std::expected<std::optional<game::inventory::InventoryChange>,
              game::inventory::InventoryError>
PlanSkillItemCost(const User& user,
                  const game::combat::ActiveSkillConsume& consume) {
  if (consume.item_count <= 0) {
    return std::nullopt;
  }
  game::inventory::PlanBuilder builder(user.character_data());
  builder.Remove(consume.item_id, consume.item_count);
  std::expected<game::inventory::InventoryChange,
                game::inventory::InventoryError>
      change = builder.Finish(user.inventory().available_item_sns());
  if (!change) {
    return std::unexpected(change.error());
  }
  return std::optional(*change);
}

}  // namespace

game::combat::ActiveSkillConsume UserSkills::CheckActiveSkillConsume(
    const int32_t skill_id, const int32_t level,
    const std::chrono::steady_clock::time_point now, const bool zero_keydown_mp,
    const bool keydown_power_paid) const {
  game::combat::ConsumeContext context;
  if (user_.donor().Has(game::donor::Perk::kMpCost)) {
    context.farm_psd_x = 7;
  }
  context.zero_keydown_mp = zero_keydown_mp;
  context.keydown_power_paid = keydown_power_paid;
  context.zero_tag_possible = game::skill::IsZeroTagFreeSkill(user_, skill_id);
  context.now = now;
  context.aran_combo = game::skill::GetAranCombo(skill_values());
  context.mechanic_mode = game::skill::GetMechanicMode(user_);
  context.rocket_booster_ready =
      game::skill::IsRocketBoosterReady(user_, skill_id);
  for (const game::skill::SkillId spirit : kFlameSpiritSummons) {
    if (user_.summoned().FindSummoned(game::skill::SkillIdValue(spirit)) !=
        nullptr) {
      context.flame_spirit_summon_skill_id = game::skill::SkillIdValue(spirit);
      break;
    }
  }
  return game::combat::CheckConsumeForActiveSkill(
      user_.character_data(), user_.stat().basic_stat(),
      user_.stat().secondary_stat(), user_.buffs().temporary_stats(),
      user_.stat().passive_skill_data(), skill_id, level, context);
}

void UserSkills::PaySurplusSupply(const int32_t power) {
  if (power > 0) {
    game::skill::ChargeSurplusSupply(user_, -power);
  }
}

// CUserLocal::SendSkillUseRequest 0x153FCF0 waits for an exclusive answer
std::optional<game::field::TransferTarget> UserSkills::OnSkillUseRequest(
    const game::skill::SkillUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} skill {} level {} refused: {}",
                  user_.character_id(), request.skill_id, request.level,
                  reason);
    user_.socket().SendPacket(net::packets::wvs_context::StatChanged(
        user_.character_data(), 0, ExclRequestAnswer()));
    return std::nullopt;
  };
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(request.skill_id);
  if (skill == nullptr) {
    return refuse("unknown skill");
  }
  if (game::skill::IsSkillUseTickSkill(request.skill_id)) {
    OnSkillUseTick(*skill, request, now);
    return std::nullopt;
  }
  if (game::skill::IsKeydownSkill(request.skill_id)) {
    return refuse("a keydown skill, which the attack path takes");
  }
  if (user_.field() == nullptr || stat.hp <= 0) {
    return refuse("not alive in a field");
  }
  for (const game::stat::CharacterTemporaryStat disease :
       {game::stat::CharacterTemporaryStat::kSeal,
        game::stat::CharacterTemporaryStat::kStun,
        game::stat::CharacterTemporaryStat::kVampDeath}) {
    const bool exempt = game::skill::IsSealExemptSkill(request.skill_id) ||
                        (disease == game::stat::CharacterTemporaryStat::kSeal &&
                         game::skill::IsSealOnlyExemptSkill(request.skill_id));
    if (!exempt && game::mob::IsMobDiseaseActive(
                       user_.buffs().mutable_temporary_stats(), disease, now)) {
      util::LogDebug("[User] {} skill {} refused: disease CTS {}",
                     user_.character_id(), request.skill_id,
                     static_cast<int32_t>(std::to_underlying(disease)));
      user_.socket().SendPacket(net::packets::wvs_context::StatChanged(
          user_.character_data(), 0, ExclRequestAnswer()));
      return std::nullopt;
    }
  }
  if (IsMobSkillMorphed(user_.buffs().mutable_temporary_stats(), now) ||
      IsInMobDarkTornado(user_.buffs().mutable_temporary_stats(), now)) {
    util::LogDebug(
        "[User] {} skill {} refused: morphed or held by a mob DarkTornado",
        user_.character_id(), request.skill_id);
    user_.socket().SendPacket(net::packets::wvs_context::StatChanged(
        user_.character_data(), 0, ExclRequestAnswer()));
    return std::nullopt;
  }
  const game::skill::RequestSkillLevel resolved =
      ResolveRequestSkillLevel(request.skill_id, request.level, now);
  if (resolved.refused()) {
    return refuse(resolved.server.level == 0 ? "not learned"
                                             : "no usable level");
  }
  const int32_t level = resolved.level;
  // DoActiveSkill_StatChange 0x15473BB never sends a disabled set skill
  if (game::stat::IsDisabledSetItemSkill(
          user_.stat().mutable_equipped_set_items(), *skill)) {
    return refuse("its set is not worn with enough parts");
  }
  if (!game::skill::IsEquippedCorrectWeaponForSkill(user_.character_data(),
                                                    *skill)) {
    return refuse("the worn weapon does not fit the skill");
  }
  if (const std::optional<std::string_view> gated =
          CheckSkillUseGates(*skill, level, request)) {
    return refuse(*gated);
  }
  if ((user_.field()->field_template().field_limit() &
       kFieldOptVehicleSkillLimit) != 0 &&
      game::field::IsEventVehicleSkill(request.skill_id)) {
    return refuse("the field forbids event riding");
  }
  const bool summon_skill =
      game::summoned::IsCastSummonedSkill(request.skill_id);
  if (summon_skill) {
    if (const std::optional<std::string_view> reason =
            CheckSummonedSkillUse(user_, *user_.field(), request)) {
      return refuse(*reason);
    }
  }
  const wz::SkillLevelData data = skill->GetLevelData(level);
  std::optional<game::field::TransferTarget> transfer;
  if (game::skill::IsFieldTransferSkill(request.skill_id)) {
    if (now - last_field_transfer_skill_ < kFieldTransferSkillInterval) {
      return refuse("a field transfer within 500 ms of the last one");
    }
    const std::expected<int32_t, game::skill::FieldTransferError> destination =
        game::skill::PlanFieldTransfer(
            user_.field()->field_template().field_limit(), data);
    if (!destination) {
      return refuse(game::skill::FieldTransferErrorName(destination.error()));
    }
    transfer.emplace();
    transfer->field_id = *destination;
  }
  const game::skill::SkillHandlerFunction handler =
      game::skill::FindSkillHandler(request.skill_id);
  const auto skill_id = static_cast<game::skill::SkillId>(request.skill_id);
  const bool movement_only =
      game::skill::IsFlashJumpSkill(request.skill_id) ||
      skill_id == game::skill::SkillId::kUnknownKannaSkill1007 ||
      skill_id == game::skill::SkillId::kCommon2SoulBomb;
  const std::optional<game::skill::BuffPlan> buff =
      handler == nullptr && !summon_skill && !transfer && !movement_only
          ? game::skill::PlanGenericBuff(*skill, level, now)
          : std::nullopt;
  // DoActiveSkill_RepeatSkill 0x1547CB0: a super nova or 42111007, free hits
  const bool repeat_cast = game::combat::IsRepeatCastSkill(request.skill_id);
  if (handler == nullptr && !buff && !summon_skill && !repeat_cast &&
      !transfer && !movement_only) {
    return refuse("no generic effect and no skill handler");
  }
  if (IsSkillCoolingDown(request.skill_id, now)) {
    return refuse("cooltime");
  }
  constexpr game::combat::ActiveSkillConsume kNoConsume{
      .result = game::combat::ConsumeResult::kOk};
  const game::combat::ActiveSkillConsume consume =
      game::skill::IsSkillUseWithoutConsume(request.skill_id)
          ? kNoConsume
          : CheckActiveSkillConsume(request.skill_id, level, now, true);
  if (!consume.ok()) {
    return refuse(
        std::format("cost check code {}: {}",
                    static_cast<int32_t>(std::to_underlying(consume.result)),
                    game::combat::ConsumeResultName(consume.result)));
  }
  const auto item_cost = PlanSkillItemCost(user_, consume);
  if (!item_cost) {
    return refuse("its itemCon cannot be taken");
  }
  if (!TakeSkillCooltime(*skill, level, now)) {
    return refuse("cooltime");
  }
  if (transfer) {
    last_field_transfer_skill_ = now;
  }
  uint64_t flags = 0;
  if (consume.mp > 0) {
    stat.mp -= consume.mp;
    flags |= cs::kMp;
  }
  if (consume.hp > 0) {
    stat.hp -= consume.hp;
    flags |= cs::kHp;
  }
  if (flags != 0) {
    user_.MarkDirty();
  }
  user_.item_upgrade().SpendSoulMp(consume.soul_mp);
  RunSkillCostPaid(request.skill_id, consume.force, consume.combo, false);
  if (item_cost->has_value()) {
    user_.inventory().ApplyInventoryChange(**item_cost, false);
  }
  if (summon_skill) {
    user_.summoned().CreateCastSummoned(*skill, level, request);
  }
  if (repeat_cast) {
    user_.combat().mutable_repeat_skill() =
        game::combat::MakeRepeatSkill(request.skill_id, data, now, true);
  }
  {
    const util::ScopedValue<int32_t> casting(casting_skill_id_,
                                             request.skill_id);
    if (buff) {
      user_.buffs().SetTemporaryStat(buff->entries());
    } else if (handler != nullptr) {
      handler(user_, *skill, level, request);
    }
  }
  user_.socket().SendPacket(net::packets::wvs_context::StatChanged(
      user_.character_data(), flags, ExclRequestAnswer()));
  PaySurplusSupply(consume.power);
  if (request.pose_auto_cast && game::skill::IsSetPoseSkill(request.skill_id) &&
      user_.buffs().mutable_temporary_stats().IsSet(
          game::stat::CharacterTemporaryStat::kPoseType)) {
    SendQueuedSkillRecast();
  }
  user_.stat().RunStatChangedEvents(flags);
  if (request.affected_member_bits &&
      game::skill::IsPartyStatChangeSkill(request.skill_id) &&
      !game::skill::IsPartyReviveSkill(request.skill_id)) {
    ApplyPartySkill(*skill, level, *request.affected_member_bits);
  }
  // CUser::OnEffect 0x14659E0 draws a glide over a grounded remote copy
  const bool grounded_wings = game::combat::IsWingsSkill(request.skill_id) &&
                              user_.position().foothold != 0;
  // DoActiveSkill_StatChange_ByPet 0x153B7A0 shows no cast on the user
  if (request.cast_by_pet && user_.pets().HasAutoBuffSkill(request.skill_id)) {
    user_.pets().ShowPetBuffEffect(now);
    return transfer;
  }
  // A summon, a transfer and a repeat show through their own packets
  if (user_.field() != nullptr && !summon_skill && !transfer && !repeat_cast &&
      !grounded_wings &&
      game::combat::GetSkillEffectLayout(request.skill_id) ==
          game::combat::SkillEffectLayout::kSkillUse &&
      user_.combat().TakeRemoteRelay(now, false)) {
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillUse(
            user_.character_id(), request.skill_id,
            user_.character_data().character_stat().level, level, {}),
        &user_);
  }
  return transfer;
}

void UserSkills::OnMovePathRelayed(const game::field::MovePath& path) {
  if (skill_events_.Get(game::skill::SkillEvent::kMoved).empty()) {
    return;
  }
  game::skill::SkillEventData data;
  data.moved.path = &path;
  game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kMoved, data);
}

// Only the field gets LP 550, and 65121052's CP 143 opens its repeat
void UserSkills::OnSkillEffectRequest(
    const game::combat::SkillEffectRequest& request,
    const std::chrono::steady_clock::time_point now) {
  using game::combat::SkillEffectLayout;
  if (user_.field() == nullptr || user_.dead()) {
    return;
  }
  const int32_t skill_id = request.skill_id;
  if (request.layout == SkillEffectLayout::kUnsupported) {
    util::LogWarn(
        "[User] {} skill effect {} dropped: its remote effect reads a field "
        "CP 143 does not carry",
        user_.character_id(), skill_id);
    return;
  }
  const bool rush = request.layout == SkillEffectLayout::kRadiantDriverRush;
  const int32_t source = game::combat::GetSkillEffectSource(skill_id);
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(source);
  const game::skill::RequestSkillLevel resolved = ResolveRequestSkillLevel(
      source, rush ? game::skill::kNoSentSkillLevel : request.skill_level, now);
  if (skill == nullptr || resolved.refused()) {
    util::LogWarn("[User] {} skill effect {} level {} dropped: {} not learned",
                  user_.character_id(), skill_id, request.skill_level, source);
    return;
  }
  if (rush ? request.skill_level != kRadiantDriverRushLevel
           : resolved.mismatch) {
    util::LogWarn(
        "[User] {} skill effect {} dropped: level {}, the server has {}",
        user_.character_id(), skill_id, request.skill_level,
        resolved.server.level);
    return;
  }
  if (request.layout == SkillEffectLayout::kSuperNova) {
    std::optional<game::combat::RepeatSkill>& repeat =
        user_.combat().mutable_repeat_skill();
    const bool open = repeat && repeat->skill_id == skill_id && !repeat->stat &&
                      now <= repeat->end;
    if (open && repeat->effect_relayed) {
      util::LogDebug("[User] {} super nova effect {} dropped: already shown",
                     user_.character_id(), skill_id);
      return;
    }
    if (!open) {
      const wz::SkillLevelData data = skill->GetLevelData(resolved.level);
      const game::combat::ActiveSkillConsume consume =
          CheckActiveSkillConsume(source, resolved.level, now, true);
      if (!consume.ok()) {
        util::LogWarn(
            "[User] {} super nova effect {} dropped: cost check code {}: {}",
            user_.character_id(), skill_id,
            static_cast<int32_t>(std::to_underlying(consume.result)),
            game::combat::ConsumeResultName(consume.result));
        return;
      }
      if (!TakeSkillCooltime(*skill, resolved.level, now)) {
        util::LogWarn("[User] {} super nova effect {} dropped: cooltime",
                      user_.character_id(), skill_id);
        return;
      }
      if (consume.mp > 0) {
        user_.stat().IncMp(-consume.mp);
      }
      if (consume.hp > 0) {
        user_.stat().IncHp(-consume.hp);
      }
      PaySurplusSupply(consume.power);
      RunSkillCostPaid(source, consume.force, consume.combo, false);
      repeat = game::combat::MakeRepeatSkill(skill_id, data, now, true);
    }
    repeat->effect_relayed = true;
  }
  if (!user_.combat().TakeRemoteRelay(now, false)) {
    return;
  }
  if (request.layout == SkillEffectLayout::kDarkShock) {
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillSpecial(
            user_.character_id(), skill_id, resolved.level,
            request.point_list()),
        &user_);
    return;
  }
  user_.field()->user_pool().BroadcastCoalesced(
      net::packets::user::UserEffectRemoteSkillUse(
          user_.character_id(), skill_id,
          user_.character_data().character_stat().level,
          rush ? std::nullopt : std::optional<int32_t>(resolved.level),
          request.point_list()),
      &user_);
}

void UserSkills::OnRepeatSkillStateRequest(
    const game::combat::RepeatSkillStateRequest& request,
    const std::chrono::steady_clock::time_point now) {
  // TryDoingRepeatSkill sends state 2 by its own clock, after the server's end
  constexpr auto kRepeatEndStateGrace = std::chrono::seconds(3);
  if (user_.field() == nullptr || user_.dead()) {
    return;
  }
  std::optional<game::combat::RepeatSkill>& repeat =
      user_.combat().mutable_repeat_skill();
  const bool end_state =
      request.state == std::to_underlying(game::combat::RepeatSkillState::kEnd);
  const bool open = repeat && repeat->skill_id == request.skill_id &&
                    !repeat->stat &&
                    now <= repeat->end + (end_state ? kRepeatEndStateGrace
                                                    : std::chrono::seconds(0));
  const game::skill::RequestSkillLevel resolved =
      ResolveRequestSkillLevel(request.skill_id, request.level, now);
  if (!open || !game::combat::IsRepeatCastSkill(request.skill_id) ||
      resolved.refused() || resolved.mismatch) {
    util::LogWarn(
        "[User] {} repeat state {} of {} level {} dropped: no open repeat at "
        "that level",
        user_.character_id(), request.state, request.skill_id, request.level);
    return;
  }
  game::skill::SkillEventData event;
  event.repeat_skill_state = {.skill_id = request.skill_id,
                              .level = request.level,
                              .state = request.state};
  game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kRepeatSkillState,
                              event);
  if (!event.repeat_skill_state.accepted) {
    util::LogWarn("[User] {} repeat state {} of {} refused",
                  user_.character_id(), request.state, request.skill_id);
    return;
  }
  if (end_state) {
    repeat.reset();
  }
  user_.field()->user_pool().Broadcast(
      net::packets::user::RepeatSkillControl(
          user_.character_id(), request.skill_id, request.level, request.state),
      &user_);
}

// The client learns a cooltime only from LP 745 and checks it before it sends
bool UserSkills::TakeSkillCooltime(
    const wz::SkillEntry& skill, const int32_t level,
    const std::chrono::steady_clock::time_point now) {
  if (IsSkillCoolingDown(skill.skill_id(), now)) {
    return false;
  }
  const game::skill::SkillCooltimeFunction rule =
      game::skill::FindSkillCooltime(skill.skill_id());
  int32_t seconds = rule != nullptr ? rule(user_, skill, level)
                                    : skill.GetLevelData(level).cooltime();
  // No client code reads a psdSkill coolTimeR, so its text is the rule
  if (const game::stat::AdditionPsd* addition =
          user_.stat().mutable_passive_skill_data().FindAdditionPsd(
              skill.skill_id());
      seconds > 0 && addition != nullptr && addition->cool_time_r > 0) {
    seconds = static_cast<int32_t>(
        int64_t{seconds} *
        std::max(util::kPercent32 - addition->cool_time_r, 0) /
        util::kPercent32);
  }
  // Inner ability 70000045: the cooltime is skipped at nocoolProp percent
  const int32_t no_cool =
      user_.stat().mutable_passive_skill_data().no_cool_prop +
      (user_.donor().Has(game::donor::Perk::kNoCool) ? 6 : 0);
  if (util::Rng* rng =
          user_.field() != nullptr ? user_.field()->rng() : nullptr;
      seconds > 0 && no_cool > 0 && rng != nullptr &&
      rng->NextInt(0, util::kPercent32 - 1) < no_cool) {
    return true;
  }
  if (seconds > 0) {
    SetSkillCooltime(skill.skill_id(), seconds, now);
  }
  return true;
}

void UserSkills::SetSkillCooltime(
    const int32_t skill_id, const int32_t seconds,
    const std::chrono::steady_clock::time_point now) {
  std::erase_if(skill_cooltimes_, [&](const SkillCooltime& cooltime) {
    return cooltime.skill_id == skill_id || cooltime.ready <= now;
  });
  if (seconds > 0) {
    skill_cooltimes_.push_back(SkillCooltime{
        .skill_id = skill_id, .ready = now + std::chrono::seconds(seconds)});
  }
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::user::SkillCooltimeSet(skill_id, std::max(seconds, 0)));
}

void UserSkills::CutSkillCooltime(
    const int32_t skill_id, const std::chrono::milliseconds cut,
    const std::chrono::steady_clock::time_point now) {
  const auto found =
      std::ranges::find(skill_cooltimes_, skill_id, &SkillCooltime::skill_id);
  if (found == skill_cooltimes_.end() || found->ready <= now ||
      cut <= std::chrono::milliseconds::zero()) {
    return;
  }
  found->ready = std::max(now, found->ready - cut);
  const auto seconds = static_cast<int32_t>(
      std::chrono::ceil<std::chrono::seconds>(found->ready - now).count());
  if (found->ready == now) {
    skill_cooltimes_.erase(found);
  }
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::user::SkillCooltimeSet(skill_id, seconds));
}

size_t UserSkills::ResetSkillCooltimes(
    const std::chrono::steady_clock::time_point now, const int32_t except) {
  std::erase_if(skill_cooltimes_, [&](const SkillCooltime& cooltime) {
    return cooltime.ready <= now;
  });
  size_t count = 0;
  for (const SkillCooltime& cooltime : skill_cooltimes_) {
    if (cooltime.skill_id != except) {
      user_.socket().SendPacket(
          net::packets::user::SkillCooltimeSet(cooltime.skill_id, 0));
      ++count;
    }
  }
  std::erase_if(skill_cooltimes_, [except](const SkillCooltime& cooltime) {
    return cooltime.skill_id != except;
  });
  if (count != 0) {
    user_.MarkDirty();
  }
  return count;
}

size_t UserSkills::ReduceSkillCooltimes(
    const std::chrono::milliseconds cut,
    const std::span<const int32_t> excluded,
    const std::chrono::steady_clock::time_point now) {
  if (cut <= std::chrono::milliseconds::zero()) {
    return 0;
  }
  size_t count = 0;
  for (SkillCooltime& cooltime : skill_cooltimes_) {
    if (cooltime.ready <= now ||
        std::ranges::find(excluded, cooltime.skill_id) != excluded.end()) {
      continue;
    }
    cooltime.ready = std::max(now, cooltime.ready - cut);
    const auto seconds = static_cast<int32_t>(
        std::chrono::ceil<std::chrono::seconds>(cooltime.ready - now).count());
    user_.socket().SendPacket(
        net::packets::user::SkillCooltimeSet(cooltime.skill_id, seconds));
    ++count;
  }
  std::erase_if(skill_cooltimes_, [now](const SkillCooltime& cooltime) {
    return cooltime.ready <= now;
  });
  if (count != 0) {
    user_.MarkDirty();
  }
  return count;
}

void UserSkills::RunSkillCostPaid(const int32_t skill_id, const int32_t force,
                                  const int32_t combo, const bool attack) {
  if (force <= 0 && combo <= 0) {
    return;
  }
  game::skill::SkillEventData paid;
  paid.skill_cost_paid = {.skill_id = skill_id,
                          .force = std::max(force, 0),
                          .combo = std::max(combo, 0),
                          .attack = attack};
  game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kSkillCostPaid,
                              paid);
}

bool UserSkills::IsSkillCoolingDown(
    const int32_t skill_id,
    const std::chrono::steady_clock::time_point now) const {
  return std::ranges::any_of(
      skill_cooltimes_, [&](const SkillCooltime& cooltime) {
        return cooltime.skill_id == skill_id && cooltime.ready > now;
      });
}

std::chrono::steady_clock::duration UserSkills::SkillCooltimeLeft(
    const int32_t skill_id,
    const std::chrono::steady_clock::time_point now) const {
  const auto found =
      std::ranges::find(skill_cooltimes_, skill_id, &SkillCooltime::skill_id);
  return found != skill_cooltimes_.end() && found->ready > now
             ? found->ready - now
             : std::chrono::steady_clock::duration::zero();
}

game::stat::LearnedSkill UserSkills::GetLearnedSkill(
    const int32_t skill_id) const {
  return game::stat::GetLearnedSkill(user_.character_data(), skill_id);
}

bool UserSkills::SetSkillValue(const int32_t skill_id, const size_t index,
                               const int64_t value) {
  const bool had = skill_values_.Has(skill_id);
  if (!skill_values_.Set(skill_id, index, value)) {
    util::LogWarn("[User] {} has no room for skill {} values",
                  user_.character_id(), skill_id);
    return false;
  }
  if (!had && user_.has_character_data() &&
      game::skill::HasSkillEvents(skill_id) &&
      !skill_events_.Subscribes(skill_id)) {
    skill_events_.Rebuild(user_.character_data(),
                          user_.buffs().mutable_temporary_stats(),
                          skill_values_);
  }
  return true;
}

void UserSkills::RestoreSkillValues(const game::skill::SkillValues& values) {
  if (values.size() == 0) {
    return;
  }
  skill_values_ = values;
  if (user_.has_character_data()) {
    skill_events_.Rebuild(user_.character_data(),
                          user_.buffs().mutable_temporary_stats(),
                          skill_values_);
  }
}

void UserSkills::ClearSkillValues(const int32_t skill_id) {
  if (!skill_values_.Has(skill_id)) {
    return;
  }
  skill_values_.Clear(skill_id);
  if (user_.has_character_data() && game::skill::HasSkillEvents(skill_id)) {
    skill_events_.Rebuild(user_.character_data(),
                          user_.buffs().mutable_temporary_stats(),
                          skill_values_);
  }
}

void UserSkills::SyncPassiveEffects() {
  if (user_.field() == nullptr) {
    return;
  }
  const uint8_t flags = game::skill::GetPassiveEffectFlags(skill_values());
  const uint8_t changed = flags ^ passive_effect_flags_;
  passive_effect_flags_ = flags;
  const int32_t level = user_.character_data().character_stat().level;
  for (const game::skill::PassiveEffect& effect :
       game::skill::kPassiveEffects) {
    if ((changed & effect.flag) == 0) {
      continue;
    }
    const auto skill_id = game::skill::SkillIdValue(effect.skill);
    const int32_t skill_level = GetLearnedSkill(skill_id).level;
    const bool show = (flags & effect.flag) != 0;
    user_.socket().SendPacket(net::packets::user::UserEffectLocalPassiveToggle(
        skill_id, level, skill_level, show));
    user_.field()->user_pool().Broadcast(
        net::packets::user::UserEffectRemotePassiveToggle(
            user_.character_id(), skill_id, level, skill_level, show),
        &user_);
  }
}

// CUserLocal::FindParty 0x1531470 picked them. Checked again server side
void UserSkills::ApplyPartySkill(const wz::SkillEntry& skill,
                                 const int32_t level,
                                 const uint8_t affected_member_bits) {
  if (user_.field() == nullptr ||
      user_.party().mutable_party_members().party_id == 0) {
    return;
  }
  std::array<game::stat::TemporaryStatEntry,
             game::constants::kMaxPartySkillStats>
      stats{};
  size_t stat_count = 0;
  for (const game::stat::TemporaryStatEntry& entry :
       user_.buffs().mutable_temporary_stats().entries()) {
    if (entry.reason != skill.skill_id() || entry.caster_only) {
      continue;
    }
    if (stat_count == stats.size()) {
      util::LogWarn("[User] {} party skill {} sets more than {} stats",
                    user_.character_id(), skill.skill_id(), stats.size());
      break;
    }
    stats[stat_count++] = entry;
  }
  if (stat_count == 0) {
    return;
  }
  const std::span<const game::stat::TemporaryStatEntry> shared(stats.data(),
                                                               stat_count);
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const bool caster_facing_left =
      (user_.mutable_position().move_action & 1) != 0;
  constexpr size_t kSlots = world::party::kMaxPartyMembers;
  for (size_t slot = 0; slot < kSlots; ++slot) {
    const uint32_t member_id =
        user_.party().mutable_party_members().character_ids[slot];
    if ((affected_member_bits & (1U << (kSlots - 1 - slot))) == 0 ||
        member_id == 0 || member_id == user_.character_id()) {
      continue;
    }
    User* member = user_.field()->user_pool().Find(member_id);
    if (member == nullptr || member->dead() ||
        !member->party().party_members().FindSlot(user_.character_id()) ||
        !game::skill::CanReceivePartySkill(
            skill.skill_id(), member->character_data().character_stat().job)) {
      continue;
    }
    if (!game::skill::IsInPartySkillRange(
            data, {.x = user_.position().x, .y = user_.position().y},
            caster_facing_left,
            {.x = member->position().x, .y = member->position().y})) {
      continue;
    }
    member->buffs().SetTemporaryStat(shared);
    member->socket().SendPacket(
        net::packets::user::UserEffectLocalSkillAffected(skill.skill_id(),
                                                         level));
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillAffected(
            member_id, skill.skill_id(), level),
        member);
  }
}

size_t UserSkills::FindAffectedMembers(
    const wz::SkillLevelData& data, const uint8_t affected_member_bits,
    const bool dead_members,
    const std::span<User*, world::party::kMaxPartyMembers> out) const {
  if (user_.field() == nullptr || user_.party().party_members().party_id == 0) {
    return 0;
  }
  const bool caster_facing_left = (user_.position().move_action & 1) != 0;
  constexpr size_t kSlots = world::party::kMaxPartyMembers;
  size_t count = 0;
  for (size_t slot = 0; slot < kSlots; ++slot) {
    const uint32_t member_id =
        user_.party().party_members().character_ids[slot];
    if ((affected_member_bits & (1U << (kSlots - 1 - slot))) == 0 ||
        member_id == 0 || member_id == user_.character_id()) {
      continue;
    }
    User* member = user_.field()->user_pool().Find(member_id);
    if (member == nullptr || member->dead() != dead_members ||
        !member->party().party_members().FindSlot(user_.character_id()) ||
        !game::skill::IsInPartySkillRange(
            data, {.x = user_.position().x, .y = user_.position().y},
            caster_facing_left,
            {.x = member->position().x, .y = member->position().y})) {
      continue;
    }
    out[count++] = member;
  }
  return count;
}

void UserSkills::ApplyPartyHeal(const wz::SkillEntry& skill,
                                const int32_t level,
                                const uint8_t affected_member_bits,
                                const int32_t percent) {
  const auto heal = [this, percent](User& target) {
    const int64_t zone_rate =
        user_.field() != nullptr
            ? game::mob::MobZoneRecoveryRate(*user_.field(), target,
                                             game::mob::MobZoneRecovery::kHeal)
            : game::mob::kMobZoneFullRecoveryRate;
    const int64_t amount = int64_t{target.stat().basic_stat().mhp} * percent /
                           util::kPercent * zone_rate / util::kPercent;
    if (amount > 0) {
      target.stat().IncHp(static_cast<int32_t>(amount),
                          HpRecoveryKind::kHealSkill);
    }
  };
  heal(user_);
  std::array<User*, world::party::kMaxPartyMembers> members{};
  const size_t count = FindAffectedMembers(
      skill.GetLevelData(level), affected_member_bits, false, members);
  for (User* member : std::span(members).first(count)) {
    heal(*member);
    member->socket().SendPacket(
        net::packets::user::UserEffectLocalSkillAffected(skill.skill_id(),
                                                         level));
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillAffected(
            member->character_id(), skill.skill_id(), level),
        member);
  }
}

void UserSkills::ReviveParty(const wz::SkillEntry& skill, const int32_t level,
                             const uint8_t affected_member_bits) const {
  std::array<User*, world::party::kMaxPartyMembers> members{};
  const size_t count = FindAffectedMembers(skill.GetLevelData(level),
                                           affected_member_bits, true, members);
  for (User* member : std::span(members).first(count)) {
    member->combat().ReviveInPlace(skill.skill_id(), level,
                                   kReviveFullHpPercent);
  }
}

std::optional<std::string_view> UserSkills::CheckSkillUseGates(
    const wz::SkillEntry& skill, const int32_t level,
    const game::skill::SkillUseRequest& request) const {
  if (const std::optional<std::string_view> refused =
          game::job::CheckJobSkillGates(user_, request.skill_id)) {
    return refused;
  }
  if (const game::skill::SkillUseGateFunction gate =
          game::skill::FindSkillUseGate(request.skill_id)) {
    if (const std::optional<std::string_view> reason =
            gate(user_, skill, level, request)) {
      return reason;
    }
  }
  return CheckHeldSkillUseGates(skill, level, request);
}

std::optional<std::string_view> UserSkills::CheckHeldSkillUseGates(
    const wz::SkillEntry& skill, const int32_t level,
    const game::skill::SkillUseRequest& request) const {
  if (!game::skill::HasHeldSkillUseGates()) {
    return std::nullopt;
  }
  for (const game::stat::TemporaryStatEntry& entry :
       user_.buffs().temporary_stats().entries()) {
    if (const game::skill::SkillUseGateFunction gate =
            game::skill::FindHeldSkillUseGate(entry.reason)) {
      if (const std::optional<std::string_view> reason =
              gate(user_, skill, level, request)) {
        return reason;
      }
    }
  }
  return std::nullopt;
}

// CWvsContext::OnSkillUseResult 0x16CF270 keeps the hold on 1, ends it on 0
void UserSkills::OnSkillUseTick(
    const wz::SkillEntry& skill, const game::skill::SkillUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  using net::packets::wvs_context::SkillUseResult;
  const auto answer = [this](const SkillUseResult result) {
    user_.socket().SendPacket(
        net::packets::wvs_context::SkillUseResultPacket(result));
  };
  game::combat::KeydownHold* const hold =
      keydown_hold_ && keydown_hold_->skill_id == request.skill_id &&
              !keydown_hold_->released
          ? &*keydown_hold_
          : nullptr;
  const bool held = hold != nullptr;
  const auto end = [&](const std::string_view reason) {
    util::LogDebug("[User] {} skill {} tick ends the hold: {}",
                   user_.character_id(), request.skill_id, reason);
    if (held) {
      OnSkillCancelRequest(request.skill_id);
    }
    answer(SkillUseResult::kEnd);
  };
  if (user_.field() == nullptr || user_.dead()) {
    end("not alive in a field");
    return;
  }
  if (hold == nullptr) {
    end("no hold of the skill");
    return;
  }
  for (const game::stat::CharacterTemporaryStat disease :
       {game::stat::CharacterTemporaryStat::kSeal,
        game::stat::CharacterTemporaryStat::kStun,
        game::stat::CharacterTemporaryStat::kVampDeath}) {
    if (game::mob::IsMobDiseaseActive(user_.buffs().mutable_temporary_stats(),
                                      disease, now)) {
      end("sealed, stunned or trapped by VampDeath");
      return;
    }
  }
  if (IsMobSkillMorphed(user_.buffs().mutable_temporary_stats(), now) ||
      IsInMobDarkTornado(user_.buffs().mutable_temporary_stats(), now)) {
    end("morphed or held by a mob DarkTornado");
    return;
  }
  if (now - last_skill_tick_ < game::constants::kFreezingBreathTickInterval -
                                   game::constants::kFreezingBreathTickSlack) {
    answer(SkillUseResult::kContinue);
    return;
  }
  const game::skill::RequestSkillLevel resolved =
      ResolveRequestSkillLevel(request.skill_id, request.level, now);
  const game::skill::SkillTickFunction tick =
      game::skill::FindSkillTick(request.skill_id);
  if (resolved.refused() || tick == nullptr) {
    end(tick == nullptr ? "no tick rule" : "not learned");
    return;
  }
  last_skill_tick_ = now;
  hold->last_request = now;
  if (!tick(user_, skill, resolved.level, request)) {
    end("its rule ended it");
    return;
  }
  answer(SkillUseResult::kContinue);
}

void UserSkills::UpdateSkillObjects(
    const std::chrono::steady_clock::time_point now) {
  if (!user_.combat().mutable_grenades().empty()) {
    std::array<uint32_t, game::constants::kMaxGrenades> keys{};
    const size_t count =
        user_.combat().mutable_grenades().TakeExpired(now, keys);
    for (const uint32_t key : std::span(keys).first(count)) {
      user_.field()->user_pool().Broadcast(
          net::packets::user_remote::UserDestroyGrenade(user_.character_id(),
                                                        key),
          &user_);
    }
  }
  if (town_portal_ && now >= town_portal_->portal.expires) {
    town_portal_.reset();
    PublishTownPortal();
  }
}

// DoActiveSkill 0x154EC75 refuses the recast until LP 44 clears the excl flag
void UserSkills::SendQueuedSkillRecast() {
  game::stat::CharacterTemporaryStatFlag flag;
  flag.Set(game::stat::CharacterTemporaryStat::kPoseType);
  user_.socket().SendPacket(net::packets::wvs_context::TemporaryStatSet(
      user_.stat().mutable_secondary_stat(),
      user_.buffs().mutable_temporary_stats(), flag,
      game::stat::TemporaryStatClock::now(),
      net::packets::wvs_context::QueuedSkillRecast::kRecast));
}

void UserSkills::LoadSkillCooltimes(
    const std::chrono::steady_clock::time_point now) {
  for (const game::character::SkillCooltime& stored :
       user_.character_data().records().skill_cooltimes) {
    if (stored.remain > 0) {
      skill_cooltimes_.push_back(SkillCooltime{
          .skill_id = stored.skill_id,
          .ready = now + std::chrono::seconds(
                             static_cast<int64_t>(stored.remain) *
                             SkillCooltimeRemainUnit(stored.skill_id))});
    }
  }
}

void UserSkills::StoreSkillCooltimes(
    const std::chrono::steady_clock::time_point now) {
  StoreSkillCooltimesTo(
      user_.mutable_character_data().mutable_records().skill_cooltimes, now);
}

void UserSkills::StoreSkillCooltimesTo(
    std::vector<game::character::SkillCooltime>& stored,
    const std::chrono::steady_clock::time_point now) const {
  stored.clear();
  for (const SkillCooltime& cooltime : skill_cooltimes_) {
    if (cooltime.ready <= now) {
      continue;
    }
    const int64_t unit = SkillCooltimeRemainUnit(cooltime.skill_id);
    const int64_t seconds =
        std::chrono::ceil<std::chrono::seconds>(cooltime.ready - now).count();
    stored.push_back(game::character::SkillCooltime{
        .skill_id = cooltime.skill_id,
        .remain = util::ClampToInt32((seconds + unit - 1) / unit)});
  }
  std::ranges::sort(stored, {}, &game::character::SkillCooltime::skill_id);
}

void UserSkills::OnSkillPrepareRequest(
    const game::combat::SkillPrepareRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || user_.dead()) {
    return;
  }
  if (user_.stat().IsVampDeath(now)) {
    util::LogDebug("[User] {} prepare {} refused: trapped by VampDeath",
                   user_.character_id(), request.skill_id);
    return;
  }
  if (const std::optional<std::string_view> refused =
          game::job::CheckJobSkillGates(user_, request.skill_id)) {
    util::LogWarn("[User] {} prepare {} refused: {}", user_.character_id(),
                  request.skill_id, *refused);
    return;
  }
  if (game::skill::IsPreparedSkill(request.skill_id)) {
    if (!GetLearnedSkill(request.skill_id).learned()) {
      util::LogWarn("[User] {} prepare {} refused: not learned",
                    user_.character_id(), request.skill_id);
      return;
    }
    if (user_.combat().TakeRemoteRelay(now, false)) {
      user_.field()->user_pool().BroadcastCoalesced(
          net::packets::user_remote::UserSkillPrepare(user_.character_id(),
                                                      request),
          &user_);
    }
    return;
  }
  if (!game::skill::IsKeydownSkill(request.skill_id)) {
    return;
  }
  if (keydown_hold_ && !keydown_hold_->released &&
      keydown_hold_->skill_id == request.skill_id &&
      now - keydown_hold_->last_request <=
          game::constants::kKeydownHoldTimeout) {
    return;
  }
  const game::skill::RequestSkillLevel resolved =
      ResolveRequestSkillLevel(request.skill_id, request.skill_level, now);
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(request.skill_id);
  if (resolved.refused() || entry == nullptr) {
    util::LogWarn("[User] {} keydown {} level {} refused: not learned",
                  user_.character_id(), request.skill_id, request.skill_level);
    return;
  }
  const int32_t skill_level = resolved.level;
  if (!game::skill::IsEquippedCorrectWeaponForSkill(user_.character_data(),
                                                    *entry)) {
    util::LogWarn("[User] {} keydown {} refused: the worn weapon does not fit",
                  user_.character_id(), request.skill_id);
    return;
  }
  const wz::SkillLevelData data = entry->GetLevelData(skill_level);
  // Attacks pay a keydown's MP, a tick skill sends none so its cast pays
  const game::combat::ActiveSkillConsume consume = CheckActiveSkillConsume(
      request.skill_id, skill_level, now,
      !game::skill::IsSkillUseTickSkill(request.skill_id));
  if (!consume.ok()) {
    util::LogWarn("[User] {} keydown {} refused: cost check code {}: {}",
                  user_.character_id(), request.skill_id,
                  static_cast<int32_t>(std::to_underlying(consume.result)),
                  game::combat::ConsumeResultName(consume.result));
    return;
  }
  const auto item_cost = PlanSkillItemCost(user_, consume);
  if (!item_cost) {
    util::LogWarn("[User] {} keydown {} refused: its itemCon cannot be taken",
                  user_.character_id(), request.skill_id);
    return;
  }
  if (!TakeSkillCooltime(*entry, skill_level, now)) {
    util::LogWarn("[User] {} keydown {} refused: cooltime",
                  user_.character_id(), request.skill_id);
    return;
  }
  if (consume.mp > 0) {
    user_.stat().IncMp(-consume.mp);
  }
  if (consume.hp > 0) {
    user_.stat().IncHp(-consume.hp);
  }
  PaySurplusSupply(consume.power);
  if (item_cost->has_value()) {
    user_.inventory().ApplyInventoryChange(**item_cost, false);
  }
  if (keydown_hold_ && !keydown_hold_->released) {
    OnSkillCancelRequest(keydown_hold_->skill_id);
  }
  keydown_hold_ = game::combat::KeydownHold{
      .skill_id = request.skill_id,
      .skill_level = util::ClampToUint8(skill_level),
      .started = now,
      .last_request = now,
      .attacks = 0,
      .released = std::nullopt,
      .interval =
          game::combat::GetKeydownAttackInterval(request.skill_id, data),
      .steering_updated = now};
  std::ignore = user_.combat().TakeRemoteRelay(now, true);
  user_.field()->user_pool().BroadcastCoalesced(
      net::packets::user_remote::UserSkillPrepare(user_.character_id(),
                                                  request),
      &user_);
  game::skill::SkillEventData prepared;
  prepared.subject_skill_id = request.skill_id;
  game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kSkillPrepared,
                              prepared);
}

bool UserSkills::TakeKeydownSteering(
    const std::chrono::steady_clock::time_point now, const uint8_t records) {
  if (!keydown_hold_ || keydown_hold_->released) {
    return false;
  }
  auto& hold = *keydown_hold_;
  hold.steering_budget = std::min<std::chrono::steady_clock::duration>(
      game::constants::kKeydownSteeringBurst,
      hold.steering_budget + now - hold.steering_updated);
  hold.steering_updated = now;
  const auto cost = game::constants::kKeydownSteeringStep * records;
  if (cost > hold.steering_budget) {
    OnSkillCancelRequest(hold.skill_id);
    return false;
  }
  hold.steering_budget -= cost;
  return true;
}

void UserSkills::OnSkillCancelRequest(const int32_t skill_id) {
  if (skill_id != 0 && skill_id == user_.buffs().riding_field_skill() &&
      user_.buffs().riding_field_mounted()) {
    util::LogInfo("[Skill] {} cancel of riding field mount {} refused",
                  user_.character_id(), skill_id);
    user_.buffs().MountRidingField();
    return;
  }
  const bool own_vehicle_in_riding_field =
      user_.buffs().mutable_riding_field_skill() != 0 && skill_id != 0 &&
      user_.buffs().mutable_temporary_stats().GetReason(
          game::stat::CharacterTemporaryStat::kRideVehicle) == skill_id;
  const util::ScopeExit remount_riding_field(
      [this, own_vehicle_in_riding_field] {
        if (own_vehicle_in_riding_field &&
            user_.buffs().mutable_temporary_stats().GetValue(
                game::stat::CharacterTemporaryStat::kRideVehicle) == 0) {
          user_.buffs().MountRidingField();
        }
      });
  OnComboRequest(game::skill::ComboRequestKind::kClear, skill_id);
  if (game::summoned::IsCastSummonedSkill(skill_id)) {
    static_cast<void>(user_.summoned().RemoveSummoned(
        skill_id, game::summoned::SummonedLeaveType::kDefault));
  }
  if (!keydown_hold_ || keydown_hold_->skill_id != skill_id ||
      keydown_hold_->released) {
    // HandleRButtonClk 0x14DE777 never cancels 4341002: CP 230 is a release
    if (skill_id !=
        game::skill::SkillIdValue(game::skill::SkillId::kDual5FinalCut)) {
      user_.buffs().ResetTemporaryStat(skill_id);
    }
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  keydown_hold_->released = now;
  if (user_.field() != nullptr) {
    std::ignore = user_.combat().TakeRemoteRelay(now, true);
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user_remote::UserSkillCancel(user_.character_id(),
                                                   skill_id),
        &user_);
  }
}

void UserSkills::OnComboRequest(const game::skill::ComboRequestKind kind,
                                const int32_t skill_id) {
  if (user_.field() == nullptr || !user_.has_character_data()) {
    return;
  }
  game::skill::SkillEventData request;
  request.combo_request = {.kind = kind, .skill_id = skill_id};
  if (kind == game::skill::ComboRequestKind::kClear) {
    if (skill_id == 0) {
      return;
    }
    request.subject_skill_id = skill_id;
  }
  game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kComboRequest,
                              request);
}

void UserSkills::OnSkillPrepareEnd() {
  if (keydown_hold_ && !keydown_hold_->released) {
    OnSkillCancelRequest(keydown_hold_->skill_id);
  }
}

void UserSkills::OnLeaveField() { keydown_hold_.reset(); }

UserSkills::UserSkills(User& user) : user_(user) {}

}  // namespace lonems::user
