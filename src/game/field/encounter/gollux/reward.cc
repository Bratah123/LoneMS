#include "game/field/encounter/gollux/reward.h"

#include <algorithm>
#include <array>
#include <string_view>

#include "game/constants/boss/giant_boss_constants.h"
#include "game/constants/item/reward_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/pool/drop_pool.h"
#include "game/field/pool/reactor_pool.h"
#include "game/item/item.h"
#include "net/client_socket.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/game_data.h"

namespace lonems::game::field {

namespace {

struct GiantBossPrizeTier {
  std::string_view placement;
  int32_t heart;
  int32_t belt;
  int32_t pendant;
  int32_t penny_min;
  int32_t penny_max;
  int32_t coin_min;
  int32_t coin_max;
};

constexpr std::array kGiantBossPrizes{GiantBossPrizeTier{.placement = "rank1",
                                                         .heart = 8630000,
                                                         .belt = 1132243,
                                                         .pendant = 1122264,
                                                         .penny_min = 3,
                                                         .penny_max = 5,
                                                         .coin_min = 1,
                                                         .coin_max = 3},
                                      GiantBossPrizeTier{.placement = "rank2",
                                                         .heart = 8630001,
                                                         .belt = 1132244,
                                                         .pendant = 1122265,
                                                         .penny_min = 4,
                                                         .penny_max = 8,
                                                         .coin_min = 6,
                                                         .coin_max = 11},
                                      GiantBossPrizeTier{.placement = "rank3",
                                                         .heart = 8630002,
                                                         .belt = 1132245,
                                                         .pendant = 1122266,
                                                         .penny_min = 6,
                                                         .penny_max = 12,
                                                         .coin_min = 11,
                                                         .coin_max = 20},
                                      GiantBossPrizeTier{.placement = "rank4",
                                                         .heart = 8630003,
                                                         .belt = 1132246,
                                                         .pendant = 1122267,
                                                         .penny_min = 8,
                                                         .penny_max = 16,
                                                         .coin_min = 20,
                                                         .coin_max = 40}};
constexpr std::array kGiantBossEquipChance{100'000, 125'000, 150'000, 175'000};
constexpr int32_t kGolluxPenny = 4310098;
constexpr int32_t kGolluxCoin = 4310097;
constexpr int32_t kPowerfulRebirthFlame = 2048716;
constexpr int32_t kGolluxFlameChance = 100'000;
constexpr int32_t kHeartHidden = 0;
constexpr int32_t kHeartReady = 1;
constexpr int32_t kHeartSpent = 2;
constexpr int32_t kHeartClickEvent = 9;

bool ValidGiantBossHeart(const wz::ReactorTemplate& reactor) {
  const auto states = reactor.states();
  const auto hidden =
      std::ranges::find(states, kHeartHidden, &wz::ReactorState::state);
  const auto ready =
      std::ranges::find(states, kHeartReady, &wz::ReactorState::state);
  const auto spent =
      std::ranges::find(states, kHeartSpent, &wz::ReactorState::state);
  return hidden != states.end() && hidden->events.empty() &&
         ready != states.end() && ready->events.size() == 1 &&
         ready->events.front().type == kHeartClickEvent &&
         ready->events.front().state == kHeartSpent && spent != states.end() &&
         spent->events.empty();
}

bool CanCollectGiantBossReward(const FieldInstance& instance,
                               const user::User& user) {
  return instance.open() && user.state() == user::UserState::kInField &&
         user.field() != nullptr && user.field()->instance() == &instance &&
         !user.socket().closing() && instance.IsMember(user.character_id()) &&
         instance.LivesLeft(user.character_id()) > 0;
}

}  // namespace

bool ValidateGiantBossReward(const wz::GameData& data) {
  const wz::FieldTemplate* field =
      data.field_info().GetField(constants::kGiantBossRewardField);
  const wz::ItemInfo& items = data.item_info();
  const wz::ItemTemplate* penny = items.GetItem(kGolluxPenny);
  const wz::ItemTemplate* coin = items.GetItem(kGolluxCoin);
  if (field == nullptr || penny == nullptr || coin == nullptr ||
      items.GetItem(kPowerfulRebirthFlame) == nullptr) {
    util::LogError("[Gollux] Missing reward field or prize item");
    return false;
  }
  for (const GiantBossPrizeTier& tier : kGiantBossPrizes) {
    const auto placements = field->reactors();
    const auto placed =
        std::ranges::find(placements, tier.placement, &wz::FieldReactor::name);
    const wz::ReactorTemplate* reactor =
        data.reactor_info().GetReactorTemplate(tier.heart);
    if (placed == placements.end() || placed->id != tier.heart ||
        placed->reactor_time > 0 || reactor == nullptr ||
        !ValidGiantBossHeart(*reactor) || items.GetItem(tier.belt) == nullptr ||
        items.GetItem(tier.pendant) == nullptr ||
        item::GetSlotMax(*penny) < tier.penny_max ||
        item::GetSlotMax(*coin) < tier.coin_max) {
      util::LogError("[Gollux] Invalid treasure profile for {}",
                     tier.placement);
      return false;
    }
  }
  return true;
}

bool IsGiantBossHeart(const int32_t field_id, const int32_t template_id) {
  return field_id == constants::kGiantBossRewardField &&
         std::ranges::contains(kGiantBossPrizes, template_id,
                               &GiantBossPrizeTier::heart);
}

void GiantBossReward::Begin(FieldInstance& instance, const uint8_t rank,
                            const FieldClock::time_point now) {
  if (claim_ == Claim::kUnselected && rank > 0 &&
      rank <= kGiantBossPrizes.size()) {
    profile_index_ = rank - 1;
    claim_ = Claim::kSelected;
    Tick(instance, now);
  }
}

void GiantBossReward::Tick(FieldInstance& instance,
                           const FieldClock::time_point now) {
  if (claim_ == Claim::kUnselected || !instance.open() ||
      (instance.deadline() && now >= *instance.deadline())) {
    return;
  }
  Field* field = instance.FindField(constants::kGiantBossRewardField);
  for (const uint32_t member : instance.members()) {
    const user::User* user = instance.FindUser(member);
    if (user != nullptr && user->field() != field &&
        CanCollectGiantBossReward(instance, *user)) {
      instance.QueueWarp({.character_id = member,
                          .field_id = constants::kGiantBossRewardField,
                          .portal = 0});
    }
  }
  if (field == nullptr) {
    return;
  }
  if (claim_ == Claim::kSelected) {
    const GiantBossPrizeTier& tier = kGiantBossPrizes[profile_index_];
    const Reactor* reactor = field->reactor_pool().FindByName(tier.placement);
    if (reactor == nullptr ||
        reactor->reactor_template->template_id() != tier.heart ||
        reactor->state != kHeartHidden) {
      return;
    }
    const ObjectId object_id = reactor->object_id;
    if (!field->SetReactorStateByName(tier.placement, kHeartReady)) {
      return;
    }
    reactor_id_ = object_id;
    claim_ = Claim::kArmed;
  }
  if (claim_ == Claim::kIssued) {
    Publish(*field, now);
  }
}

bool GiantBossReward::CanClick(const FieldInstance& instance,
                               const user::User& user, const ObjectId object_id,
                               const FieldClock::time_point now) const {
  if (claim_ != Claim::kArmed || object_id != reactor_id_ || user.dead() ||
      !CanCollectGiantBossReward(instance, user) ||
      user.field()->field_id() != constants::kGiantBossRewardField ||
      (instance.deadline() && now >= *instance.deadline())) {
    return false;
  }
  const Reactor* reactor = user.field()->reactor_pool().Find(object_id);
  const GiantBossPrizeTier& tier = kGiantBossPrizes[profile_index_];
  return reactor != nullptr && reactor->state == kHeartReady &&
         reactor->reactor_template->template_id() == tier.heart &&
         reactor->name == tier.placement;
}

void GiantBossReward::PrepareBatch(util::Rng& rng) {
  const GiantBossPrizeTier& tier = kGiantBossPrizes[profile_index_];
  batch_[batch_size_++] = {
      .item_id = kGolluxPenny,
      .count = rng.NextInt(tier.penny_min, tier.penny_max)};
  batch_[batch_size_++] = {.item_id = kGolluxCoin,
                           .count = rng.NextInt(tier.coin_min, tier.coin_max)};
  if (rng.Roll(kGolluxFlameChance, constants::kRewardProbMax)) {
    batch_[batch_size_++] = {.item_id = kPowerfulRebirthFlame, .count = 1};
  }
  for (size_t offset = 0; offset <= profile_index_; ++offset) {
    const GiantBossPrizeTier& eligible =
        kGiantBossPrizes[profile_index_ - offset];
    const int32_t chance = kGiantBossEquipChance[offset];
    for (const int32_t item : {eligible.belt, eligible.pendant}) {
      if (rng.Roll(chance, constants::kRewardProbMax)) {
        batch_[batch_size_++] = {.item_id = item, .count = 1};
      }
    }
  }
}

void GiantBossReward::OnReactorChanged(FieldInstance& instance,
                                       const EncounterReactorEvent& event,
                                       util::Rng& rng,
                                       const FieldClock::time_point now) {
  if (claim_ != Claim::kArmed || event.object_id != reactor_id_ ||
      event.field_id != constants::kGiantBossRewardField ||
      event.old_state != kHeartReady || event.state != kHeartSpent ||
      !event.destroyed) {
    return;
  }
  const GiantBossPrizeTier& tier = kGiantBossPrizes[profile_index_];
  if (event.template_id != tier.heart || event.name != tier.placement ||
      !instance.IsMember(event.character_id)) {
    return;
  }
  Field* field = instance.FindField(event.field_id);
  if (field == nullptr) {
    return;
  }
  claim_ = Claim::kIssued;
  x_ = event.x;
  y_ = event.y;
  PrepareBatch(rng);
  util::LogInfo("[Gollux] Instance {} field {} issued {} with {} rewards",
                instance.id(), event.field_id, tier.placement, batch_size_);
  Publish(*field, now);
}

void GiantBossReward::Publish(Field& field, const FieldClock::time_point now) {
  while (next_prize_ < batch_size_ &&
         field.drop_pool().size() < constants::kMaxDropsPerField) {
    const int32_t position = static_cast<int32_t>(next_prize_);
    const int32_t total = static_cast<int32_t>(batch_size_);
    const int32_t target_x =
        x_ + (2 * position - (total - 1)) * constants::kDropSpacing / 2;
    const Prize prize = batch_[next_prize_++];
    if (!field.DropReactorItem(prize.item_id, prize.count, x_, y_, reactor_id_,
                               0, now, target_x)) {
      util::LogError("[Gollux] Instance {} could not create reward {} x{}",
                     field.key().instance, prize.item_id, prize.count);
    }
  }
}

}  // namespace lonems::game::field
