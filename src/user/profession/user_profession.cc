#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <format>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/constants/profession/profession_constants.h"
#include "game/field/field.h"
#include "game/job/job.h"
#include "game/profession/profession.h"
#include "game/quest/quest_demand.h"
#include "net/packets/user/making_skill_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"

namespace lonems::user {

namespace {

namespace pc = game::constants::profession;
namespace profession = game::profession;
namespace cs = game::character::cs;

constexpr std::chrono::minutes kProfessionUpdateInterval{1};

void SendChat(net::ClientSocket& socket, const std::string_view text) {
  socket.SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kNotice, text));
}

}  // namespace

profession::MakingSkillRecord User::GetMakingSkill(
    const int32_t skill_id) const {
  return profession::GetMakingSkillRecord(*character_data_, skill_id);
}

bool User::SetMakingSkill(const int32_t skill_id,
                          const profession::MakingSkillRecord& record) {
  if (!game::job::IsMakingSkill(skill_id) ||
      profession::GetMaxMakingSkillLevel(skill_id) == 0) {
    return false;
  }
  const game::character::SkillRecord value{.skill_id = skill_id,
                                           .level = record.Pack(),
                                           .master_level = 0,
                                           .date_expire = 0};
  character_data_->SetSkillRecord(value);
  MarkDirty();
  socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      *character_data_, std::span(&value, 1), false, false));
  return true;
}

std::optional<profession::ProfessionRefusal> User::LearnProfession(
    const int32_t skill_id) {
  if (const std::optional<profession::ProfessionRefusal> refusal =
          profession::CheckLearn(*character_data_, skill_id)) {
    return refusal;
  }
  SetMakingSkill(skill_id, {.level = 1, .proficiency = 0});
  util::LogInfo("[Profession] {} learned {}", character_id(), skill_id);
  return std::nullopt;
}

std::optional<profession::ProfessionRefusal> User::LevelUpProfession(
    const int32_t skill_id) {
  if (const std::optional<profession::ProfessionRefusal> refusal =
          profession::CheckLevelUp(*character_data_, skill_id)) {
    return refusal;
  }
  const int32_t level = GetMakingSkill(skill_id).level + 1;
  SetMakingSkill(skill_id, {.level = level, .proficiency = 0});
  util::LogInfo("[Profession] {} raised {} to level {}", character_id(),
                skill_id, level);
  return std::nullopt;
}

std::optional<profession::ProfessionRefusal> User::ForgetProfession(
    const int32_t skill_id) {
  if (const std::optional<profession::ProfessionRefusal> refusal =
          profession::CheckForget(*character_data_, skill_id)) {
    return refusal;
  }
  const bool meister_lost =
      profession_state_.meister_effect_on && GetMeisterSkillId() == skill_id;
  std::vector<game::character::SkillRecord> removed;
  removed.push_back({.skill_id = skill_id,
                     .level = pc::kRemovedRecordValue,
                     .master_level = 0,
                     .date_expire = 0});
  for (const game::character::SkillRecord& record :
       character_data_->skill_records()) {
    if (game::job::IsMakingSkillRecipe(record.skill_id) &&
        profession::RecipeCodeToMakingSkillCode(record.skill_id) == skill_id) {
      removed.push_back({.skill_id = record.skill_id,
                         .level = pc::kRemovedRecordValue,
                         .master_level = 0,
                         .date_expire = 0});
    }
  }
  for (const game::character::SkillRecord& record : removed) {
    character_data_->RemoveSkillRecord(record.skill_id);
  }
  MarkDirty();
  socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      *character_data_, removed, false, false));
  if (meister_lost) {
    profession_state_.meister_effect_on = false;
    if (field_ != nullptr) {
      field_->user_pool().Broadcast(
          net::packets::making_skill::UserMakingMeisterSkillEff(
              character_id(), false, GetMeisterSkillId()));
    }
  }
  util::LogInfo("[Profession] {} forgot {} and {} recipes", character_id(),
                skill_id, removed.size() - 1);
  return std::nullopt;
}

int32_t User::IncProfessionProficiency(const int32_t skill_id,
                                       const int32_t amount) {
  profession::MakingSkillRecord record = GetMakingSkill(skill_id);
  if (record.level <= 0 || amount <= 0) {
    return 0;
  }
  const int32_t max_proficiency =
      profession::GetMaxProficiency(skill_id, record.level);
  const int32_t room = std::max(max_proficiency - record.proficiency, 0);
  const int32_t gained = std::min(amount, room);
  record.proficiency += gained;
  const std::string_view name = profession::MakingSkillName(skill_id);
  const bool promotes =
      profession::IsCraftingSkill(skill_id) && max_proficiency > 0 &&
      record.proficiency >= max_proficiency &&
      record.level >= pc::kExpertLevel && record.level < pc::kMeisterLevel;
  if (promotes) {
    record = {.level = record.level + 1, .proficiency = 0};
  }
  if (gained > 0 || promotes) {
    SetMakingSkill(skill_id, record);
  }
  if (promotes) {
    SendChat(*socket_, record.level == pc::kMeisterLevel
                           ? std::format("You have become a {} Meister.", name)
                           : std::format("You have become a {} Master "
                                         "Craftsman.",
                                         name));
    util::LogInfo("[Profession] {} promoted {} to level {}", character_id(),
                  skill_id, record.level);
  } else if (gained < amount && record.level < pc::kExpertLevel) {
    SendChat(*socket_,
             std::format("You can't gain any more {} mastery until you level "
                         "your skill.",
                         name));
  }
  return gained;
}

void User::UpdateFatigueRest(const int64_t now_unix_millis, const bool notify) {
  game::character::CharacterStat& stat =
      character_data_->mutable_character_stat();
  if (stat.fatigue == 0) {
    return;
  }
  const profession::FatigueRest rest = profession::ApplyFatigueRest(
      stat.fatigue, stat.last_fatigue_update_time, now_unix_millis);
  if (rest.hour == stat.last_fatigue_update_time && !rest.rested) {
    return;
  }
  stat.last_fatigue_update_time = rest.hour;
  stat.fatigue = rest.fatigue;
  MarkDirty();
  if (rest.rested && notify) {
    SendStatChanged(cs::kFatigue);
    socket_->SendPacket(net::packets::message::IncFatigueByRest());
  }
}

void User::IncFatigue(const int32_t amount) {
  if (amount == 0) {
    return;
  }
  const int64_t now = util::NowUnixMillis();
  UpdateFatigueRest(now, true);
  game::character::CharacterStat& stat =
      character_data_->mutable_character_stat();
  stat.fatigue = static_cast<uint8_t>(
      std::clamp(int32_t{stat.fatigue} + amount, 0, pc::kMaxFatigue));
  stat.last_fatigue_update_time = profession::FatigueHour(now);
  MarkDirty();
  SendStatChanged(cs::kFatigue);
}

void User::SetFatigue(const int32_t fatigue) {
  game::character::CharacterStat& stat =
      character_data_->mutable_character_stat();
  stat.fatigue = static_cast<uint8_t>(std::clamp(fatigue, 0, pc::kMaxFatigue));
  stat.last_fatigue_update_time =
      profession::FatigueHour(util::NowUnixMillis());
  MarkDirty();
  SendStatChanged(cs::kFatigue);
}

void User::PrepareProfessionForSetField(const int64_t now_unix_millis) {
  UpdateFatigueRest(now_unix_millis, false);
  ExpireRecipes(now_unix_millis, false);
}

void User::UpdateProfession(const std::chrono::steady_clock::time_point now,
                            const int64_t now_unix_millis) {
  if (now < profession_state_.next_update) {
    return;
  }
  profession_state_.next_update = now + kProfessionUpdateInterval;
  UpdateFatigueRest(now_unix_millis, true);
  ExpireRecipes(now_unix_millis, true);
  CheckDecomposerItem(now_unix_millis);
}

bool User::SetRecipeRecord(const int32_t recipe_id, const int32_t uses,
                           const int64_t date_expire,
                           const bool excl_request_sent) {
  if (!game::job::IsMakingSkillRecipe(recipe_id) || uses < 0) {
    return false;
  }
  const game::character::SkillRecord record{.skill_id = recipe_id,
                                            .level = uses,
                                            .master_level = 0,
                                            .date_expire = date_expire};
  character_data_->SetSkillRecord(record);
  MarkDirty();
  socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      *character_data_, std::span(&record, 1), excl_request_sent, false));
  return true;
}

void User::ExpireRecipes(const int64_t now_unix_millis, const bool notify) {
  std::vector<game::character::SkillRecord> expired;
  for (const game::character::SkillRecord& record :
       character_data_->skill_records()) {
    if (game::job::IsMakingSkillRecipe(record.skill_id) &&
        record.date_expire > 0 && record.date_expire <= now_unix_millis) {
      expired.push_back({.skill_id = record.skill_id,
                         .level = pc::kRemovedRecordValue,
                         .master_level = 0,
                         .date_expire = 0});
    }
  }
  if (expired.empty()) {
    return;
  }
  for (const game::character::SkillRecord& record : expired) {
    character_data_->RemoveSkillRecord(record.skill_id);
  }
  MarkDirty();
  if (notify) {
    socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
        *character_data_, expired, false, true));
  }
}

int32_t User::GetMeisterSkillId() const {
  for (const int32_t skill_id : pc::kCraftingSkills) {
    if (GetMakingSkill(skill_id).level >= pc::kMeisterLevel) {
      return skill_id;
    }
  }
  return 0;
}

void User::OnMeisterEffectToggle(
    const bool on, const std::chrono::steady_clock::time_point now) {
  const int32_t meister_skill = GetMeisterSkillId();
  if (now - profession_state_.last_meister_toggle <
          pc::kMeisterToggleInterval ||
      field_ == nullptr || (on && meister_skill == 0)) {
    socket_->SendPacket(net::packets::making_skill::UserMakingMeisterSkillEff(
        character_id(), profession_state_.meister_effect_on, meister_skill));
    return;
  }
  profession_state_.last_meister_toggle = now;
  profession_state_.meister_effect_on = on;
  field_->user_pool().Broadcast(
      net::packets::making_skill::UserMakingMeisterSkillEff(character_id(), on,
                                                            meister_skill));
}

void User::CloseDecomposer(
    const net::packets::decomposer::DecomposerLeaveReason reason) {
  if (field_ != nullptr) {
    field_->decomposer_pool().Remove(character_id(), reason,
                                     field_->user_pool());
  }
}

bool User::StartMirrorStudy(const int32_t skill_id, const int32_t tier) {
  const profession::MakingSkillRecord record = GetMakingSkill(skill_id);
  util::Rng* rng = field_ != nullptr ? field_->rng() : nullptr;
  if (tier < 0 ||
      std::cmp_greater_equal(tier, pc::kMirrorStudyMastery.size()) ||
      record.level <= 0 || record.level >= pc::kExpertLevel || rng == nullptr) {
    return false;
  }
  const auto index = static_cast<size_t>(tier);
  const int32_t fatigue = pc::kMirrorStudyFatigue[index];
  if (character_data_->character_stat().fatigue + fatigue > pc::kMaxFatigue) {
    return false;
  }
  const int32_t max_proficiency =
      profession::GetMaxProficiency(skill_id, record.level);
  if (max_proficiency <= 0 || record.proficiency >= max_proficiency) {
    return false;
  }
  const int32_t total = std::accumulate(pc::kMirrorStudyGradeWeight.begin(),
                                        pc::kMirrorStudyGradeWeight.end(), 0);
  int32_t roll = rng->NextInt(0, total - 1);
  size_t grade = 0;
  while (roll >= pc::kMirrorStudyGradeWeight[grade]) {
    roll -= pc::kMirrorStudyGradeWeight[grade];
    ++grade;
  }
  const int32_t inc_mastery = std::min(
      pc::kMirrorStudyMastery[index] *
          pc::kMirrorStudyGradeMasteryPercent[grade] / util::kPercent32,
      max_proficiency - record.proficiency);
  const bool fills = record.proficiency + inc_mastery >= max_proficiency;
  const uint16_t quest = profession::MasterOfQuest(skill_id, record.level);
  const bool level_up =
      fills &&
      (quest == 0 || game::quest::GetQuestState(*character_data_, quest) ==
                         game::quest::QuestState::kComplete);
  profession_state_.mirror_study =
      profession::MirrorStudy{.skill_id = skill_id,
                              .grade = static_cast<int32_t>(grade),
                              .inc_mastery = inc_mastery,
                              .fatigue = fatigue};
  socket_->SendPacket(net::packets::making_skill::MirrorStudyUiOpen(
      skill_id, static_cast<int32_t>(grade), inc_mastery, level_up));
  return true;
}

void User::OnMirrorStudyComplete(const int32_t grade) {
  if (!profession_state_.mirror_study ||
      profession_state_.mirror_study->grade != grade) {
    return;
  }
  const profession::MirrorStudy study = *profession_state_.mirror_study;
  profession_state_.mirror_study.reset();
  IncFatigue(study.fatigue);
  IncProfessionProficiency(study.skill_id, study.inc_mastery);
  if (profession::IsProficiencyFull(study.skill_id,
                                    GetMakingSkill(study.skill_id))) {
    static_cast<void>(LevelUpProfession(study.skill_id));
  }
}

void User::ClearProfessionSession() {
  profession_state_.gather.reset();
  profession_state_.making_gauge.reset();
  profession_state_.mirror_study.reset();
}

}  // namespace lonems::user
