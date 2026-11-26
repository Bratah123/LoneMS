#include "user/profession/user_profession.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <format>
#include <numeric>
#include <optional>
#include <span>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/constants/profession/profession_constants.h"
#include "game/field/field.h"
#include "game/field/pool/decomposer_pool.h"
#include "game/job/job.h"
#include "game/profession/profession.h"
#include "game/quest/quest_demand.h"
#include "net/packets/user/making_skill_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "user/anti_macro/user_anti_macro.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_force_atom.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_android.h"
#include "user/companion/user_companion.h"
#include "user/companion/user_familiars.h"
#include "user/companion/user_pets.h"
#include "user/companion/user_summoned.h"
#include "user/field/user_rune_stone.h"
#include "user/inventory/user_evolving.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/inventory/user_item_use.h"
#include "user/inventory/user_monster_book.h"
#include "user/inventory/user_shop.h"
#include "user/inventory/user_trunk.h"
#include "user/look/user_look.h"
#include "user/migration/user_migration.h"
#include "user/migration/user_save.h"
#include "user/quest/user_quests.h"
#include "user/script/user_conversation.h"
#include "user/social/user_friends.h"
#include "user/social/user_guild.h"
#include "user/social/user_mini_room.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_inner_ability.h"
#include "user/stat/user_stat.h"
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

profession::MakingSkillRecord UserProfession::GetMakingSkill(
    const int32_t skill_id) const {
  return profession::GetMakingSkillRecord(user_.character_data(), skill_id);
}

bool UserProfession::SetMakingSkill(
    const int32_t skill_id, const profession::MakingSkillRecord& record) const {
  if (!game::job::IsMakingSkill(skill_id) ||
      profession::GetMaxMakingSkillLevel(skill_id) == 0) {
    return false;
  }
  const game::character::SkillRecord value{.skill_id = skill_id,
                                           .level = record.Pack(),
                                           .master_level = 0,
                                           .date_expire = 0};
  user_.mutable_character_data().SetSkillRecord(value);
  user_.MarkDirty();
  user_.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      user_.character_data(), std::span(&value, 1), false, false));
  return true;
}

std::optional<profession::ProfessionRefusal> UserProfession::LearnProfession(
    const int32_t skill_id) const {
  if (const std::optional<profession::ProfessionRefusal> refusal =
          profession::CheckLearn(user_.character_data(), skill_id)) {
    return refusal;
  }
  static_cast<void>(SetMakingSkill(skill_id, {.level = 1, .proficiency = 0}));
  util::LogInfo("[Profession] {} learned {}", user_.character_id(), skill_id);
  return std::nullopt;
}

std::optional<profession::ProfessionRefusal> UserProfession::LevelUpProfession(
    const int32_t skill_id) const {
  if (const std::optional<profession::ProfessionRefusal> refusal =
          profession::CheckLevelUp(user_.character_data(), skill_id)) {
    return refusal;
  }
  const int32_t level = GetMakingSkill(skill_id).level + 1;
  static_cast<void>(
      SetMakingSkill(skill_id, {.level = level, .proficiency = 0}));
  util::LogInfo("[Profession] {} raised {} to level {}", user_.character_id(),
                skill_id, level);
  return std::nullopt;
}

std::optional<profession::ProfessionRefusal> UserProfession::ForgetProfession(
    const int32_t skill_id) {
  if (const std::optional<profession::ProfessionRefusal> refusal =
          profession::CheckForget(user_.character_data(), skill_id)) {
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
       user_.character_data().skill_records()) {
    if (game::job::IsMakingSkillRecipe(record.skill_id) &&
        profession::RecipeCodeToMakingSkillCode(record.skill_id) == skill_id) {
      removed.push_back({.skill_id = record.skill_id,
                         .level = pc::kRemovedRecordValue,
                         .master_level = 0,
                         .date_expire = 0});
    }
  }
  for (const game::character::SkillRecord& record : removed) {
    user_.mutable_character_data().RemoveSkillRecord(record.skill_id);
  }
  user_.MarkDirty();
  user_.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      user_.character_data(), removed, false, false));
  if (meister_lost) {
    profession_state_.meister_effect_on = false;
    if (user_.field() != nullptr) {
      user_.field()->user_pool().Broadcast(
          net::packets::making_skill::UserMakingMeisterSkillEff(
              user_.character_id(), false, GetMeisterSkillId()));
    }
  }
  util::LogInfo("[Profession] {} forgot {} and {} recipes",
                user_.character_id(), skill_id, removed.size() - 1);
  return std::nullopt;
}

int32_t UserProfession::IncProfessionProficiency(const int32_t skill_id,
                                                 const int32_t amount) const {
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
    static_cast<void>(SetMakingSkill(skill_id, record));
  }
  if (promotes) {
    SendChat(user_.socket(),
             record.level == pc::kMeisterLevel
                 ? std::format("You have become a {} Meister.", name)
                 : std::format("You have become a {} Master "
                               "Craftsman.",
                               name));
    util::LogInfo("[Profession] {} promoted {} to level {}",
                  user_.character_id(), skill_id, record.level);
  } else if (gained < amount && record.level < pc::kExpertLevel) {
    SendChat(user_.socket(),
             std::format("You can't gain any more {} mastery until you level "
                         "your skill.",
                         name));
  }
  return gained;
}

void UserProfession::UpdateFatigueRest(const int64_t now_unix_millis,
                                       const bool notify) const {
  game::character::CharacterStat& stat =
      user_.mutable_character_data().mutable_character_stat();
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
  user_.MarkDirty();
  if (rest.rested && notify) {
    user_.stat().SendStatChanged(cs::kFatigue);
    user_.socket().SendPacket(net::packets::message::IncFatigueByRest());
  }
}

void UserProfession::IncFatigue(const int32_t amount) const {
  if (amount == 0) {
    return;
  }
  const int64_t now = util::NowUnixMillis();
  UpdateFatigueRest(now, true);
  game::character::CharacterStat& stat =
      user_.mutable_character_data().mutable_character_stat();
  stat.fatigue = static_cast<uint8_t>(
      std::clamp(int32_t{stat.fatigue} + amount, 0, pc::kMaxFatigue));
  stat.last_fatigue_update_time = profession::FatigueHour(now);
  user_.MarkDirty();
  user_.stat().SendStatChanged(cs::kFatigue);
}

void UserProfession::SetFatigue(const int32_t fatigue) {
  game::character::CharacterStat& stat =
      user_.mutable_character_data().mutable_character_stat();
  stat.fatigue = static_cast<uint8_t>(std::clamp(fatigue, 0, pc::kMaxFatigue));
  stat.last_fatigue_update_time =
      profession::FatigueHour(util::NowUnixMillis());
  user_.MarkDirty();
  user_.stat().SendStatChanged(cs::kFatigue);
}

void UserProfession::PrepareProfessionForSetField(
    const int64_t now_unix_millis) {
  UpdateFatigueRest(now_unix_millis, false);
  ExpireRecipes(now_unix_millis, false);
  UpdateItemPots(now_unix_millis, false);
}

void UserProfession::UpdateProfession(
    const std::chrono::steady_clock::time_point now,
    const int64_t now_unix_millis) {
  if (now < profession_state_.next_update) {
    return;
  }
  profession_state_.next_update = now + kProfessionUpdateInterval;
  UpdateFatigueRest(now_unix_millis, true);
  ExpireRecipes(now_unix_millis, true);
  CheckDecomposerItem(now_unix_millis);
  UpdateItemPots(now_unix_millis, true);
}

bool UserProfession::SetRecipeRecord(const int32_t recipe_id,
                                     const int32_t uses,
                                     const int64_t date_expire,
                                     const bool excl_request_sent) const {
  if (!game::job::IsMakingSkillRecipe(recipe_id) || uses < 0) {
    return false;
  }
  const game::character::SkillRecord record{.skill_id = recipe_id,
                                            .level = uses,
                                            .master_level = 0,
                                            .date_expire = date_expire};
  user_.mutable_character_data().SetSkillRecord(record);
  user_.MarkDirty();
  user_.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      user_.character_data(), std::span(&record, 1), excl_request_sent, false));
  return true;
}

void UserProfession::ExpireRecipes(const int64_t now_unix_millis,
                                   const bool notify) {
  std::vector<game::character::SkillRecord> expired;
  for (const game::character::SkillRecord& record :
       user_.character_data().skill_records()) {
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
    user_.mutable_character_data().RemoveSkillRecord(record.skill_id);
  }
  user_.MarkDirty();
  if (notify) {
    user_.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult(
            user_.character_data(), expired, false, true));
  }
}

int32_t UserProfession::GetMeisterSkillId() const {
  for (const int32_t skill_id : pc::kCraftingSkills) {
    if (GetMakingSkill(skill_id).level >= pc::kMeisterLevel) {
      return skill_id;
    }
  }
  return 0;
}

void UserProfession::OnMeisterEffectToggle(
    const bool on, const std::chrono::steady_clock::time_point now) {
  const int32_t meister_skill = GetMeisterSkillId();
  if (now - profession_state_.last_meister_toggle <
          pc::kMeisterToggleInterval ||
      user_.field() == nullptr || (on && meister_skill == 0)) {
    user_.socket().SendPacket(
        net::packets::making_skill::UserMakingMeisterSkillEff(
            user_.character_id(), profession_state_.meister_effect_on,
            meister_skill));
    return;
  }
  profession_state_.last_meister_toggle = now;
  profession_state_.meister_effect_on = on;
  user_.field()->user_pool().Broadcast(
      net::packets::making_skill::UserMakingMeisterSkillEff(
          user_.character_id(), on, meister_skill));
}

void UserProfession::CloseDecomposer(
    const net::packets::decomposer::DecomposerLeaveReason reason) {
  if (user_.field() != nullptr) {
    user_.field()->decomposer_pool().Remove(user_.character_id(), reason,
                                            user_.field()->user_pool());
  }
}

bool UserProfession::StartMirrorStudy(const int32_t skill_id,
                                      const int32_t tier) {
  const profession::MakingSkillRecord record = GetMakingSkill(skill_id);
  util::Rng* rng = user_.field() != nullptr ? user_.field()->rng() : nullptr;
  if (tier < 0 ||
      std::cmp_greater_equal(tier, pc::kMirrorStudyMastery.size()) ||
      record.level <= 0 || record.level >= pc::kExpertLevel || rng == nullptr) {
    return false;
  }
  const auto index = static_cast<size_t>(tier);
  const int32_t fatigue = pc::kMirrorStudyFatigue[index];
  if (user_.character_data().character_stat().fatigue + fatigue >
      pc::kMaxFatigue) {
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
      fills && (quest == 0 ||
                game::quest::GetQuestState(user_.character_data(), quest) ==
                    game::quest::QuestState::kComplete);
  profession_state_.mirror_study =
      profession::MirrorStudy{.skill_id = skill_id,
                              .grade = static_cast<int32_t>(grade),
                              .inc_mastery = inc_mastery,
                              .fatigue = fatigue};
  user_.socket().SendPacket(net::packets::making_skill::MirrorStudyUiOpen(
      skill_id, static_cast<int32_t>(grade), inc_mastery, level_up));
  return true;
}

void UserProfession::OnMirrorStudyComplete(const int32_t grade) {
  if (!profession_state_.mirror_study ||
      profession_state_.mirror_study->grade != grade) {
    return;
  }
  const profession::MirrorStudy study = *profession_state_.mirror_study;
  profession_state_.mirror_study.reset();
  IncFatigue(study.fatigue);
  static_cast<void>(
      IncProfessionProficiency(study.skill_id, study.inc_mastery));
  if (profession::IsProficiencyFull(study.skill_id,
                                    GetMakingSkill(study.skill_id))) {
    static_cast<void>(LevelUpProfession(study.skill_id));
  }
}

void UserProfession::ClearProfessionSession() {
  profession_state_.gather.reset();
  profession_state_.making_gauge.reset();
  profession_state_.mirror_study.reset();
}

UserProfession::UserProfession(User& user) : user_(user) {}

}  // namespace lonems::user
