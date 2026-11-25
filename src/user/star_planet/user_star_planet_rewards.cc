#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/new_character.h"
#include "game/character/packed_character_look.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/constants/star_planet/star_planet_reward_constants.h"
#include "game/field/field.h"
#include "game/field/star_planet/screen_board.h"
#include "game/inventory/inventory_change.h"
#include "game/item/body_part.h"
#include "game/job/job.h"
#include "game/quest/quest_demand.h"
#include "game/star_planet/star_planet.h"
#include "game/star_planet/star_planet_rewards.h"
#include "net/client_socket.h"
#include "net/packets/user/star_planet_rank_packet.h"
#include "net/packets/wvs_context/trend_shop_packet.h"
#include "user/combat/user_skills.h"
#include "user/inventory/user_inventory.h"
#include "user/look/user_look.h"
#include "user/quest/user_quests.h"
#include "user/star_planet/user_star_planet.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "user/world_notifier.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/star_planet_info.h"

namespace lonems::user {

namespace {

namespace rsp = game::star_planet;
namespace rspc = game::constants;
using rsp::StarPlanetClaimResult;

// CUIStarPlanetTrendShop button throttle m_tButtonTime, 500 ms
inline constexpr auto kTrendShopRequestInterval =
    std::chrono::milliseconds(500);
inline constexpr int32_t kExpGaugeFullPercent = 100;
inline constexpr int32_t kExpGaugeStepPercent = 25;
inline constexpr int32_t kRewardPercentWhole = 100;
// get_bodypart_from_item 0x582570 parts the trend look may cover
inline constexpr int32_t kTrendLookLastBodyPart = 0x41;
inline constexpr int32_t kOverallCategory = 105;
inline constexpr int32_t kPantsCategory = 106;
inline constexpr int32_t kEquipCategoryDivisor = 10000;
// Quest.wz 43635 holds no time, so the server keeps the draw time here
inline constexpr std::string_view kFortuneTimeKey = "at";
inline constexpr int32_t kOptionMaskBits = 16;

[[nodiscard]] int32_t ParseQuestExInt(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  return error == std::errc{} ? value : 0;
}

[[nodiscard]] int64_t ParseQuestExLong(const std::string_view text) {
  int64_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  return error == std::errc{} ? value : 0;
}

[[nodiscard]] const rspc::StarPlanetGameCounter* FindGameCounter(
    const rsp::StarPlanetMiniGame game) {
  const auto* const found = std::ranges::find(
      rspc::kStarPlanetGameCounters, game, &rspc::StarPlanetGameCounter::game);
  return found != rspc::kStarPlanetGameCounters.end() ? found : nullptr;
}

[[nodiscard]] bool IsStarPlanetBenefitSkill(const int32_t skill_id) {
  return rsp::BenefitSkillGrade(skill_id).has_value();
}

}  // namespace

const rsp::StarPlanetData& UserStarPlanet::rules() const {
  return data() != nullptr ? *data() : rsp::StarPlanetRules();
}

void UserStarPlanet::SetRewardQuestEx(const uint16_t quest_id,
                                      const std::string_view key,
                                      const std::string_view value) {
  if (user_.character_data_sent()) {
    user_.quests().SetQuestEx(quest_id, key, value);
    return;
  }
  static_cast<void>(
      user_.mutable_character_data().SetQuestEx(quest_id, key, value));
  user_.MarkDirty();
}

void UserStarPlanet::AddRewardQuestExCount(const uint16_t quest_id,
                                           const std::string_view key) {
  const int32_t count =
      ParseQuestExInt(user_.character_data().GetQuestEx(quest_id, key));
  SetRewardQuestEx(quest_id, key, std::to_string(count + 1));
}

void UserStarPlanet::ResetRewardQuest(const uint16_t quest_id) {
  if (user_.character_data_sent()) {
    user_.quests().ResetQuestWithoutAct(quest_id);
    return;
  }
  game::character::CharacterData& character = user_.mutable_character_data();
  if (character.RemoveQuest(quest_id) ||
      character.RemoveQuestComplete(quest_id)) {
    user_.MarkDirty();
  }
}

void UserStarPlanet::RemoveBenefitSkill(const int32_t skill_id) {
  if (user_.character_data().GetSkillRecord(skill_id) == nullptr) {
    return;
  }
  if (!user_.character_data_sent()) {
    user_.mutable_character_data().RemoveSkillRecord(skill_id);
    user_.MarkDirty();
    return;
  }
  user_.buffs().ResetTemporaryStat(skill_id);
  static_cast<void>(user_.skills().RemoveSkill(skill_id));
}

void UserStarPlanet::TeachBenefitSkill(const int32_t skill_id,
                                       const int64_t date_expire) {
  user_.mutable_character_data().SetSkillRecord({.skill_id = skill_id,
                                                 .level = 0,
                                                 .master_level = 0,
                                                 .date_expire = date_expire});
  static_cast<void>(user_.skills().TeachSkill(skill_id, 1, 1));
}

void UserStarPlanet::OnEnterField(const int32_t field_id) {
  trend_catalog_sent_ = false;
  if (field_id != rspc::kStarPlanetLuxuryGoods) {
    user_.mutable_remote_state().trend_shop_look.clear();
  }
  const bool in_star_planet = rspc::IsStarPlanetField(field_id);
  if (in_star_planet != in_star_planet_field_) {
    in_star_planet_field_ = in_star_planet;
    if (WorldNotifier* notifier = user_.world_notifier()) {
      notifier->OnStarPlanetPresenceChanged(user_);
    }
  }
}

void UserStarPlanet::SendTrendShopLook() const {
  const game::field::Field* field = user_.field();
  if (field == nullptr) {
    return;
  }
  for (const User* other : field->user_pool().users()) {
    const std::vector<int32_t>& look = other->remote_state().trend_shop_look;
    if (!look.empty()) {
      user_.socket().SendPacket(
          net::packets::star_planet::UserStarPlanetAvatarLookSet(
              other->character_id(), look));
    }
  }
}

void UserStarPlanet::RefreshDay() { ResetDayIfNeeded(util::NowUnixMillis()); }

void UserStarPlanet::OnNewDay() {
  SetRewardQuestEx(rspc::kStarPlanetFortuneQuestEx, rspc::kStarPlanetCountKey,
                   "0");
}

void UserStarPlanet::StartDailyGoals() {
  for (const rsp::StarPlanetDailyGoal& goal : rules().daily_goals) {
    if (game::quest::GetQuestState(user_.character_data(), goal.quest_id) !=
        game::quest::QuestState::kNone) {
      continue;
    }
    if (user_.character_data_sent()) {
      user_.quests().SetQuestRecord(goal.quest_id, "");
    } else {
      user_.mutable_character_data().SetQuest(goal.quest_id, "");
      user_.MarkDirty();
    }
  }
}

void UserStarPlanet::OnGradeChanged(const int32_t grade_before,
                                    const int64_t now) {
  const int32_t grade_now = grade(now);
  if (grade_now >= grade_before) {
    return;
  }
  std::vector<int32_t> expired;
  for (const game::character::SkillRecord& skill :
       user_.character_data().skill_records()) {
    const std::optional<int32_t> needs = rsp::BenefitSkillGrade(skill.skill_id);
    if (needs && *needs > grade_now) {
      expired.push_back(skill.skill_id);
    }
  }
  for (const int32_t skill_id : expired) {
    RemoveBenefitSkill(skill_id);
  }
  for (game::character::StarPlanetGameRecord& game :
       user_.mutable_character_data().mutable_records().star_planet_games) {
    game.option_owned = static_cast<uint16_t>(
        game.option_owned &
        rsp::OwnedOptionMask(static_cast<rsp::StarPlanetMiniGame>(game.game_id),
                             grade_now));
    if (game.option_selected >= kOptionMaskBits ||
        ((game.option_owned >> game.option_selected) & 1) == 0) {
      game.option_selected = 0;
    }
  }
  user_.MarkDirty();
  util::LogInfo(
      "[StarPlanet] character {} grade {} -> {}: {} benefit skills "
      "ended",
      user_.character_id(), grade_before, grade_now, expired.size());
}

void UserStarPlanet::OnRoundSettled() {
  std::vector<int32_t> expired;
  for (const game::character::SkillRecord& skill :
       user_.character_data().skill_records()) {
    if (IsStarPlanetBenefitSkill(skill.skill_id)) {
      expired.push_back(skill.skill_id);
    }
  }
  for (const int32_t skill_id : expired) {
    RemoveBenefitSkill(skill_id);
  }
  for (int32_t grade = rspc::kStarPlanetGradeQuestFirstGrade;
       grade <= rspc::kStarPlanetGradeQuestLastGrade; ++grade) {
    if (const std::optional<uint16_t> quest = rsp::GradeQuestOf(grade)) {
      ResetRewardQuest(*quest);
    }
  }
}

void UserStarPlanet::CountDailyGoal(const StarPlanetOutcome& outcome) {
  if (outcome.matching_type != StarPlanetMatchingType::kMatched ||
      !outcome.played) {
    return;
  }
  const rspc::StarPlanetGameCounter* counter = FindGameCounter(outcome.game);
  AddRewardQuestExCount(rspc::kStarPlanetPlayCountQuestEx,
                        rspc::kStarPlanetCountKey);
  if (counter != nullptr) {
    AddRewardQuestExCount(counter->quest_id, rspc::kStarPlanetCountKey);
  }
  if (outcome.win || outcome.placement == 1) {
    AddRewardQuestExCount(rspc::kStarPlanetWinCountQuestEx,
                          rspc::kStarPlanetCountKey);
    if (counter != nullptr) {
      AddRewardQuestExCount(counter->quest_id, rspc::kStarPlanetWinKey);
    }
  }
}

int32_t UserStarPlanet::FortuneStarPointBonus(const int64_t now) const {
  const int64_t drawn_at = ParseQuestExLong(user_.character_data().GetQuestEx(
      rspc::kStarPlanetFortuneQuestEx, kFortuneTimeKey));
  const bool active =
      now < drawn_at + (rspc::kFortuneBuffMinutes * util::kMillisPerMinute);
  if (!active) {
    return 0;
  }
  for (uint16_t slot = 0; slot < rspc::kQrBuffQuestExCount; ++slot) {
    if (ParseQuestExInt(user_.character_data().GetQuestEx(
            static_cast<uint16_t>(rspc::kQrBuffQuestExFirst + slot),
            rspc::kQrBuffIdKey)) == rspc::kFortunePopularBuff) {
      return rules().popular_buff_star_points;
    }
  }
  return 0;
}

int32_t UserStarPlanet::FortuneRewardPointBonus(const int64_t now) const {
  const int64_t drawn_at = ParseQuestExLong(user_.character_data().GetQuestEx(
      rspc::kStarPlanetFortuneQuestEx, kFortuneTimeKey));
  if (now >= drawn_at + (rspc::kFortuneBuffMinutes * util::kMillisPerMinute)) {
    return 0;
  }
  for (uint16_t slot = 0; slot < rspc::kQrBuffQuestExCount; ++slot) {
    if (ParseQuestExInt(user_.character_data().GetQuestEx(
            static_cast<uint16_t>(rspc::kQrBuffQuestExFirst + slot),
            rspc::kQrBuffIdKey)) == rspc::kFortunePigDreamerBuff) {
      return rules().pig_dreamer_reward_points;
    }
  }
  return 0;
}

StarPlanetClaimResult UserStarPlanet::ClaimGradeReward() {
  if (board() == nullptr) {
    return StarPlanetClaimResult::kClosed;
  }
  const int32_t grade_now = std::min(rsp::GradeOfStarPoint(record().star_point),
                                     rspc::kStarPlanetGradeQuestLastGrade);
  const std::optional<uint16_t> quest = rsp::GradeQuestOf(grade_now);
  if (!quest) {
    return StarPlanetClaimResult::kNotEligible;
  }
  if (game::quest::GetQuestState(user_.character_data(), *quest) ==
      game::quest::QuestState::kComplete) {
    return StarPlanetClaimResult::kAlreadyClaimed;
  }
  std::vector<game::inventory::ItemDelta> items;
  std::vector<int32_t> skills;
  for (const int32_t benefit : wz::StarPlanetInfo::Get().Benefits(grade_now)) {
    if (const rspc::StarPlanetBenefitSkill* skill =
            rsp::FindBenefitSkill(benefit)) {
      skills.push_back(skill->skill_id);
    } else if (std::ranges::none_of(
                   rspc::kStarPlanetOptionIcons,
                   [&](const rspc::StarPlanetOptionIcon& icon) {
                     return icon.icon == benefit;
                   })) {
      items.push_back({.item_id = benefit, .count = 1, .date_expire = 0});
    }
  }
  if (user_.inventory().CanExchangeItems(items)) {
    return StarPlanetClaimResult::kInventoryFull;
  }
  if (user_.inventory().ExchangeItems(items, 0, true)) {
    return StarPlanetClaimResult::kInventoryFull;
  }
  for (const int32_t skill_id : skills) {
    TeachBenefitSkill(skill_id, board()->round_end);
  }
  for (const rsp::StarPlanetMiniGame mini_game : rspc::kStarPlanetMiniGames) {
    game::character::StarPlanetGameRecord& saved = rsp::MutableStarPlanetGame(
        user_.mutable_character_data().mutable_records(), mini_game);
    saved.option_owned = static_cast<uint16_t>(
        saved.option_owned | rsp::OwnedOptionMask(mini_game, grade_now));
  }
  for (int32_t grade = rspc::kStarPlanetGradeQuestFirstGrade;
       grade <= grade_now; ++grade) {
    const std::optional<uint16_t> step = rsp::GradeQuestOf(grade);
    if (!step) {
      continue;
    }
    SetRewardQuestEx(*step, rspc::kStarPlanetRewardEnableKey, "1");
    if (game::quest::GetQuestState(user_.character_data(), *step) !=
        game::quest::QuestState::kComplete) {
      user_.quests().CompleteQuestWithoutAct(*step);
    }
  }
  user_.MarkDirty();
  util::LogInfo(
      "[StarPlanet] character {} grade {} reward: {} items, {} "
      "skills",
      user_.character_id(), grade_now, items.size(), skills.size());
  return StarPlanetClaimResult::kDone;
}

StarPlanetClaimResult UserStarPlanet::ClaimShiningStarReward(
    const int32_t pet_item_id) {
  const int64_t now = util::NowUnixMillis();
  if (board() == nullptr) {
    return StarPlanetClaimResult::kClosed;
  }
  if (!rsp::IsShiningStar(record(), now)) {
    return StarPlanetClaimResult::kNotEligible;
  }
  if (std::ranges::find(rspc::kShiningStarPets, pet_item_id) ==
      rspc::kShiningStarPets.end()) {
    return StarPlanetClaimResult::kInvalid;
  }
  const std::string selection = std::to_string(record().shining_star_count);
  if (user_.character_data().GetQuestEx(
          rspc::kStarPlanetShiningStarClaimQuestEx,
          rspc::kStarPlanetShiningStarClaimKey) == selection) {
    return StarPlanetClaimResult::kAlreadyClaimed;
  }
  const bool female = user_.character_data().character_stat().gender ==
                      std::to_underlying(game::character::Gender::kFemale);
  std::vector<game::inventory::ItemDelta> items;
  std::vector<int32_t> skills;
  for (const int32_t benefit :
       wz::StarPlanetInfo::Get().Benefits(rspc::kStarPlanetShiningStarGrade)) {
    if (const rspc::StarPlanetBenefitSkill* skill =
            rsp::FindBenefitSkill(benefit)) {
      skills.push_back(female && skill->female_skill_id != 0
                           ? skill->female_skill_id
                           : skill->skill_id);
    } else if (std::ranges::find(rspc::kShiningStarPets, benefit) !=
               rspc::kShiningStarPets.end()) {
      if (benefit == pet_item_id) {
        items.push_back({.item_id = benefit,
                         .count = 1,
                         .date_expire = now + (rspc::kShiningStarPetDays *
                                               util::kMillisPerDay)});
      }
    } else {
      items.push_back({.item_id = benefit, .count = 1, .date_expire = 0});
    }
  }
  if (user_.inventory().CanExchangeItems(items) ||
      user_.inventory().ExchangeItems(items, 0, true)) {
    return StarPlanetClaimResult::kInventoryFull;
  }
  for (const int32_t skill_id : skills) {
    TeachBenefitSkill(skill_id, record().shining_star_expire);
  }
  SetRewardQuestEx(rspc::kStarPlanetShiningStarClaimQuestEx,
                   rspc::kStarPlanetShiningStarClaimKey, selection);
  SetRewardQuestEx(rspc::kStarPlanetShiningStarRewardQuest,
                   rspc::kStarPlanetRewardEnableKey, "1");
  util::LogInfo("[StarPlanet] character {} Shining Star reward {}",
                user_.character_id(), selection);
  return StarPlanetClaimResult::kDone;
}

int32_t UserStarPlanet::ClaimUnpaidStarPoint() {
  const int32_t unpaid = ParseQuestExInt(
      user_.character_data().GetQuestEx(rspc::kStarPlanetUnpaidStarPointQuestEx,
                                        rspc::kStarPlanetUnpaidStarPointKey));
  if (unpaid <= 0) {
    return 0;
  }
  SetRewardQuestEx(rspc::kStarPlanetUnpaidStarPointQuestEx,
                   rspc::kStarPlanetUnpaidStarPointKey, "0");
  AddStarPoint(unpaid, "unpaid");
  return unpaid;
}

StarPlanetClaimResult UserStarPlanet::CompleteDailyGoal(
    const uint16_t quest_id) {
  RefreshDay();
  const std::vector<rsp::StarPlanetDailyGoal>& goals = rules().daily_goals;
  const auto goal =
      std::ranges::find(goals, quest_id, &rsp::StarPlanetDailyGoal::quest_id);
  if (goal == goals.end()) {
    return StarPlanetClaimResult::kNotFound;
  }
  if (game::quest::GetQuestState(user_.character_data(), quest_id) !=
      game::quest::QuestState::kPerform) {
    return StarPlanetClaimResult::kAlreadyClaimed;
  }
  const uint16_t counter = goal->kind == rsp::StarPlanetGoalKind::kWin
                               ? rspc::kStarPlanetWinCountQuestEx
                               : rspc::kStarPlanetPlayCountQuestEx;
  if (ParseQuestExInt(user_.character_data().GetQuestEx(
          counter, rspc::kStarPlanetCountKey)) < goal->count) {
    return StarPlanetClaimResult::kNotEnough;
  }
  user_.quests().CompleteQuestWithoutAct(quest_id);
  const int32_t reward_points =
      GrantRewardPoints(goal->reward_points, util::NowUnixMillis());
  AddStarPoint(goal->star_points, "daily goal");
  util::LogInfo("[StarPlanet] character {} daily goal {}: reward point +{}",
                user_.character_id(), quest_id, reward_points);
  return StarPlanetClaimResult::kDone;
}

int32_t UserStarPlanet::ExpGaugePercent() const {
  const int32_t per_step = std::max(1, rules().exp_gauge_star_points_per_step);
  const int32_t today = rsp::StarPlanetDay(util::NowUnixMillis());
  const int32_t earned =
      record().daily_day == today ? record().daily_star_point : 0;
  return std::min(kExpGaugeFullPercent,
                  (earned / per_step) * kExpGaugeStepPercent);
}

std::expected<int32_t, StarPlanetClaimResult> UserStarPlanet::RedeemExpGauge() {
  RefreshDay();
  const int64_t now = util::NowUnixMillis();
  const int32_t today = rsp::StarPlanetDay(now);
  if (record().exp_gauge_redeemed_day == today) {
    return std::unexpected(StarPlanetClaimResult::kAlreadyClaimed);
  }
  const int32_t step = ExpGaugePercent() / kExpGaugeStepPercent;
  if (step < 1) {
    return std::unexpected(StarPlanetClaimResult::kNotEnough);
  }
  const int32_t coupon = rules().exp_coupons[static_cast<size_t>(
      std::min(step, rspc::kStarPlanetExpCouponSteps) - 1)];
  const std::array<game::inventory::ItemDelta, 1> items = {
      {{.item_id = coupon,
        .count = 1,
        .date_expire =
            now + (rspc::kStarPlanetExpCouponDays * util::kMillisPerDay)}}};
  if (user_.inventory().CanExchangeItems(items) ||
      user_.inventory().ExchangeItems(items, 0, true)) {
    return std::unexpected(StarPlanetClaimResult::kInventoryFull);
  }
  mutable_record().exp_gauge_redeemed_day = today;
  SetRewardQuestEx(rspc::kStarPlanetExpCouponQuestEx,
                   rspc::kStarPlanetRewardEnableKey, "1");
  user_.MarkDirty();
  util::LogInfo("[StarPlanet] character {} EXP gauge {}%: coupon {}",
                user_.character_id(), step * kExpGaugeStepPercent, coupon);
  return coupon;
}

std::expected<rsp::StarPlanetFortune, StarPlanetClaimResult>
UserStarPlanet::TellFortune() {
  RefreshDay();
  if (ParseQuestExInt(user_.character_data().GetQuestEx(
          rspc::kStarPlanetFortuneQuestEx, rspc::kStarPlanetCountKey)) > 0) {
    return std::unexpected(StarPlanetClaimResult::kAlreadyClaimed);
  }
  game::field::Field* field = user_.field();
  if (field == nullptr || field->rng() == nullptr) {
    return std::unexpected(StarPlanetClaimResult::kClosed);
  }
  util::Rng& rng = *field->rng();
  const rsp::StarPlanetData& data = rules();
  const int32_t roll = rng.NextInt(0, kRewardPercentWhole - 1);
  rsp::StarPlanetFortune fortune;
  if (roll >= data.fortune_all_percent) {
    const int32_t single = std::max(1, data.fortune_single_percent);
    const auto index = static_cast<size_t>(std::min<int32_t>(
        (roll - data.fortune_all_percent) / single,
        static_cast<int32_t>(rspc::kFortuneBuffs.size()) - 1));
    fortune.item_id = rspc::kFortuneBuffs[index];
  }
  fortune.autograph =
      rng.Roll(data.fortune_autograph_percent, kRewardPercentWhole);
  const int64_t now = util::NowUnixMillis();
  uint16_t slot = rspc::kQrBuffQuestExFirst;
  for (const int32_t buff : rspc::kFortuneBuffs) {
    if (fortune.item_id != 0 && buff != fortune.item_id) {
      continue;
    }
    SetRewardQuestEx(slot, rspc::kQrBuffDateKey,
                     rsp::StarPlanetScriptDate(now));
    SetRewardQuestEx(slot, rspc::kQrBuffIdKey, std::to_string(buff));
    SetRewardQuestEx(slot, rspc::kQrBuffMinutesKey,
                     std::to_string(rspc::kFortuneBuffMinutes));
    ++slot;
  }
  constexpr auto kFortuneSlotEnd = static_cast<uint16_t>(
      rspc::kQrBuffQuestExFirst + rspc::kFortuneBuffs.size());
  for (; slot < kFortuneSlotEnd; ++slot) {
    SetRewardQuestEx(slot, rspc::kQrBuffIdKey, "0");
  }
  SetRewardQuestEx(rspc::kStarPlanetFortuneQuestEx, rspc::kStarPlanetCountKey,
                   "1");
  SetRewardQuestEx(rspc::kStarPlanetFortuneQuestEx, kFortuneTimeKey,
                   std::to_string(now));
  if (fortune.autograph) {
    AddStarPoint(data.fortune_autograph_star_points, "fortune autograph");
  }
  util::LogInfo("[StarPlanet] character {} fortune {} autograph {}",
                user_.character_id(), fortune.item_id, fortune.autograph);
  return fortune;
}

StarPlanetClaimResult UserStarPlanet::BuyCafeDrink(const int32_t item_id) {
  RefreshDay();
  const std::vector<rsp::StarPlanetCafeItem>& menu = rules().cafe_menu;
  const auto drink =
      std::ranges::find(menu, item_id, &rsp::StarPlanetCafeItem::item_id);
  if (drink == menu.end() || drink->price < 0) {
    return StarPlanetClaimResult::kNotFound;
  }
  if (user_.character_data().character_stat().money < drink->price) {
    return StarPlanetClaimResult::kNotEnough;
  }
  const std::array<game::inventory::ItemDelta, 1> items = {
      {{.item_id = drink->item_id, .count = 1, .date_expire = 0}}};
  if (user_.inventory().CanExchangeItems(items) ||
      user_.inventory().ExchangeItems(items, -int64_t{drink->price}, true)) {
    return StarPlanetClaimResult::kInventoryFull;
  }
  AddRewardQuestExCount(rspc::kStarPlanetCafeCountQuestEx,
                        rspc::kStarPlanetCountKey);
  return StarPlanetClaimResult::kDone;
}

StarPlanetClaimResult UserStarPlanet::UseMountCoupon(const int32_t item_id) {
  const rspc::StarPlanetMountCoupon* coupon = rsp::FindMountCoupon(item_id);
  if (coupon == nullptr) {
    return StarPlanetClaimResult::kNotFound;
  }
  if (board() == nullptr) {
    return StarPlanetClaimResult::kClosed;
  }
  const int64_t now = util::NowUnixMillis();
  const int32_t grade_now = grade(now);
  if (grade_now < coupon->grade) {
    return StarPlanetClaimResult::kNotEligible;
  }
  const std::array<game::inventory::ItemDelta, 1> items = {
      {{.item_id = item_id, .count = -1, .date_expire = 0}}};
  if (user_.inventory().ExchangeItems(items, 0, false)) {
    return StarPlanetClaimResult::kNotFound;
  }
  TeachBenefitSkill(coupon->skill_id,
                    coupon->grade == rspc::kStarPlanetShiningStarGrade
                        ? record().shining_star_expire
                        : board()->round_end);
  util::LogInfo("[StarPlanet] character {} mount coupon {} -> skill {}",
                user_.character_id(), item_id, coupon->skill_id);
  return StarPlanetClaimResult::kDone;
}

bool UserStarPlanet::OpenTrendShop() {
  const game::field::Field* field = user_.field();
  if (field == nullptr || field->field_id() != rspc::kStarPlanetLuxuryGoods) {
    return false;
  }
  const rsp::StarPlanetData& data = rules();
  user_.socket().SendPacket(net::packets::wvs_context::UIStarPlanetTrendShop(
      data.trend_shop_max_checks, data.trend_shop));
  trend_catalog_sent_ = true;
  return true;
}

void UserStarPlanet::OnTrendShopSetAvatar(
    const std::span<const int32_t> item_ids) {
  const auto steady_now = std::chrono::steady_clock::now();
  game::field::Field* field = user_.field();
  const rsp::StarPlanetData& data = rules();
  if (!trend_catalog_sent_ || field == nullptr ||
      field->field_id() != rspc::kStarPlanetLuxuryGoods ||
      steady_now - last_trend_request_ < kTrendShopRequestInterval ||
      std::cmp_greater(item_ids.size(), data.trend_shop_max_checks) ||
      item_ids.size() > game::character::kBodyPartCount) {
    util::LogDebug("[StarPlanet] trend look of {} refused: state or count",
                   user_.character_id());
    return;
  }
  last_trend_request_ = steady_now;
  const game::character::CharacterStat& stat =
      user_.character_data().character_stat();
  const bool zero = game::job::IsZeroJob(stat.job);
  std::array<bool, game::character::kBodyPartCount> used{};
  bool overall = false;
  bool pants = false;
  for (const int32_t item_id : item_ids) {
    const bool listed = std::ranges::any_of(
        data.trend_shop, [&](const rsp::StarPlanetTrendItem& entry) {
          return entry.item_id == item_id;
        });
    game::item::BodyPart part = game::character::GetBodyPartFromItem(
        item_id, static_cast<game::character::Gender>(stat.gender));
    if (zero && part == game::item::BodyPart::kNone) {
      part = game::character::GetBodyPartFromItem(
          item_id, stat.gender == 0 ? game::character::Gender::kFemale
                                    : game::character::Gender::kMale);
    }
    const int32_t index = std::to_underlying(part);
    if (!listed || index <= 0 || index > kTrendLookLastBodyPart ||
        used[static_cast<size_t>(index)]) {
      util::LogDebug("[StarPlanet] trend look of {} refused: item {}",
                     user_.character_id(), item_id);
      return;
    }
    if (part == game::item::BodyPart::kWeapon &&
        user_.character_data().GetNormalEquipItemId(
            game::item::BodyPart::kWeapon) == 0) {
      return;
    }
    used[static_cast<size_t>(index)] = true;
    overall |= item_id / kEquipCategoryDivisor == kOverallCategory;
    pants |= item_id / kEquipCategoryDivisor == kPantsCategory;
  }
  if (overall && pants) {
    return;
  }
  user_.mutable_remote_state().trend_shop_look.assign(item_ids.begin(),
                                                      item_ids.end());
  field->user_pool().Broadcast(
      net::packets::star_planet::UserStarPlanetAvatarLookSet(
          user_.character_id(), item_ids),
      nullptr);
}

void UserStarPlanet::OnTrendShopRestoreAvatar() {
  const auto steady_now = std::chrono::steady_clock::now();
  game::field::Field* field = user_.field();
  if (field == nullptr ||
      steady_now - last_trend_request_ < kTrendShopRequestInterval) {
    return;
  }
  last_trend_request_ = steady_now;
  user_.mutable_remote_state().trend_shop_look.clear();
  field->user_pool().Broadcast(
      net::packets::star_planet::UserStarPlanetAvatarLookSet(
          user_.character_id(), {}),
      nullptr);
  user_.look().BroadcastAvatarModified(false);
}

StarPlanetClaimResult UserStarPlanet::CanPostScreenMessage(
    const int64_t now) const {
  game::field::Field* field = user_.field();
  if (field == nullptr || field->screen_board() == nullptr) {
    return StarPlanetClaimResult::kClosed;
  }
  if (!rsp::IsShiningStar(record(), now)) {
    return StarPlanetClaimResult::kNotEligible;
  }
  if (now < record().screen_message_at +
                (int64_t{rules().screen_message_interval_seconds} *
                 util::kMillisPerSecond)) {
    return StarPlanetClaimResult::kTooSoon;
  }
  if (std::cmp_greater_equal(field->screen_board()->queued(),
                             rules().screen_message_queue)) {
    return StarPlanetClaimResult::kQueueFull;
  }
  return StarPlanetClaimResult::kDone;
}

StarPlanetClaimResult UserStarPlanet::PostScreenMessage(
    const std::string_view text) {
  const int64_t now = util::NowUnixMillis();
  if (const StarPlanetClaimResult check = CanPostScreenMessage(now);
      check != StarPlanetClaimResult::kDone) {
    return check;
  }
  if (text.empty() || text.size() > rspc::kScreenMessageMaxLength ||
      std::ranges::any_of(
          text,
          [](const char c) { return static_cast<unsigned char>(c) < ' '; }) ||
      user_.account().IsChatBlocked(now)) {
    return StarPlanetClaimResult::kInvalid;
  }
  game::field::star_planet::ShinningStarMsg message{
      .world_id = user_.character_data().world_id(),
      .grade = grade(now),
      .name = user_.character_data().character_stat().character_name,
      .message = std::string(text),
      .look = game::character::PackCharacterLook(
          user_.character_data().MakeAvatarLook())};
  if (user_.field()->screen_board()->Post(std::move(message),
                                          rules().screen_message_queue) !=
      game::field::star_planet::ScreenPostResult::kPosted) {
    return StarPlanetClaimResult::kQueueFull;
  }
  mutable_record().screen_message_at = now;
  user_.MarkDirty();
  util::LogInfo("[StarPlanet] character {} screen message: {}",
                user_.character_id(), text);
  return StarPlanetClaimResult::kDone;
}

}  // namespace lonems::user
