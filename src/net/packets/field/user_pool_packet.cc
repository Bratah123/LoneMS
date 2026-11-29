#include "net/packets/field/user_pool_packet.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/avatar_data.h"
#include "game/character/character_data.h"
#include "game/field/field.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/guild/guild_mark.h"
#include "game/item/item.h"
#include "game/job/job.h"
#include "game/mini_room/mini_room.h"
#include "game/skill/nova/kaiser/kaiser.h"
#include "game/skill/skill_event.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packets/familiar/familiar_packet.h"
#include "net/packets/mini_room/mini_room_packet.h"
#include "net/packets/pet/pet_packet.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_familiars.h"
#include "user/companion/user_pets.h"
#include "user/look/user_look.h"
#include "user/profession/user_profession.h"
#include "user/social/user_guild.h"
#include "user/social/user_mini_room.h"
#include "user/star_planet/user_star_planet.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"

namespace lonems::net::packets::user_pool {

namespace {

constexpr uint32_t kUserTossedByMobSkillUnread = 0;
// CUserRemote::Init 0x1571810 pet and skill pet loops end on a u8 0
constexpr uint8_t kRemoteListEnd = 0;
constexpr uint8_t kPetFollows = 1;
// CUserRemote::Init 0x1571810 parent name, empty for every live character
constexpr std::string_view kNoParentName;
// CUserRemote::Init 0x1571810 u8 slot count at +0xF794, 0 skips the slots
constexpr uint8_t kNoFamiliar = 0;
constexpr uint8_t kFamiliarSlotCount = 1;
// CUserRemote::Init 0x1571810 reads a familiar slot only when its u8 is set
constexpr uint8_t kPresent = 1;
// CUserRemote::Init 0x1571810 effect flag 0x08 then the PvP rage time
constexpr uint8_t kEffectPvpRage = 0x08;
// CUserRemote::Init 0x1571810 effect flag 0x10 then the PvP champion time
constexpr uint8_t kEffectPvpChampion = 0x10;
// CUserRemote::Init 0x1571810 flag 0x20 then m_tHitPeriodRemain_Revive
constexpr uint8_t kEffectHitPeriodRemainRevive = 0x20;
// CUserRemote::Init 0x1571810 skill effect id 0 means nothing follows
constexpr uint32_t kNoActiveSkillEffect = 0;
// is_mix_vehicle 0xC6AC80 selects the parts list in CUserRemote::Init
constexpr int32_t kHoneyButterflyVehicle = 1932249;
// CField::FieldFactory 0x7BBB60 selects the Hieizan user-entry override
constexpr int32_t kHieizanFieldType = 92;

void EncodeLookEffects(OutPacket& packet,
                       const lonems::user::RemoteUserState& remote,
                       const ::lonems::user::User& user,
                       const game::skill::KaiserLook& kaiser) {
  packet.Encode4(static_cast<uint32_t>(remote.carry_item_effect));
  packet.Encode4(static_cast<uint32_t>(remote.active_effect_item));
  packet.Encode4(static_cast<uint32_t>(remote.bling_monkey_item));
  packet.Encode4(static_cast<uint32_t>(
      game::item::GetActiveNickItem(user.character_data())));
  packet.Encode4(static_cast<uint32_t>(user.look().active_damage_skin()));
  packet.Encode4(static_cast<uint32_t>(
      game::job::GetDefaultWingItem(user.character_data().character_stat().job,
                                    user.look().dress_changed())));
  packet.Encode4(static_cast<uint32_t>(kaiser.wing));
  packet.Encode4(static_cast<uint32_t>(kaiser.tail));
}

void EncodePortableChair(OutPacket& packet,
                         const lonems::user::RemoteUserState& remote) {
  packet.Encode4(static_cast<uint32_t>(remote.portable_chair_id));
  const bool has_message = !remote.portable_chair_msg.empty();
  packet.Encode4(has_message ? 1 : 0);
  if (has_message) {
    packet.EncodeStr(remote.portable_chair_msg);
  }
}

// MultiRideState_Decode 0x1614B30: vehicle, driver, then each seat
void EncodeMultiRideState(OutPacket& packet, const ::lonems::user::User& user) {
  using game::field::kEmptyMultiRideSeat;
  using game::stat::CharacterTemporaryStat;
  const game::field::MultiRideState& ride = user.multi_ride();
  int32_t vehicle_item_id = game::field::kNoMultiRideVehicle;
  uint32_t driver_id = game::field::kNoMultiRideDriver;
  std::array<std::pair<int32_t, uint32_t>, game::field::kMaxMultiRideSeats>
      seats{};
  size_t seat_count = 0;
  if (const game::field::MultiRidePassenger* seat = ride.passenger()) {
    const ::lonems::user::User* driver =
        user.field() != nullptr
            ? user.field()->user_pool().Find(seat->driver_id)
            : nullptr;
    if (driver != nullptr) {
      vehicle_item_id = driver->buffs().temporary_stats().GetValue(
          CharacterTemporaryStat::kRideVehicle);
      driver_id = seat->driver_id;
      seats[seat_count++] = {seat->seat, user.character_id()};
    }
  } else if (const game::field::MultiRideDriver* driver = ride.driver()) {
    vehicle_item_id = user.buffs().temporary_stats().GetValue(
        CharacterTemporaryStat::kRideVehicle);
    driver_id = user.character_id();
    for (size_t seat = 0; seat < driver->passengers.size(); ++seat) {
      if (driver->passengers[seat] != kEmptyMultiRideSeat) {
        seats[seat_count++] = {static_cast<int32_t>(seat),
                               driver->passengers[seat]};
      }
    }
  }
  packet.Encode4(static_cast<uint32_t>(vehicle_item_id));
  packet.Encode4(driver_id);
  packet.Encode4(static_cast<uint32_t>(seat_count));
  for (size_t i = 0; i < seat_count; ++i) {
    packet.Encode4(static_cast<uint32_t>(seats[i].first));
    packet.Encode4(seats[i].second);
  }
}

void EncodeChair(OutPacket& packet,
                 const lonems::user::RemoteUserState& remote) {
  packet.Encode4(static_cast<uint32_t>(remote.completed_set_item_id));
  packet.Encode2(static_cast<uint16_t>(remote.field_seat_id));
  EncodePortableChair(packet, remote);
  packet.Encode4(static_cast<uint32_t>(remote.chair_rand_effect));
}

void EncodePosition(OutPacket& packet, const ::lonems::user::User& user) {
  const lonems::user::FieldPosition& position = user.position();
  packet.Encode2(static_cast<uint16_t>(position.x));
  packet.Encode2(static_cast<uint16_t>(position.y));
  packet.Encode1(position.move_action);
  packet.Encode2(position.foothold);
}

void EncodePets(OutPacket& packet, const ::lonems::user::User& user) {
  for (const std::optional<game::pet::Pet>& pet : user.pets().slots()) {
    if (!pet) {
      continue;
    }
    const game::inventory::InventoryItem* slot =
        user.pets().FindPetItem(pet->cash_item_sn);
    const auto* item = slot != nullptr
                           ? std::get_if<game::item::ItemSlotPet>(&slot->item)
                           : nullptr;
    if (item != nullptr) {
      packet.Encode1(kPetFollows);
      packet.Encode4(pet->slot);
      pet::EncodePetInit(packet, *pet, *item);
    }
  }
  packet.Encode1(kRemoteListEnd);
}

void EncodeFamiliars(OutPacket& packet, const ::lonems::user::User& user) {
  const std::optional<game::familiar::Familiar>& familiar =
      user.familiars().summoned_familiar();
  const game::character::FamiliarRecord* record =
      familiar ? user.familiars().FindFamiliarRecord(familiar->familiar_id)
               : nullptr;
  if (!familiar || record == nullptr) {
    packet.Encode1(kNoFamiliar);
    return;
  }
  packet.Encode1(kFamiliarSlotCount);
  packet.Encode1(kPresent);
  familiar::EncodeFamiliarInit(packet, *familiar, *record);
}

void EncodeMiniRoom(OutPacket& packet, const lonems::user::User& user) {
  const game::field::Field* field = user.field();
  const game::mini_room::MiniRoom* room =
      field != nullptr && user.mini_room().mini_room_sn() != 0
          ? field->mini_room_pool().Find(user.mini_room().mini_room_sn())
          : nullptr;
  if (room != nullptr && room->user(0) != user.character_id()) {
    room = nullptr;
  }
  mini_room::EncodeMiniRoomBalloon(packet, room);
}

struct EquippedCashRing {
  int64_t sn = 0;
  int32_t item_id = 0;
};

struct WornRing {
  int64_t sn = 0;
  int64_t pair_sn = 0;
  int32_t item_id = 0;
};

// CUserRemote::Init 0x1571810 draws only rings that are worn
template <typename Record>
void EncodeRings(OutPacket& packet,
                 const std::span<const EquippedCashRing> equipped,
                 const std::span<const Record> records) {
  if (records.empty() || equipped.empty()) {
    packet.Encode1(0);
    return;
  }
  std::array<WornRing, 16> stack_worn{};
  size_t stack_count = 0;
  std::vector<WornRing> overflow_worn;
  for (const Record& record : records) {
    int32_t item_id = 0;
    for (const EquippedCashRing& ring : equipped) {
      if (ring.sn == record.sn) {
        item_id = ring.item_id;
      }
    }
    if (item_id == 0) {
      continue;
    }
    const WornRing entry{
        .sn = record.sn, .pair_sn = record.pair_sn, .item_id = item_id};
    if (overflow_worn.empty() && stack_count < stack_worn.size()) {
      stack_worn[stack_count++] = entry;
    } else {
      if (overflow_worn.empty()) {
        overflow_worn.assign(stack_worn.begin(), stack_worn.end());
      }
      overflow_worn.push_back(entry);
    }
  }
  const std::span<const WornRing> worn =
      overflow_worn.empty()
          ? std::span<const WornRing>(stack_worn.data(), stack_count)
          : std::span<const WornRing>(overflow_worn);
  packet.Encode1(worn.empty() ? 0 : 1);
  if (worn.empty()) {
    return;
  }
  packet.Encode4(static_cast<uint32_t>(worn.size()));
  for (const WornRing& entry : worn) {
    packet.Encode8(static_cast<uint64_t>(entry.sn));
    packet.Encode8(static_cast<uint64_t>(entry.pair_sn));
    packet.Encode4(static_cast<uint32_t>(entry.item_id));
  }
}

void EncodeAllRings(OutPacket& packet,
                    const game::character::CharacterData& character) {
  const auto& couple_records = character.records().couple_records;
  const auto& friend_records = character.records().friend_records;
  if (couple_records.empty() && friend_records.empty()) {
    packet.Encode1(0);
    packet.Encode1(0);
    return;
  }
  std::array<EquippedCashRing, 64> stack_equipped{};
  size_t stack_equipped_count = 0;
  std::vector<EquippedCashRing> overflow_equipped;
  character.inventory(game::inventory::InventoryType::kEquip)
      .ForEachItem([&](const game::inventory::InventoryItem& item) {
        if (item.position >= 0) {
          return;
        }
        const game::item::ItemSlotBase& base = game::item::Base(item.item);
        const EquippedCashRing entry{.sn = base.cash_item_sn,
                                     .item_id = base.item_id};
        if (overflow_equipped.empty() &&
            stack_equipped_count < stack_equipped.size()) {
          stack_equipped[stack_equipped_count++] = entry;
        } else {
          if (overflow_equipped.empty()) {
            overflow_equipped.assign(stack_equipped.begin(),
                                     stack_equipped.end());
          }
          overflow_equipped.push_back(entry);
        }
      });
  const std::span<const EquippedCashRing> equipped =
      overflow_equipped.empty()
          ? std::span<const EquippedCashRing>(stack_equipped.data(),
                                              stack_equipped_count)
          : std::span<const EquippedCashRing>(overflow_equipped);
  EncodeRings(packet, equipped,
              std::span<const game::character::CoupleRecord>(couple_records));
  EncodeRings(packet, equipped,
              std::span<const game::character::FriendRecord>(friend_records));
}

// CUserRemote::Init 0x1571810 +0x8DC0. Groom first
void EncodeMarriage(OutPacket& packet,
                    const game::character::CharacterData& character,
                    const uint32_t character_id) {
  const auto& marriages = character.records().marriage_records;
  packet.Encode1(marriages.empty() ? 0 : 1);
  if (marriages.empty()) {
    return;
  }
  const game::character::MarriageRecord& marriage = marriages.front();
  const bool is_groom = marriage.groom_id == character_id;
  packet.Encode4(marriage.groom_id);
  packet.Encode4(marriage.bride_id);
  packet.Encode4(static_cast<uint32_t>(is_groom ? marriage.groom_item_id
                                                : marriage.bride_item_id));
}

// CUserRemote::Init 0x1571810 reads the champion time only without rage
void EncodeEffects(OutPacket& packet,
                   const lonems::user::RemoteEffects& effects,
                   const uint8_t passive_flags) {
  uint8_t flags = passive_flags;
  if (effects.pvp_rage_time) {
    flags |= kEffectPvpRage;
  } else if (effects.pvp_champion_time) {
    flags |= kEffectPvpChampion;
  }
  if (effects.hit_period_remain_revive) {
    flags |= kEffectHitPeriodRemainRevive;
  }
  packet.Encode1(flags);
  if (effects.pvp_rage_time) {
    packet.Encode4(static_cast<uint32_t>(*effects.pvp_rage_time));
  } else if (effects.pvp_champion_time) {
    packet.Encode4(static_cast<uint32_t>(*effects.pvp_champion_time));
  }
  if (effects.hit_period_remain_revive) {
    packet.Encode4(static_cast<uint32_t>(*effects.hit_period_remain_revive));
  }
}

void EncodeMixVehicleParts(OutPacket& packet,
                           const ::lonems::user::User& user) {
  const int32_t vehicle = user.buffs().temporary_stats().GetValue(
      game::stat::CharacterTemporaryStat::kRideVehicle);
  if (vehicle != kHoneyButterflyVehicle) {
    return;
  }
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(vehicle);
  const auto quest_id =
      static_cast<uint16_t>(item != nullptr ? item->parts_quest_id() : 0);
  const int32_t count = quest_id != 0 ? std::max(item->parts_count(), 0) : 0;
  packet.Encode4(static_cast<uint32_t>(count));
  for (int32_t part = 0; part < count; ++part) {
    std::array<char, sizeof("part") + std::numeric_limits<int32_t>::digits10>
        key;
    const char* const end = std::format_to(key.data(), "part{}", part);
    const auto value = user.character_data().GetQuestEx(
        quest_id, std::string_view(key.data(), end));
    const int32_t selection = util::ParseInt32(value).value_or(0);
    packet.Encode4(static_cast<uint32_t>(selection));
  }
}

void EncodeFlashfire(OutPacket& packet,
                     const lonems::user::RemoteUserState& remote) {
  packet.Encode1(remote.flashfire ? 1 : 0);
  if (!remote.flashfire) {
    return;
  }
  const std::optional<lonems::user::FlashfirePosition>& position =
      remote.flashfire->position;
  packet.Encode1(position ? 1 : 0);
  if (position) {
    packet.Encode4(static_cast<uint32_t>(position->skill_level));
    packet.Encode4(static_cast<uint32_t>(position->unknown_ignored));
    packet.Encode2(static_cast<uint16_t>(position->x));
    packet.Encode2(static_cast<uint16_t>(position->y));
  }
}

void EncodeActiveSkillEffect(OutPacket& packet,
                             const lonems::user::RemoteUserState& remote) {
  if (!remote.active_skill_effect) {
    packet.Encode4(kNoActiveSkillEffect);
    return;
  }
  const lonems::user::ActiveSkillEffect& effect = *remote.active_skill_effect;
  packet.Encode4(static_cast<uint32_t>(effect.skill_id));
  packet.Encode4(static_cast<uint32_t>(effect.skill_level));
  packet.Encode4(static_cast<uint32_t>(effect.unknown_f7a0));
  packet.Encode4(static_cast<uint32_t>(effect.action_speed));
  packet.Encode2(static_cast<uint16_t>(effect.rect_move_x));
  packet.Encode2(static_cast<uint16_t>(effect.rect_move_y));
}

void EncodeKaiser(OutPacket& packet, const game::skill::KaiserLook& look) {
  packet.Encode4(static_cast<uint32_t>(look.hue_extern));
  packet.Encode4(static_cast<uint32_t>(look.hue_inner));
  packet.Encode1(look.premium_black ? 1 : 0);
}

}  // namespace

OutPacket UserEnterField(const ::lonems::user::User& user) {
  const game::character::CharacterData& character = user.character_data();
  const game::character::CharacterStat& stat = character.character_stat();
  const lonems::user::RemoteUserState& remote = user.remote_state();
  OutPacket packet(opcode::Server::kUserEnterField);
  packet.Encode4(user.character_id());
  packet.Encode1(stat.level);
  packet.EncodeStr(stat.character_name);
  packet.EncodeStr(kNoParentName);
  user.guild().guild_membership().mark.Encode(packet);
  packet.Encode1(stat.gender);
  packet.Encode4(static_cast<uint32_t>(stat.pop));
  packet.Encode4(
      static_cast<uint32_t>(character.ex().farm_user_info.farm_level));
  packet.Encode4(static_cast<uint32_t>(remote.name_tag_mark));
  user.stat().secondary_stat().EncodeForRemote(packet,
                                               user.buffs().temporary_stats());
  packet.Encode2(static_cast<uint16_t>(stat.job));
  packet.Encode2(static_cast<uint16_t>(stat.sub_job));
  packet.Encode4(static_cast<uint32_t>(remote.total_chuc));
  const game::character::AvatarData avatar =
      character.MakeAvatarData(remote.dress_changed);
  avatar.avatar_look.Encode(packet);
  if (game::job::IsZeroJob(stat.job) && avatar.zero_sub_avatar_look) {
    avatar.zero_sub_avatar_look->Encode(packet);
  }
  packet.Encode4(user.driver_id());
  packet.Encode4(user.passenger_id());
  EncodeMultiRideState(packet, user);
  const game::skill::KaiserLook kaiser = game::skill::GetKaiserLook(user);
  EncodeLookEffects(packet, remote, user, kaiser);
  EncodeChair(packet, remote);
  EncodePosition(packet, user);
  packet.Encode1(remote.gm_effect ? 1 : 0);
  EncodePets(packet, user);
  packet.Encode1(kRemoteListEnd);
  EncodeFamiliars(packet, user);
  const game::character::TamingMobInfo& taming_mob =
      character.ex().taming_mob_info;
  packet.Encode4(static_cast<uint32_t>(taming_mob.level));
  packet.Encode4(static_cast<uint32_t>(taming_mob.exp));
  packet.Encode4(static_cast<uint32_t>(taming_mob.fatigue));
  EncodeMiniRoom(packet, user);
  const bool has_ad_board = !remote.ad_board.empty();
  packet.Encode1(has_ad_board ? 1 : 0);
  if (has_ad_board) {
    packet.EncodeStr(remote.ad_board);
  }
  EncodeAllRings(packet, character);
  EncodeMarriage(packet, character, user.character_id());
  EncodeEffects(
      packet, remote.effects,
      game::skill::GetPassiveEffectFlags(user.skills().skill_values()));
  packet.Encode4(static_cast<uint32_t>(remote.evan_dragon_glide_riding));
  if (game::job::IsKaiserJob(stat.job)) {
    EncodeKaiser(packet, kaiser);
  }
  packet.Encode1(user.profession().meister_effect_on() ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(user.profession().GetMeisterSkillId()));
  character.ex().farm_user_info.Encode(packet);
  for (uint8_t category = 0;
       category < game::character::kEventNameTagCategoryCount; ++category) {
    packet.Encode1(static_cast<uint8_t>(
        game::character::GetEventNameTag(character.records(), category)
            .active_tag));
  }
  const lonems::user::CustomizeEffect customize_effect =
      lonems::user::GetCustomizeEffect(character);
  packet.Encode4(static_cast<uint32_t>(customize_effect.item_id));
  if (customize_effect.item_id != 0) {
    packet.EncodeStr(customize_effect.effect);
  }
  packet.Encode1(remote.soul_effect ? 1 : 0);
  EncodeMixVehicleParts(packet, user);
  EncodeFlashfire(packet, remote);
  user.star_planet().MakeRank(util::NowUnixMillis()).Encode(packet);
  packet.Encode4(static_cast<uint32_t>(remote.trend_shop_look.size()));
  for (const int32_t look : remote.trend_shop_look) {
    packet.Encode4(static_cast<uint32_t>(look));
  }
  packet.Encode4(static_cast<uint32_t>(user.text_equip_info().size()));
  for (const auto& [key, text] : user.text_equip_info()) {
    packet.Encode4(static_cast<uint32_t>(key));
    packet.EncodeStr(text);
  }
  character.ex().basic_eff_damage_skin.EncodeForRemote(packet);
  const bool has_linked_users = !remote.linked_users.empty();
  packet.Encode1(has_linked_users ? 1 : 0);
  if (has_linked_users) {
    packet.Encode4(static_cast<uint32_t>(remote.linked_users.size()));
    for (const uint32_t linked : remote.linked_users) {
      packet.Encode4(linked);
    }
  }
  EncodeActiveSkillEffect(packet, remote);
  packet.Encode4(static_cast<uint32_t>(remote.team));
  const game::field::Field* field = user.field();
  if (field != nullptr &&
      field->field_template().field_type() == kHieizanFieldType) {
    packet.Encode4(
        static_cast<uint32_t>(character.role_playing_character_index()));
  }
  return packet;
}

OutPacket UserLeaveField(const uint32_t character_id) {
  OutPacket packet(opcode::Server::kUserLeaveField);
  packet.Encode4(character_id);
  return packet;
}

OutPacket UserReceiveHP(const ::lonems::user::User& user) {
  OutPacket packet(opcode::Server::kUserReceiveHP);
  packet.Encode4(user.character_id());
  packet.Encode4(
      static_cast<uint32_t>(user.character_data().character_stat().hp));
  packet.Encode4(static_cast<uint32_t>(user.stat().basic_stat().mhp));
  return packet;
}

OutPacket UserMove(const uint32_t character_id,
                   const std::span<const uint8_t> move_path) {
  OutPacket packet(opcode::Server::kUserMove);
  packet.Encode4(character_id);
  packet.EncodeBuffer(move_path);
  return packet;
}

OutPacket UserEmotion(const uint32_t character_id, const int32_t emotion,
                      const int32_t duration, const bool by_item_option) {
  OutPacket packet(opcode::Server::kUserEmotion);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(emotion));
  packet.Encode4(static_cast<uint32_t>(duration));
  packet.Encode1(by_item_option ? 1 : 0);
  return packet;
}

OutPacket UserSitResult(const uint32_t character_id,
                        const int16_t field_seat_id) {
  OutPacket packet(opcode::Server::kUserSitResult);
  packet.Encode4(character_id);
  const bool sitting = field_seat_id != lonems::user::kNoFieldSeat;
  packet.Encode1(sitting ? 1 : 0);
  if (sitting) {
    packet.Encode2(static_cast<uint16_t>(field_seat_id));
  }
  return packet;
}

OutPacket UserADBoard(const ::lonems::user::User& user) {
  OutPacket packet(opcode::Server::kUserADBoard);
  packet.Encode4(user.character_id());
  const std::string& ad_board = user.remote_state().ad_board;
  packet.Encode1(ad_board.empty() ? 0 : 1);
  if (!ad_board.empty()) {
    packet.EncodeStr(ad_board);
  }
  return packet;
}

OutPacket UserSetActivePortableChair(const ::lonems::user::User& user) {
  OutPacket packet(opcode::Server::kUserSetActivePortableChair);
  packet.Encode4(user.character_id());
  EncodePortableChair(packet, user.remote_state());
  return packet;
}

OutPacket UserSetDamageSkin(const ::lonems::user::User& user) {
  OutPacket packet(opcode::Server::kUserSetDamageSkin);
  packet.Encode4(user.character_id());
  packet.Encode4(static_cast<uint32_t>(user.look().active_damage_skin()));
  return packet;
}

OutPacket UserSetActiveEffectItem(const ::lonems::user::User& user) {
  OutPacket packet(opcode::Server::kUserSetActiveEffectItem);
  packet.Encode4(user.character_id());
  packet.Encode4(static_cast<uint32_t>(user.remote_state().active_effect_item));
  return packet;
}

OutPacket UserSetDefaultWingItem(const ::lonems::user::User& user) {
  OutPacket packet(opcode::Server::kUserSetDefaultWingItem);
  packet.Encode4(user.character_id());
  packet.Encode4(static_cast<uint32_t>(
      game::job::GetDefaultWingItem(user.character_data().character_stat().job,
                                    user.look().dress_changed())));
  return packet;
}

OutPacket UserSetKaiserTransformItem(const ::lonems::user::User& user,
                                     const int32_t item_id,
                                     const uint8_t kind) {
  OutPacket packet(opcode::Server::kUserSetKaiserTransformItem);
  packet.Encode4(user.character_id());
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode1(kind);
  return packet;
}

OutPacket UserKaiserColorOrMorphChange(const ::lonems::user::User& user) {
  const game::skill::KaiserLook look = game::skill::GetKaiserLook(user);
  OutPacket packet(opcode::Server::kUserKaiserColorOrMorphChange);
  packet.Encode4(user.character_id());
  packet.Encode4(static_cast<uint32_t>(look.hue_extern));
  packet.Encode4(static_cast<uint32_t>(look.hue_inner));
  packet.Encode1(look.premium_black ? 1 : 0);
  return packet;
}

OutPacket UserSetActiveNickItem(const ::lonems::user::User& user) {
  OutPacket packet(opcode::Server::kUserSetActiveNickItem);
  packet.Encode4(user.character_id());
  packet.Encode4(static_cast<uint32_t>(
      game::item::GetActiveNickItem(user.character_data())));
  return packet;
}

OutPacket UserSetCustomizeEffect(const ::lonems::user::User& user) {
  const lonems::user::CustomizeEffect customize_effect =
      lonems::user::GetCustomizeEffect(user.character_data());
  OutPacket packet(opcode::Server::kUserSetCustomizeEffect);
  packet.Encode4(user.character_id());
  packet.Encode4(static_cast<uint32_t>(customize_effect.item_id));
  packet.EncodeStr(customize_effect.effect);
  return packet;
}

// CUser::OnAvatarModified 0x15689A0 reads the same rings as Init
OutPacket UserAvatarModified(const ::lonems::user::User& user) {
  // CUser::OnAvatarModified 0x15689A0 flag 1: AvatarLook::Decode into CUser+184
  constexpr uint8_t kAvatarModifiedLook = 0x01;
  // CUser::OnAvatarModified 0x15689A0 flag 8: the Zero sub AvatarLook
  constexpr uint8_t kAvatarModifiedZeroSubLook = 0x08;
  const game::character::CharacterData& character = user.character_data();
  const lonems::user::RemoteUserState& remote = user.remote_state();
  const game::character::AvatarData avatar =
      character.MakeAvatarData(remote.dress_changed);
  const bool has_sub_look =
      game::job::IsZeroJob(character.character_stat().job) &&
      avatar.zero_sub_avatar_look.has_value();
  OutPacket packet(opcode::Server::kUserAvatarModified);
  packet.Encode4(user.character_id());
  packet.Encode1(kAvatarModifiedLook |
                 (has_sub_look ? kAvatarModifiedZeroSubLook : 0));
  avatar.avatar_look.Encode(packet);
  if (has_sub_look) {
    avatar.zero_sub_avatar_look->Encode(packet);
  }
  EncodeAllRings(packet, character);
  EncodeMarriage(packet, character, user.character_id());
  packet.Encode4(static_cast<uint32_t>(remote.completed_set_item_id));
  packet.Encode4(static_cast<uint32_t>(remote.total_chuc));
  return packet;
}

OutPacket UserTossedByMobSkill(const uint32_t character_id,
                               const uint32_t mob_object_id,
                               const int32_t param, const int32_t vy) {
  OutPacket packet(opcode::Server::kUserTossedByMobSkill);
  packet.Encode4(character_id);
  packet.Encode4(mob_object_id);
  packet.Encode4(static_cast<uint32_t>(param));
  packet.Encode4(kUserTossedByMobSkillUnread);
  packet.Encode4(static_cast<uint32_t>(vy));
  return packet;
}

}  // namespace lonems::net::packets::user_pool
