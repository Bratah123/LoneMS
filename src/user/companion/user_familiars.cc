#include "user/companion/user_familiars.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/level.h"
#include "game/constants/companion/familiar_constants.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/equipment_enchant.h"
#include "game/item/item_use.h"
#include "game/stat/stat_bonus.h"
#include "net/client_socket.h"
#include "net/packets/familiar/familiar_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/find.h"
#include "util/log.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/familiar_info.h"
#include "wz/field_info.h"
#include "wz/item_info.h"

namespace lonems::user {

namespace {

using game::inventory::InventoryType;

}  // namespace

const game::character::FamiliarRecord* UserFamiliars::FindFamiliarRecord(
    const uint32_t familiar_id) const {
  const std::vector<game::character::FamiliarRecord>& records =
      user_.character_data().records().familiars;
  return util::FindPtr(records, familiar_id,
                       &game::character::FamiliarRecord::familiar_id);
}

game::familiar::Familiar* UserFamiliars::FindActiveFamiliar(
    const uint8_t slot, const uint32_t familiar_id, const uint8_t field_key) {
  if (!familiar_ || slot != game::familiar::kFamiliarSlot ||
      familiar_->familiar_id != familiar_id || field_key != user_.field_key() ||
      user_.dead()) {
    return nullptr;
  }
  const game::character::FamiliarRecord* record =
      FindFamiliarRecord(familiar_id);
  return record != nullptr &&
                 record->fatigue <
                     game::familiar::GetFamiliarTotalVitality(*record)
             ? &*familiar_
             : nullptr;
}

namespace {

game::familiar::Familiar MakeFamiliar(
    const uint32_t familiar_id, const FieldPosition& position,
    const std::chrono::steady_clock::time_point now) {
  game::familiar::Familiar familiar;
  familiar.familiar_id = familiar_id;
  familiar.x = position.x;
  familiar.y = position.y;
  familiar.move_action = position.move_action;
  familiar.foothold = position.foothold;
  const wz::FamiliarInfo& familiars = wz::FamiliarInfo::Get();
  const wz::FamiliarTemplate* familiar_template =
      familiars.GetFamiliar(static_cast<int32_t>(familiar_id));
  const wz::FamiliarPassive* passive =
      familiar_template != nullptr
          ? familiars.GetPassive(familiar_template->passive_item_id)
          : nullptr;
  familiar.passive.next_at =
      now +
      std::chrono::milliseconds(passive != nullptr ? passive->start_time : 0) -
      game::constants::kFamiliarPassiveSlack;
  return familiar;
}

int32_t SummonedPassiveItem(const game::familiar::Familiar& familiar) {
  const wz::FamiliarTemplate* familiar_template =
      wz::FamiliarInfo::Get().GetFamiliar(
          static_cast<int32_t>(familiar.familiar_id));
  return familiar_template != nullptr ? familiar_template->passive_item_id : 0;
}

}  // namespace

void UserFamiliars::OpenBoosterPack(const int16_t position) {
  namespace packet = net::packets::familiar;
  booster_pack_open_ = false;
  const auto refuse = [&](const packet::BoosterPackRefusal reason) {
    user_.inventory().ApplyInventoryChange({}, true);
    user_.socket().SendPacket(packet::FamiliarBoosterPackRefused(reason));
  };
  const auto* item =
      user_.character_data().GetItem(InventoryType::kCash, position);
  const auto* bundle =
      item != nullptr ? std::get_if<game::item::ItemSlotBundle>(item) : nullptr;
  if (position <= 0 || bundle == nullptr ||
      bundle->base.item_id != game::familiar::kBoosterPackItem ||
      (bundle->attribute & game::item::kProtectedAttribute) != 0 ||
      bundle->base.IsExpired(util::NowUnixMillis()) || user_.dead() ||
      user_.field() == nullptr || user_.field()->rng() == nullptr) {
    refuse(packet::BoosterPackRefusal::kInvalid);
    return;
  }
  const auto& familiars = wz::FamiliarInfo::Get();
  auto& rng = *user_.field()->rng();
  game::familiar::BoosterPackCards cards{};
  game::inventory::PlanBuilder plan(user_.character_data());
  plan.RemoveAt(InventoryType::kCash, position,
                game::familiar::kBoosterPackItem, 1);
  for (size_t index = 0; index < cards.size(); ++index) {
    const auto pool = familiars.booster_pack_cards(index + 1 < cards.size());
    if (pool.empty()) {
      refuse(packet::BoosterPackRefusal::kInvalid);
      return;
    }
    const auto choice = static_cast<size_t>(
        rng.NextInt(0, static_cast<int32_t>(pool.size() - 1)));
    cards[index] = pool[choice];
    plan.Add(cards[index], 1, 0);
  }
  const auto change = plan.Finish(user_.inventory().available_item_sns());
  if (!change) {
    refuse(change.error() == game::inventory::InventoryError::kInventoryFull
               ? packet::BoosterPackRefusal::kInventoryFull
               : packet::BoosterPackRefusal::kInvalid);
    return;
  }
  user_.inventory().ApplyInventoryChange(*change, true);
  user_.socket().SendPacket(packet::FamiliarBoosterPackCards(cards));
  user_.socket().SendPacket(
      packet::FamiliarBoosterPackResult(packet::BoosterPackResult::kReady));
  booster_pack_open_ = true;
}

void UserFamiliars::RevealBoosterPack() {
  namespace packet = net::packets::familiar;
  if (std::exchange(booster_pack_open_, false)) {
    user_.socket().SendPacket(
        packet::FamiliarBoosterPackResult(packet::BoosterPackResult::kReveal));
  }
}

void UserFamiliars::OnFamiliarRegisterRequest(
    const int16_t position, const int32_t item_id,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Familiar] {} CP 239 card {} at {} refused: {}",
                   user_.character_id(), item_id, position, why);
    user_.inventory().ApplyInventoryChange({}, true);
  };
  if (now - last_familiar_register_ <
      game::familiar::kFamiliarRegisterInterval) {
    refuse("too fast");
    return;
  }
  last_familiar_register_ = now;
  const wz::FamiliarInfo& familiars = wz::FamiliarInfo::Get();
  const wz::FamiliarTemplate* familiar_template =
      familiars.GetFamiliarByCard(item_id);
  if (familiar_template == nullptr) {
    refuse("no familiar for the card");
    return;
  }
  const auto familiar_id =
      static_cast<uint32_t>(familiar_template->familiar_id);
  const int64_t now_millis = util::NowUnixMillis();
  std::vector<game::character::FamiliarRecord>& records =
      user_.mutable_character_data().mutable_records().familiars;
  const auto found = std::ranges::find(
      records, familiar_id, &game::character::FamiliarRecord::familiar_id);
  const bool known = found != records.end();
  const bool expired =
      known && game::familiar::IsFamiliarExpired(*found, now_millis);
  if (known && !expired &&
      found->vitality >= game::familiar::kMaxFamiliarVitality) {
    refuse("every vitality orb is filled");
    return;
  }
  if (!known && records.size() >= familiars.familiars().size()) {
    refuse("the list is full");
    return;
  }
  const auto change = game::inventory::PlanUse(
      user_.character_data(), InventoryType::kConsume, position, item_id,
      game::familiar::kFamiliarCardCount, now_millis);
  if (!change) {
    refuse("no such card at the position");
    return;
  }
  user_.inventory().ApplyInventoryChange(*change, true);
  game::character::FamiliarRecord* record = known ? &*found : nullptr;
  if (record == nullptr) {
    record = &records.emplace_back();
  }
  if (!known || expired) {
    game::familiar::ResetFamiliarRecord(*record, familiar_id, now_millis);
  } else {
    static_cast<void>(game::familiar::HealFamiliarFatigue(*record, now_millis));
    ++record->vitality;
    ++record->max_vitality;
  }
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::familiar::FamiliarRegisterResult(*record, false));
}

void UserFamiliars::OnFamiliarSummonRequest(
    const game::familiar::FamiliarSummonRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr) {
    return;
  }
  if (request.mode != game::familiar::kFamiliarSummonMode) {
    if (familiar_ && familiar_->familiar_id == request.familiar_id) {
      DismissFamiliar(false);
    }
    return;
  }
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Familiar] {} summon of {} refused: {}",
                   user_.character_id(), request.familiar_id, why);
  };
  if (now - last_familiar_summon_ < game::familiar::kFamiliarSummonInterval) {
    refuse("too fast");
    return;
  }
  if (user_.dead()) {
    refuse("dead");
    return;
  }
  if (const game::field::FieldInstance* instance = user_.field()->instance();
      instance != nullptr && instance->no_familiar()) {
    refuse("the instance forbids familiars");
    return;
  }
  const wz::FamiliarInfo& familiars = wz::FamiliarInfo::Get();
  const wz::FamiliarTemplate* familiar_template =
      familiars.GetFamiliar(static_cast<int32_t>(request.familiar_id));
  if (familiar_template == nullptr) {
    refuse("no template");
    return;
  }
  if (user_.field()->field_template().field_type() ==
          game::familiar::kFamiliarBlockedFieldType ||
      familiars.IsBlockedField(user_.field()->field_id())) {
    refuse("a blocked field");
    return;
  }
  if (std::cmp_less(user_.character_data().character_stat().level,
                    familiar_template->level)) {
    refuse("level below the template");
    return;
  }
  RefreshFamiliarFatigue(request.familiar_id);
  const game::character::FamiliarRecord* record =
      FindFamiliarRecord(request.familiar_id);
  if (record == nullptr ||
      game::familiar::IsFamiliarExpired(*record, util::NowUnixMillis())) {
    refuse("not registered or expired");
    return;
  }
  if (record->fatigue != 0) {
    refuse("tired");
    return;
  }
  if (familiar_) {
    DismissFamiliar(false);
  }
  last_familiar_summon_ = now;
  familiar_ = MakeFamiliar(request.familiar_id, user_.mutable_position(), now);
  user_.field()->user_pool().Broadcast(
      net::packets::familiar::FamiliarEnterField(user_.character_id(),
                                                 *familiar_, *record));
}

void UserFamiliars::OnFamiliarRenameRequest(
    const uint32_t familiar_id, const std::string_view name,
    const std::chrono::steady_clock::time_point now) {
  const std::vector<game::character::FamiliarRecord>& records =
      user_.character_data().records().familiars;
  const auto found = std::ranges::find(
      records, familiar_id, &game::character::FamiliarRecord::familiar_id);
  if (now - last_familiar_rename_ < game::constants::kFamiliarRenameInterval ||
      found == records.end() || found->unknown_flag_21 != 0 ||
      found->name.view() == name ||
      !game::familiar::IsValidFamiliarName(name)) {
    user_.socket().SendPacket(net::packets::familiar::FamiliarInvalidName());
    return;
  }
  last_familiar_rename_ = now;
  game::character::FamiliarRecord& record =
      user_.mutable_character_data()
          .mutable_records()
          .familiars[static_cast<size_t>(found - records.begin())];
  record.name.assign(name);
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::familiar::FamiliarRegisterResult(record, true));
  if (familiar_ && familiar_->familiar_id == familiar_id &&
      user_.field() != nullptr) {
    user_.field()->user_pool().Broadcast(net::packets::familiar::FamiliarRename(
        user_.character_id(), familiar_id, record.name.view()));
  }
}

void UserFamiliars::OnFamiliarSkillRequest(
    const game::familiar::FamiliarSkillRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || !familiar_ ||
      request.slot != game::familiar::kFamiliarSlot ||
      request.familiar_id != familiar_->familiar_id ||
      request.field_key != user_.field_key() || user_.dead()) {
    return;
  }
  game::familiar::Familiar& summoned = *familiar_;
  const int32_t passive_item = SummonedPassiveItem(summoned);
  const wz::FamiliarPassive* passive =
      wz::FamiliarInfo::Get().GetPassive(passive_item);
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(passive_item);
  if (passive == nullptr || item == nullptr) {
    return;
  }
  const game::familiar::FamiliarPassiveGrant grant = summoned.passive.Take(now);
  if (grant == game::familiar::FamiliarPassiveGrant::kNone) {
    util::LogDebug("[Familiar] {} CP 527 before the passive's interval",
                   user_.character_id());
    return;
  }
  const game::item::StatChangeEffect effect =
      game::item::GetFamiliarPassiveEffect(*item);
  if (!effect.buff.AllowsField(user_.field()->field_id())) {
    user_.buffs().ResetTemporaryStat(-passive_item);
    return;
  }
  if (!effect.buff.empty()) {
    user_.buffs().ApplyItemBuff(effect.buff, passive_item, now);
  }
  if (grant != game::familiar::FamiliarPassiveGrant::kFull) {
    return;
  }
  summoned.passive.next_at = now +
                             std::chrono::milliseconds(passive->interval) -
                             game::constants::kFamiliarPassiveSlack;
  if (effect.heals()) {
    const auto heal = [&](User& target) {
      const game::item::StatChangeHeal healed =
          game::item::ResolveHeal(effect, target.stat().basic_stat().mhp,
                                  target.stat().basic_stat().mmp);
      target.stat().IncHp(healed.hp);
      if (!game::character::IsNoManaJob(
              target.character_data().character_stat().job)) {
        target.stat().IncMp(healed.mp);
      }
    };
    heal(user_);
    if (passive->party_target) {
      for (const uint32_t member :
           user_.party().mutable_party_members().character_ids) {
        User* target = member != 0 && member != user_.character_id()
                           ? user_.field()->user_pool().Find(member)
                           : nullptr;
        if (target != nullptr && !target->dead()) {
          heal(*target);
        }
      }
    }
  }
  game::character::FamiliarRecord* record = nullptr;
  for (game::character::FamiliarRecord& held :
       user_.mutable_character_data().mutable_records().familiars) {
    if (held.familiar_id == summoned.familiar_id) {
      record = &held;
    }
  }
  if (record == nullptr) {
    return;
  }
  if (passive->dec_fatigue > 0) {
    for (game::character::FamiliarRecord& held :
         user_.mutable_character_data().mutable_records().familiars) {
      const bool targeted =
          passive->fatigue_targets.empty()
              ? held.familiar_id == summoned.familiar_id
              : std::ranges::contains(passive->fatigue_targets,
                                      held.familiar_id);
      if (!targeted || held.fatigue == 0) {
        continue;
      }
      held.fatigue = static_cast<uint32_t>(
          std::max<int64_t>(int64_t{held.fatigue} - passive->dec_fatigue, 0));
      user_.MarkDirty();
      user_.socket().SendPacket(net::packets::familiar::FamiliarFatigueUpdate(
          user_.character_id(), held));
    }
  }
  if (passive->reward_meso > 0 &&
      record->fatigue + static_cast<uint32_t>(passive->inc_fatigue) <=
          game::familiar::GetFamiliarTotalVitality(*record) &&
      user_.inventory().IncMoney(passive->reward_meso, true)) {
    IncFamiliarFatigue(static_cast<uint32_t>(passive->inc_fatigue));
  }
}

void UserFamiliars::DismissFamiliar(const bool escaped) {
  if (!familiar_) {
    return;
  }
  user_.buffs().ResetTemporaryStat(-SummonedPassiveItem(*familiar_));
  familiar_.reset();
  if (user_.field() != nullptr) {
    user_.field()->user_pool().Broadcast(
        net::packets::familiar::FamiliarLeaveField(user_.character_id()));
  }
  if (escaped) {
    user_.socket().SendPacket(net::packets::user::UserEffectLocal(
        net::packets::user::UserEffectType::kFamiliarEscape));
    if (user_.field() != nullptr) {
      user_.field()->user_pool().Broadcast(
          net::packets::user::UserEffectRemote(
              user_.character_id(),
              net::packets::user::UserEffectType::kFamiliarEscape),
          &user_);
    }
  }
}

void UserFamiliars::IncFamiliarFatigue(const uint32_t delta) {
  if (!familiar_ || delta == 0) {
    return;
  }
  for (game::character::FamiliarRecord& record :
       user_.mutable_character_data().mutable_records().familiars) {
    if (record.familiar_id != familiar_->familiar_id) {
      continue;
    }
    familiar_->fatigue_update_pending = true;
    const uint32_t total = game::familiar::GetFamiliarTotalVitality(record);
    record.fatigue = std::min(total, record.fatigue + delta);
    record.last_inc_date = util::NowUnixMillis();
    user_.MarkDirty();
    if (record.fatigue >= total) {
      user_.socket().SendPacket(net::packets::familiar::FamiliarFatigueUpdate(
          user_.character_id(), record));
      DismissFamiliar(true);
    }
    return;
  }
}

bool UserFamiliars::SetFamiliarFatigue(const uint32_t familiar_id,
                                       const uint32_t fatigue) {
  for (game::character::FamiliarRecord& record :
       user_.mutable_character_data().mutable_records().familiars) {
    if (record.familiar_id == familiar_id) {
      record.fatigue = fatigue;
      record.last_inc_date = util::NowUnixMillis();
      user_.MarkDirty();
      user_.socket().SendPacket(net::packets::familiar::FamiliarFatigueUpdate(
          user_.character_id(), record));
      return true;
    }
  }
  return false;
}

void UserFamiliars::RefreshFamiliarFatigue(const uint32_t familiar_id) {
  if (familiar_ && familiar_->familiar_id == familiar_id) {
    return;
  }
  for (game::character::FamiliarRecord& record :
       user_.mutable_character_data().mutable_records().familiars) {
    if (record.familiar_id == familiar_id &&
        game::familiar::HealFamiliarFatigue(record, util::NowUnixMillis())) {
      user_.MarkDirty();
      user_.socket().SendPacket(net::packets::familiar::FamiliarFatigueUpdate(
          user_.character_id(), record));
    }
  }
}

void UserFamiliars::UpdateFamiliar(
    const std::chrono::steady_clock::time_point now) {
  if (!familiar_) {
    return;
  }
  const game::character::FamiliarRecord* record =
      FindFamiliarRecord(familiar_->familiar_id);
  if (record == nullptr ||
      (record->date_expire != 0 &&
       game::familiar::IsFamiliarExpired(*record, util::NowUnixMillis()))) {
    DismissFamiliar(false);
    return;
  }
  if (familiar_->fatigue_update_pending &&
      now - last_familiar_fatigue_send_ >=
          game::constants::kFamiliarFatigueSendInterval) {
    familiar_->fatigue_update_pending = false;
    last_familiar_fatigue_send_ = now;
    user_.socket().SendPacket(net::packets::familiar::FamiliarFatigueUpdate(
        user_.character_id(), *record));
  }
}

void UserFamiliars::PlaceFamiliar(
    const std::chrono::steady_clock::time_point now) {
  if (familiar_) {
    familiar_->x = user_.position().x;
    familiar_->y = user_.position().y;
    familiar_->foothold = user_.position().foothold;
    familiar_->move_action = user_.position().move_action;
    familiar_->passive.buffs_pending = true;
  } else {
    RestoreCarriedFamiliar(now);
  }
  if (!familiar_ || user_.field() == nullptr) {
    return;
  }
  // 0x73CDEC resolves the foothold. A spawn position has none
  if (const auto floor = game::field::GetSpawnFloor(
          user_.field()->field_template(), familiar_->x, familiar_->y)) {
    familiar_->foothold = static_cast<uint16_t>(floor->foothold);
    familiar_->y = static_cast<int16_t>(floor->y);
    familiar_->move_action = static_cast<uint8_t>(
        game::constants::kFamiliarStandAction | (familiar_->move_action & 1));
  }
}

void UserFamiliars::RestoreCarriedFamiliar(
    const std::chrono::steady_clock::time_point now) {
  const uint32_t carried = std::exchange(carried_familiar_id_, 0);
  const game::character::FamiliarRecord* record =
      carried != 0 ? FindFamiliarRecord(carried) : nullptr;
  if (record != nullptr &&
      wz::FamiliarInfo::Get().GetFamiliar(static_cast<int32_t>(carried)) !=
          nullptr &&
      !game::familiar::IsFamiliarExpired(*record, util::NowUnixMillis()) &&
      record->fatigue < game::familiar::GetFamiliarTotalVitality(*record)) {
    familiar_ = MakeFamiliar(carried, user_.mutable_position(), now);
  }
}

void UserFamiliars::OnFamiliarEnteredField() {
  if (!familiar_) {
    return;
  }
  const game::character::FamiliarRecord* record =
      FindFamiliarRecord(familiar_->familiar_id);
  if (record == nullptr) {
    familiar_.reset();
    return;
  }
  user_.socket().SendPacket(net::packets::familiar::FamiliarTransferField(
      user_.character_id(), *familiar_, *record));
  const int32_t passive_item = SummonedPassiveItem(*familiar_);
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(passive_item);
  if (item != nullptr && user_.field() != nullptr &&
      !game::item::GetFamiliarPassiveEffect(*item).buff.AllowsField(
          user_.field()->field_id())) {
    user_.buffs().ResetTemporaryStat(-passive_item);
  }
}

uint32_t UserFamiliars::TakeFamiliarForMigration() {
  if (!familiar_) {
    return 0;
  }
  const uint32_t familiar_id = familiar_->familiar_id;
  user_.buffs().ResetTemporaryStat(-SummonedPassiveItem(*familiar_));
  familiar_.reset();
  return familiar_id;
}

UserFamiliars::UserFamiliars(User& user) : user_(user) {}

}  // namespace lonems::user
