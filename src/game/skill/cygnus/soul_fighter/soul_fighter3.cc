#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>
#include <utility>

#include "game/character/character_stat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/cygnus/soul_fighter/soul_fighter.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

constexpr int32_t kPercent = 100;
constexpr int64_t kMillisPerSecond = 1000;
// The 11110025 SkillValues slot, the steady ms of the next heal
constexpr size_t kWillOfSteelReadyValue = 0;
// ScaleOwnedElementModifier: the owner's party takes the full ER cut too
constexpr int32_t kTrueSightPartyRate = 100;
// ScaleOwnedElementModifier mode 1: the owner and its party, nobody else
enum class TrueSightMode : int32_t {
  kAnyone = 0,
  kOwnerAndParty = 1,
};
// TrueSight, PDR and MDR
constexpr size_t kTrueSightStats = 3;

[[nodiscard]] wz::SkillLevelData GetLearnedData(const user::User& user,
                                                const SkillId id) {
  const stat::LearnedSkill learned = user.GetLearnedSkill(SkillIdValue(id));
  return learned.learned() ? learned.data() : wz::SkillLevelData{};
}

// Each listed mob in the rect rolls prop. TrueSight carries the ER cut
void ApplyTrueSight(const user::User& user, const wz::SkillEntry& skill,
                    const int32_t level, const SkillUseRequest& request) {
  field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int32_t seconds =
      data.time() +
      GetLearnedData(user, SkillId::kSoulFighter4TrueSightPersist).time();
  const int32_t elemental_cut =
      data.w() +
      GetLearnedData(user, SkillId::kSoulFighter4TrueSightEnhance).w();
  const int32_t defense_cut =
      data.v() +
      GetLearnedData(user, SkillId::kSoulFighter4TrueSightGuardbreak).w();
  const field::FieldClock::time_point now = field::FieldClock::now();
  const field::FieldClock::time_point expire =
      now + std::chrono::seconds(seconds);
  std::array<mob::MobTemporaryStatEntry, kTrueSightStats> entries{};
  entries[0] = {.stat = mob::MobStatFlag::kTrueSight,
                .value = elemental_cut,
                .reason = skill.skill_id(),
                .expire = expire};
  entries[0].extra[mob::kTrueSightValueExtra] = elemental_cut;
  entries[0].extra[mob::kTrueSightReasonExtra] = skill.skill_id();
  entries[0].extra[mob::kTrueSightTimeExtra] =
      static_cast<int32_t>(seconds * kMillisPerSecond);
  entries[0].extra[mob::kTrueSightOwnerExtra] =
      static_cast<int32_t>(user.character_id());
  entries[0].extra[mob::kTrueSightPartyExtra] =
      static_cast<int32_t>(user.party_members().party_id);
  entries[0].extra[mob::kTrueSightPartyRateExtra] = kTrueSightPartyRate;
  entries[0].extra[mob::kTrueSightModeExtra] =
      std::to_underlying(TrueSightMode::kOwnerAndParty);
  entries[1] = {.stat = mob::MobStatFlag::kPDR,
                .value = -defense_cut,
                .reason = skill.skill_id(),
                .expire = expire};
  entries[2] = {.stat = mob::MobStatFlag::kMDR,
                .value = -defense_cut,
                .reason = skill.skill_id(),
                .expire = expire};
  const user::FieldPosition& caster = user.position();
  const size_t cap = static_cast<size_t>(std::max(data.mob_count(), 0));
  size_t used = 0;
  for (const uint32_t mob_id : request.target_mobs.list()) {
    if (used == cap) {
      break;
    }
    const mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (mob == nullptr || mob->dead() ||
        !IsInPartySkillRange(data, {.x = caster.x, .y = caster.y},
                             (caster.move_action & 1) != 0,
                             {.x = mob->x(), .y = mob->y()})) {
      continue;
    }
    ++used;
    if (field->rng()->NextInt(0, kPercent - 1) >= data.prop()) {
      continue;
    }
    std::ignore = field->SetMobTemporaryStat(mob_id, entries, now);
  }
}

}  // namespace

// Under Equinox a stance cast moves only the pose, the stats stay Equinox's
LONEMS_SKILL_HANDLER(SkillId::kSoulFighter3RisingSun) {
  if (IsEquinoxActive(user)) {
    SetPoseOnly(user, Pose::kRisingSun, PoseChange::kWithAction);
    return;
  }
  ApplyStance(user, Pose::kRisingSun, PoseChange::kWithAction);
}

// DoActiveSkill LABEL_1187 sends the mobs DoActiveSkill_StatChange found
LONEMS_SKILL_HANDLER(SkillId::kSoulFighter3TrueSight) {
  ApplyTrueSight(user, skill, level, request);
}

LONEMS_SKILL_HANDLER(SkillId::kSoulFighter3SoulOfTheGuardian) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieMHP,
                             data.indie_mhp(), skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndiePDD,
                             data.indie_pdd(), skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieMDD,
                             data.indie_mdd(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// Its text: y % of max HP every w s. No client code heals it
LONEMS_SKILL_EVENT(SkillId::kSoulFighter3WillOfSteel, SkillEvent::kFieldTick) {
  if (level <= 0 || user.dead()) {
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  if (now_ms <
      user.skill_values().Get(skill.skill_id(), kWillOfSteelReadyValue)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  std::ignore = user.SetSkillValue(
      skill.skill_id(), kWillOfSteelReadyValue,
      now_ms + (int64_t{std::max(data.w(), 1)} * kMillisPerSecond));
  const character::CharacterStat& stat = user.character_data().character_stat();
  const int32_t hp = std::min(user.basic_stat().mhp * data.y() / kPercent,
                              user.basic_stat().mhp - stat.hp);
  if (hp > 0) {
    user.IncHp(hp);
  }
}

}  // namespace lonems::game::skill
