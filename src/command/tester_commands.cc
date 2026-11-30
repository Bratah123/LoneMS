#include <algorithm>
#include <array>
#include <asio/post.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <limits>
#include <memory>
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
#include "game/anti_macro/anti_macro.h"
#include "game/boss/boss_entry.h"
#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/character/core_aura/core_aura.h"
#include "game/character/timed_record.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/constants/boss/boss_constants.h"
#include "game/constants/boss/boss_entry_constants.h"
#include "game/constants/character/anti_macro_constants.h"
#include "game/constants/character/core_aura_constants.h"
#include "game/constants/character/timed_record_constants.h"
#include "game/constants/instance/dojang_constants.h"
#include "game/constants/instance/monster_park_constants.h"
#include "game/constants/instance/party_quest_constants.h"
#include "game/constants/instance/the_seed_constants.h"
#include "game/constants/instance/visitor_constants.h"
#include "game/constants/profession/item_pot_constants.h"
#include "game/constants/profession/profession_constants.h"
#include "game/constants/quest/quest_entry_constants.h"
#include "game/constants/skill/combat_constants.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/dojang/dojang.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/instance_lives.h"
#include "game/field/monster_park/monster_park.h"
#include "game/field/party_quest/party_quest.h"
#include "game/field/party_quest/pq_entry.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/reactor_pool.h"
#include "game/field/pool/rune_stone_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/field/star_planet/star_planet_run.h"
#include "game/field/the_seed/the_seed.h"
#include "game/field/visitor/visitor.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/ex_grade_option.h"
#include "game/item/item_slot.h"
#include "game/item/lottery_item.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "game/mob/seperate_soul.h"
#include "game/monster_book/monster_book.h"
#include "game/profession/gather.h"
#include "game/profession/profession.h"
#include "game/quest/quest_demand.h"
#include "game/quest/quest_entry.h"
#include "game/rune_stone/rune_stone.h"
#include "game/shop/shop.h"
#include "game/skill/nova/a_burster/a_burster.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/skill/zero/zero.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/field/visitor_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/anti_macro_packet.h"
#include "net/packets/wvs_context/tower_rank_packet.h"
#include "script/script_engine.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "server/channel/star_planet_matching.h"
#include "user/anti_macro/user_anti_macro.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_android.h"
#include "user/companion/user_familiars.h"
#include "user/field/user_rune_stone.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/inventory/user_trunk.h"
#include "user/look/user_look.h"
#include "user/profession/user_profession.h"
#include "user/quest/user_quests.h"
#include "user/script/user_conversation.h"
#include "user/star_planet/user_star_planet.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_inner_ability.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "user/world_notifier.h"
#include "util/ascii.h"
#include "util/log.h"
#include "util/rng.h"
#include "util/time.h"
#include "world/channel.h"
#include "world/friends/friend_service.h"
#include "world/tower_rank/tower_rank.h"
#include "world/trunk/trunk.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/monster_book_info.h"
#include "wz/skill_info.h"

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
  const std::optional<game::android::Android>& android =
      user.android().placed();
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
  user.inner_ability().SetCoreAura(changed, true);
  show(changed);
}

LONEMS_COMMAND("honor", kTester, "<amount>",
               "Gains (or loses) Honor EXP, raising the Honor Level.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> amount =
      args.size() == 1 ? ParseNumber<int32_t>(args[0]) : std::nullopt;
  if (!amount || !context.user().inner_ability().IncHonorExp(*amount)) {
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
    context.Reply("Damage skin {}, QR 7291 \"{}\".",
                  user.look().active_damage_skin(),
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
                user::DamageSkinChangeName(user.look().SetDamageSkin(*skin)));
}

namespace {

constexpr int32_t kDamageCapCommandReason = game::skill::SkillIdValue(
    game::skill::SkillId::kMonsterBookSetMegaAdminBalloonPower);
constexpr int32_t kDamageCapCommandCap = 2'100'000'000;
constexpr int32_t kDamageCapCommandBonus =
    kDamageCapCommandCap - game::combat::kDefaultDamageOver;
constexpr int32_t kCriticalRateCommandReason = game::skill::SkillIdValue(
    game::skill::SkillId::kMonsterBookSetMoleKingPower);
constexpr int32_t kCriticalRateCommandBonus = 100;

int32_t LearnedSkillDamageOver(const game::character::CharacterData& character,
                               const int32_t skill_id) {
  const game::stat::LearnedSkill learned =
      game::stat::GetLearnedSkill(character, skill_id);
  return learned.learned() ? game::combat::DamageBranchContext::DamageOver(
                                 learned.entry, learned.data())
                           : 0;
}

int32_t HighestSkillDamageOver(
    const game::character::CharacterData& character) {
  int32_t highest = game::combat::kDefaultDamageOver;
  for (const game::character::SkillRecord& record :
       character.skill_records()) {
    highest =
        std::max(highest, LearnedSkillDamageOver(character, record.skill_id));
  }
  if (game::job::IsDSlayerJob(character.character_stat().job)) {
    highest += LearnedSkillDamageOver(
        character,
        game::skill::SkillIdValue(game::skill::SkillId::kDSlayer4BlueBlood));
  }
  return highest;
}

const game::stat::TemporaryStatEntry* FindCommandTemporaryStat(
    const user::User& user, const game::stat::CharacterTemporaryStat stat,
    const int32_t reason) {
  const std::span<const game::stat::TemporaryStatEntry> entries =
      user.buffs().temporary_stats().entries();
  const auto found = std::ranges::find_if(
      entries, [stat, reason](const game::stat::TemporaryStatEntry& entry) {
        return entry.stat == stat && entry.reason == reason;
      });
  return found == entries.end() ? nullptr : &*found;
}

}

LONEMS_COMMAND("damagecap", kTester, "",
               "Toggles a damage cap of at least 2.1B on every skill "
               "(IndieMaxDamageOver).") {
  if (!context.args().empty()) {
    context.Reply("Usage: !damagecap");
    return;
  }
  user::User& user = context.user();
  if (FindCommandTemporaryStat(
          user, game::stat::CharacterTemporaryStat::kIndieMaxDamageOver,
          kDamageCapCommandReason) != nullptr) {
    user.buffs().ResetTemporaryStat(kDamageCapCommandReason);
    context.Reply("Damage cap off.");
    return;
  }
  const std::array entries = {game::stat::TemporaryStatEntry{
      .stat = game::stat::CharacterTemporaryStat::kIndieMaxDamageOver,
      .value = kDamageCapCommandBonus,
      .reason = kDamageCapCommandReason,
      .expire = game::stat::TemporaryStatClock::time_point::max()}};
  user.buffs().SetTemporaryStat(entries);
  context.Reply("Damage cap on: +{} on every skill's own cap, so a {} cap "
                "skill caps at {}.",
                kDamageCapCommandBonus, game::combat::kDefaultDamageOver,
                kDamageCapCommandCap);
  const int64_t highest_cap =
      int64_t{HighestSkillDamageOver(user.character_data())} +
      kDamageCapCommandBonus;
  if (highest_cap > game::constants::kMaxDamageLine) {
    context.Reply(
        "Your highest-cap skill now caps at {}: a hit of that skill past {} "
        "turns negative in the client and the attack is refused.",
        highest_cap, game::constants::kMaxDamageLine);
  }
}

LONEMS_COMMAND("critrate", kTester, "",
               "Toggles a 100% critical rate on every attack (IndieCr).") {
  if (!context.args().empty()) {
    context.Reply("Usage: !critrate");
    return;
  }
  user::User& user = context.user();
  if (FindCommandTemporaryStat(user,
                               game::stat::CharacterTemporaryStat::kIndieCr,
                               kCriticalRateCommandReason) != nullptr) {
    user.buffs().ResetTemporaryStat(kCriticalRateCommandReason);
    context.Reply("Critical rate bonus off.");
    return;
  }
  const std::array entries = {game::stat::TemporaryStatEntry{
      .stat = game::stat::CharacterTemporaryStat::kIndieCr,
      .value = kCriticalRateCommandBonus,
      .reason = kCriticalRateCommandReason,
      .expire = game::stat::TemporaryStatClock::time_point::max()}};
  user.buffs().SetTemporaryStat(entries);
  context.Reply(
      "Critical rate bonus on: +{}% critical rate, so every attack whose "
      "skill does not set its own rate is a critical hit.",
      kCriticalRateCommandBonus);
}

LONEMS_COMMAND("god", kTester, "",
               "Toggles taking no HP loss, no mob diseases and no forced "
               "deaths.") {
  if (!context.args().empty()) {
    context.Reply("Usage: {}god", kCommandPrefix);
    return;
  }
  user::User& user = context.user();
  if (user.combat().invulnerable()) {
    user.combat().set_invulnerable(false);
    context.Reply("God mode off.");
    return;
  }
  if (user.dead()) {
    context.Reply("Revive first, then turn god mode on.");
    return;
  }
  std::vector<int32_t> disease_reasons;
  for (const game::stat::TemporaryStatEntry& entry :
       user.buffs().temporary_stats().entries()) {
    if (game::mob::IsMobDiseaseEntry(entry) &&
        !std::ranges::contains(disease_reasons, entry.reason)) {
      disease_reasons.push_back(entry.reason);
    }
  }
  for (const int32_t reason : disease_reasons) {
    user.buffs().ResetTemporaryStat(reason);
  }
  user.combat().set_invulnerable(true);
  user.stat().IncHp(user.stat().basic_stat().mhp);
  user.stat().IncMp(user.stat().basic_stat().mmp);
  context.Reply(
      "God mode on: hits, damage areas and one-kill skills take no HP, mob "
      "diseases are not applied, and HP and MP are refilled. It lasts until "
      "you turn it off or leave the channel.");
}

LONEMS_COMMAND("wp", kTester, "<amount>", "Gains (or loses) Zero WP.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> amount =
      args.size() == 1 ? ParseNumber<int32_t>(args[0]) : std::nullopt;
  if (!amount || !context.user().stat().IncWp(*amount)) {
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
    user.inner_ability().ClearCharacterPotentialLines();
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
      !user.inner_ability().SetCharacterPotentialLine({.pos = *pos,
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
  const size_t count = context.user().skills().ResetSkillCooltimes(
      std::chrono::steady_clock::now(), 0);
  context.Reply("Ended {} skill cooltimes.", count);
}

LONEMS_COMMAND("familiars", kTester, "",
               "Lists your familiars, with fatigue after the heal.") {
  user::User& user = context.user();
  const std::optional<game::familiar::Familiar>& summoned =
      user.familiars().summoned_familiar();
  context.Reply("{} familiars, summoned {}.",
                user.character_data().records().familiars.size(),
                summoned ? summoned->familiar_id : 0);
  const size_t count = user.character_data().records().familiars.size();
  for (size_t index = 0; index < count; ++index) {
    const uint32_t id =
        user.character_data().records().familiars[index].familiar_id;
    user.familiars().RefreshFamiliarFatigue(id);
    const game::character::FamiliarRecord* record =
        user.familiars().FindFamiliarRecord(id);
    context.Reply("{} '{}' orbs {} fatigue {} expires {}", id,
                  record->name.view(), record->vitality, record->fatigue,
                  record->date_expire);
  }
}

LONEMS_COMMAND("trunk", kTester, "", "Shows your open trunk's state.") {
  const user::User& user = context.user();
  const world::trunk::Trunk* trunk = user.trunk().contents();
  if (trunk == nullptr) {
    context.Reply("No trunk is loaded. Open one at a storage NPC.");
    return;
  }
  context.Reply(
      "Trunk: {} items, {} mesos, {} slots, open {}, dirty {}, {}",
      trunk->item_count(), trunk->money(), trunk->slot_count(),
      user.trunk().trunk_open(), user.trunk().trunk_dirty(),
      user.trunk().trunk_move_in_flight() ? "move in flight" : "no move");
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
  const game::stat::BasicStat& basic = target->stat().basic_stat();
  const game::stat::SecondaryStat& secondary = target->stat().secondary_stat();
  const game::stat::PassiveSkillData& psd = target->stat().passive_skill_data();
  const game::field::Field* field = target->field();
  const game::stat::StatWindow window = game::stat::MakeStatWindow(
      target->character_data(), basic, secondary, psd,
      target->stat().forced_stat(), target->buffs().temporary_stats(),
      game::skill::GetDragonFury(
          target->combat().client_calc_damage_values().applied()),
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
  context.Reply(
      "Critical rate {}%",
      game::combat::GetCriticalProb(target->character_data(), secondary, psd,
                                    target->buffs().temporary_stats(),
                                    target->stat().additional_item_effect()));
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
  const game::skill::SkillEventSubscriptions& events =
      target->skills().skill_events();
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
  target->skills().skill_values().ForEachSkill([&](const int32_t skill_id) {
    values += std::format(" {}={}/{}/{}", skill_id,
                          target->skills().skill_values().Get(skill_id, 0),
                          target->skills().skill_values().Get(skill_id, 1),
                          target->skills().skill_values().Get(skill_id, 2));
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
    context.Reply(
        "Pending: slot {} skill {} level {}, commanded {:.1f} s ago{}{}",
        pending->slot.index, pending->slot.skill, pending->slot.level,
        -seconds_until(pending->issued), pending->forced ? ", forced" : "",
        pending->sent() ? ", sent" : "");
  } else {
    context.Reply("Pending: none");
  }
  const auto open_or_in = [&](const game::mob::MobStatClock::time_point at) {
    const double left = seconds_until(at);
    return left > 0 ? std::format("in {:.1f} s", left) : std::string("open");
  };
  context.Reply("Forbid {}, after delay {}", open_or_in(state.forbid_until()),
                open_or_in(state.after_delay_until()));
  context.Reply("Skill gap {} ms, next command {}", state.skill_gap().count(),
                open_or_in(state.next_command_at()));
  const game::mob::MobAttackChain& chain = mob->attack_chain();
  context.Reply("Chain: {}, banban casting {}",
                chain.queued == game::mob::kNoMobChainStep
                    ? std::string("none")
                    : std::format("attack {} queued {:.1f} s ago", chain.queued,
                                  -seconds_until(chain.queued_at)),
                mob->banban_casting());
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
    const bool scripted_only =
        !slot.has_value() &&
        game::mob::MakeMobSkillSlot(mob->mob_template(), index, true)
            .has_value();
    if (!slot.has_value() && !scripted_only) {
      context.Reply(ReplyStyle::kNote,
                    "Slot {}: {} level {}, not commanded ({})", index,
                    skills[index].skill, skills[index].level,
                    game::mob::MobSkillFamilyName(
                        game::mob::GetMobSkillFamily(skills[index].skill)));
      continue;
    }
    const wz::MobSkillLevelData* data =
        wz::SkillInfo::Get().GetMobSkillLevelData(skills[index].skill,
                                                  skills[index].level);
    const int32_t hp_below = data != nullptr ? data->GetHpBelow() : 0;
    const double cooling = seconds_until(state.next_use(index));
    const game::mob::MobSkillHpWindow& window = state.hp_window(index);
    const int32_t summon_limit = state.summon_limit(index);
    context.Reply(
        "Slot {}: {} level {}, {}, used {}, {}{}{}{}{}", index,
        skills[index].skill, skills[index].level,
        cooling > 0 ? std::format("cooling {:.1f} s", cooling)
                    : std::string("ready"),
        state.uses(index),
        hp_below != 0
            ? std::format("hp gate {}% (now {}%)", hp_below, mob->hp_percent())
            : std::string("no hp gate"),
        window.unbounded()
            ? std::string()
            : std::format(
                  ", encounter hp window ({}%, {}%] {}",
                  static_cast<int32_t>(window.above_percent),
                  static_cast<int32_t>(window.at_most_percent),
                  window.Holds(mob->hp(), mob->max_hp()) ? "open" : "shut"),
        summon_limit != 0
            ? std::format(", encounter summon limit {}", summon_limit)
            : std::string(),
        scripted_only ? ", encounter only" : "",
        skills[index].only_fsm != 0 ? ", onlyFsm" : "");
  }
}

namespace {

constexpr int32_t kMinMobHpCommandPercent = 1;
constexpr int32_t kMaxMobHpCommandPercent = 100;
constexpr size_t kMaxMobHpCommandReplies = 8;

bool MobHpCommandSkips(const game::field::Field& field,
                       const game::mob::Mob& mob) {
  if (mob.dead() || game::mob::GetSeperateSoulBody(mob) != 0) {
    return true;
  }
  const game::field::ObjectId link = mob.link_hp_target();
  if (link == 0 || link == mob.object_id()) {
    return false;
  }
  const game::mob::Mob* summoner = field.mob_pool().Find(link);
  return summoner != nullptr && !summoner->dead();
}

}

LONEMS_COMMAND("mobhp", kTester, "<percent 1-100> [template id]",
               "Sets this field's living mobs, or one template's, to a "
               "percent of their HP.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> percent =
      !args.empty() && args.size() <= 2 ? ParseNumber<int32_t>(args[0])
                                        : std::nullopt;
  const std::optional<int32_t> template_id =
      args.size() == 2 ? ParseNumber<int32_t>(args[1]) : std::optional(0);
  game::field::Field* field = context.user().field();
  if (!percent || *percent < kMinMobHpCommandPercent ||
      *percent > kMaxMobHpCommandPercent || !template_id || field == nullptr) {
    context.Reply("Usage: {}mobhp <percent 1-100> [template id]",
                  kCommandPrefix);
    return;
  }
  std::vector<game::field::ObjectId> mob_ids;
  for (const game::mob::Mob& mob : field->mob_pool().mobs()) {
    if ((*template_id == 0 || mob.template_id() == *template_id) &&
        !MobHpCommandSkips(*field, mob)) {
      mob_ids.push_back(mob.object_id());
    }
  }
  if (mob_ids.empty()) {
    context.Reply("No living mob to set in this field.");
    return;
  }
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  const uint32_t attacker = context.user().character_id();
  size_t changed = 0;
  for (const game::field::ObjectId mob_id : mob_ids) {
    const game::mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (mob == nullptr || mob->dead()) {
      continue;
    }
    const int64_t hp = std::max<int64_t>(
        1, mob->max_hp() * *percent / kMaxMobHpCommandPercent);
    if (field->SetMobHp(mob_id, hp, attacker, true, now)) {
      ++changed;
    }
  }
  context.Reply(ReplyStyle::kTitle, "Set {} of {} mobs to {}% HP.", changed,
                mob_ids.size(), *percent);
  size_t replied = 0;
  for (const game::field::ObjectId mob_id : mob_ids) {
    if (replied == kMaxMobHpCommandReplies) {
      break;
    }
    const game::mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (mob == nullptr) {
      continue;
    }
    ++replied;
    context.Reply("Mob {} ({}): HP {} / {} ({}%){}", mob_id, mob->template_id(),
                  mob->hp(), mob->max_hp(), mob->hp_percent(),
                  mob->dead() ? ", dead" : "");
  }
}

LONEMS_COMMAND("zeroweapon", kTester, "<tier 0-7>",
               "Wears a fresh Lazuli and Lapis pair of the tier (Zero only).") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> tier =
      args.size() == 1 ? ParseNumber<int32_t>(args[0]) : std::nullopt;
  if (!tier || !context.user().item_upgrade().SetZeroWeaponTier(*tier)) {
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
      holder->rune_stone().OnRuneStonePromptExpired(now);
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
                      user.rune_stone().GetRuneStoneWait(now))
                      .count());
    return;
  }
  if (args[0] == "reset" && args.size() == 1) {
    user.rune_stone().ResetRuneStoneWait();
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

constexpr int64_t kMaxTimedRecordCommandValue = 4'000'000'000;

std::string_view TimedRecordCommandPeriodName(
    const game::character::TimedRecordPeriod period) {
  switch (period) {
    case game::character::TimedRecordPeriod::kWeek:
      return "week";
    case game::character::TimedRecordPeriod::kLifetime:
      return "lifetime";
    case game::character::TimedRecordPeriod::kWindow:
      return "window";
    case game::character::TimedRecordPeriod::kDay:
      break;
  }
  return "day";
}

std::optional<game::character::TimedRecordPeriod> ParseTimedRecordCommandPeriod(
    const std::string_view text) {
  if (text == "day") {
    return game::character::TimedRecordPeriod::kDay;
  }
  if (text == "week") {
    return game::character::TimedRecordPeriod::kWeek;
  }
  if (text == "lifetime") {
    return game::character::TimedRecordPeriod::kLifetime;
  }
  return std::nullopt;
}

std::string TimedRecordCommandResetText(
    const game::character::TimedRecord& record,
    const std::chrono::system_clock::time_point now) {
  const auto period =
      static_cast<game::character::TimedRecordPeriod>(record.period_kind);
  if (period == game::character::TimedRecordPeriod::kWindow) {
    return std::format(
        "window resets in {}",
        game::boss::TimeUntilText(
            game::character::TimedRecordWindowEnd(record), now));
  }
  if (!game::character::TimedRecordPeriodResets(period)) {
    return "never resets";
  }
  return std::format("resets in {}",
                     game::boss::TimeUntilResetText(period, now));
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
      const game::character::CharacterRecords& records =
          user.character_data().records();
      context.Reply("{} ({}) {}/{}, {}.", group.name, group.key,
                    game::boss::BossEntriesUsed(records, group, now),
                    group.limit,
                    game::boss::BossEntryResetInText(group, records, now));
      if (group.count_clears) {
        context.Reply("  cleared {} times.",
                      game::boss::BossClears(records, group, now));
      }
      if (const int32_t missing =
              game::boss::BossClearsMissing(records, group, now);
          missing > 0 && group.requires_clears) {
        context.Reply("  needs {} more clears of {}.", missing,
                      group.requires_clears->group);
      }
    }
    return;
  }
  if (args[0] == "reset" && args.size() == 1) {
    user.quests().ClearTimedRecords(game::constants::kBossEntryRecordPrefix);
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
    if (!game::boss::ResetBossEntry(user, *group)) {
      context.Reply("Could not clear {}.", group->name);
      return;
    }
    context.Reply("{} entries cleared.", group->name);
    return;
  }
  context.Reply("Usage: !bossentry [info | reset [group]]");
}

LONEMS_COMMAND("pqentry", kTester, "[info | reset [group]]",
               "Shows your PQ entries, or clears every group or one.") {
  user::User& user = context.user();
  const std::span<const std::string_view> args = context.args();
  const auto now = std::chrono::system_clock::now();
  const game::field::PqEntryInfo& info = game::field::PqEntryInfo::Get();
  if (args.empty() || (args.size() == 1 && args[0] == "info")) {
    if (info.groups().empty()) {
      context.Reply("No PQ entry groups are loaded.");
      return;
    }
    for (const game::field::PqEntryGroup& group : info.groups()) {
      context.Reply(
          "{} ({}) {}/{}, resets in {}.", group.name, group.key,
          game::field::PqEntriesUsed(user.character_data(), group, now),
          group.limit, game::boss::TimeUntilResetText(group.period, now));
    }
    return;
  }
  if (args[0] == "reset" && args.size() == 1) {
    game::field::ResetAllPqEntries(user, now);
    context.Reply("Every PQ entry cleared.");
    return;
  }
  if (args[0] == "reset" && args.size() == 2) {
    const game::field::PqEntryGroup* group =
        args[1].size() <= game::constants::kMaxPqEntryGroupKeyLength
            ? info.Find(args[1])
            : nullptr;
    if (group == nullptr) {
      context.Reply("No such PQ entry group. !pqentry info lists them.");
      return;
    }
    game::field::ResetPqEntry(user, *group, now);
    context.Reply("{} entries cleared.", group->name);
    return;
  }
  context.Reply("Usage: !pqentry [info | reset [group]]");
}

LONEMS_COMMAND("questentry", kTester, "[info | reset [group]]",
               "Shows your timed quest groups, or resets every group or one.") {
  user::User& user = context.user();
  const std::span<const std::string_view> args = context.args();
  const auto now = std::chrono::system_clock::now();
  const game::quest::QuestEntryInfo& info = game::quest::QuestEntryInfo::Get();
  if (args.empty() || (args.size() == 1 && args[0] == "info")) {
    if (info.groups().empty()) {
      context.Reply("No quest entry groups are loaded.");
      return;
    }
    for (const game::quest::QuestEntryGroup& group : info.groups()) {
      const auto completed =
          std::ranges::count_if(group.quests, [&user](const uint16_t quest_id) {
            return game::quest::GetQuestState(user.character_data(),
                                              quest_id) ==
                   game::quest::QuestState::kComplete;
          });
      context.Reply("{} ({}) {}/{} completed, resets in {}.", group.name,
                    group.key, completed, group.quests.size(),
                    game::boss::TimeUntilResetText(group.period, now));
    }
    return;
  }
  if (args[0] == "reset" && args.size() == 1) {
    for (const game::quest::QuestEntryGroup& group : info.groups()) {
      user.quests().ResetQuestEntry(group, now);
    }
    context.Reply("Every quest entry group reset.");
    return;
  }
  if (args[0] == "reset" && args.size() == 2) {
    const game::quest::QuestEntryGroup* group =
        args[1].size() <= game::constants::kMaxQuestEntryGroupKeyLength
            ? info.Find(args[1])
            : nullptr;
    if (group == nullptr) {
      context.Reply("No such quest entry group. !questentry info lists them.");
      return;
    }
    user.quests().ResetQuestEntry(*group, now);
    context.Reply("{} reset.", group->name);
    return;
  }
  context.Reply("Usage: !questentry [info | reset [group]]");
}

LONEMS_COMMAND("timedrecord", kTester,
               "[list | clear [prefix] | set <key> <day|week|lifetime> "
               "<value>]",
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
      context.Reply("{} ({}) = {}, {}.", record.record_key.view(),
                    TimedRecordCommandPeriodName(period), record.value,
                    TimedRecordCommandResetText(record, now));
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
    user.quests().ClearTimedRecords(prefix);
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
        "Usage: !timedrecord [list | clear [prefix] | set <key> "
        "<day|week|lifetime> <value>], a key of a-z, 0-9, _ and ., a value "
        "within +-{}.",
        kMaxTimedRecordCommandValue);
    return;
  }
  if (!user.quests().SetTimedRecord(args[1], *period, *value, now)) {
    context.Reply("Could not set {}.", args[1]);
    return;
  }
  context.Reply("{} ({}) = {}.", args[1], TimedRecordCommandPeriodName(*period),
                *value);
}

LONEMS_COMMAND(
    "dojang", kTester,
    "mode <normal|hard|ranked> | floor <n> | energy <n> | clear | week | "
    "points [n]",
    "Starts or advances a Dojo run, resets this world's rankings or sets Dojo "
    "Points.") {
  const std::span<const std::string_view> args = context.args();
  user::User& user = context.user();
  if (!args.empty() && args.front() == "points" && args.size() <= 2) {
    if (args.size() == 2) {
      const std::optional<int32_t> count = ParseNumber<int32_t>(args[1]);
      if (!count || *count < 0) {
        context.Reply("Usage: !dojang points [n]");
        return;
      }
      user.quests().SetPointBalance(game::constants::kDojangPointQuest, *count);
    }
    context.Reply("Dojo Points: {}.", game::shop::GetPointBalance(
                                          user.character_data(),
                                          game::constants::kDojangPointQuest));
    return;
  }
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
      "clear | week | points [n]");
}

// Tower of Oz

namespace {

constexpr std::string_view kOzUsage =
    "[enter [floor] | practice <floor> | clear | next | floor <n> | fail | "
    "time <s> | timer "
    "<state> <remain> <sleep> <init> | end [reason] | result <floor> <s> "
    "<points> <exp> <box> <best> | slots <n> | slot <n> <stone> | points <n> "
    "| best <floor> [s] | budget <n> | lives | notice <type> <text> | gate "
    "<on|off> | escort <next|end|return n> | rank [report <floor> <s> | "
    "reset] | box <rank 1-10|hidden>]";
// UIWindow3.img hazystonetimer/hazystone: -1 locked, 0 open, 1-105 a stone
constexpr int32_t kOzStoneMax = 105;

void ReplyTheSeed(const CommandContext& context) {
  const user::User& user = context.user();
  const game::character::CharacterData& data = user.character_data();
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const game::character::TheSeedRecord* record =
      game::field::FindTheSeedRecord(data);
  const std::array<int32_t, game::constants::kTheSeedSlotCount> slots =
      game::field::TheSeedSlots(data);
  context.Reply(
      "Run: {}, floor {}, {} s left, {} s in, top {}.",
      game::field::TheSeedPhaseName(game::field::GetTheSeedPhase(user)),
      record != nullptr ? record->floor : 0,
      game::field::TheSeedRemainMs(user, now) / util::kMillisPerSecond,
      game::field::TheSeedElapsedMs(user, now) / util::kMillisPerSecond,
      record != nullptr ? record->floors_cleared_top : 0);
  context.Reply("Earned {} points and {} EXP, box {}. Oz Points {}.",
                record != nullptr ? record->points_earned : 0,
                record != nullptr ? record->exp_earned : 0,
                record != nullptr ? record->box_item_id : 0,
                game::field::TheSeedPoints(data));
  context.Reply(
      "Slots {} {} {} {} {}, best floor {} at {} s, {} floors left today.",
      slots[0], slots[1], slots[2], slots[3], slots[4],
      game::field::TheSeedBestFloor(data), game::field::TheSeedBestTime(data),
      game::field::TheSeedBudgetLeft(data, std::chrono::system_clock::now()));
}

// Starts the stretch that holds the floor at that floor, or jumps inside it
void StartTheSeedFloor(const CommandContext& context, const int32_t floor) {
  user::User& user = context.user();
  const game::field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  if (game::field::IsTheSeedRestFloor(floor)) {
    context.Reply("Floor {} is a rest floor, take floor {} instead.", floor,
                  floor + 1);
    return;
  }
  const std::string_view event =
      game::field::TheSeedEventOf(game::field::TheSeedStretchOf(floor));
  const std::shared_ptr<const game::field::PartyQuestDefinition> definition =
      field->script_engine().FindPartyQuest(event);
  if (definition == nullptr) {
    context.Reply("{} is not a loaded party quest.", event);
    return;
  }
  const auto found = std::ranges::find_if(
      definition->stages, [floor](const game::field::PartyQuestStage& stage) {
        return game::field::TheSeedFloorOf(stage.field_id) == floor;
      });
  const auto stage =
      static_cast<int32_t>(std::distance(definition->stages.begin(), found));
  if (found == definition->stages.end()) {
    context.Reply("Floor {} has no stage in {} yet.", floor, event);
    return;
  }
  game::field::FieldInstance* instance = field->instance();
  game::field::PartyQuestRun* run =
      instance != nullptr ? instance->party_quest() : nullptr;
  if (run != nullptr && run->definition().name == event) {
    run->JumpToStage(*instance, stage, game::field::FieldClock::now());
    context.Reply("Jumping to floor {}.", floor);
    return;
  }
  if (run != nullptr) {
    context.Reply("Leave this run first, with {}oz end.", kCommandPrefix);
    return;
  }
  if (!server::StartEvent(context.server(), user, event, std::nullopt, true,
                          {.ignore_daily = true, .stage = stage + 1})) {
    context.Reply("{} did not start, the log says why.", event);
  }
}

// A solo practice of any floor but a rest floor, with no ticket
void StartTheSeedPractice(const CommandContext& context, const int32_t floor) {
  user::User& user = context.user();
  if (const std::optional<std::string> refusal =
          game::field::CheckTheSeedPractice(user, floor, true)) {
    context.Reply("{}", *refusal);
    return;
  }
  const std::string_view event =
      game::field::TheSeedEventOf(game::field::TheSeedStretchOf(floor));
  const std::shared_ptr<const game::field::PartyQuestDefinition> definition =
      user.field()->script_engine().FindPartyQuest(event);
  const std::optional<int32_t> stage =
      definition != nullptr ? game::field::TheSeedStageOf(*definition, floor)
                            : std::nullopt;
  if (!stage) {
    context.Reply("Floor {} has no stage in {} yet.", floor, event);
    return;
  }
  server::EventStartOptions options;
  options.ignore_daily = true;
  options.stage = *stage + 1;
  options.practice = true;
  if (!server::StartEvent(context.server(), user, event, std::nullopt, false,
                          options)) {
    context.Reply("{} did not start, the log says why.", event);
  }
}

// The current floor cleared, then out through its exit
void NextTheSeedFloor(const CommandContext& context,
                      game::field::FieldInstance& instance,
                      game::field::PartyQuestRun& run) {
  user::User& user = context.user();
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  if (run.stage() < 0) {
    context.Reply("No floor has started yet.");
    return;
  }
  const game::field::PartyQuestStage& stage =
      run.definition().stages[static_cast<size_t>(run.stage())];
  run.ClearStage(instance, now);
  if (stage.exits.empty()) {
    static_cast<void>(game::field::EndTheSeedRun(
        user, game::field::TheSeedEndReason::kCleared, now, true));
    context.Reply("The last floor is cleared.");
    return;
  }
  const game::field::StageExit& exit = stage.exits.front();
  if (exit.leaves && run.rules() != nullptr) {
    run.rules()->OnLeavesExit(instance, user, exit);
  }
  game::field::TransferTarget target;
  target.field_id = exit.to;
  target.instance = exit.leaves ? game::field::kSharedInstance : instance.id();
  context.server().field_manager().TransferUser(user, target, now);
}

void QueueTheSeedRequest(const CommandContext& context,
                         game::field::FieldInstance& instance,
                         const game::field::PartyQuestRun& run,
                         const game::field::PartyQuestRequestKind kind) {
  game::field::InstancePartyQuestRequest request;
  request.kind = kind;
  request.stage = run.stage();
  request.signal.name = "command";
  request.signal.character_id = context.user().character_id();
  if (!instance.QueuePartyQuestRequest(std::move(request))) {
    context.Reply("The run's request queue is full.");
  }
}

template <class T>
[[nodiscard]] std::optional<T> ParseTheSeedArg(
    const std::span<const std::string_view> args, const size_t index,
    const T low, const T high) {
  if (index >= args.size()) {
    return std::nullopt;
  }
  const std::optional<T> value = ParseNumber<T>(args[index]);
  if (!value || *value < low || *value > high) {
    return std::nullopt;
  }
  return value;
}

constexpr auto kOzEscortNodeHigh = static_cast<int32_t>(wz::kMaxEscortNodes);
constexpr int32_t kOzBoxRankWorst = 10;

void OzEscort(const CommandContext& context,
              const std::span<const std::string_view> args) {
  game::field::Field* field = context.user().field();
  const auto mob = field != nullptr ? field->FirstEscortMob() : std::nullopt;
  if (!mob) {
    context.Reply("No escort walks in this field.");
    return;
  }
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  bool moved = false;
  if (args[1] == "next" && args.size() == 2) {
    moved = field->AdvanceEscort(*mob, now);
  } else if (args[1] == "end" && args.size() == 2) {
    moved = field->FinishEscort(*mob, now);
  } else if (args[1] == "return" && args.size() == 3) {
    const std::optional<int32_t> index =
        ParseTheSeedArg<int32_t>(args, 2, 1, kOzEscortNodeHigh);
    if (!index) {
      context.Reply("Choose a node index from 1 to {}.", kOzEscortNodeHigh);
      return;
    }
    moved = field->ReturnEscort(*mob, *index, now);
  } else {
    context.Reply("Usage: {}oz escort <next|end|return n>", kCommandPrefix);
    return;
  }
  context.Reply(moved ? "The escort moved." : "The escort cannot move there.");
}

void OzRank(const CommandContext& context,
            const std::span<const std::string_view> args) {
  user::User& user = context.user();
  if (args.size() == 1) {
    if (!user.conversation().OpenUI(game::constants::kUIOpenTowerRank)) {
      context.Reply("The rank window did not open.");
    }
    return;
  }
  if (args[1] == "report" && args.size() == 4) {
    const auto floor = ParseTheSeedArg<int32_t>(
        args, 2, world::tower_rank::kTowerRankLowestFloor,
        world::tower_rank::kTowerRankHighestFloor);
    const auto seconds = ParseTheSeedArg<uint32_t>(
        args, 3, 0, std::numeric_limits<uint32_t>::max());
    if (floor && seconds) {
      if (world::tower_rank::ReportTowerRun(user, *floor, *seconds)) {
        context.Reply("Reported floor {} at {} s.", *floor, *seconds);
      } else {
        context.Reply("The rank board is not reachable.");
      }
      return;
    }
  }
  if (args[1] == "reset" && args.size() == 2) {
    if (context.grade() < CommandGrade::kAdmin) {
      context.Reply("Only an admin can empty the board.");
      return;
    }
    context.Reply(world::tower_rank::ResetTowerRank(user)
                      ? "The world's rank board is emptied."
                      : "The rank board is not reachable.");
    return;
  }
  context.Reply("Usage: {}oz rank [report <floor> <s> | reset]",
                kCommandPrefix);
}

}  // namespace

LONEMS_COMMAND("oz", kTester, kOzUsage,
               "Shows and steps the Tower of Oz run.") {
  user::User& user = context.user();
  const std::span<const std::string_view> args = context.args();
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const std::string_view action = args.empty() ? "" : args[0];
  const game::field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  game::field::FieldInstance* instance = field->instance();
  game::field::PartyQuestRun* run =
      instance != nullptr ? instance->party_quest() : nullptr;
  if (args.empty()) {
    ReplyTheSeed(context);
    return;
  }
  if ((action == "enter" && args.size() <= 2) ||
      (action == "floor" && args.size() == 2)) {
    const std::optional<int32_t> floor =
        args.size() == 1 ? std::optional<int32_t>(1)
                         : ParseTheSeedArg<int32_t>(
                               args, 1, 1, game::constants::kTheSeedTopFloor);
    if (floor) {
      StartTheSeedFloor(context, *floor);
      return;
    }
  }
  if (action == "practice" && args.size() == 2) {
    if (const std::optional<int32_t> floor = ParseTheSeedArg<int32_t>(
            args, 1, 1, game::constants::kTheSeedTopFloor)) {
      StartTheSeedPractice(context, *floor);
      return;
    }
  }
  if ((action == "clear" || action == "next" || action == "fail") &&
      args.size() == 1) {
    if (run == nullptr) {
      context.Reply("You are not on a floor of a run.");
      return;
    }
    if (action == "next") {
      NextTheSeedFloor(context, *instance, *run);
      return;
    }
    const int32_t standing = game::field::TheSeedFloorOf(field->field_id());
    const bool behind =
        run->stage() < 0 || game::field::TheSeedFloorOf(
                                run->definition()
                                    .stages[static_cast<size_t>(run->stage())]
                                    .field_id) != standing;
    if (action == "clear" && standing > 0 && behind) {
      const std::optional<int32_t> next =
          game::field::TheSeedStageOf(run->definition(), standing);
      if (next.has_value() && *next == run->stage() + 1) {
        instance->QueueWarp(game::field::InstanceWarp{
            .character_id = 0,
            .field_id =
                run->definition().stages[static_cast<size_t>(*next)].field_id,
            .portal = std::nullopt,
            .inside = true,
            .living_only = false});
        context.Reply("Opening floor {}.", standing);
        return;
      }
      StartTheSeedFloor(context, standing);
      return;
    }
    QueueTheSeedRequest(context, *instance, *run,
                        action == "clear"
                            ? game::field::PartyQuestRequestKind::kClearStage
                            : game::field::PartyQuestRequestKind::kResetStage);
    return;
  }
  if (action == "time" && args.size() == 2) {
    if (const std::optional<int64_t> seconds = ParseTheSeedArg<int64_t>(
            args, 1, 0,
            game::constants::kTheSeedMaxMs / util::kMillisPerSecond)) {
      game::field::SetTheSeedTime(user, *seconds * util::kMillisPerSecond, now);
      context.Reply("{} s left.", game::field::TheSeedRemainMs(user, now) /
                                      util::kMillisPerSecond);
      return;
    }
  }
  constexpr uint32_t kOzU32High = std::numeric_limits<uint32_t>::max();
  if (action == "timer" && args.size() == 5) {
    const auto state = ParseTheSeedArg<uint32_t>(args, 1, 0, kOzU32High);
    const auto remain = ParseTheSeedArg<uint32_t>(args, 2, 0, kOzU32High);
    const auto sleep = ParseTheSeedArg<uint32_t>(args, 3, 0, kOzU32High);
    const auto init = ParseTheSeedArg<uint32_t>(args, 4, 0, kOzU32High);
    if (state && remain && sleep && init) {
      game::field::SendTheSeedTimerRaw(user, *state, *remain, *sleep, *init);
      return;
    }
  }
  if (action == "end" && args.size() <= 2) {
    const std::optional<game::field::TheSeedEndReason> reason =
        args.size() == 1
            ? std::optional(game::field::TheSeedEndReason::kCommand)
            : game::field::ParseTheSeedEndReason(args[1]);
    const game::field::TheSeedPhase phase = game::field::GetTheSeedPhase(user);
    if (reason && (phase == game::field::TheSeedPhase::kNone ||
                   phase == game::field::TheSeedPhase::kSettling)) {
      context.Reply("No run is going.");
      return;
    }
    if (reason) {
      if (field->field_id() == game::constants::kTheSeedLobbyField) {
        game::field::EndTheSeedRun(user, *reason, now, false);
        game::field::SettleTheSeedRun(user);
        return;
      }
      if (!game::field::EndTheSeedRun(user, *reason, now, true)) {
        game::field::TransferTarget target;
        target.field_id = game::constants::kTheSeedLobbyField;
        context.server().field_manager().TransferUser(user, target, now);
      }
      return;
    }
  }
  if (action == "result" && args.size() == 7) {
    const auto floor = ParseTheSeedArg<uint32_t>(args, 1, 0, kOzU32High);
    const auto seconds = ParseTheSeedArg<uint32_t>(args, 2, 0, kOzU32High);
    const auto points = ParseTheSeedArg<uint32_t>(args, 3, 0, kOzU32High);
    const auto exp = ParseTheSeedArg<uint32_t>(args, 4, 0, kOzU32High);
    const auto box = ParseTheSeedArg<int32_t>(
        args, 5, 0, std::numeric_limits<int32_t>::max());
    const auto best = ParseTheSeedArg<int32_t>(args, 6, 0, 1);
    if (floor && seconds && points && exp && box && best) {
      net::packets::wvs_context::TowerResult result;
      result.floor = *floor;
      result.time_sec = *seconds;
      result.seed_point = *points;
      result.exp = *exp;
      result.box_item_id = *box;
      result.best = *best != 0;
      user.socket().SendPacket(
          net::packets::wvs_context::TowerResultUIOpen(result));
      return;
    }
  }
  constexpr auto kOzSlotCount =
      static_cast<int32_t>(game::constants::kTheSeedSlotCount);
  if (action == "slots" && args.size() == 2) {
    if (const auto open = ParseTheSeedArg<int32_t>(args, 1, 1, kOzSlotCount)) {
      const std::array<int32_t, game::constants::kTheSeedSlotCount> slots =
          game::field::TheSeedSlots(user.character_data());
      for (int32_t slot = 1; slot <= kOzSlotCount; ++slot) {
        const int32_t value = slots[static_cast<size_t>(slot - 1)];
        game::field::SetTheSeedSlot(
            user, slot,
            slot > *open ? game::constants::kTheSeedSlotLocked
                         : std::max(value, game::constants::kTheSeedSlotOpen));
      }
      game::field::SendTheSeedTimer(user, now);
      context.Reply("{} slots open.", *open);
      return;
    }
  }
  if (action == "slot" && args.size() == 3) {
    const auto slot = ParseTheSeedArg<int32_t>(args, 1, 1, kOzSlotCount);
    const auto stone = ParseTheSeedArg<int32_t>(
        args, 2, game::constants::kTheSeedSlotLocked, kOzStoneMax);
    if (slot && stone) {
      game::field::SetTheSeedSlot(user, *slot, *stone);
      game::field::SendTheSeedTimer(user, now);
      return;
    }
  }
  if (action == "points" && args.size() == 2) {
    if (const auto points = ParseTheSeedArg<int64_t>(
            args, 1, 0, game::constants::kTheSeedPointCap)) {
      context.Reply("{} Oz Points.",
                    game::field::SetTheSeedPoints(user, *points));
      return;
    }
  }
  if (action == "best" && (args.size() == 2 || args.size() == 3)) {
    const auto floor =
        ParseTheSeedArg<int32_t>(args, 1, 0, game::constants::kTheSeedTopFloor);
    const auto seconds =
        args.size() == 2 ? std::optional<int32_t>(0)
                         : ParseTheSeedArg<int32_t>(
                               args, 2, 0, std::numeric_limits<int32_t>::max());
    if (floor && seconds) {
      game::field::SetTheSeedBest(user, *floor, *seconds);
      context.Reply("Best floor {} at {} s.", *floor, *seconds);
      return;
    }
  }
  if (action == "budget" && args.size() == 2) {
    if (const auto used = ParseTheSeedArg<int32_t>(
            args, 1, 0, game::constants::kTheSeedDailyFloors)) {
      const std::chrono::system_clock::time_point wall =
          std::chrono::system_clock::now();
      game::field::SetTheSeedBudgetUsed(user, *used, wall);
      context.Reply("{} floors left today.", game::field::TheSeedBudgetLeft(
                                                 user.character_data(), wall));
      return;
    }
  }
  if (action == "lives" && args.size() == 1) {
    const game::field::InstanceLives* lives =
        instance != nullptr ? instance->lives() : nullptr;
    if (lives == nullptr) {
      context.Reply("This field counts no lives.");
      return;
    }
    lives->SendDisplay(user);
    context.Reply("{} lives left.", lives->LivesLeft(user.character_id()));
    return;
  }
  if (action == "notice" && args.size() >= 3) {
    if (const auto type = ParseTheSeedArg<int32_t>(
            args, 1, game::constants::kFloatNoticeOzAlicia,
            game::constants::kFloatNoticeOzThird)) {
      std::string text;
      for (const std::string_view word : args.subspan(2)) {
        if (!text.empty()) {
          text += ' ';
        }
        text += word;
      }
      game::field::SendTheSeedNotice(user, text, *type,
                                     game::constants::kFloatNoticeOzDuration);
      return;
    }
  }
  if (action == "gate" && args.size() == 2 &&
      (args[1] == "on" || args[1] == "off")) {
    game::field::ShowTheSeedGate(user, args[1] == "on");
    return;
  }
  if (action == "escort" && args.size() >= 2) {
    OzEscort(context, args);
    return;
  }
  if (action == "rank") {
    OzRank(context, args);
    return;
  }
  if (action == "box" && args.size() == 2) {
    const int32_t box =
        args[1] == "hidden"
            ? game::constants::kTheSeedHiddenRingBox
            : game::item::RingBoxItemOfRank(
                  ParseTheSeedArg<int32_t>(args, 1, 1, kOzBoxRankWorst)
                      .value_or(0));
    if (box != 0) {
      if (const std::optional<std::string> refusal =
              game::item::GiveRingBox(user, box)) {
        context.Reply("{}", *refusal);
      }
      return;
    }
  }
  context.Reply("Usage: {}oz {}", kCommandPrefix, kOzUsage);
}

namespace {

constexpr std::string_view kMonsterParkUsage =
    "[info | special | vault | entries <n> | tickets]";

void ReplyMonsterPark(const CommandContext& context) {
  const user::User& user = context.user();
  const std::chrono::system_clock::time_point now =
      std::chrono::system_clock::now();
  context.Reply(
      "Monster Park: {} / {} entries today, {} ticket buys left.",
      game::field::MonsterParkEntriesToday(user.character_data(), now),
      game::field::MonsterParkDailyLimit(),
      game::field::MonsterParkTicketBuysLeft(user.character_data(), now));
  const game::field::MonsterParkRules* rules =
      game::field::FindMonsterParkRules(user);
  if (rules == nullptr) {
    context.Reply("You are not in a Monster Park run.");
    return;
  }
  if (const auto* course = rules->course()) {
    context.Reply("Course {}: special mob {}, vault {}.", course->name,
                  rules->special_mob(),
                  rules->vault_unlocked() ? "unlocked" : "locked");
    return;
  }
  const game::field::MonsterParkExtremeProgress progress =
      rules->extreme_progress();
  context.Reply("Extreme {}: {} / {} kills, boss {}.", rules->extreme()->name,
                progress.kills, progress.goal,
                progress.summoned ? "summoned" : "not summoned");
}

}  // namespace

LONEMS_COMMAND("mpark", kTester, kMonsterParkUsage,
               "Shows and steps a Monster Park run.") {
  user::User& user = context.user();
  const std::span<const std::string_view> args = context.args();
  const std::string_view action = args.empty() ? "" : args[0];
  if (args.empty() || (action == "info" && args.size() == 1)) {
    ReplyMonsterPark(context);
    return;
  }
  if (action == "entries" && args.size() == 2) {
    if (const std::optional<int32_t> count = ParseTheSeedArg<int32_t>(
            args, 1, 0, game::field::MonsterParkDailyLimit())) {
      game::field::SetMonsterParkEntries(user, *count,
                                         std::chrono::system_clock::now());
      context.Reply("Monster Park entries today set to {}.", *count);
      return;
    }
  }
  if (action == "tickets" && args.size() == 1) {
    std::array<game::inventory::ItemDelta,
               game::constants::kMonsterParkTiers.size() + 2>
        tickets{};
    for (size_t i = 0; i < game::constants::kMonsterParkTiers.size(); ++i) {
      tickets[i] = {.item_id = game::constants::kMonsterParkTiers[i].ticket,
                    .count = 1};
    }
    tickets[tickets.size() - 2] = {
        .item_id = game::constants::kMonsterParkExtremeTicket, .count = 1};
    tickets.back() = {
        .item_id = game::constants::kMonsterParkTiers.front().piece,
        .count = game::constants::kMonsterParkExtremeExchangePieces};
    context.Reply(user.inventory().ExchangeItems(tickets, 0, true)
                      ? "Your inventory is full."
                      : "You got one ticket of each kind and the Extreme "
                        "exchange pieces.");
    return;
  }
  game::field::MonsterParkRules* rules =
      game::field::FindMonsterParkRules(user);
  game::field::Field* field = user.field();
  if ((action == "special" || action == "vault") && args.size() == 1) {
    if (rules == nullptr || rules->course() == nullptr || field == nullptr) {
      context.Reply("Stand in a Monster Park course first.");
      return;
    }
    if (action == "special") {
      context.Reply(rules->SpawnSpecialMob(*field)
                        ? "The special mob spawned."
                        : "No special mob can spawn here (one per run).");
      return;
    }
    rules->UnlockVault(*field->instance());
    context.Reply("The Hidden Treasure Vault opens after stage 6.");
    return;
  }
  context.Reply("Usage: {}mpark {}", kCommandPrefix, kMonsterParkUsage);
}

namespace {

using game::anti_macro::AntiMacroGate;
using game::anti_macro::AntiMacroStartResult;
using game::anti_macro::AntiMacroType;

constexpr std::string_view kLieDetectorUsage =
    "me | <character> | field | status <character> | cancel <character>";

std::string_view AntiMacroStartText(const AntiMacroStartResult result) {
  switch (result) {
    case AntiMacroStartResult::kStarted:
      return "started";
    case AntiMacroStartResult::kAlreadyOpen:
      return "already being tested";
    case AntiMacroStartResult::kNotInField:
      return "not in a field";
    case AntiMacroStartResult::kCooldown:
      return "tested too recently";
    case AntiMacroStartResult::kFieldLimit:
      return "in a field that forbids it";
    case AntiMacroStartResult::kBusy:
      return "busy (NPC, shop, trunk or trade)";
    case AntiMacroStartResult::kRenderFailed:
      return "picture failed, see the log";
  }
  return "refused";
}

bool IsAdminCharacter(const user::User& user) {
  return GetCommandGrade(user.account()) == CommandGrade::kAdmin;
}

void TestWholeField(const CommandContext& context) {
  user::User& admin = context.user();
  game::field::Field* field = admin.field();
  if (field == nullptr) {
    context.Reply("You are not in a field.");
    return;
  }
  const auto field_id = static_cast<uint32_t>(field->field_id());
  const auto channel =
      static_cast<uint32_t>(context.server().channel().channel_id() + 1);
  using net::packets::wvs_context::AntiMacroBombResultType;
  if ((static_cast<uint32_t>(field->field_template().field_limit()) &
       static_cast<uint32_t>(game::constants::kFieldOptAntiMacroLimit)) != 0) {
    admin.socket().SendPacket(net::packets::wvs_context::AntiMacroBombResult(
        AntiMacroBombResultType::kFailed, field_id, channel));
    return;
  }
  admin.socket().SendPacket(net::packets::wvs_context::AntiMacroBombResult(
      AntiMacroBombResultType::kSended, field_id, channel));
  const auto now = std::chrono::steady_clock::now();
  size_t tested = 0;
  for (user::User* user : field->user_pool().users()) {
    if (user == &admin || IsAdminCharacter(*user)) {
      continue;
    }
    if (user->anti_macro().StartAntiMacro(
            AntiMacroType::kBombRequest, admin.character_id(),
            AntiMacroGate::kChecked, now) == AntiMacroStartResult::kStarted) {
      ++tested;
    }
  }
  context.Reply("Lie Detector: {} tested in this field.", tested);
}

void ShowLieDetectorStatus(const CommandContext& context,
                           const user::User& target) {
  const game::character::CharacterDataEx& ex = target.character_data().ex();
  const std::string& name =
      target.character_data().character_stat().character_name;
  const std::optional<game::anti_macro::AntiMacroQuestion>& question =
      target.anti_macro().test().question();
  if (question) {
    const auto left = std::chrono::duration_cast<std::chrono::seconds>(
        question->deadline - std::chrono::steady_clock::now());
    context.Reply("{}: open test type {}, chance {}, refreshes {}, {} s left",
                  name, std::to_underlying(question->type),
                  question->chance + 1, question->refresh_count,
                  std::max<int64_t>(0, left.count()));
  } else {
    context.Reply("{}: no open test", name);
  }
  const std::string last =
      ex.anti_macro_last_at == 0
          ? std::string("never")
          : std::format(
                "{} min ago",
                (util::NowUnixMillis() - ex.anti_macro_last_at) /
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::minutes{1})
                        .count());
  context.Reply("Passed {}, failed {}, last test {}", ex.anti_macro_pass_count,
                ex.anti_macro_fail_count, last);
}

void RunLieDetector(const CommandContext& context) {
  const std::span<const std::string_view> args = context.args();
  if (args.size() == 1 && args[0] == "me") {
    const AntiMacroStartResult result =
        context.user().anti_macro().StartAntiMacro(
            AntiMacroType::kAutoRequest, 0, AntiMacroGate::kForced,
            std::chrono::steady_clock::now());
    context.Reply("Lie Detector on yourself: {}.", AntiMacroStartText(result));
    return;
  }
  if (context.grade() < CommandGrade::kAdmin || args.empty() ||
      args.size() > 2) {
    context.Reply("Usage: {}liedetector {}", kCommandPrefix,
                  context.grade() < CommandGrade::kAdmin
                      ? std::string_view("me")
                      : kLieDetectorUsage);
    return;
  }
  if (args.size() == 1 && args[0] == "field") {
    TestWholeField(context);
    return;
  }
  const std::string_view name = args.size() == 2 ? args[1] : args[0];
  user::User* target = context.server().FindUserByName(name);
  if (target == nullptr) {
    context.Reply("{} is not on this channel.", name);
    return;
  }
  if (args.size() == 2 && args[0] == "status") {
    ShowLieDetectorStatus(context, *target);
    return;
  }
  if (args.size() == 2 && args[0] == "cancel") {
    if (target->anti_macro().CancelAntiMacro()) {
      context.Reply("Ended the test of {}.", name);
    } else {
      context.Reply("{} has no open test.", name);
    }
    return;
  }
  if (args.size() != 1) {
    context.Reply("Usage: {}liedetector {}", kCommandPrefix, kLieDetectorUsage);
    return;
  }
  const AntiMacroStartResult result = target->anti_macro().StartAntiMacro(
      AntiMacroType::kAdminRequest, context.user().character_id(),
      AntiMacroGate::kForced, std::chrono::steady_clock::now());
  context.Reply("Lie Detector on {}: {}.", name, AntiMacroStartText(result));
}

}  // namespace

LONEMS_COMMAND("liedetector", kTester, kLieDetectorUsage,
               "Lie Detector test: yourself (tester) or others (admin).") {
  RunLieDetector(context);
}

LONEMS_COMMAND("ld", kTester, kLieDetectorUsage, "Short for liedetector.") {
  RunLieDetector(context);
}

namespace {

constexpr int32_t kStarPointCommandLimit = 2000;
constexpr int64_t kDefaultShiningStarHours = 24;
constexpr int64_t kMaxShiningStarHours = int64_t{24} * 30;

}  // namespace

LONEMS_COMMAND("starpoint", kTester, "<amount>",
               "Adds Star Points, or removes them with a negative amount.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> amount =
      args.size() == 1 ? ParseNumber<int32_t>(args[0]) : std::nullopt;
  if (!amount || *amount == 0 || *amount < -kStarPointCommandLimit ||
      *amount > kStarPointCommandLimit) {
    context.Reply("Usage: {}starpoint <-{}..{}, not 0>", kCommandPrefix,
                  kStarPointCommandLimit, kStarPointCommandLimit);
    return;
  }
  user::UserStarPlanet& star_planet = context.user().star_planet();
  star_planet.AddStarPoint(*amount, "!starpoint");
  context.Reply("Star Points now {}.", star_planet.record().star_point);
}

LONEMS_COMMAND("shiningstar", kTester, "[hours]",
               "Makes you a Shining Star for a time, 0 ends it.") {
  const std::span<const std::string_view> args = context.args();
  std::optional<int64_t> hours = kDefaultShiningStarHours;
  if (args.size() == 1) {
    hours = ParseNumber<int64_t>(args[0]);
  } else if (!args.empty()) {
    hours = std::nullopt;
  }
  if (!hours || *hours < 0 || *hours > kMaxShiningStarHours) {
    context.Reply("Usage: {}shiningstar [0-{}]", kCommandPrefix,
                  kMaxShiningStarHours);
    return;
  }
  user::User& user = context.user();
  user::UserStarPlanet& star_planet = user.star_planet();
  const int64_t now = util::NowUnixMillis();
  const int32_t grade_before = star_planet.grade(now);
  star_planet.mutable_record().shining_star_expire =
      *hours == 0 ? 0 : now + (*hours * util::kMillisPerHour);
  user.MarkDirty();
  util::LogInfo("[StarPlanet] character {} Shining Star for {} h",
                user.character_id(), *hours);
  star_planet.BroadcastPointInfo(grade_before, now);
  star_planet.SendShiningStarQuestEx();
  context.Reply("Shining Star {}.",
                *hours == 0 ? "ended" : "until the time runs out");
}

LONEMS_COMMAND("stargame", kTester, "<game id> [solo]",
               "Starts a Star Planet game at once, alone.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> game_id = !args.empty() && args.size() <= 2
                                             ? ParseNumber<int32_t>(args[0])
                                             : std::nullopt;
  const std::optional<game::constants::StarPlanetMiniGame> game =
      game_id ? game::constants::ToStarPlanetMiniGame(*game_id) : std::nullopt;
  if (!game || (args.size() == 2 && args[1] != "solo")) {
    context.Reply("Usage: {}stargame <1-6 or 9> [solo]", kCommandPrefix);
    return;
  }
  user::User& user = context.user();
  const game::field::Field* field = user.field();
  const int32_t arena =
      field != nullptr && game::constants::IsStarArenaFloor(field->field_id())
          ? field->field_id()
          : game::constants::kStarPlanetGateway;
  if (!game::field::star_planet::HasStarPlanetRun(*game)) {
    context.Reply("Game {} is not built yet.", *game_id);
    return;
  }
  if (!context.server().star_planet_matching().StartDirect(
          user, *game, args.size() == 2, arena)) {
    context.Reply("You are already matching for a game.");
  }
}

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

LONEMS_COMMAND("itempot", kTester,
               "info | advance <minutes> | state <slot> <name> | friendly "
               "<slot> <0-100>",
               "Shows or changes your item pots.") {
  namespace pc = game::constants::profession;
  const std::span<const std::string_view> args = context.args();
  const auto usage = [&] {
    context.Reply(
        "Usage: {}itempot info | advance <1-{}> | state <slot> "
        "<good|bad|sleep|sick|complete|die> | friendly <slot> <0-{}>",
        kCommandPrefix, pc::kMaxItemPotAdvanceCommandMinutes,
        pc::kItemPotMaxFriendly);
  };
  if (args.empty()) {
    usage();
    return;
  }
  user::UserProfession& profession = context.user().profession();
  if (args[0] == "info" && args.size() == 1) {
    profession.UpdateItemPots(util::NowUnixMillis(), true);
    const auto& slots =
        context.user().character_data().records().item_pot_slots;
    if (slots.empty()) {
      context.Reply("No item pots.");
      return;
    }
    for (const game::character::ItemPotSlot& slot : slots) {
      context.Reply(
          "Pot {}: life {} level {} state {} fullness {} closeness {} "
          "feeds {} cooldown {} min",
          slot.slot, slot.life_id, slot.level, slot.last_state, slot.satiety,
          slot.friendly, slot.remain_able_friendly, slot.remain_friendly_time);
    }
    return;
  }
  if (args[0] == "advance" && args.size() == 2) {
    const std::optional<int32_t> minutes = ParseNumber<int32_t>(args[1]);
    if (!minutes || *minutes <= 0 ||
        *minutes > pc::kMaxItemPotAdvanceCommandMinutes) {
      usage();
      return;
    }
    profession.RewindItemPots(*minutes);
    context.Reply("Item pots advanced {} min.", *minutes);
    return;
  }
  const std::optional<uint8_t> slot =
      args.size() == 3 ? ParseNumber<uint8_t>(args[1]) : std::nullopt;
  if (!slot || *slot < pc::kFirstItemPotSlot || *slot > pc::kMaxItemPotSlot) {
    usage();
    return;
  }
  if (args[0] == "friendly") {
    const std::optional<int32_t> friendly = ParseNumber<int32_t>(args[2]);
    if (!friendly || *friendly < 0 || *friendly > pc::kItemPotMaxFriendly) {
      usage();
      return;
    }
    context.Reply(profession.SetItemPotFriendly(*slot, *friendly)
                      ? "Pot closeness set."
                      : "No life pot in that slot.");
    return;
  }
  constexpr std::array<std::pair<std::string_view, pc::ItemPotState>, 6>
      kStates = {{{"die", pc::ItemPotState::kDie},
                  {"good", pc::ItemPotState::kGood},
                  {"bad", pc::ItemPotState::kBad},
                  {"sleep", pc::ItemPotState::kSleep},
                  {"sick", pc::ItemPotState::kSick},
                  {"complete", pc::ItemPotState::kComplete}}};
  const auto* state = std::ranges::find(
      kStates, args[2], &std::pair<std::string_view, pc::ItemPotState>::first);
  if (args[0] != "state" || state == kStates.end()) {
    usage();
    return;
  }
  context.Reply(profession.SetItemPotState(*slot, state->second)
                    ? "Pot state set."
                    : "No life pot in that slot.");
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

LONEMS_COMMAND("reactor", kTester, "<name> <state>",
               "Forces this field's named Map.wz reactor into a state.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<int32_t> state =
      args.size() == 2 ? ParseNumber<int32_t>(args[1]) : std::nullopt;
  game::field::Field* field = context.user().field();
  if (!state || field == nullptr) {
    context.Reply("Usage: {}reactor <name> <state>", kCommandPrefix);
    return;
  }
  const game::field::Reactor* reactor =
      field->reactor_pool().FindByName(args[0]);
  if (reactor == nullptr) {
    context.Reply("No reactor named '{}' in field {}.", args[0],
                  field->field_id());
    return;
  }
  const int32_t old_state = reactor->state;
  if (!field->SetReactorStateByName(args[0], *state)) {
    context.Reply("Reactor '{}' (template {}) has no state {}.", args[0],
                  reactor->reactor_template->template_id(), *state);
    return;
  }
  context.Reply("Reactor '{}' state {} -> {}.", args[0], old_state, *state);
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

namespace {

constexpr std::string_view kVisitorUsage =
    "board rank|result | count <n> <goal> | rank <1-5> <s-f> [exp] | step <n> "
    "<stage> | rare";
constexpr std::string_view kVisitorRareSignal = "rare";

}  // namespace

LONEMS_COMMAND("visitor", kTester, kVisitorUsage,
               "Shows the Alien Visitors boards, or forces the rare boss.") {
  user::User& user = context.user();
  const std::span<const std::string_view> args = context.args();
  const std::string_view action = args.empty() ? "" : args[0];
  if (action == "board" && args.size() == 2 &&
      (args[1] == "rank" || args[1] == "result")) {
    using net::packets::field::VisitorBoard;
    user.socket().SendPacket(net::packets::field::VisitorStageViewer(
        args[1] == "rank" ? VisitorBoard::kRankBoard
                          : VisitorBoard::kResultBoard));
    context.Reply("Sent the {} board.", args[1]);
    return;
  }
  if (action == "count" && args.size() == 3) {
    const std::optional<uint16_t> kills = ParseNumber<uint16_t>(args[1]);
    const std::optional<uint16_t> goal = ParseNumber<uint16_t>(args[2]);
    if (kills && goal) {
      user.socket().SendPacket(
          net::packets::field::VisitorRankBoardUpdate(*kills, *goal));
      context.Reply("Sent the count {} / {}.", *kills, *goal);
      return;
    }
  }
  if (action == "rank" && (args.size() == 3 || args.size() == 4)) {
    const std::optional<int32_t> stage = ParseNumber<int32_t>(args[1]);
    const std::optional<game::field::VisitorRank> rank =
        game::field::VisitorRankOfLetter(args[2]);
    const std::optional<int32_t> exp = args.size() == 4
                                           ? ParseNumber<int32_t>(args[3])
                                           : std::optional<int32_t>(0);
    if (stage && rank && exp &&
        game::field::SetVisitorBoardRank(user, *stage, *rank, *exp)) {
      context.Reply("Stage {} is rank {} with {} bonus EXP.", *stage, args[2],
                    *exp);
      return;
    }
  }
  if (action == "step" && args.size() == 3) {
    const std::optional<int32_t> step = ParseNumber<int32_t>(args[1]);
    const std::optional<int32_t> stage = ParseNumber<int32_t>(args[2]);
    if (step && stage && *stage >= game::constants::kVisitorNoStage &&
        *stage <= game::constants::kVisitorStageCount &&
        game::field::SetVisitorBoardStep(user, *step) &&
        game::field::SetVisitorBoardStage(user, *stage)) {
      context.Reply("Step {}, stage {}.", *step, *stage);
      return;
    }
  }
  if (action == "rare" && args.size() == 1) {
    game::field::Field* field = user.field();
    game::field::FieldInstance* instance =
        field != nullptr ? field->instance() : nullptr;
    if (instance == nullptr || game::field::FindVisitorRules(user) == nullptr) {
      context.Reply("You are not in an Alien Visitors run.");
      return;
    }
    game::field::InstancePartyQuestRequest request;
    request.kind = game::field::PartyQuestRequestKind::kSignal;
    request.signal.name = std::string(kVisitorRareSignal);
    request.signal.character_id = user.character_id();
    context.Reply(instance->QueuePartyQuestRequest(std::move(request))
                      ? "The next stage 5 spawns the rare boss."
                      : "The run is closing or busy.");
    return;
  }
  context.Reply("Usage: {}visitor {}", kCommandPrefix, kVisitorUsage);
}

namespace {

constexpr std::string_view kLotusCommandEvent = "lotus";
constexpr int32_t kLotusCommandMaxSkill = 999;
constexpr int32_t kLotusCommandMaxLevel = 99;

std::optional<int64_t> LotusLaserCommandDetail(const std::string_view change) {
  if (change == "reverse") {
    return game::constants::kLotusLaserReverseDetail;
  }
  if (change == "faster") {
    return game::constants::kLotusLaserFasterDetail;
  }
  if (change == "slower") {
    return game::constants::kLotusLaserSlowerDetail;
  }
  return std::nullopt;
}

}

LONEMS_COMMAND("lotus", kTester,
               "skip | laser reverse|faster|slower | cast <skill> <level>",
               "Drives the Lotus fight you are in.") {
  const std::span<const std::string_view> args = context.args();
  user::User& user = context.user();
  game::field::Field* field = user.field();
  game::field::FieldInstance* instance =
      field != nullptr ? field->instance() : nullptr;
  if (instance == nullptr || instance->name() != kLotusCommandEvent ||
      instance->encounter() == nullptr || args.empty()) {
    context.Reply("Use it inside a running Lotus fight: !lotus skip | laser "
                  "reverse|faster|slower | cast <skill> <level>.");
    return;
  }
  int32_t signal = 0;
  int64_t detail = 0;
  if (args[0] == "skip" && args.size() == 1) {
    signal = game::constants::kLotusSkipSignal;
  } else if (args[0] == "laser" && args.size() == 2) {
    const std::optional<int64_t> change = LotusLaserCommandDetail(args[1]);
    if (!change) {
      context.Reply("The laser goes reverse, faster or slower.");
      return;
    }
    signal = game::constants::kLotusLaserSignal;
    detail = *change;
  } else if (args[0] == "cast" && args.size() == 3) {
    const std::optional<int32_t> skill = ParseNumber<int32_t>(args[1]);
    const std::optional<int32_t> level = ParseNumber<int32_t>(args[2]);
    if (!skill || !level || *skill <= 0 || *skill > kLotusCommandMaxSkill ||
        *level <= 0 || *level > kLotusCommandMaxLevel) {
      context.Reply("Give a MobSkill id (1 to {}) and level (1 to {}).",
                    kLotusCommandMaxSkill, kLotusCommandMaxLevel);
      return;
    }
    signal = game::constants::kLotusCastSignal;
    detail = (int64_t{*skill} * game::constants::kLotusCastSkillUnit) + *level;
  } else {
    context.Reply("!lotus skip | laser reverse|faster|slower | cast <skill> "
                  "<level>");
    return;
  }
  const int64_t value =
      (detail * game::constants::kEncounterSignalDetailUnit) +
      user.character_id();
  if (!instance->SignalEncounter(field->field_id(), signal, value,
                                 game::field::FieldClock::now())) {
    context.Reply("The fight here took no Lotus signal.");
    return;
  }
  context.Reply("Lotus signal sent; the log says what the fight did.");
}

}  // namespace lonems::command
