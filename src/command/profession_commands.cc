#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

#include "command/command.h"
#include "game/constants/profession/profession_constants.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/pool/reactor_pool.h"
#include "game/job/job.h"
#include "game/profession/gather.h"
#include "game/profession/profession.h"
#include "user/profession/user_profession.h"
#include "user/user.h"
#include "util/rng.h"

namespace lonems::command {

LONEMS_COMMAND("profession", kTester, "<skill id> <level> [proficiency]",
               "Sets a profession's level and mastery, level 0 forgets it.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> skill_id = args.size() == 2 || args.size() == 3
                                              ? ParseNumber<int32_t>(args[0])
                                              : std::nullopt;
  const std::optional<int32_t> level =
      skill_id ? ParseNumber<int32_t>(args[1]) : std::nullopt;
  const std::optional<int32_t> proficiency =
      args.size() == 3 ? ParseNumber<int32_t>(args[2]) : std::optional(0);
  const int32_t max_level =
      skill_id ? game::profession::GetMaxMakingSkillLevel(*skill_id) : 0;
  if (!level || !proficiency || max_level == 0 || *level < 0 ||
      *level > max_level || *proficiency < 0) {
    context.Reply("Usage: {}profession <9200xxxx-9204xxxx> <0-12> [mastery]",
                  kCommandPrefix);
    return;
  }
  user::User& user = context.user();
  if (*level == 0) {
    if (const std::optional<game::profession::ProfessionRefusal> refusal =
            user.profession().ForgetProfession(*skill_id)) {
      context.Reply("{}", game::profession::ProfessionRefusalText(*refusal));
      return;
    }
    context.Reply("Profession {} forgotten.", *skill_id);
    return;
  }
  const int32_t max_proficiency =
      game::profession::GetMaxProficiency(*skill_id, *level);
  const int32_t mastery = max_proficiency > 0
                              ? std::min(*proficiency, max_proficiency)
                              : *proficiency;
  static_cast<void>(user.profession().SetMakingSkill(
      *skill_id, {.level = *level, .proficiency = mastery}));
  context.Reply("Profession {} set to level {}, mastery {} / {}.", *skill_id,
                *level, mastery, max_proficiency);
}

LONEMS_COMMAND("fatigue", kTester, "<0-200>", "Sets your profession fatigue.") {
  const std::optional<int32_t> fatigue =
      context.args().size() == 1 ? ParseNumber<int32_t>(context.args()[0])
                                 : std::nullopt;
  if (!fatigue || *fatigue < 0 ||
      *fatigue > game::constants::profession::kMaxFatigue) {
    context.Reply("Usage: {}fatigue <0-{}>", kCommandPrefix,
                  game::constants::profession::kMaxFatigue);
    return;
  }
  context.user().profession().SetFatigue(*fatigue);
  context.Reply("Fatigue set to {}.", *fatigue);
}

LONEMS_COMMAND("recipe", kTester, "<recipe id> [uses]",
               "Sets a recipe's uses left, unlimited by default.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> recipe_id = args.size() == 1 || args.size() == 2
                                               ? ParseNumber<int32_t>(args[0])
                                               : std::nullopt;
  const std::optional<int32_t> uses =
      args.size() == 2 ? ParseNumber<int32_t>(args[1])
                       : std::optional(std::numeric_limits<int32_t>::max());
  if (!recipe_id || !uses || !game::job::IsMakingSkillRecipe(*recipe_id) ||
      !context.user().profession().SetRecipeRecord(*recipe_id, *uses, 0,
                                                   false)) {
    context.Reply("Usage: {}recipe <92xxyyyy> [uses]", kCommandPrefix);
    return;
  }
  context.Reply("Recipe {} set to {} uses.", *recipe_id, *uses);
}

LONEMS_COMMAND("raregather", kTester, "[info | spawn [reactor id]]",
               "Shows this field's rare herb or vein, or spawns one at you.") {
  namespace c = game::constants::profession;
  user::User& user = context.user();
  game::field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr) {
    return;
  }
  game::field::ReactorPool& pool = field->reactor_pool();
  const std::span<const std::string_view> args = context.args();
  if (args.empty() || (args.size() == 1 && args[0] == "info")) {
    const std::optional<game::profession::RareGatherField>& checked =
        pool.rare_gather_field();
    if (!checked) {
      context.Reply("This field has not been checked yet.");
      return;
    }
    context.Reply("Rare herbs and veins {} here, lowest mob level {}.",
                  checked->enabled ? "spawn" : "do not spawn",
                  checked->mob_level);
    if (const game::field::Reactor* reactor = pool.rare_gather()) {
      context.Reply("Reactor {} at ({}, {}).",
                    reactor->reactor_template->template_id(), reactor->x,
                    reactor->y);
    } else if (const auto next = pool.next_rare_gather()) {
      context.Reply("None. Next in {} s.",
                    std::chrono::duration_cast<std::chrono::seconds>(
                        *next - game::field::FieldClock::now())
                        .count());
    } else {
      context.Reply("None and none due.");
    }
    return;
  }
  const std::optional<int32_t> template_id =
      args.size() == 2 ? ParseNumber<int32_t>(args[1])
                       : std::optional(game::profession::RollRareGatherReactor(
                             c::kMysteriousGatherMinMobLevel, *field->rng()));
  const bool known =
      template_id && std::ranges::any_of(
                         c::kRareGatherReactors,
                         [id = *template_id](const c::RareGatherReactor& rare) {
                           return rare.template_id == id;
                         });
  const std::optional<game::field::FootholdPoint> floor =
      game::field::GetFootholdUnderneath(field->field_template(),
                                         user.position().x, user.position().y);
  if (args[0] != "spawn" || args.size() > 2 || !known || !floor) {
    context.Reply(
        "Usage: {}raregather [info | spawn [100011-100013 | 200011-200013]], "
        "on a floor.",
        kCommandPrefix);
    return;
  }
  if (pool.SpawnRareGather(
          *template_id, user.position().x, static_cast<int16_t>(floor->y),
          (user.position().move_action & 1) != 0, field->user_pool()) == 0) {
    context.Reply("A rare herb or vein is already here, or the cap is full.");
    return;
  }
  context.Reply("Spawned reactor {} at ({}, {}).", *template_id,
                user.position().x, floor->y);
}

}  // namespace lonems::command
