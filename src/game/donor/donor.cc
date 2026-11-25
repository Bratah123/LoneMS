#include "game/donor/donor.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/timed_record.h"
#include "game/field/field.h"
#include "game/field/pool/summoned_pool.h"
#include "game/inventory/bag.h"
#include "game/inventory/inventory_change.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/skill/skill_id.h"
#include "game/stat/temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::donor {
namespace {

using Cts = stat::CharacterTemporaryStat;
using skill::SkillId;

constexpr auto kPassiveKeys = std::to_array<std::string_view>({
    "passive_defense", "passive_summon", "passive_mp",         "passive_mp_hit",
    "passive_hp_hit",  "passive_stat",   "passive_meso",       "passive_death",
    "passive_move",    "passive_drop",   "passive_recovery",   "passive_damage",
    "passive_att",     "passive_crit",   "passive_def_ignore", "passive_buff",
    "passive_exp",     "passive_resist", "passive_cool",
});
static_assert(kPassiveKeys.size() == std::to_underlying(Perk::kCount));
constexpr auto kPassiveReason =
    SkillIdValue(SkillId::kMonsterBookSetAdminBalloonPower);
constexpr auto kLegacyCloneReason =
    SkillIdValue(SkillId::kMonsterBookSetPipsqueakPhantomPower);

const stat::TemporaryStatEntry* Entry(const user::User& user, const Cts stat,
                                      const int32_t reason) {
  const auto entries = user.buffs().temporary_stats().entries();
  const auto found = std::ranges::find_if(entries, [=](const auto& entry) {
    return entry.stat == stat && entry.reason == reason;
  });
  return found == entries.end() ? nullptr : &*found;
}

bool CanShowClone(const user::User& user, const int64_t now) {
  const auto& state = user.donor();
  if (state.clone_until <= now || user.dead()) {
    return false;
  }
  const auto& bag =
      user.character_data().inventory(inventory::InventoryType::kConsume);
  const auto pos = state.clone_item.active_position;
  const auto* slot = bag.Find(pos);
  const auto& stats = user.buffs().temporary_stats();
  return slot != nullptr && slot->sn == state.clone_item.active_serial &&
         bag.held(pos) == 0 && IsCloneSoda(*slot) &&
         !item::Base(slot->item).IsExpired(now) &&
         !stats.IsSet(Cts::kShadowPartner) &&
         !stats.IsSet(Cts::kShadowServant) &&
         !stats.IsSet(Cts::kShadowIllusion);
}

void SyncEffects(user::User& user, const int64_t now) {
  const Benefits& benefits = user.donor();
  std::array<stat::TemporaryStatEntry, 20> rows{};
  size_t count = 0;
  const auto add = [&](const Perk perk, const Cts stat, const int32_t value) {
    if (!benefits.Has(perk)) {
      return;
    }
    const auto* existing = Entry(user, stat, kPassiveReason);
    if (existing == nullptr || existing->value != value) {
      rows[count++] = {.stat = stat,
                       .value = value,
                       .reason = kPassiveReason,
                       .expire = stat::TemporaryStatClock::time_point::max()};
    }
  };
  add(Perk::kDefense, Cts::kIndieMHP, 2350);
  add(Perk::kDefense, Cts::kIndieMMP, 600);
  add(Perk::kDefense, Cts::kIndiePDD, 230);
  add(Perk::kDefense, Cts::kIndieMDD, 105);
  add(Perk::kDefense, Cts::kIndieMHPR, 2);
  add(Perk::kAllStat, Cts::kIndieAllStat, 99);
  add(Perk::kMovement, Cts::kIndieJump, 3);
  add(Perk::kMovement, Cts::kIndieSpeed, 26);
  add(Perk::kDamage, Cts::kIndieDamR, 9);
  add(Perk::kDamage, Cts::kIndieBDR, 5);
  const int32_t attack = 20 + user.character_data().character_stat().level / 20;
  add(Perk::kAttack, Cts::kIndiePAD, attack);
  add(Perk::kAttack, Cts::kIndieMAD, attack);
  add(Perk::kCritical, Cts::kIndieCr, 12);
  add(Perk::kCritical, Cts::kIndieCrMin, 3);
  add(Perk::kIgnoreDefense, Cts::kIndieIgnoreMobpdpR, 16);
  add(Perk::kExp, Cts::kIndieEXP, 14);
  add(Perk::kResistance, Cts::kIndieAsrR, 9);
  if (count > 0) {
    user.buffs().SetTemporaryStat(std::span(rows).first(count));
  }
  const bool eligible = CanShowClone(user, now);
  if (user.field() != nullptr && (eligible || benefits.clone_id != 0)) {
    user.field()->summoned_pool().SetDonorClone(user, eligible);
  }
}

constexpr auto kPetVacInventory = inventory::InventoryType::kConsume;

bool IsPieceSlot(const inventory::Inventory& bag, const int16_t pos) {
  return pos > 0 && std::cmp_less_equal(pos, bag.slot_count());
}

const inventory::InventoryItem* FindPetVacBox(const user::User& user,
                                              const bool available = false) {
  const auto& bag = user.character_data().inventory(kPetVacInventory);
  const inventory::InventoryItem* best = nullptr;
  bag.ForEachItem([&](const inventory::InventoryItem& slot) {
    const auto& base = item::Base(slot.item);
    if (!IsPieceSlot(bag, slot.position) || base.item_id != kTesterSupportBox ||
        (available && bag.held(slot.position) != 0)) {
      return;
    }
    if (best == nullptr ||
        (item::Base(best->item).date_expire != 0 &&
         (base.date_expire == 0 ||
          base.date_expire > item::Base(best->item).date_expire))) {
      best = &slot;
    }
  });
  return best;
}

bool GrantPetVac(user::User& user, const int64_t expiry,
                 const user::ExchangePoints points) {
  const inventory::ItemDelta ticket{
      .item_id = kTesterSupportBox, .count = 1, .date_expire = expiry};
  return !user.inventory().ExchangeItems(std::span(&ticket, 1), 0, false,
                                         points);
}

bool RenewPetVac(user::User& user, const inventory::InventoryItem& piece,
                 const int64_t expiry, const user::ExchangePoints points) {
  auto& bag = user.mutable_character_data().mutable_inventory(kPetVacInventory);
  if (bag.held(piece.position) != 0) {
    return false;
  }
  auto updated = piece;
  auto* stack = std::get_if<item::ItemSlotBundle>(&updated.item);
  if (stack == nullptr || stack->number != 1) {
    return false;
  }
  auto& state = user.donor();
  const bool selected = state.pet_vac_serial == piece.sn;
  const bool active = selected && PetVacIsActive(user, util::NowUnixMillis());
  stack->base.date_expire = expiry;
  inventory::InventoryChange change;
  if (!change.Push({.type = inventory::InventoryOperationType::kAdd,
                    .tab = kPetVacInventory,
                    .position = piece.position,
                    .value = stack->number,
                    .item_id = kTesterSupportBox,
                    .date_expire = expiry,
                    .client_only = true}) ||
      user.inventory().ExchangeItems({}, 0, false, points)) {
    return false;
  }
  bag.Put(std::move(updated));
  if (selected && !active) {
    state.pet_vac_serial = 0;
    state.pet_vac_position = 0;
  }
  user.inventory().ApplyInventoryChange(change, false);
  return true;
}

int64_t LegacyPetVacLease(const user::User& user) {
  return character::GetTimedRecord(user.character_data().records(), "pet_vac",
                                   character::TimedRecordPeriod::kLifetime,
                                   std::chrono::system_clock::now());
}

bool ConvertTetrisPiece(user::User& user, const int16_t position,
                        const int64_t now) {
  using enum inventory::InventoryOperationType;
  constexpr auto kEtc = inventory::InventoryType::kEtc;
  const auto& etc = user.character_data().inventory(kEtc);
  const auto* piece = etc.Find(position);
  if (piece == nullptr || etc.held(position) != 0) {
    return false;
  }
  const auto* bundle = std::get_if<item::ItemSlotBundle>(&piece->item);
  if (bundle == nullptr || bundle->base.item_id != kTetrisPiece) {
    return false;
  }
  const bool in_bag = inventory::IsBagPosition(position);
  inventory::InventoryChange change;
  if (bundle->base.IsExpired(now) || bundle->number == 0) {
    if (!change.Push({.type = in_bag ? kBagRemove : kRemove,
                      .tab = kEtc,
                      .position = position})) {
      return false;
    }
    user.inventory().ApplyInventoryChange(change, false);
    return true;
  }
  const auto& use = user.character_data().inventory(kPetVacInventory);
  const int count =
      std::min<int>({bundle->number, inventory::GetEmptySlotCount(use),
                     static_cast<int>(inventory::kMaxInventoryOperations - 1)});
  if (count == 0) {
    return false;
  }
  const int remaining = bundle->number - count;
  const size_t serials = static_cast<size_t>(count - (remaining == 0 ? 1 : 0));
  const auto remove = in_bag ? kBagRemove : kRemove;
  const auto update = in_bag ? kUpdateBagQuantity : kUpdateQuantity;
  if (user.inventory().available_item_sns() < serials ||
      !change.Push({.type = remaining == 0 ? remove : update,
                    .tab = kEtc,
                    .position = position,
                    .value = remaining})) {
    return false;
  }
  std::vector<inventory::InventoryItem> restored;
  restored.reserve(static_cast<size_t>(count));
  for (int16_t pos = 1; std::cmp_less_equal(pos, use.slot_count()) &&
                        std::cmp_less(restored.size(), count);
       ++pos) {
    if (use.Find(pos) != nullptr) {
      continue;
    }
    const auto sn = remaining == 0 && restored.empty()
                        ? std::optional(piece->sn)
                        : user.inventory().TakeSerialNumber();
    if (!sn || !change.Push({.type = kAdd,
                             .tab = kPetVacInventory,
                             .position = pos,
                             .value = 1,
                             .item_id = kTesterSupportBox,
                             .date_expire = bundle->base.date_expire})) {
      return false;
    }
    auto box = *bundle;
    box.base.item_id = kTesterSupportBox;
    box.number = 1;
    box.sn = *sn;
    restored.push_back({.position = pos, .sn = *sn, .item = std::move(box)});
  }
  user.inventory().ApplyInventoryChange(change, false, nullptr, restored);
  return remaining == 0;
}

bool MigratePetVac(user::User& user, const int64_t now) {
  const auto& etc =
      user.character_data().inventory(inventory::InventoryType::kEtc);
  std::vector<int16_t> positions;
  etc.ForEachItem([&](const auto& slot) {
    if (slot.position > 0 && item::Base(slot.item).item_id == kTetrisPiece) {
      positions.push_back(slot.position);
    }
  });
  bool complete = true;
  for (const int16_t position : positions) {
    complete &= ConvertTetrisPiece(user, position, now);
  }
  const int64_t expiry = LegacyPetVacLease(user);
  if (expiry > now) {
    const auto* piece = FindPetVacBox(user, true);
    const int64_t item_expiry =
        expiry == std::numeric_limits<int64_t>::max() ? 0 : expiry;
    if (piece == nullptr) {
      if (!complete || FindPetVacBox(user) != nullptr ||
          !GrantPetVac(user, item_expiry, {})) {
        return false;
      }
    } else {
      const int64_t current = item::Base(piece->item).date_expire;
      if (current != 0 && current < expiry &&
          !RenewPetVac(user, *piece, item_expiry, {})) {
        return false;
      }
    }
  }
  if (expiry != 0) {
    user.quests().ClearTimedRecords("pet_vac");
  }
  if (complete && (!positions.empty() || expiry > now) &&
      FindPetVacBox(user, true) != nullptr) {
    user.socket().SendPacket(net::packets::user::UserChatMsg(
        net::packets::user::ChatLogType::kSystem,
        "Your Pet Vac is now a Tester Support Box. Double-click it in your Use "
        "inventory to toggle Pet Vac."));
  }
  return complete;
}

void ExpirePetVac(user::User& user, const int64_t now) {
  const auto& bag = user.character_data().inventory(kPetVacInventory);
  inventory::InventoryChange remove;
  bool held = false;
  bag.ForEachItem([&](const inventory::InventoryItem& slot) {
    const auto& base = item::Base(slot.item);
    if (slot.position > 0 && base.item_id == kTesterSupportBox &&
        base.IsExpired(now)) {
      if (bag.held(slot.position) != 0) {
        held = true;
      } else {
        static_cast<void>(remove.Push(
            {.type = inventory::IsBagPosition(slot.position)
                         ? inventory::InventoryOperationType::kBagRemove
                         : inventory::InventoryOperationType::kRemove,
             .tab = kPetVacInventory,
             .position = slot.position,
             .item_id = kTesterSupportBox}));
      }
    }
  });
  if (!remove.empty()) {
    user.inventory().ApplyInventoryChange(remove, false);
  } else {
    UpdatePetVacInventory(user, true);
  }
  if (held) {
    user.donor().next_piece_expiry = now + util::kMillisPerSecond;
  }
}

}  // namespace

int64_t PetVacExpiry(const user::User& user) {
  const auto* piece = FindPetVacBox(user);
  int64_t expiry = LegacyPetVacLease(user);
  const auto include = [&](const inventory::InventoryItem& slot) {
    const int64_t saved = item::Base(slot.item).date_expire;
    expiry = std::max(expiry,
                      saved == 0 ? std::numeric_limits<int64_t>::max() : saved);
  };
  if (piece != nullptr) {
    include(*piece);
  }
  const auto& etc =
      user.character_data().inventory(inventory::InventoryType::kEtc);
  etc.ForEachItem([&](const auto& slot) {
    if (slot.position > 0 && item::Base(slot.item).item_id == kTetrisPiece) {
      include(slot);
    }
  });
  return expiry;
}

bool BuyPetVac(user::User& user, const int32_t price, const int32_t minutes,
               const bool vote_points) {
  if (price <= 0 || minutes <= 0 || minutes > 525600) {
    return false;
  }
  const int64_t now = util::NowUnixMillis();
  user.donor().pet_vac_migration_pending = !MigratePetVac(user, now);
  const auto* piece = FindPetVacBox(user, true);
  const int64_t expiry = PetVacExpiry(user);
  if (expiry == std::numeric_limits<int64_t>::max() ||
      (piece == nullptr && (user.donor().pet_vac_migration_pending ||
                            FindPetVacBox(user) != nullptr))) {
    return false;
  }
  const int64_t start = std::max(now, expiry);
  const int64_t duration = minutes * util::kMillisPerMinute;
  if (start > std::numeric_limits<int64_t>::max() - duration) {
    return false;
  }
  const user::ExchangePoints points{.vote_point = vote_points ? -price : 0,
                                    .donation_point = vote_points ? 0 : -price};
  return piece == nullptr ? GrantPetVac(user, start + duration, points)
                          : RenewPetVac(user, *piece, start + duration, points);
}

bool PetVacIsActive(const user::User& user, const int64_t unix_now) {
  const auto& state = user.donor();
  if (state.pet_vac_serial == 0) {
    return false;
  }
  const auto& bag = user.character_data().inventory(kPetVacInventory);
  const auto* slot = bag.Find(state.pet_vac_position);
  return IsPieceSlot(bag, state.pet_vac_position) && slot != nullptr &&
         slot->sn == state.pet_vac_serial && bag.held(slot->position) == 0 &&
         item::Base(slot->item).item_id == kTesterSupportBox &&
         !item::Base(slot->item).IsExpired(unix_now);
}

void UpdatePetVacInventory(user::User& user, const bool piece_changed) {
  auto& state = user.donor();
  const auto& bag = user.character_data().inventory(kPetVacInventory);
  if (piece_changed) {
    state.next_piece_expiry = 0;
    bag.ForEachItem([&](const inventory::InventoryItem& slot) {
      const auto& base = item::Base(slot.item);
      if (slot.position > 0 && base.item_id == kTesterSupportBox &&
          base.date_expire > 0 &&
          (state.next_piece_expiry == 0 ||
           base.date_expire < state.next_piece_expiry)) {
        state.next_piece_expiry = base.date_expire;
      }
    });
  }
  if (state.pet_vac_serial == 0) {
    return;
  }
  const auto* current = bag.Find(state.pet_vac_position);
  if (IsPieceSlot(bag, state.pet_vac_position) && current != nullptr &&
      current->sn == state.pet_vac_serial &&
      item::Base(current->item).item_id == kTesterSupportBox) {
    return;
  }
  const auto* moved = bag.FindIf([&](const auto& slot) {
    return IsPieceSlot(bag, slot.position) && slot.sn == state.pet_vac_serial &&
           item::Base(slot.item).item_id == kTesterSupportBox;
  });
  if (moved != nullptr) {
    state.pet_vac_position = moved->position;
  } else {
    state.pet_vac_serial = 0;
    state.pet_vac_position = 0;
  }
}

void TogglePetVac(user::User& user, const int16_t position) {
  const auto& bag = user.character_data().inventory(kPetVacInventory);
  const int64_t now = util::NowUnixMillis();
  const auto usable = [&](const inventory::InventoryItem& slot) {
    const auto* box = std::get_if<item::ItemSlotBundle>(&slot.item);
    return IsPieceSlot(bag, slot.position) && slot.sn > 0 && box != nullptr &&
           box->number > 0 && box->base.item_id == kTesterSupportBox &&
           !box->base.IsExpired(now) && bag.held(slot.position) == 0;
  };
  const auto* piece = bag.Find(position);
  std::string_view message =
      "You need an available, unexpired Tester Support Box in your Use "
      "inventory.";
  if (user.dead()) {
    message = "Revive before using Pet Vac.";
  } else if (piece != nullptr && usable(*piece)) {
    auto& state = user.donor();
    if (PetVacIsActive(user, now)) {
      state.pet_vac_serial = 0;
      state.pet_vac_position = 0;
      message = "Pet Vac Toggle: Off";
    } else {
      state.pet_vac_serial = piece->sn;
      state.pet_vac_position = piece->position;
      message = "Pet Vac Toggle: On";
    }
  }
  user.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, message));
}

void Refresh(user::User& user) {
  constexpr auto kScope = account::Account::kAllWorlds;
  const auto& account = user.account();
  const int64_t unix_now = util::NowUnixMillis();
  const bool all = account.ServiceExpiry(kScope, "passive_package") > unix_now;
  auto& benefits = user.donor();
  benefits.passives = 0;
  for (size_t i = 0; i < kPassiveKeys.size(); ++i) {
    if (all || account.ServiceExpiry(kScope, kPassiveKeys[i]) > unix_now) {
      benefits.passives |= uint32_t{1} << i;
    }
  }
  const bool was_pending = benefits.pet_vac_migration_pending;
  benefits.pet_vac_migration_pending = !MigratePetVac(user, unix_now);
  if (benefits.pet_vac_migration_pending && !was_pending) {
    user.socket().SendPacket(net::packets::user::UserChatMsg(
        net::packets::user::ChatLogType::kSystem,
        "Your previous Pet Vac rental is saved. Free a Use slot and finish any "
        "trade to receive your Tester Support Box."));
  }
  UpdatePetVacInventory(user, true);
  RefreshCloneItem(user, unix_now);
  if (Entry(user, Cts::kIndieCr, kLegacyCloneReason) != nullptr) {
    user.buffs().ResetTemporaryStat(kLegacyCloneReason);
  }
  if (benefits.passives != 0 || benefits.clone_until != 0 ||
      benefits.clone_id != 0) {
    SyncEffects(user, unix_now);
  }
}

void Update(user::User& user, const int64_t unix_now,
            const std::chrono::steady_clock::time_point now) {
  auto& state = user.donor();
  if (state.purchased_skill_expiry != 0 &&
      state.purchased_skill_expiry <= unix_now) {
    user.stat().RecalcStats();
  }
  if (state.pet_vac_migration_pending && now >= state.next_pet_vac_migration) {
    state.pet_vac_migration_pending = !MigratePetVac(user, unix_now);
    state.next_pet_vac_migration = now + std::chrono::seconds(30);
  }
  if (state.next_piece_expiry != 0 && state.next_piece_expiry <= unix_now) {
    ExpirePetVac(user, unix_now);
  }
  UpdateCloneItem(user, unix_now, now);
  if (user.dead()) {
    if (state.clone_id != 0 && user.field() != nullptr) {
      user.field()->summoned_pool().SetDonorClone(user, false);
    }
    return;
  }
  if ((state.clone_until == 0 && state.clone_id == 0 && state.passives == 0) ||
      now < state.next_update) {
    return;
  }
  state.next_update = now + std::chrono::seconds(1);
  SyncEffects(user, unix_now);
  if (state.clone_until <= unix_now) {
    state.clone_until = 0;
  }
}

void RecoverOnAttack(user::User& user, const size_t lines) {
  auto& state = user.donor();
  if (lines == 0 || user.dead() ||
      !(state.Has(Perk::kRecoverHp) || state.Has(Perk::kRecoverMp) ||
        state.Has(Perk::kRecoveryChance))) {
    return;
  }
  const auto hits = static_cast<int32_t>(lines) + state.recovery_hits;
  state.recovery_hits = static_cast<uint8_t>(hits % 3);
  int32_t hp = state.Has(Perk::kRecoverHp) ? hits / 3 * 560 : 0;
  int32_t mp = state.Has(Perk::kRecoverMp) ? hits / 3 * 560 : 0;
  if (state.Has(Perk::kRecoveryChance) && user.field() != nullptr &&
      user.field()->rng() != nullptr &&
      user.field()->rng()->Roll(10, util::kPercent32)) {
    hp += std::max(1, user.stat().basic_stat().mhp / util::kPercent32);
    mp += std::max(1, user.stat().basic_stat().mmp / util::kPercent32);
  }
  if (hp > 0) {
    user.stat().IncHp(hp);
  }
  if (mp > 0) {
    user.stat().IncMp(mp);
  }
}

int32_t CloneDamageRate(const user::User& user) {
  const auto id = user.donor().clone_id;
  if (id == 0 || user.field() == nullptr ||
      !CanShowClone(user, util::NowUnixMillis())) {
    return 0;
  }
  const auto* actor = user.field()->summoned_pool().Find(id);
  if (actor == nullptr || !actor->is_donor_clone() ||
      actor->owner_id() != user.character_id()) {
    return 0;
  }
  const auto* skill = wz::SkillInfo::Get().GetSkill(actor->skill_id());
  return skill == nullptr ? 0 : skill->GetLevelData(actor->skill_level()).x();
}

int32_t ItemDropBonus(const user::User& user) {
  const auto& character = user.character_data();
  for (const auto part :
       {item::BodyPart::kPendant, item::BodyPart::kPendant2}) {
    const auto* worn = character.GetEquippedItem(part, false);
    if (worn != nullptr && item::Base(*worn).item_id == item::kGreedPendant &&
        !item::Base(*worn).IsExpired(util::NowUnixMillis())) {
      return 20;
    }
  }
  return 0;
}

}  // namespace lonems::game::donor
