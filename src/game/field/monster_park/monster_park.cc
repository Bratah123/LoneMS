#include "game/field/monster_park/monster_park.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/timed_record.h"
#include "game/constants/instance/monster_park_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/party_quest/party_quest.h"
#include "game/field/party_quest/pq_entry.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/quest/quest_demand.h"
#include "net/client_socket.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/string_info.h"

namespace lonems::game::field {

namespace {

using character::TimedRecordPeriod;
using constants::MonsterParkCourseInfo;
using constants::MonsterParkExtremeInfo;
using constants::MonsterParkTierInfo;

constexpr std::string_view kMonsterParkStageHint =
    "All monsters in the field must be eliminated before you can move to the "
    "next stage.";
constexpr std::string_view kMonsterParkBossReadyLine =
    "Spiegelette wants to show you a boss! Talk to her.";
constexpr int32_t kMonsterParkFinalStage =
    constants::kMonsterParkStageCount - 1;

std::string_view MonsterParkCharacterName(const user::User& user) {
  return user.character_data().character_stat().character_name;
}

int64_t MonsterParkRecord(const character::CharacterData& data,
                          const std::string_view key,
                          const std::chrono::system_clock::time_point now) {
  return character::GetTimedRecord(data.records(), key, TimedRecordPeriod::kDay,
                                   now);
}

bool MonsterParkExchange(user::User& user,
                         const std::span<const inventory::ItemDelta> items,
                         const int64_t money) {
  return !user.inventory().ExchangeItems(items, money, true).has_value();
}

// A placement of the field's life list, of mobs or of the one NPC
const wz::FieldLife* FindMonsterParkLife(const wz::FieldTemplate& field,
                                         const wz::LifeType type,
                                         const int32_t npc_id) {
  for (const wz::FieldLife& life : field.lives()) {
    if (life.type == type && (npc_id == 0 || life.id == npc_id)) {
      return &life;
    }
  }
  return nullptr;
}

bool IsExtremeBossForm(const MonsterParkExtremeInfo& extreme,
                       const int32_t template_id) {
  return template_id >= extreme.boss && template_id <= extreme.boss_last_form;
}

}  // namespace

const MonsterParkTierInfo* MonsterParkTierOf(const int32_t level) {
  for (const MonsterParkTierInfo& tier : constants::kMonsterParkTiers) {
    if (level >= tier.level_min && level <= tier.level_max) {
      return &tier;
    }
  }
  return nullptr;
}

const MonsterParkTierInfo* FindMonsterParkTier(const std::string_view name) {
  for (const MonsterParkTierInfo& tier : constants::kMonsterParkTiers) {
    if (tier.name == name) {
      return &tier;
    }
  }
  return nullptr;
}

const MonsterParkTierInfo& GetMonsterParkTier(
    const constants::MonsterParkTier tier) {
  return constants::kMonsterParkTiers[std::to_underlying(tier)];
}

const MonsterParkCourseInfo* FindMonsterParkCourse(
    const std::string_view slug) {
  for (const MonsterParkCourseInfo& course : constants::kMonsterParkCourses) {
    if (course.slug == slug) {
      return &course;
    }
  }
  return nullptr;
}

const MonsterParkExtremeInfo* FindMonsterParkExtreme(
    const std::string_view slug) {
  for (const MonsterParkExtremeInfo& extreme :
       constants::kMonsterParkExtremes) {
    if (extreme.slug == slug) {
      return &extreme;
    }
  }
  return nullptr;
}

std::string MonsterParkEventName(const MonsterParkCourseInfo& course) {
  return std::format("{}{}", constants::kMonsterParkEventPrefix, course.slug);
}

std::string MonsterParkEventName(const MonsterParkExtremeInfo& extreme) {
  return std::format("{}{}", constants::kMonsterParkExtremeEventPrefix,
                     extreme.slug);
}

int32_t MonsterParkSpecialMobOf(const MonsterParkCourseInfo& course) {
  const wz::MobInfo& mobs = wz::MobInfo::Get();
  const wz::MobTemplate* boss = mobs.GetMobTemplate(course.boss);
  const int32_t boss_level = boss != nullptr ? boss->level() : 0;
  int32_t chosen = constants::kMonsterParkSpecialMobFirst;
  int32_t chosen_level = 0;
  for (int32_t id = constants::kMonsterParkSpecialMobFirst;
       id <= constants::kMonsterParkSpecialMobLast; ++id) {
    const wz::MobTemplate* mob = mobs.GetMobTemplate(id);
    if (mob != nullptr && mob->level() <= boss_level &&
        mob->level() > chosen_level) {
      chosen = id;
      chosen_level = mob->level();
    }
  }
  return chosen;
}

int32_t MonsterParkDailyLimit() {
  if (const PqEntryGroup* group =
          PqEntryInfo::Get().Find(constants::kMonsterParkPqEntryKey)) {
    return group->limit;
  }
  return constants::kMonsterParkDailyEntries;
}

int32_t MonsterParkEntriesToday(
    const character::CharacterData& data,
    const std::chrono::system_clock::time_point now) {
  if (const PqEntryGroup* group =
          PqEntryInfo::Get().Find(constants::kMonsterParkPqEntryKey)) {
    return PqEntriesUsed(data, *group, now);
  }
  return static_cast<int32_t>(
      MonsterParkRecord(data, constants::kMonsterParkEntryRecord, now));
}

void SetMonsterParkEntries(user::User& user, const int32_t count,
                           const std::chrono::system_clock::time_point now) {
  if (const PqEntryGroup* group =
          PqEntryInfo::Get().Find(constants::kMonsterParkPqEntryKey)) {
    SetPqEntryCount(user, *group, count, now);
    return;
  }
  static_cast<void>(user.quests().SetTimedRecord(
      constants::kMonsterParkEntryRecord, TimedRecordPeriod::kDay,
      std::max(count, 0), now));
}

int32_t MonsterParkTicketBuysLeft(
    const character::CharacterData& data,
    const std::chrono::system_clock::time_point now) {
  return std::max<int32_t>(
      constants::kMonsterParkTicketBuysPerDay -
          static_cast<int32_t>(MonsterParkRecord(
              data, constants::kMonsterParkTicketBuyRecord, now)),
      0);
}

void CountMonsterParkClear(user::User& user, const MonsterParkTierInfo& tier,
                           const std::chrono::system_clock::time_point now) {
  NormalizePartyQuestDaily(user, constants::kMonsterParkClearRecord, now);
  const character::CharacterData& data = user.character_data();
  const int32_t clears = std::max(
      util::ParseInt32Prefix(data.GetQuest(constants::kMonsterParkClearRecord)),
      0);
  user.quests().SetQuestRecord(constants::kMonsterParkClearRecord,
                               std::to_string(clears + 1));
  user.quests().OnMobKilled(tier.virtual_mob, 1);
  if (std::ranges::any_of(constants::kMonsterParkRewardsQuests,
                          [&data](const uint16_t quest) {
                            return quest::GetQuestState(data, quest) ==
                                   quest::QuestState::kPerform;
                          })) {
    const int32_t counted = std::max(util::ParseInt32Prefix(data.GetQuestEx(
                                         constants::kMonsterParkRewardsRecord,
                                         constants::kMonsterParkRewardsKey)),
                                     0);
    user.quests().SetQuestEx(constants::kMonsterParkRewardsRecord,
                             constants::kMonsterParkRewardsKey,
                             std::to_string(counted + 1));
  }
  util::LogInfo("[MonsterPark] character {}: clear {} recorded today ({})",
                user.character_id(), clears + 1, tier.name);
}

std::string_view MonsterParkTicketResultName(
    const MonsterParkTicketResult result) {
  switch (result) {
    case MonsterParkTicketResult::kOk:
      return "ok";
    case MonsterParkTicketResult::kMeso:
      return "meso";
    case MonsterParkTicketResult::kLimit:
      return "limit";
    case MonsterParkTicketResult::kFull:
      return "full";
    case MonsterParkTicketResult::kPieces:
      return "pieces";
  }
  return "full";
}

MonsterParkTicketResult BuyMonsterParkTicket(
    user::User& user, const MonsterParkTierInfo& tier,
    const std::chrono::system_clock::time_point now) {
  const character::CharacterData& data = user.character_data();
  if (MonsterParkTicketBuysLeft(data, now) <= 0) {
    return MonsterParkTicketResult::kLimit;
  }
  if (data.character_stat().money < tier.ticket_price) {
    return MonsterParkTicketResult::kMeso;
  }
  const std::array items = {
      inventory::ItemDelta{.item_id = tier.ticket, .count = 1}};
  if (!MonsterParkExchange(user, items, -int64_t{tier.ticket_price})) {
    return MonsterParkTicketResult::kFull;
  }
  const int64_t bought =
      MonsterParkRecord(data, constants::kMonsterParkTicketBuyRecord, now);
  static_cast<void>(
      user.quests().SetTimedRecord(constants::kMonsterParkTicketBuyRecord,
                                   TimedRecordPeriod::kDay, bought + 1, now));
  util::LogInfo("[MonsterPark] character {} bought ticket {} for {} mesos",
                user.character_id(), tier.ticket, tier.ticket_price);
  return MonsterParkTicketResult::kOk;
}

MonsterParkTicketResult ExchangeMonsterParkTicket(
    user::User& user, const MonsterParkTierInfo& tier) {
  if (inventory::GetItemCount(user.character_data(), tier.piece) <
      constants::kMonsterParkPiecesPerTicket) {
    return MonsterParkTicketResult::kPieces;
  }
  const std::array items = {
      inventory::ItemDelta{.item_id = tier.piece,
                           .count = -constants::kMonsterParkPiecesPerTicket},
      inventory::ItemDelta{.item_id = tier.ticket, .count = 1}};
  return MonsterParkExchange(user, items, 0) ? MonsterParkTicketResult::kOk
                                             : MonsterParkTicketResult::kFull;
}

MonsterParkTicketResult ExchangeMonsterParkExtremeTicket(
    user::User& user, const std::chrono::system_clock::time_point now) {
  const character::CharacterData& data = user.character_data();
  const int64_t exchanged = MonsterParkRecord(
      data, constants::kMonsterParkExtremeExchangeRecord, now);
  if (exchanged >= constants::kMonsterParkExtremeExchangesPerDay) {
    return MonsterParkTicketResult::kLimit;
  }
  const int32_t piece =
      GetMonsterParkTier(constants::MonsterParkTier::kBeginner).piece;
  if (inventory::GetItemCount(data, piece) <
      constants::kMonsterParkExtremeExchangePieces) {
    return MonsterParkTicketResult::kPieces;
  }
  const std::array items = {
      inventory::ItemDelta{
          .item_id = piece,
          .count = -constants::kMonsterParkExtremeExchangePieces},
      inventory::ItemDelta{.item_id = constants::kMonsterParkExtremeTicket,
                           .count = 1}};
  if (!MonsterParkExchange(user, items, 0)) {
    return MonsterParkTicketResult::kFull;
  }
  static_cast<void>(user.quests().SetTimedRecord(
      constants::kMonsterParkExtremeExchangeRecord, TimedRecordPeriod::kDay,
      exchanged + 1, now));
  util::LogInfo(
      "[MonsterPark] character {} exchanged pieces for an Extreme "
      "ticket",
      user.character_id());
  return MonsterParkTicketResult::kOk;
}

std::string_view MonsterParkSummonResultName(
    const MonsterParkSummonResult result) {
  switch (result) {
    case MonsterParkSummonResult::kOk:
      return "ok";
    case MonsterParkSummonResult::kNotReady:
      return "notReady";
    case MonsterParkSummonResult::kSummoned:
      return "summoned";
    case MonsterParkSummonResult::kNotHere:
      return "notHere";
  }
  return "notHere";
}

MonsterParkRules::MonsterParkRules(const MonsterParkCourseInfo& course)
    : course_(&course) {}

MonsterParkRules::MonsterParkRules(const MonsterParkExtremeInfo& extreme)
    : extreme_(&extreme) {}

void MonsterParkRules::Configure(const PartyQuestStart& start) {
  charge_ = start.charge_daily;
}

int32_t MonsterParkRules::TicketOf() const {
  return course_ != nullptr ? GetMonsterParkTier(course_->tier).ticket
                            : constants::kMonsterParkExtremeTicket;
}

std::optional<std::string> MonsterParkRules::CheckMember(
    const user::User& member) const {
  const int32_t ticket = TicketOf();
  if (inventory::GetItemCount(member.character_data(), ticket) > 0) {
    return std::nullopt;
  }
  return std::format("{} needs a {} to enter.",
                     MonsterParkCharacterName(member),
                     wz::StringInfo::Get().GetItemName(ticket));
}

void MonsterParkRules::OnAdmitted(const FieldInstance& instance,
                                  user::User& user) {
  if (!charge_) {
    return;
  }
  const int32_t ticket = TicketOf();
  const std::array items = {
      inventory::ItemDelta{.item_id = ticket, .count = -1}};
  if (!user.inventory().ExchangeItems(items, 0, false).has_value()) {
    util::LogInfo("[MonsterPark] {}: character {} gave ticket {}",
                  instance.name(), user.character_id(), ticket);
    return;
  }
  util::LogWarn(
      "[MonsterPark] {}: character {} entered without ticket {}, "
      "sent out",
      instance.name(), user.character_id(), ticket);
  FieldInstance* live =
      user.field() != nullptr ? user.field()->instance() : nullptr;
  if (live != &instance) {
    return;
  }
  const TransferTarget exit = live->ExitTarget();
  live->QueueWarp(InstanceWarp{.character_id = user.character_id(),
                               .field_id = exit.field_id,
                               .portal = exit.portal,
                               .inside = false,
                               .living_only = false});
}

void MonsterParkRules::OnUserEntered(const FieldInstance& instance,
                                     user::User& user, const int32_t field_id) {
  const PartyQuestRun* run = instance.party_quest();
  if (course_ == nullptr || run == nullptr) {
    return;
  }
  const int32_t stage = run->definition().StageIndexOf(field_id);
  if (stage < 0 || stage > kMonsterParkFinalStage ||
      (stage > 0 && !run->IsCleared(stage - 1))) {
    return;
  }
  EnterStage(instance, user, stage);
}

void MonsterParkRules::EnterStage(const FieldInstance& instance,
                                  user::User& user, const int32_t stage) {
  net::ClientSocket& socket = user.socket();
  if (stage == kMonsterParkFinalStage) {
    socket.SendPacket(net::packets::field::FieldEffectScreen(
        constants::kMonsterParkFinalStageScreen));
  } else {
    socket.SendPacket(net::packets::field::FieldEffectScreen(
        constants::kMonsterParkStageScreen));
    socket.SendPacket(net::packets::field::FieldEffectScreen(std::format(
        "{}{}", constants::kMonsterParkStageNumberScreen, stage + 1)));
  }
  socket.SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kNotice, kMonsterParkStageHint));
  const uint32_t bit = 1U << static_cast<uint32_t>(stage);
  if ((entered_stages_ & bit) != 0) {
    return;
  }
  entered_stages_ |= bit;
  Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  if (stage == kMonsterParkFinalStage &&
      course_->slug == constants::kKnightStrongholdSlug) {
    const wz::FieldLife* life =
        FindMonsterParkLife(field->field_template(), wz::LifeType::kMob, 0);
    if (life == nullptr ||
        !field->SpawnMob(constants::kKnightStrongholdBoss, life->x, life->y)) {
      util::LogWarn("[MonsterPark] {}: the stage 6 boss did not spawn",
                    instance.name());
    }
    return;
  }
  util::Rng* rng = field->rng();
  if (stage == kMonsterParkFinalStage || special_mob_ != 0 || rng == nullptr ||
      !rng->Roll(constants::kMonsterParkSpecialMobChance, util::kPercent32)) {
    return;
  }
  static_cast<void>(SpawnSpecialMob(*field));
}

bool MonsterParkRules::SpawnSpecialMob(Field& field) {
  if (course_ == nullptr || special_mob_ != 0) {
    return false;
  }
  const std::span<const wz::FieldLife> lives = field.field_template().lives();
  size_t mob_lives = 0;
  for (const wz::FieldLife& life : lives) {
    mob_lives += life.type == wz::LifeType::kMob ? 1 : 0;
  }
  util::Rng* rng = field.rng();
  if (mob_lives == 0 || rng == nullptr) {
    return false;
  }
  auto pick =
      static_cast<size_t>(rng->NextInt(0, static_cast<int32_t>(mob_lives) - 1));
  const wz::FieldLife* spot = nullptr;
  for (const wz::FieldLife& life : lives) {
    if (life.type == wz::LifeType::kMob && pick-- == 0) {
      spot = &life;
      break;
    }
  }
  const int32_t template_id = MonsterParkSpecialMobOf(*course_);
  if (spot == nullptr || !field.SpawnMob(template_id, spot->x, spot->y)) {
    return false;
  }
  special_mob_ = template_id;
  field.user_pool().Broadcast(net::packets::field::FieldEffectScreen(
      constants::kMonsterParkSpecialMobScreen));
  util::LogInfo("[MonsterPark] field {}: special mob {} spawned",
                field.field_id(), template_id);
  return true;
}

void MonsterParkRules::UnlockVault(const FieldInstance& instance) {
  if (vault_unlocked_) {
    return;
  }
  vault_unlocked_ = true;
  util::LogInfo("[MonsterPark] {}: vault unlocked", instance.name());
}

void MonsterParkRules::OnMobDied(FieldInstance& instance,
                                 const InstanceMobDied& mob) {
  if (extreme_ != nullptr) {
    OnExtremeMobDied(instance, mob);
    return;
  }
  if (special_mob_ != 0 && mob.template_id == special_mob_) {
    UnlockVault(instance);
  }
}

void MonsterParkRules::OnExtremeMobDied(FieldInstance& instance,
                                        const InstanceMobDied& mob) {
  if (!mob.rewarded || boss_summoned_ || mob.field_id != extreme_->field ||
      IsExtremeBossForm(*extreme_, mob.template_id) ||
      extreme_kills_ >= constants::kMonsterParkExtremeBossKills) {
    return;
  }
  if (++extreme_kills_ < constants::kMonsterParkExtremeBossKills) {
    return;
  }
  if (const Field* field = instance.FindField(extreme_->field)) {
    field->user_pool().Broadcast(net::packets::user::UserChatMsg(
        net::packets::user::ChatLogType::kNotice, kMonsterParkBossReadyLine));
  }
  util::LogInfo("[MonsterPark] {}: {} kills, the boss is ready",
                instance.name(), extreme_kills_);
}

MonsterParkSummonResult MonsterParkRules::SummonBoss(FieldInstance& instance,
                                                     const user::User& user) {
  Field* field =
      extreme_ != nullptr ? instance.FindField(extreme_->field) : nullptr;
  if (field == nullptr || user.field() != field) {
    return MonsterParkSummonResult::kNotHere;
  }
  if (boss_summoned_) {
    return MonsterParkSummonResult::kSummoned;
  }
  if (extreme_kills_ < constants::kMonsterParkExtremeBossKills) {
    return MonsterParkSummonResult::kNotReady;
  }
  const wz::FieldLife* npc =
      FindMonsterParkLife(field->field_template(), wz::LifeType::kNpc,
                          constants::kMonsterParkExtremeBossNpc);
  const int32_t x = npc != nullptr ? npc->x : user.position().x;
  const int32_t y = npc != nullptr ? npc->y : user.position().y;
  if (!field->SpawnMob(extreme_->boss, x, y)) {
    util::LogWarn("[MonsterPark] {}: boss {} did not spawn", instance.name(),
                  extreme_->boss);
    return MonsterParkSummonResult::kNotHere;
  }
  boss_summoned_ = true;
  field->user_pool().Broadcast(net::packets::field::FieldEffectScreen(
      constants::kMonsterParkExtremeBossScreen));
  util::LogInfo("[MonsterPark] {}: character {} summoned boss {}",
                instance.name(), user.character_id(), extreme_->boss);
  return MonsterParkSummonResult::kOk;
}

void MonsterParkRules::OnStageCleared(FieldInstance& instance,
                                      const int32_t stage) {
  PartyQuestRun* run = instance.party_quest();
  if (run == nullptr) {
    return;
  }
  const FieldClock::time_point now = FieldClock::now();
  if (extreme_ != nullptr) {
    instance.SetTimeLimit(constants::kMonsterParkExtremeClearTime, now);
    return;
  }
  if (stage != kMonsterParkFinalStage) {
    return;
  }
  const std::chrono::system_clock::time_point wall_now =
      std::chrono::system_clock::now();
  const MonsterParkTierInfo& tier = GetMonsterParkTier(course_->tier);
  for (user::User* member : instance.users()) {
    CountMonsterParkClear(*member, tier, wall_now);
  }
  if (!vault_unlocked_) {
    util::LogInfo(
        "[MonsterPark] {}: cleared, vault locked, the final portal leads out",
        instance.name());
  }
}

StageExit MonsterParkRules::ResolveExit(const FieldInstance&,
                                        const StageExit& exit) const {
  if (course_ == nullptr || vault_unlocked_ ||
      exit.to != constants::kMonsterParkVaultField) {
    return exit;
  }
  return StageExit{.portal = exit.portal,
                   .to = constants::kMonsterParkLobby,
                   .leaves = true};
}

MonsterParkRules* FindMonsterParkRules(const user::User& user) {
  const Field* field = user.field();
  const FieldInstance* instance =
      field != nullptr ? field->instance() : nullptr;
  const PartyQuestRun* run =
      instance != nullptr ? instance->party_quest() : nullptr;
  return run != nullptr ? dynamic_cast<MonsterParkRules*>(run->rules())
                        : nullptr;
}

}  // namespace lonems::game::field
