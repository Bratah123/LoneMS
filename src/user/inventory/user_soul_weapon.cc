#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/combat/active_skill_consume.h"
#include "game/constants/item/soul_weapon_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_slot.h"
#include "game/item/soul_weapon.h"
#include "net/client_socket.h"
#include "net/packets/user/soul_weapon_packet.h"
#include "net/packets/wvs_context/soul_collection_packet.h"
#include "user/anti_macro/user_anti_macro.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/migration/user_save.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/find.h"
#include "util/log.h"
#include "util/scope_exit.h"
#include "util/time.h"
#include "wz/skill_info.h"
#include "wz/soul_collection_info.h"

namespace lonems::user {

namespace {

using game::inventory::InventoryType;

[[nodiscard]] game::stat::TemporaryStatEntry MakeSoulTemporaryStat(
    const game::stat::CharacterTemporaryStat stat, const int32_t value,
    const int32_t reason, const size_t extra_index, const int32_t extra) {
  game::stat::TemporaryStatEntry entry;
  entry.stat = stat;
  entry.value = value;
  entry.reason = reason;
  entry.duration_ms = 0;
  entry.expire = game::stat::TemporaryStatClock::time_point::max();
  entry.extra[extra_index] = extra;
  return entry;
}

[[nodiscard]] game::character::SoulCollection* FindSoulCollection(
    game::character::CharacterData& character, const int32_t page) {
  std::vector<game::character::SoulCollection>& pages =
      character.mutable_records().soul_collections;
  return util::FindPtr(pages, page, &game::character::SoulCollection::page);
}

[[nodiscard]] int32_t SoulCollectionBits(
    const game::character::CharacterData& character, const int32_t page) {
  const std::vector<game::character::SoulCollection>& pages =
      character.records().soul_collections;
  const auto found =
      std::ranges::find(pages, page, &game::character::SoulCollection::page);
  return found != pages.end() ? found->set_soul : 0;
}

}  // namespace

void UserItemUpgrade::OnSoulEffectRequest(
    const bool on, const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr ||
      now - last_soul_effect_request_ <
          game::constants::kSoulEffectRequestInterval) {
    util::LogDebug("[Soul] {} CP 477 refused: too fast or not in a field",
                   user_.character_id());
    user_.socket().SendPacket(net::packets::user::UserSoulEffect(
        user_.character_id(), user_.mutable_remote_state().soul_effect));
    return;
  }
  last_soul_effect_request_ = now;
  user_.mutable_remote_state().soul_effect = on;
  user_.field()->user_pool().Broadcast(
      net::packets::user::UserSoulEffect(user_.character_id(), on));
}

void UserItemUpgrade::OnChangeSoulCollectionRequest(
    const int32_t page, const int32_t position, const int64_t serial,
    const std::chrono::steady_clock::time_point now) {
  const auto answer = [&] {
    user_.socket().SendPacket(
        net::packets::wvs_context::ChangeSoulCollectionResult(
            page, SoulCollectionBits(user_.character_data(), page)));
  };
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Soul] {} collection page {} slot {} refused: {}",
                   user_.character_id(), page, position, why);
    answer();
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    refuse(*refused);
    return;
  }
  const wz::SoulCollectionInfo& collection = wz::SoulCollectionInfo::Get();
  if (collection.GetPage(page) == nullptr) {
    refuse("no such page");
    return;
  }
  if (position <= 0 || position > std::numeric_limits<int16_t>::max()) {
    refuse("bad item position");
    return;
  }
  const game::inventory::InventoryItem* slot =
      user_.character_data()
          .inventory(InventoryType::kConsume)
          .Find(static_cast<int16_t>(position));
  const auto* soul = slot != nullptr
                         ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                         : nullptr;
  if (soul == nullptr) {
    refuse("no item at the position");
    return;
  }
  // GW_ItemSlotBundle::GetSN 0x6BD950 is the liSN RawDecode read, if any
  const int64_t client_serial = soul->HasSerialNumber() ? soul->sn : 0;
  if (serial != client_serial) {
    refuse("serial does not match the item");
    return;
  }
  const int32_t soul_id = soul->base.item_id;
  const int32_t soul_slot = collection.GetSoulPostion(page, soul_id);
  if (soul_slot == wz::kNoSoulPosition) {
    refuse("not a soul of the page");
    return;
  }
  const auto bit = static_cast<int32_t>(uint32_t{1} << soul_slot);
  if ((SoulCollectionBits(user_.character_data(), page) & bit) != 0) {
    refuse("slot already filled");
    return;
  }
  const auto used = game::inventory::PlanUse(
      user_.character_data(), InventoryType::kConsume,
      static_cast<int16_t>(position), soul_id, 1, util::NowUnixMillis());
  if (!used) {
    refuse("soul cannot be used");
    return;
  }
  user_.inventory().ApplyInventoryChange(*used, false);
  if (game::character::SoulCollection* record =
          FindSoulCollection(user_.mutable_character_data(), page)) {
    record->set_soul |= bit;
  } else {
    user_.mutable_character_data().mutable_records().soul_collections.push_back(
        {.page = static_cast<int16_t>(page), .set_soul = bit});
  }
  user_.MarkDirty();
  util::LogDebug("[Soul] {} collection page {} slot {}: soul {}",
                 user_.character_id(), page, soul_slot, soul_id);
  answer();
}

void UserItemUpgrade::OnSelectSoulSkillUpRequest(
    const int32_t page, const std::chrono::steady_clock::time_point now) {
  namespace sc = game::constants;
  const auto answer = [&] {
    user_.socket().SendPacket(
        net::packets::wvs_context::SelectSoulCollectionResult());
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    util::LogDebug("[Soul] {} collection page {} select refused: {}",
                   user_.character_id(), page, *refused);
    answer();
    return;
  }
  const wz::SoulCollectionInfo& collection = wz::SoulCollectionInfo::Get();
  const wz::SoulCollectionPage* info = collection.GetPage(page);
  if (info == nullptr ||
      !collection.IsCompleteCollectionPage(
          page, SoulCollectionBits(user_.character_data(), page))) {
    util::LogDebug("[Soul] {} collection page {} select refused: incomplete",
                   user_.character_id(), page);
    answer();
    return;
  }
  user_.quests().SetQuestEx(sc::kSoulSkillQuest, sc::kSoulSkillKey,
                            std::to_string(info->soul_skill));
  user_.quests().SetQuestEx(sc::kSoulSkillQuest, sc::kSoulSkillSecondKey,
                            info->soul_skill_h != 0
                                ? std::to_string(info->soul_skill_h)
                                : std::string(sc::kNoSecondSoulSkill));
  user_.stat().RecalcStats(game::stat::StatLayer::kPassiveSkill);
  util::LogDebug("[Soul] {} collection page {} selected: {} / {}",
                 user_.character_id(), page, info->soul_skill,
                 info->soul_skill_h);
  answer();
}

int32_t UserItemUpgrade::GetSoulMpCon() const {
  const int32_t skill_id = worn_soul_weapon_.skill_id;
  if (skill_id <= 0 || !game::combat::IsSoulMpSkill(skill_id)) {
    return 0;
  }
  const game::stat::LearnedSkill learned =
      user_.skills().GetLearnedSkill(skill_id);
  return learned.learned() ? learned.data().soul_mp_con() : 0;
}

void UserItemUpgrade::GainSoulMp(const int32_t amount) {
  if (amount <= 0 || !worn_soul_weapon_.worn) {
    return;
  }
  game::character::CharacterDataEx& ex =
      user_.mutable_character_data().mutable_ex();
  const int32_t gauge =
      std::min(ex.soul_mp + amount, worn_soul_weapon_.soul_max);
  if (std::cmp_less_equal(gauge, ex.soul_mp)) {
    return;
  }
  ex.soul_mp = static_cast<uint16_t>(gauge);
  user_.MarkDirty();
  util::LogDebug("[Soul] {} gauge +{} -> {} / {}", user_.character_id(), amount,
                 gauge, worn_soul_weapon_.soul_max);
  SyncSoulWeapon();
}

bool UserItemUpgrade::SetSoulMp(const int32_t value) {
  if (!worn_soul_weapon_.worn) {
    return false;
  }
  user_.mutable_character_data().mutable_ex().soul_mp =
      static_cast<uint16_t>(std::clamp(value, 0, worn_soul_weapon_.soul_max));
  user_.MarkDirty();
  SyncSoulWeapon();
  return true;
}

void UserItemUpgrade::SpendSoulMp(const int32_t amount) {
  game::character::CharacterDataEx& ex =
      user_.mutable_character_data().mutable_ex();
  if (amount <= 0 || ex.soul_mp == 0) {
    return;
  }
  ex.soul_mp = static_cast<uint16_t>(std::max(ex.soul_mp - amount, 0));
  user_.MarkDirty();
  util::LogDebug("[Soul] {} gauge -{} -> {}", user_.character_id(), amount,
                 ex.soul_mp);
  SyncSoulWeapon();
}

void UserItemUpgrade::ResetSoulMp() {
  game::character::CharacterDataEx& ex =
      user_.mutable_character_data().mutable_ex();
  if (ex.soul_mp == 0) {
    return;
  }
  ex.soul_mp = 0;
  user_.MarkDirty();
  util::LogDebug("[Soul] {} gauge reset", user_.character_id());
  SyncSoulWeapon();
}

void UserItemUpgrade::SyncSoulWeapon() {
  using Cts = game::stat::CharacterTemporaryStat;
  if (syncing_soul_weapon_ || !user_.has_character_data() ||
      user_.field() == nullptr || !user_.has_socket() ||
      user_.field()->user_pool().Find(user_.character_id()) != &user_) {
    return;
  }
  const util::ScopedFlag syncing(syncing_soul_weapon_);
  const game::item::WornSoulWeapon& worn = worn_soul_weapon_;
  game::character::CharacterDataEx& ex =
      user_.mutable_character_data().mutable_ex();
  const int64_t sn = worn.worn ? worn.sn : 0;
  const bool changed = soul_weapon_sn_.has_value() && *soul_weapon_sn_ != sn;
  soul_weapon_sn_ = sn;
  if ((changed || !worn.worn) && ex.soul_mp != 0) {
    util::LogDebug("[Soul] {} gauge {} reset: the Soul Weapon changed",
                   user_.character_id(), ex.soul_mp);
    ex.soul_mp = 0;
    user_.MarkDirty();
  }
  if (!worn.worn) {
    for (const Cts stat : {Cts::kFullSoulMP, Cts::kSoulMP}) {
      if (user_.buffs().mutable_temporary_stats().IsSet(stat)) {
        user_.buffs().ResetTemporaryStatByStat(stat);
      }
    }
    return;
  }
  if (std::cmp_greater(ex.soul_mp, worn.soul_max)) {
    ex.soul_mp = static_cast<uint16_t>(worn.soul_max);
    user_.MarkDirty();
  }
  const int32_t gauge = ex.soul_mp;
  const int32_t con = GetSoulMpCon();
  const bool ready = con > 0 && gauge >= con;
  std::array<game::stat::TemporaryStatEntry, 2> entries{};
  size_t count = 0;
  const game::stat::TemporaryStatEntry* held =
      user_.buffs().mutable_temporary_stats().Get(Cts::kSoulMP);
  if (held == nullptr || held->value != gauge ||
      held->reason != worn.skill_id ||
      held->extra[game::stat::kSoulMpMaxExtra] != worn.soul_max) {
    entries[count++] =
        MakeSoulTemporaryStat(Cts::kSoulMP, gauge, worn.skill_id,
                              game::stat::kSoulMpMaxExtra, worn.soul_max);
  }
  const game::stat::TemporaryStatEntry* full =
      user_.buffs().mutable_temporary_stats().Get(Cts::kFullSoulMP);
  if (ready && (full == nullptr || full->reason != worn.skill_id)) {
    // CTS 320 n has no client reader, so it carries the gauge's max
    entries[count++] =
        MakeSoulTemporaryStat(Cts::kFullSoulMP, worn.soul_max, worn.skill_id,
                              game::stat::kFullSoulMpDelayExtra,
                              game::constants::kFullSoulMpEffectDelayMs);
  }
  if (count != 0) {
    // SoulMP and FullSoulMP feed no stat, so no ValidateStat rebuild follows
    user_.buffs().SendTemporaryStatSet(
        user_.buffs().mutable_temporary_stats().Set(
            std::span(entries).first(count)),
        true, false);
  }
  if (!ready &&
      user_.buffs().mutable_temporary_stats().IsSet(Cts::kFullSoulMP)) {
    user_.buffs().ResetTemporaryStatByStat(Cts::kFullSoulMP);
  }
}

}  // namespace lonems::user
