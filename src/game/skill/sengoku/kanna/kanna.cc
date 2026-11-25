#include "game/skill/sengoku/kanna/kanna.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>

#include "game/character/character_stat.h"
#include "game/character/non_combat_stat.h"
#include "game/combat/attack_handler.h"
#include "game/constants/job/kanna_constants.h"
#include "game/field/field.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/quest/quest_demand.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/skill_pet/skill_pet.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/skill_pet/skill_pet_packet.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_companion.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// The 4002 skills every Kanna holds from creation on
constexpr std::array kKannaBeginnerSkills = {
    SkillId::kKannaJrElementalBlessing,
    SkillId::kKannaJrManaFont,
    SkillId::kKannaJrHaku,
    SkillId::kKannaJrNineTailedFury,
};
constexpr size_t kManaFontReadyValue = 0;

void GrantKannaBeginnerSkills(user::User& user) {
  const wz::SkillInfo& skills = wz::SkillInfo::Get();
  for (const SkillId id : kKannaBeginnerSkills) {
    const wz::SkillEntry* entry = skills.GetSkill(SkillIdValue(id));
    if (entry == nullptr || entry->max_level() <= 0 ||
        user.character_data().GetSkillRecord(SkillIdValue(id)) != nullptr) {
      continue;
    }
    std::ignore = user.skills().TeachSkill(SkillIdValue(id), entry->max_level(),
                                           std::nullopt);
  }
}

void RepairMaxMana(user::User& user) {
  if (user.character_data().character_stat().max_mp !=
      constants::kKannaMaxMana) {
    user.stat().SetBaseMaxMp(constants::kKannaMaxMana);
  }
}

// Npc.wz conditions read the marker, which has no Quest.wz entry
void RepairKannaMarkerQuest(user::User& user) {
  if (quest::GetQuestState(user.character_data(),
                           constants::kKannaMarkerQuest) !=
      quest::QuestState::kComplete) {
    user.quests().CompleteQuestWithoutAct(constants::kKannaMarkerQuest);
  }
}

void RepairInsight(user::User& user) {
  if (!user.skills()
           .GetLearnedSkill(SkillIdValue(SkillId::kKannaJrElementalBlessing))
           .learned()) {
    return;
  }
  const int32_t floor = character::kNonCombatStatNextLevel[static_cast<size_t>(
      constants::kElementalBlessingInsightLevel)];
  const int32_t exp = user.character_data().character_stat().insight_exp;
  if (exp >= floor) {
    return;
  }
  character::NonCombatStatExp delta{};
  delta[character::NonCombatStatIndex(character::cs::kInsightExp)] =
      floor - exp;
  std::ignore = user.stat().IncNonCombatStatExp(delta, false);
}

[[nodiscard]] bool PlaceFox(user::User& user) {
  if (user.field() == nullptr || user.companion().skill_pet() ||
      !job::IsKannaJob(JobOf(user)) ||
      !user.skills()
           .GetLearnedSkill(SkillIdValue(SkillId::kKannaJrHaku))
           .learned()) {
    return false;
  }
  const skill_pet::SkillPetState state =
      user.buffs().temporary_stats().IsSet(
          CharacterTemporaryStat::kChangeFoxMan)
          ? skill_pet::SkillPetState::kHidden
          : skill_pet::SkillPetState::kShown;
  user.companion().PlaceSkillPet(constants::kHakuFoxSkillPetKey,
                                 SkillIdValue(SkillId::kKannaJrHaku), state,
                                 constants::kHakuNpcTemplateId);
  return true;
}

}  // namespace

void PlaceHakuFox(user::User& user) {
  if (!PlaceFox(user)) {
    return;
  }
  field::Field* field = user.field();
  const std::optional<skill_pet::SkillPet>& fox = user.companion().skill_pet();
  if (field != nullptr && fox) {
    field->user_pool().Broadcast(net::packets::skill_pet::SkillPetTransferField(
        user.character_id(), *fox));
  }
}

void SetHakuFoxShown(user::User& user, const bool shown) {
  field::Field* field = user.field();
  const skill_pet::SkillPetState state =
      shown ? skill_pet::SkillPetState::kShown
            : skill_pet::SkillPetState::kHidden;
  if (field == nullptr || !user.companion().SetSkillPetState(state)) {
    return;
  }
  if (const std::optional<skill_pet::SkillPet>& fox =
          user.companion().skill_pet()) {
    field->user_pool().Broadcast(net::packets::skill_pet::SkillPetState(
        user.character_id(), fox->key, state));
  }
}

// Before Field::AddUser's remote views, which show the fox and a held FoxMan
LONEMS_JOB_EVENT(JobScope::Predicate(&job::IsKannaJob), JobEvent::kEnterField) {
  GrantKannaBeginnerSkills(user);
  RepairMaxMana(user);
  RepairKannaMarkerQuest(user);
  RepairInsight(user);
  PlaceHeldFoxMan(user);
  std::ignore = PlaceFox(user);
}

LONEMS_JOB_EVENT(JobScope::Predicate(&job::IsKannaJob), JobEvent::kJobChanged) {
  GrantKannaBeginnerSkills(user);
  RepairMaxMana(user);
  PlaceHakuFox(user);
}

// The client never regenerates Mana: x every kManaFontInterval while alive
LONEMS_SKILL_EVENT(SkillId::kKannaJrManaFont, SkillEvent::kFieldTick) {
  if (level <= 0 || user.dead() || !job::IsKannaJob(JobOf(user))) {
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  const int64_t ready =
      user.skills().skill_values().Get(skill.skill_id(), kManaFontReadyValue);
  if (ready != 0 && now_ms < ready) {
    return;
  }
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), kManaFontReadyValue,
      now_ms + constants::kManaFontInterval.count());
  if (ready == 0) {
    return;
  }
  user.stat().IncMp(skill.GetLevelData(level).x());
}

// A Haku learned mid field, by a script's teachSkill
LONEMS_SKILL_EVENT(SkillId::kKannaJrHaku, SkillEvent::kFieldTick) {
  PlaceHakuFox(user);
}

// Its text: indieDamR for time once the attack lands
LONEMS_ATTACK_HANDLER(SkillId::kKannaJrNineTailedFury) {
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(request.skill_id);
  if (entry == nullptr || skill.indie_dam_r() <= 0) {
    return;
  }
  const stat::TemporaryStatEntry damage = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIndieDamR, skill.indie_dam_r(), *entry,
      request.skill_level, stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&damage, 1));
}

}  // namespace lonems::game::skill
