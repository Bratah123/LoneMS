#include "game/skill/heroes/evan/evan.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/companion/companion.h"
#include "game/constants/job/evan_constants.h"
#include "game/field/field.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/job/job_remote_view.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "net/packets/dragon/dragon_packet.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_companion.h"
#include "user/user.h"
#include "wz/field_info.h"

namespace lonems::game::skill {

namespace {

// __get_dragon_idx 0x6E9C80 results
constexpr int32_t kNoDragonIdx = -1;
constexpr int32_t kHatchedDragonIdx = 0;
constexpr int32_t kFirstAdvancedDragonIdx = 1;

struct DragonGlideStage {
  SkillId skill;
  int32_t vehicle_id;
};

// DoActiveSkill_Glide rides the highest stage learned, in this order
constexpr std::array<DragonGlideStage, 3> kDragonGlideStages = {{
    {.skill = SkillId::kCommonStage3Dragon, .vehicle_id = 1932193},
    {.skill = SkillId::kCommonStage2Dragon, .vehicle_id = 1932192},
    {.skill = SkillId::kCommonStage1Dragon, .vehicle_id = 1932191},
}};

[[nodiscard]] bool InNoDragonField(const user::User& user) {
  const field::Field* field = user.field();
  return field != nullptr &&
         field->field_template().field_type() == constants::kFieldTypeNoDragon;
}

[[nodiscard]] int32_t GetDragonGlideVehicle(const user::User& user) {
  for (const DragonGlideStage& stage : kDragonGlideStages) {
    if (user.skills().GetLearnedSkill(SkillIdValue(stage.skill)).learned()) {
      return stage.vehicle_id;
    }
  }
  return 0;
}

// Keeps a dragon already out, so a job change keeps its last CP 512 spot
void PlaceDragon(user::User& user) {
  if (HasDragon(user) && !user.companion().placed()) {
    user.companion().PlaceCompanion(constants::kMirNpcTemplateId);
  }
}

}  // namespace

int32_t GetDragonIdx(const int32_t job) {
  if (job == job::JobId(job::Job::kEvan)) {
    return kHatchedDragonIdx;
  }
  if (job >= job::JobId(job::Job::kEvan2) &&
      job <= job::JobId(job::Job::kEvan10)) {
    return job - job::JobId(job::Job::kEvan2) + kFirstAdvancedDragonIdx;
  }
  return kNoDragonIdx;
}

bool HasDragon(const user::User& user) {
  return user.field() != nullptr && GetDragonIdx(JobOf(user)) >= 0 &&
         !InNoDragonField(user);
}

std::optional<std::string_view> CheckDragonGlide(
    const user::User& user, const constants::DragonGlideMode mode,
    const int32_t vehicle_id) {
  const field::Field* field = user.field();
  if (field == nullptr || !user.companion().placed() ||
      !job::IsEvanJob(JobOf(user))) {
    return "no dragon out";
  }
  const bool gliding = user.remote_state().evan_dragon_glide_riding != 0;
  if (mode == constants::DragonGlideMode::kEnd) {
    return gliding ? std::nullopt
                   : std::optional<std::string_view>("not gliding");
  }
  if (gliding) {
    return "already gliding";
  }
  const wz::FieldTemplate& data = field->field_template();
  if ((static_cast<uint32_t>(data.field_limit()) &
       constants::kFieldOptRocketBoosterLimit) != 0 &&
      data.field_type() != constants::kDragonGlideLimitExemptFieldType) {
    return "the field limits rocket boosters";
  }
  const int32_t expected = GetDragonGlideVehicle(user);
  if (expected == 0) {
    return "no dragon stage skill learned";
  }
  if (vehicle_id != expected) {
    return "not the vehicle of the highest stage learned";
  }
  return std::nullopt;
}

LONEMS_JOB_EVENT(JobScope::Predicate(&job::IsEvanJob), JobEvent::kEnterField) {
  PlaceDragon(user);
}

// The client never changes a dragon's job, so a new LP 499 replaces it
LONEMS_JOB_EVENT(JobScope::Predicate(&job::IsEvanJob), JobEvent::kJobChanged) {
  if (!HasDragon(user)) {
    return;
  }
  PlaceDragon(user);
  user.field()->BroadcastRemoteView(user);
}

LONEMS_JOB_REMOTE_VIEW(JobScope::Predicate(&job::IsEvanJob)) {
  const std::optional<companion::Companion>& dragon =
      owner.companion().placed();
  const int32_t job_id = JobOf(owner);
  if (view != job::RemoteView::kEnter || !dragon || GetDragonIdx(job_id) < 0) {
    return;
  }
  out.Add(net::packets::dragon::DragonEnterField(owner.character_id(), *dragon,
                                                 static_cast<int16_t>(job_id)));
}

// DoActiveSkill 0x154CF24 refuses every skill of an Evan in CField_NoDragon
LONEMS_JOB_SKILL_GATE(JobScope::Predicate(&job::IsEvanJob)) {
  if (!InNoDragonField(user)) {
    return std::nullopt;
  }
  return "an Evan uses no skill in a field of type 28";
}

}  // namespace lonems::game::skill
