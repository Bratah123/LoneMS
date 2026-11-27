#include "user/companion/user_pets.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/new_character.h"
#include "game/constants/item/item_constants.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/donor/clone_item.h"
#include "game/evolving/evolving_system.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/item_use.h"
#include "game/quest/quest_act.h"
#include "game/shop/shop.h"
#include "game/stat/basic_stat.h"
#include "net/client_socket.h"
#include "net/packets/pet/pet_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_use.h"
#include "user/inventory/user_shop.h"
#include "user/quest/user_quests.h"
#include "user/user.h"
#include "util/ascii.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/pet_info.h"
#include "wz/wz_package.h"

namespace lonems::user {

namespace {

using game::inventory::InventoryType;

using game::quest::QuestRandom;

using game::pet::PetEffect;

using game::pet::PetLeaveReason;

using game::pet::PetSkill;

const game::item::ItemSlotPet* PetOf(
    const game::inventory::InventoryItem* slot) {
  return slot != nullptr ? std::get_if<game::item::ItemSlotPet>(&slot->item)
                         : nullptr;
}

// A resend of the item already at the position, which SetItem just replaces
game::inventory::InventoryOperation PetResend(const int16_t position) {
  return {.type = game::inventory::InventoryOperationType::kAdd,
          .tab = InventoryType::kCash,
          .position = position,
          .client_only = true};
}

}  // namespace

const game::inventory::InventoryItem* UserPets::FindPetItem(
    const int64_t cash_item_sn) const {
  const game::inventory::InventoryItem* found = nullptr;
  if (cash_item_sn == 0) {
    return nullptr;
  }
  user_.character_data()
      .inventory(InventoryType::kCash)
      .ForEachItem([&](const game::inventory::InventoryItem& slot) {
        if (found == nullptr && slot.position > 0 &&
            std::holds_alternative<game::item::ItemSlotPet>(slot.item) &&
            game::item::Base(slot.item).cash_item_sn == cash_item_sn) {
          found = &slot;
        }
      });
  return found;
}

game::pet::Pet* UserPets::FindPet(const uint32_t slot) {
  if (slot >= pets_.size()) {
    return nullptr;
  }
  std::optional<game::pet::Pet>& pet = pets_[slot];
  return pet ? &*pet : nullptr;
}

const game::item::ItemSlotPet* UserPets::FindOutPetItem(const uint32_t slot) {
  const game::pet::Pet* pet = FindPet(slot);
  return pet != nullptr ? PetOf(FindPetItem(pet->cash_item_sn)) : nullptr;
}

template <typename Edit>
std::optional<int16_t> UserPets::EditPetItem(const int64_t cash_item_sn,
                                             const Edit& edit) {
  const game::inventory::InventoryItem* found = FindPetItem(cash_item_sn);
  if (found == nullptr) {
    return std::nullopt;
  }
  game::inventory::InventoryItem updated = *found;
  const int16_t position = updated.position;
  edit(std::get<game::item::ItemSlotPet>(updated.item));
  user_.mutable_character_data()
      .mutable_inventory(InventoryType::kCash)
      .Put(std::move(updated));
  user_.MarkDirty();
  return position;
}

void UserPets::LeavePet(const uint8_t slot, const PetLeaveReason reason) {
  const std::optional<game::pet::Pet> leaving = pets_[slot];
  if (!leaving) {
    return;
  }
  const game::pet::Pet& pet = *leaving;
  pets_[slot].reset();
  static_cast<void>(EditPetItem(
      pet.cash_item_sn,
      [](game::item::ItemSlotPet& item) { item.active_state = 0; }));
  if (user_.field() != nullptr) {
    user_.field()->user_pool().Broadcast(
        net::packets::pet::PetDeactivated(user_.character_id(), slot, reason));
  }
}

void UserPets::SendPetEffect(const uint8_t slot, const PetEffect effect) {
  user_.socket().SendPacket(
      net::packets::user::UserEffectLocalPet(effect, slot));
  if (user_.field() != nullptr) {
    user_.field()->user_pool().Broadcast(
        net::packets::user::UserEffectRemotePet(user_.character_id(), effect,
                                                slot),
        &user_);
  }
}

bool UserPets::GivePetTameness(game::item::ItemSlotPet& item,
                               const int32_t amount) {
  namespace constants = game::constants;
  item.tameness = static_cast<int16_t>(std::clamp<int32_t>(
      item.tameness + amount, 0, constants::kPetMaxTameness));
  const uint8_t level = game::pet::GetLevelForTameness(item.tameness);
  if (level <= item.level) {
    return false;
  }
  item.level = level;
  return true;
}

void UserPets::OnActivatePetRequest(const int16_t position) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Pet] {} CP 236 at {} refused: {}", user_.character_id(),
                   position, why);
    user_.inventory().ApplyInventoryChange({}, true);
  };
  const game::inventory::InventoryItem* slot =
      user_.character_data().inventory(InventoryType::kCash).Find(position);
  const game::item::ItemSlotPet* item = PetOf(slot);
  if (item == nullptr || user_.field() == nullptr) {
    refuse("no pet at the position");
    return;
  }
  const int64_t sn = item->base.cash_item_sn;
  if (item->active_state != 0) {
    const auto index = static_cast<uint8_t>(item->active_state - 1);
    if (index < pets_.size() && pets_[index]) {
      LeavePet(index, PetLeaveReason::kNone);
    } else {
      static_cast<void>(EditPetItem(
          sn, [](game::item::ItemSlotPet& pet) { pet.active_state = 0; }));
    }
    game::inventory::InventoryChange change;
    static_cast<void>(change.Push(PetResend(position)));
    user_.inventory().ApplyInventoryChange(change, true);
    return;
  }
  if ((static_cast<uint32_t>(user_.field()->field_template().field_limit()) &
       game::constants::kFieldOptPetLimit) != 0) {
    refuse("field limit");
    return;
  }
  if (game::constants::IsStarPlanetField(user_.field()->field_id()) &&
      !game::constants::IsStarPlanetUseableCashItem(item->base.item_id)) {
    refuse("not a Star Planet pet");
    return;
  }
  const game::pet::PetLife life =
      game::pet::GetPetLife(*item, util::NowUnixMillis());
  if (life == game::pet::PetLife::kExpired) {
    static_cast<void>(EditPetItem(
        sn, [](game::item::ItemSlotPet& pet) { pet.date_dead = 0; }));
    game::inventory::InventoryChange change;
    static_cast<void>(change.Push(PetResend(position)));
    user_.inventory().ApplyInventoryChange(change, true);
    return;
  }
  if (life == game::pet::PetLife::kDead) {
    refuse("dead");
    return;
  }
  auto* const free_slot = std::ranges::find_if(
      pets_, [](const auto& pet) { return !pet.has_value(); });
  if (free_slot == pets_.end()) {
    refuse("three pets out");
    return;
  }
  const auto index = static_cast<uint8_t>(free_slot - pets_.begin());
  pets_[index] = MakePet(sn, index);
  const std::optional<int16_t> placed =
      EditPetItem(sn, [index](game::item::ItemSlotPet& pet) {
        pet.active_state = static_cast<uint8_t>(index + 1);
      });
  const game::item::ItemSlotPet* out = FindOutPetItem(index);
  if (!placed || out == nullptr) {
    pets_[index].reset();
    refuse("the pet went");
    return;
  }
  const std::optional<game::pet::Pet>& pet = pets_[index];
  if (!pet) {
    return;
  }
  user_.field()->user_pool().Broadcast(
      net::packets::pet::PetActivated(user_.character_id(), *pet, *out));
  game::inventory::InventoryChange change;
  static_cast<void>(change.Push(PetResend(*placed)));
  user_.inventory().ApplyInventoryChange(change, true);
  if (const game::item::ItemSlotPet* sent = FindOutPetItem(index);
      sent != nullptr && sent->exception_count != 0) {
    user_.socket().SendPacket(net::packets::pet::PetLoadExceptionList(
        user_.character_id(), index, *sent));
  }
}

game::pet::Pet UserPets::MakePet(const int64_t cash_item_sn,
                                 const uint8_t slot) const {
  game::pet::Pet pet;
  pet.cash_item_sn = cash_item_sn;
  pet.slot = slot;
  pet.x = user_.position().x;
  pet.y = user_.position().y;
  pet.foothold = user_.position().foothold;
  pet.move_action = user_.position().move_action;
  if (user_.field() == nullptr) {
    return pet;
  }
  if (const auto floor = game::field::GetSpawnFloor(
          user_.field()->field_template(), pet.x, pet.y)) {
    pet.foothold = static_cast<uint16_t>(floor->foothold);
    pet.y = static_cast<int16_t>(floor->y);
    pet.move_action = static_cast<uint8_t>(game::constants::kPetStandAction |
                                           (pet.move_action & 1));
  }
  return pet;
}

void UserPets::PlacePets() {
  const game::pet::PetSlots previous = pets_;
  pets_ = {};
  pet_resend_count_ = 0;
  if (user_.field() == nullptr) {
    return;
  }
  const bool allowed =
      (static_cast<uint32_t>(user_.field()->field_template().field_limit()) &
       game::constants::kFieldOptPetLimit) == 0;
  const game::inventory::Inventory& cash =
      user_.character_data().inventory(InventoryType::kCash);
  const int64_t now_millis = util::NowUnixMillis();
  for (int16_t position = 1; std::cmp_less_equal(position, cash.slot_count());
       ++position) {
    const game::item::ItemSlotPet* item = PetOf(cash.Find(position));
    if (item == nullptr || item->active_state == 0) {
      continue;
    }
    const int64_t sn = item->base.cash_item_sn;
    const size_t index = item->active_state - size_t{1};
    const game::pet::PetLife life = game::pet::GetPetLife(*item, now_millis);
    const bool over = life == game::pet::PetLife::kExpired;
    if (over || life == game::pet::PetLife::kDead || index >= pets_.size() ||
        (allowed && pets_[index])) {
      static_cast<void>(EditPetItem(sn, [over](game::item::ItemSlotPet& pet) {
        pet.active_state = 0;
        if (over) {
          pet.date_dead = 0;
        }
      }));
      if (pet_resend_count_ < pet_resends_.size()) {
        pet_resends_.at(pet_resend_count_++) = position;
      }
      continue;
    }
    if (allowed) {
      game::pet::Pet pet = MakePet(sn, static_cast<uint8_t>(index));
      for (const std::optional<game::pet::Pet>& old : previous) {
        if (old && old->cash_item_sn == sn) {
          pet.hunger_updates = old->hunger_updates;
        }
      }
      pets_[index] = pet;
    }
  }
}

void UserPets::OnPetsEnteredField() {
  if (pet_resend_count_ != 0) {
    game::inventory::InventoryChange change;
    for (const int16_t position :
         std::span(pet_resends_).first(pet_resend_count_)) {
      static_cast<void>(change.Push(PetResend(position)));
    }
    pet_resend_count_ = 0;
    user_.inventory().ApplyInventoryChange(change, false);
  }
  for (const std::optional<game::pet::Pet>& pet : pets_) {
    if (!pet) {
      continue;
    }
    const game::item::ItemSlotPet* item = FindOutPetItem(pet->slot);
    if (item == nullptr) {
      continue;
    }
    user_.socket().SendPacket(
        net::packets::pet::PetActivated(user_.character_id(), *pet, *item));
    if (item->exception_count != 0) {
      user_.socket().SendPacket(net::packets::pet::PetLoadExceptionList(
          user_.character_id(), pet->slot, *item));
    }
  }
  if (user_.field() == nullptr ||
      (static_cast<uint32_t>(user_.field()->field_template().field_limit()) &
       game::constants::kFieldOptPetLimit) == 0) {
    return;
  }
  for (size_t index = 0; index < pets_.size(); ++index) {
    const auto slot = static_cast<uint8_t>(index);
    if (game::inventory::FindActivePet(user_.character_data(), slot) !=
        nullptr) {
      user_.socket().SendPacket(net::packets::pet::PetDeactivated(
          user_.character_id(), slot, PetLeaveReason::kNotAllowed));
      return;
    }
  }
}

void UserPets::UpdatePets(const std::chrono::steady_clock::time_point now) {
  namespace constants = game::constants;
  if (now < next_pet_update_at_) {
    return;
  }
  next_pet_update_at_ = now + constants::kPetUpdateInterval;
  const int64_t now_millis = util::NowUnixMillis();
  game::inventory::InventoryChange change;
  for (size_t index = 0; index < pets_.size(); ++index) {
    const auto slot = static_cast<uint8_t>(index);
    std::optional<game::pet::Pet>& live = pets_[index];
    if (!live) {
      continue;
    }
    game::pet::Pet& pet = *live;
    const game::item::ItemSlotPet* item = FindOutPetItem(slot);
    const wz::PetTemplate* pet_template =
        item != nullptr ? wz::PetInfo::Get().GetPet(item->base.item_id)
                        : nullptr;
    if (pet_template == nullptr) {
      pets_[slot].reset();
      continue;
    }
    const bool hunger_step =
        ++pet.hunger_updates >= constants::kPetHungerUpdates;
    if (hunger_step) {
      pet.hunger_updates = 0;
    }
    if (!hunger_step && pet_template->limited_life == 0 &&
        game::pet::GetPetLife(*item, now_millis) !=
            game::pet::PetLife::kExpired) {
      continue;
    }
    bool life_ended = false;
    bool went_hungry = false;
    const std::optional<int16_t> position =
        EditPetItem(pet.cash_item_sn, [&](game::item::ItemSlotPet& edited) {
          if (pet_template->limited_life > 0) {
            edited.remain_life =
                std::max(0, edited.remain_life -
                                static_cast<int32_t>(
                                    constants::kPetUpdateInterval.count()));
            life_ended = edited.remain_life == 0;
          } else if (game::pet::GetPetLife(edited, now_millis) ==
                     game::pet::PetLife::kExpired) {
            edited.date_dead = 0;
            life_ended = true;
          }
          if (!hunger_step || life_ended) {
            return;
          }
          const int32_t left = edited.repleteness - pet_template->hungry;
          went_hungry = left <= constants::kPetHungryLeaveRepleteness;
          edited.repleteness = static_cast<uint8_t>(
              went_hungry ? constants::kPetHungryReturnRepleteness : left);
        });
    if (!position ||
        (!hunger_step && !life_ended && pet_template->limited_life == 0)) {
      continue;
    }
    static_cast<void>(change.Push(PetResend(*position)));
    if (life_ended) {
      LeavePet(slot, PetLeaveReason::kLifeEnded);
    } else if (went_hungry) {
      const std::string name =
          FindPetItem(pet.cash_item_sn) != nullptr
              ? PetOf(FindPetItem(pet.cash_item_sn))->pet_name
              : std::string{};
      LeavePet(slot, PetLeaveReason::kNone);
      user_.socket().SendPacket(net::packets::user::UserChatMsg(
          net::packets::user::ChatLogType::kSystem,
          std::format("{} returned home due to hunger.", name)));
    }
  }
  if (!change.empty()) {
    user_.inventory().ApplyInventoryChange(change, false);
  }
}

bool UserPets::FeedPet(const uint8_t slot, const InventoryType tab,
                       const int16_t position, const int32_t food_item_id,
                       const bool excl_request_sent) {
  namespace constants = game::constants;
  const game::item::ItemSlotPet* item = FindOutPetItem(slot);
  const wz::PetFood* food = wz::PetInfo::Get().GetFood(food_item_id);
  auto change =
      game::inventory::PlanUse(user_.character_data(), tab, position,
                               food_item_id, 1, util::NowUnixMillis());
  if (item == nullptr || food == nullptr || !change) {
    return false;
  }
  bool leveled = false;
  const std::optional<int16_t> at =
      EditPetItem(item->base.cash_item_sn, [&](game::item::ItemSlotPet& pet) {
        const bool full = pet.repleteness >= constants::kPetMaxRepleteness;
        pet.repleteness = static_cast<uint8_t>(
            std::min(pet.repleteness + food->inc_repleteness,
                     constants::kPetMaxRepleteness));
        leveled = !full && GivePetTameness(pet, food->inc_tameness);
      });
  if (!at || !change->Push(PetResend(*at))) {
    return false;
  }
  user_.inventory().ApplyInventoryChange(*change, excl_request_sent);
  if (leveled) {
    SendPetEffect(slot, PetEffect::kLevelUp);
  }
  return true;
}

void UserPets::OnPetFoodItemUseRequest(const std::optional<uint32_t> pet_index,
                                       const int16_t position,
                                       const int32_t item_id) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Pet] {} food {} at {} refused: {}", user_.character_id(),
                   item_id, position, why);
    user_.inventory().ApplyInventoryChange({}, true);
  };
  if (!game::pet::IsPetFoodItem(item_id)) {
    refuse("not pet food");
    return;
  }
  std::optional<uint8_t> slot;
  if (pet_index) {
    const game::item::ItemSlotPet* item = FindOutPetItem(*pet_index);
    if (item != nullptr && game::pet::HasSkill(*item, PetSkill::kSmartPet)) {
      slot = static_cast<uint8_t>(*pet_index);
    }
  } else {
    slot = game::pet::FindProperPetToEatFood(user_.character_data(), pets_,
                                             std::nullopt);
  }
  if (!slot) {
    refuse("no pet takes it");
    return;
  }
  if (!FeedPet(*slot, InventoryType::kConsume, position, item_id, true)) {
    refuse("no such item at the position");
    return;
  }
  user_.field()->user_pool().Broadcast(net::packets::pet::PetFoodResult(
      user_.character_id(), *slot, true, item_id));
}

void UserPets::OnCashPetFoodUse(const int16_t position, const int32_t item_id) {
  const std::optional<uint8_t> slot =
      game::pet::FindProperPetToEatFood(user_.character_data(), pets_, item_id);
  if (!slot ||
      !FeedPet(*slot, InventoryType::kCash, position, item_id, false)) {
    user_.socket().SendPacket(net::packets::pet::CashPetFoodFailed());
    user_.inventory().ApplyInventoryChange({}, false);
    return;
  }
  user_.socket().SendPacket(net::packets::pet::CashPetFoodSuccess(*slot));
}

void UserPets::OnPetAction(const uint32_t pet_index, const uint8_t type,
                           const uint8_t action, const std::string_view chat,
                           const std::chrono::steady_clock::time_point now) {
  game::pet::Pet* pet = FindPet(pet_index);
  if (pet == nullptr || user_.field() == nullptr ||
      chat.size() > game::constants::kPetChatMaxLength ||
      now - pet->last_action_at < game::constants::kPetActionInterval) {
    return;
  }
  const game::item::ItemSlotPet* item = PetOf(FindPetItem(pet->cash_item_sn));
  const wz::PetTemplate* pet_template =
      item != nullptr ? wz::PetInfo::Get().GetPet(item->base.item_id) : nullptr;
  if (pet_template == nullptr || action >= pet_template->action_count) {
    util::LogDebug("[Pet] {} CP 486 action {} refused", user_.character_id(),
                   action);
    return;
  }
  pet->last_action_at = now;
  user_.field()->user_pool().Broadcast(
      net::packets::pet::PetAction(user_.character_id(), pet->slot, type,
                                   action, chat),
      &user_);
}

void UserPets::OnPetInteractionRequest(
    const uint32_t pet_index, const uint8_t index, const uint8_t mode,
    const std::chrono::steady_clock::time_point now) {
  namespace constants = game::constants;
  game::pet::Pet* pet = FindPet(pet_index);
  const game::item::ItemSlotPet* item = FindOutPetItem(pet_index);
  if (pet == nullptr || item == nullptr || user_.field() == nullptr) {
    return;
  }
  const uint8_t slot = pet->slot;
  const wz::PetInfo& info = wz::PetInfo::Get();
  const wz::PetTemplate* pet_template = info.GetPet(item->base.item_id);
  const std::span<const wz::PetInteraction> entries =
      pet_template != nullptr ? info.interactions(*pet_template)
                              : std::span<const wz::PetInteraction>{};
  const auto answer = [&](const uint8_t sent, const bool success) {
    user_.field()->user_pool().Broadcast(
        net::packets::pet::PetInteractionResult(user_.character_id(), slot,
                                                sent, success));
  };
  // OnActionCommand 0xBC7BD0 reads the list unchecked, even with no entries
  if (entries.empty()) {
    return;
  }
  if (index >= entries.size()) {
    answer(0, false);
    return;
  }
  const wz::PetInteraction& entry = entries[index];
  if (mode != 0 || std::cmp_less(item->level, entry.l0) ||
      std::cmp_greater(item->level, entry.l1) ||
      now < pet->next_interaction_at) {
    answer(index, false);
    return;
  }
  pet->next_interaction_at = now + constants::kPetInteractionInterval;
  const bool success = QuestRandom() % 100 < static_cast<uint32_t>(entry.prob);
  if (!success || entry.inc == 0) {
    answer(index, success);
    return;
  }
  bool leveled = false;
  const std::optional<int16_t> position =
      EditPetItem(pet->cash_item_sn, [&](game::item::ItemSlotPet& edited) {
        leveled = GivePetTameness(edited, entry.inc);
      });
  if (position) {
    game::inventory::InventoryChange change;
    static_cast<void>(change.Push(PetResend(*position)));
    user_.inventory().ApplyInventoryChange(change, false);
  }
  answer(index, true);
  if (leveled) {
    SendPetEffect(slot, PetEffect::kLevelUp);
  }
}

void UserPets::OnPetStatChangeItemUseRequest(
    const int16_t position, const int32_t item_id,
    const std::chrono::steady_clock::time_point now) {
  const bool has_skill = std::ranges::any_of(pets_, [this](const auto& pet) {
    const game::item::ItemSlotPet* item =
        pet ? PetOf(FindPetItem(pet->cash_item_sn)) : nullptr;
    return item != nullptr &&
           (game::pet::HasSkill(*item, PetSkill::kConsumeHp) ||
            game::pet::HasSkill(*item, PetSkill::kConsumeMp) ||
            game::pet::HasSkill(*item, PetSkill::kConsumeCure));
  });
  if (!has_skill || position <= 0) {
    util::LogDebug("[Pet] {} CP 489 item {} at {} refused",
                   user_.character_id(), item_id, position);
    user_.inventory().ApplyInventoryChange({}, true);
    return;
  }
  int16_t potion_position = position;
  if (item_id == game::donor::kCloneSoda &&
      game::donor::IsCloneSodaAt(user_, position)) {
    const auto& use = user_.character_data().inventory(
        game::inventory::InventoryType::kConsume);
    const int64_t unix_now = util::NowUnixMillis();
    const auto* potion = use.FindIf([&](const auto& slot) {
      const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&slot.item);
      return bundle != nullptr && bundle->base.item_id == item_id &&
             bundle->number > 0 && !bundle->base.IsExpired(unix_now) &&
             use.held(slot.position) == 0 && !game::donor::IsCloneSoda(slot);
    });
    if (potion == nullptr) {
      user_.inventory().ApplyInventoryChange({}, true);
      return;
    }
    potion_position = potion->position;
  }
  user_.item_use().OnStatChangeItemUseRequest(potion_position, item_id, now);
}

void UserPets::OnCashPetPickUpOnOffRequest(const bool on) {
  const bool has_pet = std::ranges::any_of(
      pets_, [](const auto& pet) { return pet.has_value(); });
  if (!has_pet) {
    user_.socket().SendPacket(
        net::packets::pet::CashPetPickUpOnOffResult(on, false));
    return;
  }
  game::inventory::InventoryChange change;
  const game::inventory::Inventory& cash =
      user_.character_data().inventory(InventoryType::kCash);
  for (int16_t position = 1; std::cmp_less_equal(position, cash.slot_count());
       ++position) {
    const game::item::ItemSlotPet* item = PetOf(cash.Find(position));
    if (item == nullptr ||
        ((item->attribute & game::pet::kPetAttributePickUpOff) == 0) == on) {
      continue;
    }
    static_cast<void>(EditPetItem(
        item->base.cash_item_sn, [on](game::item::ItemSlotPet& pet) {
          pet.attribute = static_cast<int16_t>(
              on ? pet.attribute & ~game::pet::kPetAttributePickUpOff
                 : pet.attribute | game::pet::kPetAttributePickUpOff);
        }));
    static_cast<void>(change.Push(PetResend(position)));
  }
  if (!change.empty()) {
    user_.inventory().ApplyInventoryChange(change, false);
  }
  user_.socket().SendPacket(
      net::packets::pet::CashPetPickUpOnOffResult(on, true));
}

void UserPets::OnCashPetSkillSettingRequest(const uint32_t skill,
                                            const bool on) {
  namespace constants = game::constants;
  if (skill == constants::kPetSkillSettingAutoEat) {
    user_.quests().SetQuestEx(constants::kPetSkillSettingQuestId, "autoEat",
                              on ? "1" : "0");
  }
  user_.socket().SendPacket(net::packets::pet::CashPetSkillSettingResult());
}

void UserPets::OnRegisterPetAutoBuffRequest(const uint32_t slot,
                                            const int32_t skill_id,
                                            const bool stolen) {
  const game::item::ItemSlotPet* item = FindOutPetItem(slot);
  if (item == nullptr || !game::pet::HasSkill(*item, PetSkill::kAutoBuff) ||
      (skill_id != 0 &&
       (!game::pet::IsPetAutoBuffSkill(skill_id) ||
        (!stolen && user_.skills().GetLearnedSkill(skill_id).level <= 0)))) {
    util::LogDebug("[Pet] {} CP 242 slot {} skill {} refused",
                   user_.character_id(), slot, skill_id);
    return;
  }
  const std::optional<int16_t> position = EditPetItem(
      item->base.cash_item_sn, [skill_id](game::item::ItemSlotPet& pet) {
        pet.auto_buff_skill = skill_id;
      });
  if (position) {
    game::inventory::InventoryChange change;
    static_cast<void>(change.Push(PetResend(*position)));
    user_.inventory().ApplyInventoryChange(change, false);
  }
}

bool UserPets::HasAutoBuffSkill(const int32_t skill_id) const {
  if (skill_id == 0) {
    return false;
  }
  return std::ranges::any_of(
      pets_, [this, skill_id](const std::optional<game::pet::Pet>& pet) {
        const game::item::ItemSlotPet* item =
            pet ? PetOf(FindPetItem(pet->cash_item_sn)) : nullptr;
        return item != nullptr && item->auto_buff_skill == skill_id &&
               game::pet::HasSkill(*item, PetSkill::kAutoBuff);
      });
}

void UserPets::ShowPetBuffEffect(
    const std::chrono::steady_clock::time_point now) {
  user_.socket().SendPacket(net::packets::user::UserEffectLocal(
      net::packets::user::UserEffectType::kPetBuff));
  if (user_.field() != nullptr && user_.combat().TakeRemoteRelay(now, false)) {
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemote(
            user_.character_id(), net::packets::user::UserEffectType::kPetBuff),
        &user_);
  }
}

void UserPets::OnUpdatePetExceptionListRequest(
    const uint32_t pet_index, const std::span<const int32_t> items) {
  const game::item::ItemSlotPet* item = FindOutPetItem(pet_index);
  if (item == nullptr || items.size() > game::constants::kPetExceptionListMax ||
      !std::ranges::all_of(items, [](const int32_t item_id) {
        return item_id == game::constants::kPetExceptionMesos ||
               wz::ItemInfo::Get().GetItem(item_id) != nullptr;
      })) {
    util::LogDebug("[Pet] {} CP 490 pet {} refused", user_.character_id(),
                   pet_index);
    return;
  }
  static_cast<void>(EditPetItem(
      item->base.cash_item_sn, [items](game::item::ItemSlotPet& pet) {
        std::ranges::copy(items, pet.exception_items.begin());
        pet.exception_count = static_cast<uint8_t>(items.size());
      }));
}

void UserPets::OnPetOpenShop(
    const uint32_t pet_index,
    const std::shared_ptr<const game::shop::ShopInfo>& shops) {
  const game::item::ItemSlotPet* item = FindOutPetItem(pet_index);
  const game::shop::NpcShop* shop = shops->GetShop(game::constants::kPetShopId);
  if (item == nullptr || !game::pet::HasSkill(*item, PetSkill::kShop) ||
      shop == nullptr || user_.IsDoing(UserActivity::kConversation)) {
    util::LogDebug("[Pet] {} CP 492 pet {} refused", user_.character_id(),
                   pet_index);
    return;
  }
  static_cast<void>(user_.shop().OpenShop(shops, *shop, shop->default_npc(),
                                          std::nullopt, item->base.item_id));
}

void UserPets::OnCashPetRename(const int16_t position, const int32_t item_id,
                               const int64_t cash_item_sn,
                               const std::string_view name) {
  const game::item::ItemSlotPet* item = PetOf(FindPetItem(cash_item_sn));
  auto change =
      game::inventory::PlanUse(user_.character_data(), InventoryType::kCash,
                               position, item_id, 1, util::NowUnixMillis());
  if (item == nullptr || !change || name.size() < game::pet::kPetNameMinBytes ||
      !util::IsPrintableAscii(name, game::pet::kPetNameMaxBytes) ||
      game::character::IsForbiddenName(name) || name == item->pet_name) {
    util::LogDebug("[Pet] {} rename to {} refused", user_.character_id(), name);
    user_.inventory().ApplyInventoryChange({}, false);
    return;
  }
  const uint8_t active = item->active_state;
  const std::optional<int16_t> at =
      EditPetItem(cash_item_sn, [name](game::item::ItemSlotPet& pet) {
        pet.pet_name = std::string(name);
      });
  if (!at || !change->Push(PetResend(*at))) {
    user_.inventory().ApplyInventoryChange({}, false);
    return;
  }
  user_.inventory().ApplyInventoryChange(*change, false);
  if (active != 0 && user_.field() != nullptr &&
      FindPet(static_cast<uint32_t>(active) - 1) != nullptr) {
    user_.field()->user_pool().Broadcast(net::packets::pet::PetNameChanged(
        user_.character_id(), static_cast<uint8_t>(active - 1), name));
  }
}

void UserPets::OnCashPetSkillChange(const int16_t position,
                                    const int32_t item_id,
                                    const int64_t cash_item_sn) {
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  const game::item::ItemSlotPet* item = PetOf(FindPetItem(cash_item_sn));
  const wz::PetTemplate* pet_template =
      item != nullptr ? wz::PetInfo::Get().GetPet(item->base.item_id) : nullptr;
  auto change =
      game::inventory::PlanUse(user_.character_data(), InventoryType::kCash,
                               position, item_id, 1, util::NowUnixMillis());
  if (source == nullptr || pet_template == nullptr || !change) {
    user_.inventory().ApplyInventoryChange({}, false);
    return;
  }
  const game::pet::PetSkillChange skill = game::pet::GetPetSkillChange(*source);
  if (!game::pet::CanChangePetSkill(*item, *pet_template, skill,
                                    util::NowUnixMillis())) {
    util::LogDebug("[Pet] {} skill item {} refused", user_.character_id(),
                   item_id);
    user_.inventory().ApplyInventoryChange({}, false);
    return;
  }
  const std::optional<int16_t> at =
      EditPetItem(cash_item_sn, [skill](game::item::ItemSlotPet& pet) {
        pet.pet_skill =
            static_cast<uint16_t>(skill.add ? pet.pet_skill | skill.mask
                                            : pet.pet_skill & ~skill.mask);
      });
  if (!at || !change->Push(PetResend(*at))) {
    user_.inventory().ApplyInventoryChange({}, false);
    return;
  }
  user_.inventory().ApplyInventoryChange(*change, false);
  user_.socket().SendPacket(net::packets::pet::UserPetSkillChanged(
      cash_item_sn, skill.add, skill.mask));
}

void UserPets::OnCashPetDye(const int16_t position, const int32_t item_id,
                            const int64_t cash_item_sn, const int32_t hue) {
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  const game::item::ItemSlotPet* item = PetOf(FindPetItem(cash_item_sn));
  auto change =
      game::inventory::PlanUse(user_.character_data(), InventoryType::kCash,
                               position, item_id, 1, util::NowUnixMillis());
  const bool fits = source != nullptr && item != nullptr &&
                    source->property()["reqPet"].ListsInt(item->base.item_id);
  if (!fits || !change) {
    user_.socket().SendPacket(
        net::packets::pet::CashPetDyeingResult(false, cash_item_sn));
    user_.inventory().ApplyInventoryChange({}, false);
    return;
  }
  const uint8_t active = item->active_state;
  const std::optional<int16_t> at = EditPetItem(
      cash_item_sn, [hue](game::item::ItemSlotPet& pet) { pet.pet_hue = hue; });
  if (!at || !change->Push(PetResend(*at))) {
    user_.inventory().ApplyInventoryChange({}, false);
    return;
  }
  user_.inventory().ApplyInventoryChange(*change, false);
  user_.socket().SendPacket(
      net::packets::pet::CashPetDyeingResult(true, cash_item_sn));
  if (active != 0 && user_.field() != nullptr &&
      FindPet(static_cast<uint32_t>(active) - 1) != nullptr) {
    user_.field()->user_pool().Broadcast(net::packets::pet::PetHueChanged(
        user_.character_id(), static_cast<uint8_t>(active - 1), hue));
  }
}

void UserPets::OnDestroyPetItemRequest(const int64_t cash_item_sn) {
  const game::inventory::InventoryItem* slot = FindPetItem(cash_item_sn);
  const game::item::ItemSlotPet* item = PetOf(slot);
  const wz::PetTemplate* pet_template =
      item != nullptr ? wz::PetInfo::Get().GetPet(item->base.item_id) : nullptr;
  if (pet_template == nullptr ||
      !game::pet::IsDead(*item, util::NowUnixMillis()) ||
      !pet_template->no_revive) {
    util::LogDebug("[Pet] {} CP 177 sn {} refused", user_.character_id(),
                   cash_item_sn);
    user_.inventory().ApplyInventoryChange({}, true);
    return;
  }
  const auto change = game::inventory::PlanRemoveAt(
      user_.character_data(), InventoryType::kCash, slot->position,
      item->base.item_id, 1, util::NowUnixMillis());
  user_.inventory().ApplyInventoryChange(
      change ? *change : game::inventory::InventoryChange{}, true);
}

std::optional<int16_t> UserPets::FindPetLifeItem() const {
  namespace constants = game::constants;
  std::optional<int16_t> found;
  bool premium = false;
  user_.character_data()
      .inventory(InventoryType::kCash)
      .ForEachItem([&](const game::inventory::InventoryItem& slot) {
        const int32_t item_id = game::item::Base(slot.item).item_id;
        if (slot.position <= 0 || premium) {
          return;
        }
        if (item_id == constants::kPremiumWaterOfLifeItemId) {
          found = slot.position;
          premium = true;
        } else if (!found && game::item::ItemSubType(item_id) ==
                                 constants::kWaterOfLifeCategory) {
          found = slot.position;
        }
      });
  return found;
}

bool UserPets::RevivePet(const int64_t cash_item_sn,
                         const int32_t life_item_id) {
  const game::item::ItemSlotPet* item = PetOf(FindPetItem(cash_item_sn));
  const wz::PetTemplate* pet_template =
      item != nullptr ? wz::PetInfo::Get().GetPet(item->base.item_id) : nullptr;
  const wz::ItemTemplate* life = wz::ItemInfo::Get().GetItem(life_item_id);
  const int64_t now_millis = util::NowUnixMillis();
  if (pet_template == nullptr || life == nullptr || pet_template->no_revive ||
      !game::pet::IsDead(*item, now_millis)) {
    return false;
  }
  const std::optional<int16_t> position =
      EditPetItem(cash_item_sn, [&](game::item::ItemSlotPet& pet) {
        pet.date_dead =
            now_millis + (life->life() * game::constants::kPetLifeUnitMillis);
        pet.remain_life = pet_template->limited_life;
      });
  if (!position) {
    return false;
  }
  game::inventory::InventoryChange change;
  static_cast<void>(change.Push(PetResend(*position)));
  user_.inventory().ApplyInventoryChange(change, false);
  return true;
}

bool UserPets::EvolvePet(const int64_t cash_item_sn) {
  const game::inventory::InventoryItem* slot = FindPetItem(cash_item_sn);
  const game::item::ItemSlotPet* item = PetOf(slot);
  const wz::PetInfo& info = wz::PetInfo::Get();
  const wz::PetTemplate* pet_template =
      item != nullptr ? info.GetPet(item->base.item_id) : nullptr;
  if (pet_template == nullptr || pet_template->evolution_count == 0 ||
      std::cmp_less(item->level, pet_template->evol_req_pet_level) ||
      game::pet::IsDead(*item, util::NowUnixMillis())) {
    return false;
  }
  const std::span<const wz::PetEvolution> evolutions =
      info.evolutions(*pet_template);
  int32_t total = 0;
  for (const wz::PetEvolution& evolution : evolutions) {
    total += evolution.prob;
  }
  auto roll = static_cast<int32_t>(QuestRandom() %
                                   static_cast<uint32_t>(std::max(total, 1)));
  int32_t evolved = evolutions.back().pet_item_id;
  for (const wz::PetEvolution& evolution : evolutions) {
    if (roll < evolution.prob) {
      evolved = evolution.pet_item_id;
      break;
    }
    roll -= evolution.prob;
  }
  if (info.GetPet(evolved) == nullptr) {
    return false;
  }
  const uint8_t active = item->active_state;
  const std::optional<int16_t> position = EditPetItem(
      cash_item_sn,
      [evolved](game::item::ItemSlotPet& pet) { pet.base.item_id = evolved; });
  if (!position) {
    return false;
  }
  game::inventory::InventoryChange change;
  static_cast<void>(
      change.Push({.type = game::inventory::InventoryOperationType::kRemove,
                   .tab = InventoryType::kCash,
                   .position = *position,
                   .client_only = true}));
  static_cast<void>(change.Push(PetResend(*position)));
  user_.inventory().ApplyInventoryChange(change, false);
  if (active == 0 || user_.field() == nullptr) {
    return true;
  }
  const auto index = static_cast<uint8_t>(active - 1);
  const std::optional<game::pet::Pet>& pet = pets_[index];
  if (const game::item::ItemSlotPet* out = FindOutPetItem(index);
      out != nullptr && pet) {
    user_.field()->user_pool().Broadcast(
        net::packets::pet::PetReinitialize(user_.character_id(), *pet, *out));
    SendPetEffect(index, PetEffect::kEvolution);
  }
  return true;
}

bool UserPets::GainPetTameness(const uint32_t slot, const int32_t amount) {
  const game::pet::Pet* pet = FindPet(slot);
  if (pet == nullptr) {
    return false;
  }
  bool leveled = false;
  const std::optional<int16_t> position =
      EditPetItem(pet->cash_item_sn, [&](game::item::ItemSlotPet& edited) {
        leveled = GivePetTameness(edited, amount);
      });
  if (!position) {
    return false;
  }
  game::inventory::InventoryChange change;
  static_cast<void>(change.Push(PetResend(*position)));
  user_.inventory().ApplyInventoryChange(change, false);
  if (leveled) {
    SendPetEffect(static_cast<uint8_t>(slot), PetEffect::kLevelUp);
  }
  return true;
}

bool UserPets::SetPetStat(const uint32_t slot, const PetStatEdit& edit) {
  const game::pet::Pet* pet = FindPet(slot);
  if (pet == nullptr) {
    return false;
  }
  const std::optional<int16_t> position =
      EditPetItem(pet->cash_item_sn, [&](game::item::ItemSlotPet& item) {
        if (edit.level) {
          item.level = *edit.level;
        }
        if (edit.tameness) {
          item.tameness = *edit.tameness;
        }
        if (edit.repleteness) {
          item.repleteness = *edit.repleteness;
        }
        if (edit.date_dead) {
          item.date_dead = *edit.date_dead;
        }
        if (edit.skill) {
          item.pet_skill ^= *edit.skill;
        }
        if (edit.giant_rate) {
          item.giant_rate = *edit.giant_rate;
        }
      });
  if (!position) {
    return false;
  }
  game::inventory::InventoryChange change;
  static_cast<void>(change.Push(PetResend(*position)));
  user_.inventory().ApplyInventoryChange(change, false);
  if (edit.giant_rate && user_.field() != nullptr) {
    if (const game::item::ItemSlotPet* item = FindOutPetItem(slot)) {
      user_.field()->user_pool().Broadcast(net::packets::pet::PetModified(
          user_.character_id(), static_cast<uint8_t>(slot), *item));
    }
  }
  return true;
}

namespace {}  // namespace

UserPets::UserPets(User& user) : user_(user) {}

}  // namespace lonems::user
