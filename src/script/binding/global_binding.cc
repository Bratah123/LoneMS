#include <cstddef>
#include <cstdint>
#include <string_view>

#include "game/job/job.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "script/binding/binding.h"
#include "util/log.h"
#include "wz/mob_info.h"

namespace lonems::script {

namespace {

constexpr size_t kMaxLogLength = 1024;
// Above every v162 job id (Beast Tamer 11212), so the root sum cannot overflow
constexpr int32_t kMaxScriptJobId = 99'999;

[[nodiscard]] bool IsScriptJobId(const int32_t job) {
  return job >= 0 && job <= kMaxScriptJobId;
}

}  // namespace

LONEMS_SCRIPT_FUNCTION(log, "(message: string) -> ()") {
  const std::string_view message = args.CheckString(1);
  util::LogInfo("[Script] {}", message.substr(0, kMaxLogLength));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_FUNCTION(noviceSkillAsRace,
                       "(skillId: number, job: number) -> number") {
  const int32_t skill_id = args.CheckInt(1);
  const int32_t job = args.CheckInt(2);
  if (skill_id < 0 || skill_id >= game::skill::kSkillsPerRoot ||
      !IsScriptJobId(job)) {
    return args.Return(0);
  }
  return args.Return(game::skill::GetNoviceSkillAsRace(skill_id, job));
}

LONEMS_SCRIPT_FUNCTION(jobCategory, "(job: number) -> number") {
  const int32_t job = args.CheckInt(1);
  return args.Return(IsScriptJobId(job) ? game::job::GetJobCategory(job) : 0);
}

LONEMS_SCRIPT_FUNCTION(mobDropItemPeriod, "(templateId: number) -> number") {
  const int32_t template_id = args.CheckInt(1);
  const wz::MobTemplate* mob =
      template_id > 0 ? wz::MobInfo::Get().GetMobTemplate(template_id)
                      : nullptr;
  return args.Return(mob != nullptr ? mob->drop_item_period() : 0);
}

}  // namespace lonems::script
