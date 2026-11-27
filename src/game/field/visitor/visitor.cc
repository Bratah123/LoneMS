#include "game/field/visitor/visitor.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/constants/instance/visitor_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/party_quest/party_quest.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/mob/changeable_mob.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/field/visitor_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/mob_info.h"

namespace lonems::game::field {
namespace {

constexpr std::string_view kNoBonusExp = "0";
constexpr std::string_view kPieceDroppedLine =
    "Your Equip tab is full, so your Alien Fragment piece dropped at your "
    "feet.";

void SetBoardValue(user::User& user, const uint16_t record,
                   const std::string_view key, const std::string_view value) {
  if (user.character_data().GetQuestEx(record, key) != value) {
    user.quests().SetQuestEx(record, key, value);
  }
}

struct BoardCount {
  uint16_t kills = 0;
  uint16_t goal = 0;
};

// What the rank board counts in a stage field, as the run stands now
BoardCount CountOf(const PartyQuestRun& run, const int32_t field_id) {
  const int32_t index = run.definition().StageIndexOf(field_id);
  if (index < 0) {
    return {};
  }
  const PartyQuestStage& stage =
      run.definition().stages[static_cast<size_t>(index)];
  const bool counted = stage.clear == StageClearKind::kKillTotal;
  const auto goal = static_cast<uint16_t>(
      std::clamp(counted ? stage.kill_total : 1, 1, int32_t{UINT16_MAX}));
  if (run.IsCleared(index)) {
    return {.kills = goal, .goal = goal};
  }
  if (!counted || index != run.stage()) {
    return {.kills = 0, .goal = goal};
  }
  return {.kills = static_cast<uint16_t>(
              std::clamp(run.stage_kill_total(), 0, int32_t{goal})),
          .goal = goal};
}

void ShowRankBoard(const user::User& user, const BoardCount count) {
  using net::packets::field::VisitorBoard;
  user.socket().SendPacket(
      net::packets::field::VisitorStageViewer(VisitorBoard::kRankBoard));
  user.socket().SendPacket(
      net::packets::field::VisitorRankBoardUpdate(count.kills, count.goal));
}

// A rolled piece into the Equip tab, or at the member's feet when it is full
void GivePiece(user::User& user, const int32_t item_id) {
  Field* field = user.field();
  util::Rng* rng = field != nullptr ? field->rng() : nullptr;
  if (rng == nullptr) {
    return;
  }
  const std::expected<item::ItemSlot, item::ItemCreateError> piece =
      item::CreateItem(
          item::ItemGrant{.item_id = item_id,
                          .count = 1,
                          .source = item::ItemSource::kScript,
                          .period_millis = 0,
                          .variance = item::ItemVariance::kNormal,
                          .potential = item::ItemPotential::kDropRoll},
          util::NowUnixMillis(), *rng);
  if (!piece) {
    util::LogError("[Visitor] {} piece {} cannot be made: {}",
                   user.character_id(), item_id,
                   item::ItemCreateErrorName(piece.error()));
    return;
  }
  if (const auto plan = user.inventory().PlanPickUp(*piece)) {
    user.inventory().ApplyPickUp(*plan, *piece, false);
    util::LogInfo("[Visitor] {} won {}", user.character_id(), item_id);
    return;
  }
  const bool dropped =
      field
          ->DropReactorItem(item_id, 1, user.position().x, user.position().y, 0,
                            user.character_id(), FieldClock::now(),
                            std::nullopt, ReactorDropKind::kOwnerOnly)
          .has_value();
  user.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, kPieceDroppedLine));
  util::LogInfo("[Visitor] {} won {}, Equip tab full, {}", user.character_id(),
                item_id, dropped ? "dropped" : "drop refused");
}

}  // namespace

VisitorRank VisitorRankOf(const std::chrono::milliseconds elapsed) {
  for (size_t rank = 0; rank < constants::kVisitorRankTimes.size(); ++rank) {
    if (elapsed <= constants::kVisitorRankTimes[rank]) {
      return static_cast<VisitorRank>(rank);
    }
  }
  return VisitorRank::kF;
}

std::optional<VisitorRank> VisitorRankOfLetter(const std::string_view letter) {
  for (size_t rank = 0; rank < constants::kVisitorRankLetters.size(); ++rank) {
    if (constants::kVisitorRankLetters[rank] == letter) {
      return static_cast<VisitorRank>(rank);
    }
  }
  return std::nullopt;
}

int32_t VisitorBonusExp(const VisitorMode mode, const VisitorRank rank) {
  return constants::kVisitorBonusExp[std::to_underlying(rank)] *
         constants::kVisitorModes[std::to_underlying(mode)].exp_rate;
}

int32_t VisitorStageOf(const int32_t field_id) {
  const int32_t offset = field_id - constants::kVisitorFirstStageField;
  if (offset < 0 || offset % constants::kVisitorStageFieldStride >=
                        constants::kVisitorFieldCopies) {
    return 0;
  }
  const int32_t stage = offset / constants::kVisitorStageFieldStride + 1;
  return stage <= constants::kVisitorStageCount ? stage : 0;
}

bool IsVisitorResultField(const int32_t field_id) {
  return field_id >= constants::kVisitorResultField &&
         field_id <
             constants::kVisitorResultField + constants::kVisitorFieldCopies;
}

VisitorReward RollVisitorReward(const VisitorMode mode, const int32_t points,
                                const bool rare_boss_died, util::Rng& rng) {
  const constants::VisitorModeInfo& info =
      constants::kVisitorModes[std::to_underlying(mode)];
  const int32_t chance = info.roll_base + info.roll_per_point * points;
  VisitorReward reward;
  if (chance <= 0) {
    return reward;
  }
  if (rng.RollIfUncertain(chance, constants::kVisitorRollWhole)) {
    int32_t total = 0;
    for (const constants::VisitorPiece& piece : constants::kVisitorPieces) {
      total += piece.weight;
    }
    int32_t pick = rng.NextInt(1, total);
    for (const constants::VisitorPiece& piece : constants::kVisitorPieces) {
      pick -= piece.weight;
      if (pick <= 0) {
        reward.piece = piece.item_id;
        break;
      }
    }
  }
  reward.helmet = rare_boss_died &&
                  rng.RollIfUncertain(chance, constants::kVisitorRollWhole);
  return reward;
}

void BeginVisitorBoard(user::User& user) {
  static_cast<void>(SetVisitorBoardStep(user, constants::kVisitorFirstStep));
  static_cast<void>(SetVisitorBoardStage(user, constants::kVisitorNoStage));
  const character::CharacterData& data = user.character_data();
  const std::string_view lowest =
      constants::kVisitorRankLetters[std::to_underlying(VisitorRank::kF)];
  for (const std::string_view key : constants::kVisitorStageKeys) {
    // Both boards read a missing key as the lowest rank and as no EXP
    if (!data.GetQuestEx(constants::kVisitorRankRecord, key).empty()) {
      SetBoardValue(user, constants::kVisitorRankRecord, key, lowest);
    }
    if (!data.GetQuestEx(constants::kVisitorExpRecord, key).empty()) {
      SetBoardValue(user, constants::kVisitorExpRecord, key, kNoBonusExp);
    }
  }
}

bool SetVisitorBoardStep(user::User& user, const int32_t step) {
  if (step < constants::kVisitorFirstStep ||
      step > constants::kVisitorStageCount + 1) {
    return false;
  }
  SetBoardValue(user, constants::kVisitorRankRecord, constants::kVisitorStepKey,
                std::to_string(step));
  return true;
}

bool SetVisitorBoardStage(user::User& user, const int32_t stage) {
  if (stage < constants::kVisitorNoStage ||
      stage > constants::kVisitorStageCount) {
    return false;
  }
  SetBoardValue(user, constants::kVisitorRankRecord,
                constants::kVisitorStageKey, std::to_string(stage));
  return true;
}

bool SetVisitorBoardRank(user::User& user, const int32_t stage,
                         const VisitorRank rank, const int32_t bonus_exp) {
  if (stage < 1 || stage > constants::kVisitorStageCount || bonus_exp < 0) {
    return false;
  }
  const std::string_view key =
      constants::kVisitorStageKeys[static_cast<size_t>(stage - 1)];
  SetBoardValue(user, constants::kVisitorRankRecord, key,
                constants::kVisitorRankLetters[std::to_underlying(rank)]);
  SetBoardValue(user, constants::kVisitorExpRecord, key,
                std::to_string(bonus_exp));
  const int32_t step = util::ParseInt32(user.character_data().GetQuestEx(
                                            constants::kVisitorRankRecord,
                                            constants::kVisitorStepKey))
                           .value_or(constants::kVisitorFirstStep);
  if (step <= stage) {
    static_cast<void>(SetVisitorBoardStep(user, stage + 1));
  }
  return true;
}

int64_t VisitorBoardBonusExp(const character::CharacterData& data,
                             const VisitorMode mode) {
  const int32_t highest = VisitorBonusExp(mode, VisitorRank::kS);
  int64_t total = 0;
  for (const std::string_view key : constants::kVisitorStageKeys) {
    total += std::clamp(
        util::ParseInt32(data.GetQuestEx(constants::kVisitorExpRecord, key))
            .value_or(0),
        0, highest);
  }
  return total;
}

void VisitorRules::Configure(const PartyQuestStart& start) {
  practice_ = start.practice;
  const constants::VisitorModeInfo& info =
      constants::kVisitorModes[std::to_underlying(mode_)];
  if (info.mob_level == 0) {
    return;
  }
  scaler_.emplace(info.mob_level);
  const size_t column = mode_ == VisitorMode::kUltimate ? 0 : 1;
  for (const constants::VisitorMobStat& row : constants::kVisitorMobStats) {
    const wz::MobTemplate* base =
        wz::MobInfo::Get().GetMobTemplate(row.template_id);
    if (base == nullptr) {
      continue;
    }
    const wz::MobScaledStats stats{
        .level = info.mob_level,
        .max_hp = row.max_hp[column],
        .max_mp = base->max_mp(),
        .exp = util::ClampToInt32(int64_t{base->exp()} * info.exp_rate),
        .pa_damage = base->pa_damage(),
        .ma_damage = base->ma_damage(),
        .pd_rate = row.defense_rate[column],
        .md_rate = row.defense_rate[column],
        .acc = base->acc(),
        .eva = base->eva()};
    if (!scaler_->SetFixedStats(*base, stats)) {
      util::LogError("[Visitor] mob {} takes no fixed stats", row.template_id);
    }
  }
}

void VisitorRules::PrepareField(Field& field) {
  if (scaler_) {
    field.mob_pool().set_mob_scaler(&*scaler_);
  }
}

void VisitorRules::OnAdmitted(const FieldInstance& instance, user::User& user) {
  static_cast<void>(instance);
  BeginVisitorBoard(user);
}

void VisitorRules::OnUserEntered(const FieldInstance& instance,
                                 user::User& user, const int32_t field_id) {
  if (IsVisitorResultField(field_id)) {
    user.socket().SendPacket(net::packets::field::VisitorStageViewer(
        net::packets::field::VisitorBoard::kResultBoard));
    return;
  }
  const int32_t stage = VisitorStageOf(field_id);
  const PartyQuestRun* run = instance.party_quest();
  if (stage == 0 || run == nullptr) {
    return;
  }
  const int32_t index = run->definition().StageIndexOf(field_id);
  if (index < 0) {
    return;
  }
  if (index > run->stage()) {
    // The engine starts the stage after this hook, or sends the member back
    const bool starts = run->phase() == PartyQuestPhase::kRunning &&
                        index == run->stage() + 1 &&
                        (run->stage() < 0 || run->IsCleared(run->stage()));
    if (!starts) {
      return;
    }
    timed_stage_ = stage;
    stage_start_ = std::chrono::steady_clock::now();
  }
  static_cast<void>(SetVisitorBoardStage(user, stage));
  ShowRankBoard(user, CountOf(*run, field_id));
}

void VisitorRules::OnMobDied(FieldInstance& instance,
                             const InstanceMobDied& mob) {
  if (mob.template_id == constants::kVisitorRareBossBody &&
      VisitorStageOf(mob.field_id) == constants::kVisitorStageCount) {
    rare_boss_died_ = true;
  }
  const PartyQuestRun* run = instance.party_quest();
  if (run == nullptr || run->phase() != PartyQuestPhase::kRunning) {
    return;
  }
  const int32_t index = run->definition().StageIndexOf(mob.field_id);
  if (index < 0 || index != run->stage() || run->IsCleared(index)) {
    return;
  }
  const PartyQuestStage& stage =
      run->definition().stages[static_cast<size_t>(index)];
  if (stage.clear != StageClearKind::kKillTotal || !mob.rewarded ||
      !std::ranges::contains(stage.kill_goals, mob.template_id,
                             &StageKillGoal::template_id)) {
    return;
  }
  const Field* field = instance.FindField(mob.field_id);
  if (field == nullptr) {
    return;
  }
  // The engine adds this kill to its total after the hook
  const BoardCount before = CountOf(*run, mob.field_id);
  field->user_pool().Broadcast(net::packets::field::VisitorRankBoardUpdate(
      static_cast<uint16_t>(std::min(before.kills + 1, int32_t{before.goal})),
      before.goal));
}

void VisitorRules::OnStageCleared(FieldInstance& instance,
                                  const int32_t stage_index) {
  const PartyQuestRun* run = instance.party_quest();
  if (run == nullptr || stage_index < 0 ||
      std::cmp_greater_equal(stage_index, run->definition().stages.size())) {
    return;
  }
  const int32_t field_id =
      run->definition().stages[static_cast<size_t>(stage_index)].field_id;
  const int32_t stage = VisitorStageOf(field_id);
  if (stage == 0) {
    return;
  }
  // A stage a command cleared before anyone entered it has no clock
  const std::chrono::milliseconds elapsed =
      timed_stage_ == stage
          ? std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - stage_start_)
          : std::chrono::milliseconds::max();
  const VisitorRank rank = VisitorRankOf(elapsed);
  ranks_[static_cast<size_t>(stage - 1)] = rank;
  const int32_t bonus = VisitorBonusExp(mode_, rank);
  for (user::User* member : instance.users()) {
    static_cast<void>(SetVisitorBoardRank(*member, stage, rank, bonus));
    const Field* field = member->field();
    if (field != nullptr && VisitorStageOf(field->field_id()) != 0) {
      ShowRankBoard(*member, CountOf(*run, field->field_id()));
    }
  }
  if (const Field* field = instance.FindField(field_id)) {
    field->user_pool().Broadcast(net::packets::field::FieldEffectScreen(
        constants::kVisitorRankEffects[std::to_underlying(rank)]));
  }
  util::LogInfo(
      "[Visitor] instance {} stage {} rank {} in {}s", instance.id(), stage,
      constants::kVisitorRankLetters[std::to_underlying(rank)],
      timed_stage_ == stage
          ? std::chrono::duration_cast<std::chrono::seconds>(elapsed).count()
          : -1);
  if (stage == constants::kVisitorStageCount && !practice_ && !paid_) {
    paid_ = true;
    PayFinalClear(instance);
  }
}

void VisitorRules::PayFinalClear(const FieldInstance& instance) const {
  int32_t points = 0;
  for (const VisitorRank rank : ranks_) {
    points += constants::kVisitorRankPoints[std::to_underlying(rank)];
  }
  for (user::User* member : instance.users()) {
    const int64_t exp = VisitorBoardBonusExp(member->character_data(), mode_);
    const bool gained = exp > 0 && member->stat().IncExp(exp, true);
    Field* field = member->field();
    util::Rng* rng = field != nullptr ? field->rng() : nullptr;
    VisitorReward reward;
    if (rng != nullptr) {
      reward = RollVisitorReward(mode_, points, rare_boss_died_, *rng);
    }
    util::LogInfo(
        "[Visitor] instance {} character {} cleared: {} bonus EXP{}, {} rank "
        "points, piece {}, helmet {}",
        instance.id(), member->character_id(), exp,
        gained ? "" : " (not gained)", points, reward.piece, reward.helmet);
    if (reward.piece != 0) {
      GivePiece(*member, reward.piece);
    }
    if (reward.helmet) {
      GivePiece(*member, constants::kVisitorHelmet);
    }
  }
}

VisitorRules* FindVisitorRules(const user::User& user) {
  const Field* field = user.field();
  const FieldInstance* instance =
      field != nullptr ? field->instance() : nullptr;
  const PartyQuestRun* run =
      instance != nullptr ? instance->party_quest() : nullptr;
  return run != nullptr ? dynamic_cast<VisitorRules*>(run->rules()) : nullptr;
}

}  // namespace lonems::game::field
