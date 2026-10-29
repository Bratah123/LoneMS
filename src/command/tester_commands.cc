#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>

#include "command/command.h"
#include "game/character/character_stat.h"
#include "game/field/field.h"
#include "game/field/pool/user_pool.h"
#include "game/skill/skill_event.h"
#include "game/stat/basic_stat.h"
#include "game/stat/secondary_stat.h"
#include "user/user.h"
#include "util/ascii.h"

namespace lonems::command {

namespace {

const user::User* FindInField(const user::User& self,
                              const std::string_view name) {
  const game::field::Field* field = self.field();
  if (field == nullptr) {
    return nullptr;
  }
  for (const user::User* other : field->user_pool().users()) {
    if (util::EqualsIgnoreCase(
            other->character_data().character_stat().character_name, name)) {
      return other;
    }
  }
  return nullptr;
}

}  // namespace

LONEMS_COMMAND("pos", kTester, "", "Shows your field and position.") {
  const user::User& user = context.user();
  const user::FieldPosition& position = user.position();
  const game::field::Field* field = user.field();
  context.Reply("Field {} at ({}, {}), foothold {}.",
                field == nullptr ? 0 : field->field_id(), position.x,
                position.y, position.foothold);
}

LONEMS_COMMAND("stats", kTester, "[name]",
               "Shows the stat window values the server computes.") {
  const std::span<const std::string_view> args = context.args();
  const user::User* target = &context.user();
  if (!args.empty()) {
    target = FindInField(context.user(), args[0]);
    if (target == nullptr) {
      context.Reply("No character named {} in this field.", args[0]);
      return;
    }
  }
  const game::character::CharacterStat& stat =
      target->character_data().character_stat();
  const game::stat::BasicStat& basic = target->basic_stat();
  const game::stat::SecondaryStat& secondary = target->secondary_stat();
  const game::stat::PassiveSkillData& psd = target->passive_skill_data();
  const game::field::Field* field = target->field();
  const game::stat::StatWindow window = game::stat::MakeStatWindow(
      target->character_data(), basic, secondary, psd, target->forced_stat(),
      target->temporary_stats(),
      field != nullptr ? &field->field_template() : nullptr);
  context.Reply("{} level {} job {} fame {}", stat.character_name, basic.level,
                basic.job, basic.pop);
  context.Reply("HP {} / {}  MP {} / {}", stat.hp, basic.mhp, stat.mp,
                basic.mmp);
  context.Reply("STR {} ({})  DEX {} ({})  INT {} ({})  LUK {} ({})  AP {}",
                basic.str, stat.str, basic.dex, stat.dex, basic.int_, stat.int_,
                basic.luk, stat.luk, stat.ap);
  context.Reply("PAD {}  MAD {}  PDD {}  MDD {}  (base {} {} {} {})",
                window.pad, window.mad, window.pdd, window.mdd, secondary.pad(),
                secondary.mad(), secondary.pdd(), secondary.mdd());
  context.Reply("ACC {} / {}  EVA {} / {}  Speed {}%  Jump {}%  Attack {}",
                window.acc, window.magic_acc, window.eva, window.magic_eva,
                window.speed, window.jump, window.attack_speed);
  context.Reply(
      "Traits: ambition {} insight {} willpower {} diligence {} "
      "empathy {} charm {}",
      basic.charisma, basic.insight, basic.will, basic.craft, basic.sense,
      basic.charm);
  context.Reply("Passive: mhpR {} mmpR {} padX {} madX {} cr {} damR {}",
                psd.mhp_r, psd.mmp_r, psd.pad_x, psd.mad_x, psd.cr, psd.dip_r);
}

LONEMS_COMMAND("skillevents", kTester, "[name]",
               "Lists the skill event hooks a character runs, in order.") {
  const std::span<const std::string_view> args = context.args();
  const user::User* target = &context.user();
  if (!args.empty()) {
    target = FindInField(context.user(), args[0]);
    if (target == nullptr) {
      context.Reply("No character named {} in this field.", args[0]);
      return;
    }
  }
  const game::skill::SkillEventSubscriptions& events = target->skill_events();
  context.Reply(ReplyStyle::kTitle, "{}: {} skill event hooks",
                target->character_data().character_stat().character_name,
                events.size());
  for (size_t index = 0; index < game::skill::kSkillEventCount; ++index) {
    const auto event = static_cast<game::skill::SkillEvent>(index);
    std::string line;
    for (const uint16_t hook : events.Get(event)) {
      line += std::format(" {}", game::skill::SkillEventHookSkill(hook));
    }
    if (!line.empty()) {
      context.Reply("{}:{}", game::skill::SkillEventName(event), line);
    }
  }
  std::string values;
  target->skill_values().ForEachSkill([&](const int32_t skill_id) {
    values += std::format(" {}={}/{}/{}", skill_id,
                          target->skill_values().Get(skill_id, 0),
                          target->skill_values().Get(skill_id, 1),
                          target->skill_values().Get(skill_id, 2));
  });
  if (!values.empty()) {
    context.Reply(ReplyStyle::kNote, "Values:{}", values);
  }
  if (events.overflowed()) {
    context.Reply(ReplyStyle::kNote, "Some hooks did not fit and do not run.");
  }
}
}  // namespace lonems::command
