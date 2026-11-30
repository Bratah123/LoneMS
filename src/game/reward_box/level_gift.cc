#include "game/reward_box/level_gift.h"

#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/constants/character/new_character_gift_constants.h"
#include "game/job/job_event.h"
#include "game/reward_box/reward_box.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/string_info.h"

namespace lonems::game::reward_box {

namespace {

constexpr std::string_view kNewCharacterGiftTitle = "Welcome gift";

// The client never draws an item entry's count, so the description carries it
RewardBoxItem MakeGift(const int32_t item_id, const int32_t count,
                       std::string title, const int64_t now) {
  const std::string_view name = wz::StringInfo::Get().GetItemName(item_id);
  const RewardBoxGrant grant{
      .title = std::move(title),
      .description =
          count > 1 ? std::format("{} x{}", name, count) : std::string(name)};
  return MakeGameItemReward(item_id, count, grant, now);
}

bool HasLevelGifts([[maybe_unused]] const int32_t job) { return true; }

// Every gift from the last one given up to the level, so none is skipped
void GiveLevelGifts(user::User& user, const int32_t level) {
  const int32_t given = util::ParseInt32(user.character_data().GetQuestEx(
                                             constants::kLevelGiftRecord,
                                             constants::kLevelGiftKey))
                            .value_or(0);
  int32_t highest = given;
  const int64_t now = util::NowUnixMillis();
  for (const constants::LevelGift& gift : constants::kLevelGifts) {
    if (gift.level <= given || gift.level > level) {
      continue;
    }
    // A refusal is a bad entry. Stopping would skip the level's other gifts
    if (const std::optional<std::string_view> refused =
            user.inventory().GiveRewardBox(
                MakeGift(gift.item_id, 1,
                         std::format("Level {} gift", gift.level), now));
        refused) {
      util::LogError(
          "[RewardBox] Level {} gift {} of character {} is left out: {}.",
          gift.level, gift.item_id, user.character_id(), *refused);
    }
    highest = gift.level;
  }
  if (highest != given) {
    user.quests().SetQuestEx(constants::kLevelGiftRecord,
                             constants::kLevelGiftKey, std::to_string(highest));
  }
}

}  // namespace

std::vector<RewardBoxItem> MakeNewCharacterGifts(const int64_t now) {
  std::vector<RewardBoxItem> gifts;
  gifts.reserve(constants::kNewCharacterGiftItems.size() +
                constants::kNewCharacterGiftStacks.size() + 1);
  for (const int32_t item_id : constants::kNewCharacterGiftItems) {
    gifts.push_back(
        MakeGift(item_id, 1, std::string(kNewCharacterGiftTitle), now));
  }
  for (const constants::GiftStack& stack : constants::kNewCharacterGiftStacks) {
    gifts.push_back(MakeGift(stack.item_id, stack.count,
                             std::string(kNewCharacterGiftTitle), now));
  }
  gifts.push_back(MakeMesoReward(
      constants::kNewCharacterGiftMeso,
      {.title = std::string(kNewCharacterGiftTitle),
       .description =
           std::format("{} mesos", constants::kNewCharacterGiftMeso)},
      now));
  return gifts;
}

LONEMS_JOB_EVENT(JobScope::Predicate(&HasLevelGifts), JobEvent::kLevelUp) {
  GiveLevelGifts(user, event.level_up.new_level);
}

}  // namespace lonems::game::reward_box
