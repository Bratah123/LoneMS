#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <span>
#include <variant>

#include "game/character/character_stat.h"
#include "game/constants/item/reward_constants.h"
#include "game/constants/profession/profession_constants.h"
#include "game/field/field.h"
#include "game/field/field_pools.h"
#include "game/field/pool/reactor_pool.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "game/profession/gather.h"
#include "game/profession/profession.h"
#include "game/reward/reward.h"
#include "game/rune_stone/rune_stone.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "net/packets/user/gather_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/profession/user_profession.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/making_skill_recipe_info.h"
#include "wz/reactor_info.h"

namespace lonems::game::field {

namespace {

// Claims one tick resets at most, the rest wait for the next tick
constexpr size_t kMaxGatherClaimsExpiredPerTick = 16;
// A reactor more than kGatherProficiencyLevelGap below the skill gives half
constexpr int32_t kGatherLowReactorProficiencyDivisor = 2;

bool IsGatherBlockedByForm(const user::User& user) {
  const stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  if (temporary.GetValue(stat::CharacterTemporaryStat::kMorph) > 0 ||
      temporary.GetValue(stat::CharacterTemporaryStat::kInflation) > 0) {
    return true;
  }
  return temporary.GetValue(stat::CharacterTemporaryStat::kRideVehicle) != 0 &&
         !stat::IsMechanicVehicle(temporary) &&
         !stat::IsWildhunterJaguarVehicle(temporary);
}

net::packets::gather::GatherResult NoGatherSkillResult(
    const int32_t reactor_type) {
  return reactor_type == constants::profession::kHerbReactorType
             ? net::packets::gather::GatherResult::kNoHerbalism
             : net::packets::gather::GatherResult::kNoMining;
}

net::packets::gather::GatherResult NoGatherToolResult(
    const int32_t reactor_type) {
  return reactor_type == constants::profession::kHerbReactorType
             ? net::packets::gather::GatherResult::kNoHerbTool
             : net::packets::gather::GatherResult::kNoMineTool;
}

// One use off a held tool that counts its durability
void WearGatheringTool(user::User& user,
                       const profession::GatherSession& session) {
  if (session.tool_position <= 0) {
    return;
  }
  const inventory::InventoryItem* slot =
      user.character_data()
          .inventory(inventory::InventoryType::kEquip)
          .Find(session.tool_position);
  const auto* equip =
      slot != nullptr ? std::get_if<item::ItemSlotEquip>(&slot->item) : nullptr;
  if (equip == nullptr || equip->base.item_id != session.tool_item_id ||
      equip->item.durability <= 0) {
    return;
  }
  item::ItemSlotEquip worn = *equip;
  --worn.item.durability;
  if (!user.inventory().ReplaceEquip(session.tool_position, worn)) {
    util::LogWarn("[Gather] {} tool {} at {} kept its durability",
                  user.character_id(), session.tool_item_id,
                  session.tool_position);
  }
}

}  // namespace

net::packets::gather::GatherResult Field::StartGather(
    user::User& user, const ObjectId reactor_object_id,
    const FieldClock::time_point now) {
  using net::packets::gather::GatherResult;
  const Reactor* reactor = pools_->reactor_pool.Find(reactor_object_id);
  const int32_t reactor_type =
      reactor != nullptr ? profession::GetGatherReactorType(
                               reactor->reactor_template->template_id())
                         : 0;
  if (reactor_type == 0) {
    return GatherResult::kUnknownError;
  }
  const wz::ReactorTemplate& data = *reactor->reactor_template;
  if (reactor->gatherer_id != 0) {
    return GatherResult::kAlreadyGathering;
  }
  const wz::ReactorState* state = FindReactorState(*reactor);
  if (state == nullptr || !profession::FindGatherEventIndex(*state)) {
    return GatherResult::kNotReady;
  }
  const user::FieldPosition& position = user.position();
  if (std::abs(position.x - reactor->x) >
          constants::profession::kGatherReachX ||
      std::abs(position.y - reactor->y) >
          constants::profession::kGatherReachY) {
    return GatherResult::kTooFar;
  }
  const int32_t skill_level =
      user.profession()
          .GetMakingSkill(profession::GatherSkillOfReactorType(reactor_type))
          .level;
  if (skill_level <= 0) {
    return NoGatherSkillResult(reactor_type);
  }
  const std::optional<profession::GatheringTool> tool =
      profession::FindGatheringTool(user.character_data(), reactor_type,
                                    skill_level, util::NowUnixMillis());
  const int32_t tool_skill_level = tool ? tool->info->inc_skill_level : 0;
  if (skill_level + tool_skill_level < data.level()) {
    return GatherResult::kLevelTooLow;
  }
  if (data.not_fatigue() == 0 &&
      user.character_data().character_stat().fatigue >=
          constants::profession::kMaxFatigue) {
    return GatherResult::kTooTired;
  }
  if (IsGatherBlockedByForm(user)) {
    return GatherResult::kSilent;
  }
  if (!tool) {
    return NoGatherToolResult(reactor_type);
  }
  const bool mounted = user.buffs().temporary_stats().GetValue(
                           stat::CharacterTemporaryStat::kRideVehicle) != 0;
  const std::chrono::milliseconds swing =
      profession::GetGatherSwingTime(tool->info->inc_speed, mounted);
  if (!pools_->reactor_pool.ClaimGather(reactor_object_id, user.character_id(),
                                        swing, now)) {
    return GatherResult::kUnknownError;
  }
  user.profession().set_gather(
      profession::GatherSession{.reactor_object_id = reactor_object_id,
                                .reactor_template_id = data.template_id(),
                                .tool_item_id = tool->item_id,
                                .tool_position = tool->position});
  return GatherResult::kStart;
}

bool Field::OnGatherHit(const user::User& user,
                        const ReactorHitRequest& request,
                        const FieldClock::time_point now) {
  const Reactor* reactor = pools_->reactor_pool.Find(request.object_id);
  if (reactor == nullptr ||
      profession::GetGatherReactorType(
          reactor->reactor_template->template_id()) == 0) {
    return false;
  }
  const std::optional<profession::GatherSession>& session =
      user.profession().gather();
  if (!session || session->reactor_object_id != request.object_id ||
      !pools_->reactor_pool.HitGather(request.object_id, user.character_id(),
                                      request.delay, now, user_pool_)) {
    util::LogInfo("[Gather] {} swing at reactor {} not counted",
                  user.character_id(), request.object_id);
  }
  return true;
}

void Field::EndGather(user::User& user, const ObjectId reactor_object_id,
                      const FieldClock::time_point now) {
  const std::optional<profession::GatherSession> session =
      user.profession().gather();
  if (!session || session->reactor_object_id != reactor_object_id) {
    return;
  }
  user.profession().set_gather(std::nullopt);
  const Reactor* reactor = pools_->reactor_pool.Find(reactor_object_id);
  if (reactor == nullptr || reactor->gatherer_id != user.character_id()) {
    user_pool_.Broadcast(
        net::packets::gather::GatherActionSetEnd(user.character_id()), &user);
    return;
  }
  const wz::ReactorTemplate& data = *reactor->reactor_template;
  const wz::ReactorState* state = FindReactorState(*reactor);
  const int32_t needed_hits = profession::CountGatherStates(data);
  const bool long_enough = now - reactor->gather_claimed_at >=
                           reactor->gather_swing * needed_hits *
                               constants::profession::kGatherTotalTimePercent /
                               util::kPercent32;
  const bool complete =
      reactor->gather_hits >= needed_hits &&
      (state == nullptr || !profession::FindGatherEventIndex(*state)) &&
      long_enough;
  if (!complete) {
    util::LogInfo("[Gather] {} canceled reactor {} after {} swings",
                  user.character_id(), reactor_object_id, reactor->gather_hits);
    // GatheringStateCheck 0x14C0080 keeps the gauge after its last swing
    if (reactor->gather_hits >= profession::GetGatherHitCount(data) ||
        long_enough) {
      user.socket().SendPacket(
          net::packets::gather::UserGatherResult(user.character_id(), false));
    }
    user_pool_.Broadcast(
        net::packets::gather::GatherActionSetEnd(user.character_id()), &user);
    pools_->reactor_pool.ResetGather(reactor_object_id, now, user_pool_);
    return;
  }
  const int16_t drop_x = reactor->x;
  const int16_t drop_y = reactor->y;
  const int32_t reactor_level = data.level();
  const bool not_fatigue = data.not_fatigue() != 0;
  const int32_t reactor_type =
      profession::GetGatherReactorType(data.template_id());
  user_pool_.Broadcast(
      net::packets::gather::UserGatherResult(user.character_id(), true));
  user_pool_.Broadcast(
      net::packets::gather::GatherActionSetEnd(user.character_id()), &user);
  pools_->reactor_pool.FinishGather(reactor_object_id, now, user_pool_);

  if (channel_->rewards != nullptr && channel_->rng != nullptr) {
    reward::RewardRollList drops;
    profession::RollGatherDrops(
        *channel_->rewards, session->reactor_template_id,
        user.buffs().temporary_stats().GetValue(
            stat::CharacterTemporaryStat::kGatherDropR),
        wz::MakingSkillRecipeInfo::Get().FindGatheringTool(
            session->tool_item_id),
        user.character_data(), *channel_->rng, drops);
    const std::span<const reward::RewardRoll> rolled = drops.view();
    const auto first_offset =
        -static_cast<int32_t>(rolled.size() - 1) * constants::kDropSpacing / 2;
    for (size_t index = 0; index < rolled.size(); ++index) {
      const int32_t offset =
          first_offset + static_cast<int32_t>(index) * constants::kDropSpacing;
      static_cast<void>(DropReactorItem(
          rolled[index].item_id, rolled[index].count,
          static_cast<int16_t>(drop_x + offset), drop_y, reactor_object_id,
          user.character_id(), now, std::nullopt,
          rolled[index].quest_id != 0 ? ReactorDropKind::kOwnerOnly
                                      : ReactorDropKind::kPlain));
    }
  }

  if (!not_fatigue) {
    user.profession().IncFatigue(constants::profession::kGatherFatigue);
  }
  const int32_t skill_id = profession::GatherSkillOfReactorType(reactor_type);
  const int32_t skill_level = user.profession().GetMakingSkill(skill_id).level;
  const int32_t proficiency =
      reactor_level >=
              skill_level - constants::profession::kGatherProficiencyLevelGap
          ? constants::profession::kGatherIncProficiency
          : constants::profession::kGatherIncProficiency /
                kGatherLowReactorProficiencyDivisor;
  static_cast<void>(
      user.profession().IncProfessionProficiency(skill_id, proficiency));
  character::NonCombatStatExp trait{};
  trait[character::NonCombatStatIndex(
      reactor_type == constants::profession::kHerbReactorType
          ? character::cs::kSenseExp
          : character::cs::kInsightExp)] =
      constants::profession::kGatherTraitExp;
  static_cast<void>(user.stat().IncNonCombatStatExp(trait, true));
  WearGatheringTool(user, *session);
  util::LogInfo("[Gather] {} gathered reactor {} (template {})",
                user.character_id(), reactor_object_id,
                session->reactor_template_id);
}

void Field::ReleaseGather(user::User& user, const FieldClock::time_point now) {
  const std::optional<profession::GatherSession>& gather =
      user.profession().gather();
  if (!gather) {
    return;
  }
  const ObjectId reactor_object_id = gather->reactor_object_id;
  user.profession().set_gather(std::nullopt);
  if (const Reactor* reactor = pools_->reactor_pool.Find(reactor_object_id);
      reactor != nullptr && reactor->gatherer_id == user.character_id()) {
    pools_->reactor_pool.ResetGather(reactor_object_id, now, user_pool_);
  }
  user_pool_.Broadcast(
      net::packets::gather::GatherActionSetEnd(user.character_id()), &user);
}

void Field::UpdateGathering(const FieldClock::time_point now) {
  if (pools_->reactor_pool.has_active_gather_claims()) {
    std::array<uint32_t, kMaxGatherClaimsExpiredPerTick> expired{};
    const size_t count =
        pools_->reactor_pool.ExpireGatherClaims(now, user_pool_, expired);
    for (const uint32_t character_id : std::span(expired).first(count)) {
      user::User* user = user_pool_.Find(character_id);
      if (user == nullptr) {
        continue;
      }
      user->profession().set_gather(std::nullopt);
      user_pool_.Broadcast(
          net::packets::gather::GatherActionSetEnd(character_id), user);
    }
  }
  if (channel_->rng != nullptr) {
    const rune_stone::RuneStone* stone = pools_->rune_stone_pool.stone();
    pools_->reactor_pool.UpdateRareGather(
        now, *field_template_, pools_->mob_pool, instance_ != nullptr,
        stone != nullptr ? std::optional(stone->x) : std::nullopt, user_pool_,
        *channel_->rng);
  }
}

}  // namespace lonems::game::field
