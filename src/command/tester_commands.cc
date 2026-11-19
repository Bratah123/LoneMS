#include <asio/post.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "command/command.h"
#include "game/android/android.h"
#include "game/android/android_info.h"
#include "game/boss/boss_entry.h"
#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/character/core_aura/core_aura.h"
#include "game/character/timed_record.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/constants/boss_entry_constants.h"
#include "game/constants/core_aura_constants.h"
#include "game/constants/timed_record_constants.h"
#include "game/field/dojang/dojang.h"
#include "game/field/field.h"
#include "game/field/pool/rune_stone_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/inventory/inventory.h"
#include "game/item/ex_grade_option.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "game/monster_book/monster_book.h"
#include "game/rune_stone/rune_stone.h"
#include "game/skill/nova/a_burster/a_burster.h"
#include "game/skill/skill_event.h"
#include "game/skill/zero/zero.h"
#include "game/stat/basic_stat.h"
#include "game/stat/secondary_stat.h"
#include "net/packets/user/user_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "user/world_notifier.h"
#include "util/ascii.h"
#include "util/rng.h"
#include "util/time.h"
#include "world/friends/friend_service.h"
#include "world/trunk/trunk.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/monster_book_info.h"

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

LONEMS_COMMAND("friends", kTester, "[name]",
               "Lists what the friend service holds for you or a character.") {
  world::friends::FriendService* friends = context.server().friend_service();
  if (friends == nullptr) {
    context.Reply("Friends are off on this channel.");
    return;
  }
  const std::span<const std::string_view> args = context.args();
  friends->Describe(
      context.user().character_id(),
      args.empty() ? std::string() : std::string(args[0]),
      [&context = context.server().game_context(),
       weak = context.user().weak_from_this()](std::vector<std::string> lines) {
        asio::post(context, [weak, lines = std::move(lines)] {
          const std::shared_ptr<user::User> user = weak.lock();
          if (user == nullptr || user->state() == user::UserState::kDetached) {
            return;
          }
          const auto reply = [&](const std::string_view text) {
            user->socket().SendPacket(net::packets::user::UserChatMsg(
                net::packets::user::ChatLogType::kSystem, text));
          };
          if (lines.empty()) {
            reply("No such online character.");
          }
          for (const std::string& line : lines) {
            reply(line);
          }
        });
      });
}

LONEMS_COMMAND("recharge", kTester, "",
               "Recharges every Angelic Buster on/off skill without a roll.") {
  user::User& user = context.user();
  if (!game::job::IsAngelicBursterJob(
          user.character_data().character_stat().job)) {
    context.Reply("Only an Angelic Buster has a Soul Battery.");
    return;
  }
  game::skill::ResetOnState(user);
  context.Reply("Soul Battery recharged.");
}

LONEMS_COMMAND("pos", kTester, "", "Shows your field and position.") {
  const user::User& user = context.user();
  const user::FieldPosition& position = user.position();
  const game::field::Field* field = user.field();
  context.Reply("Field {} at ({}, {}), foothold {}.",
                field == nullptr ? 0 : field->field_id(), position.x,
                position.y, position.foothold);
}

LONEMS_COMMAND(
    "android", kTester, "",
    "Shows your worn android, its heart and look, and why it hides.") {
  const user::User& user = context.user();
  const game::item::ItemSlotEquip* worn =
      game::android::FindWornAndroid(user.character_data());
  if (worn == nullptr) {
    context.Reply("No android item at the android slot (-53).");
    return;
  }
  const game::android::AndroidInfo& look = worn->android;
  context.Reply(
      "Android {} sn {}, template {}: skin {}, hair {}, face {}, "
      "name '{}'.",
      worn->base.item_id, worn->sn,
      game::android::GetAndroidTemplateId(worn->base.item_id), look.skin,
      look.HairId(), look.FaceId(), look.name);
  const std::optional<game::android::ShownAndroid> shown =
      game::android::FindShownAndroid(user.character_data());
  if (!shown) {
    context.Reply(
        "Not shown: no paired heart at -54 (grade, androidKey) or no "
        "Etc.wz template.");
    return;
  }
  const std::optional<game::android::Android>& android = user.android();
  if (!android) {
    context.Reply("Shown by the rules, but no LP 502 was sent this field.");
    return;
  }
  context.Reply("Shown at ({}, {}), foothold {}, item sn {}.", android->place.x,
                android->place.y, android->place.foothold, android->item_sn);
}

LONEMS_COMMAND(
    "coreaura", kTester, "[roll <grade> [variation] | expire | rank <rank>]",
    "Shows the Core Aura, rerolls it, expires it or sets its rank.") {
  user::User& user = context.user();
  const std::span<const std::string_view> args = context.args();
  const game::character::CoreAura& aura = user.character_data().ex().core_aura;
  const auto show = [&context](const game::character::CoreAura& shown) {
    context.Reply(
        "Core Aura rank {}, cap {}: PAD {} DEX {} LUK {} MAD {} INT {} STR {}, "
        "{} s left, locked {}.",
        shown.level, shown.stat_max, shown.pad, shown.dex, shown.luk, shown.mad,
        shown.int_, shown.str,
        (shown.date_expire - util::NowUnixMillis()) / util::kMillisPerSecond,
        shown.expire_extended);
  };
  if (args.empty()) {
    show(aura);
    return;
  }
  util::Rng* rng = user.field() != nullptr ? user.field()->rng() : nullptr;
  const int64_t now = util::NowUnixMillis();
  game::character::CoreAura changed = aura;
  if (args[0] == "roll" && (args.size() == 2 || args.size() == 3) &&
      rng != nullptr) {
    const std::optional<int32_t> grade = ParseNumber<int32_t>(args[1]);
    const std::optional<int32_t> variation =
        args.size() == 3 ? ParseNumber<int32_t>(args[2]) : grade;
    if (!grade || !variation) {
      context.Reply("Usage: !coreaura roll <grade> [variation].");
      return;
    }
    const auto rolled = game::character::PlanCoreAuraReconfigure(
        aura, user.character_data().character_stat().level,
        game::character::IsJettFullCoreWorn(user.character_data()),
        {.grade = *grade, .level_variation = *variation}, now, *rng);
    if (!rolled) {
      context.Reply("Refused: {}.",
                    game::character::CoreAuraErrorName(rolled.error()));
      return;
    }
    changed = *rolled;
  } else if (args[0] == "expire" && args.size() == 1) {
    changed.date_expire = now;
  } else if (args[0] == "rank" && args.size() == 2) {
    const std::optional<int32_t> rank = ParseNumber<int32_t>(args[1]);
    if (!rank || *rank < 0 || *rank > game::constants::kCoreAuraMaxRank) {
      context.Reply("Usage: !coreaura rank <0-{}>.",
                    game::constants::kCoreAuraMaxRank);
      return;
    }
    changed.level = *rank;
    changed.stat_max = game::character::GetCoreAuraStatCap(*rank);
  } else {
    context.Reply(
        "Usage: !coreaura [roll <grade> [variation] | expire | rank <rank>].");
    return;
  }
  user.SetCoreAura(changed, true);
  show(changed);
}

LONEMS_COMMAND("honor", kTester, "<amount>",
               "Gains (or loses) Honor EXP, raising the Honor Level.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> amount =
      args.size() == 1 ? ParseNumber<int32_t>(args[0]) : std::nullopt;
  if (!amount || !context.user().IncHonorExp(*amount)) {
    context.Reply("Usage: !honor <amount>, not 0.");
    return;
  }
  const game::character::CharacterDataEx& ex =
      context.user().character_data().ex();
  context.Reply("Honor EXP {}, Honor Level {} ({} earned).", ex.honor_exp,
                ex.honor_level, ex.honor_exp_earned);
}

LONEMS_COMMAND("damageskin", kTester, "[skin]",
               "Shows or sets the damage skin (QR 7291), with no item.") {
  const std::span<const std::string_view> args = context.args();
  user::User& user = context.user();
  if (args.empty()) {
    context.Reply("Damage skin {}, QR 7291 \"{}\".", user.active_damage_skin(),
                  user.character_data().GetQuest(user::kDamageSkinQuestId));
    return;
  }
  const std::optional<int32_t> skin =
      args.size() == 1 ? ParseNumber<int32_t>(args[0]) : std::nullopt;
  if (!skin) {
    context.Reply("Usage: !damageskin [skin]");
    return;
  }
  context.Reply("Damage skin {}: {}.", *skin,
                user::DamageSkinChangeName(user.SetDamageSkin(*skin)));
}

LONEMS_COMMAND("wp", kTester, "<amount>", "Gains (or loses) Zero WP.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> amount =
      args.size() == 1 ? ParseNumber<int32_t>(args[0]) : std::nullopt;
  if (!amount || !context.user().IncWp(*amount)) {
    context.Reply("Usage: !wp <amount>, keeping WP at 0 or more.");
    return;
  }
  context.Reply("WP {}.", context.user().character_data().character_stat().wp);
}

LONEMS_COMMAND("zerotag", kTester, "",
               "Switches the Zero's form on the server and in the field.") {
  user::User& user = context.user();
  if (!game::skill::SwapZeroForm(user)) {
    context.Reply("Only a living Zero can tag.");
    return;
  }
  context.Reply("{} is now the main form.",
                game::skill::IsZeroBetaMain(user) ? "Beta" : "Alpha");
}

LONEMS_COMMAND("ability", kTester, "<pos> <skill> <level> <grade> | clear",
               "Sets one inner ability line (grade 0-3), or clears them.") {
  user::User& user = context.user();
  const std::span<const std::string_view> args = context.args();
  if (args.size() == 1 && args[0] == "clear") {
    user.ClearCharacterPotentialLines();
    context.Reply("Inner abilities cleared.");
    return;
  }
  const std::optional<uint8_t> pos =
      args.size() == 4 ? ParseNumber<uint8_t>(args[0]) : std::nullopt;
  const std::optional<int32_t> skill =
      args.size() == 4 ? ParseNumber<int32_t>(args[1]) : std::nullopt;
  const std::optional<uint8_t> level =
      args.size() == 4 ? ParseNumber<uint8_t>(args[2]) : std::nullopt;
  const std::optional<uint8_t> grade =
      args.size() == 4 ? ParseNumber<uint8_t>(args[3]) : std::nullopt;
  if (!pos || !skill || !level || !grade ||
      !user.SetCharacterPotentialLine({.pos = *pos,
                                       .skill_id = *skill,
                                       .skill_level = *level,
                                       .grade = *grade})) {
    context.Reply(
        "Usage: !ability <pos 1-3, no gap> <70000000-70000062> <level> "
        "<grade 0-3> | clear");
    return;
  }
  context.Reply("Inner ability {} set to {} level {} grade {}.", *pos, *skill,
                *level, *grade);
}

LONEMS_COMMAND("resetcooltimes", kTester, "",
               "Ends every skill cooltime you have running.") {
  const size_t count =
      context.user().ResetSkillCooltimes(std::chrono::steady_clock::now(), 0);
  context.Reply("Ended {} skill cooltimes.", count);
}

LONEMS_COMMAND("familiars", kTester, "",
               "Lists your familiars, with fatigue after the heal.") {
  user::User& user = context.user();
  const std::optional<game::familiar::Familiar>& summoned =
      user.summoned_familiar();
  context.Reply("{} familiars, summoned {}.",
                user.character_data().records().familiars.size(),
                summoned ? summoned->familiar_id : 0);
  const size_t count = user.character_data().records().familiars.size();
  for (size_t index = 0; index < count; ++index) {
    const uint32_t id =
        user.character_data().records().familiars[index].familiar_id;
    user.RefreshFamiliarFatigue(id);
    const game::character::FamiliarRecord* record = user.FindFamiliarRecord(id);
    context.Reply("{} '{}' orbs {} fatigue {} expires {}", id,
                  record->name.view(), record->vitality, record->fatigue,
                  record->date_expire);
  }
}

LONEMS_COMMAND("trunk", kTester, "", "Shows your open trunk's state.") {
  const user::User& user = context.user();
  const world::trunk::Trunk* trunk = user.trunk();
  if (trunk == nullptr) {
    context.Reply("No trunk is loaded. Open one at a storage NPC.");
    return;
  }
  context.Reply("Trunk: {} items, {} mesos, {} slots, open {}, dirty {}, {}",
                trunk->item_count(), trunk->money(), trunk->slot_count(),
                user.trunk_open(), user.trunk_dirty(),
                user.trunk_move_in_flight() ? "move in flight" : "no move");
}

LONEMS_COMMAND("flame", kTester, "<equip position>",
               "Shows the rebirth flame lines of an equip (negative worn).") {
  const std::optional<int16_t> position =
      context.args().size() == 1 ? ParseNumber<int16_t>(context.args()[0])
                                 : std::nullopt;
  const game::inventory::InventoryItem* slot =
      position ? context.user()
                     .character_data()
                     .inventory(game::inventory::InventoryType::kEquip)
                     .Find(*position)
               : nullptr;
  const auto* equip = slot != nullptr
                          ? std::get_if<game::item::ItemSlotEquip>(&slot->item)
                          : nullptr;
  const wz::ItemTemplate* equip_item =
      equip != nullptr ? wz::ItemInfo::Get().GetItem(equip->base.item_id)
                       : nullptr;
  if (equip_item == nullptr) {
    context.Reply("Usage: {}flame <equip position>", kCommandPrefix);
    return;
  }
  const int64_t value = equip->item.ex_grade_option;
  const std::optional<game::item::ExGradeLines> lines =
      game::item::DecodeExGradeOption(value);
  if (!lines) {
    context.Reply("{}: flame lines {} do not decode.", equip->base.item_id,
                  value);
    return;
  }
  if (lines->count == 0) {
    context.Reply("{}: no flame.", equip->base.item_id);
    return;
  }
  context.Reply("{}: flame lines {} (level {}).", equip->base.item_id, value,
                equip_item->req_level());
  for (const game::item::ExGradeLine& line : lines->all()) {
    context.Reply("  {} tier {}: +{}",
                  game::item::ExGradeOptionTypeName(line.type), line.tier,
                  game::item::GetExGradeLineValue(line, *equip_item));
  }
}

LONEMS_COMMAND("codex", kTester, "", "Shows your Crusader Codex state.") {
  const game::character::CharacterData& character =
      context.user().character_data();
  const wz::MonsterBookInfo& book = wz::MonsterBookInfo::Get();
  const int32_t score =
      game::monster_book::CalculateCompletedSetScore(character);
  const wz::MonsterBookGeneralStats* tier = book.GetGeneralStats(score);
  size_t completed = 0;
  for (const wz::MonsterBookSet& set : book.sets()) {
    completed += game::monster_book::IsSetComplete(character, set) ? 1 : 0;
  }
  context.Reply("{} of {} cards, {} of {} sets, score {}.",
                character.records().monster_book_cards.size(),
                book.cards().size(), completed, book.sets().size(), score);
  context.Reply("Tier +{}, selected set {}, medal bits {}.",
                tier != nullptr ? tier->inc_str : 0,
                character.ex().monster_book_selected_set_id,
                game::monster_book::GetGrantedMedalBits(character));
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
      game::skill::GetDragonFury(target->client_calc_damage_values().applied()),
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
  if (window.damage_shown) {
    context.Reply("Damage {} ~ {}", window.damage_min, window.damage_max);
  } else {
    context.Reply("Damage: none (no weapon type)");
  }
  context.Reply("Critical rate {}%", game::combat::GetCriticalProb(
                                         target->character_data(), secondary,
                                         psd, target->temporary_stats(),
                                         target->additional_item_effect()));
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
}

LONEMS_COMMAND("mobai", kTester, "[object id]",
               "Shows the AI, pending skill and cooldowns of a mob.") {
  game::field::Field* field = context.user().field();
  if (field == nullptr) {
    return;
  }
  const std::span<const std::string_view> args = context.args();
  const game::mob::Mob* mob = nullptr;
  if (!args.empty()) {
    const std::optional<uint32_t> id = ParseNumber<uint32_t>(args[0]);
    mob = id.has_value() ? field->mob_pool().Find(*id) : nullptr;
  } else {
    int64_t best = std::numeric_limits<int64_t>::max();
    const user::FieldPosition& at = context.user().position();
    for (const game::mob::Mob& candidate : field->mob_pool().mobs()) {
      const int64_t dx = int64_t{candidate.x()} - at.x;
      const int64_t dy = int64_t{candidate.y()} - at.y;
      if ((dx * dx) + (dy * dy) < best) {
        best = (dx * dx) + (dy * dy);
        mob = &candidate;
      }
    }
  }
  if (mob == nullptr) {
    context.Reply("No such mob in this field.");
    return;
  }
  const game::mob::MobBehavior* behavior = mob->behavior();
  const auto now = game::mob::MobStatClock::now();
  const auto seconds_until =
      [now](const game::mob::MobStatClock::time_point at) {
        return std::chrono::duration<double>(at - now).count();
      };
  context.Reply(
      ReplyStyle::kTitle, "Mob {} ({}): {}", mob->object_id(),
      mob->template_id(),
      behavior == nullptr ? std::string_view("WZ") : behavior->name());
  context.Reply("HP {} / {} ({}%), MP {} / {}, controller {}", mob->hp(),
                mob->max_hp(), mob->hp_percent(), mob->mp(),
                mob->mob_template().max_mp(), mob->controller());
  const game::mob::MobSkillState& state = mob->skill_state();
  if (const std::optional<game::mob::MobSkillCommand>& pending =
          state.pending();
      pending.has_value()) {
    context.Reply("Pending: slot {} skill {} level {}{}{}", pending->slot.index,
                  pending->slot.skill, pending->slot.level,
                  pending->forced ? ", forced" : "",
                  pending->sent() ? ", sent" : "");
  } else {
    context.Reply("Pending: none");
  }
  if (behavior != nullptr) {
    std::string thresholds;
    const std::span<const uint8_t> declared = behavior->hp_thresholds();
    for (size_t index = 0; index < declared.size(); ++index) {
      thresholds += std::format(" {}{}", declared[index],
                                state.threshold_passed(index) ? "*" : "");
    }
    const bool waking =
        behavior->wake_at() != game::mob::MobStatClock::time_point::max();
    context.Reply(
        "Thresholds:{} wake {}", thresholds.empty() ? " none" : thresholds,
        waking ? std::format("in {:.1f} s", seconds_until(behavior->wake_at()))
               : std::string("none"));
  }
  const std::span<const wz::MobSkillInfo> skills = mob->mob_template().skills();
  for (size_t index = 0; index < skills.size(); ++index) {
    const std::optional<game::mob::MobSkillSlot> slot =
        game::mob::MakeMobSkillSlot(mob->mob_template(), index);
    if (!slot.has_value()) {
      context.Reply(ReplyStyle::kNote,
                    "Slot {}: {} level {}, not commanded ({})", index,
                    skills[index].skill, skills[index].level,
                    game::mob::MobSkillFamilyName(
                        game::mob::GetMobSkillFamily(skills[index].skill)));
      continue;
    }
    const double cooling = seconds_until(state.next_use(index));
    context.Reply("Slot {}: {} level {}, {}, used {}", index, slot->skill,
                  slot->level,
                  cooling > 0 ? std::format("cooling {:.1f} s", cooling)
                              : std::string("ready"),
                  state.uses(index));
  }
}

LONEMS_COMMAND("zeroweapon", kTester, "<tier 0-7>",
               "Wears a fresh Lazuli and Lapis pair of the tier (Zero only).") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> tier =
      args.size() == 1 ? ParseNumber<int32_t>(args[0]) : std::nullopt;
  if (!tier || !context.user().SetZeroWeaponTier(*tier)) {
    context.Reply(
        "Usage: !zeroweapon <tier 0-7>, as a Zero with -10 / -11 free or Zero "
        "weapons.");
    return;
  }
  context.Reply("Zero weapons now tier {}.", *tier);
}

LONEMS_COMMAND("rune", kTester, "[info | spawn [0-3] | clear | reset]",
               "Shows this field's rune, spawns one at you, clears it or "
               "resets your rune cooldown.") {
  user::User& user = context.user();
  game::field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  game::field::RuneStonePool& pool = field->rune_stone_pool();
  const std::span<const std::string_view> args = context.args();
  const auto now = std::chrono::steady_clock::now();
  const game::rune_stone::RuneStonePrompt* held = pool.prompt();
  const uint32_t holder_id = held == nullptr ? 0 : held->character_id;
  const auto end_prompt = [&] {
    if (user::User* holder = field->user_pool().Find(holder_id)) {
      holder->OnRuneStonePromptExpired(now);
    }
  };
  if (args.empty() || (args.size() == 1 && args[0] == "info")) {
    const game::rune_stone::RuneStone* stone = pool.stone();
    const game::rune_stone::RuneStonePrompt* prompt = pool.prompt();
    context.Reply("Runes {} here, mob level {}.",
                  pool.enabled() ? "spawn" : "do not spawn", pool.mob_level());
    if (stone != nullptr) {
      context.Reply("Stone: {} at ({}, {}), held by {}.",
                    game::rune_stone::RuneStoneTypeName(stone->type), stone->x,
                    stone->y, prompt == nullptr ? 0 : prompt->character_id);
    } else if (const auto next = pool.next_spawn()) {
      context.Reply(
          "No stone. Next in {} s.",
          std::chrono::duration_cast<std::chrono::seconds>(*next - now)
              .count());
    } else {
      context.Reply("No stone and none due.");
    }
    context.Reply("Your wait: {} s.",
                  std::chrono::duration_cast<std::chrono::seconds>(
                      user.GetRuneStoneWait(now))
                      .count());
    return;
  }
  if (args[0] == "reset" && args.size() == 1) {
    user.ResetRuneStoneWait();
    context.Reply("Rune cooldown cleared.");
    return;
  }
  if (args[0] == "clear" && args.size() == 1) {
    const bool removed = pool.Remove(game::rune_stone::kNoRuneStoneLiberator,
                                     now, field->user_pool(), field->rng());
    end_prompt();
    context.Reply(removed ? "Rune cleared." : "No rune here.");
    return;
  }
  const std::optional<int32_t> type =
      args.size() == 2 ? ParseNumber<int32_t>(args[1])
                       : std::optional<int32_t>{field->rng()->NextInt(
                             0, game::rune_stone::kRuneStoneTypeCount - 1)};
  const std::optional<game::field::FootholdPoint> floor =
      game::field::GetFootholdUnderneath(field->field_template(),
                                         user.position().x, user.position().y);
  if (args[0] != "spawn" || args.size() > 2 || !type ||
      !game::rune_stone::IsRuneStoneType(*type) || !floor) {
    context.Reply(
        "Usage: !rune [info | spawn [0-3] | clear | reset], on a floor.");
    return;
  }
  if (field->instance() != nullptr) {
    context.Reply("Runes are never placed in an instance.");
    return;
  }
  const game::rune_stone::RuneStone stone{
      .type = static_cast<game::rune_stone::RuneStoneType>(*type),
      .x = user.position().x,
      .y = floor->y,
      .flip = (user.position().move_action & 1) != 0};
  pool.Place(stone, field->user_pool());
  end_prompt();
  context.Reply("Spawned {} at ({}, {}).",
                game::rune_stone::RuneStoneTypeName(stone.type), stone.x,
                stone.y);
}

namespace {

constexpr int64_t kMaxTimedRecordCommandValue = 1'000'000'000;

std::string_view TimedRecordCommandPeriodName(
    const game::character::TimedRecordPeriod period) {
  return period == game::character::TimedRecordPeriod::kWeek ? "week" : "day";
}

std::optional<game::character::TimedRecordPeriod> ParseTimedRecordCommandPeriod(
    const std::string_view text) {
  if (text == "day") {
    return game::character::TimedRecordPeriod::kDay;
  }
  if (text == "week") {
    return game::character::TimedRecordPeriod::kWeek;
  }
  return std::nullopt;
}

}  // namespace

LONEMS_COMMAND("bossentry", kTester, "[info | reset [group]]",
               "Shows your boss entries, or clears every group or one.") {
  user::User& user = context.user();
  const std::span<const std::string_view> args = context.args();
  const auto now = std::chrono::system_clock::now();
  const game::boss::BossEntryInfo& info = game::boss::BossEntryInfo::Get();
  if (args.empty() || (args.size() == 1 && args[0] == "info")) {
    if (info.groups().empty()) {
      context.Reply("No boss entry groups are loaded.");
      return;
    }
    for (const game::boss::BossEntryGroup& group : info.groups()) {
      context.Reply("{} ({}) {}/{}, resets in {}.", group.name, group.key,
                    game::boss::BossEntriesUsed(user.character_data().records(),
                                                group, now),
                    group.limit,
                    game::boss::TimeUntilResetText(group.period, now));
    }
    return;
  }
  if (args[0] == "reset" && args.size() == 1) {
    user.ClearTimedRecords(game::constants::kBossEntryRecordPrefix);
    context.Reply("Every boss entry cleared.");
    return;
  }
  if (args[0] == "reset" && args.size() == 2) {
    const game::boss::BossEntryGroup* group =
        args[1].size() <= game::constants::kMaxBossEntryGroupKeyLength
            ? info.Find(args[1])
            : nullptr;
    if (group == nullptr) {
      context.Reply("No such boss entry group. !bossentry info lists them.");
      return;
    }
    if (!user.SetTimedRecord(group->record_key, group->period, 0, now)) {
      context.Reply("Could not clear {}.", group->name);
      return;
    }
    context.Reply("{} entries cleared.", group->name);
    return;
  }
  context.Reply("Usage: !bossentry [info | reset [group]]");
}

LONEMS_COMMAND("timedrecord", kTester,
               "[list | clear [prefix] | set <key> <day|week> <value>]",
               "Lists, clears or sets your timed records.") {
  user::User& user = context.user();
  const std::span<const std::string_view> args = context.args();
  const auto now = std::chrono::system_clock::now();
  if (args.empty() || (args.size() == 1 && args[0] == "list")) {
    size_t shown = 0;
    for (const game::character::TimedRecord& record :
         user.character_data().records().timed_records) {
      if (!game::character::IsValidTimedRecordPeriod(record.period_kind) ||
          !game::character::IsLiveTimedRecord(record, now)) {
        continue;
      }
      const auto period =
          static_cast<game::character::TimedRecordPeriod>(record.period_kind);
      context.Reply("{} ({}) = {}, resets in {}.", record.record_key.view(),
                    TimedRecordCommandPeriodName(period), record.value,
                    game::boss::TimeUntilResetText(period, now));
      ++shown;
    }
    if (shown == 0) {
      context.Reply("No live timed records.");
    }
    return;
  }
  if (args[0] == "clear" && args.size() <= 2) {
    const std::string_view prefix = args.size() == 2 ? args[1] : "";
    if (!prefix.empty() && !game::character::IsValidTimedRecordKey(prefix)) {
      context.Reply("A prefix is up to {} characters of a-z, 0-9, _ and .",
                    game::constants::kMaxTimedRecordKeyLength);
      return;
    }
    user.ClearTimedRecords(prefix);
    context.Reply(prefix.empty() ? "Every timed record cleared."
                                 : "Timed records under that prefix cleared.");
    return;
  }
  const std::optional<game::character::TimedRecordPeriod> period =
      args.size() == 4 ? ParseTimedRecordCommandPeriod(args[2]) : std::nullopt;
  const std::optional<int64_t> value =
      args.size() == 4 ? ParseNumber<int64_t>(args[3]) : std::nullopt;
  if (args[0] != "set" || args.size() != 4 ||
      !game::character::IsValidTimedRecordKey(args[1]) || !period || !value ||
      *value < -kMaxTimedRecordCommandValue ||
      *value > kMaxTimedRecordCommandValue) {
    context.Reply(
        "Usage: !timedrecord [list | clear [prefix] | set <key> <day|week> "
        "<value>], a key of a-z, 0-9, _ and ., a value within +-{}.",
        kMaxTimedRecordCommandValue);
    return;
  }
  if (!user.SetTimedRecord(args[1], *period, *value, now)) {
    context.Reply("Could not set {}.", args[1]);
    return;
  }
  context.Reply("{} ({}) = {}.", args[1], TimedRecordCommandPeriodName(*period),
                *value);
}

LONEMS_COMMAND(
    "dojang", kTester,
    "mode <normal|hard|ranked> | floor <n> | energy <n> | clear | week",
    "Starts or advances a Dojo run, or resets this world's rankings.") {
  const std::span<const std::string_view> args = context.args();
  user::User& user = context.user();
  if (args.size() == 1 && args.front() == "week") {
    if (user.world_notifier() == nullptr) {
      context.Reply("The ranking service is unavailable.");
      return;
    }
    user.world_notifier()->OnDojangWeekReset();
    context.Reply("Requested the weekly Dojo ranking reset.");
    return;
  }
  if (args.size() == 1 && args.front() == "clear") {
    context.Reply(game::field::ClearDojangFloor(user)
                      ? "Cleared the floor."
                      : "There is no active Dojo boss to clear.");
    return;
  }
  if (args.size() == 2 && args.front() == "mode") {
    if (const auto mode = game::field::ParseDojangMode(args[1])) {
      const auto refusal = game::field::EnterDojang(
          context.server().field_manager(), user, *mode, true);
      context.Reply(refusal.value_or("Entered the Dojo."));
      return;
    }
  }
  if (args.size() == 2 &&
      (args.front() == "floor" || args.front() == "energy")) {
    if (const auto value = ParseNumber<int32_t>(args[1])) {
      if (args.front() == "floor") {
        context.Reply(game::field::SetDojangFloor(user, *value)
                          ? "Moved to the requested Dojo floor."
                          : "Choose a floor in your active Dojo run.");
      } else {
        context.Reply(
            game::field::SetDojangEnergy(user, *value)
                ? "Set your Dojo energy."
                : "Choose energy from 0 to 10000 in an active Dojo run.");
      }
      return;
    }
  }
  context.Reply(
      "Usage: !dojang mode <normal|hard|ranked> | floor <n> | energy <n> | "
      "clear | week");
}

}  // namespace lonems::command
