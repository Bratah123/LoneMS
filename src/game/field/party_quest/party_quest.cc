#include "game/field/party_quest/party_quest.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/level.h"
#include "game/character/timed_record.h"
#include "game/constants/character/timed_record_constants.h"
#include "game/constants/instance/monster_park_constants.h"
#include "game/constants/instance/party_quest_constants.h"
#include "game/evolving/evolving_system.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/field/party_quest/pq_entry.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/inventory/inventory.h"
#include "game/item/item.h"
#include "game/reward_box/reward_box.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/server_settings.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/social/user_mini_room.h"
#include "user/social/user_party.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/p_quest_info.h"
#include "wz/reactor_info.h"

namespace lonems::game::field {

namespace {

using constants::kMaxPartyQuestStages;

// CField_KillCount 0x80A4A0, the field type LP 404 is drawn in
constexpr int32_t kKillCountFieldType = 34;
// CMapLoadable::MakeObj 0xA5F660 -> state 0, the obj node itself
constexpr int32_t kGateOpenState = 0;

constexpr user::UserActivities kPartyQuestEntryBlockers{
    user::UserActivity::kTrunkMove, user::UserActivity::kMiniRoomSave,
    user::UserActivity::kRewardBoxClaim, user::UserActivity::kMiniRoom};

void ShowPartyQuestCashGain(user::User& user,
                            const user::ExchangePoints& points) {
  if (points.nx_credit > 0) {
    user.socket().SendPacket(net::packets::wvs_context::ScriptProgressMessage(
        std::format("You have gained {} NX Credit.", points.nx_credit)));
  }
  if (points.maple_point > 0) {
    user.socket().SendPacket(net::packets::wvs_context::ScriptProgressMessage(
        std::format("You have gained {} Maple Points.", points.maple_point)));
  }
  if (points.vote_point > 0) {
    user.socket().SendPacket(net::packets::wvs_context::ScriptProgressMessage(
        std::format("You have gained {} Vote Points.", points.vote_point)));
  }
  if (points.donation_point > 0) {
    user.socket().SendPacket(
        net::packets::wvs_context::ScriptProgressMessage(std::format(
            "You have gained {} Donation Points.", points.donation_point)));
  }
}

// A kKillTotal stage counts toward both goals, so one line shows both
void ShowStageDamageProgress(const FieldInstance& instance,
                             const PartyQuestStage& stage,
                             const int32_t kill_total, const int64_t damage) {
  Field* field = instance.FindField(stage.field_id);
  if (field == nullptr) {
    return;
  }
  const std::string text =
      stage.clear == StageClearKind::kKillTotal
          ? std::format("Monsters defeated: {} / {}    Damage dealt: {} / {}",
                        std::min(kill_total, stage.kill_total),
                        stage.kill_total, damage, stage.damage_goal)
          : std::format("Damage dealt: {} / {}", damage, stage.damage_goal);
  field->user_pool().Broadcast(
      net::packets::wvs_context::ReplacingScreenMessage(text));
}

std::string_view CharacterName(const user::User& user) {
  return user.character_data().character_stat().character_name;
}

int32_t ParseCount(const std::string_view text) {
  const int32_t value = util::ParseInt32Prefix(text);
  return value > 0 ? value : 0;
}

std::string DailyRecordKey(const PartyQuestDefinition& definition) {
  if (!definition.daily_key.empty()) {
    return definition.daily_key;
  }
  return std::format("{}{}", constants::kPartyQuestDailyRecordPrefix,
                     definition.name);
}

net::packets::field::TransferFieldReqIgnoredCode TransferFieldCodeOf(
    const std::string_view name) {
  using net::packets::field::TransferFieldReqIgnoredCode;
  if (name == "partyMembersOnly") {
    return TransferFieldReqIgnoredCode::kPartyMembersOnly;
  }
  if (name == "partyLeaderOnly") {
    return TransferFieldReqIgnoredCode::kPartyLeaderOnly;
  }
  if (name == "partyNotGathered") {
    return TransferFieldReqIgnoredCode::kPartyNotGathered;
  }
  if (name == "entranceTimeExpired") {
    return TransferFieldReqIgnoredCode::kEntranceTimeExpired;
  }
  if (name == "reformParty") {
    return TransferFieldReqIgnoredCode::kReformParty;
  }
  if (name == "cannotGoThere") {
    return TransferFieldReqIgnoredCode::kCannotGoThere;
  }
  return TransferFieldReqIgnoredCode::kPortalClosed;
}

// False when the items stayed: the inventory refused the change
bool StripItems(user::User& user, const PartyQuestDefinition& definition) {
  std::array<user::ItemDelta, constants::kMaxPartyQuestStripItems> stripped{};
  size_t count = 0;
  for (const int32_t item_id : definition.items) {
    const int32_t held =
        inventory::GetItemCount(user.character_data(), item_id);
    if (held > 0 && count < stripped.size()) {
      stripped[count++] = {.item_id = item_id, .count = -held};
    }
  }
  if (count == 0) {
    return true;
  }
  if (user.inventory().ExchangeItems(std::span(stripped).first(count), 0,
                                     false)) {
    util::LogWarn("[PartyQuest] {}: the items of character {} stayed",
                  definition.name, user.character_id());
    return false;
  }
  util::LogInfo("[PartyQuest] {}: took {} item kinds from character {}",
                definition.name, count, user.character_id());
  return true;
}

struct PartyQuestRulesRegistration {
  std::string_view event;
  PartyQuestRulesFactory factory = nullptr;
  std::string_view name;
};

struct PartyQuestRulesRegistry {
  std::vector<PartyQuestRulesRegistration> entries;
  bool sorted = false;
};

PartyQuestRulesRegistry& GetPartyQuestRulesRegistry() {
  static PartyQuestRulesRegistry registry;
  return registry;
}

bool IsKillCountField(const Field& field) {
  return field.field_template().field_type() == kKillCountFieldType;
}

std::optional<std::string> CheckStage(const PartyQuestDefinition& definition,
                                      const PartyQuestStage& stage) {
  const wz::FieldTemplate* field =
      wz::FieldInfo::Get().GetField(stage.field_id);
  if (field == nullptr ||
      !std::ranges::contains(definition.fields, stage.field_id)) {
    return std::format("stage field {} is not one of the event's fields",
                       stage.field_id);
  }
  if (stage.exits.size() > constants::kMaxPartyQuestStageExits ||
      stage.kill_goals.size() > constants::kMaxPartyQuestStageGoals ||
      stage.reveals.size() > constants::kMaxPartyQuestReveals ||
      stage.gate_objs.size() > constants::kMaxPartyQuestReveals) {
    return std::format("stage field {} lists too many exits, goals or reveals",
                       stage.field_id);
  }
  for (const StageExit& exit : stage.exits) {
    if (field->GetPortalByName(exit.portal) == nullptr) {
      return std::format("field {} has no portal '{}'", stage.field_id,
                         exit.portal);
    }
    if (exit.leaves ? wz::FieldInfo::Get().GetField(exit.to) == nullptr ||
                          std::ranges::contains(definition.fields, exit.to)
                    : !std::ranges::contains(definition.fields, exit.to)) {
      return std::format(
          "exit '{}' leads to {}: a leaves exit needs a field outside the "
          "run, any other one of the run's fields",
          exit.portal, exit.to);
    }
  }
  const bool total = stage.clear == StageClearKind::kKillTotal;
  if (total && (stage.kill_total <= 0 || stage.kill_goals.empty())) {
    return std::format("stage field {} clears by killTotal with no goal",
                       stage.field_id);
  }
  if (stage.damage_goal < 0) {
    return std::format("stage field {} has a negative damage goal",
                       stage.field_id);
  }
  for (const StageKillGoal& goal : stage.kill_goals) {
    if (wz::MobInfo::Get().GetMobTemplate(goal.template_id) == nullptr ||
        (total ? goal.count != 0 : goal.count <= 0)) {
      return std::format("kill goal {} x{} is not a mob and count",
                         goal.template_id, goal.count);
    }
  }
  if (stage.clear == StageClearKind::kKillCount && stage.kill_goals.empty()) {
    return std::format("stage field {} clears by killCount with no goal",
                       stage.field_id);
  }
  if (stage.clear == StageClearKind::kReactor &&
      (wz::ReactorInfo::Get().GetReactorTemplate(
           stage.reactor_goal.template_id) == nullptr ||
       stage.reactor_goal.count <= 0)) {
    return std::format("stage field {} reactor goal {} is not a reactor",
                       stage.field_id, stage.reactor_goal.template_id);
  }
  for (const std::string_view path : {stage.clear_screen, stage.clear_sound}) {
    if (path.size() > constants::kMaxPartyQuestEffectPathLength) {
      return std::format("stage field {} has a clear effect path over {} bytes",
                         stage.field_id,
                         constants::kMaxPartyQuestEffectPathLength);
    }
  }
  for (const StageReveal& reveal : stage.reveals) {
    if (std::ranges::none_of(field->reactors(),
                             [&reveal](const wz::FieldReactor& reactor) {
                               return reactor.name == reveal.name;
                             })) {
      return std::format("field {} has no reactor named '{}'", stage.field_id,
                         reveal.name);
    }
  }
  if (stage.exp < 0 || stage.exp_percent < 0 ||
      stage.exp_percent > util::kPercent) {
    return std::format("stage field {} has a negative EXP or percent",
                       stage.field_id);
  }
  return std::nullopt;
}

}  // namespace

int32_t PartyQuestDefinition::StageIndexOf(const int32_t field_id) const {
  for (size_t index = 0; index < stages.size(); ++index) {
    if (stages[index].field_id == field_id) {
      return static_cast<int32_t>(index);
    }
  }
  return -1;
}

bool PartyQuestDefinition::IsEntryField(const int32_t field_id) const {
  return std::ranges::contains(entry_fields, field_id);
}

bool PartyQuestDefinition::IsStripItem(const int32_t item_id) const {
  return std::ranges::contains(items, item_id);
}

std::optional<std::string> CompletePartyQuestDefinition(
    PartyQuestDefinition& definition) {
  if (definition.pquest == 0) {
    if (!definition.script_level_min || !definition.script_member_max) {
      return "a party quest without pquest needs levelMin and memberMax";
    }
    definition.member_min = 1;
    definition.member_max = 1;
    definition.level_min = *definition.script_level_min;
    definition.level_max = definition.script_level_max.value_or(0);
  } else {
    const wz::PQInfo* info =
        wz::PQuestInfo::Get().GetPartyQuestInfo(definition.pquest);
    if (info == nullptr) {
      return std::format("pquest {} is not in PQuest.img", definition.pquest);
    }
    definition.member_min = std::max(info->member_min, 1);
    definition.member_max =
        std::clamp(info->member_max, definition.member_min,
                   static_cast<int32_t>(world::party::kMaxPartyMembers));
    definition.level_min =
        definition.script_level_min.value_or(std::max(info->level_min, 1));
    definition.level_max =
        definition.script_level_max.value_or(std::max(info->level_max, 0));
    definition.daily_challenge = info->daily_challenge;
    if (!definition.time_limit && info->time_out > 0) {
      definition.time_limit = std::chrono::seconds(info->time_out);
    }
  }
  if (!definition.daily_key.empty() &&
      (definition.daily_key.size() > constants::kMaxTimedRecordKeyLength ||
       !character::IsValidTimedRecordKey(definition.daily_key))) {
    return std::format(
        "daily.key must be at most {} bytes of a-z, 0-9, _ and .",
        constants::kMaxTimedRecordKeyLength);
  }
  if (definition.time_limit && definition.time_limit->count() <= 0) {
    definition.time_limit.reset();
  }
  if (definition.pq_entry != nullptr) {
    if (definition.pq_entry->pquest != 0 &&
        definition.pquest != definition.pq_entry->pquest) {
      return "partyQuest.pqEntry's pquest does not match partyQuest.pquest";
    }
    if (definition.record_daily_limit != 0 ||
        definition.record_daily_quest != 0 || !definition.daily_key.empty()) {
      return "partyQuest.daily cannot be combined with partyQuest.pqEntry";
    }
    const PqEntryReward& row = definition.pq_entry->reward;
    PartyQuestClearReward& reward = definition.clear_reward;
    reward.meso = row.meso.value_or(reward.meso);
    reward.nx_credit = row.nx_credit.value_or(reward.nx_credit);
    reward.maple_point = row.maple_point.value_or(reward.maple_point);
    reward.vote_point = row.vote_point.value_or(reward.vote_point);
    reward.donation_point = row.donation_point.value_or(reward.donation_point);
  } else if (definition.daily_challenge != 0) {
    if (definition.record_daily_quest != 0) {
      return "daily.quest conflicts with the PQuest.img dailyChallenge";
    }
    definition.record_daily_limit = 0;
  }
  if (definition.script_member_min) {
    definition.member_min = *definition.script_member_min;
  }
  if (definition.script_member_max) {
    definition.member_max =
        std::max(*definition.script_member_max, definition.member_min);
  }
  if (definition.solo) {
    definition.member_min = 1;
  }
  if (definition.entry_fields.empty() ||
      definition.entry_fields.size() > constants::kMaxPartyQuestEntryFields) {
    return "entryFields must list 1 to 8 fields";
  }
  for (const int32_t field_id : definition.entry_fields) {
    if (wz::FieldInfo::Get().GetField(field_id) == nullptr) {
      return std::format("entry field {} does not exist", field_id);
    }
  }
  if (definition.stages.empty() ||
      definition.stages.size() > kMaxPartyQuestStages) {
    return "stages must list 1 to 16 stages";
  }
  if (definition.items.size() > constants::kMaxPartyQuestStripItems) {
    return "items lists more than 16 items";
  }
  for (const int32_t item_id : definition.items) {
    if (wz::ItemInfo::Get().GetItem(item_id) == nullptr) {
      return std::format("item {} does not exist", item_id);
    }
  }
  for (const inventory::ItemDelta& reward : definition.clear_reward.items) {
    const wz::ItemTemplate* item_template =
        wz::ItemInfo::Get().GetItem(reward.item_id);
    if (item_template == nullptr) {
      return std::format("clearReward item {} does not exist", reward.item_id);
    }
    if (reward.count <= 0 || reward.count > item::GetSlotMax(*item_template)) {
      return std::format("clearReward item {} count must be 1 to its slotMax",
                         reward.item_id);
    }
    if (definition.IsStripItem(reward.item_id)) {
      return std::format(
          "clearReward item {} is in items, so leaving would take it",
          reward.item_id);
    }
  }
  if (definition.shared_pickups.size() >
      constants::kMaxPartyQuestSharedPickups) {
    return "sharedPickups lists more than 16 items";
  }
  for (const int32_t id : definition.shared_pickups) {
    const auto* item = wz::ItemInfo::Get().GetItem(id);
    if (item == nullptr || item->spec_run_on_pickup() != 0 ||
        game::item::GetItemSlotType(id) != game::item::ItemSlotType::kBundle ||
        game::item::IsMonsterCard(id) || evolving::IsCoreItem(id)) {
      return std::format("shared pickup {} must be an inventory bundle", id);
    }
  }
  if (definition.fields.empty() ||
      definition.fields.front() != definition.stages.front().field_id) {
    return "the first of fields must be stage 1's field, where the run starts";
  }
  size_t closed = 0;
  for (size_t index = 0; index < definition.stages.size(); ++index) {
    const PartyQuestStage& stage = definition.stages[index];
    if (definition.StageIndexOf(stage.field_id) !=
        static_cast<int32_t>(index)) {
      return std::format("field {} holds two stages", stage.field_id);
    }
    if (std::optional<std::string> error = CheckStage(definition, stage)) {
      return error;
    }
    if (stage.stay_after_clear &&
        (index + 1 != definition.stages.size() || stage.reward)) {
      return std::format(
          "stage field {} stays after its clear but is not the last stage "
          "or is a reward stage",
          stage.field_id);
    }
    closed += stage.exits.size();
  }
  if (closed > constants::kMaxPartyQuestClosedPortals) {
    return "the stages declare more than 32 exits";
  }
  return std::nullopt;
}

std::string_view PartyQuestRefusalName(const PartyQuestRefusal refusal) {
  switch (refusal) {
    case PartyQuestRefusal::kNoParty:
      return "noParty";
    case PartyQuestRefusal::kNotLeader:
      return "notLeader";
    case PartyQuestRefusal::kNotInEntryField:
      return "notInEntryField";
    case PartyQuestRefusal::kTooFew:
      return "tooFew";
    case PartyQuestRefusal::kTooMany:
      return "tooMany";
    case PartyQuestRefusal::kWholeParty:
      return "wholeParty";
    case PartyQuestRefusal::kLevelTooLow:
      return "levelTooLow";
    case PartyQuestRefusal::kLevelTooHigh:
      return "levelTooHigh";
    case PartyQuestRefusal::kDailyLimit:
      return "dailyLimit";
    case PartyQuestRefusal::kRequiredQuest:
      return "requiredQuest";
    case PartyQuestRefusal::kBusy:
      return "busy";
    case PartyQuestRefusal::kInAnotherRun:
      return "inAnotherRun";
    case PartyQuestRefusal::kAlreadyRunning:
      return "alreadyRunning";
    case PartyQuestRefusal::kChannelFull:
      return "channelFull";
    case PartyQuestRefusal::kTooFast:
      return "tooFast";
    case PartyQuestRefusal::kUnavailable:
      return "unavailable";
    case PartyQuestRefusal::kMemberRule:
      return "memberRule";
  }
  return "unavailable";
}

void StripPartyQuestItems(
    user::User& user,
    const std::span<const std::shared_ptr<const PartyQuestDefinition>>
        definitions) {
  const Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  for (const std::shared_ptr<const PartyQuestDefinition>& definition :
       definitions) {
    if (definition->return_field == field->field_id() ||
        std::ranges::contains(definition->fields, field->field_id())) {
      StripItems(user, *definition);
    }
  }
}

void RegisterPartyQuestRules(const std::string_view event,
                             const PartyQuestRulesFactory factory,
                             const std::string_view name) {
  PartyQuestRulesRegistry& registry = GetPartyQuestRulesRegistry();
  registry.entries.push_back(
      {.event = event, .factory = factory, .name = name});
  registry.sorted = false;
}

bool FreezePartyQuestRules() {
  PartyQuestRulesRegistry& registry = GetPartyQuestRulesRegistry();
  std::ranges::stable_sort(registry.entries, {},
                           &PartyQuestRulesRegistration::event);
  bool ok = true;
  std::vector<PartyQuestRulesRegistration> kept;
  kept.reserve(registry.entries.size());
  for (const PartyQuestRulesRegistration& entry : registry.entries) {
    if (!kept.empty() && kept.back().event == entry.event) {
      util::LogError("[PartyQuest] {} has two rules ({} and {})", entry.event,
                     kept.back().name, entry.name);
      ok = false;
      continue;
    }
    kept.push_back(entry);
  }
  registry.entries = std::move(kept);
  registry.sorted = true;
  util::LogInfo("[PartyQuest] {} party quest rules registered",
                registry.entries.size());
  return ok;
}

std::unique_ptr<PartyQuestRules> CreatePartyQuestRules(
    const std::string_view event) {
  const PartyQuestRulesRegistry& registry = GetPartyQuestRulesRegistry();
  const auto found = std::ranges::lower_bound(
      registry.entries, event, {}, &PartyQuestRulesRegistration::event);
  if (!registry.sorted || found == registry.entries.end() ||
      found->event != event) {
    return nullptr;
  }
  return found->factory();
}

std::string PartyQuestBlockText(const PartyQuestBlock& block) {
  switch (block.refusal) {
    case PartyQuestRefusal::kNoParty:
      return "You need to be in a party to enter.";
    case PartyQuestRefusal::kNotLeader:
      return "Only the party leader can start this.";
    case PartyQuestRefusal::kNotInEntryField:
      return "You cannot start this from here.";
    case PartyQuestRefusal::kTooFew:
      return "Your party does not have enough members here.";
    case PartyQuestRefusal::kTooMany:
      return "Your party has too many members here.";
    case PartyQuestRefusal::kWholeParty:
      return "Every party member must be in this map.";
    case PartyQuestRefusal::kLevelTooLow:
      return std::format("{}'s level is too low.", block.name);
    case PartyQuestRefusal::kLevelTooHigh:
      return std::format("{}'s level is too high.", block.name);
    case PartyQuestRefusal::kDailyLimit:
      return std::format("{} has no entries left today.", block.name);
    case PartyQuestRefusal::kRequiredQuest:
      return std::format("{} has not finished the required quest.", block.name);
    case PartyQuestRefusal::kBusy:
      return std::format("{} is busy right now.", block.name);
    case PartyQuestRefusal::kInAnotherRun:
      return std::format("{} is already in a party quest.", block.name);
    case PartyQuestRefusal::kAlreadyRunning:
      return "Your party is already in this party quest.";
    case PartyQuestRefusal::kChannelFull:
      return "Every room is in use. Try again later.";
    case PartyQuestRefusal::kTooFast:
      return "Please wait a moment and try again.";
    case PartyQuestRefusal::kMemberRule:
      return block.name;
    case PartyQuestRefusal::kUnavailable:
      break;
  }
  return "This party quest is not available.";
}

std::expected<PartyQuestAdmission, PartyQuestBlock> CheckPartyQuestEntry(
    const PartyQuestDefinition& definition, user::User& requester,
    const FieldManager& manager, const PartyQuestEntryOptions options) {
  const auto block = [](const PartyQuestRefusal refusal,
                        const user::User* who = nullptr) {
    return std::unexpected(PartyQuestBlock{
        .refusal = refusal,
        .name =
            who != nullptr ? std::string(CharacterName(*who)) : std::string()});
  };
  const world::party::PartyMembers& party = requester.party().party_members();
  const Field* field = requester.field();
  if (field == nullptr) {
    return block(PartyQuestRefusal::kNotInEntryField);
  }
  if (party.party_id == 0 && !definition.solo) {
    return block(PartyQuestRefusal::kNoParty);
  }
  if (party.party_id != 0 && definition.leader_only &&
      party.leader_id != requester.character_id()) {
    return block(PartyQuestRefusal::kNotLeader);
  }
  if (!options.ignore_entry_field &&
      !definition.IsEntryField(field->field_id())) {
    return block(PartyQuestRefusal::kNotInEntryField);
  }
  PartyQuestAdmission admission;
  admission.party_id = party.party_id;
  admission.members[admission.count++] = &requester;
  size_t in_party = 1;
  for (const uint32_t member : party.character_ids) {
    if (member == 0 || member == requester.character_id()) {
      continue;
    }
    ++in_party;
    if (user::User* other = field->user_pool().Find(member);
        other != nullptr && admission.count < admission.members.size()) {
      admission.members[admission.count++] = other;
    }
  }
  if (definition.whole_party && admission.count < in_party) {
    return block(PartyQuestRefusal::kWholeParty);
  }
  if (std::cmp_less(admission.count, definition.member_min)) {
    return block(PartyQuestRefusal::kTooFew);
  }
  if (std::cmp_greater(admission.count, definition.member_max)) {
    return block(PartyQuestRefusal::kTooMany);
  }
  const std::chrono::system_clock::time_point wall_now =
      std::chrono::system_clock::now();
  const int32_t daily_limit = PartyQuestDailyLimit(definition);
  const std::unique_ptr<PartyQuestRules> rules =
      options.ignore_daily ? nullptr : CreatePartyQuestRules(definition.name);
  int64_t level_sum = 0;
  for (const user::User* member : admission.users()) {
    const int32_t level = member->character_data().character_stat().level;
    level_sum += level;
    if (level < definition.level_min) {
      return block(PartyQuestRefusal::kLevelTooLow, member);
    }
    if (definition.level_max != 0 && level > definition.level_max) {
      return block(PartyQuestRefusal::kLevelTooHigh, member);
    }
    if (rules != nullptr) {
      if (std::optional<std::string> line = rules->CheckMember(*member)) {
        return std::unexpected(PartyQuestBlock{
            .refusal = PartyQuestRefusal::kMemberRule, .name = *line});
      }
    }
    if (member->dead() || member->mini_room().mini_room_sn() != 0 ||
        member->Busy(kPartyQuestEntryBlockers)) {
      return block(PartyQuestRefusal::kBusy, member);
    }
    const FieldInstance* other = manager.InstanceOf(member->character_id());
    if (other != nullptr && other->party_quest() != nullptr) {
      return block(PartyQuestRefusal::kInAnotherRun, member);
    }
    if (!options.ignore_daily && daily_limit > 0 &&
        PartyQuestDailyCount(member->character_data(), definition, wall_now) >=
            daily_limit) {
      return block(PartyQuestRefusal::kDailyLimit, member);
    }
    if (definition.required_quest != 0 &&
        !std::ranges::contains(member->character_data().quest_complete(),
                               definition.required_quest,
                               &character::QuestComplete::quest_id)) {
      return block(PartyQuestRefusal::kRequiredQuest, member);
    }
  }
  if (admission.party_id != 0) {
    for (const std::unique_ptr<FieldInstance>& instance : manager.instances()) {
      const PartyQuestRun* run = instance->party_quest();
      if (instance->open() && run != nullptr &&
          run->party_id() == admission.party_id &&
          run->definition().name == definition.name) {
        return block(PartyQuestRefusal::kAlreadyRunning);
      }
    }
  }
  admission.mob_level = std::clamp(
      static_cast<int32_t>(level_sum / static_cast<int64_t>(admission.count)),
      definition.level_min, constants::kMaxPartyQuestLevel);
  return admission;
}

int32_t PartyQuestDailyLimit(const PartyQuestDefinition& definition) {
  if (definition.pq_entry != nullptr) {
    return definition.pq_entry->limit;
  }
  if (definition.daily_challenge == 0) {
    return definition.record_daily_limit;
  }
  return definition.daily_challenge == constants::kDailyChallengeShortQuest
             ? constants::kDailyChallengeShortLimit
             : constants::kDailyChallengeLimit;
}

int32_t PartyQuestDailyCount(const character::CharacterData& data,
                             const PartyQuestDefinition& definition,
                             const std::chrono::system_clock::time_point now) {
  if (definition.pq_entry != nullptr) {
    return PqEntriesUsed(data, *definition.pq_entry, now);
  }
  if (definition.record_daily_quest != 0) {
    const uint16_t quest = definition.record_daily_quest;
    return data.GetQuestEx(quest, constants::kDailyChallengeDayKey) ==
                   PqEntryPeriodKey(character::TimedRecordPeriod::kDay, now)
               ? ParseCount(data.GetQuestEx(quest, "count"))
               : 0;
  }
  if (definition.daily_challenge == 0) {
    if (definition.record_daily_limit == 0) {
      return 0;
    }
    return static_cast<int32_t>(
        character::GetTimedRecord(data.records(), DailyRecordKey(definition),
                                  character::TimedRecordPeriod::kDay, now));
  }
  if (data.GetQuestEx(definition.daily_challenge,
                      constants::kDailyChallengeDayKey) !=
      PqEntryPeriodKey(character::TimedRecordPeriod::kDay, now)) {
    return 0;
  }
  return ParseCount(data.GetQuest(definition.daily_challenge));
}

void NormalizePartyQuestDaily(user::User& user, const uint16_t daily_challenge,
                              const std::chrono::system_clock::time_point now) {
  const PqEntryGroup* group =
      PqEntryInfo::Get().FindByDailyChallenge(daily_challenge);
  const character::TimedRecordPeriod period =
      group != nullptr ? group->period : character::TimedRecordPeriod::kDay;
  const std::string current = PqEntryPeriodKey(period, now);
  const character::CharacterData& data = user.character_data();
  if (data.GetQuestEx(daily_challenge, constants::kDailyChallengeDayKey) ==
      current) {
    return;
  }
  user.quests().SetQuestRecord(daily_challenge, "0");
  user.quests().SetQuestEx(daily_challenge, constants::kDailyChallengeDayKey,
                           current);
}

void NormalizePartyQuestDailyOnLoad(
    character::CharacterData& data,
    const std::chrono::system_clock::time_point now) {
  const PqEntryInfo& pq_entries = PqEntryInfo::Get();
  const auto normalize = [&data, &pq_entries, now](const uint16_t quest) {
    if (quest == 0 || data.GetQuest(quest).empty()) {
      return;
    }
    const PqEntryGroup* group = pq_entries.FindByDailyChallenge(quest);
    const character::TimedRecordPeriod period =
        group != nullptr ? group->period : character::TimedRecordPeriod::kDay;
    const std::string current = PqEntryPeriodKey(period, now);
    if (data.GetQuestEx(quest, constants::kDailyChallengeDayKey) == current) {
      return;
    }
    data.SetQuest(quest, "0");
    static_cast<void>(
        data.SetQuestEx(quest, constants::kDailyChallengeDayKey, current));
  };
  for (const wz::PQInfo& info : wz::PQuestInfo::Get().infos()) {
    normalize(info.daily_challenge);
  }
  normalize(constants::kMonsterParkClearRecord);
}

void SetPartyQuestDailyCount(user::User& user,
                             const PartyQuestDefinition& definition,
                             const int32_t count,
                             const std::chrono::system_clock::time_point now) {
  if (definition.pq_entry != nullptr) {
    SetPqEntryCount(user, *definition.pq_entry, count, now);
    return;
  }
  const std::string today =
      PqEntryPeriodKey(character::TimedRecordPeriod::kDay, now);
  if (definition.record_daily_quest != 0) {
    user.quests().SetQuestEx(definition.record_daily_quest, "count",
                             std::to_string(count));
    user.quests().SetQuestEx(definition.record_daily_quest,
                             constants::kDailyChallengeDayKey, today);
    return;
  }
  if (definition.daily_challenge == 0) {
    static_cast<void>(user.quests().SetTimedRecord(
        DailyRecordKey(definition), character::TimedRecordPeriod::kDay, count,
        now));
    return;
  }
  user.quests().SetQuestRecord(definition.daily_challenge,
                               std::to_string(count));
  user.quests().SetQuestEx(definition.daily_challenge,
                           constants::kDailyChallengeDayKey, today);
}

void ChargePartyQuestDaily(user::User& user,
                           const PartyQuestDefinition& definition,
                           const std::chrono::system_clock::time_point now) {
  if (PartyQuestDailyLimit(definition) == 0) {
    return;
  }
  SetPartyQuestDailyCount(
      user, definition,
      PartyQuestDailyCount(user.character_data(), definition, now) + 1, now);
}

PartyQuestRun::PartyQuestRun(
    std::shared_ptr<const PartyQuestDefinition> definition,
    const PartyQuestStart& start)
    : definition_(std::move(definition)),
      party_id_(start.party_id),
      leader_id_(start.leader_id),
      charge_daily_(start.charge_daily),
      practice_(start.practice),
      rules_(CreatePartyQuestRules(definition_->name)) {
  if (rules_ != nullptr) {
    rules_->Configure(start);
  }
  if (definition_->mob_scaling != PartyQuestMobScaling::kNone) {
    mob_scaler_.emplace(
        std::clamp(rules_ != nullptr ? rules_->MobLevel(start.mob_level)
                                     : start.mob_level,
                   1, constants::kMaxPartyQuestLevel),
        definition_->mob_scaling == PartyQuestMobScaling::kPartyBuffed
            ? mob::BuffedRowModifiers()
            : mob::ChangeableMobModifiers{});
  }
  for (const PartyQuestStage& stage : definition_->stages) {
    const wz::FieldTemplate* field =
        wz::FieldInfo::Get().GetField(stage.field_id);
    for (const StageExit& exit : stage.exits) {
      const wz::Portal* portal =
          field != nullptr ? field->GetPortalByName(exit.portal) : nullptr;
      if (portal != nullptr && closed_count_ < closed_.size()) {
        closed_[closed_count_++] = {.field_id = stage.field_id,
                                    .portal = portal->name};
      }
    }
  }
  if (rules_ != nullptr) {
    rules_->OnRunStart(*this);
  }
}

void PartyQuestRun::CommitAdmission(
    const FieldInstance& instance, user::User& user,
    const std::chrono::system_clock::time_point now) const {
  if (charge_daily_) {
    ChargePartyQuestDaily(user, *definition_, now);
  }
  if (rules_ != nullptr) {
    rules_->OnAdmitted(instance, user);
  }
}

bool PartyQuestRun::IsCleared(const int32_t stage) const {
  return stage >= 0 && std::cmp_less(stage, cleared_.size()) &&
         cleared_[static_cast<size_t>(stage)];
}

uint16_t PartyQuestRun::KillCount(const uint32_t character_id) const {
  for (const KillCountEntry& entry : kill_counts_) {
    if (entry.character_id == character_id) {
      return entry.count;
    }
  }
  return 0;
}

bool PartyQuestRun::IsPortalClosed(const int32_t field_id,
                                   const std::string_view portal) const {
  return std::ranges::any_of(
      closed_portals(), [field_id, portal](const ClosedPortal& closed) {
        return closed.field_id == field_id && closed.portal == portal;
      });
}

const StageExit* PartyQuestRun::FindExit(const int32_t field_id,
                                         const std::string_view portal) const {
  const int32_t stage = definition_->StageIndexOf(field_id);
  if (stage < 0) {
    return nullptr;
  }
  for (const StageExit& exit :
       definition_->stages[static_cast<size_t>(stage)].exits) {
    if (exit.portal == portal) {
      return &exit;
    }
  }
  return nullptr;
}

bool PartyQuestRun::ClosePortal(const int32_t field_id,
                                const std::string_view portal) {
  if (IsPortalClosed(field_id, portal)) {
    return true;
  }
  const wz::FieldTemplate* field = wz::FieldInfo::Get().GetField(field_id);
  const wz::Portal* found =
      field != nullptr ? field->GetPortalByName(portal) : nullptr;
  if (found == nullptr || closed_count_ == closed_.size()) {
    return false;
  }
  closed_[closed_count_++] = {.field_id = field_id, .portal = found->name};
  return true;
}

void PartyQuestRun::OpenPortal(const int32_t field_id,
                               const std::string_view portal) {
  for (size_t index = 0; index < closed_count_; ++index) {
    if (closed_[index].field_id == field_id &&
        closed_[index].portal == portal) {
      closed_[index] = closed_[--closed_count_];
      return;
    }
  }
}

bool PartyQuestRun::IsBoundTo(const user::User& user) const {
  return party_id_ == 0 || user.party().party_members().party_id == party_id_;
}

void PartyQuestRun::OnUserEntered(FieldInstance& instance, user::User& user,
                                  const int32_t field_id,
                                  const FieldClock::time_point now) {
  if (!IsBoundTo(user)) {
    Eject(instance, user.character_id(), "not in the bound party");
    return;
  }
  if (rules_ != nullptr && user.field() != nullptr &&
      user.field()->field_id() == field_id) {
    rules_->OnUserEntered(instance, user, field_id);
  }
  const uint16_t kills = KillCount(user.character_id());
  if (const Field* field = user.field();
      kills > 0 && field != nullptr && IsKillCountField(*field)) {
    user.socket().SendPacket(net::packets::field::FieldKillCount(kills));
  }
  const int32_t stage = definition_->StageIndexOf(field_id);
  if (stage < 0) {
    ShowRunTo(instance, user, field_id);
    return;
  }
  if (stage > stage_ && phase_ == PartyQuestPhase::kRunning) {
    if (stage != stage_ + 1 || (stage_ >= 0 && !IsCleared(stage_))) {
      const int32_t current =
          definition_->stages[static_cast<size_t>(std::max(stage_, 0))]
              .field_id;
      util::LogWarn(
          "[Instance {}] {}: character {} reached stage {} out of order, "
          "back to {}",
          instance.id(), instance.name(), user.character_id(), stage + 1,
          current);
      instance.QueueWarp(InstanceWarp{.character_id = user.character_id(),
                                      .field_id = current,
                                      .portal = std::nullopt,
                                      .inside = true,
                                      .living_only = false});
      return;
    }
    StartStage(instance, stage, now);
    if (definition_->pull_party && stage > 0) {
      PullParty(instance, user.character_id(), field_id);
    }
    if (FieldInstanceOwner* owner = instance.owner();
        owner != nullptr && instance.open()) {
      owner->OnStageEnter(instance, user, stage + 1);
    }
  }
  if (stage == stage_ && phase_ == PartyQuestPhase::kReward &&
      instance.FindUser(user.character_id()) != nullptr) {
    RecordClear(user);
  }
  ShowRunTo(instance, user, field_id);
}

void PartyQuestRun::ShowRunTo(FieldInstance& instance, user::User& user,
                              const int32_t field_id) const {
  if (rules_ != nullptr && user.field() != nullptr &&
      user.field()->field_id() == field_id &&
      instance.FindUser(user.character_id()) != nullptr) {
    rules_->OnUserShown(instance, user, field_id);
  }
}

void PartyQuestRun::PullParty(FieldInstance& instance,
                              const uint32_t arrival_id,
                              const int32_t field_id) {
  for (const user::User* member : instance.users()) {
    const Field* field = member->field();
    if (member->character_id() == arrival_id || field == nullptr ||
        field->field_id() == field_id) {
      continue;
    }
    instance.QueueWarp(InstanceWarp{.character_id = member->character_id(),
                                    .field_id = field_id,
                                    .portal = std::nullopt,
                                    .inside = true,
                                    .living_only = false});
  }
  util::LogInfo("[Instance {}] {}: character {} opened field {}, party pulled",
                instance.id(), instance.name(), arrival_id, field_id);
}

void PartyQuestRun::RecordClear(user::User& user) {
  const bool records_nothing =
      definition_->clear_record == 0 && definition_->party_points == 0 &&
      definition_->clear_reward.empty() && rules_ == nullptr;
  if (records_nothing ||
      std::ranges::contains(recorded_, user.character_id())) {
    return;
  }
  auto* const free = std::ranges::find(recorded_, 0U);
  if (free == recorded_.end()) {
    return;
  }
  *free = user.character_id();
  // Finish also ends a run its script gave up on, which pays nothing
  if (definition_->party_points > 0 && IsPlayCleared()) {
    user.quests().GainPoints(constants::kPartyQuestPointQuest,
                             definition_->party_points, "Party Points");
  }
  if (IsPlayCleared() && !practice_) {
    PayClearReward(user);
  }
  if (definition_->clear_record == 0) {
    return;
  }
  const int32_t clears = ParseCount(user.character_data().GetQuestEx(
      definition_->clear_record, constants::kPartyQuestClearKey));
  user.quests().SetQuestEx(definition_->clear_record,
                           constants::kPartyQuestClearKey,
                           std::to_string(clears + 1));
  RecordBestTime(user);
}

void PartyQuestRun::RecordClearAtLeavesExit(user::User& user) {
  if (IsPlayCleared()) {
    RecordClear(user);
  }
}

void PartyQuestRun::PayClearReward(user::User& user) const {
  PartyQuestClearReward reward = definition_->clear_reward;
  if (rules_ != nullptr) {
    rules_->AdjustClearReward(user, reward);
  }
  std::erase_if(reward.items, [](const inventory::ItemDelta& item) {
    return item.count <= 0;
  });
  const server::ServerSettings& settings = server::GetServerSettings();
  const user::ExchangePoints points{
      .maple_point = settings.ApplyNxRate(std::max(reward.maple_point, 0)),
      .vote_point = std::max(reward.vote_point, 0),
      .donation_point = std::max(reward.donation_point, 0),
      .nx_credit = settings.ApplyNxRate(std::max(reward.nx_credit, 0))};
  const int32_t meso = std::max(reward.meso, 0);
  if (meso == 0 && points.maple_point == 0 && points.vote_point == 0 &&
      points.donation_point == 0 && points.nx_credit == 0 &&
      reward.items.empty()) {
    return;
  }
  user::UserInventory& user_inventory = user.inventory();
  const std::optional<inventory::InventoryError> refused =
      user_inventory.ExchangeItems(reward.items, meso, true, points);
  if (!refused) {
    ShowPartyQuestCashGain(user, points);
    return;
  }
  util::LogInfo(
      "[PartyQuest] {}: the clear reward of character {} was refused whole "
      "(error {}), paying it part by part",
      definition_->name, user.character_id(), std::to_underlying(*refused));
  const reward_box::RewardBoxGrant grant{
      .date_start = 0,
      .date_end = 0,
      .title = "Party Quest reward",
      .description = "The part of a party quest reward you could not take."};
  const int64_t now = util::NowUnixMillis();
  bool boxed = false;
  const auto box = [&](const reward_box::RewardBoxItem& item) {
    if (const std::optional<std::string_view> error =
            user_inventory.GiveRewardBox(item)) {
      util::LogError(
          "[PartyQuest] {}: reward box entry of item {} x{}, meso {}, Maple "
          "Points {} for character {} lost: {}",
          definition_->name, item.item_id, item.count, item.meso,
          item.maple_point, user.character_id(), *error);
      return;
    }
    boxed = true;
  };
  if (!reward.items.empty() &&
      user_inventory.ExchangeItems(reward.items, 0, true, {}).has_value()) {
    for (const inventory::ItemDelta& item : reward.items) {
      box(reward_box::MakeGameItemReward(item.item_id, item.count, grant, now));
    }
  }
  if (meso > 0) {
    if (user_inventory.CanIncMoney(meso)) {
      static_cast<void>(user_inventory.IncMoney(meso, true));
    } else {
      box(reward_box::MakeMesoReward(meso, grant, now));
    }
  }
  if (points.maple_point > 0) {
    const user::ExchangePoints maple_point{.maple_point = points.maple_point};
    if (user_inventory.ExchangeItems({}, 0, false, maple_point).has_value()) {
      box(reward_box::MakeMaplePointReward(points.maple_point, grant, now));
    } else {
      ShowPartyQuestCashGain(user, maple_point);
    }
  }
  const auto pay_unboxed = [&](const user::ExchangePoints& part,
                               const int32_t amount,
                               const std::string_view currency) {
    if (amount <= 0) {
      return;
    }
    if (const std::optional<inventory::InventoryError> error =
            user_inventory.ExchangeItems({}, 0, false, part)) {
      util::LogError("[PartyQuest] {}: {} {} for character {} lost (error {})",
                     definition_->name, amount, currency, user.character_id(),
                     std::to_underlying(*error));
    } else {
      ShowPartyQuestCashGain(user, part);
    }
  };
  pay_unboxed({.nx_credit = points.nx_credit}, points.nx_credit, "NX Credit");
  pay_unboxed({.vote_point = points.vote_point}, points.vote_point,
              "Vote Points");
  pay_unboxed({.donation_point = points.donation_point}, points.donation_point,
              "Donation Points");
  if (boxed) {
    user.socket().SendPacket(net::packets::user::UserChatMsg(
        net::packets::user::ChatLogType::kSystem,
        "Part of the party quest reward did not fit, so it went to your "
        "reward box."));
  }
}

void PartyQuestRun::RecordBestTime(user::User& user) const {
  if (untimed_ || !play_time_) {
    return;
  }
  const uint16_t quest = definition_->clear_record;
  const character::CharacterData& data = user.character_data();
  const auto played = std::chrono::ceil<std::chrono::seconds>(*play_time_);
  const std::string_view stored_min =
      data.GetQuestEx(quest, constants::kPartyQuestBestMinKey);
  if (!stored_min.empty()) {
    const std::chrono::seconds best =
        std::chrono::minutes(ParseCount(stored_min)) +
        std::chrono::seconds(ParseCount(
            data.GetQuestEx(quest, constants::kPartyQuestBestSecKey)));
    if (played >= best) {
      return;
    }
  }
  const auto minutes = std::chrono::floor<std::chrono::minutes>(played);
  const std::chrono::year_month_day date{
      std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now())};
  user.quests().SetQuestEx(quest, constants::kPartyQuestBestMinKey,
                           std::to_string(minutes.count()));
  user.quests().SetQuestEx(quest, constants::kPartyQuestBestSecKey,
                           std::to_string((played - minutes).count()));
  user.quests().SetQuestEx(
      quest, constants::kPartyQuestBestDateKey,
      std::format("{:04}/{:02}/{:02}", static_cast<int>(date.year()),
                  static_cast<unsigned>(date.month()),
                  static_cast<unsigned>(date.day())));
}

void PartyQuestRun::MarkPlayCleared(const FieldClock::time_point now) {
  if (!play_time_ && run_start_) {
    play_time_ = now - *run_start_;
  }
}

bool PartyQuestRun::IsPlayCleared() const {
  for (size_t index = definition_->stages.size(); index > 0; --index) {
    if (!definition_->stages[index - 1].reward) {
      return cleared_[index - 1];
    }
  }
  return false;
}

void PartyQuestRun::StartStage(FieldInstance& instance, const int32_t stage,
                               const FieldClock::time_point now) {
  stage_ = stage;
  goal_kills_.fill(0);
  reactor_goal_count_ = 0;
  kill_total_ = 0;
  stage_damage_ = 0;
  damage_clear_queued_ = false;
  const PartyQuestStage& definition =
      definition_->stages[static_cast<size_t>(stage)];
  if (!run_end_ && definition_->time_limit) {
    run_end_ = now + *definition_->time_limit;
  }
  if (!run_start_) {
    run_start_ = now;
  }
  std::optional<FieldClock::time_point> stage_end;
  if (definition.time_limit) {
    stage_end = now + *definition.time_limit;
    // A reward stage's own clock replaces whatever the run clock has left
    if (definition.reward) {
      run_end_.reset();
    }
  }
  ShowStageClock(instance, stage_end, now);
  if (definition.reward) {
    cleared_[static_cast<size_t>(stage)] = true;
    for (const StageExit& exit : definition.exits) {
      OpenPortal(definition.field_id, exit.portal);
    }
    phase_ = PartyQuestPhase::kReward;
    MarkPlayCleared(now);
  }
  util::LogInfo("[Instance {}] {}: stage {} starts in field {}", instance.id(),
                instance.name(), stage + 1, definition.field_id);
}

void PartyQuestRun::ShowStageClock(
    FieldInstance& instance,
    const std::optional<FieldClock::time_point> stage_end,
    const FieldClock::time_point now) {
  std::optional<FieldClock::time_point> end = run_end_;
  if (stage_end && (!end || *stage_end < *end)) {
    end = stage_end;
  }
  if (!end) {
    instance.ClearTimeLimit();
    return;
  }
  instance.SetTimeLimit(
      std::chrono::ceil<std::chrono::seconds>(std::max(*end - now, {})), now);
}

void PartyQuestRun::OnUserLeft(FieldInstance& instance,
                               const uint32_t character_id,
                               const FieldClock::time_point now) {
  if (instance.FindUser(character_id) != nullptr) {
    return;
  }
  CheckBelowMin(instance, now);
}

void PartyQuestRun::CheckBelowMin(FieldInstance& instance,
                                  const FieldClock::time_point now) {
  if (!definition_->close_below_min || phase_ != PartyQuestPhase::kRunning) {
    return;
  }
  const size_t inside = instance.user_count();
  if (std::cmp_less(inside, definition_->member_min)) {
    util::LogInfo("[Instance {}] {}: {} members inside, below {}",
                  instance.id(), instance.name(), inside,
                  definition_->member_min);
    Fail(instance, "belowMin", now);
  }
}

void PartyQuestRun::CheckMemberCountAfterEntry(
    FieldInstance& instance, const FieldClock::time_point now) {
  CheckBelowMin(instance, now);
}

void PartyQuestRun::AddKill(const uint32_t character_id) {
  KillCountEntry* entry = nullptr;
  for (KillCountEntry& candidate : kill_counts_) {
    if (candidate.character_id == character_id) {
      entry = &candidate;
      break;
    }
    if (entry == nullptr && candidate.character_id == 0) {
      entry = &candidate;
    }
  }
  if (entry == nullptr) {
    return;
  }
  entry->character_id = character_id;
  if (entry->count < constants::kMaxPartyQuestKillCount) {
    ++entry->count;
    entry->dirty = true;
  }
}

void PartyQuestRun::OnMobDied(FieldInstance& instance,
                              const InstanceMobDied& mob,
                              const FieldClock::time_point now) {
  if (mob.rewarded && mob.killer != 0 && instance.IsMember(mob.killer)) {
    AddKill(mob.killer);
  }
  if (rules_ != nullptr) {
    rules_->OnMobDied(instance, mob);
  }
  const int32_t stage = definition_->StageIndexOf(mob.field_id);
  if (stage < 0 || stage != stage_ || IsCleared(stage) ||
      phase_ != PartyQuestPhase::kRunning) {
    return;
  }
  const PartyQuestStage& definition =
      definition_->stages[static_cast<size_t>(stage)];
  if (definition.clear == StageClearKind::kKillCount && mob.rewarded) {
    for (size_t index = 0; index < definition.kill_goals.size(); ++index) {
      if (definition.kill_goals[index].template_id == mob.template_id) {
        ++goal_kills_[index];
      }
    }
  }
  if (definition.clear == StageClearKind::kKillTotal && mob.rewarded &&
      std::ranges::contains(definition.kill_goals, mob.template_id,
                            &StageKillGoal::template_id)) {
    ++kill_total_;
    if (definition.damage_goal > 0) {
      ShowStageDamageProgress(instance, definition, kill_total_, stage_damage_);
    }
  }
  CheckKillClear(instance, stage, now);
}

void PartyQuestRun::OnMobDamaged(FieldInstance& instance,
                                 const uint32_t attacker,
                                 const int64_t damage) {
  if (stage_ < 0 || IsCleared(stage_) || phase_ != PartyQuestPhase::kRunning ||
      damage <= 0 || damage_clear_queued_) {
    return;
  }
  const PartyQuestStage& definition =
      definition_->stages[static_cast<size_t>(stage_)];
  if (definition.damage_goal <= 0) {
    return;
  }
  const user::User* user = instance.FindUser(attacker);
  if (user == nullptr || user->field() == nullptr ||
      user->field()->field_id() != definition.field_id) {
    return;
  }
  stage_damage_ = std::min(stage_damage_ + damage, definition.damage_goal);
  ShowStageDamageProgress(instance, definition, kill_total_, stage_damage_);
  if (stage_damage_ < definition.damage_goal) {
    return;
  }
  util::LogInfo("[Instance {}] {}: stage {} damage goal {} reached",
                instance.id(), instance.name(), stage_ + 1,
                definition.damage_goal);
  InstancePartyQuestRequest request;
  request.kind = PartyQuestRequestKind::kClearStage;
  request.stage = stage_;
  request.signal.character_id = attacker;
  damage_clear_queued_ = instance.QueuePartyQuestRequest(std::move(request));
}

void PartyQuestRun::ResetStage(FieldInstance& instance,
                               const FieldClock::time_point now) {
  if (stage_ < 0 || phase_ != PartyQuestPhase::kRunning) {
    return;
  }
  const auto index = static_cast<size_t>(stage_);
  const PartyQuestStage& definition = definition_->stages[index];
  cleared_[index] = false;
  for (const StageExit& exit : definition.exits) {
    static_cast<void>(ClosePortal(definition.field_id, exit.portal));
  }
  Field* field = instance.FindField(definition.field_id);
  if (field != nullptr) {
    for (const StageKillGoal& goal : definition.kill_goals) {
      static_cast<void>(
          field->RemoveMobs(goal.template_id, mob::MobLeaveType::kRemove, now));
    }
    field->ResetObjectStates();
  }
  util::LogInfo("[Instance {}] {}: stage {} reset", instance.id(),
                instance.name(), stage_ + 1);
  StartStage(instance, stage_, now);
  FieldInstanceOwner* owner = instance.owner();
  if (owner == nullptr || field == nullptr) {
    return;
  }
  for (user::User* user : instance.users()) {
    if (user->field() == field) {
      owner->OnStageEnter(instance, *user, stage_ + 1);
      return;
    }
  }
}

void PartyQuestRun::CheckKillClear(FieldInstance& instance, const int32_t stage,
                                   const FieldClock::time_point now) {
  const PartyQuestStage& definition =
      definition_->stages[static_cast<size_t>(stage)];
  bool done = false;
  if (definition.clear == StageClearKind::kKill) {
    const Field* field = instance.FindField(definition.field_id);
    done = field != nullptr && std::ranges::none_of(field->mob_pool().mobs(),
                                                    [](const mob::Mob& mob) {
                                                      return !mob.dead();
                                                    });
  } else if (definition.clear == StageClearKind::kKillCount) {
    done = true;
    for (size_t index = 0; index < definition.kill_goals.size(); ++index) {
      done = done && goal_kills_[index] >= definition.kill_goals[index].count;
    }
  } else if (definition.clear == StageClearKind::kKillTotal) {
    done = kill_total_ >= definition.kill_total;
  }
  if (done) {
    ClearStage(instance, now);
  }
}

void PartyQuestRun::OnReactorChanged(FieldInstance& instance,
                                     const InstanceReactorChanged& reactor,
                                     const FieldClock::time_point now) {
  const int32_t stage = definition_->StageIndexOf(reactor.field_id);
  if (stage < 0 || stage != stage_ || IsCleared(stage) ||
      phase_ != PartyQuestPhase::kRunning) {
    return;
  }
  const PartyQuestStage& definition =
      definition_->stages[static_cast<size_t>(stage)];
  const StageReactorGoal& goal = definition.reactor_goal;
  if (definition.clear != StageClearKind::kReactor ||
      goal.template_id != reactor.template_id) {
    return;
  }
  const bool counts = goal.state == kReactorGoalDestroyed
                          ? reactor.destroyed
                          : reactor.state == goal.state;
  if (counts && ++reactor_goal_count_ >= goal.count) {
    ClearStage(instance, now);
  }
}

void PartyQuestRun::OnRequest(FieldInstance& instance,
                              const InstancePartyQuestRequest& request,
                              const FieldClock::time_point now) {
  switch (request.kind) {
    case PartyQuestRequestKind::kClearStage:
      if (request.stage < 0 || request.stage == stage_) {
        ClearStage(instance, now);
      }
      return;
    case PartyQuestRequestKind::kFail:
      Fail(instance, request.signal.name, now);
      return;
    case PartyQuestRequestKind::kQuit:
      Quit(instance, request.signal.character_id);
      return;
    case PartyQuestRequestKind::kEject:
      Eject(instance, request.signal.character_id, request.signal.name);
      return;
    case PartyQuestRequestKind::kLeaderChanged:
      if (definition_->leader_leave == PartyQuestLeaderLeave::kFail &&
          request.signal.character_id != leader_id_ &&
          instance.FindUser(leader_id_) == nullptr) {
        Fail(instance, "leaderLeft", now);
      }
      leader_id_ = request.signal.character_id;
      return;
    case PartyQuestRequestKind::kResetStage:
      if (request.stage == stage_) {
        ResetStage(instance, now);
      }
      return;
    case PartyQuestRequestKind::kSignal:
      if (FieldInstanceOwner* owner = instance.owner();
          owner != nullptr && (phase_ == PartyQuestPhase::kRunning ||
                               phase_ == PartyQuestPhase::kReward)) {
        owner->OnSignal(instance, request.signal);
      }
      return;
  }
}

void PartyQuestRun::ClearStage(FieldInstance& instance,
                               const FieldClock::time_point now) {
  if (stage_ < 0 || IsCleared(stage_) || phase_ != PartyQuestPhase::kRunning) {
    return;
  }
  const auto index = static_cast<size_t>(stage_);
  cleared_[index] = true;
  const PartyQuestStage& stage = definition_->stages[index];
  util::LogInfo("[Instance {}] {}: stage {} cleared", instance.id(),
                instance.name(), stage_ + 1);
  for (const StageExit& exit : stage.exits) {
    OpenPortal(stage.field_id, exit.portal);
  }
  if (Field* field = instance.FindField(stage.field_id)) {
    const UserPool& users = field->user_pool();
    if (!stage.silent_clear) {
      users.Broadcast(net::packets::field::FieldEffectScreen(
          stage.clear_screen.empty() ? constants::kPartyQuestClearScreen
                                     : std::string_view(stage.clear_screen)));
      users.Broadcast(net::packets::field::FieldEffectSound(
          stage.clear_sound.empty() ? constants::kPartyQuestClearSound
                                    : std::string_view(stage.clear_sound)));
    }
    for (const std::string& obj : stage.gate_objs) {
      static_cast<void>(field->SetObjectState(obj, kGateOpenState));
    }
    for (const StageReveal& reveal : stage.reveals) {
      static_cast<void>(
          field->SetReactorStateByName(reveal.name, reveal.state));
    }
    if (stage.exp > 0 || stage.exp_percent > 0) {
      GainPartyExp(instance, stage.exp, stage.exp_percent, stage.field_id);
    }
  }
  if (rules_ != nullptr) {
    rules_->OnStageCleared(instance, stage_);
  }
  if (FieldInstanceOwner* owner = instance.owner(); owner != nullptr) {
    owner->OnStageClear(instance, stage_ + 1);
  }
  const bool last = index + 1 == definition_->stages.size();
  const bool walks_out =
      std::ranges::contains(stage.exits, true, &StageExit::leaves);
  if (phase_ != PartyQuestPhase::kRunning) {
    return;
  }
  if (last && stage.stay_after_clear) {
    StayAfterClear(instance, now);
  } else if ((last || stage.reward) && !stage.time_limit && !walks_out) {
    Finish(instance, now);
  }
}

int64_t PartyQuestRun::GainExp(user::User& user, const int64_t exp,
                               const int32_t percent) {
  int64_t gained = std::max<int64_t>(exp, 0);
  if (percent > 0) {
    const int64_t next = character::GetNextLevelExp(
        user.character_data().character_stat().level);
    if (next > 0) {
      gained += next * percent / util::kPercent;
    }
  }
  if (rules_ != nullptr) {
    gained = rules_->ExpGain(user, gained);
  }
  if (gained <= 0 || !user.stat().IncExp(gained, true)) {
    return 0;
  }
  return gained;
}

void PartyQuestRun::GainPartyExp(FieldInstance& instance, const int64_t exp,
                                 const int32_t percent,
                                 const std::optional<int32_t> field_id) {
  for (const uint32_t member :
       std::vector(instance.members().begin(), instance.members().end())) {
    user::User* user = instance.FindUser(member);
    if (user == nullptr ||
        (field_id && (user->field() == nullptr ||
                      user->field()->field_id() != *field_id))) {
      continue;
    }
    static_cast<void>(GainExp(*user, exp, percent));
  }
}

void PartyQuestRun::Fail(FieldInstance& instance, const std::string_view reason,
                         const FieldClock::time_point now) {
  if (phase_ != PartyQuestPhase::kRunning || !instance.open()) {
    return;
  }
  util::LogInfo("[Instance {}] {}: failed ({})", instance.id(), instance.name(),
                reason);
  if (rules_ != nullptr) {
    rules_->OnRunFailed(instance, reason);
  }
  for (const std::unique_ptr<Field>& field : instance.fields()) {
    field->user_pool().Broadcast(net::packets::field::FieldEffectScreen(
        constants::kPartyQuestFailScreen));
    field->user_pool().Broadcast(
        net::packets::field::FieldEffectSound(constants::kPartyQuestFailSound));
  }
  EndAfterGrace(instance, PartyQuestPhase::kFailing, now);
  if (FieldInstanceOwner* owner = instance.owner(); owner != nullptr) {
    owner->OnFail(instance, reason);
  }
}

void PartyQuestRun::Quit(FieldInstance& instance, const uint32_t character_id) {
  if (!instance.open() || (phase_ != PartyQuestPhase::kRunning &&
                           phase_ != PartyQuestPhase::kReward)) {
    return;
  }
  util::LogInfo("[Instance {}] {}: character {} quit at stage {}",
                instance.id(), instance.name(), character_id, stage_ + 1);
  instance.Finish(FieldInstanceEndReason::kFinished);
}

void PartyQuestRun::Finish(FieldInstance& instance,
                           const FieldClock::time_point now) {
  if (phase_ != PartyQuestPhase::kRunning || !instance.open()) {
    return;
  }
  util::LogInfo("[Instance {}] {}: finished at stage {}", instance.id(),
                instance.name(), stage_ + 1);
  MarkPlayCleared(now);
  for (user::User* user : instance.users()) {
    RecordClear(*user);
  }
  EndAfterGrace(instance, PartyQuestPhase::kFinishing, now);
}

void PartyQuestRun::StayAfterClear(FieldInstance& instance,
                                   const FieldClock::time_point now) {
  util::LogInfo(
      "[Instance {}] {}: stage {} cleared, the party leaves by itself",
      instance.id(), instance.name(), stage_ + 1);
  phase_ = PartyQuestPhase::kReward;
  MarkPlayCleared(now);
  for (user::User* user : instance.users()) {
    RecordClear(*user);
  }
}

void PartyQuestRun::EndAfterGrace(FieldInstance& instance,
                                  const PartyQuestPhase phase,
                                  const FieldClock::time_point now) {
  phase_ = phase;
  instance.SetTimeLimit(constants::kPartyQuestEndGrace, now);
}

bool PartyQuestRun::OnDeadline(FieldInstance& instance,
                               const FieldClock::time_point now) {
  if (phase_ == PartyQuestPhase::kFailing) {
    instance.Finish(FieldInstanceEndReason::kFailed);
    return true;
  }
  if (phase_ == PartyQuestPhase::kFinishing ||
      phase_ == PartyQuestPhase::kReward) {
    instance.Finish(FieldInstanceEndReason::kFinished);
    return true;
  }
  if (stage_ < 0) {
    return false;
  }
  if (run_end_ && now >= *run_end_) {
    if (IsPlayCleared()) {
      Finish(instance, now);
    } else {
      Fail(instance, "runTimeLimit", now);
    }
    return true;
  }
  const auto index = static_cast<size_t>(stage_);
  const PartyQuestStage& stage = definition_->stages[index];
  if (!IsCleared(stage_) && !stage.reward) {
    Fail(instance, "timeLimit", now);
    return true;
  }
  if (index + 1 == definition_->stages.size() || stage.reward) {
    Finish(instance, now);
    instance.Finish(FieldInstanceEndReason::kFinished);
    return true;
  }
  const int32_t next_field = definition_->stages[index + 1].field_id;
  ShowStageClock(instance, std::nullopt, now);
  instance.QueueWarp(InstanceWarp{.character_id = 0,
                                  .field_id = next_field,
                                  .portal = std::nullopt,
                                  .inside = true,
                                  .living_only = false});
  util::LogInfo("[Instance {}] {}: stage {} clock ended, everyone to {}",
                instance.id(), instance.name(), stage_ + 1, next_field);
  return true;
}

void PartyQuestRun::JumpToStage(FieldInstance& instance, const int32_t stage,
                                const FieldClock::time_point now) {
  if (stage < 0 || std::cmp_greater_equal(stage, definition_->stages.size()) ||
      phase_ != PartyQuestPhase::kRunning) {
    return;
  }
  for (int32_t earlier = 0; earlier < stage; ++earlier) {
    cleared_[static_cast<size_t>(earlier)] = true;
    for (const StageExit& exit :
         definition_->stages[static_cast<size_t>(earlier)].exits) {
      OpenPortal(definition_->stages[static_cast<size_t>(earlier)].field_id,
                 exit.portal);
    }
  }
  stage_ = stage - 1;
  untimed_ = untimed_ || stage > 0;
  static_cast<void>(now);
  int32_t arrival = definition_->stages[static_cast<size_t>(stage)].field_id;
  if (stage > 0) {
    // Arrive as the earlier exit does: 14F's stage field is its clear room
    for (const StageExit& exit :
         definition_->stages[static_cast<size_t>(stage - 1)].exits) {
      if (!exit.leaves && exit.to != 0 &&
          instance.FindField(exit.to) != nullptr) {
        arrival = exit.to;
        break;
      }
    }
  }
  instance.QueueWarp(InstanceWarp{.character_id = 0,
                                  .field_id = arrival,
                                  .portal = std::nullopt,
                                  .inside = true,
                                  .living_only = false});
}

void PartyQuestRun::FlushKillCounts(FieldInstance& instance) {
  for (KillCountEntry& entry : kill_counts_) {
    if (!entry.dirty) {
      continue;
    }
    entry.dirty = false;
    const user::User* user = instance.FindUser(entry.character_id);
    if (user != nullptr && user->field() != nullptr &&
        IsKillCountField(*user->field())) {
      user->socket().SendPacket(
          net::packets::field::FieldKillCount(entry.count));
    }
  }
  if (rules_ != nullptr) {
    rules_->FlushDisplay(instance);
  }
}

void PartyQuestRun::OnMemberLeaving(FieldInstance& instance, user::User& user) {
  if (rules_ != nullptr) {
    rules_->OnMemberLeaving(user);
  }
  if (Field* field = user.field()) {
    field->mini_room_pool().OnUserLeave(user);
  }
  StripItems(user, *definition_);
  if (user.character_id() == leader_id_ && party_id_ != 0 &&
      definition_->leader_leave == PartyQuestLeaderLeave::kFail &&
      phase_ == PartyQuestPhase::kRunning) {
    InstancePartyQuestRequest request;
    request.kind = PartyQuestRequestKind::kFail;
    request.signal.name = "leaderLeft";
    request.signal.character_id = user.character_id();
    static_cast<void>(instance.QueuePartyQuestRequest(std::move(request)));
  }
  for (KillCountEntry& entry : kill_counts_) {
    if (entry.character_id == user.character_id()) {
      entry = {};
    }
  }
  if (!definition_->rejoin) {
    instance.RemoveMember(user.character_id());
  }
}

void PartyQuestRun::Eject(FieldInstance& instance, const uint32_t character_id,
                          const std::string_view reason) {
  if (instance.FindUser(character_id) == nullptr) {
    return;
  }
  util::LogInfo("[Instance {}] {}: character {} ejected ({})", instance.id(),
                instance.name(), character_id, reason);
  const TransferTarget exit = instance.ExitTarget();
  instance.QueueWarp(InstanceWarp{.character_id = character_id,
                                  .field_id = exit.field_id,
                                  .portal = exit.portal,
                                  .inside = false,
                                  .living_only = false});
}

PartyQuestPortalResult TakePartyQuestPortal(user::User& user,
                                            const std::string_view portal_name,
                                            FieldManager& manager,
                                            const FieldClock::time_point now) {
  using net::packets::field::TransferFieldReqIgnoredCode;
  Field* field = user.field();
  FieldInstance* instance = field != nullptr ? field->instance() : nullptr;
  PartyQuestRun* run = instance != nullptr ? instance->party_quest() : nullptr;
  if (run == nullptr) {
    return PartyQuestPortalResult::kNotRunPortal;
  }
  const int32_t field_id = field->field_id();
  const auto refuse = [&user](const TransferFieldReqIgnoredCode code) {
    user.socket().SendPacket(
        net::packets::field::TransferFieldReqIgnored(code));
    return PartyQuestPortalResult::kAnswered;
  };
  if (run->IsPortalClosed(field_id, portal_name)) {
    return refuse(TransferFieldReqIgnoredCode::kPortalClosed);
  }
  const StageExit* stage_exit = run->FindExit(field_id, portal_name);
  if (stage_exit == nullptr) {
    return PartyQuestPortalResult::kNotRunPortal;
  }
  const wz::Portal* portal =
      field->field_template().GetPortalByName(portal_name);
  if (portal == nullptr || user.dead() ||
      !Field::IsUserAtPortal(user, *portal)) {
    util::LogInfo("[Instance {}] {}: character {} refused at exit '{}'",
                  instance->id(), instance->name(), user.character_id(),
                  portal_name);
    return refuse(TransferFieldReqIgnoredCode::kCannotGoThere);
  }
  if ((run->phase() != PartyQuestPhase::kRunning &&
       run->phase() != PartyQuestPhase::kReward) ||
      !instance->open()) {
    return refuse(TransferFieldReqIgnoredCode::kPortalClosed);
  }
  if (FieldInstanceOwner* owner = instance->owner(); owner != nullptr) {
    const std::optional<std::string> code = owner->ExitCheck(
        *instance, run->definition().StageIndexOf(field_id) + 1,
        user.character_id());
    if (code) {
      return refuse(TransferFieldCodeOf(*code));
    }
  }
  if (!instance->open()) {
    return refuse(TransferFieldReqIgnoredCode::kPortalClosed);
  }
  const StageExit exit = run->rules() != nullptr
                             ? run->rules()->ResolveExit(*instance, *stage_exit)
                             : *stage_exit;
  TransferTarget target;
  target.field_id = exit.to;
  target.instance = exit.leaves ? kSharedInstance : instance->id();
  if (exit.leaves) {
    run->RecordClearAtLeavesExit(user);
    if (run->rules() != nullptr) {
      run->rules()->OnLeavesExit(*instance, user, exit);
    }
  }
  manager.TransferUser(user, target, now);
  return PartyQuestPortalResult::kAnswered;
}

}  // namespace lonems::game::field
