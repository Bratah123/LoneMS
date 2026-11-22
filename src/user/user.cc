#include "user/user.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <charconv>
#include <chrono>
#include <expected>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "account/account.h"
#include "game/anti_macro/anti_macro_image.h"
#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/cosmetic/beauty_album.h"
#include "game/character/cosmetic/cosmetic.h"
#include "game/character/inner_ability/inner_ability.h"
#include "game/character/level.h"
#include "game/character/new_character.h"
#include "game/character/non_combat_stat.h"
#include "game/character/timed_record.h"
#include "game/chat/chat.h"
#include "game/combat/active_skill_consume.h"
#include "game/combat/add_attack.h"
#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/attack_post_step.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_summon.h"
#include "game/combat/combat.h"
#include "game/companion/companion.h"
#include "game/constants/boss/boss_constants.h"
#include "game/constants/character/anti_macro_constants.h"
#include "game/constants/character/beauty_album_constants.h"
#include "game/constants/character/damage_skin_constants.h"
#include "game/constants/character/inner_ability_constants.h"
#include "game/constants/character/level_constants.h"
#include "game/constants/character/timed_record_constants.h"
#include "game/constants/companion/companion_constants.h"
#include "game/constants/companion/familiar_constants.h"
#include "game/constants/field/field_attack_obj_constants.h"
#include "game/constants/field/map_transfer_constants.h"
#include "game/constants/field/rune_stone_constants.h"
#include "game/constants/field/weather_constants.h"
#include "game/constants/item/enchant_constants.h"
#include "game/constants/item/item_constants.h"
#include "game/constants/item/nebulite_constants.h"
#include "game/constants/item/soul_weapon_constants.h"
#include "game/constants/job/a_burster_constants.h"
#include "game/constants/job/evan_constants.h"
#include "game/constants/job/kanna_constants.h"
#include "game/constants/mob/monster_book_constants.h"
#include "game/constants/skill/combat_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/constants/skill/summoned_constants.h"
#include "game/constants/social/friend_constants.h"
#include "game/constants/social/guild_constants.h"
#include "game/evolving/evolving_system.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/field/pool/summoned_pool.h"
#include "game/field/the_seed/the_seed.h"
#include "game/field/voyage/voyage.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/body_part.h"
#include "game/item/equipment_enchant.h"
#include "game/item/ex_grade_option.h"
#include "game/item/exp_coupon.h"
#include "game/item/item.h"
#include "game/item/item_growth.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "game/item/item_use.h"
#include "game/item/nebulite.h"
#include "game/item/potential.h"
#include "game/item/reset_item.h"
#include "game/item/soul_weapon.h"
#include "game/item/zero_weapon.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/mob/channel_stats.h"
#include "game/mob/mob_geometry.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_zone_effects.h"
#include "game/monster_book/monster_book.h"
#include "game/quest/quest_act.h"
#include "game/quest/quest_demand.h"
#include "game/quest/quest_progress.h"
#include "game/reward/reward.h"
#include "game/shop/shop.h"
#include "game/skill/beast_tamer/beast_tamer.h"
#include "game/skill/item_skill/item_skill.h"
#include "game/skill/resistance/mechanic/mechanic.h"
#include "game/skill/resistance/xenon/xenon.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/skill/voyage/voyage_skill.h"
#include "game/skill/zero/zero.h"
#include "game/stat/stat_bonus.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "net/client_socket.h"
#include "net/opcodes.h"
#include "net/packets/android/android_packet.h"
#include "net/packets/ego_equip/ego_equip_packet.h"
#include "net/packets/equipment_enchant/equipment_enchant_packet.h"
#include "net/packets/familiar/familiar_packet.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/field/mob_pool_packet.h"
#include "net/packets/field/user_pool_packet.h"
#include "net/packets/fox_man/fox_man_packet.h"
#include "net/packets/gachapon_renewal/gachapon_renewal_packet.h"
#include "net/packets/gold_hammer/gold_hammer_packet.h"
#include "net/packets/pet/pet_packet.h"
#include "net/packets/shop_dlg/shop_dlg_packet.h"
#include "net/packets/trunk_dlg/trunk_packet.h"
#include "net/packets/user/beauty_album_packet.h"
#include "net/packets/user/in_game_direction_packet.h"
#include "net/packets/user/item_upgrade_packet.h"
#include "net/packets/user/nebulite_packet.h"
#include "net/packets/user/quest_packet.h"
#include "net/packets/user/soul_weapon_packet.h"
#include "net/packets/user/temporary_stat_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/user/user_remote_packet.h"
#include "net/packets/wvs_context/anti_macro_packet.h"
#include "net/packets/wvs_context/bohab_manager_packet.h"
#include "net/packets/wvs_context/buy_limit_packet.h"
#include "net/packets/wvs_context/character_potential_packet.h"
#include "net/packets/wvs_context/cube_packet.h"
#include "net/packets/wvs_context/friend_packet.h"
#include "net/packets/wvs_context/guild_packet.h"
#include "net/packets/wvs_context/inventory_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "net/packets/wvs_context/monster_book_packet.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "net/packets/wvs_context/soul_collection_packet.h"
#include "net/packets/wvs_context/town_portal_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "net/packets/wvs_context/zero_packet.h"
#include "server/server_config.h"
#include "server/server_settings.h"
#include "user/active_look.h"
#include "user/character_save.h"
#include "user/key_mapped/key_mapped_data.h"
#include "util/ascii.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/scope_exit.h"
#include "util/time.h"
#include "world/friends/friend.h"
#include "wz/familiar_info.h"
#include "wz/field_info.h"
#include "wz/game_data.h"
#include "wz/inner_ability_info.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/monster_book_info.h"
#include "wz/pet_info.h"
#include "wz/quest_info.h"
#include "wz/rune_stone_info.h"
#include "wz/skill_info.h"
#include "wz/soul_collection_info.h"
#include "wz/string_info.h"
#include "wz/wz_package.h"

namespace lonems::user {

namespace {

DamageSeeds MakeDamageSeeds() {
  thread_local std::mt19937 generator{std::random_device{}()};
  DamageSeeds seeds{};
  for (uint32_t& seed : seeds) {
    seed = generator();
  }
  return seeds;
}

namespace cs = game::character::cs;
using game::character::CharacterStat;

using game::constants::kMinBasicStat;
// Set skills the worn sets grant at once, and a sync's adds and removes
constexpr size_t kMaxSetItemSkills = 64;
constexpr size_t kMaxSetItemSkillChanges = 128;
// Decent records one sync adds or takes back
constexpr size_t kMaxDecentSkillChanges = 32;
// OnChangeSkillRecordResult 0x16FF570 removes a record below level 0
constexpr int32_t kRemovedSkillRecordLevel = -1;
// No StringPool 9110 / 9111 chat line for a set skill (0x16FF570 byte 1)
constexpr bool kShowSetItemSkillChatLog = false;
// The lowest max HP or MP a character keeps
constexpr int32_t kMinMaxHpMp = 1;
// CWvsContext::SendAbilityUpRequest 0x16DA1F0 stats AP can go into
constexpr uint64_t kAbilityUpFlags =
    cs::kStr | cs::kDex | cs::kInt | cs::kLuk | cs::kMhp | cs::kMmp;
// StatChanged fields BasicStat::SetFrom 0xD22540 reads
constexpr uint64_t kValidateStatFlags =
    cs::kLev | cs::kJob | cs::kStr | cs::kDex | cs::kInt | cs::kLuk | cs::kMhp |
    cs::kMmp | cs::kPop | cs::kCharismaExp | cs::kInsightExp | cs::kWillExp |
    cs::kCraftExp | cs::kSenseExp | cs::kCharmExp;
int16_t* BasicStat(CharacterStat& stat, const uint64_t flag) {
  switch (flag) {
    case cs::kStr:
      return &stat.str;
    case cs::kDex:
      return &stat.dex;
    case cs::kInt:
      return &stat.int_;
    case cs::kLuk:
      return &stat.luk;
    default:
      return nullptr;
  }
}

// GetIdealStatUp 0xD217D0 gives every AP to STR, and DEX takes what STR cannot
uint64_t SpendApStrThenDex(CharacterStat& stat) {
  uint64_t flags = 0;
  for (const uint64_t flag : {cs::kStr, cs::kDex}) {
    int16_t& value = *BasicStat(stat, flag);
    const int32_t added = std::min<int32_t>(
        stat.ap, std::max<int32_t>(game::constants::kMaxBasicStat - value, 0));
    if (added > 0) {
      value = static_cast<int16_t>(value + added);
      stat.ap = static_cast<int16_t>(stat.ap - added);
      flags |= flag;
    }
  }
  return flags == 0 ? 0 : flags | cs::kAp;
}

// Each AP goes to the lowest of `stats` below the cap, ties to the first
uint64_t SpendApOnLowestStat(CharacterStat& stat, const uint64_t stats) {
  uint64_t flags = 0;
  while (stat.ap > 0) {
    int16_t* lowest = nullptr;
    uint64_t lowest_flag = 0;
    for (const uint64_t flag : {cs::kStr, cs::kDex, cs::kInt, cs::kLuk}) {
      int16_t* const value = BasicStat(stat, flag);
      if ((stats & flag) != 0 && *value < game::constants::kMaxBasicStat &&
          (lowest == nullptr || *value < *lowest)) {
        lowest = value;
        lowest_flag = flag;
      }
    }
    if (lowest == nullptr) {
      break;
    }
    ++*lowest;
    --stat.ap;
    flags |= lowest_flag;
  }
  return flags == 0 ? 0 : flags | cs::kAp;
}

// CStage::OnSetField 0xCF6E09 reads Empress's Prayer's remain in minutes
constexpr int32_t kEmpressPrayerRemainSeconds = 60;

// The seconds one unit of a mSkillCooltime remain stands for
int32_t SkillCooltimeRemainUnit(const int32_t skill_id) {
  return skill_id == game::skill::SkillIdValue(
                         game::skill::SkillId::kNoblesseEmpressPrayer)
             ? kEmpressPrayerRemainSeconds
             : 1;
}

net::packets::wvs_context::StatChangedExtra ExclRequestAnswer() {
  return {.excl_request_sent = true,
          .secondary_stat_changed_point = std::nullopt,
          .battle_recovery_info = std::nullopt};
}

// CUser::TryDoingRush 0x142A2EB sends this as 51100006's level
constexpr uint8_t kRadiantDriverRushLevel = 1;

}  // namespace

User::User(std::shared_ptr<net::ClientSocket> socket, const uint64_t session,
           account::Account account,
           std::unique_ptr<game::character::CharacterData> character_data,
           KeyMappedData key_mapped, game::stat::TemporaryStats temporary_stats,
           const UserState state)
    : socket_(std::move(socket)),
      session_(session),
      character_id_(character_data->id()),
      account_(std::move(account)),
      character_data_(std::move(character_data)),
      key_mapped_(std::move(key_mapped)),
      temporary_stats_(std::move(temporary_stats)),
      farm_potential_time_(util::NowUnixMillis()),
      state_(state),
      damage_seeds_(MakeDamageSeeds()) {
  damage_replay_.Seed(damage_seeds_);
  mob_hit_replay_.Seed(damage_seeds_);
  summoned_damage_replay_.Seed(damage_seeds_);
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  last_snapshot_at_ = now;
  if (state_ != UserState::kInCashShop && temporary_stats_.HasExpired(now)) {
    skill_events_.Rebuild(*character_data_, temporary_stats_, skill_values_);
    pending_temporary_stat_expiry_ =
        std::make_unique<PendingTemporaryStatExpiry>(
            game::skill::TemporaryStatEndWatch(skill_events_, temporary_stats_),
            game::stat::CharacterTemporaryStatFlag{});
    pending_temporary_stat_expiry_->flag = temporary_stats_.ResetExpired(now);
    if (pending_temporary_stat_expiry_->flag.IsEmpty()) {
      pending_temporary_stat_expiry_.reset();
    }
  }
  LoadSkillCooltimes(now);
  const auto& stat = character_data_->character_stat();
  const int32_t original =
      game::skill::GetLinkedRaceEffectSkillForJob(stat.job, stat.sub_job);
  const uint16_t teaching_quest =
      game::skill::GetLinkSkillTeachingQuest(original);
  if (teaching_quest != 0 && character_data_->RemoveQuest(teaching_quest)) {
    MarkDirty();
  }
  RefreshOriginalLinkedSkill();
  GrantNebuliteFusionSkill();
  DropUnusedBeastTamerLayouts();
  // CFuncKeyMappedMan::OnInit 0x8BB230 ends in ApplyBeastTamerLayout 0x8BB1B0
  if (key_mapped_.func_key_mapped_man.beast_tamer_func_key_mapped.allocated()) {
    key_mapped_.func_key_mapped_man.ApplyBeastTamerLayout(
        std::to_underlying(game::skill::GetBeastTamerMode(temporary_stats_)));
  }
  if (AutoAssignBeginnerAp() != 0) {
    MarkDirty();
  }
  RecalcStats();
  std::ignore = ClampHpMpToMax();
}

// CFuncKeyMappedMan::OnInit 0x8BB230 reads the 5 layouts for a Beast Tamer
void User::DropUnusedBeastTamerLayouts() {
  if (!game::job::IsBeastTamerJob(character_data_->character_stat().job)) {
    key_mapped_.func_key_mapped_man.beast_tamer_func_key_mapped.Release();
  }
}

void User::OnEnterField(game::field::Field& field, const uint32_t field_id,
                        const FieldPosition& position) {
  ClearFreshMobStatuses();
  field_ = &field;
  position_ = position;
  AdvanceFieldKey();
  last_shared_field_ = field_id;
  state_ = UserState::kInField;
  death_count_ui_ = {};
  // Every field builds a new CUserLocal, whose ctor reads the farm list again
  farm_potential_time_ = util::NowUnixMillis();
  // The CUserLocal ctor 0x152FB97 clears +0xBC38
  final_attack_source_skill_ = 0;
  // The new CUserLocal has an empty CMicroBuff and no force atoms
  micro_buff_count_ = 0;
  pending_dodge_ready_.reset();
  force_atom_permits_.Clear();
  force_atom_rewards_.Clear();
  non_target_atoms_.Clear();
  explosion_tickets_.Clear();
  held_area_dots_.Clear();
  attack_origin_.reset();
  // The new CUserLocal starts with +0xD40C and +0xD408 clear
  ex_jablin_granted_ = false;
  // The new CUser has no dragon until its class sends one, and no glide
  companion_.reset();
  // Its CSkillPet ZMap is empty until LP 526
  skill_pet_.reset();
  // CUser+0x8DB4 is empty until LP 502
  android_.reset();
  remote_state_.evan_dragon_glide_riding = 0;
  // CUser::CUser 0x147D67E turns the soul effect on for every new CUser
  remote_state_.soul_effect = true;
  // CUserLocal::Init 0x152E232 drops the board in a personalShop field
  if (field.field_template().personal_shop() != 0) {
    remote_state_.ad_board.clear();
  }
  damage_replay_.set_next_attack_critical(false);
  // CField::Init reruns ValidateStat, and item options depend on the field
  const util::ScopedFlag entering(entering_field_);
  // A first SetField of the session carries the aura, a later one does not
  RefreshCoreAura(character_data_sent_);
  RecalcStats(game::stat::StatLayer::kPassiveSkill);
  game::field::OnTheSeedArrival(*this, static_cast<int32_t>(field_id),
                                std::chrono::steady_clock::now());
}

void User::OnLeaveField() {
  ClearGrenades();
  field_ = nullptr;
  pending_onekill_.reset();
  lapidification_.reset();
  user_bomb_.reset();
  // UserLeaveField removes the remote user and its trail with it
  remote_state_.flashfire.reset();
  // The ids belong to this field's mobs, and the client keeps its set
  if (temporary_stats_.IsSet(
          game::stat::CharacterTemporaryStat::kMobZoneState)) {
    SendTemporaryStatReset(temporary_stats_.ResetStat(
        game::stat::CharacterTemporaryStat::kMobZoneState));
  }
  remote_state_.field_seat_id = kNoFieldSeat;
  remote_state_.portable_chair_id = 0;
  remote_state_.portable_chair_msg.clear();
  remote_state_.chair_rand_effect = 0;
  npc_dialog_ = std::monostate{};
  ReleaseIdleTrunk();
  // A withdraw-all in flight keeps it, so the goods cannot be taken twice
  if (store_bank_ && !store_bank_->get_all_in_flight) {
    store_bank_.reset();
  }
  keydown_hold_.reset();
  repeat_skill_.reset();
  serial_attack_.reset();
  bonus_attack_count_ = 0;
  moving_shoot_prepare_skill_.reset();
  shot_body_permit_.reset();
  reserved_transfer_.reset();
  ReleaseDirectionModes();
  ResetForcedStat();
  // A rune attack never follows the user to another field
  character_data_->set_liberated_rune_skill_id(0);
  rune_stone_use_.attack_until = {};
  state_ = UserState::kInTransit;
}

namespace {

// CAnimationDisplayer::RESERVEDINFO::Update 0x528D30 case 2 sends CP 85
// with the entry's field once its start passes
constexpr int32_t kReservedInfoTransferField = 2;
// The packet's rX / rY, copied into RESERVEDINFO +40 / +44
constexpr int32_t kReservedEffectRx = 0;
constexpr int32_t kReservedEffectRy = 0;

struct ReservedScene {
  std::optional<int32_t> transfer_field;
  int32_t transfer_start_ms = 0;
};

// Effect_Reserved 0x50F280 reads the numbered children of the scene
std::optional<ReservedScene> FindReservedScene(const std::string_view scene) {
  const size_t slash = scene.find('/');
  if (slash == std::string_view::npos) {
    return std::nullopt;
  }
  const std::string package_name = std::string(scene.substr(0, slash)) + ".wz";
  const wz::WzPackage* package = wz::GameData::Get().package(package_name);
  if (package == nullptr) {
    return std::nullopt;
  }
  const wz::WzProperty node = package->root().Resolve(scene.substr(slash + 1));
  if (!node) {
    return std::nullopt;
  }
  ReservedScene result;
  for (const wz::WzProperty entry : node) {
    if (entry.GetInt("type", -1) == kReservedInfoTransferField) {
      result.transfer_field = entry.GetInt("field", 0);
      result.transfer_start_ms = entry.GetInt("start", 0);
    }
  }
  return result;
}

}  // namespace

void User::SetDirectionMode(const bool set, const int32_t delay_ms) {
  direction_state_.direction_mode = set;
  socket_->SendPacket(net::packets::user::SetDirectionMode(set, delay_ms));
}

void User::SetInGameDirectionMode(const bool set,
                                  const InGameDirectionFrame& frame) {
  std::optional<InGameDirection>& scene = direction_state_.in_game_direction;
  const bool exclusive_held =
      scene && std::chrono::steady_clock::now() < scene->exclusive_until;
  if (set) {
    if (!scene) {
      scene.emplace();
    }
  } else {
    scene.reset();
  }
  direction_state_.visited_nodes.reset();
  socket_->SendPacket(net::packets::user::SetInGameDirectionMode(set, frame));
  // CInGameDirectionEvent::Update 0x8F7990 never answers while the mode is off
  if (!set && exclusive_held) {
    socket_->SendPacket(net::packets::wvs_context::SetExclRequestSent());
  }
}

bool User::SetForcedFlip(const InGameForcedFlip flip) {
  if (!direction_state_.in_game_direction) {
    return false;
  }
  direction_state_.in_game_direction->forced_flip = flip;
  socket_->SendPacket(net::packets::user::InGameDirectionEventForcedFlip(flip));
  return true;
}

bool User::SendInGameDirectionEvent(const net::OutPacket& packet) {
  if (!direction_state_.in_game_direction) {
    return false;
  }
  socket_->SendPacket(packet);
  return true;
}

void User::SetStandAloneMode(const bool on) {
  direction_state_.stand_alone = on;
  socket_->SendPacket(net::packets::user::SetStandAloneMode(on));
}

void User::ReleaseDirectionModes() {
  if (direction_state_.pending_node) {
    socket_->SendPacket(net::packets::user::InCurNodeEventEnd());
  }
  if (const std::optional<InGameDirection>& scene =
          direction_state_.in_game_direction) {
    if (scene->camera_moved) {
      socket_->SendPacket(net::packets::user::InGameDirectionCameraOnUser());
    }
    if (scene->forced_flip != InGameForcedFlip::kNone) {
      SetForcedFlip(InGameForcedFlip::kNone);
    }
    SetInGameDirectionMode(false);
  }
  direction_state_.ResetNodes();
  if (direction_state_.direction_mode) {
    SetDirectionMode(false, 0);
  }
  if (direction_state_.stand_alone) {
    SetStandAloneMode(false);
  }
}

void User::SetForcedStat(const game::stat::ForcedStat& stat) {
  forced_stat_ = stat;
  RecalcStats(game::stat::StatLayer::kBasic);
  socket_->SendPacket(net::packets::wvs_context::ForcedStatSet(forced_stat_));
}

void User::ResetForcedStat() {
  if (!forced_stat_.IsForced()) {
    return;
  }
  forced_stat_ = {};
  RecalcStats(game::stat::StatLayer::kBasic);
  socket_->SendPacket(net::packets::wvs_context::ForcedStatReset());
}

void User::HireTutor(const bool hire) {
  tutor_hired_ = hire;
  socket_->SendPacket(net::packets::user::UserHireTutor(hire));
}

void User::TutorHint(const int32_t hint, const int32_t duration_ms) {
  if (!tutor_hired_) {
    HireTutor(true);
  }
  socket_->SendPacket(net::packets::user::UserTutorHint(hint, duration_ms));
}

void User::TutorSay(const std::string_view text, const int32_t width,
                    const int32_t duration_ms) {
  if (!tutor_hired_) {
    HireTutor(true);
  }
  socket_->SendPacket(
      net::packets::user::UserTutorSay(text, width, duration_ms));
}

bool User::ShowReservedEffect(const std::string_view scene,
                              const std::chrono::steady_clock::time_point now,
                              const bool screen_coord) {
  const std::optional<ReservedScene> found = FindReservedScene(scene);
  if (!found) {
    return false;
  }
  reserved_transfer_.reset();
  if (found->transfer_field) {
    reserved_transfer_ = ReservedTransfer{
        .field_id = *found->transfer_field,
        .not_before = now +
                      std::chrono::milliseconds(found->transfer_start_ms) -
                      game::field::kReservedTransferSlack};
  }
  socket_->SendPacket(net::packets::user::UserEffectLocalReserved(
      screen_coord, kReservedEffectRx, kReservedEffectRy, scene));
  return true;
}

bool User::TakeReservedTransfer(
    const int32_t field_id, const std::chrono::steady_clock::time_point now) {
  if (!reserved_transfer_ || reserved_transfer_->field_id != field_id ||
      now < reserved_transfer_->not_before) {
    return false;
  }
  reserved_transfer_.reset();
  return true;
}

// A new key per SetField, skipping 0. The counter itself is inferred
void User::AdvanceFieldKey() {
  shop_scanner_ = {};
  ++field_key_;
  if (field_key_ == 0) {
    field_key_ = 1;
  }
}

CharacterSnapshot User::SnapshotCharacterData(
    const std::chrono::steady_clock::time_point now) {
  assert(character_data_ != nullptr);
  last_snapshot_at_ = now;
  const uint64_t save_seq = character_data_->TakeSaveSeq();
  auto copy =
      std::make_unique<game::character::CharacterData>(*character_data_);
  StoreSkillCooltimesTo(copy->mutable_records().skill_cooltimes, now);
  std::vector<db::CashCharge> cash_charges;
  if (state_ == UserState::kInField &&
      server::GetServerSettings().mob_maple_points_enabled) {
    int64_t next_request_id = 0;
    if (account_.open_cash_charge_amount() != 0) {
      next_request_id = TakeSerialNumber().value_or(0);
      if (next_request_id == 0) {
        MarkDirty();
      }
    }
    cash_charges = account_.SnapshotCashCharges(next_request_id);
  } else {
    cash_charges = account_.SealCashCharges();
  }
  return CharacterSnapshot{.character = std::move(copy),
                           .key_mapped = key_mapped_,
                           .save_seq = save_seq,
                           .trunk = SnapshotDirtyTrunk(),
                           .cash_charges = std::move(cash_charges)};
}

std::optional<world::trunk::TrunkSnapshot> User::SnapshotDirtyTrunk() {
  if (trunk_save_ == TrunkSaveState::kSaved || trunk_ == nullptr) {
    return std::nullopt;
  }
  return trunk_->Snapshot();
}

std::unique_ptr<game::character::CharacterData> User::ReleaseCharacterData() {
  if (character_data_ != nullptr) {
    StoreSkillCooltimes(std::chrono::steady_clock::now());
  }
  return std::move(character_data_);
}

bool User::CanIncMoney(const int64_t delta) const {
  const int64_t money = character_data_->character_stat().money;
  return delta != 0 && delta >= -money &&
         delta <= game::constants::kMaxMoney - money;
}

bool User::IncMaplePoint(const int32_t amount, const bool show_message) {
  const int64_t target =
      std::clamp<int64_t>(int64_t{account_.maple_point()} + amount, 0,
                          std::numeric_limits<int32_t>::max());
  const auto applied = static_cast<int32_t>(target - account_.maple_point());
  if (applied == 0) {
    return false;
  }
  int64_t request_id = 0;
  if (!account_.has_open_cash_charge()) {
    const std::optional<int64_t> sn = TakeSerialNumber();
    if (!sn) {
      return false;
    }
    request_id = *sn;
  }
  account_.AddMaplePoint(applied, request_id);
  MarkDirty();
  socket_->SendPacket(
      net::packets::wvs_context::SetMaplePoint(account_.maple_point()));
  if (show_message && applied > 0) {
    socket_->SendPacket(net::packets::wvs_context::ScriptProgressMessage(
        std::format("You have gained {} NX.", applied)));
  }
  return true;
}

void User::SetCashBalance(const db::CashBalance& balance) {
  account_.set_cash_balance(balance);
  socket_->SendPacket(
      net::packets::wvs_context::SetMaplePoint(account_.maple_point()));
}

bool User::IncMoney(const int64_t delta, const bool show_message) {
  if (!CanIncMoney(delta)) {
    return false;
  }
  CharacterStat& stat = character_data_->mutable_character_stat();
  const int64_t money = stat.money + delta;
  stat.money = money;
  MarkDirty();
  if (show_message) {
    socket_->SendPacket(
        net::packets::message::IncMoney(util::ClampToInt32(delta)));
  }
  SendStatChanged(cs::kMoney);
  return true;
}

uint64_t User::OnLevelUp() {
  CharacterStat& stat = character_data_->mutable_character_stat();
  const game::character::LevelUpGain gain =
      game::character::GetLevelUpGain(stat.job);
  ++stat.level;
  uint64_t flags = cs::kLev;
  if (gain.ap != 0) {
    stat.ap = static_cast<int16_t>(std::min<int32_t>(
        stat.ap + gain.ap, std::numeric_limits<int16_t>::max()));
    flags |= cs::kAp;
  }
  const game::character::LevelUpSp sp =
      game::character::GetLevelUpSp(stat.job, stat.sub_job, stat.level);
  if (sp.sp != 0 && game::character::IncSp(stat, sp.book, sp.sp)) {
    flags |= cs::kSp;
  }
  if (sp.sp != 0 && sp.split_book != 0 &&
      game::character::IncSp(stat, sp.split_book, sp.sp)) {
    flags |= cs::kSp;
  }
  if (gain.max_hp != 0) {
    stat.max_hp =
        std::min(stat.max_hp + gain.max_hp, game::constants::kMaxHpMp);
    flags |= cs::kMhp;
  }
  if (gain.max_mp != 0) {
    stat.max_mp =
        std::min(stat.max_mp + gain.max_mp, game::constants::kMaxHpMp);
    flags |= cs::kMmp;
  }
  return flags | AutoAssignBeginnerAp();
}

// CWvsContext::OnStatChanged 0x170E844 reruns UpdatePassiveSkillData
void User::RecalcStatsForLevelChange(const uint8_t old_level) {
  const CharacterStat& stat = character_data_->character_stat();
  if ((old_level < game::skill::kLinkSkillTeachingLevel) !=
      (stat.level < game::skill::kLinkSkillTeachingLevel)) {
    RefreshOriginalLinkedSkill();
  }
  const bool tier_changed =
      game::skill::GetLinkedSkillLevelup(stat.job, stat.sub_job, old_level) !=
      game::skill::GetLinkedSkillLevelup(stat.job, stat.sub_job, stat.level);
  RecalcStats(tier_changed ? game::stat::StatLayer::kPassiveSkill
                           : game::stat::StatLayer::kBasic);
  RefreshCoreAura(character_data_sent_);
}

void User::RefreshCoreAura(const bool send) {
  util::Rng* rng = field_ != nullptr ? field_->rng() : nullptr;
  if (rng == nullptr || character_data_ == nullptr) {
    return;
  }
  const std::optional<game::character::CoreAura> refreshed =
      game::character::PlanCoreAuraRefresh(
          character_data_->ex().core_aura,
          character_data_->character_stat().level,
          game::character::HasCoreAuraSkill(*character_data_),
          util::NowUnixMillis(), *rng);
  if (!refreshed) {
    return;
  }
  util::LogInfo("[Item] {} Core Aura refreshed to rank {}", character_id_,
                refreshed->level);
  SetCoreAura(*refreshed, send);
}

void User::SetCoreAura(const game::character::CoreAura& aura, const bool send) {
  character_data_->mutable_ex().core_aura = aura;
  RecalcStats(game::stat::StatLayer::kBasic);
  MarkDirty();
  if (send) {
    socket_->SendPacket(
        net::packets::wvs_context::BohabManagerCharacterDataResult(
            *character_data_));
  }
}

void User::OnJettCoreRequest(const game::character::JettCoreRequest kind,
                             const uint32_t slot) {
  using game::character::JettCoreRequest;
  using game::inventory::InventoryType;
  const auto refuse = [&](const std::string_view why) {
    util::LogWarn("[Item] {} Core Aura request {} at slot {} refused: {}",
                  character_id_, std::to_underlying(kind), slot, why);
    socket_->SendPacket(
        net::packets::wvs_context::BohabManagerCharacterDataFailed());
  };
  util::Rng* rng = field_ != nullptr ? field_->rng() : nullptr;
  if (rng == nullptr || dead()) {
    refuse("not alive in a field");
    return;
  }
  const auto in_group = [kind](const int32_t id) {
    switch (kind) {
      case JettCoreRequest::kReconfigure:
        return game::item::IsJettCoreDustItem(id);
      case JettCoreRequest::kSolidify:
        return game::item::IsJettCoreSolidifierItem(id);
      case JettCoreRequest::kRotate:
        return game::item::IsJettCoreShifterItem(id);
    }
    return false;
  };
  // The u32 names no tab: a dust may be a Use item or a cash one
  std::optional<InventoryType> tab;
  int32_t item_id = 0;
  bool ambiguous = false;
  for (const InventoryType type :
       {InventoryType::kConsume, InventoryType::kCash}) {
    const game::inventory::Inventory& inventory =
        character_data_->inventory(type);
    if (slot < 1 || slot > inventory.slot_count()) {
      continue;
    }
    const game::inventory::InventoryItem* held =
        inventory.Find(static_cast<int16_t>(slot));
    if (held != nullptr && in_group(game::item::Base(held->item).item_id)) {
      ambiguous = tab.has_value();
      tab = type;
      item_id = game::item::Base(held->item).item_id;
    }
  }
  if (ambiguous) {
    refuse("an item of the request's group at the slot in both tabs");
    return;
  }
  const wz::ItemTemplate* item =
      tab ? wz::ItemInfo::Get().GetItem(item_id) : nullptr;
  if (!tab || item == nullptr) {
    refuse("no item of the request's group at the slot");
    return;
  }
  const CharacterStat& stat = character_data_->character_stat();
  if (!game::character::HasCoreAuraSkill(*character_data_)) {
    refuse("no Core Aura skill");
    return;
  }
  // The three senders from 0x16BC44C check the job the same way
  if (!game::job::IsJobLine(stat.job, game::job::Job::kJett2) &&
      stat.job != game::job::JobId(game::job::Job::kJett)) {
    refuse("not a Jett");
    return;
  }
  const int64_t now = util::NowUnixMillis();
  const std::optional<game::character::CoreAura> refreshed =
      game::character::PlanCoreAuraRefresh(character_data_->ex().core_aura,
                                           stat.level, true, now, *rng);
  const game::character::CoreAura current =
      refreshed ? *refreshed : character_data_->ex().core_aura;
  std::expected<game::character::CoreAura, game::character::CoreAuraError>
      planned = std::unexpected(game::character::CoreAuraError::kNoAura);
  switch (kind) {
    case JettCoreRequest::kReconfigure:
      planned = game::character::PlanCoreAuraReconfigure(
          current, stat.level,
          game::character::IsJettFullCoreWorn(*character_data_),
          {.grade = item->shared_stat_cost_grade(),
           .level_variation = item->level_variation()},
          now, *rng);
      break;
    case JettCoreRequest::kSolidify:
      planned = game::character::PlanCoreAuraSolidify(
          current,
          {.add_seconds = item->add_time(),
           .max_days = item->max_days(),
           .extend_limit = item->extend_limit() != 0},
          now);
      break;
    case JettCoreRequest::kRotate:
      planned = game::character::PlanCoreAuraRotate(current);
      break;
  }
  if (!planned) {
    if (refreshed) {
      util::LogWarn("[Item] {} Core Aura item {} refused after a refresh: {}",
                    character_id_, item_id,
                    game::character::CoreAuraErrorName(planned.error()));
      SetCoreAura(*refreshed, true);
      return;
    }
    refuse(game::character::CoreAuraErrorName(planned.error()));
    return;
  }
  const std::expected<game::inventory::InventoryChange,
                      game::inventory::InventoryError>
      used = game::inventory::PlanUse(
          *character_data_, *tab, static_cast<int16_t>(slot), item_id, 1, now);
  if (!used) {
    refuse("the item cannot be used");
    return;
  }
  ApplyInventoryChange(*used, false);
  util::LogInfo(
      "[Item] {} Core Aura item {}: rank {}, PAD {} DEX {} LUK {} MAD {} INT "
      "{} STR {} of {}",
      character_id_, item_id, planned->level, planned->pad, planned->dex,
      planned->luk, planned->mad, planned->int_, planned->str,
      planned->stat_max);
  SetCoreAura(*planned, true);
}

uint64_t User::AutoAssignBeginnerAp() const {
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (stat.ap <= 0) {
    return 0;
  }
  switch (game::character::GetBeginnerApRule(stat.job, stat.level)) {
    case game::character::BeginnerApRule::kNone:
      return 0;
    case game::character::BeginnerApRule::kStrThenDex:
      return SpendApStrThenDex(stat);
    case game::character::BeginnerApRule::kLowestMainStat:
      return SpendApOnLowestStat(
          stat, game::character::GetBeginnerMainStats(stat.job));
  }
  return 0;
}

uint64_t User::ClampHpMpToMax() {
  CharacterStat& stat = character_data_->mutable_character_stat();
  uint64_t flags = 0;
  const int32_t max_hp = std::max(basic_stat_.mhp, kMinMaxHpMp);
  if (stat.hp > max_hp) {
    stat.hp = max_hp;
    flags |= cs::kHp;
  }
  const int32_t max_mp = std::max(basic_stat_.mmp, 0);
  if (stat.mp > max_mp) {
    stat.mp = max_mp;
    flags |= cs::kMp;
  }
  if (flags != 0) {
    MarkDirty();
  }
  return flags;
}

bool User::IncExp(const int64_t delta, const bool show_message) {
  if (!show_message) {
    return IncExp(delta, std::optional<net::packets::message::IncExpMessage>{});
  }
  return IncExp(delta, net::packets::message::IncExpMessage{.is_last_hit = true,
                                                            .inc_exp = 0});
}

bool User::IncExp(const int64_t delta,
                  const net::packets::message::IncExpMessage& message) {
  return IncExp(delta, std::optional(message));
}

bool User::GainMobExp(const int64_t share, const int64_t party_bonus,
                      const bool is_last_hit) {
  game::reward::UserRewardBonus reward_bonus = game::reward::GetUserRewardBonus(
      temporary_stats_, passive_skill_data_, secondary_stat_);
  reward_bonus.item_exp_r =
      exp_coupon_.BonusRate(*character_data_, util::NowUnixMillis());
  const game::reward::ExpBonus bonus =
      game::reward::GetExpBonus(share, reward_bonus);
  const int32_t party_bonus_exp = util::ClampToInt32(party_bonus);
  const int64_t gain = share + party_bonus_exp + bonus.Total();
  // Worn growth items share the kill's EXP, as the dungeon result shares its
  if (util::Rng* rng = field_ != nullptr ? field_->rng() : nullptr) {
    GainEquipExp(gain, *rng);
  }
  return IncExp(gain, net::packets::message::IncExpMessage{
                          .is_last_hit = is_last_hit,
                          .inc_exp = 0,
                          .on_quest = false,
                          .quest_bonus_rate = 0,
                          .quest_bonus_remain_count = 0,
                          .party_bonus_exp = party_bonus_exp,
                          .potion_bonus_exp = bonus.potion,
                          .passive_bonus_exp = bonus.passive,
                          .buff_bonus_exp = bonus.buff,
                          .item_bonus_exp = bonus.item,
                          .item_option_bonus_exp = bonus.item_option});
}

bool User::IncHonorExp(const int32_t delta) {
  namespace constants = game::constants;
  if (delta == 0) {
    return false;
  }
  game::character::CharacterDataEx& ex = character_data_->mutable_ex();
  const int64_t highest = std::numeric_limits<int32_t>::max();
  ex.honor_exp = static_cast<int32_t>(
      std::clamp(int64_t{ex.honor_exp} + delta, int64_t{0}, highest));
  int32_t levels = 0;
  if (delta > 0) {
    ex.honor_exp_earned = static_cast<int32_t>(
        std::min(int64_t{ex.honor_exp_earned} + delta, highest));
    const int32_t honor_level =
        ex.honor_exp_earned / constants::kHonorExpPerHonorLevel;
    if (honor_level > ex.honor_level) {
      levels = honor_level - ex.honor_level;
      ex.honor_level = honor_level;
    }
  }
  MarkDirty();
  socket_->SendPacket(
      net::packets::wvs_context::CharacterHonorExp(ex.honor_exp));
  if (levels > 0) {
    util::LogInfo("[InnerAbility] {} reached Honor Level {}", character_id_,
                  ex.honor_level);
    GiveHonorLevelCirculators(levels);
  }
  return true;
}

void User::GainMobHonorExp(const int32_t mob_level, const bool boss) {
  namespace constants = game::constants;
  const int32_t level = character_data_->character_stat().level;
  if (!boss && mob_level + constants::kHonorExpMobLevelGap < level) {
    return;
  }
  static_cast<void>(IncHonorExp(boss ? constants::kHonorExpPerBossKill
                                     : constants::kHonorExpPerMobKill));
}

void User::GiveHonorLevelCirculators(const int32_t count) {
  namespace constants = game::constants;
  using net::packets::wvs_context::CharacterHonorGiftType;
  const wz::ItemTemplate* item =
      wz::ItemInfo::Get().GetItem(constants::kHonorLevelCirculatorItemId);
  const int32_t given =
      item != nullptr ? std::min(count, game::item::GetSlotMax(*item)) : 1;
  const ItemDelta gift{.item_id = constants::kHonorLevelCirculatorItemId,
                       .count = given};
  if (ExchangeItems(std::span(&gift, 1), 0, false)) {
    SetQuestRecord(constants::kUnclaimedCirculatorQuestRecord,
                   constants::kUnclaimedCirculatorValue);
    socket_->SendPacket(net::packets::wvs_context::CharacterHonorGift(
        CharacterHonorGiftType::kUseTabFull, given));
    return;
  }
  socket_->SendPacket(net::packets::wvs_context::CharacterHonorGift(
      CharacterHonorGiftType::kReceived, given));
}

void User::GainEquipExp(const int64_t exp, util::Rng& rng) {
  using game::inventory::InventoryOperationType;
  using game::inventory::InventoryType;
  if (exp <= 0) {
    return;
  }
  game::inventory::Inventory& equips =
      character_data_->mutable_inventory(InventoryType::kEquip);
  std::array<int16_t, game::stat::kMaxStatBodyPart> positions{};
  size_t count = 0;
  equips.ForEachItem([&](const game::inventory::InventoryItem& slot) {
    const auto* equip = std::get_if<game::item::ItemSlotEquip>(&slot.item);
    if (slot.position < 0 && slot.position >= -game::stat::kMaxStatBodyPart &&
        equip != nullptr && game::item::IsGrowthItem(*equip) &&
        count < positions.size()) {
      positions.at(count++) = slot.position;
    }
  });
  game::inventory::InventoryChange change;
  bool leveled = false;
  for (const int16_t position : std::span(positions).first(count)) {
    const game::inventory::InventoryItem* found = equips.Find(position);
    if (found == nullptr) {
      continue;
    }
    game::inventory::InventoryItem updated = *found;
    auto& equip = std::get<game::item::ItemSlotEquip>(updated.item);
    // An item made before growth was built has level 0, which no level holds
    const bool repaired = equip.item.level == 0;
    if (repaired) {
      game::item::InitGrowth(equip, rng);
    }
    const wz::GrowthLevelInfo* level = game::item::GetLevelInfo(equip);
    const int64_t gain = level != nullptr ? game::item::GetItemExpGain(
                                                level->exp_rate, exp,
                                                static_cast<int32_t>(count))
                                          : 0;
    const game::item::ItemGrowthResult result =
        game::item::AddItemExp(equip, gain, rng);
    if (result == game::item::ItemGrowthResult::kNone && !repaired) {
      continue;
    }
    const bool refresh =
        repaired || result == game::item::ItemGrowthResult::kLevelUp;
    leveled = leveled || result == game::item::ItemGrowthResult::kLevelUp;
    const game::inventory::InventoryOperation operation{
        .type = refresh ? InventoryOperationType::kAdd
                        : InventoryOperationType::kItemExp,
        .tab = InventoryType::kEquip,
        .position = position,
        .value = refresh ? 1 : equip.item.exp,
        .item_id = equip.base.item_id,
        .date_expire = equip.base.date_expire};
    equips.Put(std::move(updated));
    if (!change.Push(operation)) {
      break;
    }
  }
  if (change.empty()) {
    return;
  }
  MarkDirty();
  socket_->SendPacket(net::packets::wvs_context::InventoryOperation(
      change, *character_data_, false));
  if (!leveled) {
    return;
  }
  socket_->SendPacket(net::packets::user::UserEffectLocal(
      net::packets::user::UserEffectType::kItemLevelUp));
  if (field_ != nullptr) {
    field_->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemote(
            character_id_, net::packets::user::UserEffectType::kItemLevelUp),
        this);
  }
  // LP 42 ends in ValidateStat 0x16A2CF0, which reads the new item stats
  RecalcStats(game::stat::StatLayer::kBasic);
  if (const uint64_t clamped = ClampHpMpToMax(); clamped != 0) {
    SendStatChanged(clamped);
  }
}

bool User::IncExp(
    const int64_t delta,
    const std::optional<net::packets::message::IncExpMessage>& message) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (delta == 0 || (delta > 0 && stat.level >= game::character::kMaxLevel)) {
    return false;
  }
  int64_t exp = std::numeric_limits<int64_t>::max();
  if (delta < 0 || stat.exp <= std::numeric_limits<int64_t>::max() - delta) {
    exp = std::max<int64_t>(0, stat.exp + delta);
  }
  uint64_t flags = cs::kExp;
  int32_t levels = 0;
  const uint8_t old_level = stat.level;
  while (stat.level < game::character::kMaxLevel) {
    const int64_t next = game::character::GetNextLevelExp(stat.level);
    if (next <= 0 || exp < next) {
      break;
    }
    exp -= next;
    flags |= OnLevelUp();
    ++levels;
  }
  if (stat.level >= game::character::kMaxLevel) {
    exp = 0;
  }
  stat.exp = exp;
  if (levels > 0) {
    RecalcStatsForLevelChange(old_level);
    stat.hp = basic_stat_.mhp;
    stat.mp = basic_stat_.mmp;
    flags |= cs::kHp | cs::kMp;
  }
  MarkDirty();
  if (delta > 0) {
    ReportExpGained(delta);
  }
  if (message && delta > 0) {
    net::packets::message::IncExpMessage shown = *message;
    shown.inc_exp = util::ClampToInt32(delta - shown.bonus_exp());
    socket_->SendPacket(net::packets::message::IncExp(shown));
  }
  SendStatChanged(flags);
  if (levels > 0) {
    socket_->SendPacket(net::packets::user::UserEffectLocal(
        net::packets::user::UserEffectType::kLevelUp));
    if (field_ != nullptr) {
      field_->user_pool().BroadcastCoalesced(
          net::packets::user::UserEffectRemote(
              character_id_, net::packets::user::UserEffectType::kLevelUp),
          this);
    }
  }
  if (levels > 0) {
    PlayAndroidAction(game::constants::AndroidActionSet::kLevelUp);
  }
  if (levels > 0 && world_notifier_ != nullptr) {
    world_notifier_->OnLevelOrJobChanged(*this);
  }
  const int32_t first_level = stat.level - levels;
  for (int32_t level = first_level; level < first_level + levels; ++level) {
    game::job::RunJobEvent(
        *this, game::job::JobEvent::kLevelUp,
        {.level_up = {.old_level = level, .new_level = level + 1},
         .job_changed = {},
         .exp_gained = {}});
  }
  if (delta > 0) {
    game::job::RunJobEvent(
        *this, game::job::JobEvent::kExpGained,
        {.level_up = {},
         .job_changed = {},
         .exp_gained = {.amount = delta, .levels_gained = levels}});
  }
  return true;
}

// A guild counts EXP as commitment, reported in batches
void User::ReportExpGained(const int64_t exp) {
  if (guild_membership_.guild_id == 0) {
    return;
  }
  pending_guild_commitment_ =
      std::min(pending_guild_commitment_ + exp,
               int64_t{game::constants::kGuildMaxDayCommitment});
  const int64_t now = util::NowUnixMillis();
  if (world_notifier_ == nullptr ||
      now - last_guild_commitment_report_ <
          game::constants::kGuildCommitmentFlushMillis) {
    return;
  }
  last_guild_commitment_report_ = now;
  world_notifier_->OnExpGained(*this, TakeGuildCommitment());
}

bool User::IncPop(const int32_t delta, const bool show_message) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  const int64_t pop = int64_t{stat.pop} + delta;
  if (delta == 0 || pop < game::constants::kMinPop ||
      pop > game::constants::kMaxPop) {
    return false;
  }
  stat.pop = static_cast<int32_t>(pop);
  MarkDirty();
  if (show_message) {
    socket_->SendPacket(net::packets::message::IncPop(delta));
  }
  SendStatChanged(cs::kPop);
  return true;
}

void User::IncHp(const int32_t delta, const HpRecoveryKind kind) {
  const bool heal = delta > 0 && !dead();
  const int32_t applied = heal ? UndeadHpDelta(delta, kind) : delta;
  const bool died = ChangeHp(applied);
  if (heal && applied < 0) {
    ShowUndeadHeal(applied);
  }
  if (died) {
    Die(DeathHpSend::kAfterDeathCounted);
  }
}

bool User::ChangeHp(const int32_t delta) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  const int32_t before = stat.hp;
  const auto hp = static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{before} + delta, 0, basic_stat_.mhp));
  if (hp == before) {
    return false;
  }
  stat.hp = hp;
  MarkDirty();
  const bool died = before > 0 && hp == 0;
  if (!died) {
    SendStatChanged(cs::kHp);
  }
  return died;
}

int32_t User::UndeadHpDelta(const int32_t heal,
                            const HpRecoveryKind kind) const {
  const game::stat::TemporaryStatEntry* undead =
      temporary_stats_.Get(game::stat::CharacterTemporaryStat::kUndead);
  if (heal <= 0 || undead == nullptr || undead->value == 0 ||
      !game::mob::IsMobDiseaseActive(
          temporary_stats_, game::stat::CharacterTemporaryStat::kUndead,
          std::chrono::steady_clock::now())) {
    return heal;
  }
  const int64_t n = undead->value;
  int64_t delta = 0;
  if (n < 0) {
    delta = -(int64_t{heal} * -n / util::kPercent);
  } else if (kind == HpRecoveryKind::kHealSkill) {
    delta = -int64_t{heal};
  } else {
    delta =
        heal - (int64_t{heal} * std::min(n, util::kPercent) / util::kPercent);
  }
  const int64_t most_taken =
      std::max<int64_t>(character_data_->character_stat().hp - 1, 0);
  return static_cast<int32_t>(std::max(delta, -most_taken));
}

void User::ShowUndeadHeal(const int32_t delta) {
  util::LogDebug("[User] {} healed while undead: {} HP", character_id_, delta);
  socket_->SendPacket(net::packets::user::UserEffectLocalIncDecHpEx(delta));
  if (field_ != nullptr) {
    field_->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteIncDecHpEx(character_id_, delta),
        this);
  }
}

bool User::IsVampDeath(const std::chrono::steady_clock::time_point now) const {
  return game::mob::IsMobDiseaseActive(
      temporary_stats_, game::stat::CharacterTemporaryStat::kVampDeath, now);
}

void User::IncMp(const int32_t delta) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  const auto mp = static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{stat.mp} + delta, 0, basic_stat_.mmp));
  if (mp == stat.mp) {
    return;
  }
  stat.mp = mp;
  MarkDirty();
  SendStatChanged(cs::kMp);
}

bool User::IncMaxHp(const int32_t delta) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  const int64_t max_hp = int64_t{stat.max_hp} + delta;
  if (delta == 0 || max_hp < kMinMaxHpMp ||
      max_hp > game::constants::kMaxHpMp) {
    return false;
  }
  stat.max_hp = static_cast<int32_t>(max_hp);
  RecalcStats(game::stat::StatLayer::kBasic);
  uint64_t flags = cs::kMhp;
  if (stat.hp > basic_stat_.mhp) {
    stat.hp = basic_stat_.mhp;
    flags |= cs::kHp;
  }
  MarkDirty();
  SendStatChanged(flags);
  return true;
}

void User::SetBaseMaxMp(const int32_t max_mp) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  const int32_t clamped =
      std::clamp<int32_t>(max_mp, kMinMaxHpMp, game::constants::kMaxHpMp);
  if (clamped == stat.max_mp) {
    return;
  }
  stat.max_mp = clamped;
  RecalcStats(game::stat::StatLayer::kBasic);
  uint64_t flags = cs::kMmp;
  if (stat.mp > basic_stat_.mmp) {
    stat.mp = basic_stat_.mmp;
    flags |= cs::kMp;
  }
  MarkDirty();
  SendStatChanged(flags);
}

void User::ApplyClientHpMp(const int32_t hp, const int32_t mp) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  const int32_t old_hp = stat.hp;
  stat.hp = std::clamp<int32_t>(hp, 0, basic_stat_.mhp);
  stat.mp = std::clamp<int32_t>(mp, 0, basic_stat_.mmp);
  MarkDirty();
  if (stat.hp != old_hp) {
    SendPartyHP();
  }
  if (old_hp > 0 && stat.hp == 0) {
    Die(DeathHpSend::kClientAlreadyKnows);
  }
}

void User::SetZeroInfo(const game::character::ZeroInfo& zero_info,
                       const uint16_t send_fields) {
  character_data_->set_zero_info(zero_info);
  MarkDirty();
  if (send_fields != 0) {
    socket_->SendPacket(
        net::packets::wvs_context::ZeroInfo(zero_info, send_fields));
  }
}

bool User::IncWp(const int32_t delta) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  const int64_t wp = int64_t{stat.wp} + delta;
  if (wp < 0 || wp > std::numeric_limits<int32_t>::max()) {
    return false;
  }
  if (delta == 0) {
    return true;
  }
  stat.wp = static_cast<int32_t>(wp);
  MarkDirty();
  socket_->SendPacket(net::packets::wvs_context::ZeroWp(stat.wp));
  return true;
}

bool User::IncMaxMp(const int32_t delta) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  const int64_t max_mp = int64_t{stat.max_mp} + delta;
  if (delta == 0 || max_mp < kMinMaxHpMp ||
      max_mp > game::constants::kMaxHpMp ||
      game::character::IsNoManaJob(stat.job)) {
    return false;
  }
  stat.max_mp = static_cast<int32_t>(max_mp);
  RecalcStats(game::stat::StatLayer::kBasic);
  uint64_t flags = cs::kMmp;
  if (stat.mp > basic_stat_.mmp) {
    stat.mp = basic_stat_.mmp;
    flags |= cs::kMp;
  }
  MarkDirty();
  SendStatChanged(flags);
  return true;
}

bool User::IncAp(const int32_t delta) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  const int64_t ap = int64_t{stat.ap} + delta;
  if (delta == 0 || ap < 0 || ap > std::numeric_limits<int16_t>::max()) {
    return false;
  }
  stat.ap = static_cast<int16_t>(ap);
  MarkDirty();
  SendStatChanged(cs::kAp);
  return true;
}

bool User::IncSp(const int32_t delta, const bool show_message) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (delta == 0 || !game::character::IncSp(
                        stat, game::character::GetSpBook(stat.job), delta)) {
    return false;
  }
  MarkDirty();
  if (show_message && delta > 0) {
    socket_->SendPacket(net::packets::message::IncSp(
        stat.job, static_cast<uint8_t>(std::min<int32_t>(
                      delta, std::numeric_limits<uint8_t>::max()))));
  }
  SendStatChanged(cs::kSp);
  return true;
}

bool User::IncBasicStat(const uint64_t flag, const int32_t delta) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  int16_t* value = BasicStat(stat, flag);
  if (value == nullptr || delta == 0) {
    return false;
  }
  const int64_t next = int64_t{*value} + delta;
  if (next < kMinBasicStat || next > game::constants::kMaxBasicStat) {
    return false;
  }
  *value = static_cast<int16_t>(next);
  MarkDirty();
  SendStatChanged(flag);
  return true;
}

bool User::ResetAp(const uint64_t flag) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  int16_t* target = BasicStat(stat, flag);
  if (target == nullptr) {
    return false;
  }
  int32_t moved = 0;
  uint64_t flags = 0;
  for (const uint64_t other : {cs::kStr, cs::kDex, cs::kInt, cs::kLuk}) {
    const int16_t value = *BasicStat(stat, other);
    if (other != flag && value > kMinBasicStat) {
      moved += value - kMinBasicStat;
      flags |= other;
    }
  }
  if (moved == 0 || *target + moved > game::constants::kMaxBasicStat) {
    return false;
  }
  for (const uint64_t other : {cs::kStr, cs::kDex, cs::kInt, cs::kLuk}) {
    if ((flags & other) != 0) {
      *BasicStat(stat, other) = static_cast<int16_t>(kMinBasicStat);
    }
  }
  *target = static_cast<int16_t>(*target + moved);
  MarkDirty();
  SendStatChanged(flags | flag);
  return true;
}

bool User::SetJob(const int16_t job) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (job == stat.job || job < 0 ||
      wz::StringInfo::Get().jobs().Find(job) == nullptr) {
    return false;
  }
  const int32_t old_job = stat.job;
  stat.job = job;
  DropUnusedBeastTamerLayouts();
  uint64_t flags = cs::kJob;
  if (game::job::IsExtendSpJob(job)) {
    flags |= cs::kSp;
  }
  // Demon Fury is the MP of every Demon Slayer job, kept over an advancement
  const bool keeps_fury =
      game::job::IsDSlayerJob(old_job) && game::job::IsDSlayerJob(job);
  if (game::character::IsNoManaJob(job) && !keeps_fury &&
      (stat.mp != 0 || stat.max_mp != 0)) {
    stat.mp = 0;
    flags |= cs::kMp;
  }
  flags |= GrantJobAdvance(old_job);
  MarkDirty();
  SendStatChanged(flags);
  GrantJobMasterLevels(job);
  RefreshOriginalLinkedSkill();
  if (world_notifier_ != nullptr) {
    world_notifier_->OnLevelOrJobChanged(*this);
  }
  socket_->SendPacket(net::packets::user::UserEffectLocal(
      net::packets::user::UserEffectType::kJobChanged));
  if (field_ != nullptr) {
    field_->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemote(
            character_id_, net::packets::user::UserEffectType::kJobChanged),
        this);
    BroadcastAvatarModified();
  }
  PlayAndroidAction(game::constants::AndroidActionSet::kJob);
  game::job::RunJobEvent(*this, game::job::JobEvent::kJobChanged,
                         {.level_up = {},
                          .job_changed = {.old_job = old_job, .new_job = job},
                          .exp_gained = {}});
  return true;
}

// CUserLocal::DoActiveSkill_OpenFusionDlg 0x15337C0 needs a learned 80001152
void User::GrantNebuliteFusionSkill() {
  const int32_t skill_id =
      game::skill::SkillIdValue(game::skill::SkillId::kCommonNebuliteFusion);
  if (character_data_->GetSkillRecord(skill_id) != nullptr) {
    return;
  }
  character_data_->SetSkillRecord(
      {.skill_id = skill_id,
       .level = game::constants::kNebuliteFusionSkillLevel,
       .master_level = 0,
       .date_expire = 0});
  MarkDirty();
}

void User::RefreshOriginalLinkedSkill(const uint16_t changed_quest) {
  const auto& stat = character_data_->character_stat();
  const int32_t original =
      game::skill::GetLinkedRaceEffectSkillForJob(stat.job, stat.sub_job);
  if (original <= 0 ||
      (changed_quest != 0 &&
       game::skill::GetLinkSkillTeachingQuest(original) != changed_quest)) {
    return;
  }
  if (character_data_->GetSkillRecord(original) == nullptr) {
    character_data_->SetSkillRecord(
        {.skill_id = original,
         .level = game::constants::kLinkedOriginalSkillLevel});
    MarkDirty();
    if (character_data_sent_) {
      RecalcStats();
    }
  }
  if (character_data_sent_) {
    socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
        *character_data_,
        std::span(character_data_->GetSkillRecord(original), 1), false, false));
  }
}

// The client grants no SP or AP on a job change, so the server gives them
uint64_t User::GrantJobAdvance(const int32_t old_job) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  const game::character::JobAdvanceGrants grants =
      game::character::GetJobAdvanceGrants(old_job, stat.job, stat.sub_job,
                                           stat.level);
  uint64_t flags = 0;
  int32_t shown_sp = 0;
  for (const game::character::JobAdvanceGrant& grant : grants.view()) {
    if (grant.sp > 0 && game::character::IncSp(stat, grant.book, grant.sp)) {
      shown_sp += grant.sp;
      flags |= cs::kSp;
    }
    const int32_t ap = int32_t{stat.ap} + grant.ap;
    if (grant.ap > 0 && ap <= std::numeric_limits<int16_t>::max()) {
      stat.ap = static_cast<int16_t>(ap);
      flags |= cs::kAp;
    }
  }
  if (shown_sp > 0) {
    socket_->SendPacket(net::packets::message::IncSp(
        stat.job, static_cast<uint8_t>(std::min<int32_t>(
                      shown_sp, std::numeric_limits<uint8_t>::max()))));
  }
  return flags;
}

// The client sets no master level on a job change, so the server gives them
void User::GrantJobMasterLevels(const int16_t job) {
  std::vector<game::character::SkillRecord> records;
  for (const wz::SkillEntry& skill : wz::SkillInfo::Get().skills()) {
    if (game::skill::GetSkillRoot(skill.skill_id()) != job ||
        skill.master_level() <= 0 || skill.invisible() || skill.hyper() != 0 ||
        !game::job::IsSkillNeedMasterLevel(skill.skill_id())) {
      continue;
    }
    const game::character::SkillRecord* current =
        character_data_->GetSkillRecord(skill.skill_id());
    if (current != nullptr && current->master_level >= skill.master_level()) {
      continue;
    }
    records.push_back(
        {.skill_id = skill.skill_id(),
         .level = current != nullptr ? current->level : 0,
         .master_level = skill.master_level(),
         .date_expire = current != nullptr ? current->date_expire : 0});
  }
  if (records.empty()) {
    return;
  }
  for (const game::character::SkillRecord& record : records) {
    character_data_->SetSkillRecord(record);
  }
  MarkDirty();
  RecalcStats();
  socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      *character_data_, records, false, false));
}

bool User::SetSkin(const uint8_t skin) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (skin == stat.skin ||
      !game::character::IsValidLook(game::character::LookKind::kSkin, skin)) {
    return false;
  }
  stat.skin = skin;
  MarkDirty();
  SendStatChanged(cs::kSkin);
  BroadcastAvatarModified();
  return true;
}

bool User::SetFace(const int32_t face) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (face == stat.face ||
      !game::character::IsValidLook(game::character::LookKind::kFace, face)) {
    return false;
  }
  stat.face = face;
  MarkDirty();
  SendStatChanged(cs::kFace);
  BroadcastAvatarModified();
  return true;
}

bool User::SetHair(const int32_t hair) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (hair == stat.hair ||
      !game::character::IsValidLook(game::character::LookKind::kHair, hair)) {
    return false;
  }
  stat.hair = hair;
  MarkDirty();
  SendStatChanged(cs::kHair);
  BroadcastAvatarModified();
  return true;
}

// CWvsContext::SendAbilityUpRequest 0x16DA1F0 waits for an exclusive answer
void User::OnAbilityUpRequest(const uint64_t flag) {
  const std::pair<uint64_t, int32_t> up{flag, 1};
  OnAbilityMassUpRequest(std::span(&up, 1));
}

// CWvsContext::SendAbilityUpRequest 0x16DA3F0. All or nothing
void User::OnAbilityMassUpRequest(
    const std::span<const std::pair<uint64_t, int32_t>> ups) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  CharacterStat next = stat;
  uint64_t flags = 0;
  int64_t spent = 0;
  bool valid = !ups.empty() && !forced_stat_.IsForced();
  for (const auto& [flag, amount] : ups) {
    if (!valid) {
      break;
    }
    spent += amount;
    if (std::popcount(flag) != 1 || (flag & kAbilityUpFlags) == 0 ||
        amount < 0 || spent > stat.ap ||
        ((flag & (cs::kMhp | cs::kMmp)) != 0 &&
         !game::character::CanIncMhpOrMmp(stat.job, stat.level))) {
      valid = false;
      break;
    }
    // GetIdealStatUpNew 0xD21CF0 zeroes every pair, all AP to the last
    if (amount == 0) {
      continue;
    }
    if (int16_t* value = BasicStat(next, flag); value != nullptr) {
      const int32_t raised = *value + amount;
      valid = raised <= game::constants::kMaxBasicStat;
      *value = static_cast<int16_t>(
          std::min<int32_t>(raised, game::constants::kMaxBasicStat));
    } else if (flag == cs::kMhp) {
      const int64_t raised =
          next.max_hp +
          int64_t{amount} * game::character::GetApMaxHpGain(stat.job);
      valid = raised <= game::constants::kMaxHpMp;
      next.max_hp = util::ClampToInt32(raised);
    } else {
      const int64_t raised =
          next.max_mp + int64_t{amount} * game::constants::kApMaxHpMpGain;
      valid = raised <= game::constants::kMaxHpMp &&
              !game::character::IsNoManaJob(stat.job);
      next.max_mp = util::ClampToInt32(raised);
    }
    flags |= flag;
  }
  if (!valid) {
    util::LogWarn("[User] {} AP request refused ({} AP)", character_id_,
                  stat.ap);
    socket_->SendPacket(net::packets::wvs_context::StatChanged(
        *character_data_, 0, ExclRequestAnswer()));
    return;
  }
  next.ap = static_cast<int16_t>(stat.ap - spent);
  stat = next;
  MarkDirty();
  RecalcStats(game::stat::StatLayer::kBasic);
  socket_->SendPacket(net::packets::wvs_context::StatChanged(
      *character_data_, flags | cs::kAp, ExclRequestAnswer()));
  RunStatChangedEvents(flags | cs::kAp);
  game::job::RunJobEvent(*this, game::job::JobEvent::kAbilityUp, {});
}

namespace {

// CWvsContext::TryRecovery 0x16848D8: a tick needs 10000 ms of 30 ms updates
constexpr auto kRecoveryInterval = std::chrono::milliseconds(10000);
// Network jitter may bring a tick this much early
constexpr auto kRecoveryJitter = std::chrono::milliseconds(1000);
// KMST CField::RestoreSwinArea reads info/recovery with 1.0 as the default
constexpr double kDefaultFieldRecovery = 1.0;
// CItemInfo::RegisterEquipItemInfo reads info/recovery with 1.0 too
constexpr double kDefaultEquipRecovery = 1.0;
// CWvsContext::TryRecovery 0x16848E9 HP is rate * 10
constexpr double kHpRecoveryPerRate = 10.0;
// CWvsContext::TryRecovery 0x1684A39 MP is rate * 3
constexpr double kMpRecoveryPerRate = 3.0;
// CWvsContext::TryRecovery 0x168472D: m_bSit multiplies the rate by 1.5
constexpr double kSitRecoveryMultiplier = 1.5;

// CWvsContext::TryRecovery 0x168471F: the CP 225 option byte is 2 when seated
enum class StatChangeOption : uint8_t {
  kStanding = 0,
  kSitting = 2,
};

struct RecoveryAmount {
  int32_t hp = 0;
  int32_t mp = 0;
};

// CWvsContext::TryRecovery 0x16845E0 field rate, top equip rate and seat
double RecoveryRate(const game::field::Field& field,
                    const game::character::CharacterData& character,
                    const bool sitting) {
  double rate = field.field_template().info()["recovery"].GetDouble(
      kDefaultFieldRecovery);
  if (rate > kDefaultFieldRecovery) {
    const game::item::ItemSlot* top = character.GetItem(
        game::inventory::InventoryType::kEquip,
        static_cast<int16_t>(-static_cast<int16_t>(
            std::to_underlying(game::item::BodyPart::kClothes))));
    const wz::ItemTemplate* item =
        top != nullptr
            ? wz::ItemInfo::Get().GetItem(game::item::Base(*top).item_id)
            : nullptr;
    if (item != nullptr) {
      rate *= item->info_doubles().Has(wz::ItemInfoDouble::kRecovery)
                  ? item->recovery()
                  : kDefaultEquipRecovery;
    }
  }
  return sitting ? rate * kSitRecoveryMultiplier : rate;
}

// CItemInfo::GetPortableChairRecoveryRate replaces the rate on a chair
RecoveryAmount MaxRecovery(const game::field::Field& field,
                           const game::character::CharacterData& character,
                           const int32_t portable_chair_id,
                           const bool sitting) {
  const double rate = RecoveryRate(field, character, sitting);
  RecoveryAmount amount{.hp = static_cast<int32_t>(rate * kHpRecoveryPerRate),
                        .mp = static_cast<int32_t>(rate * kMpRecoveryPerRate)};
  const wz::ItemTemplate* chair =
      portable_chair_id != 0 ? wz::ItemInfo::Get().GetItem(portable_chair_id)
                             : nullptr;
  if (chair != nullptr && chair->recovery_hp() != 0) {
    amount.hp = chair->recovery_hp();
  }
  if (chair != nullptr && chair->recovery_mp() != 0) {
    amount.mp = chair->recovery_mp();
  }
  return amount;
}

// The tick may come early by the jitter, but never more often on average
bool TakeRecoveryTick(std::chrono::steady_clock::time_point& ready,
                      const std::chrono::steady_clock::time_point now) {
  if (now + kRecoveryJitter < ready) {
    return false;
  }
  ready = std::max(ready, now) + kRecoveryInterval;
  return true;
}

}  // namespace

// CWvsContext::TryRecovery 0x16845E0 sends HP and MP in separate requests
void User::OnStatChangeRequest(
    const int32_t hp, const int32_t mp, const uint8_t option,
    const std::chrono::steady_clock::time_point now) {
  const CharacterStat& stat = character_data_->character_stat();
  const bool sitting =
      option ==
      static_cast<uint8_t>(std::to_underlying(StatChangeOption::kSitting));
  if (field_ == nullptr || stat.hp <= 0 || (hp > 0) == (mp > 0) ||
      (!sitting && option != static_cast<uint8_t>(std::to_underlying(
                                 StatChangeOption::kStanding)))) {
    return;
  }
  const RecoveryAmount max = MaxRecovery(
      *field_, *character_data_, remote_state_.portable_chair_id, sitting);
  if (hp > max.hp || mp > max.mp ||
      (mp > 0 && game::character::IsNoManaJob(stat.job))) {
    util::LogWarn("[User] {} asked to recover {} HP {} MP, at most {} / {}",
                  character_id_, hp, mp, max.hp, max.mp);
    return;
  }
  if (!TakeRecoveryTick(hp > 0 ? hp_recovery_ready_ : mp_recovery_ready_,
                        now)) {
    return;
  }
  if (hp > 0) {
    IncHp(hp);
  } else {
    IncMp(mp);
  }
}

void User::OnDotHealRequest(const uint64_t flag, const uint32_t units,
                            const std::chrono::steady_clock::time_point now) {
  const game::stat::TemporaryStatEntry* heal = temporary_stats_.Get(
      game::stat::CharacterTemporaryStat::kDotHealHPPerSecond);
  if (flag != cs::kHp || heal == nullptr || units == 0 || dead() ||
      field_ == nullptr) {
    util::LogDebug("[User] {} dot heal of {} units dropped: no heal held",
                   character_id_, units);
    return;
  }
  if (dot_heal_paid_.start != heal->start) {
    dot_heal_paid_ =
        DotHealPaid{.start = heal->start,
                    .floor = std::max(heal->start, dot_heal_floor_),
                    .units = 0};
  }
  const int64_t elapsed =
      std::chrono::duration_cast<std::chrono::seconds>(
          std::min(now, heal->expire) - dot_heal_paid_.floor)
          .count() +
      game::constants::kDotHealUnitSlack;
  const int64_t total = heal->duration_ms / util::kMillisPerSecond;
  const int64_t due =
      std::max<int64_t>(std::min(elapsed, total) - dot_heal_paid_.units, 0);
  const int64_t paid = std::min<int64_t>(units, due);
  if (std::cmp_less(paid, units)) {
    util::LogDebug("[User] {} dot heal asked {} units, {} due", character_id_,
                   units, due);
  }
  if (paid <= 0) {
    return;
  }
  dot_heal_paid_.units += paid;
  HealOverTime(paid * heal->value * basic_stat_.mhp / util::kPercent);
}

std::chrono::milliseconds User::GetRuneStoneWait(
    const std::chrono::steady_clock::time_point now) const {
  std::chrono::milliseconds wait{};
  if (const int64_t used = character_data_->ex().rune_use_date; used > 0) {
    const int64_t ready =
        used + std::chrono::duration_cast<std::chrono::milliseconds>(
                   game::constants::kRuneStoneCooltime)
                   .count();
    wait = std::chrono::milliseconds(
        std::max<int64_t>(ready - util::NowUnixMillis(), 0));
  }
  if (rune_stone_use_.retry_until > now) {
    wait = std::max(wait, std::chrono::duration_cast<std::chrono::milliseconds>(
                              rune_stone_use_.retry_until - now));
  }
  return wait;
}

void User::ResetRuneStoneWait() {
  if (character_data_->ex().rune_use_date != 0) {
    character_data_->mutable_ex().rune_use_date = 0;
    MarkDirty();
  }
  rune_stone_use_.retry_until = {};
}

game::rune_stone::RuneResultType User::CheckRuneStoneUse(
    const game::rune_stone::RuneStoneUseRequest& request,
    const std::chrono::steady_clock::time_point now) const {
  using game::rune_stone::RuneResultType;
  const game::field::RuneStonePool& pool = field_->rune_stone_pool();
  const game::rune_stone::RuneStone* stone = pool.stone();
  if (stone == nullptr || request.index != game::rune_stone::kRuneStoneSlot ||
      request.type != std::to_underlying(stone->type)) {
    return RuneResultType::kDataMissMatch;
  }
  if (dead() || mini_room_sn_ != 0 || conversation_.has_value() ||
      temporary_stats_.GetValue(game::stat::CharacterTemporaryStat::kMorph) >
          0 ||
      game::rune_stone::IsOnLadderOrRope(field_->field_template(), position_.x,
                                         position_.y, position_.foothold)) {
    return RuneResultType::kCanNotUse;
  }
  if (std::abs(position_.x - stone->x) > game::constants::kRuneStoneUseRangeX ||
      std::abs(position_.y - stone->y) > game::constants::kRuneStoneUseRangeY) {
    return RuneResultType::kDataMissMatch;
  }
  const game::rune_stone::RuneStonePrompt* prompt = pool.prompt();
  if (prompt != nullptr && prompt->character_id == character_id_) {
    return RuneResultType::kSuccess;
  }
  if (prompt != nullptr) {
    return RuneResultType::kPreoccupied;
  }
  if (GetRuneStoneWait(now) > std::chrono::milliseconds::zero()) {
    return RuneResultType::kWaitToUseRune;
  }
  const int32_t level = character_data_->character_stat().level;
  if (level < wz::RuneStoneInfo::Get().min_level() ||
      level + game::constants::kRuneStoneLevelGap < pool.mob_level()) {
    return RuneResultType::kUnderRequiredLevel;
  }
  return RuneResultType::kSuccess;
}

void User::OnRuneStoneUseRequest(
    const std::optional<game::rune_stone::RuneStoneUseRequest> request,
    const std::chrono::steady_clock::time_point now) {
  using game::rune_stone::RuneResultType;
  const RuneResultType result = request && field_ != nullptr
                                    ? CheckRuneStoneUse(*request, now)
                                    : RuneResultType::kDataMissMatch;
  const std::chrono::milliseconds remain =
      result == RuneResultType::kWaitToUseRune
          ? GetRuneStoneWait(now)
          : std::chrono::milliseconds::zero();
  socket_->SendPacket(net::packets::user::RuneStoneUseAck(result, remain));
  if (result != RuneResultType::kSuccess) {
    util::LogDebug("[Rune] {} use refused with result {}", character_id_,
                   std::to_underlying(result));
    return;
  }
  game::field::RuneStonePool& pool = field_->rune_stone_pool();
  const game::rune_stone::RuneStonePrompt* prompt = pool.prompt();
  if (prompt != nullptr && prompt->character_id == character_id_) {
    return;
  }
  pool.HoldPrompt(character_id_, now);
  BroadcastRuneStoneAction(false);
  util::LogDebug("[Rune] {} started the prompt in field {}", character_id_,
                 field_->field_id());
}

void User::OnRuneStoneSkillRequest(
    const bool success, const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr) {
    return;
  }
  game::field::RuneStonePool& pool = field_->rune_stone_pool();
  const game::rune_stone::RuneStonePrompt* prompt = pool.prompt();
  const game::rune_stone::RuneStone* stone = pool.stone();
  if (prompt == nullptr || prompt->character_id != character_id_ ||
      stone == nullptr) {
    util::LogDebug("[Rune] {} prompt result dropped: holds no prompt",
                   character_id_);
    return;
  }
  const bool too_fast = success && now - prompt->started <
                                       game::constants::kRuneStoneMinPromptTime;
  if (too_fast) {
    util::LogWarn("[Rune] {} prompt too fast", character_id_);
  }
  if (!success || too_fast) {
    pool.ReleasePrompt(character_id_);
    BroadcastRuneStoneAction(true);
    rune_stone_use_.retry_until = now + game::constants::kRuneStoneRetryDelay;
    return;
  }
  LiberateRuneStone(stone->type, now);
}

void User::OnRuneStonePromptExpired(
    const std::chrono::steady_clock::time_point now) {
  socket_->SendPacket(net::packets::user::ResetRuneStoneAction());
  BroadcastRuneStoneAction(true);
  rune_stone_use_.retry_until = now + game::constants::kRuneStoneRetryDelay;
  util::LogDebug("[Rune] {} prompt timed out", character_id_);
}

void User::CancelRuneStoneUse() {
  character_data_->set_liberated_rune_skill_id(0);
  rune_stone_use_.attack_until = {};
  if (field_ == nullptr ||
      !field_->rune_stone_pool().ReleasePrompt(character_id_)) {
    return;
  }
  socket_->SendPacket(net::packets::user::ResetRuneStoneAction());
  BroadcastRuneStoneAction(true);
}

bool User::TakeRuneStoneAttack(
    const int32_t skill_id, const std::chrono::steady_clock::time_point now) {
  if (character_data_->liberated_rune_skill_id() != skill_id ||
      now > rune_stone_use_.attack_until) {
    return false;
  }
  character_data_->set_liberated_rune_skill_id(0);
  rune_stone_use_.attack_until = {};
  return true;
}

void User::LiberateRuneStone(const game::rune_stone::RuneStoneType type,
                             const std::chrono::steady_clock::time_point now) {
  field_->rune_stone_pool().Remove(character_id_, now, field_->user_pool(),
                                   field_->rng());
  BroadcastRuneStoneAction(true);
  character_data_->mutable_ex().rune_use_date = util::NowUnixMillis();
  MarkDirty();
  const game::rune_stone::RuneStoneBuff buff =
      game::rune_stone::MakeRuneStoneBuff(
          type, game::stat::TemporaryStatClock::now());
  if (buff.count > 0) {
    SetTemporaryStat(buff.entries());
  }
  if (const int32_t attack = game::rune_stone::GetRuneStoneAttackSkill(type);
      attack != 0) {
    character_data_->set_liberated_rune_skill_id(attack);
    rune_stone_use_.attack_until =
        now + game::constants::kRuneStoneAttackWindow;
    socket_->SendPacket(net::packets::user::RuneStoneSkillAck(type));
  }
  util::LogInfo("[Rune] {} liberated {} in field {}", character_id_,
                game::rune_stone::RuneStoneTypeName(type), field_->field_id());
}

void User::BroadcastRuneStoneAction(const bool end) const {
  if (field_ == nullptr) {
    return;
  }
  const int32_t vehicle =
      game::stat::IsWildhunterJaguarVehicle(temporary_stats_) ||
              game::stat::IsMechanicVehicle(temporary_stats_)
          ? temporary_stats_.GetValue(
                game::stat::CharacterTemporaryStat::kRideVehicle)
          : game::rune_stone::kNoRuneVehicle;
  field_->user_pool().Broadcast(net::packets::user_remote::UserRuneStoneAction(
                                    character_id_, end, vehicle),
                                this);
}

// CWvsContext::SendSkillUpRequest 0x16DA630 waits for an exclusive answer
void User::OnSkillUpRequest(const int32_t skill_id, const int32_t count) {
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  const std::expected<game::skill::SkillUpPlan, game::skill::SkillUpError>
      plan = skill != nullptr
                 ? game::skill::PlanSkillUp(*character_data_, *skill, count)
                 : std::unexpected(game::skill::SkillUpError::kUnknownSkill);
  if (!plan) {
    util::LogWarn("[User] {} skill up {} x{} refused: {}", character_id_,
                  skill_id, count, game::skill::SkillUpErrorName(plan.error()));
    socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
        *character_data_, {}, true, false));
    return;
  }
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (!plan->novice &&
      !game::character::IncSp(stat, plan->sp_book, -plan->sp_cost)) {
    socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
        *character_data_, {}, true, false));
    return;
  }
  character_data_->SetSkillRecord(plan->record);
  MarkDirty();
  RecalcStats();
  if (!plan->novice) {
    SendStatChanged(cs::kSp);
  }
  socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      *character_data_, std::span(&plan->record, 1), true, false));
}

void User::OnSkillLearnItemUseRequest(const int16_t position,
                                      const int32_t item_id) {
  net::packets::wvs_context::SkillLearnItemOutcome outcome{
      .character_id = character_id_, .item_id = item_id};
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} skill learn item {} in slot {} refused: {}",
                  character_id_, item_id, position, reason);
    socket_->SendPacket(
        net::packets::wvs_context::SkillLearnItemResult(outcome, true));
  };
  if (field_ == nullptr || field_->rng() == nullptr || dead()) {
    refuse("not alive in a field");
    return;
  }
  if (!game::item::IsMasteryBookItem(item_id) ||
      game::item::IsProhibitSkillLearnItem(item_id)) {
    refuse("not a usable mastery book");
    return;
  }
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr) {
    refuse("unknown item");
    return;
  }
  std::array<int32_t, game::constants::kMaxSkillLearnItemSkills> skill_ids{};
  size_t skill_count = 0;
  for (const wz::WzProperty skill : item->info()["skill"]) {
    if (skill_count == skill_ids.size()) {
      break;
    }
    skill_ids[skill_count++] = skill.GetInt();
  }
  const wz::WzProperty info = item->info();
  const std::optional<game::character::SkillRecord> raised =
      game::skill::PlanSkillLearnItem(
          *character_data_,
          game::skill::SkillLearnItem{
              .skill_ids = std::span(skill_ids).first(skill_count),
              .master_level = info.GetInt("masterLevel", 0),
              .req_skill_level = info.GetInt("reqSkillLevel", 0)});
  if (!raised) {
    refuse("no listed skill it can raise");
    return;
  }
  const std::optional<game::inventory::InventoryType> tab =
      game::item::GetInventoryType(item_id);
  const std::expected<game::inventory::InventoryChange,
                      game::inventory::InventoryError>
      change =
          tab ? game::inventory::PlanUse(*character_data_, *tab, position,
                                         item_id, 1, util::NowUnixMillis())
              : std::unexpected(game::inventory::InventoryError::kUnknownItem);
  if (!change) {
    refuse("the slot does not hold the book");
    return;
  }
  ApplyInventoryChange(*change, false);
  outcome.skill_id = raised->skill_id;
  outcome.master_level = raised->master_level;
  outcome.used = true;
  outcome.success = field_->rng()->NextInt(0, util::kPercent32 - 1) <
                    info.GetInt("success", 0);
  if (outcome.success) {
    std::ignore =
        TeachSkill(raised->skill_id, raised->level, raised->master_level);
  }
  util::LogInfo(
      "[User] {} used mastery book {} on skill {}: success {}, master level {}",
      character_id_, item_id, raised->skill_id, outcome.success,
      raised->master_level);
  socket_->SendPacket(
      net::packets::wvs_context::SkillLearnItemResult(outcome, true));
  field_->user_pool().Broadcast(
      net::packets::wvs_context::SkillLearnItemResult(outcome, false), this);
}

bool User::UseResetItem(const int16_t position, const int32_t item_id) {
  const std::optional<game::inventory::InventoryType> tab =
      game::item::GetInventoryType(item_id);
  if (!tab) {
    return false;
  }
  const std::expected<game::inventory::InventoryChange,
                      game::inventory::InventoryError>
      change = game::inventory::PlanUse(*character_data_, *tab, position,
                                        item_id, 1, util::NowUnixMillis());
  if (!change) {
    return false;
  }
  ApplyInventoryChange(*change, false);
  return true;
}

// SendSkillResetItemUseRequest 0x1685640 refuses while a BMageAura is on
void User::OnSkillResetItemUseRequest(const int16_t position,
                                      const int32_t item_id) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} SP reset item {} in slot {} refused: {}",
                  character_id_, item_id, position, reason);
    socket_->SendPacket(
        net::packets::wvs_context::SkillResetItemResult(character_id_, false));
  };
  if (field_ == nullptr || dead()) {
    refuse("not alive in a field");
    return;
  }
  if (!game::item::IsSkillResetItem(item_id)) {
    refuse("not an SP reset item");
    return;
  }
  if (temporary_stats_.IsSet(game::stat::CharacterTemporaryStat::kBMageAura)) {
    refuse("a Battle Mage aura is on");
    return;
  }
  const std::expected<game::item::SkillResetPlan, std::string_view> plan =
      game::item::PlanSkillReset(*character_data_);
  if (!plan) {
    refuse(plan.error());
    return;
  }
  if (!UseResetItem(position, item_id)) {
    refuse("the slot does not hold the item");
    return;
  }
  character_data_->mutable_character_stat() = plan->stat;
  for (const game::character::SkillRecord& record : plan->records) {
    character_data_->SetSkillRecord(record);
  }
  MarkDirty();
  RecalcStats();
  SendStatChanged(cs::kSp);
  socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      *character_data_, plan->records, false, false));
  util::LogInfo("[User] {} reset {} skills with item {}, {} SP back",
                character_id_, plan->records.size(), item_id, plan->refunded);
  socket_->SendPacket(
      net::packets::wvs_context::SkillResetItemResult(character_id_, true));
}

void User::OnAbilityResetItemUseRequest(const int16_t position,
                                        const int32_t item_id) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} AP reset item {} in slot {} refused: {}",
                  character_id_, item_id, position, reason);
    socket_->SendPacket(net::packets::wvs_context::AbilityResetItemResult(
        character_id_, false));
  };
  if (field_ == nullptr || dead() || forced_stat_.IsForced()) {
    refuse("not alive in a field, or the stats are forced");
    return;
  }
  if (!game::item::IsAbilityResetItem(item_id)) {
    refuse("not an AP reset item");
    return;
  }
  const std::expected<game::item::AbilityResetPlan, std::string_view> plan =
      game::item::PlanAbilityReset(character_data_->character_stat());
  if (!plan) {
    refuse(plan.error());
    return;
  }
  if (!UseResetItem(position, item_id)) {
    refuse("the slot does not hold the item");
    return;
  }
  character_data_->mutable_character_stat() = plan->stat;
  MarkDirty();
  RecalcStats(game::stat::StatLayer::kBasic);
  const uint64_t flags = plan->flags | ClampHpMpToMax();
  SendStatChanged(flags);
  RunStatChangedEvents(flags);
  util::LogInfo("[User] {} reset AP with item {}, {} AP back", character_id_,
                item_id, plan->refunded);
  socket_->SendPacket(
      net::packets::wvs_context::AbilityResetItemResult(character_id_, true));
}

void User::OnAbilityChangeItemUseRequest(const int16_t position,
                                         const int32_t item_id,
                                         const uint64_t to,
                                         const uint64_t from) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} AP move item {} ({:#x} to {:#x}) refused: {}",
                  character_id_, item_id, from, to, reason);
    socket_->SendPacket(net::packets::wvs_context::StatChanged(
        *character_data_, 0, ExclRequestAnswer()));
  };
  if (field_ == nullptr || dead() || forced_stat_.IsForced()) {
    refuse("not alive in a field, or the stats are forced");
    return;
  }
  if (!game::item::IsAbilityChangeItem(item_id)) {
    refuse("not an AP move item");
    return;
  }
  const std::expected<game::item::AbilityChangePlan, std::string_view> plan =
      game::item::PlanAbilityChange(character_data_->character_stat(), to,
                                    from);
  if (!plan) {
    refuse(plan.error());
    return;
  }
  if (!UseResetItem(position, item_id)) {
    refuse("the slot does not hold the item");
    return;
  }
  character_data_->mutable_character_stat() = plan->stat;
  MarkDirty();
  RecalcStats(game::stat::StatLayer::kBasic);
  const uint64_t flags = plan->flags | ClampHpMpToMax();
  socket_->SendPacket(net::packets::wvs_context::StatChanged(
      *character_data_, flags, ExclRequestAnswer()));
  RunStatChangedEvents(flags);
}

void User::OnSkillChangeItemUseRequest(const int16_t position,
                                       const int32_t item_id,
                                       const int32_t to_skill,
                                       const int32_t from_skill) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} SP move item {} ({} to {}) refused: {}",
                  character_id_, item_id, from_skill, to_skill, reason);
    socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
        *character_data_, {}, true, false));
  };
  if (field_ == nullptr || dead()) {
    refuse("not alive in a field");
    return;
  }
  if (!game::item::IsSkillChangeItem(item_id)) {
    refuse("not an SP move item");
    return;
  }
  const std::expected<game::item::SkillChangePlan, std::string_view> plan =
      game::item::PlanSkillChange(*character_data_, item_id, to_skill,
                                  from_skill);
  if (!plan) {
    refuse(plan.error());
    return;
  }
  if (!UseResetItem(position, item_id)) {
    refuse("the slot does not hold the item");
    return;
  }
  for (const game::character::SkillRecord& record : plan->records) {
    character_data_->SetSkillRecord(record);
  }
  MarkDirty();
  RecalcStats();
  socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      *character_data_, plan->records, true, false));
}

// CUIHyperSkill::OnSkillLevelUpButton 0xFF2FE0 refuses in a PvP field
void User::OnHyperSkillUpRequest(const int32_t skill_id) {
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  std::expected<game::skill::SkillUpPlan, game::skill::SkillUpError> plan =
      std::unexpected(game::skill::SkillUpError::kUnknownSkill);
  if (skill != nullptr) {
    plan = game::skill::PlanHyperSkillUp(*character_data_, *skill);
  }
  if (plan && field_ != nullptr &&
      field_->field_template().field_type() == game::stat::kFieldTypePvp) {
    plan = std::unexpected(game::skill::SkillUpError::kNotLearnable);
  }
  if (!plan) {
    util::LogWarn("[User] {} hyper skill up {} refused: {}", character_id_,
                  skill_id, game::skill::SkillUpErrorName(plan.error()));
    socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
        *character_data_, {}, true, false));
    return;
  }
  character_data_->SetSkillRecord(plan->record);
  MarkDirty();
  RecalcStats();
  socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      *character_data_, std::span(&plan->record, 1), true, false));
}

bool User::TeachSkill(const int32_t skill_id, const int32_t level,
                      const std::optional<int32_t> master_level) {
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  if (skill == nullptr || level < 0 || level > skill->max_level() ||
      (master_level &&
       (*master_level < 0 || *master_level > skill->max_level()))) {
    return false;
  }
  const game::character::SkillRecord* current =
      character_data_->GetSkillRecord(skill_id);
  const game::character::SkillRecord record{
      .skill_id = skill_id,
      .level = level,
      .master_level =
          master_level.value_or(current != nullptr ? current->master_level : 0),
      .date_expire = current != nullptr ? current->date_expire : 0};
  character_data_->SetSkillRecord(record);
  MarkDirty();
  RecalcStats();
  socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      *character_data_, std::span(&record, 1), false, false));
  return true;
}

bool User::RemoveSkill(const int32_t skill_id) {
  if (character_data_->GetSkillRecord(skill_id) == nullptr) {
    return false;
  }
  character_data_->RemoveSkillRecord(skill_id);
  MarkDirty();
  RecalcStats();
  const game::character::SkillRecord removed{.skill_id = skill_id,
                                             .level = kRemovedSkillRecordLevel,
                                             .master_level = 0,
                                             .date_expire = 0};
  socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      *character_data_, std::span(&removed, 1), false, false));
  return true;
}

void User::SetStealMemory(const uint8_t job_level, const uint8_t slot,
                          const int32_t skill_id, const int32_t level,
                          const int32_t master_level) {
  std::ignore = RemoveStealMemory(job_level, slot);
  character_data_->mutable_records().steal_memories.push_back(
      {.job_level = job_level, .slot = slot, .skill_id = skill_id});
  character_data_->SetSkillRecord({.skill_id = skill_id,
                                   .level = level,
                                   .master_level = std::max(master_level, 0),
                                   .date_expire = 0});
  MarkDirty();
  RecalcStats();
}

bool User::RemoveStealMemory(const uint8_t job_level, const uint8_t slot) {
  game::character::CharacterRecords& records =
      character_data_->mutable_records();
  const auto row = std::ranges::find_if(
      records.steal_memories, [&](const game::character::StealMemory& memory) {
        return memory.job_level == job_level && memory.slot == slot;
      });
  if (row == records.steal_memories.end()) {
    return false;
  }
  const int32_t skill_id = row->skill_id;
  records.steal_memories.erase(row);
  std::erase_if(records.steal_skills,
                [&](const game::character::StealSkill& pair) {
                  return pair.stolen_skill_id == skill_id;
                });
  character_data_->RemoveSkillRecord(skill_id);
  MarkDirty();
  RecalcStats();
  return true;
}

size_t User::ClearStealMemories() {
  game::character::CharacterRecords& records =
      character_data_->mutable_records();
  const size_t count = records.steal_memories.size();
  if (count == 0 && records.steal_skills.empty()) {
    return 0;
  }
  for (const game::character::StealMemory& row : records.steal_memories) {
    character_data_->RemoveSkillRecord(row.skill_id);
  }
  records.steal_memories.clear();
  records.steal_skills.clear();
  MarkDirty();
  RecalcStats();
  return count;
}

void User::SetStealSkill(const int32_t memory_skill_id,
                         const int32_t stolen_skill_id) {
  std::vector<game::character::StealSkill>& pairs =
      character_data_->mutable_records().steal_skills;
  std::erase_if(pairs, [&](const game::character::StealSkill& pair) {
    return pair.skill_id == memory_skill_id;
  });
  if (stolen_skill_id != 0) {
    pairs.push_back(
        {.skill_id = memory_skill_id, .stolen_skill_id = stolen_skill_id});
  }
  MarkDirty();
  RecalcStats();
}

size_t User::MaxSkills() {
  const int32_t job = character_data_->character_stat().job;
  std::vector<game::character::SkillRecord> maxed;
  for (const wz::SkillEntry& skill : wz::SkillInfo::Get().skills()) {
    const int32_t skill_id = skill.skill_id();
    const game::character::SkillRecord* owned =
        character_data_->GetSkillRecord(skill_id);
    if (owned == nullptr && !game::skill::IsJobBookSkill(job, skill)) {
      continue;
    }
    game::character::SkillRecord record =
        owned != nullptr ? *owned
                         : game::character::SkillRecord{.skill_id = skill_id};
    record.level = skill.max_level();
    if (game::job::IsSkillNeedMasterLevel(skill_id)) {
      record.master_level = skill.max_level();
    }
    maxed.push_back(record);
  }
  if (maxed.empty()) {
    return 0;
  }
  for (const game::character::SkillRecord& record : maxed) {
    character_data_->SetSkillRecord(record);
  }
  MarkDirty();
  RecalcStats();
  socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      *character_data_, maxed, false, false));
  return maxed.size();
}

game::skill::RequestSkillLevel User::ResolveRequestSkillLevel(
    const int32_t skill_id, const int32_t sent,
    const std::chrono::steady_clock::time_point now) {
  game::skill::RequestSkillLevel resolved =
      game::skill::ResolveRequestSkillLevel(*character_data_, skill_id, sent,
                                            util::NowUnixMillis());
  if (!resolved.mismatch ||
      (skill_id == last_skill_level_log_skill_ &&
       now - last_skill_level_log_ <
           game::constants::kSkillLevelMismatchLogInterval)) {
    return resolved;
  }
  last_skill_level_log_skill_ = skill_id;
  last_skill_level_log_ = now;
  const game::character::SkillLevelBonus& bonus =
      character_data_->skill_level_bonus();
  const std::string_view source =
      game::skill::SkillLevelSourceName(resolved.server.source);
  if (resolved.sent > resolved.server.level &&
      resolved.server.source != game::skill::SkillLevelSource::kUnported) {
    util::LogWarn(
        "[SkillLevel] {} skill {} sent {} server {} ({}, bonus {}, combat "
        "orders {}), bounds use {}",
        character_id_, skill_id, resolved.sent, resolved.server.level, source,
        bonus.skill_level_bonus, bonus.combat_orders, resolved.level);
  } else {
    util::LogInfo(
        "[SkillLevel] {} skill {} sent {} server {} ({}, bonus {}, combat "
        "orders {}), bounds use {}",
        character_id_, skill_id, resolved.sent, resolved.server.level, source,
        bonus.skill_level_bonus, bonus.combat_orders, resolved.level);
  }
  return resolved;
}

namespace {

// CUserLocal::SendSkillUseRequest 0x153FCF0: no event vehicle on this bit
constexpr int32_t kFieldOptVehicleSkillLimit = 0x200;

// Why a CP 229 summon cannot be placed, before any cost is taken
std::optional<std::string_view> CheckSummonedSkillUse(
    const User& user, const game::field::Field& field,
    const game::skill::SkillUseRequest& request) {
  if (!game::summoned::IsSupportedSummonedSkill(request.skill_id)) {
    return "a summon whose packets are not built";
  }
  if (!request.summon) {
    return "no summon spot";
  }
  const game::summoned::SummonedPosition& spot = request.summon->position;
  if (std::abs(spot.x - user.position().x) >
          game::constants::kSummonedCreateRangeX ||
      std::abs(spot.y - user.position().y) >
          game::constants::kSummonedCreateRangeY) {
    return "summon spot out of range";
  }
  const game::field::SummonedPool& pool = field.summoned_pool();
  const size_t others =
      pool.CountOwned(user.character_id(), game::field::kAllSummonedSkills) -
      pool.CountOwned(user.character_id(), request.skill_id);
  if (others >= game::constants::kMaxSummonedPerUser) {
    return "too many summons out";
  }
  return std::nullopt;
}

// DoActiveSkill_FieldTransfer 0x1536ECA: CanSendExclRequest(500)
constexpr auto kFieldTransferSkillInterval = std::chrono::milliseconds(500);

// The spirits whose v CheckConsumeForActiveSkill 0x14C1210 scales MP by
constexpr auto kFlameSpiritSummons = std::to_array<game::skill::SkillId>({
    game::skill::SkillId::kFlameWizard4FiresOfCreation13,
    game::skill::SkillId::kFlameWizard4FiresOfCreation14,
});

// CheckConsumeForActiveSkill 0x14C1210 on the state User keeps
game::combat::ActiveSkillConsume CheckActiveSkillConsume(
    const User& user, const int32_t skill_id, const int32_t level,
    const std::chrono::steady_clock::time_point now, const bool zero_keydown_mp,
    const bool keydown_power_paid = false) {
  game::combat::ConsumeContext context;
  context.zero_keydown_mp = zero_keydown_mp;
  context.keydown_power_paid = keydown_power_paid;
  context.zero_tag_possible = game::skill::IsZeroTagFreeSkill(user, skill_id);
  context.now = now;
  context.aran_combo = game::skill::GetAranCombo(user.skill_values());
  context.mechanic_mode = game::skill::GetMechanicMode(user);
  context.rocket_booster_ready =
      game::skill::IsRocketBoosterReady(user, skill_id);
  for (const game::skill::SkillId spirit : kFlameSpiritSummons) {
    if (user.FindSummoned(game::skill::SkillIdValue(spirit)) != nullptr) {
      context.flame_spirit_summon_skill_id = game::skill::SkillIdValue(spirit);
      break;
    }
  }
  return game::combat::CheckConsumeForActiveSkill(
      user.character_data(), user.basic_stat(), user.secondary_stat(),
      user.temporary_stats(), user.passive_skill_data(), skill_id, level,
      context);
}

// The client only compares powerCon, so the server spends the gauge (LP 45)
void PaySurplusSupply(User& user, const int32_t power) {
  if (power > 0) {
    game::skill::ChargeSurplusSupply(user, -power);
  }
}

// The itemCon copies a cost takes, nullopt for a cost with none
std::expected<std::optional<game::inventory::InventoryChange>,
              game::inventory::InventoryError>
PlanSkillItemCost(const User& user,
                  const game::combat::ActiveSkillConsume& consume) {
  if (consume.item_count <= 0) {
    return std::nullopt;
  }
  game::inventory::PlanBuilder builder(user.character_data());
  builder.Remove(consume.item_id, consume.item_count);
  std::expected<game::inventory::InventoryChange,
                game::inventory::InventoryError>
      change = builder.Finish(user.available_item_sns());
  if (!change) {
    return std::unexpected(change.error());
  }
  return std::optional(*change);
}

[[nodiscard]] bool HoldsMobSkillDisease(
    const game::stat::TemporaryStats& temporary,
    const game::stat::CharacterTemporaryStat stat,
    const game::mob::MobSkillId skill,
    const std::chrono::steady_clock::time_point now) {
  const game::stat::TemporaryStatEntry* entry = temporary.Get(stat);
  return entry != nullptr &&
         game::mob::IsMobSkillReason(entry->reason, skill) &&
         game::mob::IsMobDiseaseActive(temporary, stat, now);
}

[[nodiscard]] bool IsMobSkillMorphed(
    const game::stat::TemporaryStats& temporary,
    const std::chrono::steady_clock::time_point now) {
  return HoldsMobSkillDisease(temporary,
                              game::stat::CharacterTemporaryStat::kMorph,
                              game::mob::MobSkillId::kUserMorph, now);
}

[[nodiscard]] bool IsInMobDarkTornado(
    const game::stat::TemporaryStats& temporary,
    const std::chrono::steady_clock::time_point now) {
  return HoldsMobSkillDisease(temporary,
                              game::stat::CharacterTemporaryStat::kDarkTornado,
                              game::mob::MobSkillId::kDarkTornado, now);
}

}  // namespace

// CUserLocal::SendSkillUseRequest 0x153FCF0 waits for an exclusive answer
std::optional<game::field::TransferTarget> User::OnSkillUseRequest(
    const game::skill::SkillUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} skill {} level {} refused: {}", character_id_,
                  request.skill_id, request.level, reason);
    socket_->SendPacket(net::packets::wvs_context::StatChanged(
        *character_data_, 0, ExclRequestAnswer()));
    return std::nullopt;
  };
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(request.skill_id);
  if (skill == nullptr) {
    return refuse("unknown skill");
  }
  if (game::skill::IsSkillUseTickSkill(request.skill_id)) {
    OnSkillUseTick(*skill, request, now);
    return std::nullopt;
  }
  if (game::skill::IsKeydownSkill(request.skill_id)) {
    return refuse("a keydown skill, which the attack path takes");
  }
  if (field_ == nullptr || stat.hp <= 0) {
    return refuse("not alive in a field");
  }
  for (const game::stat::CharacterTemporaryStat disease :
       {game::stat::CharacterTemporaryStat::kSeal,
        game::stat::CharacterTemporaryStat::kStun,
        game::stat::CharacterTemporaryStat::kVampDeath}) {
    const bool exempt = game::skill::IsSealExemptSkill(request.skill_id) ||
                        (disease == game::stat::CharacterTemporaryStat::kSeal &&
                         game::skill::IsSealOnlyExemptSkill(request.skill_id));
    if (!exempt &&
        game::mob::IsMobDiseaseActive(temporary_stats_, disease, now)) {
      util::LogDebug("[User] {} skill {} refused: disease CTS {}",
                     character_id_, request.skill_id,
                     static_cast<int32_t>(std::to_underlying(disease)));
      socket_->SendPacket(net::packets::wvs_context::StatChanged(
          *character_data_, 0, ExclRequestAnswer()));
      return std::nullopt;
    }
  }
  if (IsMobSkillMorphed(temporary_stats_, now) ||
      IsInMobDarkTornado(temporary_stats_, now)) {
    util::LogDebug(
        "[User] {} skill {} refused: morphed or held by a mob DarkTornado",
        character_id_, request.skill_id);
    socket_->SendPacket(net::packets::wvs_context::StatChanged(
        *character_data_, 0, ExclRequestAnswer()));
    return std::nullopt;
  }
  const game::skill::RequestSkillLevel resolved =
      ResolveRequestSkillLevel(request.skill_id, request.level, now);
  if (resolved.refused()) {
    return refuse(resolved.server.level == 0 ? "not learned"
                                             : "no usable level");
  }
  const int32_t level = resolved.level;
  // DoActiveSkill_StatChange 0x15473BB never sends a disabled set skill
  if (game::stat::IsDisabledSetItemSkill(equipped_set_items_, *skill)) {
    return refuse("its set is not worn with enough parts");
  }
  if (!game::skill::IsEquippedCorrectWeaponForSkill(*character_data_, *skill)) {
    return refuse("the worn weapon does not fit the skill");
  }
  if (const std::optional<std::string_view> gated =
          CheckSkillUseGates(*skill, level, request)) {
    return refuse(*gated);
  }
  if ((field_->field_template().field_limit() & kFieldOptVehicleSkillLimit) !=
          0 &&
      game::field::IsEventVehicleSkill(request.skill_id)) {
    return refuse("the field forbids event riding");
  }
  const bool summon_skill =
      game::summoned::IsCastSummonedSkill(request.skill_id);
  if (summon_skill) {
    if (const std::optional<std::string_view> reason =
            CheckSummonedSkillUse(*this, *field_, request)) {
      return refuse(*reason);
    }
  }
  const wz::SkillLevelData data = skill->GetLevelData(level);
  std::optional<game::field::TransferTarget> transfer;
  if (game::skill::IsFieldTransferSkill(request.skill_id)) {
    if (now - last_field_transfer_skill_ < kFieldTransferSkillInterval) {
      return refuse("a field transfer within 500 ms of the last one");
    }
    const std::expected<int32_t, game::skill::FieldTransferError> destination =
        game::skill::PlanFieldTransfer(field_->field_template().field_limit(),
                                       data);
    if (!destination) {
      return refuse(game::skill::FieldTransferErrorName(destination.error()));
    }
    transfer.emplace();
    transfer->field_id = *destination;
  }
  const game::skill::SkillHandlerFunction handler =
      game::skill::FindSkillHandler(request.skill_id);
  const bool flash_jump = game::skill::IsFlashJumpSkill(request.skill_id);
  const std::optional<game::skill::BuffPlan> buff =
      handler == nullptr && !summon_skill && !transfer && !flash_jump
          ? game::skill::PlanGenericBuff(*skill, level, now)
          : std::nullopt;
  // DoActiveSkill_RepeatSkill 0x1547CB0: a super nova or 42111007, free hits
  const bool repeat_cast = game::combat::IsRepeatCastSkill(request.skill_id);
  if (handler == nullptr && !buff && !summon_skill && !repeat_cast &&
      !transfer && !flash_jump) {
    return refuse("no generic effect and no skill handler");
  }
  if (IsSkillCoolingDown(request.skill_id, now)) {
    return refuse("cooltime");
  }
  constexpr game::combat::ActiveSkillConsume kNoConsume{
      .result = game::combat::ConsumeResult::kOk};
  const game::combat::ActiveSkillConsume consume =
      game::skill::IsSkillUseWithoutConsume(request.skill_id)
          ? kNoConsume
          : CheckActiveSkillConsume(*this, request.skill_id, level, now, true);
  if (!consume.ok()) {
    return refuse(
        std::format("cost check code {}: {}",
                    static_cast<int32_t>(std::to_underlying(consume.result)),
                    game::combat::ConsumeResultName(consume.result)));
  }
  const auto item_cost = PlanSkillItemCost(*this, consume);
  if (!item_cost) {
    return refuse("its itemCon cannot be taken");
  }
  if (!TakeSkillCooltime(*skill, level, now)) {
    return refuse("cooltime");
  }
  if (transfer) {
    last_field_transfer_skill_ = now;
  }
  uint64_t flags = 0;
  if (consume.mp > 0) {
    stat.mp -= consume.mp;
    flags |= cs::kMp;
  }
  if (consume.hp > 0) {
    stat.hp -= consume.hp;
    flags |= cs::kHp;
  }
  if (flags != 0) {
    MarkDirty();
  }
  SpendSoulMp(consume.soul_mp);
  RunSkillCostPaid(request.skill_id, consume.force, consume.combo, false);
  if (item_cost->has_value()) {
    ApplyInventoryChange(**item_cost, false);
  }
  if (summon_skill) {
    CreateCastSummoned(*skill, level, request);
  }
  if (repeat_cast) {
    repeat_skill_ =
        game::combat::MakeRepeatSkill(request.skill_id, data, now, true);
  }
  {
    const util::ScopedValue<int32_t> casting(casting_skill_id_,
                                             request.skill_id);
    if (buff) {
      SetTemporaryStat(buff->entries());
    } else if (handler != nullptr) {
      handler(*this, *skill, level, request);
    }
  }
  socket_->SendPacket(net::packets::wvs_context::StatChanged(
      *character_data_, flags, ExclRequestAnswer()));
  PaySurplusSupply(*this, consume.power);
  if (request.pose_auto_cast && game::skill::IsSetPoseSkill(request.skill_id) &&
      temporary_stats_.IsSet(game::stat::CharacterTemporaryStat::kPoseType)) {
    SendQueuedSkillRecast();
  }
  RunStatChangedEvents(flags);
  if (request.affected_member_bits &&
      game::skill::IsPartyStatChangeSkill(request.skill_id) &&
      !game::skill::IsPartyReviveSkill(request.skill_id)) {
    ApplyPartySkill(*skill, level, *request.affected_member_bits);
  }
  // CUser::OnEffect 0x14659E0 draws a glide over a grounded remote copy
  const bool grounded_wings =
      game::combat::IsWingsSkill(request.skill_id) && position_.foothold != 0;
  // A summon, a transfer and a repeat show through their own packets
  if (field_ != nullptr && !summon_skill && !transfer && !repeat_cast &&
      !grounded_wings &&
      game::combat::GetSkillEffectLayout(request.skill_id) ==
          game::combat::SkillEffectLayout::kSkillUse &&
      TakeRemoteRelay(now, false)) {
    field_->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillUse(
            character_id_, request.skill_id,
            character_data_->character_stat().level, level, {}),
        this);
  }
  return transfer;
}

void User::OnMovePathRelayed(const game::field::MovePath& path) {
  if (skill_events_.Get(game::skill::SkillEvent::kMoved).empty()) {
    return;
  }
  game::skill::SkillEventData data;
  data.moved.path = &path;
  game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kMoved, data);
}

// The sender already played the effect, so only the field gets LP 550. A
// super nova's CP 143 also opens its repeat (65121052 sends no CP 229)
void User::OnSkillEffectRequest(
    const game::combat::SkillEffectRequest& request,
    const std::chrono::steady_clock::time_point now) {
  using game::combat::SkillEffectLayout;
  if (field_ == nullptr || dead()) {
    return;
  }
  const int32_t skill_id = request.skill_id;
  if (request.layout == SkillEffectLayout::kUnsupported) {
    util::LogWarn(
        "[User] {} skill effect {} dropped: its remote effect reads a field "
        "CP 143 does not carry",
        character_id_, skill_id);
    return;
  }
  const bool rush = request.layout == SkillEffectLayout::kRadiantDriverRush;
  const int32_t source = game::combat::GetSkillEffectSource(skill_id);
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(source);
  const game::skill::RequestSkillLevel resolved = ResolveRequestSkillLevel(
      source, rush ? game::skill::kNoSentSkillLevel : request.skill_level, now);
  if (skill == nullptr || resolved.refused()) {
    util::LogWarn("[User] {} skill effect {} level {} dropped: {} not learned",
                  character_id_, skill_id, request.skill_level, source);
    return;
  }
  if (rush ? request.skill_level != kRadiantDriverRushLevel
           : resolved.mismatch) {
    util::LogWarn(
        "[User] {} skill effect {} dropped: level {}, the server has {}",
        character_id_, skill_id, request.skill_level, resolved.server.level);
    return;
  }
  if (request.layout == SkillEffectLayout::kSuperNova) {
    const bool open = repeat_skill_ && repeat_skill_->skill_id == skill_id &&
                      !repeat_skill_->stat && now <= repeat_skill_->end;
    if (open && repeat_skill_->effect_relayed) {
      util::LogDebug("[User] {} super nova effect {} dropped: already shown",
                     character_id_, skill_id);
      return;
    }
    if (!open) {
      const wz::SkillLevelData data = skill->GetLevelData(resolved.level);
      const game::combat::ActiveSkillConsume consume =
          CheckActiveSkillConsume(*this, source, resolved.level, now, true);
      if (!consume.ok()) {
        util::LogWarn(
            "[User] {} super nova effect {} dropped: cost check code {}: {}",
            character_id_, skill_id,
            static_cast<int32_t>(std::to_underlying(consume.result)),
            game::combat::ConsumeResultName(consume.result));
        return;
      }
      if (!TakeSkillCooltime(*skill, resolved.level, now)) {
        util::LogWarn("[User] {} super nova effect {} dropped: cooltime",
                      character_id_, skill_id);
        return;
      }
      if (consume.mp > 0) {
        IncMp(-consume.mp);
      }
      if (consume.hp > 0) {
        IncHp(-consume.hp);
      }
      PaySurplusSupply(*this, consume.power);
      RunSkillCostPaid(source, consume.force, consume.combo, false);
      repeat_skill_ = game::combat::MakeRepeatSkill(skill_id, data, now, true);
    }
    repeat_skill_->effect_relayed = true;
  }
  if (!TakeRemoteRelay(now, false)) {
    return;
  }
  if (request.layout == SkillEffectLayout::kDarkShock) {
    field_->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillSpecial(
            character_id_, skill_id, resolved.level, request.point_list()),
        this);
    return;
  }
  field_->user_pool().BroadcastCoalesced(
      net::packets::user::UserEffectRemoteSkillUse(
          character_id_, skill_id, character_data_->character_stat().level,
          rush ? std::nullopt : std::optional<int32_t>(resolved.level),
          request.point_list()),
      this);
}

void User::OnRepeatSkillStateRequest(
    const game::combat::RepeatSkillStateRequest& request,
    const std::chrono::steady_clock::time_point now) {
  // TryDoingRepeatSkill sends state 2 by its own clock, after the server's end
  constexpr auto kRepeatEndStateGrace = std::chrono::seconds(3);
  if (field_ == nullptr || dead()) {
    return;
  }
  const bool end_state =
      request.state == std::to_underlying(game::combat::RepeatSkillState::kEnd);
  const bool open =
      repeat_skill_ && repeat_skill_->skill_id == request.skill_id &&
      !repeat_skill_->stat &&
      now <= repeat_skill_->end +
                 (end_state ? kRepeatEndStateGrace : std::chrono::seconds(0));
  const game::skill::RequestSkillLevel resolved =
      ResolveRequestSkillLevel(request.skill_id, request.level, now);
  if (!open || !game::combat::IsRepeatCastSkill(request.skill_id) ||
      resolved.refused() || resolved.mismatch) {
    util::LogWarn(
        "[User] {} repeat state {} of {} level {} dropped: no open repeat at "
        "that level",
        character_id_, request.state, request.skill_id, request.level);
    return;
  }
  game::skill::SkillEventData event;
  event.repeat_skill_state = {.skill_id = request.skill_id,
                              .level = request.level,
                              .state = request.state};
  game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kRepeatSkillState,
                              event);
  if (!event.repeat_skill_state.accepted) {
    util::LogWarn("[User] {} repeat state {} of {} refused", character_id_,
                  request.state, request.skill_id);
    return;
  }
  if (end_state) {
    repeat_skill_.reset();
  }
  field_->user_pool().Broadcast(
      net::packets::user::RepeatSkillControl(character_id_, request.skill_id,
                                             request.level, request.state),
      this);
}

// The client learns a cooltime only from LP 745 and checks it before it sends
bool User::TakeSkillCooltime(const wz::SkillEntry& skill, const int32_t level,
                             const std::chrono::steady_clock::time_point now) {
  if (IsSkillCoolingDown(skill.skill_id(), now)) {
    return false;
  }
  const game::skill::SkillCooltimeFunction rule =
      game::skill::FindSkillCooltime(skill.skill_id());
  int32_t seconds = rule != nullptr ? rule(*this, skill, level)
                                    : skill.GetLevelData(level).cooltime();
  // No client code reads a psdSkill coolTimeR, so its text is the rule
  if (const game::stat::AdditionPsd* addition =
          passive_skill_data_.FindAdditionPsd(skill.skill_id());
      seconds > 0 && addition != nullptr && addition->cool_time_r > 0) {
    seconds = static_cast<int32_t>(
        int64_t{seconds} *
        std::max(util::kPercent32 - addition->cool_time_r, 0) /
        util::kPercent32);
  }
  // Inner ability 70000045: the cooltime is skipped at nocoolProp percent
  if (util::Rng* rng = field_ != nullptr ? field_->rng() : nullptr;
      seconds > 0 && passive_skill_data_.no_cool_prop > 0 && rng != nullptr &&
      rng->NextInt(0, util::kPercent32 - 1) <
          passive_skill_data_.no_cool_prop) {
    return true;
  }
  if (seconds > 0) {
    SetSkillCooltime(skill.skill_id(), seconds, now);
  }
  return true;
}

void User::SetSkillCooltime(const int32_t skill_id, const int32_t seconds,
                            const std::chrono::steady_clock::time_point now) {
  std::erase_if(skill_cooltimes_, [&](const SkillCooltime& cooltime) {
    return cooltime.skill_id == skill_id || cooltime.ready <= now;
  });
  if (seconds > 0) {
    skill_cooltimes_.push_back(SkillCooltime{
        .skill_id = skill_id, .ready = now + std::chrono::seconds(seconds)});
  }
  MarkDirty();
  socket_->SendPacket(
      net::packets::user::SkillCooltimeSet(skill_id, std::max(seconds, 0)));
}

void User::CutSkillCooltime(const int32_t skill_id,
                            const std::chrono::milliseconds cut,
                            const std::chrono::steady_clock::time_point now) {
  const auto found =
      std::ranges::find(skill_cooltimes_, skill_id, &SkillCooltime::skill_id);
  if (found == skill_cooltimes_.end() || found->ready <= now ||
      cut <= std::chrono::milliseconds::zero()) {
    return;
  }
  found->ready = std::max(now, found->ready - cut);
  const auto seconds = static_cast<int32_t>(
      std::chrono::ceil<std::chrono::seconds>(found->ready - now).count());
  if (found->ready == now) {
    skill_cooltimes_.erase(found);
  }
  MarkDirty();
  socket_->SendPacket(net::packets::user::SkillCooltimeSet(skill_id, seconds));
}

size_t User::ResetSkillCooltimes(
    const std::chrono::steady_clock::time_point now, const int32_t except) {
  std::erase_if(skill_cooltimes_, [&](const SkillCooltime& cooltime) {
    return cooltime.ready <= now;
  });
  size_t count = 0;
  for (const SkillCooltime& cooltime : skill_cooltimes_) {
    if (cooltime.skill_id != except) {
      socket_->SendPacket(
          net::packets::user::SkillCooltimeSet(cooltime.skill_id, 0));
      ++count;
    }
  }
  std::erase_if(skill_cooltimes_, [except](const SkillCooltime& cooltime) {
    return cooltime.skill_id != except;
  });
  if (count != 0) {
    MarkDirty();
  }
  return count;
}

size_t User::ReduceSkillCooltimes(
    const std::chrono::milliseconds cut,
    const std::span<const int32_t> excluded,
    const std::chrono::steady_clock::time_point now) {
  if (cut <= std::chrono::milliseconds::zero()) {
    return 0;
  }
  size_t count = 0;
  for (SkillCooltime& cooltime : skill_cooltimes_) {
    if (cooltime.ready <= now ||
        std::ranges::find(excluded, cooltime.skill_id) != excluded.end()) {
      continue;
    }
    cooltime.ready = std::max(now, cooltime.ready - cut);
    const auto seconds = static_cast<int32_t>(
        std::chrono::ceil<std::chrono::seconds>(cooltime.ready - now).count());
    socket_->SendPacket(
        net::packets::user::SkillCooltimeSet(cooltime.skill_id, seconds));
    ++count;
  }
  std::erase_if(skill_cooltimes_, [now](const SkillCooltime& cooltime) {
    return cooltime.ready <= now;
  });
  if (count != 0) {
    MarkDirty();
  }
  return count;
}

void User::RunSkillCostPaid(const int32_t skill_id, const int32_t force,
                            const int32_t combo, const bool attack) {
  if (force <= 0 && combo <= 0) {
    return;
  }
  game::skill::SkillEventData paid;
  paid.skill_cost_paid = {.skill_id = skill_id,
                          .force = std::max(force, 0),
                          .combo = std::max(combo, 0),
                          .attack = attack};
  game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kSkillCostPaid,
                              paid);
}

bool User::IsSkillCoolingDown(
    const int32_t skill_id,
    const std::chrono::steady_clock::time_point now) const {
  return std::ranges::any_of(
      skill_cooltimes_, [&](const SkillCooltime& cooltime) {
        return cooltime.skill_id == skill_id && cooltime.ready > now;
      });
}

std::chrono::steady_clock::duration User::SkillCooltimeLeft(
    const int32_t skill_id,
    const std::chrono::steady_clock::time_point now) const {
  const auto found =
      std::ranges::find(skill_cooltimes_, skill_id, &SkillCooltime::skill_id);
  return found != skill_cooltimes_.end() && found->ready > now
             ? found->ready - now
             : std::chrono::steady_clock::duration::zero();
}

game::stat::LearnedSkill User::GetLearnedSkill(const int32_t skill_id) const {
  return game::stat::GetLearnedSkill(*character_data_, skill_id);
}

bool User::SetSkillValue(const int32_t skill_id, const size_t index,
                         const int64_t value) {
  const bool had = skill_values_.Has(skill_id);
  if (!skill_values_.Set(skill_id, index, value)) {
    util::LogWarn("[User] {} has no room for skill {} values", character_id_,
                  skill_id);
    return false;
  }
  if (!had && character_data_ != nullptr) {
    skill_events_.Rebuild(*character_data_, temporary_stats_, skill_values_);
  }
  return true;
}

void User::RestoreSkillValues(const game::skill::SkillValues& values) {
  if (values.size() == 0) {
    return;
  }
  skill_values_ = values;
  if (character_data_ != nullptr) {
    skill_events_.Rebuild(*character_data_, temporary_stats_, skill_values_);
  }
}

void User::ClearSkillValues(const int32_t skill_id) {
  if (!skill_values_.Has(skill_id)) {
    return;
  }
  skill_values_.Clear(skill_id);
  if (character_data_ != nullptr) {
    skill_events_.Rebuild(*character_data_, temporary_stats_, skill_values_);
  }
}

bool User::SetClientCalcDamageValue(const int32_t skill_id, const size_t index,
                                    const int64_t value) {
  if (index >= game::skill::kSkillValueCount) {
    return false;
  }
  std::array<int64_t, game::skill::kSkillValueCount> values{};
  for (size_t slot = 0; slot < values.size(); ++slot) {
    values[slot] = skill_values_.Get(skill_id, slot);
  }
  values[index] = value;
  return SetClientCalcDamageValues(skill_id, values);
}

bool User::SetClientCalcDamageValues(const int32_t skill_id,
                                     const std::span<const int64_t> values) {
  game::skill::ClientCalcDamageValues::Values set{};
  std::copy_n(values.begin(), std::min(values.size(), set.size()), set.begin());
  game::skill::ClientCalcDamageValues::Values latest{};
  for (size_t slot = 0; slot < latest.size(); ++slot) {
    latest[slot] = skill_values_.Get(skill_id, slot);
  }
  const bool changed = set != latest;
  if (changed) {
    if (std::ranges::all_of(set,
                            [](const int64_t value) { return value == 0; })) {
      ClearSkillValues(skill_id);
    } else {
      for (size_t slot = 0; slot < set.size(); ++slot) {
        if (!SetSkillValue(skill_id, slot, set[slot])) {
          return false;
        }
      }
    }
  }
  if (in_set_field_stat_events_) {
    client_calc_damage_values_.ApplyAtSetField(skill_id, set, changed);
  } else if (changed) {
    client_calc_damage_values_.Push(skill_id, set);
  }
  return true;
}

void User::OnCalcDamageStatSetRequest() {
  client_calc_damage_values_.Acknowledge();
  SyncPassiveEffects();
}

void User::SyncPassiveEffects() {
  if (field_ == nullptr) {
    return;
  }
  const uint8_t flags = game::skill::GetPassiveEffectFlags(skill_values());
  const uint8_t changed = flags ^ passive_effect_flags_;
  passive_effect_flags_ = flags;
  const int32_t level = character_data_->character_stat().level;
  for (const game::skill::PassiveEffect& effect :
       game::skill::kPassiveEffects) {
    if ((changed & effect.flag) == 0) {
      continue;
    }
    const auto skill_id = game::skill::SkillIdValue(effect.skill);
    const int32_t skill_level = GetLearnedSkill(skill_id).level;
    const bool show = (flags & effect.flag) != 0;
    socket_->SendPacket(net::packets::user::UserEffectLocalPassiveToggle(
        skill_id, level, skill_level, show));
    field_->user_pool().Broadcast(
        net::packets::user::UserEffectRemotePassiveToggle(
            character_id_, skill_id, level, skill_level, show),
        this);
  }
}

void User::RunSetFieldStatEvents() {
  client_calc_damage_values_.ClearPending();
  guided_bullet_step_ = {};
  if (pending_temporary_stat_expiry_ != nullptr) {
    const auto& flag = pending_temporary_stat_expiry_->flag;
    socket_->SendPacket(net::packets::wvs_context::TemporaryStatReset(
        temporary_stats_, flag, game::stat::TemporaryStatClock::now()));
    ExpectCalcDamageStatSet(flag);
  }
  {
    const util::ScopedFlag running(in_set_field_stat_events_);
    game::skill::SkillEventData data;
    data.stat_changed.set_field = true;
    game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kStatChanged,
                                data);
  }
  if (pending_temporary_stat_expiry_ != nullptr) {
    SendStatChanged(cs::kHp | cs::kMp);
  }
}

void User::FinishTemporaryStatExpiry() {
  if (pending_temporary_stat_expiry_ == nullptr) {
    return;
  }
  const auto expired = std::move(pending_temporary_stat_expiry_);
  expired->ended.Fire(*this, game::skill::TemporaryStatEndReason::kExpired);
}

void User::RunStatChangedEvents(const uint64_t flags) {
  if (flags == 0) {
    return;
  }
  if ((flags & (cs::kHp | cs::kMhp)) != 0) {
    SendPartyHP();
  }
  game::skill::SkillEventData data;
  data.stat_changed.flags = flags;
  game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kStatChanged,
                              data);
}

void User::SendPartyHP() const {
  if (field_ == nullptr || party_members_.party_id == 0) {
    return;
  }
  const net::OutPacket packet = net::packets::user_pool::UserReceiveHP(*this);
  size_t recipients = 0;
  for (const uint32_t member_id : party_members_.character_ids) {
    if (member_id == 0 || member_id == character_id_) {
      continue;
    }
    const User* member = field_->user_pool().Find(member_id);
    if (member == nullptr || !member->party_members().FindSlot(character_id_)) {
      continue;
    }
    member->socket().SendBroadcastPacket(packet);
    ++recipients;
  }
  if (recipients != 0) {
    socket_->LogBroadcast(packet, recipients);
  }
}

// CUserLocal::FindParty 0x1531470 picked the members, which the server
// checks again against its own party, field and positions
void User::ApplyPartySkill(const wz::SkillEntry& skill, const int32_t level,
                           const uint8_t affected_member_bits) {
  if (field_ == nullptr || party_members_.party_id == 0) {
    return;
  }
  std::array<game::stat::TemporaryStatEntry,
             game::constants::kMaxPartySkillStats>
      stats{};
  size_t stat_count = 0;
  for (const game::stat::TemporaryStatEntry& entry :
       temporary_stats_.entries()) {
    if (entry.reason != skill.skill_id() || entry.caster_only) {
      continue;
    }
    if (stat_count == stats.size()) {
      util::LogWarn("[User] {} party skill {} sets more than {} stats",
                    character_id_, skill.skill_id(), stats.size());
      break;
    }
    stats[stat_count++] = entry;
  }
  if (stat_count == 0) {
    return;
  }
  const std::span<const game::stat::TemporaryStatEntry> shared(stats.data(),
                                                               stat_count);
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const bool caster_facing_left = (position_.move_action & 1) != 0;
  constexpr size_t kSlots = world::party::kMaxPartyMembers;
  for (size_t slot = 0; slot < kSlots; ++slot) {
    const uint32_t member_id = party_members_.character_ids[slot];
    if ((affected_member_bits & (1U << (kSlots - 1 - slot))) == 0 ||
        member_id == 0 || member_id == character_id_) {
      continue;
    }
    User* member = field_->user_pool().Find(member_id);
    if (member == nullptr || member->dead() ||
        !member->party_members().FindSlot(character_id_) ||
        !game::skill::CanReceivePartySkill(
            skill.skill_id(), member->character_data().character_stat().job)) {
      continue;
    }
    if (!game::skill::IsInPartySkillRange(
            data, {.x = position_.x, .y = position_.y}, caster_facing_left,
            {.x = member->position().x, .y = member->position().y})) {
      continue;
    }
    member->SetTemporaryStat(shared);
    member->socket().SendPacket(
        net::packets::user::UserEffectLocalSkillAffected(skill.skill_id(),
                                                         level));
    field_->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillAffected(
            member_id, skill.skill_id(), level),
        member);
  }
}

size_t User::FindAffectedMembers(
    const wz::SkillLevelData& data, const uint8_t affected_member_bits,
    const bool dead_members,
    const std::span<User*, world::party::kMaxPartyMembers> out) const {
  if (field_ == nullptr || party_members_.party_id == 0) {
    return 0;
  }
  const bool caster_facing_left = (position_.move_action & 1) != 0;
  constexpr size_t kSlots = world::party::kMaxPartyMembers;
  size_t count = 0;
  for (size_t slot = 0; slot < kSlots; ++slot) {
    const uint32_t member_id = party_members_.character_ids[slot];
    if ((affected_member_bits & (1U << (kSlots - 1 - slot))) == 0 ||
        member_id == 0 || member_id == character_id_) {
      continue;
    }
    User* member = field_->user_pool().Find(member_id);
    if (member == nullptr || member->dead() != dead_members ||
        !member->party_members().FindSlot(character_id_) ||
        !game::skill::IsInPartySkillRange(
            data, {.x = position_.x, .y = position_.y}, caster_facing_left,
            {.x = member->position().x, .y = member->position().y})) {
      continue;
    }
    out[count++] = member;
  }
  return count;
}

void User::ApplyPartyHeal(const wz::SkillEntry& skill, const int32_t level,
                          const uint8_t affected_member_bits,
                          const int32_t percent) {
  constexpr int64_t kPercentScale = 100;
  const auto heal = [this, percent](User& target) {
    const int64_t zone_rate =
        field_ != nullptr
            ? game::mob::MobZoneRecoveryRate(*field_, target,
                                             game::mob::MobZoneRecovery::kHeal)
            : game::mob::kMobZoneFullRecoveryRate;
    const int64_t amount = int64_t{target.basic_stat_.mhp} * percent /
                           kPercentScale * zone_rate / kPercentScale;
    if (amount > 0) {
      target.IncHp(static_cast<int32_t>(amount), HpRecoveryKind::kHealSkill);
    }
  };
  heal(*this);
  std::array<User*, world::party::kMaxPartyMembers> members{};
  const size_t count = FindAffectedMembers(
      skill.GetLevelData(level), affected_member_bits, false, members);
  for (User* member : std::span(members).first(count)) {
    heal(*member);
    member->socket().SendPacket(
        net::packets::user::UserEffectLocalSkillAffected(skill.skill_id(),
                                                         level));
    field_->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillAffected(
            member->character_id(), skill.skill_id(), level),
        member);
  }
}

void User::ReviveParty(const wz::SkillEntry& skill, const int32_t level,
                       const uint8_t affected_member_bits) const {
  std::array<User*, world::party::kMaxPartyMembers> members{};
  const size_t count = FindAffectedMembers(skill.GetLevelData(level),
                                           affected_member_bits, true, members);
  for (User* member : std::span(members).first(count)) {
    member->ReviveInPlace(skill.skill_id(), level, kReviveFullHpPercent);
  }
}

std::optional<std::string_view> User::CheckSkillUseGates(
    const wz::SkillEntry& skill, const int32_t level,
    const game::skill::SkillUseRequest& request) const {
  if (const std::optional<std::string_view> refused =
          game::job::CheckJobSkillGates(*this, request.skill_id)) {
    return refused;
  }
  if (const game::skill::SkillUseGateFunction gate =
          game::skill::FindSkillUseGate(request.skill_id)) {
    if (const std::optional<std::string_view> reason =
            gate(*this, skill, level, request)) {
      return reason;
    }
  }
  return CheckHeldSkillUseGates(skill, level, request);
}

std::optional<std::string_view> User::CheckHeldSkillUseGates(
    const wz::SkillEntry& skill, const int32_t level,
    const game::skill::SkillUseRequest& request) const {
  if (!game::skill::HasHeldSkillUseGates()) {
    return std::nullopt;
  }
  for (const game::stat::TemporaryStatEntry& entry :
       temporary_stats_.entries()) {
    if (const game::skill::SkillUseGateFunction gate =
            game::skill::FindHeldSkillUseGate(entry.reason)) {
      if (const std::optional<std::string_view> reason =
              gate(*this, skill, level, request)) {
        return reason;
      }
    }
  }
  return std::nullopt;
}

// CWvsContext::OnSkillUseResult 0x16CF270 keeps the hold on 1, ends it on 0
void User::OnSkillUseTick(const wz::SkillEntry& skill,
                          const game::skill::SkillUseRequest& request,
                          const std::chrono::steady_clock::time_point now) {
  using net::packets::wvs_context::SkillUseResult;
  const auto answer = [this](const SkillUseResult result) {
    socket_->SendPacket(
        net::packets::wvs_context::SkillUseResultPacket(result));
  };
  game::combat::KeydownHold* const hold =
      keydown_hold_ && keydown_hold_->skill_id == request.skill_id &&
              !keydown_hold_->released
          ? &*keydown_hold_
          : nullptr;
  const bool held = hold != nullptr;
  const auto end = [&](const std::string_view reason) {
    util::LogDebug("[User] {} skill {} tick ends the hold: {}", character_id_,
                   request.skill_id, reason);
    if (held) {
      OnSkillCancelRequest(request.skill_id);
    }
    answer(SkillUseResult::kEnd);
  };
  if (field_ == nullptr || dead()) {
    end("not alive in a field");
    return;
  }
  if (hold == nullptr) {
    end("no hold of the skill");
    return;
  }
  for (const game::stat::CharacterTemporaryStat disease :
       {game::stat::CharacterTemporaryStat::kSeal,
        game::stat::CharacterTemporaryStat::kStun,
        game::stat::CharacterTemporaryStat::kVampDeath}) {
    if (game::mob::IsMobDiseaseActive(temporary_stats_, disease, now)) {
      end("sealed, stunned or trapped by VampDeath");
      return;
    }
  }
  if (IsMobSkillMorphed(temporary_stats_, now) ||
      IsInMobDarkTornado(temporary_stats_, now)) {
    end("morphed or held by a mob DarkTornado");
    return;
  }
  if (now - last_skill_tick_ < game::constants::kFreezingBreathTickInterval -
                                   game::constants::kFreezingBreathTickSlack) {
    answer(SkillUseResult::kContinue);
    return;
  }
  const game::skill::RequestSkillLevel resolved =
      ResolveRequestSkillLevel(request.skill_id, request.level, now);
  const game::skill::SkillTickFunction tick =
      game::skill::FindSkillTick(request.skill_id);
  if (resolved.refused() || tick == nullptr) {
    end(tick == nullptr ? "no tick rule" : "not learned");
    return;
  }
  last_skill_tick_ = now;
  hold->last_request = now;
  if (!tick(*this, skill, resolved.level, request)) {
    end("its rule ended it");
    return;
  }
  answer(SkillUseResult::kContinue);
}

void User::OnThrowGrenade(const game::combat::ThrowGrenadeRequest& request,
                          const std::chrono::steady_clock::time_point now) {
  const auto drop = [&](const std::string_view reason) {
    util::LogWarn("[User] {} grenade {} of skill {} refused: {}", character_id_,
                  request.key, request.skill_id, reason);
  };
  if (field_ == nullptr || dead()) {
    drop("not alive in a field");
    return;
  }
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(request.skill_id);
  if (skill == nullptr || !game::combat::IsRushBombSkill(request.skill_id)) {
    drop("not a grenade skill");
    return;
  }
  const game::skill::RequestSkillLevel resolved = ResolveRequestSkillLevel(
      request.skill_id, game::skill::kNoSentSkillLevel, now);
  if (resolved.refused()) {
    drop("not learned");
    return;
  }
  const std::optional<game::field::ObjectId> clone =
      FindCloneSummoned(request.summoned_id);
  if (!clone) {
    drop("no clone summon of its skill");
    return;
  }
  const bool proc = game::combat::IsProcRushBombSkill(request.skill_id);
  // A throw an accepted attack paid for may land anywhere in its reach
  const std::optional<game::combat::AttackReach> paid =
      proc ? std::nullopt
           : game::combat::TakePaidGrenade(*this, request.skill_id, now);
  const int32_t offset_x =
      game::combat::GetGrenadeThrowOffsetX(request.skill_id);
  const int32_t thrown_from_x =
      position_.x + (request.left ? -offset_x : offset_x);
  if (std::abs(request.x - thrown_from_x) >
          game::constants::kGrenadeThrowSlack + (paid ? paid->x : 0) ||
      std::abs(request.thrower_y - position_.y) >
          game::constants::kGrenadeThrowSlack) {
    drop("thrown away from the user");
    return;
  }
  if (grenades_.Find(request.key) != nullptr ||
      IsSkillCoolingDown(request.skill_id, now)) {
    drop("a live key or the cooltime");
    return;
  }
  if (const std::optional<std::string_view> refused = CheckSkillUseGates(
          *skill, resolved.level,
          game::skill::SkillUseRequest{.skill_id = request.skill_id,
                                       .level = resolved.level,
                                       .update_time = 0,
                                       .affected_member_bits = std::nullopt,
                                       .summon = std::nullopt,
                                       .target_mobs = {},
                                       .point = std::nullopt,
                                       .bullet_item_id = 0,
                                       .target_pulled = false,
                                       .facing_left = false,
                                       .called_mob = std::nullopt,
                                       .pose_auto_cast = false,
                                       .reserve_teleport = std::nullopt})) {
    drop(*refused);
    return;
  }
  game::combat::ActiveSkillConsume consume{
      .result = game::combat::ConsumeResult::kOk};
  // CheckConsumeForActiveSkill 0x14C1210 costs a clone's throw no MP
  if (!proc && !paid && *clone == 0) {
    consume = CheckActiveSkillConsume(*this, request.skill_id, resolved.level,
                                      now, true);
  }
  if (!consume.ok()) {
    drop(game::combat::ConsumeResultName(consume.result));
    return;
  }
  const wz::SkillLevelData data = skill->GetLevelData(resolved.level);
  const std::chrono::milliseconds time =
      game::combat::GrenadeLife(request.skill_id, data.time());
  const bool bombs =
      game::combat::GetGrenadeExplosionSkill(request.skill_id) != 0;
  const auto life = std::min<std::chrono::milliseconds>(
                        time, game::constants::kGrenadeMaxLife) +
                    game::constants::kGrenadeLifeSlack +
                    (bombs ? game::constants::kGrenadeThrowDelaySlack
                           : std::chrono::milliseconds{0});
  if (!grenades_.Add(game::combat::Grenade{
          .key = request.key,
          .skill_id = request.skill_id,
          .level = resolved.level,
          .expires = now + life,
          .explodes_from =
              now + time - game::constants::kGrenadeExplosionEarlySlack,
          .last_pass = std::nullopt,
          .last_chain = std::nullopt,
          .mob_hits = 0,
          .max_mob_hits = game::combat::IsReflectBombSkill(request.skill_id)
                              ? std::max(data.attack_count(), 1)
                              : 0,
          .x = request.x,
          .y = request.y,
          .travel_x = std::max(data.x(), 0),
          .speed_x = game::combat::GetGrenadeSpeedX(request.skill_id, data.t()),
          .moving_since = now})) {
    drop("no free grenade slot");
    return;
  }
  if (!TakeSkillCooltime(*skill, resolved.level, now)) {
    grenades_.Remove(request.key);
    drop("cooltime");
    return;
  }
  if (consume.mp > 0) {
    IncMp(-consume.mp);
  }
  if (consume.hp > 0) {
    IncHp(-consume.hp);
  }
  PaySurplusSupply(*this, consume.power);
  RunSkillCostPaid(request.skill_id, consume.force, consume.combo, false);
  field_->user_pool().Broadcast(net::packets::user_remote::UserThrowGrenade(
                                    character_id_, request, resolved.level),
                                this);
}

void User::OnShotBodyRequest(const game::field::B2BodyRequest& request,
                             const std::chrono::steady_clock::time_point now) {
  const auto drop = [&](const std::string_view reason) {
    util::LogWarn("[User] {} body of skill {} refused: {}", character_id_,
                  request.skill_id, reason);
  };
  if (field_ == nullptr || dead()) {
    drop("not alive in a field");
    return;
  }
  // The CP 106 shot before it paid the MP and the cooltime
  const std::optional<ShotBodyPermit> permit =
      std::exchange(shot_body_permit_, std::nullopt);
  if (!permit || permit->skill_id != request.skill_id || now > permit->expire) {
    drop("no paid shot of it");
    return;
  }
  field_->field_attack_obj_pool().OnB2BodyRequest(
      *this, request, field_->field_id(), now, field_->user_pool());
}

void User::OnDestroyGrenade(
    const game::combat::DestroyGrenadeRequest& request) {
  if (!grenades_.Remove(request.key) || field_ == nullptr) {
    return;
  }
  field_->user_pool().Broadcast(
      net::packets::user_remote::UserDestroyGrenade(character_id_, request.key),
      this);
}

void User::ClearGrenades() {
  std::array<uint32_t, game::constants::kMaxGrenades> keys{};
  const size_t count = grenades_.TakeAll(keys);
  if (field_ == nullptr) {
    return;
  }
  for (const uint32_t key : std::span(keys).first(count)) {
    field_->user_pool().Broadcast(
        net::packets::user_remote::UserDestroyGrenade(character_id_, key),
        this);
  }
}

bool User::TakeGrenadePass(const game::combat::AttackRequest& request,
                           const wz::SkillLevelData& data,
                           const std::chrono::steady_clock::time_point now) {
  if (!game::combat::IsRushBombSkill(request.skill_id) ||
      grenades_.Find(request.grenade) == nullptr) {
    return false;
  }
  const std::chrono::milliseconds interval =
      std::max(game::combat::GetRushBombPassInterval(request.skill_id,
                                                     data.attack_delay()) -
                   game::constants::kGrenadePassSlack,
               std::chrono::milliseconds::zero());
  return grenades_.TakePass(request.grenade, request.skill_id, interval,
                            request.target_count, now);
}

std::optional<std::string_view> User::CheckAreaDotAttack(
    const game::combat::AttackRequest& request, const wz::SkillLevelData& data,
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || !game::skill::IsAreaDotSkill(request.skill_id)) {
    return "not an area skill";
  }
  if (request.target_count > game::constants::kMaxAreaDotTargets) {
    return "too many targets";
  }
  game::field::AffectedAreaPool& areas = field_->affected_area_pool();
  const auto hit_interval = [&](const game::field::AffectedArea& area) {
    int32_t sub_time = data.sub_time();
    if (sub_time <= 0 && area.skill_id != request.skill_id) {
      const wz::SkillEntry* own = wz::SkillInfo::Get().GetSkill(area.skill_id);
      sub_time = own != nullptr ? own->GetLevelData(area.level).sub_time() : 0;
    }
    const std::chrono::milliseconds spacing =
        sub_time > 0 ? std::chrono::milliseconds(sub_time)
                     : game::constants::kAreaTick;
    return std::max(spacing - game::constants::kAreaDotSlack,
                    std::chrono::milliseconds::zero());
  };
  const game::field::AffectedArea* area =
      areas.Find(static_cast<game::field::ObjectId>(request.affected_area_id));
  if (area == nullptr || area->owner_id != character_id_ ||
      game::skill::GetAreaDotAttackSkill(area->skill_id) != request.skill_id ||
      !area->IsInAttackPhase(now, game::constants::kAreaPhaseSlack)) {
    return "not an own area in its attack phase";
  }
  const std::chrono::milliseconds interval = hit_interval(*area);
  for (const game::combat::AttackTarget& target : request.target_list()) {
    const game::field::FieldPoint point{.x = target.x, .y = target.y};
    if (!area->rect.Contains(point, game::constants::kAreaDotRectSlack)) {
      return "a target outside its area";
    }
    if (!areas.TakeDotHit(area->id, target.mob_id, interval, now)) {
      return "a target hit again before the area's subTime";
    }
  }
  return std::nullopt;
}

void User::UpdateSkillObjects(const std::chrono::steady_clock::time_point now) {
  if (!grenades_.empty()) {
    std::array<uint32_t, game::constants::kMaxGrenades> keys{};
    const size_t count = grenades_.TakeExpired(now, keys);
    for (const uint32_t key : std::span(keys).first(count)) {
      field_->user_pool().Broadcast(
          net::packets::user_remote::UserDestroyGrenade(character_id_, key),
          this);
    }
  }
  if (town_portal_ && now >= town_portal_->portal.expires) {
    town_portal_.reset();
    PublishTownPortal();
  }
}

world::party::TownPortal User::TownPortalData() const {
  if (!town_portal_) {
    return {};
  }
  return world::party::TownPortal{
      .town_id = static_cast<uint32_t>(town_portal_->town_id),
      .field_id = static_cast<uint32_t>(town_portal_->field.field_id),
      .skill_id = town_portal_->portal.skill_id,
      .x = town_portal_->portal.x,
      .y = town_portal_->portal.y};
}

void User::PublishTownPortal() {
  // CField::OnTownPortalChanged 0x791800 picks the door art from LP 107 first
  socket_->SendPacket(net::packets::wvs_context::TownPortal(TownPortalData()));
  if (party_members_.party_id != 0 && world_notifier_ != nullptr) {
    world_notifier_->OnTownPortalChanged(*this, TownPortalData());
  }
}

void User::set_party_members(const world::party::PartyMembers& members) {
  const bool was_in_party = party_members_.party_id != 0;
  const bool party_changed = party_members_.party_id != members.party_id;
  party_members_ = members;
  if (party_changed && field_ != nullptr) {
    field_->open_gate_pool().OnOwnerPartyChanged(
        character_id_, members.party_id, field_->user_pool());
  }
  const bool in_party = members.party_id != 0;
  if (!town_portal_ || was_in_party == in_party) {
    return;
  }
  PublishTownPortal();
}

void User::OpenTownPortal(const int32_t skill_id, const int32_t town_id,
                          const game::field::FieldPoint point,
                          const std::chrono::steady_clock::duration life) {
  if (field_ == nullptr) {
    return;
  }
  CloseTownPortal(game::field::TownPortalRemoveType::kInstant);
  const game::field::TownPortal portal{
      .owner_id = character_id_,
      .skill_id = skill_id,
      .x = static_cast<int16_t>(point.x),
      .y = static_cast<int16_t>(point.y),
      .expires = std::chrono::steady_clock::now() + life};
  field_->town_portal_pool().Create(portal, field_->user_pool());
  town_portal_ = game::field::TownPortalRecord{
      .field = field_->key(), .town_id = town_id, .portal = portal};
  PublishTownPortal();
}

void User::CloseTownPortal(const game::field::TownPortalRemoveType remove) {
  if (!town_portal_) {
    return;
  }
  const game::field::FieldKey door_field = town_portal_->field;
  town_portal_.reset();
  if (field_ != nullptr && field_->key() == door_field) {
    field_->town_portal_pool().Remove(character_id_, remove,
                                      field_->user_pool());
  } else if (world_notifier_ != nullptr) {
    world_notifier_->OnTownPortalRemoved(*this, door_field, remove);
  }
  PublishTownPortal();
}

namespace {

// Map.wz portal type 6 (tp): the town points CField::GetTownPortalPos reads
constexpr int32_t kTownPortalPointType = 6;

// GetTownPortalPos 0x783BF0: point slot, else the first, else none
std::optional<game::field::FieldPoint> FindTownPortalPoint(
    const wz::FieldTemplate& town, const size_t slot) {
  std::optional<game::field::FieldPoint> first;
  size_t index = 0;
  for (const wz::Portal& portal : town.portals()) {
    if (portal.type != kTownPortalPointType) {
      continue;
    }
    const game::field::FieldPoint point{.x = portal.x, .y = portal.y};
    if (index++ == slot) {
      return point;
    }
    if (!first) {
      first = point;
    }
  }
  return first;
}

}  // namespace

std::optional<game::field::TransferTarget> User::OnEnterTownPortalRequest(
    const uint32_t owner_id, const game::field::TownPortalEnterMode mode,
    const std::optional<game::field::TownPortalRecord>& owner_portal) {
  const auto answer = [this] {
    socket_->SendPacket(net::packets::wvs_context::StatChanged(
        *character_data_, 0, ExclRequestAnswer()));
  };
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} door of {} refused: {}", character_id_, owner_id,
                  reason);
    answer();
    return std::nullopt;
  };
  if (field_ == nullptr || dead()) {
    return refuse("not alive in a field");
  }
  if (!owner_portal) {
    return refuse("the owner has no door on this channel");
  }
  const std::optional<size_t> slot = party_members_.FindSlot(owner_id);
  if (owner_id != character_id_ && !slot) {
    return refuse("the owner is not in the party");
  }
  const game::field::FieldPoint position{.x = position_.x, .y = position_.y};
  game::field::TransferTarget target;
  if (mode == game::field::TownPortalEnterMode::kFieldDoor) {
    const game::field::TownPortal* door =
        field_->town_portal_pool().Find(owner_id);
    if (field_->key() != owner_portal->field || door == nullptr) {
      return refuse("no door of the owner in this field");
    }
    if (!game::field::IsInTownPortalRect(
            door->x, door->y, position,
            game::constants::kTownPortalEnterSlack)) {
      return refuse("away from the door");
    }
    const wz::FieldTemplate* town =
        wz::FieldInfo::Get().GetField(owner_portal->town_id);
    if (town == nullptr) {
      return refuse("the door's town is not in Map.wz");
    }
    target.field_id = owner_portal->town_id;
    target.spawn_position = FindTownPortalPoint(*town, slot.value_or(0));
  } else {
    const std::optional<game::field::FieldPoint> point =
        FindTownPortalPoint(field_->field_template(), slot.value_or(0));
    if (field_->field_id() != owner_portal->town_id ||
        field_->instance() != nullptr || !point) {
      return refuse("not the door's town");
    }
    if (!game::field::IsInTownPortalRect(
            point->x, point->y, position,
            game::constants::kTownPortalEnterSlack)) {
      return refuse("away from the town door");
    }
    target.field_id = owner_portal->field.field_id;
    target.instance = owner_portal->field.instance;
    target.spawn_position = game::field::FieldPoint{
        .x = owner_portal->portal.x, .y = owner_portal->portal.y};
  }
  answer();
  return target;
}

void User::OnEnterOpenGateRequest(const uint32_t owner_id,
                                  const game::field::FieldPoint gate,
                                  const game::field::OpenGateSlot from) {
  const auto answer = [this] {
    socket_->SendPacket(net::packets::wvs_context::StatChanged(
        *character_data_, 0, ExclRequestAnswer()));
  };
  if (field_ == nullptr || dead()) {
    util::LogWarn("[User] {} gate of {} refused: not alive in a field",
                  character_id_, owner_id);
    answer();
    return;
  }
  const std::expected<game::field::FieldPoint, std::string_view> destination =
      field_->open_gate_pool().FindDestination(game::field::OpenGateEntry{
          .character_id = character_id_,
          .party_id = party_members_.party_id,
          .owner_id = owner_id,
          .gate = gate,
          .from = from,
          .position = {.x = position_.x, .y = position_.y}});
  if (!destination) {
    util::LogWarn("[User] {} gate of {} refused: {}", character_id_, owner_id,
                  destination.error());
    answer();
    return;
  }
  OnMove(FieldPosition{.x = static_cast<int16_t>(destination->x),
                       .y = static_cast<int16_t>(destination->y),
                       .foothold = 0,
                       .move_action = position_.move_action});
  answer();
}

namespace {

void ArmLapidificationFromStat(User& user,
                               const game::stat::TemporaryStatEntry& entry,
                               const MobSkillVictimClock::time_point now) {
  const std::optional<LapidificationState>& held = user.lapidification();
  user.set_lapidification(
      LapidificationState{.level = game::mob::MobSkillReasonLevel(entry.reason),
                          .phase = entry.value,
                          .started = held.has_value() ? held->started : now,
                          .expire = entry.expire});
}

void ArmVenomSnakeFromStat(User& user,
                           const game::stat::TemporaryStatEntry& entry,
                           const MobSkillVictimClock::time_point now) {
  const int32_t level = game::mob::MobSkillReasonLevel(entry.reason);
  const wz::MobSkillLevelData* data = wz::SkillInfo::Get().GetMobSkillLevelData(
      game::mob::MobSkillIdValue(game::mob::MobSkillId::kVenomSnake), level);
  if (data == nullptr || data->y <= 0) {
    user.set_venom_snake(std::nullopt);
    return;
  }
  const std::optional<VenomSnakeState>& held = user.venom_snake();
  user.set_venom_snake(VenomSnakeState{
      .level = level,
      .next_tick = held.has_value() ? held->next_tick
                                    : now + std::chrono::seconds(data->y),
      .expire = entry.expire});
}

void NoteMobSkillVictimStatSet(
    User& user, const game::stat::CharacterTemporaryStatFlag& flag,
    const MobSkillVictimClock::time_point now) {
  using game::mob::MobSkillId;
  using game::stat::CharacterTemporaryStat;
  const game::stat::TemporaryStats& temporary = user.temporary_stats();
  if (flag.Test(CharacterTemporaryStat::kLapidification)) {
    const game::stat::TemporaryStatEntry* entry =
        temporary.Get(CharacterTemporaryStat::kLapidification);
    if (entry != nullptr && game::mob::IsMobSkillReason(
                                entry->reason, MobSkillId::kLapidification)) {
      ArmLapidificationFromStat(user, *entry, now);
    }
  }
  if (flag.Test(CharacterTemporaryStat::kVenomSnake)) {
    const game::stat::TemporaryStatEntry* entry =
        temporary.Get(CharacterTemporaryStat::kVenomSnake);
    if (entry != nullptr &&
        game::mob::IsMobSkillReason(entry->reason, MobSkillId::kVenomSnake)) {
      ArmVenomSnakeFromStat(user, *entry, now);
    }
  }
  if (flag.Test(CharacterTemporaryStat::kExplosion)) {
    const game::stat::TemporaryStatEntry* entry =
        temporary.Get(CharacterTemporaryStat::kExplosion);
    if (entry != nullptr &&
        game::mob::IsMobSkillReason(entry->reason, MobSkillId::kUserBomb)) {
      user.set_user_bomb(
          UserBombState{.level = game::mob::MobSkillReasonLevel(entry->reason),
                        .explode_at = entry->expire});
    }
  }
}

void ForgetEndedMobSkillVictimStates(User& user) {
  using game::stat::CharacterTemporaryStat;
  const game::stat::TemporaryStats& temporary = user.temporary_stats();
  if (user.lapidification().has_value() &&
      temporary.Get(CharacterTemporaryStat::kLapidification) == nullptr) {
    user.set_lapidification(std::nullopt);
  }
  if (user.venom_snake().has_value() &&
      temporary.Get(CharacterTemporaryStat::kVenomSnake) == nullptr) {
    user.set_venom_snake(std::nullopt);
  }
  if (const game::stat::TemporaryStatEntry* bomb =
          temporary.Get(CharacterTemporaryStat::kExplosion);
      user.user_bomb().has_value() &&
      (bomb == nullptr ||
       !game::mob::IsMobSkillReason(bomb->reason,
                                    game::mob::MobSkillId::kUserBomb))) {
    user.set_user_bomb(std::nullopt);
  }
}

constexpr int64_t kLapidificationGaugeFull = 100;
constexpr int64_t kLapidificationGaugeRisePerSecond = 5;

bool LapidificationGaugeFillsByExpiry(const int32_t level) {
  const wz::MobSkillLevelData* data = wz::SkillInfo::Get().GetMobSkillLevelData(
      game::mob::MobSkillIdValue(game::mob::MobSkillId::kLapidification),
      level);
  return data != nullptr &&
         int64_t{data->y} + (kLapidificationGaugeRisePerSecond * data->time) >=
             kLapidificationGaugeFull;
}

void KillOnLapidificationExpiry(User& user, const LapidificationState& ended,
                                const MobSkillVictimClock::time_point now) {
  game::field::Field* field = user.field();
  if (field == nullptr || user.dead() ||
      !LapidificationGaugeFillsByExpiry(ended.level)) {
    return;
  }
  util::LogInfo("[Field {}] {} stayed petrified to the end, killed",
                field->field_id(), user.character_id());
  field->ForceUserDeath(user, game::constants::kSetDeadPlainEffect, now);
}

}  // namespace

void User::SetTemporaryStat(
    const std::span<const game::stat::TemporaryStatEntry> stats) {
  // The client reads no nBuffTimeR, so the server lengthens its own casts
  const game::stat::DurationRate rate{
      .reason = casting_skill_id_,
      .percent = casting_skill_id_ != 0 ? passive_skill_data_.buff_time_r : 0};
  const game::stat::CharacterTemporaryStatFlag flag =
      temporary_stats_.Set(stats, rate);
  SendTemporaryStatSet(flag, true);
}

void User::SetTemporaryStatLocal(
    const std::span<const game::stat::TemporaryStatEntry> stats) {
  SendTemporaryStatSet(temporary_stats_.Set(stats), false);
}

void User::MirrorTemporaryStat(
    const std::span<const game::stat::TemporaryStatEntry> stats) {
  std::ignore = temporary_stats_.Set(stats);
}

void User::SendTemporaryStatSet(
    const game::stat::CharacterTemporaryStatFlag& flag, const bool to_field,
    const bool validate) {
  if (flag.IsEmpty()) {
    return;
  }
  socket_->SendPacket(net::packets::wvs_context::TemporaryStatSet(
      secondary_stat_, temporary_stats_, flag,
      game::stat::TemporaryStatClock::now()));
  ExpectCalcDamageStatSet(flag);
  if (to_field && field_ != nullptr &&
      !game::stat::RemoteTemporaryStatFlag(flag).IsEmpty()) {
    field_->user_pool().BroadcastCoalesced(
        net::packets::user_remote::UserTemporaryStatSet(
            character_id_, secondary_stat_, temporary_stats_),
        this);
  }
  NoteMobSkillVictimStatSet(*this, flag, game::stat::TemporaryStatClock::now());
  if (validate) {
    ValidateStat();
  }
  game::skill::SkillEventData data;
  data.temporary_stat_set.flag = flag;
  game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kTemporaryStatSet,
                              data);
}

// DoActiveSkill 0x154EC75 refuses the recast until LP 44 clears the excl flag
void User::SendQueuedSkillRecast() {
  game::stat::CharacterTemporaryStatFlag flag;
  flag.Set(game::stat::CharacterTemporaryStat::kPoseType);
  socket_->SendPacket(net::packets::wvs_context::TemporaryStatSet(
      secondary_stat_, temporary_stats_, flag,
      game::stat::TemporaryStatClock::now(),
      net::packets::wvs_context::QueuedSkillRecast::kRecast));
}

// The end of CWvsContext::OnTemporaryStatSet 0x16F0B50 and Reset 0x16D3660
void User::ValidateStat() {
  RecalcStats(game::stat::StatLayer::kPassiveSkill);
  if (const uint64_t clamped = ClampHpMpToMax(); clamped != 0) {
    SendStatChanged(clamped);
  }
}

void User::SendTemporaryStatReset(
    const game::stat::CharacterTemporaryStatFlag& flag) {
  ForgetEndedMobSkillVictimStates(*this);
  socket_->SendPacket(net::packets::wvs_context::TemporaryStatReset(
      temporary_stats_, flag, game::stat::TemporaryStatClock::now()));
  ExpectCalcDamageStatSet(flag);
  const game::stat::CharacterTemporaryStatFlag remote =
      game::stat::RemoteTemporaryStatFlag(flag);
  if (field_ != nullptr && !remote.IsEmpty()) {
    field_->user_pool().BroadcastCoalesced(
        net::packets::user_remote::UserTemporaryStatReset(character_id_,
                                                          remote),
        this);
  }
  ValidateStat();
}

// OnTemporaryStatSet 0x16F0B50 / Reset 0x16D3660, only with a CUserLocal
void User::ExpectCalcDamageStatSet(
    const game::stat::CharacterTemporaryStatFlag& flag) {
  const game::stat::TemporaryStatChanges changes =
      temporary_stats_.TakeChanges();
  NoteGuidedBulletStep(changes);
  if (!character_data_sent_ || !game::stat::IsCalcDamageStat(flag)) {
    return;
  }
  // Changes another packet left behind do not describe this one
  if (changes.overflow ||
      changes.flag() != game::stat::WatchedTemporaryStatFlag(flag)) {
    client_calc_damage_values_.ExpectAcknowledgement();
    return;
  }
  client_calc_damage_values_.ExpectAcknowledgement(
      changes, std::chrono::steady_clock::now());
}

void User::ResetTemporaryStat(const int32_t reason) {
  const game::skill::TemporaryStatEndWatch ended(skill_events_,
                                                 temporary_stats_);
  const game::stat::CharacterTemporaryStatFlag flag =
      temporary_stats_.ResetByReason(reason);
  if (!flag.IsEmpty()) {
    SendTemporaryStatReset(flag);
  }
  ended.Fire(*this, game::skill::TemporaryStatEndReason::kCancelled);
}

void User::ApplyRidingField(const int32_t skill_id) {
  if (riding_field_skill_ == skill_id) {
    return;
  }
  ClearRidingField();
  riding_field_skill_ = skill_id;
  if (temporary_stats_.GetValue(
          game::stat::CharacterTemporaryStat::kRideVehicle) != 0) {
    util::LogInfo("[Field] {} keeps vehicle {} over riding field skill {}",
                  character_id_,
                  temporary_stats_.GetReason(
                      game::stat::CharacterTemporaryStat::kRideVehicle),
                  skill_id);
    return;
  }
  MountRidingField();
}

void User::MountRidingField() {
  // A ridingField skill has one level, level/1 with its vehicleID
  constexpr int32_t kRidingFieldSkillLevel = 1;
  const int32_t skill_id = riding_field_skill_;
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  const std::optional<game::skill::BuffPlan> plan =
      skill != nullptr
          ? game::skill::PlanGenericBuff(*skill, kRidingFieldSkillLevel,
                                         game::stat::TemporaryStatClock::now())
          : std::nullopt;
  if (!plan) {
    util::LogWarn("[Field] riding field skill {} mounts no vehicle", skill_id);
    return;
  }
  riding_field_mounted_ = true;
  SetTemporaryStat(plan->entries());
}

void User::ClearRidingField() {
  if (riding_field_skill_ == 0) {
    return;
  }
  const int32_t skill_id = riding_field_skill_;
  riding_field_skill_ = 0;
  if (std::exchange(riding_field_mounted_, false)) {
    ResetTemporaryStat(skill_id);
  }
}

void User::ResetTemporaryStatByStat(
    const game::stat::CharacterTemporaryStat stat) {
  const game::skill::TemporaryStatEndWatch ended(skill_events_,
                                                 temporary_stats_);
  const game::stat::CharacterTemporaryStatFlag flag =
      temporary_stats_.ResetStat(stat);
  if (!flag.IsEmpty()) {
    SendTemporaryStatReset(flag);
  }
  ended.Fire(*this, game::skill::TemporaryStatEndReason::kCancelled);
}

size_t User::ResetPlayerSkillTemporaryStats() {
  const game::skill::TemporaryStatEndWatch ended(skill_events_,
                                                 temporary_stats_);
  game::stat::CharacterTemporaryStatFlag flag;
  size_t reasons = 0;
  const wz::SkillInfo& skills = wz::SkillInfo::Get();
  while (true) {
    const auto entries = temporary_stats_.entries();
    const auto found = std::ranges::find_if(
        entries, [&](const game::stat::TemporaryStatEntry& entry) {
          const wz::SkillEntry* skill =
              entry.reason > 0 &&
                      !game::stat::IsSoulGaugeTemporaryStat(entry.stat)
                  ? skills.GetSkill(entry.reason)
                  : nullptr;
          return skill != nullptr && !skill->not_removed_by_dispel();
        });
    if (found == entries.end()) {
      break;
    }
    flag |= temporary_stats_.ResetByReason(found->reason);
    ++reasons;
  }
  if (!flag.IsEmpty()) {
    SendTemporaryStatReset(flag);
  }
  ended.Fire(*this, game::skill::TemporaryStatEndReason::kCancelled);
  return reasons;
}

void User::SetLarknessState(const game::stat::LarknessState& state) {
  temporary_stats_.SetLarknessState(state);
  socket_->SendPacket(net::packets::user::ChangeLarknessStack(state));
}

void User::SetMobZoneState(const uint32_t mob_id, const bool in) {
  using game::stat::CharacterTemporaryStat;
  if (!temporary_stats_.SetMobZoneStateMob(mob_id, in)) {
    return;
  }
  if (temporary_stats_.mob_zone_state().empty()) {
    const game::stat::CharacterTemporaryStatFlag flag =
        temporary_stats_.ResetStat(CharacterTemporaryStat::kMobZoneState);
    if (!flag.IsEmpty()) {
      SendTemporaryStatReset(flag);
    }
    return;
  }
  if (temporary_stats_.IsSet(CharacterTemporaryStat::kMobZoneState)) {
    // A changed set needs the whole list again, so resend the same entry
    const game::stat::TemporaryStatEntry held =
        *temporary_stats_.Get(CharacterTemporaryStat::kMobZoneState);
    SetTemporaryStat(std::span(&held, 1));
    return;
  }
  const std::chrono::milliseconds duration{
      game::constants::kMobZoneStateDurationMs};
  const game::stat::TemporaryStatEntry entry{
      .stat = CharacterTemporaryStat::kMobZoneState,
      .value = game::constants::kMobZoneStateOn,
      .duration_ms = game::constants::kMobZoneStateDurationMs,
      .expire = game::stat::TemporaryStatClock::now() + duration};
  SetTemporaryStat(std::span(&entry, 1));
}

void User::UpdateTemporaryStats(
    const std::chrono::steady_clock::time_point now) {
  if (!skill_events_.Get(game::skill::SkillEvent::kFieldTick).empty()) {
    game::skill::SkillEventData data;
    game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kFieldTick,
                                data);
  }
  if (temporary_stats_.empty()) {
    return;
  }
  if (const game::stat::TemporaryStatEntry* regen =
          temporary_stats_.Get(game::stat::CharacterTemporaryStat::kRegen)) {
    HealRegen(*regen, now);
  }
  if (!temporary_stats_.HasExpired(now)) {
    return;
  }
  game::skill::SkillEventData expiring;
  game::skill::RunSkillEvents(
      *this, game::skill::SkillEvent::kTemporaryStatExpiring, expiring);
  const game::skill::TemporaryStatEndWatch ended(skill_events_,
                                                 temporary_stats_);
  const std::optional<LapidificationState> lapidified = lapidification_;
  const game::stat::CharacterTemporaryStatFlag flag =
      temporary_stats_.ResetExpired(now);
  if (!flag.IsEmpty()) {
    SendTemporaryStatReset(flag);
  }
  ended.Fire(*this, game::skill::TemporaryStatEndReason::kExpired);
  if (lapidified.has_value() &&
      flag.Test(game::stat::CharacterTemporaryStat::kLapidification)) {
    KillOnLapidificationExpiry(*this, *lapidified, now);
  }
}

void User::CheckTemporaryStatDuration() {
  const auto now = game::stat::TemporaryStatClock::now();
  if (user_bomb_.has_value() && now >= user_bomb_->explode_at &&
      field_ != nullptr) {
    field_->ExplodeUserBomb(character_id_, now);
  }
  if (!temporary_stats_.HasCheckedByTime(now)) {
    return;
  }
  game::skill::SkillEventData expiring;
  game::skill::RunSkillEvents(
      *this, game::skill::SkillEvent::kTemporaryStatExpiring, expiring);
  const game::skill::TemporaryStatEndWatch ended(skill_events_,
                                                 temporary_stats_);
  const std::optional<LapidificationState> lapidified = lapidification_;
  const game::stat::CharacterTemporaryStatFlag flag =
      temporary_stats_.ResetCheckedByTime(now);
  if (!flag.IsEmpty()) {
    SendTemporaryStatReset(flag);
  }
  ended.Fire(*this, game::skill::TemporaryStatEndReason::kExpired);
  if (lapidified.has_value() &&
      flag.Test(game::stat::CharacterTemporaryStat::kLapidification)) {
    KillOnLapidificationExpiry(*this, *lapidified, now);
  }
}

const game::summoned::Summoned* User::CreateSummoned(
    const wz::SkillEntry& skill, const int32_t level,
    const game::skill::SkillUseRequest& request) {
  return CreateSummoned(skill, level, request,
                        game::summoned::GetDefaultSummonedType(skill));
}

const game::summoned::Summoned* User::CreateSummoned(
    const wz::SkillEntry& skill, const int32_t level,
    const game::skill::SkillUseRequest& request,
    const game::summoned::SummonedType type) {
  if (field_ == nullptr || !request.summon || level < 1 ||
      std::cmp_greater(level, std::numeric_limits<uint8_t>::max())) {
    return nullptr;
  }
  static_cast<void>(RemoveSummoned(
      skill.skill_id(), game::summoned::SummonedLeaveType::kDefault));
  // CSummoned::PrepareActionLayer 0xD4FC65 draws a summon cast at a mob as it
  std::optional<game::summoned::SummonedShowMob> show_mob;
  if (const game::mob::Mob* mob =
          request.summon->target_mob_id != 0
              ? field_->mob_pool().Find(request.summon->target_mob_id)
              : nullptr) {
    show_mob = game::summoned::SummonedShowMob{
        .template_id = static_cast<uint32_t>(mob->template_id()),
        .fly = mob->mob_template().fly_speed() > 0};
  }
  return field_->summoned_pool().Create(
      *field_, *this, skill, static_cast<uint8_t>(level),
      request.summon->position, type, game::summoned::SummonedClock::now(),
      std::nullopt, show_mob);
}

void User::CreateCastSummoned(const wz::SkillEntry& skill, const int32_t level,
                              const game::skill::SkillUseRequest& request) {
  const game::summoned::SummonedCastFunction cast =
      game::summoned::FindSummonedCast(skill.skill_id());
  if (cast == nullptr) {
    static_cast<void>(CreateSummoned(skill, level, request));
    return;
  }
  if (field_ == nullptr || !request.summon) {
    return;
  }
  const game::summoned::SummonedCast picked = cast(*this, skill, level);
  for (size_t index = 0; index < picked.ids().size(); ++index) {
    const int32_t skill_id = picked.ids()[index];
    const wz::SkillEntry* summoned = wz::SkillInfo::Get().GetSkill(skill_id);
    const std::optional<uint8_t> cast_level = picked.levels[index];
    const int32_t summoned_level = cast_level ? int32_t{*cast_level} : level;
    if (summoned == nullptr || !game::summoned::IsSummonedSkill(skill_id) ||
        AddSummoned(*summoned, summoned_level,
                    picked.positions[index].value_or(request.summon->position),
                    game::summoned::GetDefaultSummonedType(*summoned),
                    picked.bounds) == nullptr) {
      util::LogWarn("[User] {} cast {} could not create summon {}",
                    character_id_, skill.skill_id(), skill_id);
    }
  }
}

const game::summoned::Summoned* User::AddSummoned(
    const wz::SkillEntry& skill, const int32_t level,
    const game::summoned::SummonedPosition& position) {
  return AddSummoned(skill, level, position,
                     game::summoned::GetDefaultSummonedType(skill));
}

const game::summoned::Summoned* User::AddSummoned(
    const wz::SkillEntry& skill, const int32_t level,
    const game::summoned::SummonedPosition& position,
    const game::summoned::SummonedType type,
    const std::optional<game::summoned::SummonedBounds>& bounds) {
  if (field_ == nullptr || level < 1 ||
      std::cmp_greater(level, std::numeric_limits<uint8_t>::max())) {
    return nullptr;
  }
  return field_->summoned_pool().Create(
      *field_, *this, skill, static_cast<uint8_t>(level), position, type,
      game::summoned::SummonedClock::now(), bounds);
}

bool User::RemoveSummonedById(const game::field::ObjectId summoned_id,
                              const game::summoned::SummonedLeaveType leave) {
  if (field_ == nullptr) {
    return false;
  }
  const std::optional<game::field::RemovedSummoned> removed =
      field_->summoned_pool().RemoveOwnedById(character_id_, summoned_id, leave,
                                              field_->user_pool());
  if (!removed) {
    return false;
  }
  OnSummonedRemoved(removed->summoned, removed->leave);
  return true;
}

bool User::RemoveSummoned(const int32_t skill_id,
                          const game::summoned::SummonedLeaveType leave) {
  if (field_ == nullptr) {
    return false;
  }
  game::field::RemovedSummonedList removed;
  const size_t count = field_->summoned_pool().RemoveOwned(
      character_id_, skill_id, leave, field_->user_pool(), removed);
  for (const game::field::RemovedSummoned& left :
       std::span(removed).first(count)) {
    OnSummonedRemoved(left.summoned, left.leave);
  }
  return count > 0;
}

void User::RemoveAllSummoned(const game::summoned::SummonedLeaveType leave) {
  static_cast<void>(RemoveSummoned(game::field::kAllSummonedSkills, leave));
  DropCarriedSummoned(leave);
}

const game::summoned::Summoned* User::FindSummoned(
    const int32_t skill_id) const {
  if (field_ == nullptr) {
    return nullptr;
  }
  return std::as_const(*field_).summoned_pool().FindOwned(character_id_,
                                                          skill_id);
}

bool User::SetSummonedType(const int32_t skill_id,
                           const game::summoned::SummonedType type) {
  if (field_ == nullptr) {
    return false;
  }
  game::summoned::Summoned* summoned =
      field_->summoned_pool().FindOwned(character_id_, skill_id);
  if (summoned == nullptr) {
    return false;
  }
  summoned->ChangeType(type);
  // CSummoned::ChangeType 0xD63520 runs CSummoned::Init again for the type
  summoned->set_attack_damage(game::combat::GetSummonedInitDamage(
      game::combat::CharacterDataSkillSource(*character_data_), skill_id,
      summoned->skill_level(),
      static_cast<int32_t>(std::to_underlying(type.assist_type))));
  return true;
}

bool User::StickSummoned(const game::field::ObjectId summoned_id,
                         const game::summoned::SummonedType type,
                         const uint32_t mob_id) {
  if (field_ == nullptr) {
    return false;
  }
  game::summoned::Summoned* summoned =
      field_->summoned_pool().Find(summoned_id);
  if (summoned == nullptr || summoned->owner_id() != character_id_) {
    return false;
  }
  summoned->ChangeType(type);
  summoned->set_target_mob_id(mob_id);
  // CSummoned::OnAttackDone 0xD473E2 switches the assist type it attacks with
  summoned->set_attack_damage(game::combat::GetSummonedInitDamage(
      game::combat::CharacterDataSkillSource(*character_data_),
      summoned->skill_id(), summoned->skill_level(),
      static_cast<int32_t>(std::to_underlying(type.assist_type))));
  return true;
}

void User::OnSummonedRemoved(const game::summoned::Summoned& summoned,
                             const game::summoned::SummonedLeaveType leave) {
  game::skill::SkillEventData data;
  data.subject_skill_id = summoned.skill_id();
  data.summoned_removed = {.summoned = &summoned, .leave = leave};
  game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kSummonedRemoved,
                              data);
}

void User::OnSummonedAssistAttackDone(
    const game::summoned::Summoned& summoned) {
  game::skill::SkillEventData data;
  data.subject_skill_id = summoned.skill_id();
  game::skill::RunSkillEvents(
      *this, game::skill::SkillEvent::kSummonedAssistAttackDone, data);
}

void User::OnSummonedDecoyHit(const game::field::SummonedDecoyHit& hit) {
  if (field_ == nullptr) {
    return;
  }
  const game::summoned::Summoned* summoned = FindSummoned(hit.skill_id);
  if (hit.taken > 0 && summoned != nullptr &&
      summoned->id() == hit.summoned_id) {
    game::skill::SkillEventData data;
    data.subject_skill_id = hit.skill_id;
    data.summoned_hit = {
        .summoned = summoned, .mob_id = hit.mob_id, .damage = hit.taken};
    game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kSummonedHit,
                                data);
  }
  if (hit.dead) {
    std::ignore = RemoveSummoned(
        hit.skill_id, game::summoned::SummonedLeaveType::kSummonedDead);
  }
}

void User::DropCarriedSummoned(const game::summoned::SummonedLeaveType leave) {
  const std::vector<game::summoned::Summoned> dropped =
      std::exchange(carried_summoned_, {});
  for (const game::summoned::Summoned& summoned : dropped) {
    OnSummonedRemoved(summoned, leave);
  }
}

// The client never heals from Regen, only GetRemainTime 0x40CCF0 reads it
void User::HealRegen(const game::stat::TemporaryStatEntry& regen,
                     const std::chrono::steady_clock::time_point now) {
  constexpr auto kInterval = game::constants::kRegenHealInterval;
  const auto start =
      regen.expire - std::chrono::milliseconds(regen.duration_ms);
  if (next_regen_heal_ <= start) {
    const auto elapsed = now - start;
    next_regen_heal_ = start + kInterval * (elapsed / kInterval + 1);
  }
  int64_t heal = 0;
  while (next_regen_heal_ <= now && next_regen_heal_ <= regen.expire) {
    heal += regen.value;
    next_regen_heal_ += kInterval;
  }
  HealOverTime(heal);
}

void User::HealOverTime(const int64_t heal) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (heal <= 0 || stat.hp <= 0) {
    return;
  }
  const int32_t before = stat.hp;
  IncHp(util::ClampToInt32(heal));
  const int32_t healed = stat.hp - before;
  if (healed <= 0) {
    return;
  }
  socket_->SendPacket(net::packets::user::UserEffectLocalIncDecHpRegen(healed));
  if (field_ != nullptr) {
    field_->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteIncDecHpRegen(character_id_,
                                                          healed),
        this);
  }
}

void User::LoadSkillCooltimes(const std::chrono::steady_clock::time_point now) {
  for (const game::character::SkillCooltime& stored :
       character_data_->records().skill_cooltimes) {
    if (stored.remain > 0) {
      skill_cooltimes_.push_back(SkillCooltime{
          .skill_id = stored.skill_id,
          .ready = now + std::chrono::seconds(
                             static_cast<int64_t>(stored.remain) *
                             SkillCooltimeRemainUnit(stored.skill_id))});
    }
  }
}

void User::StoreSkillCooltimes(
    const std::chrono::steady_clock::time_point now) {
  StoreSkillCooltimesTo(character_data_->mutable_records().skill_cooltimes,
                        now);
}

void User::StoreSkillCooltimesTo(
    std::vector<game::character::SkillCooltime>& stored,
    const std::chrono::steady_clock::time_point now) const {
  stored.clear();
  for (const SkillCooltime& cooltime : skill_cooltimes_) {
    if (cooltime.ready <= now) {
      continue;
    }
    const int64_t unit = SkillCooltimeRemainUnit(cooltime.skill_id);
    const int64_t seconds =
        std::chrono::ceil<std::chrono::seconds>(cooltime.ready - now).count();
    stored.push_back(game::character::SkillCooltime{
        .skill_id = cooltime.skill_id,
        .remain = util::ClampToInt32((seconds + unit - 1) / unit)});
  }
  std::ranges::sort(stored, {}, &game::character::SkillCooltime::skill_id);
}

void User::RecalcStats(const game::stat::StatLayer from) {
  if (character_data_ == nullptr) {
    return;
  }
  const game::character::CharacterData& character = *character_data_;
  const int64_t now = util::NowUnixMillis();
  if (from == game::stat::StatLayer::kPassiveSkill) {
    // UpdatePassiveSkillData 0x152C360 reads the last ValidateStat's gear
    game::skill::BuildSkillLevelBonus(character, real_equip_skill_bonus_,
                                      equipped_set_items_, temporary_stats_,
                                      skill_level_bonus_scratch_);
    std::swap(character_data_->mutable_skill_level_bonus(),
              skill_level_bonus_scratch_);
    game::stat::PassiveSkillContext context{
        .guild_skills = guild_membership_.skill_view(),
        .farm_potential_time = farm_potential_time_,
        .skill_values = &skill_values_,
        .ps_enchant_skill = real_equip_ps_enchant_skill_,
        .now = now};
    passive_skill_data_.Update(character, temporary_stats_, context);
    if (game::job::IsZeroJob(character.character_stat().job)) {
      if (zero_sub_passive_skill_data_ == nullptr) {
        zero_sub_passive_skill_data_ =
            std::make_unique<game::stat::PassiveSkillData>();
      }
      context.zero_sub = true;
      zero_sub_passive_skill_data_->Update(character, temporary_stats_,
                                           context);
    } else {
      zero_sub_passive_skill_data_.reset();
    }
  }
  // ValidateStat 0x16A2CF0: the Additional block, the real equip, the sets
  additional_item_effect_ =
      game::stat::ValidateAdditionalItemEffect(character, now);
  const game::stat::ItemOptionContext options = MakeItemOptionContext(now);
  const game::stat::EquippedItems equipped = game::stat::GetRealEquip(
      game::stat::RealEquipInput{.character = character,
                                 .temporary = &temporary_stats_,
                                 .psd = &passive_skill_data_,
                                 .additional = &additional_item_effect_,
                                 .options = options});
  equipped_set_items_ = game::stat::CheckEquippedSetItem(character, equipped);
  real_equip_skill_bonus_ = game::skill::GetRealEquipSkillBonus(equipped);
  real_equip_ps_enchant_skill_ = game::stat::GetPsEnchantApplySkill(equipped);
  worn_soul_weapon_ = game::item::FindWornSoulWeapon(equipped);
  defense_options_ =
      game::combat::MakeDefenseOptions(equipped, options.field_type);
  const int32_t old_max_hp = basic_stat_.mhp;
  if (from <= game::stat::StatLayer::kBasic) {
    // ValidateStat 0x16A2CF0 hands BasicStat the SecondaryStat of the last pass
    basic_stat_.SetFrom(character, equipped, equipped_set_items_, forced_stat_,
                        temporary_stats_, passive_skill_data_, secondary_stat_,
                        options);
    if (basic_stat_.mhp != old_max_hp) {
      SendPartyHP();
    }
  }
  secondary_stat_.SetFrom(character, basic_stat_, equipped, equipped_set_items_,
                          forced_stat_, options);
  skill_events_.Rebuild(character, temporary_stats_, skill_values_);
  SyncSetItemSkills();
  SyncDecentSkills();
  SyncSoulSkill();
  SyncSoulWeapon();
  if (basic_stat_.mhp != old_max_hp && field_ != nullptr && !entering_field_) {
    game::skill::SkillEventData changed;
    changed.max_hp_changed = {.old_max_hp = old_max_hp,
                              .new_max_hp = basic_stat_.mhp};
    game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kMaxHpChanged,
                                changed);
  }
}

void User::OnRequestSetHpBaseDamage() {
  if (field_ == nullptr) {
    return;
  }
  game::skill::SkillEventData requested;
  requested.max_hp_changed = {.old_max_hp = basic_stat_.mhp,
                              .new_max_hp = basic_stat_.mhp};
  game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kMaxHpChanged,
                              requested);
}

void User::SyncSetItemSkills() {
  if (syncing_set_item_skills_ || character_data_ == nullptr) {
    return;
  }
  using game::character::SkillRecord;
  std::array<SkillRecord, kMaxSetItemSkills> desired{};
  size_t desired_count = 0;
  game::stat::ForEachActiveSetEffect(
      equipped_set_items_, [&](const game::stat::EquippedSetItem& set,
                               const wz::SetItemEffect& effect) {
        for (const wz::SetItemActiveSkill& skill : effect.active_skills) {
          const std::span<SkillRecord> wanted =
              std::span(desired).first(desired_count);
          if (const auto found =
                  std::ranges::find(wanted, skill.id, &SkillRecord::skill_id);
              found != wanted.end()) {
            found->level = std::max(found->level, skill.level);
            continue;
          }
          if (desired_count == desired.size()) {
            util::LogError("[User] {} set {} skill {} dropped: too many",
                           character_id_, set.info->set_item_id, skill.id);
            continue;
          }
          desired[desired_count++] = SkillRecord{.skill_id = skill.id,
                                                 .level = skill.level,
                                                 .master_level = 0,
                                                 .date_expire = 0};
        }
      });
  const std::span<const SkillRecord> wanted =
      std::span(desired).first(desired_count);
  const std::span<const int32_t> set_skill_ids =
      wz::ItemInfo::Get().set_item_active_skill_ids();
  std::array<SkillRecord, kMaxSetItemSkillChanges> changes{};
  size_t change_count = 0;
  const auto add_change = [&](const SkillRecord& change) {
    if (change_count == changes.size()) {
      util::LogError("[User] {} set skill {} change dropped: too many",
                     character_id_, change.skill_id);
      return;
    }
    changes[change_count++] = change;
  };
  const std::span<const SkillRecord> records = character_data_->skill_records();
  for (const SkillRecord& record : records) {
    if (std::ranges::binary_search(set_skill_ids, record.skill_id) &&
        !std::ranges::contains(wanted, record.skill_id,
                               &SkillRecord::skill_id)) {
      add_change(SkillRecord{.skill_id = record.skill_id,
                             .level = kRemovedSkillRecordLevel,
                             .master_level = 0,
                             .date_expire = 0});
    }
  }
  for (const SkillRecord& skill : wanted) {
    const auto found = std::ranges::lower_bound(records, skill.skill_id, {},
                                                &SkillRecord::skill_id);
    if (found == records.end() || found->skill_id != skill.skill_id ||
        found->level != skill.level || found->master_level != 0 ||
        found->date_expire != 0) {
      add_change(skill);
    }
  }
  if (change_count == 0) {
    return;
  }
  const std::span<const SkillRecord> applied =
      std::span(changes).first(change_count);
  for (const SkillRecord& change : applied) {
    if (change.level == kRemovedSkillRecordLevel) {
      character_data_->RemoveSkillRecord(change.skill_id);
    } else {
      character_data_->SetSkillRecord(change);
    }
  }
  MarkDirty();
  if (field_ != nullptr && socket_ != nullptr) {
    socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
        *character_data_, applied, false, kShowSetItemSkillChatLog));
  }
  // OnChangeSkillRecordResult 0x16FF570 rebuilds the passives once more
  const util::ScopedFlag syncing(syncing_set_item_skills_);
  RecalcStats(game::stat::StatLayer::kPassiveSkill);
}

void User::SyncDecentSkills() {
  if (syncing_decent_skills_ || character_data_ == nullptr) {
    return;
  }
  using game::character::SkillRecord;
  using game::skill::DecentSkill;
  const int32_t job = character_data_->character_stat().job;
  std::array<SkillRecord, game::skill::kDecentSkillCount> desired{};
  size_t desired_count = 0;
  for (size_t index = 0; index < game::skill::kDecentSkillCount; ++index) {
    const int32_t level = real_equip_skill_bonus_.decent_levels.at(index);
    const int32_t skill_id =
        game::skill::GetDecentSkillOfJob(job, static_cast<DecentSkill>(index));
    if (level > 0 && skill_id != 0) {
      desired[desired_count++] = SkillRecord{.skill_id = skill_id,
                                             .level = level,
                                             .master_level = 0,
                                             .date_expire = 0};
    }
  }
  const std::span<const SkillRecord> wanted =
      std::span(desired).first(desired_count);
  std::array<SkillRecord, kMaxDecentSkillChanges> changes{};
  size_t change_count = 0;
  const auto add_change = [&](const SkillRecord& change) {
    if (change_count == changes.size()) {
      util::LogError("[User] {} Decent skill {} change dropped: too many",
                     character_id_, change.skill_id);
      return;
    }
    changes[change_count++] = change;
  };
  for (const SkillRecord& record : character_data_->skill_records()) {
    if (game::skill::GetDecentSkill(record.skill_id) &&
        !std::ranges::contains(wanted, record.skill_id,
                               &SkillRecord::skill_id)) {
      add_change(SkillRecord{.skill_id = record.skill_id,
                             .level = kRemovedSkillRecordLevel,
                             .master_level = 0,
                             .date_expire = 0});
    }
  }
  for (const SkillRecord& skill : wanted) {
    const SkillRecord* record = character_data_->GetSkillRecord(skill.skill_id);
    if (record == nullptr || record->level != skill.level ||
        record->master_level != 0 || record->date_expire != 0) {
      add_change(skill);
    }
  }
  if (change_count == 0) {
    return;
  }
  const std::span<const SkillRecord> applied =
      std::span(changes).first(change_count);
  for (const SkillRecord& change : applied) {
    if (change.level == kRemovedSkillRecordLevel) {
      character_data_->RemoveSkillRecord(change.skill_id);
    } else {
      character_data_->SetSkillRecord(change);
    }
  }
  MarkDirty();
  util::LogDebug("[User] {} Decent skills: {} record changes", character_id_,
                 change_count);
  if (field_ != nullptr && socket_ != nullptr &&
      field_->user_pool().Find(character_id_) == this) {
    socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
        *character_data_, applied, false, kShowSetItemSkillChatLog));
  }
  const util::ScopedFlag syncing(syncing_decent_skills_);
  RecalcStats(game::stat::StatLayer::kPassiveSkill);
}

game::stat::ItemOptionContext User::MakeItemOptionContext(
    const int64_t now) const {
  using game::stat::CharacterTemporaryStat;
  return game::stat::ItemOptionContext{
      .now = now,
      .field_type =
          field_ != nullptr ? field_->field_template().field_type() : 0,
      .dispel_item_option =
          temporary_stats_.GetValue(CharacterTemporaryStat::kDispelItemOption),
      .dispel_item_option_by_field = temporary_stats_.GetValue(
          CharacterTemporaryStat::kDispelItemOptionByField),
      .ride_vehicle_id =
          temporary_stats_.GetValue(CharacterTemporaryStat::kRideVehicle),
  };
}

// CWvsContext::OnStatChanged 0x170D6F0 always reruns ValidateStat
void User::SendStatChanged(const uint64_t flags) {
  uint64_t sent = flags;
  // Inferred resend: OnStatChanged 0x17109C0 reloads card skills on kCharCard
  if ((flags & (cs::kLev | cs::kJob)) != 0 &&
      character_data_->IsInCharacterCardDeck()) {
    sent |= cs::kCharCard;
  }
  if ((sent & cs::kCharCard) != 0) {
    RecalcStats(game::stat::StatLayer::kPassiveSkill);
    sent |= ClampHpMpToMax();
  } else if ((flags & kValidateStatFlags) != 0) {
    RecalcStats(game::stat::StatLayer::kBasic);
    sent |= ClampHpMpToMax();
  }
  socket_->SendPacket(net::packets::wvs_context::StatChanged(
      *character_data_, sent, net::packets::wvs_context::StatChangedExtra{}));
  RunStatChangedEvents(sent);
}

bool User::SetLevel(const uint8_t level) {
  if (level < 1 || level > game::character::kMaxLevel) {
    return false;
  }
  CharacterStat& stat = character_data_->mutable_character_stat();
  const uint8_t old_level = stat.level;
  stat.level = level;
  stat.exp = 0;
  MarkDirty();
  RecalcStatsForLevelChange(old_level);
  SendStatChanged(cs::kLev | cs::kExp);
  if (world_notifier_ != nullptr) {
    world_notifier_->OnLevelOrJobChanged(*this);
  }
  if (level > old_level && field_ != nullptr) {
    field_->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemote(
            character_id_, net::packets::user::UserEffectType::kLevelUp),
        this);
  }
  if (level > old_level) {
    PlayAndroidAction(game::constants::AndroidActionSet::kLevelUp);
  }
  return true;
}

namespace {

using game::character::CharacterData;
using game::inventory::InventoryType;

constexpr int32_t kItemCategoryDivisor = 10000;

int32_t ParseQuestInt(const std::string_view value) {
  int32_t parsed = 0;
  std::from_chars(value.data(), value.data() + value.size(), parsed);
  return parsed;
}

bool HoldsItem(const CharacterData& character, const int16_t position,
               const int32_t item_id) {
  const game::item::ItemSlot* slot =
      character.GetItem(InventoryType::kInstall, position);
  return slot != nullptr && game::item::Base(*slot).item_id == item_id;
}

bool InInstallSlots(const CharacterData& character, const int32_t position) {
  return position >= 1 &&
         std::cmp_less_equal(
             position,
             character.inventory(InventoryType::kInstall).slot_count());
}

bool Throttled(const std::chrono::steady_clock::time_point last,
               const std::chrono::steady_clock::time_point now) {
  return now - last < kActiveLookChangeInterval;
}

// CWvsContext::SendEmotionChange 0x16FFAE6 waits 2000 ms after the last one
constexpr auto kEmotionChangeInterval = std::chrono::milliseconds(2000);

// CField::SendTransferChannelRequest 0x78F5C6: CanSendExclRequest(500)
constexpr auto kTransferChannelRequestInterval = std::chrono::milliseconds(500);

}  // namespace

bool IsCustomizeEffectItem(const int32_t item_id) {
  return item_id / kItemCategoryDivisor == kCustomizeEffectItemCategory;
}

int32_t GetDamageSkin(const CharacterData& character) {
  const int32_t basic_eff_skin =
      character.ex().basic_eff_damage_skin.damage_skin_id;
  if (basic_eff_skin > 0) {
    return basic_eff_skin;
  }
  return ParseQuestInt(character.GetQuest(kDamageSkinQuestId));
}

CustomizeEffect GetCustomizeEffect(const CharacterData& character) {
  const int32_t item_id =
      ParseQuestInt(character.GetQuest(kCustomizeEffectQuestId));
  if (item_id != kHalloweenCustomizeEffectItem) {
    return CustomizeEffect{.item_id = item_id, .effect = {}};
  }
  const std::string_view effect =
      character.GetQuestEx(kHalloweenEffectQuestId, kHalloweenEffectKey);
  return CustomizeEffect{.item_id = item_id,
                         .effect = effect.size() >= kHalloweenEffectMinLength
                                       ? effect
                                       : kDefaultHalloweenEffect};
}

bool HasNickItemAt(const CharacterData& character, const int32_t item_id,
                   const int32_t position) {
  if (InInstallSlots(character, position)) {
    return HoldsItem(character, static_cast<int16_t>(position), item_id);
  }
  const std::optional<int16_t> bag_position =
      game::inventory::FromWireBagPosition(InventoryType::kInstall, position);
  return bag_position && HoldsItem(character, *bag_position, item_id);
}

bool HasCustomizeEffectItemAt(const CharacterData& character,
                              const int32_t item_id, const int32_t position) {
  return InInstallSlots(character, position) &&
         HoldsItem(character, static_cast<int16_t>(position), item_id);
}

ActiveLookChange User::SetActiveEffectItem(
    const int32_t item_id, const std::chrono::steady_clock::time_point now) {
  if (item_id != 0 && Throttled(last_effect_item_change_, now)) {
    return ActiveLookChange::kThrottled;
  }
  if (item_id != 0 &&
      (!game::item::IsActiveEffectItem(item_id) ||
       game::inventory::GetItemCount(*character_data_, item_id) <= 0)) {
    return ActiveLookChange::kRejected;
  }
  if (remote_state_.active_effect_item == item_id) {
    return ActiveLookChange::kUnchanged;
  }
  if (item_id != 0) {
    last_effect_item_change_ = now;
  }
  remote_state_.active_effect_item = item_id;
  return ActiveLookChange::kChanged;
}

bool User::StampActiveEffectItemChange(
    const std::chrono::steady_clock::time_point now) {
  if (Throttled(last_effect_item_change_, now)) {
    return false;
  }
  last_effect_item_change_ = now;
  return true;
}

ActiveLookChange User::AnnounceDefaultWing(
    const int32_t item_id, const std::chrono::steady_clock::time_point now) {
  const int32_t job = character_data_->character_stat().job;
  const int32_t wing =
      game::job::GetDefaultWingItem(job, remote_state_.dress_changed);
  if (wing == 0 || item_id != wing ||
      temporary_stats_.GetValue(game::stat::CharacterTemporaryStat::kMorph) !=
          0) {
    return ActiveLookChange::kRejected;
  }
  if (announced_default_wing_ == wing) {
    return ActiveLookChange::kUnchanged;
  }
  const bool follows_dress = game::job::IsAngelicBursterJob(job);
  if (!follows_dress && Throttled(last_default_wing_change_, now)) {
    return ActiveLookChange::kThrottled;
  }
  last_default_wing_change_ = now;
  announced_default_wing_ = wing;
  return ActiveLookChange::kChanged;
}

void User::OnSetDressChangedRequest(
    const bool dressed, const std::chrono::steady_clock::time_point now) {
  if (!game::job::IsAngelicBursterJob(character_data_->character_stat().job)) {
    util::LogWarn("[Channel] character {} refused dress change: not an AB",
                  character_id_);
    return;
  }
  if (remote_state_.dress_changed == dressed) {
    return;
  }
  if (now - previous_dress_change_ < game::constants::kDressChangeWindow) {
    util::LogDebug("[Channel] character {} dress change refused: throttled",
                   character_id_);
    return;
  }
  previous_dress_change_ = last_dress_change_;
  last_dress_change_ = now;
  remote_state_.dress_changed = dressed;
  BroadcastAvatarModified(false);
}

// SendConsumeCashItemUseRequest 0x16B4700 case 125, CItemInfo 0x656160
void User::OnDressUpClotheItemUse(const int16_t position,
                                  const int32_t item_id) {
  const game::item::ItemSlot* slot =
      character_data_->GetItem(InventoryType::kCash, position);
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  const std::optional<int32_t> clothe =
      item != nullptr ? util::ParseInt32(item->dress_upgrade()) : std::nullopt;
  std::string_view refused;
  if (!game::job::IsAngelicBursterJob(character_data_->character_stat().job)) {
    refused = "not an AB";
  } else if (slot == nullptr || game::item::Base(*slot).item_id != item_id) {
    refused = "no outfit at the position";
  } else if (!clothe || *clothe <= 0) {
    refused = "no dressUpgrade";
  }
  if (!refused.empty() || !clothe.has_value()) {
    util::LogInfo("[Item] {} Dress-Up outfit {} at {} refused: {}",
                  character_id_, item_id, position, refused);
    socket_->SendPacket(net::packets::wvs_context::SetExclRequestSent());
    return;
  }
  game::character::DressUpInfo info = character_data_->ex().dress_up_info;
  // The client asks 506 "back to the default outfit?" for the worn one
  info.clothe = info.clothe == *clothe ? 0 : *clothe;
  SetDressUpInfo(info);
  util::LogInfo("[Item] {} Dress-Up outfit {} set clothes {}", character_id_,
                item_id, info.clothe);
  socket_->SendPacket(net::packets::wvs_context::SetExclRequestSent());
}

void User::SetDressUpInfo(const game::character::DressUpInfo& info) {
  character_data_->mutable_ex().dress_up_info = info;
  MarkDirty();
  socket_->SendPacket(net::packets::wvs_context::DressUpInfoModified(
      character_data_->ex().dress_up_info));
  remote_state_.dress_changed = true;
  BroadcastAvatarModified(false);
}

ActiveLookChange User::SetActiveNickItem(
    const int32_t item_id, const int32_t position,
    const std::chrono::steady_clock::time_point now) {
  if (Throttled(last_nick_item_change_, now)) {
    return ActiveLookChange::kThrottled;
  }
  if (item_id != 0 && (!game::item::IsNickItem(item_id) ||
                       !HasNickItemAt(*character_data_, item_id, position))) {
    return ActiveLookChange::kRejected;
  }
  if (item_id != 0) {
    last_nick_item_change_ = now;
  }
  if (game::item::GetActiveNickItem(*character_data_) == item_id) {
    return ActiveLookChange::kUnchanged;
  }
  character_data_->SetQuest(game::item::kActiveNickItemQuestId,
                            std::to_string(item_id));
  MarkDirty();
  // SendActiveNickItemChange 0x16FFFC0 reruns UpdatePassiveSkillData
  ValidateStat();
  return ActiveLookChange::kChanged;
}

std::string_view DamageSkinChangeName(const DamageSkinChange change) {
  switch (change) {
    case DamageSkinChange::kChanged:
      return "changed";
    case DamageSkinChange::kUnchanged:
      return "unchanged";
    case DamageSkinChange::kInvalid:
      return "invalid";
    case DamageSkinChange::kZero:
      return "zero";
    case DamageSkinChange::kBasicEff:
      return "basiceff";
  }
  return "invalid";
}

ActiveLookChange User::SetActiveDamageSkin(
    const int32_t skin, const std::chrono::steady_clock::time_point now) {
  if (!game::constants::IsDamageSkin(skin) ||
      (skin != game::constants::kDefaultDamageSkin &&
       skin != GetDamageSkin(*character_data_))) {
    return ActiveLookChange::kRejected;
  }
  const int32_t shown = active_damage_skin();
  if (shown == skin) {
    active_damage_skin_ = skin;
    return ActiveLookChange::kUnchanged;
  }
  if (Throttled(last_damage_skin_change_, now)) {
    return ActiveLookChange::kThrottled;
  }
  last_damage_skin_change_ = now;
  active_damage_skin_ = skin;
  return ActiveLookChange::kChanged;
}

bool User::TryEmotionChange(const std::chrono::steady_clock::time_point now) {
  if (now - last_emotion_change_ < kEmotionChangeInterval) {
    return false;
  }
  last_emotion_change_ = now;
  return true;
}

namespace {

struct RequestBudget {
  int64_t burst = 0;
  int64_t refill_per_second = 0;
};

// Refills by whole requests, then spends one
bool TakeRequestBudget(const RequestBudget& rule, int64_t& budget,
                       std::chrono::steady_clock::time_point& refilled,
                       const std::chrono::steady_clock::time_point now) {
  const auto refill =
      std::chrono::duration_cast<std::chrono::steady_clock::duration>(
          std::chrono::seconds(1)) /
      rule.refill_per_second;
  if (now > refilled) {
    const auto elapsed = now - refilled;
    const int64_t refills = elapsed / refill;
    if (refills > 0) {
      budget = std::min(rule.burst, budget + std::min(refills, rule.burst));
      refilled += refills * refill;
    }
  }
  if (budget <= 0) {
    return false;
  }
  --budget;
  return true;
}

}  // namespace

bool User::TryFriendRequest(const std::chrono::steady_clock::time_point now) {
  return TakeRequestBudget(
      {.burst = game::constants::kFriendRequestBurst,
       .refill_per_second = game::constants::kFriendRequestRefillPerSecond},
      friend_request_budget_, friend_request_refilled_, now);
}

bool User::IncFriendMax() {
  game::character::CharacterDataEx& ex = character_data_->mutable_ex();
  const int32_t raised =
      int32_t{ex.friend_max} + game::constants::kFriendMaxIncrease;
  if (std::cmp_greater(raised, game::constants::kFriendMaxLimit) ||
      character_data_->character_stat().money <
          game::constants::kFriendMaxIncreaseCost ||
      !IncMoney(-int64_t{game::constants::kFriendMaxIncreaseCost}, false)) {
    socket_->SendPacket(net::packets::wvs_context::FriendResultUnknown(
        world::friends::FriendResult::kIncMaxCountUnknown));
    return false;
  }
  ex.friend_max = static_cast<uint8_t>(raised);
  MarkDirty();
  socket_->SendPacket(
      net::packets::wvs_context::IncMaxCountDone(ex.friend_max));
  return true;
}

namespace {

// SendSitOnPortableChairRequest 0x16A51D1 refuses a chair in field type 61
constexpr int32_t kNoPortableChairFieldType = 61;
// SendSitOnPortableChairRequest 0x16A51F7 allows this chair on noChair fields
constexpr int32_t kNoChairExemptChair = 3010587;
// is_text_chair_item 0x140DBF0: item id / 1000 == 3014
constexpr int32_t kTextChairGroup = 3014;
constexpr int32_t kTextChairGroupDivisor = 1000;
// SetUtilDlg_Input 0x16A5593: 10 characters, 12 for chair 3013749
constexpr size_t kChairMessageMax = 10;
constexpr size_t kLongChairMessageMax = 12;
constexpr int32_t kLongChairMessageChair = 3013749;
// SendSitOnPortableChairRequest 0x16A502A: CanSendExclRequest(500)
constexpr auto kPortableChairRequestInterval = std::chrono::milliseconds(500);
// SetPortableChairStatSetSent 0x148EB50 waits 20000 ms, less transit jitter
constexpr auto kPortableChairStatChangeDelay = std::chrono::milliseconds(18000);
// CUserLocal::SitResult 0x1493D50 x 10 / y 30, widened for unsent moves
constexpr int32_t kFieldSeatRangeX = 100;
constexpr int32_t kFieldSeatRangeY = 50;

bool IsTextChairItem(const int32_t item_id) {
  return item_id / kTextChairGroupDivisor == kTextChairGroup;
}

// CharacterData::GetItemInBag 0x6C2620 reads install bags only, never cash
const game::item::ItemSlot* FindChair(const CharacterData& character,
                                      const PortableChairSitRequest& request) {
  if (request.in_bag) {
    const std::optional<int16_t> bag_position =
        game::inventory::FromWireBagPosition(InventoryType::kInstall,
                                             request.position);
    const game::item::ItemSlot* slot =
        bag_position ? character.GetItem(InventoryType::kInstall, *bag_position)
                     : nullptr;
    return slot != nullptr && !game::item::Base(*slot).IsCashItem() ? slot
                                                                    : nullptr;
  }
  const std::optional<InventoryType> type =
      game::item::GetInventoryType(request.item_id);
  if (!type || request.position < 1 ||
      request.position > std::numeric_limits<int16_t>::max()) {
    return nullptr;
  }
  return character.GetItem(*type, static_cast<int16_t>(request.position));
}

// The client stops at the first missing randEffect child and sends its index
int32_t CountRandEffects(const wz::ItemTemplate& chair) {
  const wz::WzProperty effects = chair.info()["randEffect"];
  int32_t count = 0;
  while (effects && effects[std::to_string(count)]) {
    ++count;
  }
  return count;
}

std::string_view PortableChairRefusal(const CharacterData& character,
                                      const game::field::Field& field,
                                      const PortableChairSitRequest& request) {
  if (character.character_stat().hp <= 0) {
    return "dead";
  }
  if (!game::item::IsPortableChairItem(request.item_id)) {
    return "not a portable chair";
  }
  const game::item::ItemSlot* slot = FindChair(character, request);
  if (slot == nullptr || game::item::Base(*slot).item_id != request.item_id) {
    return "not held at that position";
  }
  const wz::ItemTemplate* chair = wz::ItemInfo::Get().GetItem(request.item_id);
  if (chair == nullptr) {
    return "missing from Item.wz";
  }
  if (chair->req_level() > character.character_stat().level) {
    return "level too low";
  }
  const wz::FieldTemplate& field_template = field.field_template();
  if (field_template.field_type() == kNoPortableChairFieldType ||
      (field_template.no_chair() != 0 &&
       request.item_id != kNoChairExemptChair)) {
    return "not allowed in this field";
  }
  const size_t message_max = request.item_id == kLongChairMessageChair
                                 ? kLongChairMessageMax
                                 : kChairMessageMax;
  if (request.has_message != IsTextChairItem(request.item_id) ||
      request.message.size() > message_max) {
    return "bad message";
  }
  if (request.rand_effect < 0 ||
      request.rand_effect > CountRandEffects(*chair)) {
    return "bad random effect";
  }
  return {};
}

}  // namespace

void User::OnPortableChairSitRequest(
    const PortableChairSitRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr) {
    return;
  }
  if (now - last_portable_chair_request_ < kPortableChairRequestInterval) {
    if (remote_state_.field_seat_id != kNoFieldSeat ||
        remote_state_.portable_chair_id != 0) {
      StandUp();
    } else {
      socket_->SendPacket(
          net::packets::user_pool::UserSitResult(character_id_, kNoFieldSeat));
    }
    return;
  }
  last_portable_chair_request_ = now;
  const std::string_view refusal =
      PortableChairRefusal(*character_data_, *field_, request);
  if (!refusal.empty()) {
    util::LogWarn("[User] {} portable chair {} at {} refused: {}",
                  character_id_, request.item_id, request.position, refusal);
    StandUp();
    return;
  }
  remote_state_.field_seat_id = kNoFieldSeat;
  remote_state_.portable_chair_id = request.item_id;
  remote_state_.portable_chair_msg = request.message;
  remote_state_.chair_rand_effect = request.rand_effect;
  socket_->SendPacket(net::packets::wvs_context::StatChanged(
      *character_data_, 0, ExclRequestAnswer()));
  field_->user_pool().BroadcastCoalesced(
      net::packets::user_pool::UserSetActivePortableChair(*this), this);
}

// SetPortableChairStatSetSent 0x148EB50 sends it once per sit
void User::OnStatChangeByPortableChairRequest(
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || remote_state_.portable_chair_id == 0) {
    util::LogDebug("[User] {} CP 162 while not on a portable chair",
                   character_id_);
    return;
  }
  if (now - last_portable_chair_request_ < kPortableChairStatChangeDelay ||
      portable_chair_stat_change_sit_ == last_portable_chair_request_) {
    util::LogWarn("[User] {} CP 162 on chair {} too early or repeated",
                  character_id_, remote_state_.portable_chair_id);
    return;
  }
  portable_chair_stat_change_sit_ = last_portable_chair_request_;
  util::LogDebug("[User] {} CP 162 on portable chair {}", character_id_,
                 remote_state_.portable_chair_id);
}

void User::OnSitRequest(const int16_t field_seat_id) {
  if (field_ == nullptr) {
    return;
  }
  if (field_seat_id == kNoFieldSeat) {
    StandUp();
    return;
  }
  const std::span<const wz::FieldSeat> seats = field_->field_template().seats();
  const auto seat =
      std::ranges::find(seats, int32_t{field_seat_id}, &wz::FieldSeat::sn);
  if (seat == seats.end() || character_data_->character_stat().hp <= 0 ||
      std::abs(seat->position.x - position_.x) > kFieldSeatRangeX ||
      std::abs(seat->position.y - position_.y) > kFieldSeatRangeY) {
    util::LogWarn("[User] {} seat {} at ({}, {}) refused", character_id_,
                  field_seat_id, position_.x, position_.y);
    StandUp();
    return;
  }
  if (remote_state_.portable_chair_id != 0) {
    remote_state_.portable_chair_id = 0;
    remote_state_.portable_chair_msg.clear();
    remote_state_.chair_rand_effect = 0;
    field_->user_pool().BroadcastCoalesced(
        net::packets::user_pool::UserSetActivePortableChair(*this), this);
  }
  remote_state_.field_seat_id = field_seat_id;
  field_->user_pool().Broadcast(
      net::packets::user_pool::UserSitResult(character_id_, field_seat_id));
}

void User::StandUp() {
  const bool had_chair = remote_state_.portable_chair_id != 0;
  remote_state_.field_seat_id = kNoFieldSeat;
  remote_state_.portable_chair_id = 0;
  remote_state_.portable_chair_msg.clear();
  remote_state_.chair_rand_effect = 0;
  field_->user_pool().Broadcast(
      net::packets::user_pool::UserSitResult(character_id_, kNoFieldSeat));
  if (had_chair) {
    field_->user_pool().BroadcastCoalesced(
        net::packets::user_pool::UserSetActivePortableChair(*this), this);
  }
}

bool User::TryTransferChannelRequest(
    const std::chrono::steady_clock::time_point now) {
  if (now - last_transfer_channel_request_ < kTransferChannelRequestInterval) {
    return false;
  }
  last_transfer_channel_request_ = now;
  return true;
}

int32_t User::active_damage_skin() const {
  return active_damage_skin_.value_or(GetDamageSkin(*character_data_));
}

DamageSkinChange User::SetDamageSkin(const int32_t skin) {
  if (!game::constants::IsDamageSkin(skin)) {
    util::LogWarn("[DamageSkin] {} refused damage skin {}, it has no art",
                  character_id_, skin);
    return DamageSkinChange::kInvalid;
  }
  if (game::job::IsZeroJob(character_data_->character_stat().job)) {
    return DamageSkinChange::kZero;
  }
  if (character_data_->ex().basic_eff_damage_skin.damage_skin_id > 0) {
    util::LogWarn("[DamageSkin] {} refused damage skin {}, BasicEff hides it",
                  character_id_, skin);
    return DamageSkinChange::kBasicEff;
  }
  if (skin == GetDamageSkin(*character_data_)) {
    return DamageSkinChange::kUnchanged;
  }
  SetQuestRecord(kDamageSkinQuestId, std::to_string(skin));
  active_damage_skin_ = skin;
  last_damage_skin_change_ = std::chrono::steady_clock::now();
  const net::OutPacket packet =
      net::packets::user_pool::UserSetDamageSkin(*this);
  if (field_ != nullptr) {
    field_->user_pool().Broadcast(packet);
  } else {
    socket_->SendPacket(packet);
  }
  util::LogInfo("[DamageSkin] {} wears damage skin {}", character_id_, skin);
  return DamageSkinChange::kChanged;
}

ActiveLookChange User::SetCustomizeEffect(
    const int32_t item_id, const int32_t position,
    const std::chrono::steady_clock::time_point now) {
  if (Throttled(last_customize_effect_change_, now)) {
    return ActiveLookChange::kThrottled;
  }
  if (item_id != 0 &&
      (!IsCustomizeEffectItem(item_id) ||
       !HasCustomizeEffectItemAt(*character_data_, item_id, position))) {
    return ActiveLookChange::kRejected;
  }
  if (item_id != 0) {
    last_customize_effect_change_ = now;
  }
  if (GetCustomizeEffect(*character_data_).item_id == item_id) {
    return ActiveLookChange::kUnchanged;
  }
  character_data_->SetQuest(kCustomizeEffectQuestId, std::to_string(item_id));
  MarkDirty();
  return ActiveLookChange::kChanged;
}

namespace {

// CUserLocal::OnQuestResult 0x14C83C0 navigates only while the quest is on
constexpr bool kNoNavigationAfterComplete = false;
// CWvsContext::OnQuestRecordMessage 0x16E86B0 state 0 keeps the completion
constexpr bool kKeepQuestComplete = false;
// OnChangeSkillRecordResult 0x16FF570: a quest skill shows its chat log line
constexpr bool kShowSkillChatLog = true;
// CWvsContext::OnIncEXPMessage 0x1705170: quest EXP goes to the chat log
constexpr bool kQuestExpLastHit = true;
// Act.img quest/<n> state: 0 none, 1 started, 2 completed
constexpr int32_t kActQuestStateNone = 0;
constexpr int32_t kActQuestStatePerform = 1;

int32_t* TraitExp(CharacterStat& stat, const uint64_t flag) {
  switch (flag) {
    case cs::kCharismaExp:
      return &stat.charisma_exp;
    case cs::kInsightExp:
      return &stat.insight_exp;
    case cs::kWillExp:
      return &stat.will_exp;
    case cs::kCraftExp:
      return &stat.craft_exp;
    case cs::kSenseExp:
      return &stat.sense_exp;
    case cs::kCharmExp:
      return &stat.charm_exp;
    default:
      return nullptr;
  }
}

std::optional<uint16_t> QuestIdOf(const int32_t id) {
  if (id <= 0 || std::cmp_greater(id, std::numeric_limits<uint16_t>::max())) {
    return std::nullopt;
  }
  return static_cast<uint16_t>(id);
}

uint32_t QuestRandom() {
  thread_local std::mt19937 generator{std::random_device{}()};
  return static_cast<uint32_t>(generator());
}

}  // namespace

bool User::IncNonCombatStatExp(const game::character::NonCombatStatExp& delta,
                               const bool show_message) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  game::character::NonCombatStatExp gained{};
  uint64_t flags = 0;
  for (size_t i = 0; i < delta.size(); ++i) {
    const uint64_t flag = game::character::kNonCombatStatFlags[i];
    int32_t* exp = TraitExp(stat, flag);
    if (exp == nullptr || delta[i] == 0) {
      continue;
    }
    const auto next = static_cast<int32_t>(
        std::clamp<int64_t>(int64_t{*exp} + delta[i], 0,
                            game::character::kNonCombatStatNextLevel
                                [game::character::kNonCombatStatMaxLevel]));
    if (next == *exp) {
      continue;
    }
    gained[i] = next - *exp;
    *exp = next;
    flags |= flag;
  }
  if (flags == 0) {
    return false;
  }
  MarkDirty();
  SendStatChanged(flags);
  if (show_message) {
    socket_->SendPacket(net::packets::message::IncNonCombatStatExp(gained));
  }
  return true;
}

size_t User::available_item_sns() const {
  if (item_sn_allocator_ == nullptr) {
    return 0;
  }
  item_sn_allocator_->Prefetch();
  return item_sn_allocator_->available();
}

std::optional<std::string_view> User::GiveRewardBox(
    game::reward_box::RewardBoxItem item,
    const std::optional<game::reward_box::DojangRankingGift> ranking_gift) {
  if (reward_box_giver_ == nullptr) {
    return "the user is not on a channel";
  }
  return reward_box_giver_->Give(*this, std::move(item), ranking_gift);
}

std::optional<int64_t> User::PlaceCashItem(
    const game::inventory::InventoryType tab, const int16_t position,
    game::item::ItemSlot item) {
  game::inventory::Inventory& inventory =
      character_data_->mutable_inventory(tab);
  if (position < 1 || std::cmp_greater(position, inventory.slot_count()) ||
      inventory.Find(position) != nullptr || available_item_sns() == 0) {
    return std::nullopt;
  }
  const int64_t sn = item_sn_allocator_->Take();
  if (auto* equip = std::get_if<game::item::ItemSlotEquip>(&item)) {
    equip->sn = sn;
  } else if (auto* bundle = std::get_if<game::item::ItemSlotBundle>(&item)) {
    bundle->sn = sn;
  }
  inventory.Put({.position = position, .sn = sn, .item = std::move(item)});
  MarkDirty();
  return sn;
}

std::optional<game::inventory::InventoryItem> User::TakeCashItem(
    const game::inventory::InventoryType tab, const int64_t cash_item_sn) {
  game::inventory::Inventory& inventory =
      character_data_->mutable_inventory(tab);
  std::optional<game::inventory::InventoryItem> taken;
  inventory.ForEachItem([&](const game::inventory::InventoryItem& slot) {
    if (!taken && slot.position > 0 &&
        game::item::Base(slot.item).cash_item_sn == cash_item_sn) {
      taken = slot;
    }
  });
  if (taken) {
    inventory.Remove(taken->position);
    MarkDirty();
  }
  return taken;
}

void User::SetInventorySlotCount(const game::inventory::InventoryType tab,
                                 const uint8_t count) {
  character_data_->mutable_inventory(tab).set_slot_count(count);
  MarkDirty();
}

bool User::IncInventorySlotCount(const game::inventory::InventoryType tab,
                                 const int32_t delta) {
  const int32_t before = character_data_->inventory(tab).slot_count();
  const int32_t after = std::min<int32_t>(
      before + delta, game::constants::kInventoryMaxSlotCount);
  if (delta <= 0 || after <= before) {
    return false;
  }
  SetInventorySlotCount(tab, static_cast<uint8_t>(after));
  socket().SendPacket(net::packets::wvs_context::InventoryGrow(
      tab, static_cast<uint8_t>(after)));
  return true;
}

void User::SetEquipExtExpire(const int64_t expire) {
  character_data_->mutable_ex().equip_ext_expire = expire;
  MarkDirty();
}

std::optional<std::string_view> User::CheckCharSlotIncItemUse(
    const int16_t position, const int32_t item_id) const {
  if (!game::item::IsCharSlotIncItem(item_id)) {
    return "not a character slot coupon";
  }
  const game::item::ItemSlot* slot =
      character_data_->GetItem(InventoryType::kConsume, position);
  if (slot == nullptr || game::item::Base(*slot).item_id != item_id) {
    return "item not at that position";
  }
  if (account().character_slots() >= game::constants::kCharacterMaxSlotCount) {
    return "at the slot cap";
  }
  return std::nullopt;
}

bool User::HasSpeakerItem(const int16_t position, const int32_t item_id) const {
  return game::item::GetSpeakerCashSlotItemType(item_id) !=
             game::item::SpeakerCashSlotItemType::kNone &&
         game::inventory::PlanRemoveAt(*character_data_, InventoryType::kCash,
                                       position, item_id, 1,
                                       util::NowUnixMillis())
             .has_value();
}

bool User::TakeSpeakerItem(const int16_t position, const int32_t item_id) {
  if (!HasSpeakerItem(position, item_id)) {
    ApplyInventoryChange({}, true);
    return false;
  }
  const auto change = game::inventory::PlanRemoveAt(
      *character_data_, InventoryType::kCash, position, item_id, 1,
      util::NowUnixMillis());
  ApplyInventoryChange(change ? *change : game::inventory::InventoryChange{},
                       true);
  return change.has_value();
}

void User::RestoreCashItem(const game::inventory::InventoryType tab,
                           game::inventory::InventoryItem item) {
  character_data_->mutable_inventory(tab).Put(std::move(item));
  exp_coupon_.Invalidate();
  MarkDirty();
}

std::optional<int64_t> User::TakeSerialNumber() {
  if (available_item_sns() == 0) {
    return std::nullopt;
  }
  return item_sn_allocator_->Take();
}

void User::ApplyInventoryChange(
    const game::inventory::InventoryChange& change,
    const bool excl_request_sent, const game::item::ItemSlot* placed,
    std::span<const game::inventory::InventoryItem> restored) {
  using game::inventory::InventoryOperationType;
  for (const game::inventory::ItemDelta& core : change.core_changes()) {
    const bool applied = core.count > 0 ? GainCore(core.item_id, core.count)
                                        : RemoveCore(core.item_id, -core.count);
    if (!applied) {
      util::LogError("[Evolving] {} could not apply planned core {} x{}",
                     character_id_, core.item_id, core.count);
      return;
    }
  }
  if (!change.core_changes().empty() && change.operations().empty() &&
      !excl_request_sent) {
    return;
  }
  exp_coupon_.Invalidate();
  game::inventory::InventoryChange closed_bags;
  for (const game::inventory::InventoryOperation& operation :
       change.operations()) {
    if (operation.client_only) {
      continue;
    }
    game::inventory::Inventory& inventory =
        character_data_->mutable_inventory(operation.tab);
    switch (operation.type) {
      case InventoryOperationType::kAdd:
      case InventoryOperationType::kBagNewItem: {
        if (!restored.empty() &&
            game::item::Base(restored.front().item).item_id ==
                operation.item_id) {
          game::inventory::InventoryItem item = restored.front();
          item.position = operation.position;
          if (auto* bundle =
                  std::get_if<game::item::ItemSlotBundle>(&item.item)) {
            bundle->number = static_cast<uint16_t>(operation.value);
            bundle->base.bag_index = game::item::kNoBagIndex;
          }
          inventory.Put(std::move(item));
          restored = restored.subspan(1);
          break;
        }
        const wz::ItemTemplate* source =
            wz::ItemInfo::Get().GetItem(operation.item_id);
        if (source == nullptr || available_item_sns() == 0) {
          util::LogError("[Inventory] {} cannot create item {}", character_id_,
                         operation.item_id);
          continue;
        }
        const int64_t sn = item_sn_allocator_->Take();
        const auto* placed_equip =
            placed == nullptr ? nullptr
                              : std::get_if<game::item::ItemSlotEquip>(placed);
        if (placed_equip != nullptr &&
            placed_equip->base.item_id == operation.item_id) {
          game::item::ItemSlotEquip equip = *placed_equip;
          equip.sn = sn;
          inventory.Put({.position = operation.position,
                         .sn = sn,
                         .item = std::move(equip)});
          placed = nullptr;
          break;
        }
        inventory.Put(
            {.position = operation.position,
             .sn = sn,
             .item = game::item::MakeItem(*source, operation.item_id,
                                          static_cast<int32_t>(operation.value),
                                          sn, operation.date_expire)});
        break;
      }
      case InventoryOperationType::kUpdateQuantity:
      case InventoryOperationType::kUpdateBagQuantity: {
        const game::inventory::InventoryItem* slot =
            inventory.Find(operation.position);
        if (slot == nullptr) {
          continue;
        }
        game::inventory::InventoryItem updated = *slot;
        if (auto* bundle =
                std::get_if<game::item::ItemSlotBundle>(&updated.item)) {
          bundle->number = static_cast<uint16_t>(operation.value);
        }
        inventory.Put(std::move(updated));
        break;
      }
      case InventoryOperationType::kRemove:
      case InventoryOperationType::kBagRemove: {
        const game::inventory::InventoryItem* slot =
            inventory.Find(operation.position);
        if (slot != nullptr &&
            game::item::IsOpenBagWithItems(slot->item, *character_data_)) {
          util::LogError("[Inventory] {} removed bag {} still holds items",
                         character_id_, game::item::Base(slot->item).item_id);
        } else if (slot != nullptr &&
                   game::inventory::IsBagOpened(game::item::Base(slot->item)) &&
                   !game::inventory::IsBagPosition(operation.position)) {
          static_cast<void>(
              closed_bags.Push({.type = InventoryOperationType::kBagRemoveSlot,
                                .tab = operation.tab,
                                .position = static_cast<int16_t>(
                                    game::item::Base(slot->item).bag_index)}));
        }
        inventory.Remove(operation.position);
        break;
      }
      case InventoryOperationType::kBagRemoveSlot:
        CloseBag(operation.tab, static_cast<uint8_t>(operation.position));
        break;
      case InventoryOperationType::kMove:
      case InventoryOperationType::kUpdateBagPos:
      case InventoryOperationType::kBagToBag: {
        const auto target = static_cast<int16_t>(operation.value);
        std::optional<game::inventory::InventoryItem> from;
        std::optional<game::inventory::InventoryItem> to;
        if (const auto* slot = inventory.Find(operation.position)) {
          from = *slot;
        }
        if (const auto* slot = inventory.Find(target)) {
          to = *slot;
        }
        inventory.Remove(operation.position);
        inventory.Remove(target);
        if (from) {
          from->position = target;
          inventory.Put(std::move(*from));
        }
        if (to) {
          to->position = operation.position;
          inventory.Put(std::move(*to));
        }
        break;
      }
      default:
        util::LogError("[Inventory] {} op {} has no apply yet", character_id_,
                       static_cast<int>(std::to_underlying(operation.type)));
        break;
    }
  }
  if (!change.empty()) {
    MarkDirty();
  }
  const bool equip_changed = std::ranges::any_of(
      change.operations(),
      [](const game::inventory::InventoryOperation& operation) {
        return operation.tab == game::inventory::InventoryType::kEquip &&
               (operation.position < 0 ||
                (operation.type == InventoryOperationType::kMove &&
                 operation.value < 0));
      });
  socket_->SendPacket(net::packets::wvs_context::InventoryOperation(
      change, *character_data_, excl_request_sent));
  if (!closed_bags.empty()) {
    ApplyInventoryChange(closed_bags, false);
  }
  // After LP 42, so a set skill's LP 49 follows the gear that grants it
  if (equip_changed) {
    RecalcStats(game::stat::StatLayer::kBasic);
    if (const uint64_t clamped = ClampHpMpToMax(); clamped != 0) {
      SendStatChanged(clamped);
    }
    bool android_slots = false;
    bool costume_slots = false;
    // Two worn positions per move, for the longest change an equip makes
    constexpr size_t kMaxEquipChangedPositions = 16;
    std::array<int16_t, kMaxEquipChangedPositions> worn{};
    size_t worn_count = 0;
    const auto touch = [&](const int64_t position) {
      using game::item::BodyPart;
      if (position < 0 && position >= std::numeric_limits<int16_t>::min() &&
          worn_count < worn.size() &&
          !std::ranges::contains(std::span(worn).first(worn_count),
                                 static_cast<int16_t>(position))) {
        worn[worn_count++] = static_cast<int16_t>(position);
      }
      const int64_t part = -position;
      android_slots = android_slots ||
                      part == std::to_underlying(BodyPart::kAndroid) ||
                      part == std::to_underlying(BodyPart::kMachineHeart);
      costume_slots = costume_slots ||
                      (part >= std::to_underlying(BodyPart::kAndroidCap) &&
                       part <= std::to_underlying(BodyPart::kAndroidGloves));
    };
    for (const game::inventory::InventoryOperation& operation :
         change.operations()) {
      if (operation.tab != game::inventory::InventoryType::kEquip) {
        continue;
      }
      touch(operation.position);
      if (operation.type == InventoryOperationType::kMove) {
        touch(operation.value);
      }
    }
    SyncAndroid(android_slots, costume_slots);
    if (worn_count != 0) {
      game::skill::SkillEventData equip_event;
      equip_event.equip_changed.positions = std::span(worn).first(worn_count);
      game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kEquipChanged,
                                  equip_event);
    }
  }
}

std::expected<game::inventory::InventoryChange, game::inventory::InventoryError>
User::PlanPickUp(const game::item::ItemSlot& item) const {
  const game::item::ItemSlotBase& base = game::item::Base(item);
  const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&item);
  game::inventory::PlanBuilder builder(*character_data_);
  builder.Add(base.item_id, bundle != nullptr ? bundle->number : 1,
              base.date_expire);
  return builder.Finish(available_item_sns());
}

void User::ApplyPickUp(
    const game::inventory::InventoryChange& change,
    const game::item::ItemSlot& item, const bool excl_request_sent,
    const std::span<const game::inventory::InventoryItem> restored) {
  ApplyInventoryChange(change, excl_request_sent, &item, restored);
  const int32_t item_id = game::item::Base(item).item_id;
  if (const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&item)) {
    socket_->SendPacket(
        net::packets::message::DropPickUpBundle(item_id, bundle->number));
  } else {
    socket_->SendPacket(net::packets::message::DropPickUpItem(item_id));
  }
}

bool User::PickUpMoney(const int32_t amount, const bool excl_request_sent) {
  if (!IncMoney(amount, false)) {
    return false;
  }
  socket_->SendPacket(net::packets::message::DropPickUpMoney(amount));
  if (excl_request_sent) {
    ApplyInventoryChange({}, true);
  }
  return true;
}

void User::PickUpScriptItem(const int32_t item_id,
                            const bool excl_request_sent) {
  socket_->SendPacket(net::packets::message::DropPickUpItem(item_id));
  if (excl_request_sent) {
    ApplyInventoryChange({}, true);
  }
}

void User::RefusePickUp(
    const std::optional<net::packets::message::DropPickUpMessageType> message) {
  if (message) {
    socket_->SendPacket(net::packets::message::DropPickUpRefused(*message));
  }
  ApplyInventoryChange({}, true);
}

bool User::PickUpMonsterCard(const int32_t item_id,
                             const bool excl_request_sent) {
  const wz::MonsterBookInfo& book = wz::MonsterBookInfo::Get();
  const wz::MonsterCard* card = book.GetCard(item_id);
  if (card == nullptr) {
    util::LogWarn("[MonsterBook] {} picked up {}, which is not a card.",
                  character_id_, item_id);
    ApplyInventoryChange({}, excl_request_sent);
    return false;
  }
  if (game::monster_book::GetCount(*character_data_, item_id) >=
      game::constants::kMonsterCardMaxCount) {
    if (excl_request_sent) {
      socket_->SendPacket(
          net::packets::wvs_context::MonsterBookSetCardRefused());
      ApplyInventoryChange({}, true);
    }
    return false;
  }
  character_data_->mutable_records().monster_book_cards.push_back(
      {.card_id =
           static_cast<uint16_t>(item_id - game::constants::kMonsterCardIdBase),
       .count = game::constants::kMonsterCardMaxCount});
  MarkDirty();
  socket_->SendPacket(net::packets::wvs_context::MonsterBookSetCard(
      item_id, game::constants::kMonsterCardMaxCount));
  ApplyInventoryChange({}, excl_request_sent);
  // Type 18 gives the mCardGet sound, type 28 the book its path cannot find
  socket_->SendPacket(net::packets::user::UserEffectLocal(
      net::packets::user::UserEffectType::kMonsterBookCardGet));
  socket_->SendPacket(net::packets::user::UserEffectLocalAvatarOriented(
      game::constants::kMonsterCardGetEffectPath));
  if (field_ != nullptr) {
    field_->user_pool().Broadcast(
        net::packets::user::UserEffectRemote(
            character_id_,
            net::packets::user::UserEffectType::kMonsterBookCardGet),
        this);
    field_->user_pool().Broadcast(
        net::packets::user::UserEffectRemoteAvatarOriented(
            character_id_, game::constants::kMonsterCardGetEffectPath),
        this);
  }

  int64_t exp = 0;
  bool completed = false;
  for (const uint16_t set_index : card->sets) {
    const wz::MonsterBookSet& set = book.sets()[set_index];
    if (game::monster_book::IsSetComplete(*character_data_, set)) {
      exp += set.exp;
      completed = true;
    }
  }
  if (completed) {
    static_cast<void>(IncExp(exp, true));
    RefreshCodexEquip(true);
  }
  return true;
}

void User::SelectMonsterBookSet(
    const int32_t set_id, const std::chrono::steady_clock::time_point now) {
  if (now - last_monster_book_request_ <
      game::constants::kMonsterBookRequestInterval) {
    return;
  }
  last_monster_book_request_ = now;
  game::character::CharacterDataEx& ex = character_data_->mutable_ex();
  if (set_id == ex.monster_book_selected_set_id ||
      !game::monster_book::CanSelectCompletedSet(*character_data_, set_id)) {
    util::LogDebug("[MonsterBook] {} cannot select set {}.", character_id_,
                   set_id);
    return;
  }
  ex.monster_book_selected_set_id = set_id;
  MarkDirty();
  socket_->SendPacket(
      net::packets::wvs_context::MonsterBookSelectSetResult(set_id));
  RefreshCodexEquip(true);
}

void User::OnMonsterBookTutorialShown(const uint32_t mode) {
  if (mode != game::constants::kMonsterCardTutorialMode &&
      mode != game::constants::kMonsterBookSetTutorialMode) {
    return;
  }
  const uint16_t quest_id =
      mode == game::constants::kMonsterCardTutorialMode
          ? game::constants::kMonsterCardTutorialQuestId
          : game::constants::kMonsterBookSetTutorialQuestId;
  if (character_data_->GetQuest(quest_id) !=
      game::constants::kMonsterBookTutorialShown) {
    SetQuestRecord(quest_id, game::constants::kMonsterBookTutorialShown);
  }
}

void User::OnMapTransferRequest(
    const bool add, const uint8_t client_type, const int32_t field_id,
    const std::chrono::steady_clock::time_point now) {
  using net::packets::wvs_context::MapTransferListResult;
  using net::packets::wvs_context::MapTransferResult;
  using net::packets::wvs_context::MapTransferResultType;
  namespace constants = game::constants;
  if (now - last_map_transfer_request_ <
      constants::kMapTransferRequestInterval) {
    return;
  }
  last_map_transfer_request_ = now;
  const std::optional<uint8_t> list = constants::MapTransferList(client_type);
  if (!list || field_ == nullptr) {
    return;
  }
  std::vector<game::character::MapTransfer>& maps =
      character_data_->mutable_records().map_transfers;
  const auto in_list = [&](const game::character::MapTransfer& map) {
    return map.list == *list;
  };
  if (add) {
    const auto current = static_cast<uint32_t>(field_->field_id());
    if (field_->instance() != nullptr ||
        (field_->field_template().field_limit() &
         constants::kMapTransferLimitedFieldOptions) != 0) {
      socket_->SendPacket(
          MapTransferResult(MapTransferResultType::kNotAvailableForList));
      return;
    }
    const auto count = std::ranges::count_if(maps, in_list);
    if (std::cmp_greater_equal(count, constants::kMapTransferSizes[*list]) ||
        std::ranges::any_of(maps, [&](const auto& map) {
          return in_list(map) && map.field_id == current;
        })) {
      return;
    }
    maps.push_back({.list = *list,
                    .slot = static_cast<uint8_t>(count),
                    .field_id = current});
  } else {
    const auto found = std::ranges::find_if(maps, [&](const auto& map) {
      return in_list(map) && std::cmp_equal(map.field_id, field_id);
    });
    if (found == maps.end()) {
      return;
    }
    const uint8_t removed = found->slot;
    maps.erase(found);
    for (game::character::MapTransfer& map : maps) {
      if (in_list(map) && map.slot > removed) {
        --map.slot;
      }
    }
  }
  MarkDirty();
  socket_->SendPacket(
      MapTransferListResult(add ? MapTransferResultType::kRegistered
                                : MapTransferResultType::kDeleted,
                            client_type, *list, character_data_->records()));
}

namespace {

// The shortest time between two chalkboard openings of one user
constexpr auto kADBoardOpenInterval = std::chrono::milliseconds(1000);

}  // namespace

void User::OnADBoardItemUse(const int16_t position, const int32_t item_id,
                            const std::string_view message,
                            const std::chrono::steady_clock::time_point now) {
  const std::string_view refusal = [&] -> std::string_view {
    if (field_ == nullptr) {
      return "no field";
    }
    if (now - last_ad_board_open_ < kADBoardOpenInterval) {
      return "throttled";
    }
    const game::inventory::InventoryItem* slot =
        character_data_->inventory(InventoryType::kCash).Find(position);
    if (slot == nullptr || !game::item::IsADBoardItem(item_id) ||
        game::item::Base(slot->item).item_id != item_id) {
      return "not held at that position";
    }
    const int64_t now_unix_millis = util::NowUnixMillis();
    if (game::item::Base(slot->item).IsExpired(now_unix_millis)) {
      return "expired";
    }
    if (field_->field_template().personal_shop() != 0) {
      return "personalShop field";
    }
    if (mini_room_sn_ != 0) {
      return "in a mini room";
    }
    if (account().IsChatBlocked(now_unix_millis)) {
      return "chat blocked";
    }
    if (!game::chat::IsValidSpeakerText(message,
                                        game::chat::kADBoardMaxLength)) {
      return "bad message";
    }
    return {};
  }();
  if (!refusal.empty()) {
    util::LogDebug("[Item] {} chalkboard {} at {} refused: {}", character_id_,
                   item_id, position, refusal);
    return;
  }
  last_ad_board_open_ = now;
  remote_state_.ad_board = message;
  field_->user_pool().Broadcast(net::packets::user_pool::UserADBoard(*this));
}

void User::OnWeatherItemUse(const int16_t position, const int32_t item_id,
                            const std::string_view message,
                            const std::chrono::steady_clock::time_point now) {
  namespace constants = game::constants;
  const int64_t now_unix_millis = util::NowUnixMillis();
  const auto change =
      game::inventory::PlanRemoveAt(*character_data_, InventoryType::kCash,
                                    position, item_id, 1, now_unix_millis);
  const std::string_view refusal = [&] -> std::string_view {
    if (field_ == nullptr || dead()) {
      return "dead or in no field";
    }
    if (!game::field::IsBlowWeatherItem(item_id) || !change) {
      return "not held at that position";
    }
    const wz::FieldTemplate& here = field_->field_template();
    if ((here.field_limit() & constants::kFieldOptCashWeatherConsumeLimit) !=
            0 ||
        here.field_type() == constants::kNoCashWeatherFieldType) {
      return "field limit";
    }
    if (!field_->CanStartCashWeather()) {
      return "another weather is blowing";
    }
    if (account().IsChatBlocked(now_unix_millis)) {
      return "chat blocked";
    }
    if (!game::chat::IsValidSpeakerText(message,
                                        game::chat::kWeatherMessageMaxLength)) {
      return "bad message";
    }
    return {};
  }();
  if (!refusal.empty()) {
    util::LogDebug("[Item] {} weather {} at {} refused: {}", character_id_,
                   item_id, position, refusal);
    return;
  }
  ApplyInventoryChange(*change, true);
  field_->StartCashWeather(
      item_id, character_data_->character_stat().character_name, message, now);
}

void User::OnADBoardClose() {
  if (field_ == nullptr) {
    return;
  }
  if (remote_state_.ad_board.empty()) {
    // Only LP 442 removes the balloon CWvsContext may still hold
    socket_->SendPacket(net::packets::user_pool::UserADBoard(*this));
    return;
  }
  remote_state_.ad_board.clear();
  field_->user_pool().Broadcast(net::packets::user_pool::UserADBoard(*this));
}

std::optional<int32_t> User::OnHyperTeleportRockUse(
    const int16_t position, const std::optional<int32_t> target_field,
    const bool by_name, const std::chrono::steady_clock::time_point now) {
  using net::packets::wvs_context::MapTransferResult;
  using net::packets::wvs_context::MapTransferResultType;
  namespace constants = game::constants;
  if (now - last_map_transfer_request_ <
      constants::kMapTransferRequestInterval) {
    return std::nullopt;
  }
  last_map_transfer_request_ = now;
  const auto refuse = [this](const MapTransferResultType type) {
    socket_->SendPacket(MapTransferResult(type));
    return std::nullopt;
  };
  const game::character::CharacterStat& stat =
      character_data_->character_stat();
  if (!target_field) {
    return refuse(MapTransferResultType::kTargetNotFound);
  }
  const game::inventory::InventoryItem* slot =
      character_data_->inventory(game::inventory::InventoryType::kCash)
          .Find(position);
  if (slot == nullptr || field_ == nullptr || stat.hp <= 0 ||
      field_->instance() != nullptr ||
      (field_->field_template().field_limit() &
       constants::kMapTransferLimitedFieldOptions) != 0) {
    return refuse(MapTransferResultType::kCannotGo);
  }
  const game::item::ItemSlotBase& rock = game::item::Base(slot->item);
  if (rock.item_id != constants::kHyperTeleportRockItemId ||
      (rock.date_expire != 0 && rock.date_expire <= util::NowUnixMillis())) {
    return refuse(MapTransferResultType::kCannotGo);
  }
  if (stat.level < constants::kMapTransferMinLevel) {
    return refuse(MapTransferResultType::kLevelTooLow);
  }
  if (*target_field == field_->field_id()) {
    return refuse(MapTransferResultType::kCurrentField);
  }
  const wz::FieldTemplate* target =
      wz::FieldInfo::Get().GetField(*target_field);
  const auto saved = std::ranges::any_of(
      character_data_->records().map_transfers, [&](const auto& map) {
        return map.list == constants::kHyperTeleportRockList &&
               std::cmp_equal(map.field_id, *target_field);
      });
  if (target == nullptr ||
      (!by_name && !saved &&
       !wz::FieldInfo::Get().IsWorldMapField(*target_field)) ||
      (target->field_limit() & constants::kMapTransferLimitedFieldOptions) !=
          0) {
    return refuse(MapTransferResultType::kCannotGo);
  }
  if (stat.level < target->lv_limit()) {
    return refuse(MapTransferResultType::kRequirementsNotMet);
  }
  return target_field;
}

void User::SyncMonsterBook(const std::chrono::steady_clock::time_point now) {
  if (now - last_monster_book_request_ <
      game::constants::kMonsterBookRequestInterval) {
    return;
  }
  last_monster_book_request_ = now;
  using game::inventory::InventoryError;
  const int32_t score =
      game::monster_book::CalculateCompletedSetScore(*character_data_);
  const uint32_t granted =
      game::monster_book::GetGrantedMedalBits(*character_data_);
  uint32_t bits = granted;
  for (const wz::MonsterBookMedal& medal :
       wz::MonsterBookInfo::Get().medals()) {
    if (medal.min_score > score) {
      break;
    }
    if ((bits & medal.bit) != 0) {
      continue;
    }
    const std::array<ItemDelta, 1> gain{
        ItemDelta{.item_id = medal.item_id, .count = 1}};
    const std::optional<InventoryError> error = ExchangeItems(gain, 0, true);
    if (error == InventoryError::kInventoryFull) {
      socket_->SendPacket(
          net::packets::wvs_context::MonsterBookMedalInventoryFull());
      break;
    }
    if (error && error != InventoryError::kOnlyItem) {
      util::LogWarn("[MonsterBook] {} medal {} refused: {}.", character_id_,
                    medal.item_id,
                    static_cast<int>(std::to_underlying(*error)));
      break;
    }
    bits |= medal.bit;
  }
  if (bits != granted) {
    SetQuestRecord(game::constants::kMonsterBookMedalQuestId,
                   std::to_string(bits));
  }
}

bool User::TakeMonsterBookMobInfoRequest(
    const std::chrono::steady_clock::time_point now) {
  if (now - last_monster_book_mob_info_ <
      game::constants::kMonsterBookMobInfoInterval) {
    return false;
  }
  last_monster_book_mob_info_ = now;
  return true;
}

bool User::ActivateMonsterBookSet(const int32_t set_id) {
  const wz::MonsterBookSet* set = wz::MonsterBookInfo::Get().GetSet(set_id);
  if (set == nullptr || !set->deactivated) {
    return false;
  }
  auto& activated =
      character_data_->mutable_records().monster_book_activated_sets;
  const auto id = static_cast<uint16_t>(set_id);
  if (std::ranges::contains(
          activated, id, &game::character::MonsterBookSetActivation::set_id)) {
    return false;
  }
  activated.push_back({.set_id = id});
  MarkDirty();
  socket_->SendPacket(
      net::packets::wvs_context::MonsterBookSetActivationResult(set_id));
  RefreshCodexEquip(true);
  return true;
}

void User::RefreshCodexEquip(const bool send) {
  const wz::ItemTemplate* source =
      wz::ItemInfo::Get().GetItem(game::constants::kCodexItemId);
  if (source == nullptr) {
    return;
  }
  game::inventory::Inventory& equips = character_data_->mutable_inventory(
      game::inventory::InventoryType::kEquip);
  const game::inventory::InventoryItem* slot =
      equips.Find(game::constants::kCodexPosition);
  const auto* current =
      slot != nullptr ? std::get_if<game::item::ItemSlotEquip>(&slot->item)
                      : nullptr;
  // LP 137 cannot fill an empty slot, so a late equip waits for the next enter
  if (current == nullptr && send) {
    return;
  }
  const std::optional<int64_t> sn =
      current != nullptr ? std::optional(current->sn) : TakeSerialNumber();
  if (!sn) {
    util::LogWarn("[MonsterBook] {} has no Codex: no item serial left.",
                  character_id_);
    return;
  }
  game::item::ItemSlotEquip codex =
      game::monster_book::BuildCodexEquip(*character_data_, *source, *sn);
  if (current != nullptr &&
      game::monster_book::IsSameCodexEquip(*current, codex)) {
    return;
  }
  equips.Put({.position = game::constants::kCodexPosition,
              .sn = *sn,
              .item = std::move(codex)});
  MarkDirty();
  if (!send) {
    return;
  }
  socket_->SendPacket(net::packets::wvs_context::MonsterBookCodexEquipUpdate(
      game::constants::kCodexPosition,
      equips.Find(game::constants::kCodexPosition)->item));
  RecalcStats(game::stat::StatLayer::kBasic);
  if (const uint64_t clamped = ClampHpMpToMax(); clamped != 0) {
    SendStatChanged(clamped);
  }
}

namespace {

// CWvsContext::SendStatChangeItemUseRequest 0x16ADC50: CanSendExclRequest(200)
constexpr auto kStatChangeItemUseInterval = std::chrono::milliseconds(200);
constexpr auto kFieldConsumeItemCoolTimeSlack = std::chrono::milliseconds(500);
// CWvsContext::SendChangeSlotPositionRequest 0x16A3360: CanSendExclRequest(500)
constexpr auto kChangeSlotPositionInterval = std::chrono::milliseconds(500);
// SendGatherItemRequest 0x1678430 and SendSortItemRequest 0x1678500: 500 ms
constexpr auto kArrangeItemInterval = std::chrono::milliseconds(500);
// Caps a flood of CP 233, the client itself waits 5 minutes between gives
constexpr auto kGivePopularityInterval = std::chrono::milliseconds(500);
// KMST FIELDOPT_STATCHANGEITEMCONSUMELIMIT, checked by 0x16ADC50 on CField+860
constexpr uint32_t kFieldOptStatChangeItemConsumeLimit = 0x400;
// CWvsContext::SendScriptRunItemRequest 0x16AEBD0: CanSendExclRequest(500)
constexpr auto kScriptItemUseInterval = std::chrono::milliseconds(500);
// SendScriptRunItemRequest 0x16AEBD0 tests the scroll limit bits for it only
constexpr int32_t kAgentSummonScriptItem = 2430011;

}  // namespace

std::optional<std::string_view> User::CheckScriptItemUse(
    const int16_t position, const int32_t item_id,
    const std::chrono::steady_clock::time_point now) {
  if (now - last_script_item_use_ < kScriptItemUseInterval) {
    return "too fast";
  }
  last_script_item_use_ = now;
  if (character_data_->character_stat().hp <= 0) {
    return "dead";
  }
  if (!game::item::IsScriptRunItem(item_id) &&
      !game::item::IsScriptRunCashItem(item_id)) {
    return "not a script run item";
  }
  if (item_id == kAgentSummonScriptItem && field_ != nullptr &&
      (field_->field_template().field_limit() &
       (game::constants::kFieldOptPortalScrollLimit |
        game::constants::kFieldOptSpecificPortalScrollLimit)) != 0) {
    return "the field limits portal scrolls";
  }
  const std::optional<game::inventory::InventoryType> type =
      game::item::GetInventoryType(item_id);
  const game::inventory::InventoryItem* slot =
      type ? character_data_->inventory(*type).Find(position) : nullptr;
  if (slot == nullptr || game::item::Base(slot->item).item_id != item_id) {
    return "item not at that position";
  }
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr || item->spec_script().empty()) {
    return "no Item.wz script";
  }
  return std::nullopt;
}

void User::OnStatChangeItemUseRequest(
    const int16_t position, const int32_t item_id,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} CP 160 item {} at {} refused: {}", character_id_,
                   item_id, position, why);
    ApplyInventoryChange({}, true);
  };
  if (now - last_stat_change_item_use_ < kStatChangeItemUseInterval) {
    refuse("too fast");
    return;
  }
  last_stat_change_item_use_ = now;
  const CharacterStat& stat = character_data_->character_stat();
  if (stat.hp <= 0) {
    refuse("dead");
    return;
  }
  if (!game::item::IsStateChangeItem(item_id)) {
    refuse("not a stat change item");
    return;
  }
  if (game::mob::IsMobDiseaseActive(
          temporary_stats_, game::stat::CharacterTemporaryStat::kStopPortion,
          now)) {
    refuse("potions stopped by a mob skill");
    return;
  }
  if (IsInMobDarkTornado(temporary_stats_, now)) {
    refuse("held by a mob DarkTornado");
    return;
  }
  if (IsVampDeath(now)) {
    refuse("trapped by VampDeath");
    return;
  }
  if (AreConsumablesBlocked(now) &&
      game::mob::IsMobDiseaseActive(
          temporary_stats_, game::stat::CharacterTemporaryStat::kStun, now)) {
    refuse("consumables blocked by an encounter stun");
    return;
  }
  if (field_ != nullptr) {
    const wz::FieldTemplate& field_template = field_->field_template();
    if ((static_cast<uint32_t>(field_template.field_limit()) &
         kFieldOptStatChangeItemConsumeLimit) != 0) {
      refuse("field limit");
      return;
    }
    const int32_t cool_time = field_template.consume_item_cool_time();
    if (cool_time > 0 &&
        now - last_consume_item_use_ <
            std::chrono::seconds(cool_time) - kFieldConsumeItemCoolTimeSlack) {
      refuse("field cool time");
      return;
    }
  }
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr) {
    refuse("unknown item");
    return;
  }
  const game::item::StatChangeEffect effect =
      game::item::GetStatChangeEffect(*item);
  if (!effect.Applicable()) {
    refuse("no effect the server applies");
    return;
  }
  if (effect.RefusedWhole()) {
    util::LogDebug("[Item] {} item {} buff key {} is not mapped", character_id_,
                   item_id, effect.unsupported_key);
    refuse("unmapped buff key");
    return;
  }
  if (!effect.buff.AllowsField(field_ != nullptr ? field_->field_id() : 0)) {
    refuse("outside the item's spec/con fields");
    return;
  }
  const auto change =
      game::inventory::PlanUse(*character_data_, InventoryType::kConsume,
                               position, item_id, 1, util::NowUnixMillis());
  if (!change) {
    refuse("no such item at the position");
    return;
  }
  last_consume_item_use_ = now;
  ApplyInventoryChange(*change, true);
  ApplyStatChangeItemEffect(item_id, now);
}

bool User::ApplyStatChangeItemEffect(
    const int32_t item_id, const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} stat change effect of item {} refused: {}",
                   character_id_, item_id, why);
    return false;
  };
  if (character_data_->character_stat().hp <= 0) {
    return refuse("dead");
  }
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr) {
    return refuse("unknown item");
  }
  const game::item::StatChangeEffect effect =
      game::item::GetStatChangeEffect(*item);
  if (!effect.Applicable()) {
    return refuse("no effect the server applies");
  }
  if (effect.RefusedWhole()) {
    return refuse("unmapped buff key");
  }
  if (!effect.buff.AllowsField(field_ != nullptr ? field_->field_id() : 0)) {
    return refuse("outside the item's spec/con fields");
  }
  if (game::item::IsInflationItem(item_id)) {
    ResetSoulMp();
  }
  const int32_t zone_rate =
      field_ != nullptr
          ? game::mob::MobZoneRecoveryRate(*field_, *this,
                                           game::mob::MobZoneRecovery::kConsume)
          : game::mob::kMobZoneFullRecoveryRate;
  const game::item::StatChangeHeal heal = game::item::ResolveHeal(
      effect, basic_stat_.mhp, basic_stat_.mmp,
      static_cast<int32_t>(
          int64_t{game::skill::GetPotionHpRate(*character_data_)} * zone_rate /
          game::mob::kMobZoneFullRecoveryRate));
  if (heal.hp > 0) {
    IncHp(heal.hp);
  }
  if (heal.mp > 0 &&
      !game::character::IsNoManaJob(character_data_->character_stat().job)) {
    IncMp(heal.mp);
  }
  for (const game::item::ItemCureStat& cure : game::item::kItemCureStats) {
    if (effect.Cures(cure.cure)) {
      ResetTemporaryStatByStat(cure.stat);
    }
  }
  if (effect.GivesTraitExp()) {
    std::ignore = IncNonCombatStatExp(effect.trait_exp, true);
  }
  if (effect.buff.duration_ms > 0 && !effect.buff.empty()) {
    ApplyItemBuff(effect.buff, item_id, now);
  }
  if (effect.Partial()) {
    util::LogDebug("[Item] {} item {} has effects the server does not apply",
                   character_id_, item_id);
  }
  return true;
}

std::optional<int32_t> User::OnPortalScrollUse(
    const int16_t position, const int32_t item_id,
    const std::chrono::steady_clock::time_point now) {
  namespace constants = game::constants;
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} CP 199 item {} at {} refused: {}", character_id_,
                   item_id, position, why);
    ApplyInventoryChange({}, true);
    return std::optional<int32_t>{};
  };
  if (now - last_portal_scroll_use_ < constants::kPortalScrollUseInterval) {
    return refuse("too fast");
  }
  last_portal_scroll_use_ = now;
  if (character_data_->character_stat().hp <= 0 || field_ == nullptr) {
    return refuse("dead");
  }
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (!game::item::IsPortalScrollItem(item_id) || item == nullptr) {
    return refuse("not a portal scroll");
  }
  const wz::FieldTemplate& here = field_->field_template();
  if ((here.field_limit() & constants::kFieldOptPortalScrollLimit) != 0) {
    return refuse("field limit");
  }
  const int32_t move_to = item->spec_ints().Has(wz::ItemSpecInt::kMoveTo)
                              ? item->spec_move_to()
                              : constants::kPortalScrollReturnMap;
  int32_t target = move_to;
  if (move_to == constants::kPortalScrollReturnMap) {
    target = here.return_map();
  } else if ((here.field_limit() &
              constants::kFieldOptSpecificPortalScrollLimit) != 0) {
    return refuse("field limit on a fixed moveTo");
  } else if (item->spec_ignore_continent() == 0 &&
             field_->field_id() / constants::kContinentFieldDivisor !=
                 move_to / constants::kContinentFieldDivisor) {
    return refuse("another continent");
  }
  if (target == constants::kPortalScrollReturnMap ||
      wz::FieldInfo::Get().GetField(target) == nullptr) {
    return refuse("no field to move to");
  }
  const auto change =
      game::inventory::PlanUse(*character_data_, InventoryType::kConsume,
                               position, item_id, 1, util::NowUnixMillis());
  if (!change) {
    return refuse("no such item at the position");
  }
  ApplyInventoryChange(*change, true);
  if (const int32_t record = item->spec_return_map_qr();
      record > 0 && std::in_range<uint16_t>(record)) {
    SetQuestRecord(static_cast<uint16_t>(record),
                   std::to_string(field_->field_id()));
  }
  return target;
}

void User::OnBridleItemUse(const int16_t position, const int32_t item_id,
                           const uint32_t mob_id,
                           const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} CP 178 item {} at {} on mob {} refused: {}",
                   character_id_, item_id, position, mob_id, why);
    socket_->SendPacket(net::packets::wvs_context::SetExclRequestSent());
  };
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (!game::item::IsBridleItem(item_id) || item == nullptr ||
      !item->info_ints().Has(wz::ItemInfoInt::kMob) ||
      !item->info_ints().Has(wz::ItemInfoInt::kCreate)) {
    refuse("not a bridle item");
    return;
  }
  game::inventory::PlanBuilder builder(*character_data_);
  builder.RemoveAt(InventoryType::kConsume, position, item_id, 1);
  builder.Add(item->create(), 1, 0);
  const auto change = builder.Finish(available_item_sns());
  if (!change) {
    refuse(std::format("the item or room for {} is missing ({})",
                       item->create(), std::to_underlying(change.error())));
    return;
  }
  if (character_data_->character_stat().hp <= 0 || field_ == nullptr) {
    refuse("dead or in no field");
    return;
  }
  const game::mob::Mob* mob = field_->mob_pool().Find(mob_id);
  if (mob == nullptr || mob->dead() || mob->template_id() != item->mob()) {
    refuse("no live mob of the item's template");
    return;
  }
  const int32_t dx = mob->x() - position_.x;
  const int32_t dy = mob->y() - position_.y;
  const int32_t slack = game::constants::kBridleRectSlack;
  const bool in_x = dx >= item->left() - slack && dx <= item->right() + slack;
  const bool in_y =
      dy >= item->top() - slack &&
      dy <= item->bottom() + slack + game::constants::kBridleMobBodyHeight;
  if (!in_x || !in_y) {
    refuse(std::format("out of the rect by ({}, {})", dx, dy));
    return;
  }
  const bool too_strong =
      item->info_ints().Has(wz::ItemInfoInt::kMobHp) &&
      mob->hp() * util::kPercent > mob->max_hp() * item->mob_hp();
  const net::OutPacket effect =
      net::packets::mob_pool::MobCatchEffect(mob_id, !too_strong);
  if (too_strong) {
    socket_->SendPacket(effect);
    socket_->SendPacket(net::packets::wvs_context::BridleMobCatchFail(
        net::packets::wvs_context::BridleMobCatchResult::kTooStrong, item_id));
    refuse(std::format("HP {} of {} above {}%", mob->hp(), mob->max_hp(),
                       item->mob_hp()));
    return;
  }
  field_->user_pool().Broadcast(effect);
  if (!field_->RemoveMob(mob_id, game::mob::MobLeaveType::kRemove, now)) {
    util::LogError("[Item] {} caught mob {} was already gone", character_id_,
                   mob_id);
  }
  ApplyInventoryChange(*change, true);
}

void User::ApplyItemBuff(const game::item::ItemBuffEffect& effect,
                         const int32_t item_id,
                         const std::chrono::steady_clock::time_point now) {
  std::array<game::stat::TemporaryStatEntry, game::item::kMaxItemBuffStats>
      entries{};
  size_t count = 0;
  for (const game::item::ItemBuffStat& buff : effect.entries()) {
    entries[count++] = game::stat::TemporaryStatEntry{
        .stat = buff.stat,
        .value = buff.value,
        .reason = -item_id,
        .duration_ms = effect.duration_ms,
        .expire = effect.duration_ms > 0
                      ? now + std::chrono::milliseconds(effect.duration_ms)
                      : game::stat::TemporaryStatClock::time_point::max(),
        .start = now,
        .extra = game::stat::GetResetTemporaryStatExtra(buff.stat)};
  }
  if (effect.defense_att != 0) {
    temporary_stats_.SetDefenseAtt(effect.defense_att);
  }
  SetTemporaryStat(std::span(entries).first(count));
}

void User::CancelItemBuff(const int32_t item_id) {
  // HandleRButtonClk 0x14DE80A never sends Sheep Transformation's cancel
  if (constexpr int32_t kSheepTransformationItem = 2210118;
      item_id == kSheepTransformationItem) {
    util::LogDebug("[Item] {} CP 161 for item {} refused", character_id_,
                   item_id);
    return;
  }
  ResetTemporaryStat(-item_id);
}

void User::SetDice(const game::stat::TemporaryStatEntry& entry,
                   const game::stat::DiceInfo& info) {
  if (entry.stat != game::stat::CharacterTemporaryStat::kDice) {
    util::LogError("[Stat] {} SetDice got CTS bit {}", character_id_,
                   static_cast<int>(std::to_underlying(entry.stat)));
    return;
  }
  temporary_stats_.SetDiceInfo(info);
  SetTemporaryStat(std::span(&entry, 1));
}

void User::SetStopForceAtom(const game::stat::TemporaryStatEntry& entry,
                            const game::stat::StopForceAtom& atom) {
  if (entry.stat != game::stat::CharacterTemporaryStat::kStopForceAtomInfo) {
    util::LogError("[Stat] {} SetStopForceAtom got CTS bit {}", character_id_,
                   static_cast<int>(std::to_underlying(entry.stat)));
    return;
  }
  temporary_stats_.SetStopForceAtom(atom);
  SetTemporaryStat(std::span(&entry, 1));
}

const game::inventory::InventoryItem* User::FindBaggedCashItem(
    const InventoryType tab, const int32_t position) const {
  if (tab < InventoryType::kEquip || tab > InventoryType::kCash) {
    return nullptr;
  }
  const auto& inventory = character_data_->inventory(tab);
  if (position < 1 || std::cmp_greater(position, inventory.slot_count())) {
    return nullptr;
  }
  const auto* slot = inventory.Find(static_cast<int16_t>(position));
  if (slot == nullptr || game::item::Base(slot->item).IsCashItem()) {
    return slot;
  }
  const auto* item =
      wz::ItemInfo::Get().GetItem(game::item::Base(slot->item).item_id);
  return item != nullptr && item->cash() != 0 ? slot : nullptr;
}

std::expected<game::inventory::InventoryChange, std::string_view>
User::PlanCashItemDrop(const int32_t item_id, const int32_t position,
                       const int64_t sn, const int32_t count) const {
  // SendChangeSlotPositionRequest 0x16A3360 checks CField+860 before a drop
  constexpr int32_t kFieldOptDropLimit = 0x400000;
  const auto tab = game::item::GetInventoryType(item_id);
  if (!tab || !in_field() || dead() || field_->instance() != nullptr ||
      (field_->field_template().field_limit() & kFieldOptDropLimit) != 0) {
    return std::unexpected("You cannot drop a cash item here right now.");
  }
  const auto* slot = FindBaggedCashItem(*tab, position);
  if (slot == nullptr || sn <= 0 || slot->sn != sn ||
      game::item::Base(slot->item).item_id != item_id) {
    return std::unexpected("That item is no longer in the selected slot.");
  }
  if (game::item::IsProtected(slot->item)) {
    return std::unexpected("That item is sealed.");
  }
  const auto& base = game::item::Base(slot->item);
  const auto& records = character_data_->records();
  if (game::item::IsBagItem(item_id) &&
      std::ranges::any_of(records.item_bags, [&](const auto& bag) {
        return bag.bag_item_id == item_id &&
               std::cmp_equal(bag.bag_index, base.bag_index) &&
               bag.inventory_type == std::to_underlying(*tab);
      })) {
    return std::unexpected("An opened inventory bag cannot be transferred.");
  }
  const auto linked = [&](const auto& ring) {
    return base.IsCashItem() && ring.sn == base.cash_item_sn;
  };
  if (game::item::IsSocketBlockedRing(item_id) ||
      std::ranges::any_of(records.couple_records, linked) ||
      std::ranges::any_of(records.friend_records, linked)) {
    return std::unexpected("That relationship ring belongs to your character.");
  }
  const auto* pet = std::get_if<game::item::ItemSlotPet>(&slot->item);
  if (pet != nullptr && pet->active_state != 0) {
    return std::unexpected("Put your pet away before dropping it.");
  }
  if (item_id == remote_state_.active_effect_item ||
      item_id == remote_state_.portable_chair_id ||
      item_id == game::item::GetActiveNickItem(*character_data_) ||
      item_id == GetCustomizeEffect(*character_data_).item_id) {
    return std::unexpected("Stop using that item before dropping it.");
  }
  const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&slot->item);
  if (count != (bundle != nullptr ? bundle->number : 1)) {
    return std::unexpected("The quantity in that slot has changed.");
  }
  const auto change =
      game::inventory::PlanRemoveAt(*character_data_, *tab, slot->position,
                                    item_id, count, util::NowUnixMillis());
  if (!change) {
    return std::unexpected("That item is no longer available to drop.");
  }
  return *change;
}

std::optional<game::item::ItemSlot> User::TakeItemToDrop(
    const game::inventory::ChangeSlotPositionRequest& request,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[Item] {} CP 155 drop tab {} slot {} refused: {}",
                   character_id_,
                   static_cast<int>(std::to_underlying(request.tab)),
                   request.from, reason);
    ApplyInventoryChange({}, true);
    return std::nullopt;
  };
  if (now - last_change_slot_position_ < kChangeSlotPositionInterval) {
    return refuse("too fast");
  }
  last_change_slot_position_ = now;
  if (field_ == nullptr || character_data_->character_stat().hp <= 0 ||
      request.from <= 0 || request.count <= 0 ||
      request.tab < InventoryType::kEquip ||
      request.tab >= InventoryType::kCash) {
    return refuse("invalid");
  }
  if (game::inventory::MovesCommerceSlot(request) &&
      game::field::IsInVoyage(*this)) {
    return refuse("a vessel slot at sea");
  }
  const game::inventory::InventoryItem* slot =
      character_data_->inventory(request.tab).Find(request.from);
  if (slot == nullptr) {
    return refuse("empty slot");
  }
  const int32_t item_id = game::item::Base(slot->item).item_id;
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr || item->cash() != 0 ||
      game::item::Base(slot->item).IsCashItem() || item->no_drop() != 0 ||
      game::item::IsUnableDropItem(item_id) ||
      game::item::IsSocketBlockedRing(item_id)) {
    return refuse("not droppable");
  }
  if (game::item::IsProtected(slot->item)) {
    return refuse("sealed");
  }
  if (game::item::IsOpenBagWithItems(slot->item, *character_data_)) {
    return refuse("open bag with items");
  }
  game::item::ItemSlot dropped = slot->item;
  if (auto* bundle = std::get_if<game::item::ItemSlotBundle>(&dropped)) {
    bundle->number = static_cast<uint16_t>(request.count);
    bundle->base.bag_index = game::item::kNoBagIndex;
  }
  const auto change = game::inventory::PlanRemoveAt(
      *character_data_, request.tab, request.from, item_id, request.count,
      util::NowUnixMillis());
  if (!change) {
    return refuse("count");
  }
  ApplyInventoryChange(*change, true);
  return dropped;
}

bool User::TakeMoneyToDrop(const int32_t amount,
                           const std::chrono::steady_clock::time_point now) {
  socket_->SendPacket(net::packets::wvs_context::SetExclRequestSent());
  if (now - last_change_slot_position_ < kChangeSlotPositionInterval ||
      field_ == nullptr || character_data_->character_stat().hp <= 0 ||
      amount < game::constants::kMinDropMoney ||
      amount > game::constants::kMaxDropMoney) {
    return false;
  }
  last_change_slot_position_ = now;
  return IncMoney(-int64_t{amount}, false);
}

void User::ReturnFailedDrop(const std::optional<game::item::ItemSlot>& item,
                            const int32_t meso) {
  if (!item) {
    if (!IncMoney(meso, false)) {
      util::LogError("[Drop] {} lost {} mesos it could not get back",
                     character_id_, meso);
    }
    return;
  }
  const auto change = game::inventory::PlanPlace(*character_data_, *item);
  if (!change) {
    util::LogError("[Drop] {} lost item {}, no room to give it back",
                   character_id_, game::item::Base(*item).item_id);
    return;
  }
  ApplyInventoryChange(*change, false, &*item);
}

void User::OnGivePopularityRequest(
    User* target, const bool raise,
    const std::chrono::steady_clock::time_point now) {
  using net::packets::wvs_context::GivePopularityFailed;
  using net::packets::wvs_context::GivePopularityFailType;
  namespace constants = game::constants;
  if (now - last_give_popularity_ < kGivePopularityInterval) {
    return;
  }
  last_give_popularity_ = now;
  if (target == nullptr || target == this) {
    socket_->SendPacket(GivePopularityFailed(GivePopularityFailType::kNoUser));
    return;
  }
  if (character_data_->character_stat().level <
      constants::kMinGivePopularityLevel) {
    socket_->SendPacket(GivePopularityFailed(GivePopularityFailType::kLevel));
    return;
  }
  const int64_t millis = util::NowUnixMillis();
  std::vector<game::character::FameRecord>& records =
      character_data_->mutable_records().fame_records;
  std::erase_if(records, [&](const game::character::FameRecord& record) {
    return millis - record.given_at >= constants::kGivePopularityMonthMillis;
  });
  if (std::ranges::any_of(records, [&](const auto& record) {
        return millis - record.given_at < constants::kGivePopularityDayMillis;
      })) {
    socket_->SendPacket(GivePopularityFailed(GivePopularityFailType::kToday));
    return;
  }
  const uint32_t target_id = target->character_id();
  if (std::ranges::any_of(records, [&](const auto& record) {
        return record.target_id == target_id;
      })) {
    socket_->SendPacket(
        GivePopularityFailed(GivePopularityFailType::kThisMonth));
    return;
  }
  if (!target->IncPop(raise ? 1 : -1, false)) {
    socket_->SendPacket(GivePopularityFailed(GivePopularityFailType::kError));
    return;
  }
  records.push_back({.target_id = target_id, .given_at = millis});
  MarkDirty();
  const auto& target_stat = target->character_data().character_stat();
  socket_->SendPacket(net::packets::wvs_context::GivePopularityDone(
      target_stat.character_name, raise, target_stat.pop));
  target->socket().SendPacket(net::packets::wvs_context::GivePopularityNotice(
      character_data_->character_stat().character_name, raise));
}

void User::OnChangeSlotPositionRequest(
    const game::inventory::ChangeSlotPositionRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (now - last_change_slot_position_ < kChangeSlotPositionInterval) {
    ApplyInventoryChange({}, true);
    return;
  }
  last_change_slot_position_ = now;
  if (game::inventory::MovesUnchangeableEquip(*character_data_, request)) {
    util::LogDebug("[Item] {} CP 155 {} -> {} moves an unchangeable equip",
                   character_id_, request.from, request.to);
    ApplyInventoryChange({}, true);
    return;
  }
  if (game::inventory::MovesCommerceSlot(request) &&
      game::field::IsInVoyage(*this)) {
    util::LogDebug("[Item] {} CP 155 {} -> {} moves a vessel slot at sea",
                   character_id_, request.from, request.to);
    ApplyInventoryChange({}, true);
    return;
  }
  std::ignore = MoveSlotPosition(request);
}

game::inventory::EquipStatTotals User::EquipCheckTotals(
    const game::inventory::LeftOutEquips& left_out, const int64_t now) const {
  if (std::ranges::all_of(left_out, [](const int16_t p) { return p == 0; })) {
    return {.str = basic_stat_.str,
            .dex = basic_stat_.dex,
            .int_ = basic_stat_.int_,
            .luk = basic_stat_.luk};
  }
  const game::character::CharacterData& character = *character_data_;
  const game::stat::ItemOptionContext options = MakeItemOptionContext(now);
  const game::stat::EquippedItems equipped = game::stat::GetRealEquip(
      game::stat::RealEquipInput{.character = character,
                                 .temporary = &temporary_stats_,
                                 .psd = &passive_skill_data_,
                                 .additional = &additional_item_effect_,
                                 .options = options,
                                 .left_out = left_out});
  game::stat::BasicStat stat;
  stat.SetFrom(character, equipped,
               game::stat::CheckEquippedSetItem(character, equipped),
               forced_stat_, temporary_stats_, passive_skill_data_,
               secondary_stat_, options);
  return {.str = stat.str, .dex = stat.dex, .int_ = stat.int_, .luk = stat.luk};
}

bool User::WearEquip(const int32_t item_id) {
  int16_t from = 0;
  character_data_->inventory(InventoryType::kEquip)
      .ForEachItem([&](const game::inventory::InventoryItem& slot) {
        if (from == 0 && slot.position > 0 &&
            game::item::Base(slot.item).item_id == item_id) {
          from = slot.position;
        }
      });
  const std::optional<game::item::BodyPart> part =
      game::inventory::FindWearBodyPart(*character_data_, item_id);
  if (from == 0 || !part) {
    return false;
  }
  return MoveSlotPosition(
      {.tab = InventoryType::kEquip,
       .from = from,
       .to = static_cast<int16_t>(-std::to_underlying(*part)),
       .count = 1});
}

bool User::MoveSlotPosition(
    const game::inventory::ChangeSlotPositionRequest& request) {
  const int64_t now = util::NowUnixMillis();
  const auto change = game::inventory::PlanMove(
      *character_data_,
      EquipCheckTotals(
          game::inventory::FindReplacedEquips(*character_data_, request), now),
      request, now);
  if (!change) {
    util::LogDebug(
        "[Item] {} CP 155 tab {} {} -> {} refused ({})", character_id_,
        static_cast<int>(std::to_underlying(request.tab)), request.from,
        request.to, static_cast<int>(std::to_underlying(change.error())));
    ApplyInventoryChange({}, true);
    return false;
  }
  ApplyInventoryChange(*change, true);
  ApplyFirstEquip(*change);
  const bool look_changed = std::ranges::any_of(
      change->operations(),
      [](const game::inventory::InventoryOperation& operation) {
        return operation.tab == InventoryType::kEquip &&
               (game::inventory::IsVisibleEquipPosition(operation.position) ||
                (operation.type ==
                     game::inventory::InventoryOperationType::kMove &&
                 game::inventory::IsVisibleEquipPosition(
                     static_cast<int16_t>(operation.value))));
      });
  if (look_changed && field_ != nullptr) {
    BroadcastAvatarModified();
  }
  return true;
}

void User::ApplyFirstEquip(const game::inventory::InventoryChange& moved) {
  game::inventory::InventoryChange bound;
  game::character::NonCombatStatExp trait_exp{};
  game::inventory::Inventory& equips =
      character_data_->mutable_inventory(InventoryType::kEquip);
  for (const game::inventory::InventoryOperation& operation :
       moved.operations()) {
    if (operation.tab != InventoryType::kEquip ||
        operation.type != game::inventory::InventoryOperationType::kMove) {
      continue;
    }
    for (const int64_t end : {int64_t{operation.position}, operation.value}) {
      if (end >= 0) {
        continue;
      }
      const auto position = static_cast<int16_t>(end);
      const game::inventory::InventoryItem* slot = equips.Find(position);
      const auto* equip =
          slot != nullptr ? std::get_if<game::item::ItemSlotEquip>(&slot->item)
                          : nullptr;
      const wz::ItemTemplate* source =
          equip != nullptr ? wz::ItemInfo::Get().GetItem(equip->base.item_id)
                           : nullptr;
      if (source == nullptr) {
        continue;
      }
      game::inventory::InventoryItem updated = *slot;
      auto& updated_equip = std::get<game::item::ItemSlotEquip>(updated.item);
      const bool binded = game::item::BindWhenEquipped(updated_equip, *source);
      const game::character::NonCombatStatExp gained =
          game::item::TakeNonCombatStatExpUp(updated_equip, *source);
      const bool gave_exp = std::ranges::any_of(
          gained, [](const int32_t value) { return value != 0; });
      if (!binded && !gave_exp) {
        continue;
      }
      const game::inventory::InventoryOperation shown{
          .type = game::inventory::InventoryOperationType::kAdd,
          .tab = InventoryType::kEquip,
          .position = position,
          .value = 1,
          .item_id = updated_equip.base.item_id,
          .date_expire = updated_equip.base.date_expire,
          .client_only = true};
      if (!bound.Push(shown)) {
        break;
      }
      for (size_t i = 0; i < trait_exp.size(); ++i) {
        trait_exp[i] += gained[i];
      }
      util::LogDebug("[Item] {} equip {} first equip:{}{}", character_id_,
                     updated_equip.base.item_id, binded ? " bound" : "",
                     gave_exp ? " trait exp" : "");
      equips.Put(std::move(updated));
    }
  }
  if (!bound.empty()) {
    MarkDirty();
    ApplyInventoryChange(bound, false);
  }
  std::ignore = IncNonCombatStatExp(trait_exp, true);
}

void User::OnArrangeItemRequest(
    const InventoryType tab, const game::inventory::ArrangeOrder order,
    const std::chrono::steady_clock::time_point now) {
  const auto send_result = [&] {
    socket_->SendPacket(order == game::inventory::ArrangeOrder::kGather
                            ? net::packets::wvs_context::GatherItemResult(tab)
                            : net::packets::wvs_context::SortItemResult(tab));
  };
  if (now - last_arrange_item_ < kArrangeItemInterval) {
    ApplyInventoryChange({}, true);
    send_result();
    return;
  }
  last_arrange_item_ = now;
  const auto change =
      game::inventory::PlanArrangeItem(*character_data_, tab, order);
  if (!change) {
    util::LogDebug("[Item] {} arrange tab {} order {} refused ({})",
                   character_id_, static_cast<int>(std::to_underlying(tab)),
                   static_cast<int>(std::to_underlying(order)),
                   static_cast<int>(std::to_underlying(change.error())));
    ApplyInventoryChange({}, true);
    send_result();
    return;
  }
  if (!change->merge.empty()) {
    ApplyInventoryChange(change->merge, false);
  }
  ApplyInventoryChange(change->move, true);
  send_result();
}

std::optional<game::inventory::InventoryError> User::CanExchangeItems(
    const std::span<const ItemDelta> items) const {
  game::inventory::PlanBuilder builder(*character_data_);
  for (const ItemDelta& item : items) {
    builder.Adjust(item);
  }
  const auto change = builder.Finish(available_item_sns());
  return change ? std::nullopt : std::optional(change.error());
}

std::optional<game::inventory::InventoryError> User::ExchangeItems(
    const std::span<const ItemDelta> items, const int64_t money,
    const bool show_effect) {
  const CharacterStat& stat = character_data_->character_stat();
  if ((money < 0 && money < -stat.money) ||
      (money > 0 && stat.money > game::constants::kMaxMoney - money)) {
    return game::inventory::InventoryError::kInvalidCount;
  }
  game::inventory::PlanBuilder builder(*character_data_);
  std::array<game::quest::QuestActItemDelta, game::inventory::kMaxPlanRequests>
      shown{};
  size_t shown_count = 0;
  for (const ItemDelta& item : items) {
    builder.Adjust(item);
    if (item.count != 0 && shown_count < shown.size()) {
      shown[shown_count++] = {.item_id = item.item_id, .count = item.count};
    }
  }
  const auto change = builder.Finish(available_item_sns());
  if (!change) {
    return change.error();
  }
  if (!change->empty()) {
    ApplyInventoryChange(*change, false);
  }
  if (money != 0 && !IncMoney(money, show_effect)) {
    util::LogError("[Inventory] {} money change {} failed after items",
                   character_id_, money);
  }
  if (show_effect && shown_count > 0) {
    SendItemEffect(std::span(shown).first(shown_count));
  }
  return std::nullopt;
}

void User::SendItemEffect(
    const std::span<const game::quest::QuestActItemDelta> items) {
  std::array<net::packets::user::QuestEffectItem,
             game::inventory::kMaxPlanRequests * 2>
      lines{};
  const size_t count = std::min(items.size(), lines.size());
  for (size_t i = 0; i < count; ++i) {
    lines[i] = {.item_id = items[i].item_id, .count = items[i].count};
  }
  if (count > 0) {
    socket_->SendPacket(net::packets::user::UserEffectLocalQuest(
        std::span(lines).first(count)));
  }
}

void User::SetQuestEx(const uint16_t quest_id, const std::string_view key,
                      const std::string_view value) {
  const std::string_view whole =
      character_data_->SetQuestEx(quest_id, key, value);
  MarkDirty();
  socket_->SendPacket(
      net::packets::quest::QuestRecordExMessage(quest_id, whole));
}

bool User::SetTimedRecord(const std::string_view key,
                          const game::character::TimedRecordPeriod kind,
                          const int64_t value,
                          const std::chrono::system_clock::time_point now) {
  const uint8_t period_kind = std::to_underlying(kind);
  if (!game::character::IsValidTimedRecordKey(key) ||
      !game::character::IsValidTimedRecordPeriod(period_kind)) {
    util::LogError("[TimedRecord] {} refused key '{}' with period kind {}",
                   character_id_, key, period_kind);
    return false;
  }
  std::vector<game::character::TimedRecord>& records =
      character_data_->mutable_records().timed_records;
  const size_t dropped =
      std::erase_if(records, [now](const game::character::TimedRecord& row) {
        return !game::character::IsLiveTimedRecord(row, now);
      });
  const int32_t period = game::character::TimedRecordPeriodIndex(kind, now);
  const auto found = std::ranges::find_if(
      records, [key](const game::character::TimedRecord& row) {
        return row.record_key.view() == key;
      });
  if (found != records.end()) {
    found->period_kind = period_kind;
    found->period = period;
    found->value = value;
  } else if (records.size() >= game::constants::kMaxTimedRecords) {
    util::LogError("[TimedRecord] {} refused key '{}': {} records already",
                   character_id_, key, records.size());
    if (dropped > 0) {
      MarkDirty();
    }
    return false;
  } else {
    game::character::TimedRecord& row = records.emplace_back();
    row.record_key.assign(key);
    row.period_kind = period_kind;
    row.period = period;
    row.value = value;
  }
  MarkDirty();
  return true;
}

std::optional<int64_t> User::AddTimedRecord(
    const std::string_view key, const game::character::TimedRecordPeriod kind,
    const int64_t delta, const std::chrono::system_clock::time_point now) {
  const int64_t current = game::character::GetTimedRecord(
      character_data_->records(), key, kind, now);
  constexpr int64_t kHighest = std::numeric_limits<int64_t>::max();
  constexpr int64_t kLowest = std::numeric_limits<int64_t>::min();
  if ((delta > 0 && current > kHighest - delta) ||
      (delta < 0 && current < kLowest - delta)) {
    util::LogError("[TimedRecord] {} refused key '{}': {} + {} overflows",
                   character_id_, key, current, delta);
    return std::nullopt;
  }
  const int64_t value = current + delta;
  if (!SetTimedRecord(key, kind, value, now)) {
    return std::nullopt;
  }
  return value;
}

void User::ClearTimedRecords(const std::string_view prefix) {
  const size_t removed =
      std::erase_if(character_data_->mutable_records().timed_records,
                    [prefix](const game::character::TimedRecord& row) {
                      return row.record_key.view().starts_with(prefix);
                    });
  if (removed > 0) {
    MarkDirty();
  }
}

namespace {

void LogForcedUnsupportedQuestAct(const wz::QuestTemplate& quest,
                                  const wz::QuestAct& act,
                                  const QuestRequest& request) {
  if (request.force && !game::quest::IsActSupported(act)) {
    util::LogWarn(
        "[Quest] forced quest {} skips act keys the server does not apply",
        quest.quest_id());
  }
}

}  // namespace

void User::RefuseQuestAct(const wz::QuestTemplate& quest,
                          const game::quest::QuestActError error,
                          const bool start) {
  using net::packets::quest::QuestResultType;
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  util::LogInfo("[Quest] {} quest {} {} act refused: error {}", character_id_,
                quest_id, start ? "start" : "complete",
                static_cast<int32_t>(std::to_underlying(error)));
  switch (error) {
    case game::quest::QuestActError::kInventoryFull:
      socket_->SendPacket(
          net::packets::quest::UserQuestResultActFailedInventory(quest_id,
                                                                 start));
      return;
    case game::quest::QuestActError::kMeso:
      socket_->SendPacket(net::packets::quest::UserQuestResultActFailed(
          QuestResultType::kActFailedMeso));
      return;
    case game::quest::QuestActError::kOverflowMeso:
      socket_->SendPacket(net::packets::quest::UserQuestResultActFailed(
          QuestResultType::kActFailedOverflowMeso));
      return;
    case game::quest::QuestActError::kOnlyItem:
      socket_->SendPacket(net::packets::quest::UserQuestResultActFailed(
          QuestResultType::kActFailedOnlyItem));
      return;
    case game::quest::QuestActError::kUnsupported:
      util::LogWarn("[Quest] {} act of quest {} has a key the server lacks",
                    start ? "Start" : "Complete", quest_id);
      break;
    case game::quest::QuestActError::kUnknown:
      break;
  }
  socket_->SendPacket(net::packets::quest::UserQuestResultActFailedUnknown());
}

void User::ApplyQuestAct(const wz::QuestTemplate& quest,
                         const game::quest::QuestActPlan& plan,
                         const bool start, const QuestRequest& request,
                         const int64_t now) {
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  if (!plan.inventory.empty()) {
    ApplyInventoryChange(plan.inventory, false);
  }
  SendItemEffect(plan.deltas());
  if (plan.money != 0 && !IncMoney(plan.money, true)) {
    util::LogError("[Quest] {} money {} of quest {} failed after the plan",
                   character_id_, plan.money, quest_id);
  }
  if (plan.exp > 0) {
    std::ignore = IncExp(
        plan.exp,
        net::packets::message::IncExpMessage{
            .is_last_hit = kQuestExpLastHit, .inc_exp = 0, .on_quest = true});
  }
  if (plan.pop != 0) {
    std::ignore = IncPop(plan.pop, true);
  }
  if (plan.sp != 0) {
    std::ignore = IncSp(plan.sp, true);
  }
  std::ignore = IncNonCombatStatExp(plan.trait_exp, false);
  if (!plan.skill_records().empty()) {
    for (const game::character::SkillRecord& skill : plan.skill_records()) {
      character_data_->SetSkillRecord(skill);
    }
    MarkDirty();
    RecalcStats();
    socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
        *character_data_, plan.skill_records(), false, kShowSkillChatLog));
    if (const uint64_t clamped = ClampHpMpToMax(); clamped != 0) {
      SendStatChanged(clamped);
    }
  }
  if (const wz::ItemTemplate* buff_item =
          wz::ItemInfo::Get().GetItem(plan.buff_item_id);
      buff_item != nullptr) {
    ApplyItemBuff(game::item::GetStatChangeEffect(*buff_item).buff,
                  plan.buff_item_id, std::chrono::steady_clock::now());
    socket_->SendPacket(net::packets::message::GiveBuff(plan.buff_item_id));
  }
  for (const wz::QuestActSetEx& set : plan.set_ex) {
    const std::optional<uint16_t> target = QuestIdOf(set.qr_id);
    if (!target) {
      continue;
    }
    // GetQuestRecordValue 0x16E14D0 reads a keyless setEx as the record
    if (set.key.empty()) {
      SetQuestRecord(*target, set.value);
    } else {
      SetQuestEx(*target, set.key, set.value);
    }
  }
  for (const wz::QuestRecord& other : plan.quests) {
    const std::optional<uint16_t> target = QuestIdOf(other.id);
    if (!target || *target == quest_id) {
      continue;
    }
    if (other.state == kActQuestStateNone) {
      StopQuestTimer(*target);
      character_data_->RemoveQuest(*target);
      socket_->SendPacket(
          net::packets::quest::QuestRecordMessageNone(*target, false));
    } else if (other.state == kActQuestStatePerform) {
      character_data_->SetQuest(*target, character_data_->GetQuest(*target));
      socket_->SendPacket(net::packets::quest::QuestRecordMessagePerform(
          *target, character_data_->GetQuest(*target)));
    } else {
      StopQuestTimer(*target);
      character_data_->SetQuestComplete(*target, now);
      socket_->SendPacket(
          net::packets::quest::QuestRecordMessageComplete(*target, now));
      RefreshOriginalLinkedSkill(*target);
    }
    MarkDirty();
  }
  if (start) {
    const std::string value =
        plan.has_info && plan.info_quest == quest_id
            ? std::string(plan.info)
            : game::quest::InitialMobRecord(quest.complete_demand());
    SetQuestRecord(quest_id, value);
    if (quest.time_limit() > 0) {
      StartQuestTimer(quest, now);
    }
  } else {
    StopQuestTimer(quest_id);
    character_data_->SetQuestComplete(quest_id, now);
    const auto completes = character_data_->quest_complete();
    const auto done = std::ranges::find(
        completes, quest_id, &game::character::QuestComplete::quest_id);
    socket_->SendPacket(net::packets::quest::QuestRecordMessageComplete(
        quest_id, done->completed_at));
  }
  if (plan.has_info && plan.info_quest != quest_id) {
    character_data_->SetQuest(plan.info_quest, plan.info);
    socket_->SendPacket(net::packets::quest::QuestRecordMessagePerform(
        plan.info_quest, plan.info));
  }
  MarkDirty();
  socket_->SendPacket(net::packets::quest::UserQuestResultActSuccess(
      quest_id, request.npc_template_id, plan.next_quest,
      start ? quest.start_navi() != 0 : kNoNavigationAfterComplete));
  if (!start) {
    RefreshOriginalLinkedSkill(quest_id);
  }
}

// CQuest::StartQuest 0xBEE7C0 mode 1. Auto start refusals get no notice
QuestActOutcome User::StartQuest(const wz::QuestTemplate& quest,
                                 const QuestRequest& request,
                                 const int64_t now) {
  const game::quest::QuestDemandContext context{
      .character = *character_data_,
      .npc_template_id = request.npc_template_id,
      .field_id = field_ != nullptr ? field_->field_id() : 0,
      .now = now,
      .temporary_stats = &temporary_stats_};
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  const bool silent = quest.auto_start() != 0;
  if (request.force ? game::quest::GetQuestState(*character_data_, quest_id) ==
                          game::quest::QuestState::kPerform
                    : !game::quest::CheckStartDemand(quest, context)) {
    if (!silent && !request.force) {
      socket_->SendPacket(
          net::packets::quest::UserQuestResultActFailedUnknown());
    }
    return {.result = QuestActResult::kDemandFailed,
            .transfer_field = 0,
            .portal_name = {}};
  }
  if (quest.time_limit() > 0 && !HasQuestTimerRoom(quest_id)) {
    RefuseQuestAct(quest, game::quest::QuestActError::kUnknown, true);
    return {.result = QuestActResult::kActFailed,
            .transfer_field = 0,
            .portal_name = {}};
  }
  LogForcedUnsupportedQuestAct(quest, quest.start_act(), request);
  auto plan = game::quest::PlanAct({.quest = quest,
                                    .act = quest.start_act(),
                                    .character = *character_data_,
                                    .selection = request.selection,
                                    .random = QuestRandom(),
                                    .sns_available = available_item_sns(),
                                    .now = now,
                                    .skip_unsupported_keys = request.force});
  if (!plan) {
    RefuseQuestAct(quest, plan.error(), true);
    return {.result = QuestActResult::kActFailed,
            .transfer_field = 0,
            .portal_name = {}};
  }
  ApplyQuestAct(quest, *plan, true, request, now);
  return {.result = QuestActResult::kDone,
          .transfer_field = plan->transfer_field,
          .portal_name = plan->portal_name};
}

// CQuest::StartQuest 0xBEE7C0 mode 2
QuestActOutcome User::CompleteQuest(const wz::QuestTemplate& quest,
                                    const QuestRequest& request,
                                    const int64_t now) {
  const game::quest::QuestDemandContext context{
      .character = *character_data_,
      .npc_template_id = request.npc_template_id,
      .field_id = field_ != nullptr ? field_->field_id() : 0,
      .now = now,
      .temporary_stats = &temporary_stats_};
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  if (request.force ? game::quest::GetQuestState(*character_data_, quest_id) !=
                          game::quest::QuestState::kPerform
                    : !game::quest::CheckCompleteDemand(quest, context)) {
    if (quest.auto_complete() == 0 && !request.force) {
      socket_->SendPacket(
          net::packets::quest::UserQuestResultActFailedUnknown());
    }
    return {.result = QuestActResult::kDemandFailed,
            .transfer_field = 0,
            .portal_name = {}};
  }
  LogForcedUnsupportedQuestAct(quest, quest.complete_act(), request);
  const auto supplement = game::evolving::TrainingCourseReward(
      quest_id, character_data_->character_stat().level);
  auto plan = game::quest::PlanAct({.quest = quest,
                                    .act = quest.complete_act(),
                                    .character = *character_data_,
                                    .selection = request.selection,
                                    .random = QuestRandom(),
                                    .sns_available = available_item_sns(),
                                    .now = now,
                                    .skip_unsupported_keys = request.force,
                                    .supplement = supplement});
  if (!plan) {
    RefuseQuestAct(quest, plan.error(), false);
    return {.result = QuestActResult::kActFailed,
            .transfer_field = 0,
            .portal_name = {}};
  }
  ApplyQuestAct(quest, *plan, false, request, now);
  return {.result = QuestActResult::kDone,
          .transfer_field = plan->transfer_field,
          .portal_name = plan->portal_name};
}

// CWvsContext::ResignQuest 0x16DB9F0 drops its record. A refusal resends it
bool User::ResignQuest(const wz::QuestTemplate& quest) {
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  if (game::quest::GetQuestState(*character_data_, quest_id) !=
      game::quest::QuestState::kPerform) {
    return false;
  }
  const auto taken =
      quest.resign_blocked() == 0
          ? game::quest::PlanResign(quest, *character_data_)
          : std::unexpected(game::quest::QuestActError::kUnknown);
  if (!taken) {
    socket_->SendPacket(net::packets::quest::QuestRecordMessagePerform(
        quest_id, character_data_->GetQuest(quest_id)));
    return false;
  }
  if (!taken->empty()) {
    ApplyInventoryChange(*taken, false);
  }
  StopQuestTimer(quest_id);
  character_data_->RemoveQuest(quest_id);
  MarkDirty();
  socket_->SendPacket(net::packets::quest::QuestRecordMessageNone(
      quest_id, kKeepQuestComplete));
  return true;
}

void User::SetQuestRecord(const uint16_t quest_id,
                          const std::string_view value) {
  const bool was_completed = character_data_->RemoveQuestComplete(quest_id);
  character_data_->SetQuest(quest_id, value);
  MarkDirty();
  socket_->SendPacket(net::packets::quest::QuestRecordMessagePerform(
      quest_id, character_data_->GetQuest(quest_id)));
  if (was_completed) {
    RefreshOriginalLinkedSkill(quest_id);
  }
}

void User::CompleteQuestWithoutAct(const uint16_t quest_id) {
  const int64_t now = util::NowUnixMillis();
  character_data_->SetQuestComplete(quest_id, now);
  MarkDirty();
  socket_->SendPacket(
      net::packets::quest::QuestRecordMessageComplete(quest_id, now));
  RefreshOriginalLinkedSkill(quest_id);
}

void User::ResetQuestWithoutAct(const uint16_t quest_id) {
  const bool active = character_data_->RemoveQuest(quest_id);
  const bool completed = character_data_->RemoveQuestComplete(quest_id);
  if (active || completed) {
    StopQuestTimer(quest_id);
    MarkDirty();
    socket_->SendPacket(
        net::packets::quest::QuestRecordMessageNone(quest_id, completed));
    RefreshOriginalLinkedSkill(quest_id);
  }
}

void User::OnMobKilled(const int32_t mob_id, const int32_t count) {
  const wz::QuestInfo& quests = wz::QuestInfo::Get();
  const game::quest::QuestIndex& index = game::quest::QuestIndex::Get();
  const auto count_kills = [&](const int32_t demand_mob_id) {
    for (const uint16_t quest_id : index.QuestsByMob(demand_mob_id)) {
      if (game::quest::GetQuestState(*character_data_, quest_id) !=
          game::quest::QuestState::kPerform) {
        continue;
      }
      const wz::QuestTemplate* quest = quests.GetQuest(quest_id);
      if (quest == nullptr) {
        continue;
      }
      std::optional<std::string> next = game::quest::AddMobKill(
          character_data_->GetQuest(quest_id), quest->complete_demand(),
          demand_mob_id, count);
      if (!next) {
        continue;
      }
      character_data_->SetQuest(quest_id, *next);
      MarkDirty();
      socket_->SendPacket(net::packets::quest::QuestRecordMessagePerform(
          quest_id, character_data_->GetQuest(quest_id)));
    }
  };
  count_kills(mob_id);
  for (const int32_t group_id : index.QuestCountGroupsOf(mob_id)) {
    count_kills(group_id);
  }
  CountAntiMacroKills(count);
}

void User::CompleteNpcSpeech(const wz::QuestTemplate& quest,
                             const wz::QuestNpcSpeech& entry) {
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  const std::string talked = game::quest::AppendNpcSpeech(
      character_data_->GetQuestEx(quest_id, game::quest::kNpcSpeechQuestExKey),
      entry);
  SetQuestEx(quest_id, game::quest::kNpcSpeechQuestExKey, talked);
  socket_->SendPacket(net::packets::quest::CompleteNpcSpeechSuccess());
  util::LogInfo("[Quest] {} talked to npc {} (order {}) for quest {}",
                character_id_, entry.npc, entry.order, quest_id);
}

void User::LoadQuestTimers() {
  quest_timers_loaded_ = true;
  quest_timer_count_ = 0;
  const wz::QuestInfo& quests = wz::QuestInfo::Get();
  for (const game::character::QuestRecord& record :
       character_data_->quest_records()) {
    const wz::QuestTemplate* quest = quests.GetQuest(record.quest_id);
    if (quest == nullptr || quest->time_limit() <= 0 ||
        quest_timer_count_ == quest_timers_.size()) {
      continue;
    }
    const std::optional<int64_t> deadline =
        util::ParseInt64(character_data_->GetQuestEx(
            record.quest_id, game::quest::kQuestTimerEndQuestExKey));
    if (deadline) {
      quest_timers_[quest_timer_count_++] = {.quest_id = record.quest_id,
                                             .deadline = *deadline};
    }
  }
}

bool User::HasQuestTimerRoom(const uint16_t quest_id) const {
  const auto running = std::span(quest_timers_).first(quest_timer_count_);
  return quest_timer_count_ < quest_timers_.size() ||
         std::ranges::contains(running, quest_id, &QuestTimer::quest_id);
}

void User::StartQuestTimer(const wz::QuestTemplate& quest, const int64_t now) {
  if (!quest_timers_loaded_) {
    LoadQuestTimers();
  }
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  const int64_t limit_ms =
      static_cast<int64_t>(quest.time_limit()) * util::kMillisPerSecond;
  const int64_t deadline = now + limit_ms;
  const auto running = std::span(quest_timers_).first(quest_timer_count_);
  if (const auto found =
          std::ranges::find(running, quest_id, &QuestTimer::quest_id);
      found != running.end()) {
    found->deadline = deadline;
  } else if (quest_timer_count_ < quest_timers_.size()) {
    quest_timers_[quest_timer_count_++] = {.quest_id = quest_id,
                                           .deadline = deadline};
  } else {
    return;
  }
  std::ignore = character_data_->SetQuestEx(
      quest_id, game::quest::kQuestTimerEndQuestExKey,
      std::format("{}", deadline));
  MarkDirty();
  const net::packets::quest::QuestTimer timer{
      .quest_id = quest_id,
      .remaining_ms = static_cast<uint32_t>(util::ClampToInt32(limit_ms))};
  socket_->SendPacket(net::packets::quest::UserQuestResultStartQuestTimer(
      std::span(&timer, 1)));
}

bool User::StopQuestTimer(const uint16_t quest_id) {
  if (!quest_timers_loaded_) {
    LoadQuestTimers();
  }
  const auto running = std::span(quest_timers_).first(quest_timer_count_);
  const auto found =
      std::ranges::find(running, quest_id, &QuestTimer::quest_id);
  if (found == running.end()) {
    return false;
  }
  quest_timers_[static_cast<size_t>(found - running.begin())] =
      quest_timers_[--quest_timer_count_];
  std::ignore = character_data_->SetQuestEx(
      quest_id, game::quest::kQuestTimerEndQuestExKey, {});
  MarkDirty();
  socket_->SendPacket(
      net::packets::quest::UserQuestResultEndQuestTimer(quest_id));
  return true;
}

void User::SendQuestTimers(const int64_t now) {
  if (std::exchange(quest_timers_shown_, true)) {
    return;
  }
  if (!quest_timers_loaded_) {
    LoadQuestTimers();
  }
  if (quest_timer_count_ == 0) {
    return;
  }
  std::array<net::packets::quest::QuestTimer, kMaxQuestTimers> timers{};
  for (size_t index = 0; index < quest_timer_count_; ++index) {
    timers[index] = {
        .quest_id = quest_timers_[index].quest_id,
        .remaining_ms = static_cast<uint32_t>(util::ClampToInt32(
            std::max<int64_t>(quest_timers_[index].deadline - now, 0)))};
  }
  socket_->SendPacket(net::packets::quest::UserQuestResultStartQuestTimer(
      std::span(timers).first(quest_timer_count_)));
}

void User::UpdateQuestTimers(const int64_t now) {
  size_t index = 0;
  while (index < quest_timer_count_) {
    const QuestTimer timer = quest_timers_[index];
    if (timer.deadline > now) {
      ++index;
      continue;
    }
    quest_timers_[index] = quest_timers_[--quest_timer_count_];
    socket_->SendPacket(
        net::packets::quest::UserQuestResultActFailedTimeOver(timer.quest_id));
    std::ignore = character_data_->SetQuestEx(
        timer.quest_id, game::quest::kQuestTimerEndQuestExKey, {});
    if (game::quest::GetQuestState(*character_data_, timer.quest_id) ==
        game::quest::QuestState::kPerform) {
      character_data_->RemoveQuest(timer.quest_id);
      socket_->SendPacket(net::packets::quest::QuestRecordMessageNone(
          timer.quest_id, kKeepQuestComplete));
    }
    MarkDirty();
    util::LogInfo("[Quest] {} quest {} ran out of time", character_id_,
                  timer.quest_id);
  }
}

// Combat (CUserLocal attacks, hits and keydown holds)

game::combat::AttackCount User::GetAttackCount(
    const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
    const int32_t skill_level,
    const game::combat::CalcDamageSkillSource& skills) const {
  return GetAttackCount(request, skill, skill_level, skills, temporary_stats_);
}

game::combat::AttackCount User::GetAttackCount(
    const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
    const int32_t skill_level,
    const game::combat::CalcDamageSkillSource& skills,
    const game::stat::TemporaryStats& temporary) const {
  game::combat::AttackCountInput input = game::combat::MakeAttackCountInput(
      *character_data_, basic_stat_, passive_skill_data_, temporary, skills,
      request, skill, skill_level,
      field_ == nullptr ? 0 : field_->field_template().field_type());
  input.voyage_target_up =
      game::skill::GetVoyageTargetUp(*this, request.skill_id);
  return game::combat::GetAttackCount(input);
}

std::optional<game::combat::RepeatSkill> User::FindRepeatAttack(
    const int32_t skill_id, const wz::SkillLevelData& skill,
    const std::chrono::steady_clock::time_point now) const {
  if (game::combat::IsRepeatCastSkill(skill_id)) {
    if (repeat_skill_ && repeat_skill_->skill_id == skill_id &&
        !repeat_skill_->stat && now <= repeat_skill_->end) {
      return repeat_skill_;
    }
    return std::nullopt;
  }
  if (!game::combat::IsTemporaryStatRepeatSkill(skill_id)) {
    return std::nullopt;
  }
  const game::stat::TemporaryStats* stats = &temporary_stats_;
  std::optional<game::stat::CharacterTemporaryStat> stat =
      game::combat::GetRepeatSkillStat(skill_id, temporary_stats_);
  game::stat::TemporaryStats grace;
  const auto since = now - game::constants::kAttackCountGrace;
  if (!stat && temporary_stats_.HasEndedSince(since)) {
    grace = temporary_stats_.WithEndedSince(since);
    stat = game::combat::GetRepeatSkillStat(skill_id, grace);
    stats = &grace;
  }
  if (!stat) {
    return std::nullopt;
  }
  const game::stat::TemporaryStatEntry* entry = stats->Get(*stat);
  const auto started = entry != nullptr ? entry->start : now;
  if (repeat_skill_ && repeat_skill_->skill_id == skill_id &&
      repeat_skill_->stat == stat && repeat_skill_->started == started) {
    return repeat_skill_;
  }
  return game::combat::MakeTemporaryStatRepeat(skill_id, *stat, skill, started);
}

void User::RecordFreshMobStatus(
    const game::mob::Mob& mob, const game::mob::MobStatFlag stat,
    const std::chrono::steady_clock::time_point now) {
  const auto found =
      std::ranges::find_if(fresh_mob_statuses(), [&](const auto& entry) {
        return entry.mob_id == mob.object_id() && entry.stat == stat;
      });
  if (found != fresh_mob_statuses().end() ||
      fresh_mob_status_count_ == fresh_mob_statuses_.size()) {
    return;
  }
  auto& entry = fresh_mob_statuses_[fresh_mob_status_count_++];
  entry = {.mob_id = mob.object_id(),
           .stat = stat,
           .stat_index = mob.calc_damage_stat_index(),
           .at = now};
  if (const auto* before = mob.GetTemporaryStat(stat)) {
    entry.before = *before;
  }
}

game::combat::AttackReplayInput User::MakeAttackReplayInput(
    const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
    const game::combat::CalcDamageSkillSource& skills,
    const game::combat::AttackCount& count) const {
  const game::field::Ar01AreaPad ar01 =
      field_ == nullptr
          ? game::field::Ar01AreaPad{}
          : field_->GetAr01AreaPad(*this, game::field::FieldClock::now());
  const game::combat::ReplaySession session{
      .character_id = character_id_,
      .party_id = static_cast<int32_t>(party_members_.party_id),
      .skill_values = &client_calc_damage_values_.applied(),
      .next_attack_critical = damage_replay_.next_attack_critical(),
      .field_type =
          field_ == nullptr ? 0 : field_->field_template().field_type(),
      .star_force_class = GetStarForceClass(),
      .additional = &additional_item_effect_,
      .final_attack_source_skill = final_attack_source_skill_,
      .ar01_pad = ar01.pad,
      .ar01_alternative = ar01.alternative};
  // CUserZeroSub 0x157E8C5 / 0x15839F2: the standby form's passives
  const bool zero_sub =
      request.zero_tag != 0 && zero_sub_passive_skill_data_ != nullptr;
  game::combat::AttackReplayInput input = game::combat::MakeAttackReplayInput(
      session, *character_data_, basic_stat_, secondary_stat_,
      zero_sub ? *zero_sub_passive_skill_data_ : passive_skill_data_,
      temporary_stats_, skills, request, skill, count);
  // The Zero sub senders pass a new, empty mMicroBuffEndTime ZMap
  if (request.zero_tag == 0) {
    input.user.micro_buff_end_times =
        std::span(micro_buffs_).first(micro_buff_count_);
  }
  const game::stat::PassiveSkillData& psd =
      zero_sub ? *zero_sub_passive_skill_data_ : passive_skill_data_;
  const std::optional<size_t> counted =
      TakeEarlierAttackCount(input, session, skills, skill, psd);
  AddCalcDamageValuesVariants(input);
  game::combat::AddSkillReplayVariants(*this, input);
  AddGuidedBulletVariant(input);
  if (counted) {
    AddTemporaryVariants(
        input, session, skills, skill, psd,
        (*temporary_replay_states_)[kAttackCountReplayState].temporary,
        *counted);
  } else {
    AddTemporaryVariants(input, session, skills, skill, psd, temporary_stats_,
                         client_calc_damage_values_.pending_count());
  }
  if (!fresh_mob_statuses().empty()) {
    const size_t count_before = input.variant_count;
    auto variant = game::combat::MakeBaseVariant(
        input, game::combat::ReplayVariantKind::kMobStatusStepBack, 0);
    variant.previous_mob_statuses = true;
    std::ignore = game::combat::AddReplayVariant(input, variant);
    for (size_t index = 0; index < count_before; ++index) {
      variant = input.variants[index];
      variant.previous_mob_statuses = true;
      std::ignore = game::combat::AddReplayVariant(input, variant);
    }
  }
  return input;
}

bool User::FitsPendingAttackCount(
    const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
    const int32_t skill_level,
    const game::combat::CalcDamageSkillSource& skills,
    const std::chrono::steady_clock::time_point now) const {
  const game::skill::ClientCalcDamageValues& pending =
      client_calc_damage_values_;
  const auto since = now - game::constants::kTemporaryBeforeLifetime;
  size_t reverted = 0;
  for (size_t depth = pending.pending_count(); depth-- > 0;) {
    if (pending.IsBareMarkerAt(depth, since) ||
        reverted == game::constants::kMaxTemporaryReplayVariants) {
      break;
    }
    if (!pending.HoldsBeforeAt(depth, since)) {
      continue;
    }
    if (temporary_replay_states_ == nullptr) {
      temporary_replay_states_ = std::make_unique<TemporaryReplayStates>();
    }
    game::stat::TemporaryStats& earlier =
        (*temporary_replay_states_)[kAttackCountReplayState].temporary;
    if (reverted++ == 0) {
      earlier = temporary_stats_;
    }
    earlier.Revert(pending.BeforeAt(depth));
    const game::combat::AttackCount count =
        GetAttackCount(request, skill, skill_level, skills, earlier);
    if (std::cmp_less_equal(request.target_count,
                            std::max(count.max_targets, 1)) &&
        std::cmp_less_equal(request.hit_count,
                            game::combat::GetMaxSentAttackHits(
                                count, skills, request.type, request.skill_id,
                                character_data_->character_stat().job))) {
      return true;
    }
  }
  return false;
}

std::optional<size_t> User::TakeEarlierAttackCount(
    game::combat::AttackReplayInput& input,
    const game::combat::ReplaySession& session,
    const game::combat::CalcDamageSkillSource& skills,
    const wz::SkillEntry* skill,
    const game::stat::PassiveSkillData& psd) const {
  if (input.support != game::combat::CalcDamageSupport::kLineCount) {
    return std::nullopt;
  }
  const game::skill::ClientCalcDamageValues& pending =
      client_calc_damage_values_;
  const game::combat::AttackRequest& request = *input.request;
  // A count the latest stats give by this rule differs for another reason
  if (std::cmp_equal(request.hit_count,
                     GetAttackCount(request, skill, request.skill_level, skills,
                                    temporary_stats_)
                         .lines)) {
    return std::nullopt;
  }
  const std::chrono::steady_clock::time_point since =
      std::chrono::steady_clock::now() -
      game::constants::kTemporaryBeforeLifetime;
  size_t reverted = 0;
  for (size_t depth = pending.pending_count(); depth-- > 0;) {
    if (pending.IsBareMarkerAt(depth, since) ||
        reverted == game::constants::kMaxTemporaryReplayVariants) {
      break;
    }
    if (!pending.HoldsBeforeAt(depth, since)) {
      continue;
    }
    if (temporary_replay_states_ == nullptr) {
      temporary_replay_states_ = std::make_unique<TemporaryReplayStates>();
    }
    game::stat::TemporaryStats& earlier =
        (*temporary_replay_states_)[kAttackCountReplayState].temporary;
    if (reverted++ == 0) {
      earlier = temporary_stats_;
    }
    earlier.Revert(pending.BeforeAt(depth));
    // The client counted its lines with the level it sent
    const game::combat::AttackCount count =
        GetAttackCount(request, skill, request.skill_level, skills, earlier);
    if (std::cmp_not_equal(request.hit_count, count.lines) ||
        std::cmp_greater(request.target_count,
                         std::max(count.max_targets, 1))) {
      continue;
    }
    game::combat::AttackReplayInput rebuilt =
        game::combat::MakeAttackReplayInput(
            session, *character_data_, basic_stat_, secondary_stat_, psd,
            earlier, skills, request, skill, count);
    if (rebuilt.support != game::combat::CalcDamageSupport::kExact) {
      continue;
    }
    rebuilt.user.micro_buff_end_times = input.user.micro_buff_end_times;
    util::LogDebug(
        "[Damage] {} skill {} sent {} lines, the count before {} "
        "unacknowledged temporary stat packets",
        character_id_, request.skill_id, request.hit_count,
        pending.pending_count() - depth);
    input = rebuilt;
    return depth;
  }
  return std::nullopt;
}

int32_t User::GetGuidedBulletBefore() const {
  if (!guided_bullet_step_.moved ||
      std::chrono::steady_clock::now() - guided_bullet_step_.changed_at >
          game::constants::kGuidedBulletStepWindow) {
    return game::combat::kGuidedBulletAsLive;
  }
  return guided_bullet_step_.previous_mob_id;
}

void User::AddGuidedBulletVariant(
    game::combat::AttackReplayInput& input) const {
  const int32_t before = GetGuidedBulletBefore();
  if (input.support != game::combat::CalcDamageSupport::kExact ||
      before == game::combat::kGuidedBulletAsLive) {
    return;
  }
  game::combat::ReplayVariant variant = game::combat::MakeBaseVariant(
      input, game::combat::ReplayVariantKind::kGuidedBulletBefore, 0);
  variant.guided_bullet_before = before;
  std::ignore = game::combat::AddReplayVariant(input, variant);
}

void User::AddTemporaryVariants(
    game::combat::AttackReplayInput& input,
    const game::combat::ReplaySession& session,
    const game::combat::CalcDamageSkillSource& skills,
    const wz::SkillEntry* skill, const game::stat::PassiveSkillData& psd,
    const game::stat::TemporaryStats& from, const size_t below) const {
  if (input.support != game::combat::CalcDamageSupport::kExact) {
    return;
  }
  const game::skill::ClientCalcDamageValues& pending =
      client_calc_damage_values_;
  game::skill::SkillValues values;
  size_t built = 0;
  // A client that holds its CP 255 back loses the earlier state after this
  const std::chrono::steady_clock::time_point since =
      std::chrono::steady_clock::now() -
      game::constants::kTemporaryBeforeLifetime;
  for (size_t depth = std::min(below, pending.pending_count()); depth-- > 0;) {
    if (pending.IsBareMarkerAt(depth, since) ||
        built == game::constants::kMaxTemporaryReplayVariants) {
      break;
    }
    if (!pending.HoldsBeforeAt(depth, since)) {
      continue;
    }
    if (temporary_replay_states_ == nullptr) {
      temporary_replay_states_ = std::make_unique<TemporaryReplayStates>();
    }
    game::combat::TemporaryReplayState& state =
        (*temporary_replay_states_)[built];
    state.temporary =
        built == 0 ? from : (*temporary_replay_states_)[built - 1].temporary;
    state.temporary.Revert(pending.BeforeAt(depth));
    ++built;
    const game::combat::AttackReplayInput rebuilt =
        game::combat::MakeAttackReplayInput(
            session, *character_data_, basic_stat_, secondary_stat_, psd,
            state.temporary, skills, *input.request, skill, input.count);
    if (rebuilt.support != game::combat::CalcDamageSupport::kExact) {
      continue;
    }
    state.user = rebuilt.user;
    state.user.micro_buff_end_times = input.user.micro_buff_end_times;
    pending.AppliedAt(depth, values);
    game::combat::ReplayVariant variant =
        game::combat::MakeCalcDamageValuesVariant(
            rebuilt, *character_data_, secondary_stat_, state.temporary, values,
            game::combat::ReplayVariantKind::kTemporaryAcknowledged,
            static_cast<int32_t>(depth));
    variant.user = &state.user;
    std::ignore = game::combat::AddReplayVariant(input, variant);
  }
}

void User::NoteGuidedBulletStep(
    const game::stat::TemporaryStatChanges& changes) {
  using game::stat::CharacterTemporaryStat;
  const game::stat::TemporaryStatBefore* before =
      changes.Find(CharacterTemporaryStat::kGuidedBullet);
  if (before == nullptr) {
    return;
  }
  const int32_t previous =
      before->existed && before->entry.value != 0
          ? before->entry.extra[game::stat::kGuidedBulletMobExtra]
          : 0;
  const int32_t marked =
      temporary_stats_.GetValue(CharacterTemporaryStat::kGuidedBullet) != 0
          ? temporary_stats_.GetExtra(CharacterTemporaryStat::kGuidedBullet,
                                      game::stat::kGuidedBulletMobExtra)
          : 0;
  if (previous == marked) {
    return;
  }
  guided_bullet_step_ = {.previous_mob_id = previous,
                         .changed_at = std::chrono::steady_clock::now(),
                         .moved = true};
}

void User::AddCalcDamageValuesVariants(
    game::combat::AttackReplayInput& input) const {
  if (input.support != game::combat::CalcDamageSupport::kExact) {
    return;
  }
  game::skill::SkillValues values;
  for (size_t depth = 1; depth <= client_calc_damage_values_.pending_count();
       ++depth) {
    if (!client_calc_damage_values_.HoldsValuesAt(depth - 1)) {
      continue;
    }
    client_calc_damage_values_.AppliedAt(depth, values);
    std::ignore = game::combat::AddReplayVariant(
        input, game::combat::MakeCalcDamageValuesVariant(
                   input, *character_data_, secondary_stat_, temporary_stats_,
                   values, game::combat::ReplayVariantKind::kAppliedValues,
                   static_cast<int32_t>(depth)));
  }
  if (!client_calc_damage_values_.HasUnprovenStep()) {
    return;
  }
  client_calc_damage_values_.BeforeUnprovenSteps(values);
  game::combat::ReplayVariant step_back =
      game::combat::MakeCalcDamageValuesVariant(
          input, *character_data_, secondary_stat_, temporary_stats_, values,
          game::combat::ReplayVariantKind::kStepBack, 0);
  step_back.check_on_match = true;
  std::ignore = game::combat::AddReplayVariant(input, step_back);
}

std::optional<game::field::ObjectId> User::FindCloneSummoned(
    const uint32_t by_summoned_id) const {
  if (by_summoned_id == 0) {
    return game::field::ObjectId{0};
  }
  const auto skill_id = static_cast<int32_t>(by_summoned_id);
  if (field_ == nullptr ||
      !game::summoned::IsUserCloneSummonedSkill(skill_id)) {
    return std::nullopt;
  }
  for (const game::summoned::Summoned& listed :
       field_->summoned_pool().summoned()) {
    if (listed.owner_id() == character_id_ && listed.skill_id() == skill_id) {
      return listed.id();
    }
  }
  return std::nullopt;
}

void User::ApplyCalcDamageValuesOutcome(
    const game::combat::AttackReplayInput& input,
    const game::combat::AttackResult& result) {
  if (!result.replay_matched) {
    return;
  }
  using game::combat::ReplayVariantKind;
  if (result.variant_kind == ReplayVariantKind::kTemporaryAcknowledged ||
      result.variant_kind == ReplayVariantKind::kGuidedBulletBefore) {
    util::LogDebug("[Damage] {} skill {} matched as {} {}", character_id_,
                   input.request->skill_id,
                   game::combat::ReplayVariantKindName(result.variant_kind),
                   result.variant_tag);
  }
  if (result.variant_kind == game::combat::ReplayVariantKind::kAppliedValues) {
    client_calc_damage_values_.Prove(static_cast<size_t>(result.variant_tag));
    return;
  }
  if (result.variant_kind == game::combat::ReplayVariantKind::kStepBack) {
    client_calc_damage_values_.StepBack();
    return;
  }
  if (result.variant != 0) {
    return;
  }
  const std::span<const game::combat::ReplayVariant> variants =
      input.variant_list();
  for (size_t index = 0; index < variants.size(); ++index) {
    if (variants[index].proven_skill_id != 0 &&
        (result.variant_ruled_out >> index & 1U) != 0) {
      ClearSkillValues(variants[index].proven_skill_id);
    }
    if (variants[index].kind == game::combat::ReplayVariantKind::kStepBack &&
        (result.variant_ruled_out >> index & 1U) != 0) {
      client_calc_damage_values_.ProveSteps();
    }
  }
}

void User::FinishCloneAttack(const game::combat::AttackRequest& request,
                             const game::field::ObjectId clone_id) {
  if (field_ == nullptr) {
    return;
  }
  const bool record =
      clone_id == 0 && game::combat::IsUserCloneSkill(request.skill_id);
  const game::summoned::CloneSkillRecord recorded{
      .skill_id = request.skill_id,
      .update_time = request.update_time,
      .x = request.has_user_position ? request.user_x : position_.x,
      .y = request.has_user_position ? request.user_y : position_.y};
  for (const game::summoned::Summoned& listed :
       field_->summoned_pool().summoned()) {
    if (listed.owner_id() != character_id_ ||
        !game::summoned::IsUserCloneSummonedSkill(listed.skill_id())) {
      continue;
    }
    game::summoned::Summoned* clone = field_->summoned_pool().Find(listed.id());
    if (clone == nullptr) {
      continue;
    }
    clone->PopCloneSkills(request.update_time, clone->id() == clone_id);
    if (record) {
      clone->RecordCloneSkill(recorded);
    }
  }
}

game::combat::SummonedReplayInput User::MakeSummonedReplayInput(
    const game::summoned::Summoned& summoned,
    const game::summoned::SummonedAttackRequest& request,
    const game::combat::CalcDamageSkillSource& skills) const {
  const game::combat::ReplaySession session{
      .character_id = character_id_,
      .party_id = static_cast<int32_t>(party_members_.party_id),
      .skill_values = &client_calc_damage_values_.applied(),
      .field_type =
          field_ == nullptr ? 0 : field_->field_template().field_type(),
      .star_force_class = GetStarForceClass(),
      .additional = &additional_item_effect_};
  game::combat::SummonedReplayInput input =
      game::combat::MakeSummonedReplayInput(
          session, *character_data_, basic_stat_, secondary_stat_,
          passive_skill_data_, temporary_stats_, skills, summoned, request);
  input.guided_bullet_before = GetGuidedBulletBefore();
  return input;
}

game::combat::MobHitInput User::MakeMobHitInput(
    const game::combat::HitRequest& hit,
    const game::combat::CalcDamageSkillSource& skills) const {
  return game::combat::MakeMobHitInput(
      character_id_, *character_data_, basic_stat_, secondary_stat_,
      passive_skill_data_, temporary_stats_, skills,
      &client_calc_damage_values_.applied(), GetStarForceClass(), hit);
}

int32_t User::GetTotalChuc() const {
  return game::stat::GetTotalChuc(*character_data_,
                                  game::stat::kUserLocalLastChucPosition);
}

int32_t User::GetStarForceClass() const {
  if (field_ == nullptr) {
    return game::combat::CalcDamageAttack::kMaxStarForceClass;
  }
  return game::combat::GetStarForceClassByParam(
      GetTotalChuc(), field_->field_template().barrier());
}

game::combat::HitReplay User::ReplayMobHit(
    const game::combat::HitRequest& hit,
    const std::chrono::steady_clock::time_point now) {
  const game::combat::CharacterDataSkillSource skills(*character_data_);
  game::combat::MobHitInput input = MakeMobHitInput(hit, skills);
  if (field_ != nullptr && input.mob_template != nullptr) {
    const game::mob::MobSpawnStats stats = game::mob::GetMobSpawnStats(
        field_->field_id(), hit.template_id,
        server::GetServerSettings().IsBuffedChannel(field_->channel_id()));
    if (stats.forced_stat != nullptr) {
      input.mob_template = stats.forced_stat;
      input.mob = game::combat::MakeMobHitMob(*input.mob_template);
    }
  }
  using game::stat::CharacterTemporaryStat;
  const CharacterStat& stat = character_data_->character_stat();
  input.set_damaged = game::combat::SetDamagedUser{
      .job = stat.job,
      .hp = stat.hp,
      .max_hp = stat.max_hp,
      .mp = stat.mp,
      .money = stat.money,
      .psd_dam_absorb_shield_r = passive_skill_data_.dam_absorb_shield_r,
      .x = position_.x,
      .y = position_.y,
      .field_limit =
          field_ == nullptr
              ? 0
              : static_cast<uint32_t>(field_->field_template().field_limit()),
      .field_type =
          field_ == nullptr ? 0 : field_->field_template().field_type(),
      .psd_ter_r = passive_skill_data_.ter_r,
      .psd_imd_r = passive_skill_data_.imd_r,
      .multilateral_resistance = game::stat::GetMultilateralBuff(
          *character_data_, game::stat::MultilateralBuff::kResistance),
      .inc_ter_r = secondary_stat_.inc_ter_r(),
      .defense_att = temporary_stats_.defense_att(),
      .shield_slot_item =
          character_data_->inventory(game::inventory::InventoryType::kEquip)
              .Find(static_cast<int16_t>(-static_cast<int16_t>(
                  std::to_underlying(game::item::BodyPart::kShield)))) !=
          nullptr,
      .riding_vehicle = game::stat::IsVehicle(
          temporary_stats_.GetValue(CharacterTemporaryStat::kRideVehicle)),
      .weapon_type = static_cast<int32_t>(
          std::to_underlying(game::skill::GetWornWeaponType(
              *character_data_, game::item::BodyPart::kWeapon))),
      .sub_weapon_type = static_cast<int32_t>(
          std::to_underlying(game::skill::GetWornWeaponType(
              *character_data_, game::item::BodyPart::kShield))),
      .temporary = &temporary_stats_,
      .skills = &skills,
      .defense = &defense_options_,
      .equip_upgrade = &additional_item_effect_.equip_upgrade,
      .skill_values = &skill_values_,
      .steady_ms = util::NowSteadyMillis(),
      .blossom_barrier_x =
          field_ == nullptr ? 0 : field_->GetDamageReduceAreaX(*this)};
  input.set_damaged_mob = game::combat::SetDamagedMob{
      .mob_template = input.mob_template,
      .template_id = hit.template_id,
      .blind = 0,
      .boss = input.mob_template != nullptr &&
              game::mob::IsBossTemplate(*input.mob_template)};
  game::mob::DamageShareCounts share;
  if (const game::mob::Mob* mob =
          field_ == nullptr ? nullptr : field_->mob_pool().Find(hit.mob_id);
      input.mob_template != nullptr && mob != nullptr && !mob->dead() &&
      mob->template_id() == hit.template_id) {
    input.mob_template = &mob->mob_template();
    input.set_damaged_mob.mob_template = input.mob_template;
    input.mob = game::combat::MakeMobHitMob(*mob);
    input.set_damaged_mob.boss = mob->IsBossMob();
    input.set_damaged_mob.has_position = true;
    input.set_damaged_mob.x = mob->x();
    input.set_damaged_mob.y = mob->y();
    if (const game::mob::MobTemporaryStatEntry* blind =
            mob->GetTemporaryStat(game::mob::MobStatFlag::kBlind)) {
      input.set_damaged_mob.blind = blind->value;
    }
    share =
        game::mob::GetDamageShareCounts(*mob, character_id_, hit.attack_index);
    input.set_damaged_mob.damage_share_count = share.count;
  }
  input.fix_dam_r = game::combat::FixDamRHit{
      .field_type = input.set_damaged.field_type,
      .template_id = hit.template_id,
      .smokescreen_y = field_ == nullptr ? 0 : field_->GetSmokescreenY(*this),
      .zero_double = input.set_damaged.field_type ==
                         game::constants::kZeroFixDamRFieldType &&
                     input.mob_template != nullptr &&
                     input.mob_template->user_controll() != 0 &&
                     game::job::IsZeroJob(stat.job),
      .damage_share_count = share.count};
  input.fix_dam_r_previous_share_count = share.previous_count;
  game::combat::HitReplay replay = mob_hit_replay_.Resolve(input, now);
  if (replay.verdict == game::combat::HitReplayVerdict::kMismatched) {
    NotifyDamageMismatch(std::format("hit by mob {}", hit.template_id),
                         hit.damage, replay.missed ? 0 : replay.expected, 0,
                         now);
  }
  if (!replay.loss) {
    const game::combat::MobHitAttack attack =
        input.mob_template == nullptr
            ? game::combat::MobHitAttack{}
            : game::combat::MakeMobHitAttack(*input.mob_template,
                                             hit.attack_index);
    if (game::combat::IsFixDamRAttack(attack)) {
      game::combat::MobHitLoss& loss = replay.loss.emplace();
      loss.hp = std::max(hit.damage, 0);
    } else {
      replay.loss = game::combat::GetUnreplayedMobHitLoss(
          input.set_damaged, input.set_damaged_mob, hit.damage, attack.mp_burn);
    }
  }
  if (replay.loss->support != game::combat::MobHitLossSupport::kExact) {
    util::LogDebug(
        "[Damage] {} ({}) hit by mob {}: guard share not computed "
        "({}), HP may drop more than the client counts",
        input.character_name, character_id_, hit.template_id,
        game::combat::MobHitLossSupportName(replay.loss->support));
  }
  return replay;
}

game::combat::HitReplay User::ReplaySummonedHit(
    const game::combat::HitRequest& hit,
    const std::chrono::steady_clock::time_point now) {
  const game::combat::CharacterDataSkillSource skills(*character_data_);
  game::combat::MobHitInput input = MakeMobHitInput(hit, skills);
  if (field_ != nullptr && input.mob_template != nullptr) {
    const game::mob::MobSpawnStats stats = game::mob::GetMobSpawnStats(
        field_->field_id(), hit.template_id,
        server::GetServerSettings().IsBuffedChannel(field_->channel_id()));
    if (stats.forced_stat != nullptr) {
      input.mob_template = stats.forced_stat;
      input.mob = game::combat::MakeMobHitMob(*input.mob_template);
    }
    if (const game::mob::Mob* mob =
            hit.mob_id == 0 ? nullptr : field_->mob_pool().Find(hit.mob_id);
        mob != nullptr && !mob->dead() &&
        mob->template_id() == hit.template_id) {
      input.mob_template = &mob->mob_template();
      input.mob = game::combat::MakeMobHitMob(*mob);
    }
  }
  game::combat::HitReplay replay = mob_hit_replay_.ReplaySummonedHit(input);
  if (replay.verdict == game::combat::HitReplayVerdict::kMismatched) {
    NotifyDamageMismatch(std::format("summon hit by mob {}", hit.template_id),
                         hit.damage, replay.expected, 0, now);
  }
  return replay;
}

void User::OnMobHit(const game::combat::MobHitLoss& loss,
                    const uint32_t mob_id) {
  if (dead()) {
    return;
  }
  const int32_t mp = loss.mp + loss.mp_burned;
  if (mp > 0) {
    IncMp(-mp);
  }
  if (loss.meso_cost > 0) {
    std::ignore = IncMoney(
        -std::min(loss.meso_cost, character_data_->character_stat().money),
        false);
  }
  const int32_t damage_before_guard = static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{loss.hp} + loss.mp + loss.reduced, 0,
                          std::numeric_limits<int32_t>::max()));
  OnHit(loss.hp, loss.power_transfer, loss.viper_revenge, damage_before_guard,
        mob_id);
}

void User::NotifyDamageMismatch(
    const std::string_view what, const int32_t client, const int32_t server,
    const uint32_t more, const std::chrono::steady_clock::time_point now) {
  if (!server::kNotifyDamageMismatch) {
    return;
  }
  if (damage_notice_.last.time_since_epoch().count() != 0 &&
      now - damage_notice_.last <
          game::constants::kDamageMismatchNoticeInterval) {
    damage_notice_.suppressed += 1 + more;
    return;
  }
  std::string text =
      std::format("[Damage] {}: client {}, server {}", what, client, server);
  if (damage_notice_.suppressed > 0) {
    text += std::format(" (+{} more)", damage_notice_.suppressed);
  }
  damage_notice_.last = now;
  damage_notice_.suppressed = more;
  socket_->SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, text));
}

void User::NotifyCombatNotice(const game::combat::CombatNotice kind,
                              const std::string_view what,
                              const std::chrono::steady_clock::time_point now) {
  if (!server::kNotifyCombatNotices) {
    return;
  }
  game::combat::ReplayLogLimit& limit =
      combat_notices_[static_cast<size_t>(std::to_underlying(kind))];
  if (limit.last.time_since_epoch().count() != 0 &&
      now - limit.last < game::constants::kCombatNoticeInterval) {
    ++limit.suppressed;
    return;
  }
  std::string text = std::format("[Combat] {}", what);
  if (limit.suppressed > 0) {
    text += std::format(" (+{} more)", limit.suppressed);
  }
  limit.last = now;
  limit.suppressed = 0;
  socket_->SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, text));
}

namespace {

net::opcode::Client AttackRequestOpcode(
    const game::combat::AttackRequest& request) {
  if (request.area_dot) {
    return net::opcode::Client::kUserAreaDotAttack;
  }
  switch (request.type) {
    case game::combat::AttackType::kShoot:
      return net::opcode::Client::kUserShootAttack;
    case game::combat::AttackType::kMagic:
      return net::opcode::Client::kUserMagicAttack;
    case game::combat::AttackType::kBody:
      return net::opcode::Client::kUserBodyAttack;
    case game::combat::AttackType::kMelee:
      break;
  }
  return net::opcode::Client::kUserMeleeAttack;
}

}  // namespace

// A teleport or rush attack sends where it ends before the move packet does
void User::TakeAttackPosition(const int16_t x, const int16_t y) {
  if (field_ == nullptr || (x == position_.x && y == position_.y)) {
    return;
  }
  // A point read off a sloped foothold can sit 1 off its integer line
  constexpr int32_t kOnFootholdSlack = 1;
  const wz::StaticFoothold* standing =
      field_->field_template().GetFoothold(position_.foothold);
  bool on_standing = standing != nullptr && standing->x1 != standing->x2 &&
                     x >= std::min(standing->x1, standing->x2) &&
                     x <= std::max(standing->x1, standing->x2);
  if (on_standing) {
    const int64_t ground =
        standing->y1 + ((int64_t{standing->y2} - standing->y1) *
                        (x - standing->x1) / (standing->x2 - standing->x1));
    on_standing = std::abs(ground - y) <= kOnFootholdSlack;
  }
  if (!on_standing) {
    position_.foothold = 0;
  }
  position_.x = x;
  position_.y = y;
}

void User::OnAttack(const game::combat::AttackRequest& request,
                    const game::combat::AttackDraws& draws,
                    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || request.field_key != field_key_) {
    return;
  }
  bool field_took = false;
  const auto mob_status_capture = field_->CaptureMobStatuses(*this);
  const util::ScopeExit notice_refusal([this, &request, &field_took, now] {
    if (!field_took) {
      NotifyCombatNotice(
          game::combat::CombatNotice::kRefused,
          std::format("skill {} refused ({} targets x {} lines), see the log",
                      request.skill_id, request.target_count,
                      request.hit_count),
          now);
    }
  });
  last_skill_attack_.reset();
  attack_origin_.reset();
  if (moving_shoot_prepare_skill_) {
    util::LogDebug(
        "[User] {} first attack after CP 110 skill {}: CP {} skill {} option "
        "{:#x} option2 {:#x}",
        character_id_, *moving_shoot_prepare_skill_,
        std::to_underlying(AttackRequestOpcode(request)), request.skill_id,
        request.option, request.option2);
    moving_shoot_prepare_skill_.reset();
  }
  // TryDoingShootAttack 0x14FAB6E clears +0xD40C after any jablin shot
  bool ex_jablin = false;
  if (request.jablin != 0) {
    ex_jablin = ex_jablin_granted_ && game::combat::CheckApplyExJablin(
                                          *character_data_, request.skill_id);
    ex_jablin_granted_ = false;
    if (!ex_jablin) {
      util::LogWarn(
          "[User] {} shoot with skill {} sent jablin without a grant, taken "
          "as 0",
          character_id_, request.skill_id);
    }
  }
  // 0x14FAAF6 arms the next critical even when the server refuses the shot
  const util::ScopeExit arm_next_critical([this, ex_jablin] {
    if (ex_jablin) {
      damage_replay_.set_next_attack_critical(true);
    }
  });
  if (dead()) {
    util::LogWarn("[User] {} attack refused: the character is dead",
                  character_id_);
    return;
  }
  if (game::mob::IsMobDiseaseActive(
          temporary_stats_, game::stat::CharacterTemporaryStat::kFrozen, now)) {
    util::LogDebug("[User] {} attack refused: frozen by a mob skill",
                   character_id_);
    return;
  }
  if (IsVampDeath(now)) {
    util::LogDebug("[User] {} attack refused: trapped by VampDeath",
                   character_id_);
    return;
  }
  if (IsMobSkillMorphed(temporary_stats_, now)) {
    util::LogDebug("[User] {} attack refused: morphed by a mob skill",
                   character_id_);
    return;
  }
  const std::optional<game::field::ObjectId> clone =
      FindCloneSummoned(request.by_summoned_id);
  if (!clone) {
    util::LogWarn(
        "[User] {} attack with skill {} refused: no clone summon of skill {}",
        character_id_, request.skill_id, request.by_summoned_id);
    return;
  }
  const game::field::ObjectId clone_id = *clone;
  // A clone repeat's trailing x / y is the clone's spot, not the user's
  if (request.has_user_position && !request.area_dot && clone_id == 0 &&
      !game::combat::IsRemoteAttackPointSkill(request.skill_id)) {
    TakeAttackPosition(request.user_x, request.user_y);
  }
  std::optional<game::combat::BonusAttackTicket> bonus;
  if (game::combat::IsBonusAttackSkill(request.skill_id)) {
    const std::expected<game::combat::BonusAttackTicket, std::string_view>
        taken = TakeBonusAttack(request, now);
    if (!taken) {
      util::LogWarn("[User] {} bonus attack {} refused: {}", character_id_,
                    request.skill_id, taken.error());
      return;
    }
    bonus = *taken;
  }
  wz::SkillLevelData skill;
  const wz::SkillEntry* entry = nullptr;
  int32_t skill_level = 0;
  // A final attack or a server force atom follows a cast that paid already
  bool triggered = false;
  bool final_attack = false;
  const game::combat::CharacterDataSkillSource skills(*character_data_);
  if (request.skill_id != 0) {
    game::skill::RequestSkillLevel resolved =
        ResolveRequestSkillLevel(request.skill_id, request.skill_level, now);
    if (bonus) {
      resolved.level = game::combat::GetBonusAttackSkillLevel(*character_data_,
                                                              request.skill_id);
    }
    entry = wz::SkillInfo::Get().GetSkill(request.skill_id);
    if (resolved.refused() || entry == nullptr) {
      util::LogWarn(
          "[User] {} attack with skill {} level {} refused: not "
          "learned (level {}, {})",
          character_id_, request.skill_id, request.skill_level,
          resolved.server.level,
          game::skill::SkillLevelSourceName(resolved.server.source));
      return;
    }
    skill_level = resolved.level;
    final_attack =
        wz::SkillInfo::Get().IsFinalAttackSkill(request.skill_id) ||
        game::skill::IsFinalAttackUpgrade(request.skill_id) ||
        game::skill::IsFinalAttackDuringCooltimeSkill(request.skill_id);
    if (final_attack) {
      const bool permitted =
          final_attack_permit_ &&
          final_attack_permit_->skill_id == request.skill_id &&
          now <= final_attack_permit_->expire;
      final_attack_permit_.reset();
      if (!permitted) {
        util::LogWarn("[User] {} final attack {} refused: no LP 672 granted it",
                      character_id_, request.skill_id);
        return;
      }
    }
    if (game::combat::IsServerForceAtomSkill(request.skill_id)) {
      const int32_t atoms = game::combat::GetForceAtomBatchAtoms(
          GetAttackCount(request, entry, skill_level, skills),
          request.hit_count);
      bool taken = atoms > 0;
      for (int32_t atom = 0; taken && atom < atoms; ++atom) {
        taken = force_atom_permits_.Take(request.skill_id,
                                         request.target_list(), now);
      }
      if (!taken) {
        util::LogWarn(
            "[User] {} force atom attack {} refused: {} lines, no LP 411 "
            "issued that many atoms",
            character_id_, request.skill_id, request.hit_count);
        return;
      }
    }
    if (request.non_target_force_atom &&
        !TakeNonTargetForceAtomHit(request, now)) {
      return;
    }
    // A final attack has its own weapon list, a force atom fires on its own
    if (!final_attack && request.type != game::combat::AttackType::kBody &&
        !game::combat::IsForceAtomAttackSkill(request.skill_id) &&
        !game::skill::IsEquippedCorrectWeaponForSkill(*character_data_,
                                                      *entry)) {
      util::LogWarn(
          "[User] {} attack with skill {} refused: the worn weapon does not "
          "fit the skill",
          character_id_, request.skill_id);
      return;
    }
    skill = entry->GetLevelData(skill_level);
    triggered = final_attack || bonus || request.non_target_force_atom ||
                game::combat::IsServerForceAtomSkill(request.skill_id);
  }
  // TryDoingMeleeAttack 0x14DED69 and TryDoingShootAttack 0x14F1F70 refuse
  if ((request.type == game::combat::AttackType::kMelee ||
       request.type == game::combat::AttackType::kShoot) &&
      !request.box_attack && !triggered &&
      !game::combat::IsForceAtomAttackSkill(request.skill_id) &&
      temporary_stats_.GetValue(
          game::stat::CharacterTemporaryStat::kNewFlying) != 0 &&
      !game::combat::IsNewFlyingAttackSkill(request.skill_id, request.type)) {
    util::LogWarn("[User] {} attack with skill {} refused: flying (NewFlying)",
                  character_id_, request.skill_id);
    return;
  }
  const bool field_attack_obj =
      game::field::IsPlacedFieldAttackObjSkill(request.skill_id);
  if (field_attack_obj && field_->field_attack_obj_pool().FindOwned(
                              character_id_, request.skill_id) == nullptr) {
    util::LogWarn(
        "[User] {} attack with skill {} refused: no field attack object of "
        "its own casts it",
        character_id_, request.skill_id);
    return;
  }
  // A body's attack is checked against the body, not the keydown that fired it
  const bool box = request.box_attack;
  if (!box && game::field::IsShotBodyEndSkill(request.skill_id)) {
    util::LogWarn("[User] {} attack {} refused: not a body's box attack",
                  character_id_, request.skill_id);
    return;
  }
  if (box && game::field::IsTrackedB2BodySkill(request.skill_id) &&
      !field_->field_attack_obj_pool().TakeB2BodyAttack(
          character_id_, request.box_body_id, request.skill_id, request.box_x,
          request.box_y, now)) {
    util::LogWarn(
        "[User] {} box attack {} refused: body {} at ({}, {}) is not a live "
        "body of its own in reach",
        character_id_, request.skill_id, request.box_body_id, request.box_x,
        request.box_y);
    return;
  }
  game::combat::AttackCount count =
      GetAttackCount(request, entry, skill_level, skills);
  // TryDoingBonusAttack 0x1513D20 takes LP 723's count, min 15, and its mobs
  if (bonus) {
    count = game::combat::AttackCount{
        .attack_count = bonus->attack_count,
        .copies = 1,
        .inc_attack_count = 0,
        .shadow_partner = false,
        .lines = std::clamp(bonus->attack_count, 1,
                            static_cast<int32_t>(game::combat::kMaxAttackHits)),
        .max_targets = static_cast<int32_t>(bonus->mob_count)};
  }
  const int32_t job = character_data_->character_stat().job;
  // A server force atom's batch lines were paid for with one permit per atom
  const bool atom_batch =
      game::combat::IsServerForceAtomSkill(request.skill_id);
  const auto fits = [&](const game::combat::AttackCount& allowed) {
    return std::cmp_less_equal(request.target_count,
                               std::max(allowed.max_targets, 1)) &&
           (atom_batch ||
            std::cmp_less_equal(
                request.hit_count,
                game::combat::GetMaxSentAttackHits(
                    allowed, skills, request.type, request.skill_id, job)));
  };
  if (!fits(count)) {
    // The client sent it before the LP 46 that ended a line raising stat
    const auto since = now - game::constants::kAttackCountGrace;
    std::optional<game::combat::AttackCount> grace;
    if (temporary_stats_.HasEndedSince(since)) {
      grace = GetAttackCount(request, entry, skill_level, skills,
                             temporary_stats_.WithEndedSince(since));
    }
    if ((!grace || !fits(*grace)) &&
        !FitsPendingAttackCount(request, entry, skill_level, skills, now)) {
      util::LogWarn(
          "[User] {} attack with skill {} refused: {} targets x {} "
          "lines, at most {} x {}",
          character_id_, request.skill_id, request.target_count,
          request.hit_count, std::max(count.max_targets, 1),
          game::combat::GetMaxSentAttackHits(count, skills, request.type,
                                             request.skill_id, job));
      return;
    }
    if (grace && fits(*grace)) {
      util::LogDebug(
          "[User] {} attack with skill {} counted with a stat that just ended: "
          "{} targets x {} lines",
          character_id_, request.skill_id, request.target_count,
          request.hit_count);
      count = *grace;
    }
  }
  // KMST TryDoingBodyAttack 0x19371D0 takes no MP and starts no cooltime
  const bool body = request.type == game::combat::AttackType::kBody;
  // TryDoingRepeatSkill 0x15565A0 repeats a skill its cast already paid
  std::optional<game::combat::RepeatSkill> repeat =
      request.skill_id == 0 ? std::nullopt
                            : FindRepeatAttack(request.skill_id, skill, now);
  if (repeat &&
      repeat->attacks >= game::combat::MaxRepeatAttacks(*repeat, now)) {
    util::LogWarn(
        "[User] {} repeat attack {} refused: {} attacks in a repeat that "
        "allows {}",
        character_id_, request.skill_id, repeat->attacks,
        game::combat::MaxRepeatAttacks(*repeat, now));
    return;
  }
  if (entry != nullptr && !triggered && !request.area_dot) {
    if (const std::optional<std::string_view> refused =
            game::job::CheckJobSkillGates(*this, request.skill_id)) {
      util::LogWarn("[User] {} attack with skill {} refused: {}", character_id_,
                    request.skill_id, *refused);
      return;
    }
    if (const std::optional<std::string_view> refused = CheckHeldSkillUseGates(
            *entry, skill_level,
            game::skill::SkillUseRequest{.skill_id = request.skill_id,
                                         .level = skill_level,
                                         .update_time = 0,
                                         .affected_member_bits = std::nullopt,
                                         .summon = std::nullopt,
                                         .target_mobs = {},
                                         .point = std::nullopt,
                                         .bullet_item_id = 0,
                                         .target_pulled = false,
                                         .facing_left = false,
                                         .called_mob = std::nullopt,
                                         .pose_auto_cast = false,
                                         .reserve_teleport = std::nullopt})) {
      util::LogWarn("[User] {} attack with skill {} refused: {}", character_id_,
                    request.skill_id, *refused);
      return;
    }
  }
  bool gated_free = false;
  if (const game::combat::AttackGateFunction gate =
          game::combat::FindAttackGate(request.skill_id)) {
    const game::combat::AttackGate verdict = gate(*this, request, skill, now);
    if (verdict.result == game::combat::AttackGateResult::kRefuse) {
      util::LogWarn("[User] {} attack with skill {} refused: {}", character_id_,
                    request.skill_id, verdict.reason);
      return;
    }
    gated_free = verdict.result == game::combat::AttackGateResult::kAllowFree;
  }
  if (request.area_dot) {
    if (const std::optional<std::string_view> refused =
            CheckAreaDotAttack(request, skill, now)) {
      util::LogWarn("[User] {} area attack with skill {} refused: {}",
                    character_id_, request.skill_id, *refused);
      return;
    }
  }
  // A grenade's Bomb attack comes once per grenade, the throw paid already
  const bool explosion =
      game::combat::IsGrenadeExplosionSkill(request.skill_id);
  if (explosion) {
    const std::optional<game::combat::Grenade> exploded =
        grenades_.TakeExplosion(request.skill_id, request.grenade, now);
    if (!exploded) {
      util::LogWarn(
          "[User] {} grenade explosion {} refused: no live grenade at its time",
          character_id_, request.skill_id);
      return;
    }
    // CGrenade::Bomb hits around the grenade, the way its passes do
    SetAttackOrigin(request.skill_id,
                    {.x = static_cast<int16_t>(exploded->x),
                     .y = static_cast<int16_t>(exploded->y)},
                    game::combat::GetGrenadeReachX(*exploded, now));
    field_->user_pool().Broadcast(net::packets::user_remote::UserDestroyGrenade(
                                      character_id_, exploded->key),
                                  this);
  }
  if (!request.area_dot && game::combat::IsRushBombSkill(request.skill_id) &&
      grenades_.IsSpent(request.grenade)) {
    util::LogWarn("[User] {} grenade pass {} refused: its mob hits are spent",
                  character_id_, request.skill_id);
    return;
  }
  // Every hit of a thrown grenade carries its key, the throw paid already
  const bool grenade_pass =
      explosion || (!request.area_dot && TakeGrenadePass(request, skill, now));
  if (!request.area_dot && game::combat::IsRushBombSkill(request.skill_id) &&
      !grenade_pass) {
    util::LogWarn(
        "[User] {} grenade pass {} refused: no live key at its pass interval",
        character_id_, request.skill_id);
    return;
  }
  const bool free_pass = gated_free || request.area_dot || grenade_pass;
  // DoActiveSkill 0x1554040 gives back an exceed skill's cost when it hit none
  const bool exceed_miss = request.target_count == 0 &&
                           wz::SkillInfo::Get().IsExceedSkill(request.skill_id);
  // TryDoingBox2DAttack 0x1549670 sends a body's attack with no MP check
  const bool costless = request.skill_id == 0 || triggered || body || repeat ||
                        field_attack_obj || box || free_pass || ex_jablin ||
                        exceed_miss;
  const bool keydown = game::skill::IsKeydownSkill(request.skill_id) && !box;
  if (keydown) {
    const bool expired =
        keydown_hold_ &&
        (keydown_hold_->released ? now - *keydown_hold_->released >
                                       game::constants::kKeydownEndAttackWindow
                                 : now - keydown_hold_->last_request >
                                       game::constants::kKeydownHoldTimeout);
    if (!keydown_hold_ ||
        (keydown_hold_->skill_id != request.skill_id &&
         !game::combat::IsFullGaugeRelease(*keydown_hold_, request, now)) ||
        expired) {
      util::LogWarn("[User] {} keydown attack {} refused: no active hold",
                    character_id_, request.skill_id);
      return;
    }
    if (!keydown_hold_->released &&
        keydown_hold_->attacks >=
            game::combat::MaxKeydownAttacks(*keydown_hold_, now)) {
      util::LogWarn(
          "[User] {} keydown attack {} refused: {} attacks in a "
          "hold that allows {}",
          character_id_, request.skill_id, keydown_hold_->attacks,
          game::combat::MaxKeydownAttacks(*keydown_hold_, now));
      return;
    }
  }
  // The client computed its lines before the attack's MP was taken
  const game::combat::AttackReplayInput input =
      MakeAttackReplayInput(request, entry, skills, count);
  // CheckConsumeForActiveSkill 0x14C1210 costs a clone's repeat no MP
  const bool clone_repeat = clone_id != 0;
  int32_t mp_cost = 0;
  int32_t hp_cost = 0;
  int32_t force_cost = 0;
  int32_t combo_cost = 0;
  int32_t soul_cost = 0;
  int32_t power_cost = 0;
  if (!costless) {
    // A keydown attack pays its MP on every packet, its powerCon at CP 231
    const game::combat::ActiveSkillConsume consume = CheckActiveSkillConsume(
        *this, request.skill_id, skill_level, now, false, keydown);
    if (!consume.ok() && !clone_repeat) {
      util::LogWarn(
          "[User] {} attack with skill {} refused: cost check code {}: {} "
          "({} HP, {} MP)",
          character_id_, request.skill_id,
          static_cast<int32_t>(std::to_underlying(consume.result)),
          game::combat::ConsumeResultName(consume.result),
          character_data_->character_stat().hp,
          character_data_->character_stat().mp);
      return;
    }
    mp_cost = consume.mp;
    hp_cost = consume.hp;
    force_cost = consume.force;
    combo_cost = consume.combo;
    soul_cost = consume.soul_mp;
    power_cost = consume.power;
  }
  // The client never lowers its bullet stack, the server spends it (LP 42)
  std::optional<game::inventory::InventoryChange> bullet_change;
  const std::expected<std::optional<game::combat::BulletConsume>,
                      game::combat::BulletError>
      bullets =
          ex_jablin ? std::nullopt
                    : game::combat::PlanBulletConsume(
                          *character_data_, temporary_stats_, request, skill);
  if (!bullets) {
    util::LogWarn("[User] {} bullet attack with skill {} refused: {} (slot {})",
                  character_id_, request.skill_id,
                  game::combat::BulletErrorName(bullets.error()),
                  request.bullet_position);
    return;
  }
  if (bullets->has_value()) {
    const game::combat::BulletConsume& consume = bullets->value();
    const std::expected<game::inventory::InventoryChange,
                        game::inventory::InventoryError>
        change = game::inventory::PlanUse(
            *character_data_, game::inventory::InventoryType::kConsume,
            consume.position, consume.item_id, consume.count,
            util::NowUnixMillis());
    if (!change) {
      util::LogWarn(
          "[User] {} bullet attack with skill {} refused: {} bullets in "
          "slot {} cannot be used",
          character_id_, request.skill_id, consume.count,
          request.bullet_position);
      return;
    }
    bullet_change = *change;
  }
  // TryDoingForceAtomAttack 0x1516350 never reads the atom skill's cooltime
  if (entry != nullptr && !keydown && !body && !repeat && !box && !free_pass &&
      !final_attack &&
      !game::combat::IsForceAtomAttackSkill(request.skill_id) &&
      !TakeSkillCooltime(*entry, skill_level, now)) {
    util::LogWarn("[User] {} attack with skill {} refused: cooltime",
                  character_id_, request.skill_id);
    return;
  }
  if (keydown && keydown_hold_->released) {
    keydown_hold_.reset();
  } else if (keydown) {
    ++keydown_hold_->attacks;
    keydown_hold_->last_request = now;
  }
  if (repeat) {
    ++repeat->attacks;
    repeat_skill_ = repeat;
  } else if (game::combat::IsSuperNovaSkill(request.skill_id)) {
    repeat_skill_ =
        game::combat::MakeRepeatSkill(request.skill_id, skill, now, false);
  }
  // TryDoingRepeatSkill hits around a point fixed at the cast (+48172)
  if (repeat_skill_ && repeat_skill_->skill_id == request.skill_id &&
      game::combat::IsSuperNovaSkill(request.skill_id) &&
      !repeat_skill_->has_point && request.has_attack_point) {
    const game::combat::AttackReach reach = game::combat::GetAttackReach(skill);
    if (std::abs(request.point_x - position_.x) <= reach.x &&
        std::abs(request.point_y - position_.y) <= reach.y) {
      repeat_skill_->has_point = true;
      repeat_skill_->point_x = request.point_x;
      repeat_skill_->point_y = request.point_y;
    }
  }
  if (!clone_repeat && mp_cost > 0) {
    IncMp(-mp_cost);
  }
  if (!clone_repeat && hp_cost > 0) {
    IncHp(-hp_cost);
  }
  if (!clone_repeat) {
    SpendSoulMp(soul_cost);
    PaySurplusSupply(*this, power_cost);
  }
  if (!box && game::field::IsShotBodySkill(request.skill_id)) {
    shot_body_permit_ = ShotBodyPermit{
        .skill_id = request.skill_id,
        .expire = now + game::constants::kShotBodyAfterShotWindow};
  }
  const game::field::Field* const attack_field = field_;
  const std::optional<game::combat::AttackResult> result =
      field_->OnUserAttack(*this, request, skill, draws, input, now);
  if (!result) {
    FinishCloneAttack(request, clone_id);
    return;
  }
  field_took = true;
  if (bullet_change) {
    ApplyInventoryChange(*bullet_change, false);
  }
  ApplyCalcDamageValuesOutcome(input, *result);
  FinishCloneAttack(request, clone_id);
  // The replay ran on the gauge the client attacked with, so it drains after
  RunSkillCostPaid(request.skill_id, force_cost, combo_cost, true);
  const auto moved = [&] {
    if (field_ == attack_field) {
      return false;
    }
    util::LogDebug(
        "[User] {} attack with skill {} moved the user, its hooks skipped",
        character_id_, request.skill_id);
    return true;
  };
  if (moved()) {
    return;
  }
  game::skill::SkillEventData resolved;
  resolved.attack_resolved = {.result = &*result,
                              .skill_id = request.skill_id,
                              .request = &request,
                              .ex_jablin = ex_jablin};
  game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kAttackResolved,
                              resolved);
  if (moved()) {
    return;
  }
  game::skill::OnAffectedAreaAttack(*field_, *this, result->target_list(), now);
  if (moved()) {
    return;
  }
  if (request.skill_id == 0) {
    return;
  }
  last_skill_attack_ = AcceptedAttack{.skill_id = request.skill_id,
                                      .hit = !result->target_list().empty(),
                                      .at = now};
  if (const game::combat::AttackHandlerFunction handler =
          game::combat::FindAttackHandler(request.skill_id)) {
    handler(*this, request, skill, *result);
  }
}

// CUser::SendFinalAttackRequestPacket 0x141A7F0 sends it right after the attack
void User::OnFinalAttackRequest(
    const game::skill::FinalAttackRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || dead()) {
    return;
  }
  const std::optional<AcceptedAttack> source = last_skill_attack_;
  last_skill_attack_.reset();
  if (!source || source->skill_id != request.skill_id ||
      now - source->at > game::constants::kFinalAttackRequestWindow) {
    util::LogWarn(
        "[User] {} final attack request for skill {} refused: it follows no "
        "accepted attack with that skill",
        character_id_, request.skill_id);
    return;
  }
  util::Rng* rng = field_->rng();
  if (rng == nullptr) {
    return;
  }
  const bool cooltime_form = request.cooltime_skill_id != 0;
  if (cooltime_form && !IsSkillCoolingDown(request.cooltime_skill_id, now)) {
    util::LogWarn(
        "[User] {} final attack request for skill {} refused: {} is not "
        "cooling down",
        character_id_, request.skill_id, request.cooltime_skill_id);
    return;
  }
  const std::expected<game::skill::FinalAttackGrant,
                      game::skill::FinalAttackError>
      grant = cooltime_form ? game::skill::PlanCooltimeFinalAttack(
                                  *character_data_, request, source->hit, *rng)
                            : game::skill::PlanFinalAttack(
                                  *character_data_, temporary_stats_, request,
                                  source->hit, util::NowUnixMillis(), *rng);
  if (!grant) {
    const game::skill::FinalAttackError error = grant.error();
    if (error == game::skill::FinalAttackError::kNoProc ||
        error == game::skill::FinalAttackError::kWrongWeapon ||
        error == game::skill::FinalAttackError::kSourceMissed ||
        error == game::skill::FinalAttackError::kAutoAddAttack) {
      util::LogDebug("[User] {} final attack after skill {}: {}", character_id_,
                     request.skill_id,
                     game::skill::FinalAttackErrorName(error));
    } else {
      util::LogWarn("[User] {} final attack request for skill {} refused: {}",
                    character_id_, request.skill_id,
                    game::skill::FinalAttackErrorName(error));
    }
    return;
  }
  const wz::SkillEntry* final_entry =
      wz::SkillInfo::Get().GetSkill(grant->skill_id);
  if (const int32_t period =
          final_entry != nullptr ? final_entry->periodic_attack_count() : 0;
      period > 0) {
    // The final attack's SkillValues slot counting grants toward its period
    constexpr size_t kPeriodicFinalAttackValue = 0;
    const int64_t counted =
        (skill_values_.Get(grant->skill_id, kPeriodicFinalAttackValue) + 1) %
        period;
    if (SetSkillValue(grant->skill_id, kPeriodicFinalAttackValue, counted) &&
        counted != 0) {
      util::LogDebug("[User] {} final attack {} after skill {}: grant {} of {}",
                     character_id_, grant->skill_id, request.skill_id, counted,
                     period);
      return;
    }
  }
  final_attack_permit_ = FinalAttackPermit{
      .skill_id = grant->skill_id,
      .expire = now + std::chrono::milliseconds(grant->delay) +
                game::constants::kFinalAttackGrantSlack};
  // TryRegisterFinalAttackBySvrRequest 0x1493990 keeps it at +0xBC38
  final_attack_source_skill_ = grant->source_skill_id;
  socket_->SendPacket(net::packets::user::UserFinalAttackRequest(*grant));
}

void User::IssueForceAtom(const int32_t skill_id,
                          const game::combat::ForceAtomType type,
                          const uint32_t target_mob_id,
                          game::combat::ForceAtomInfo atom,
                          const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || dead()) {
    return;
  }
  next_force_atom_key_ = std::max(next_force_atom_key_ + 1, uint32_t{1});
  atom.key = next_force_atom_key_;
  atom.create_time = static_cast<uint32_t>(util::NowSteadyMillis());
  force_atom_permits_.Issue(skill_id, target_mob_id,
                            now + game::constants::kForceAtomPermitTime);
  field_->user_pool().Broadcast(
      net::packets::field::CreateForceAtom(character_id_, type, target_mob_id,
                                           skill_id, atom),
      nullptr);
}

void User::IssueMobForceAtoms(
    const int32_t skill_id, const uint32_t mob_id,
    const std::span<const uint32_t> targets,
    const std::span<game::combat::ForceAtomInfo> atoms,
    const game::combat::ForceAtomRect& rect, const int32_t item_id,
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || dead() || targets.empty() || atoms.empty()) {
    return;
  }
  const auto create_time = static_cast<uint32_t>(util::NowSteadyMillis());
  for (size_t index = 0; index < atoms.size(); ++index) {
    next_force_atom_key_ = std::max(next_force_atom_key_ + 1, uint32_t{1});
    atoms[index].key = next_force_atom_key_;
    atoms[index].create_time = create_time;
    force_atom_permits_.Issue(skill_id, targets[index % targets.size()],
                              now + game::constants::kForceAtomPermitTime);
  }
  field_->user_pool().Broadcast(
      net::packets::field::CreateMobForceAtom(character_id_, mob_id, targets,
                                              skill_id, atoms, rect, item_id),
      nullptr);
}

void User::IssueOwnerForceAtoms(
    const int32_t skill_id, const game::combat::ForceAtomType type,
    const uint32_t mob_id, const std::span<game::combat::ForceAtomInfo> atoms,
    const int32_t value, const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || dead() || atoms.empty()) {
    return;
  }
  const auto create_time = static_cast<uint32_t>(util::NowSteadyMillis());
  for (game::combat::ForceAtomInfo& atom : atoms) {
    next_force_atom_key_ = std::max(next_force_atom_key_ + 1, uint32_t{1});
    atom.key = next_force_atom_key_;
    atom.create_time = create_time;
    force_atom_rewards_.Issue(game::combat::ForceAtomRewards::Reward{
        .key = atom.key,
        .skill_id = skill_id,
        .value = value,
        .expire = now + std::chrono::milliseconds(atom.start_delay) +
                  game::constants::kForceAtomLife});
  }
  socket_->SendPacket(net::packets::field::CreateMobStartLocalForceAtom(
      character_id_, mob_id, type, atoms));
}

void User::IssueUserForceAtoms(
    const int32_t skill_id, const game::combat::ForceAtomType type,
    const std::span<const uint32_t> targets,
    const std::span<game::combat::ForceAtomInfo> atoms,
    const ForceAtomReward& reward,
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || dead() || targets.empty() || atoms.empty()) {
    return;
  }
  for (game::combat::ForceAtomInfo& atom : atoms) {
    KeyRewardedForceAtom(atom, reward, now);
  }
  field_->user_pool().Broadcast(
      net::packets::field::CreateUserForceAtomTargets(character_id_, type,
                                                      targets, skill_id, atoms),
      nullptr);
}

void User::IssueForceAtomAttacks(
    const int32_t skill_id, const game::combat::ForceAtomType type,
    const std::span<const uint32_t> targets,
    const std::span<game::combat::ForceAtomInfo> atoms,
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || dead() || atoms.empty() ||
      targets.size() != atoms.size()) {
    return;
  }
  const auto create_time = static_cast<uint32_t>(util::NowSteadyMillis());
  for (size_t index = 0; index < atoms.size(); ++index) {
    next_force_atom_key_ = std::max(next_force_atom_key_ + 1, uint32_t{1});
    atoms[index].key = next_force_atom_key_;
    atoms[index].create_time = create_time;
    force_atom_permits_.Issue(skill_id, targets[index],
                              now + game::constants::kForceAtomPermitTime);
  }
  field_->user_pool().Broadcast(
      net::packets::field::CreateUserForceAtomTargets(character_id_, type,
                                                      targets, skill_id, atoms),
      nullptr);
}

void User::KeyRewardedForceAtom(
    game::combat::ForceAtomInfo& atom, const ForceAtomReward& reward,
    const std::chrono::steady_clock::time_point now) {
  next_force_atom_key_ = std::max(next_force_atom_key_ + 1, uint32_t{1});
  atom.key = next_force_atom_key_;
  atom.create_time = static_cast<uint32_t>(util::NowSteadyMillis());
  force_atom_rewards_.Issue(game::combat::ForceAtomRewards::Reward{
      .key = atom.key,
      .skill_id = reward.skill_id,
      .value = reward.value,
      .expire = now + std::chrono::milliseconds(atom.start_delay) +
                game::constants::kForceAtomLife});
}

void User::IssueMobForceAtomToMob(
    const int32_t skill_id, const game::combat::ForceAtomType type,
    const uint32_t mob_id, const uint32_t target_mob_id,
    game::combat::ForceAtomInfo atom, const ForceAtomReward& reward,
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || dead()) {
    return;
  }
  KeyRewardedForceAtom(atom, reward, now);
  field_->user_pool().Broadcast(
      net::packets::field::CreateMobForceAtomToMob(
          character_id_, mob_id, type, target_mob_id, skill_id, atom),
      nullptr);
}

void User::IssueRectForceAtom(const int32_t skill_id,
                              const game::combat::ForceAtomType type,
                              const uint32_t target_mob_id,
                              game::combat::ForceAtomInfo atom,
                              const game::combat::ForceAtomRect& rect,
                              const ForceAtomReward& reward,
                              const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || dead()) {
    return;
  }
  KeyRewardedForceAtom(atom, reward, now);
  field_->user_pool().Broadcast(
      net::packets::field::CreateRectForceAtom(
          character_id_, type, target_mob_id, skill_id, atom, rect),
      nullptr);
}

void User::IssueMobPointForceAtom(
    const int32_t skill_id, const game::combat::ForceAtomType type,
    const uint32_t mob_id, const uint32_t target_mob_id,
    game::combat::ForceAtomInfo atom, const int32_t x, const int32_t y,
    const ForceAtomReward& reward,
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || dead()) {
    return;
  }
  KeyRewardedForceAtom(atom, reward, now);
  field_->user_pool().Broadcast(
      net::packets::field::CreateMobForceAtomToPoint(
          character_id_, mob_id, type, target_mob_id, skill_id, atom, x, y),
      nullptr);
}

void User::IssueForceAtomPermit(
    const int32_t skill_id, const uint32_t target_mob_id,
    const std::chrono::steady_clock::time_point now) {
  force_atom_permits_.Issue(skill_id, target_mob_id,
                            now + game::constants::kForceAtomPermitTime);
}

bool User::TakeForceAtomPermit(
    const int32_t skill_id,
    const std::span<const game::combat::AttackTarget> targets,
    const std::chrono::steady_clock::time_point now) {
  return force_atom_permits_.Take(skill_id, targets, now);
}

void User::OnForceAtomCollision(
    const std::span<const game::combat::ForceAtomCollision> collisions,
    const std::chrono::steady_clock::time_point now) {
  struct Arrived {
    int32_t skill_id = 0;
    int32_t value = 0;
    uint32_t count = 0;
  };
  struct Entry {
    int32_t skill_id = 0;
    game::skill::SkillEventData::ForceAtomArrivedEntry entry;
  };
  std::array<Arrived, game::constants::kMaxForceAtomCollisions> arrived{};
  std::array<Entry, game::constants::kMaxForceAtomCollisions> entries{};
  size_t arrived_count = 0;
  size_t entry_count = 0;
  for (const game::combat::ForceAtomCollision& collision : collisions) {
    // CForceAtomMan::Update 0x8AFFCB drops the atom's queued CP 575s too
    non_target_atoms_.Drop(collision.key);
    const std::optional<game::combat::ForceAtomRewards::Reward> reward =
        force_atom_rewards_.Take(collision.key, now);
    if (!reward || collision.expired) {
      continue;
    }
    const std::span<Arrived> held = std::span(arrived).first(arrived_count);
    const auto found =
        std::ranges::find(held, reward->skill_id, &Arrived::skill_id);
    Arrived& skill = found != held.end()
                         ? *found
                         : (arrived[arrived_count++] =
                                Arrived{.skill_id = reward->skill_id});
    skill.value = static_cast<int32_t>(std::min<int64_t>(
        int64_t{skill.value} + reward->value, game::constants::kMaxHpMp));
    ++skill.count;
    entries[entry_count++] =
        Entry{.skill_id = reward->skill_id,
              .entry = {.key = collision.key,
                        .value = reward->value,
                        .target = collision.target,
                        .next_target = collision.next_target,
                        .point_x = collision.point_x,
                        .point_y = collision.point_y}};
  }
  std::array<game::skill::SkillEventData::ForceAtomArrivedEntry,
             game::constants::kMaxForceAtomCollisions>
      skill_entries{};
  for (const Arrived& skill : std::span(arrived).first(arrived_count)) {
    if (field_ == nullptr) {
      return;
    }
    size_t skill_entry_count = 0;
    for (const Entry& entry : std::span(entries).first(entry_count)) {
      if (entry.skill_id == skill.skill_id) {
        skill_entries[skill_entry_count++] = entry.entry;
      }
    }
    game::skill::SkillEventData event;
    event.subject_skill_id = skill.skill_id;
    event.force_atom_arrived = {
        .value = skill.value,
        .count = skill.count,
        .entries = std::span(skill_entries).first(skill_entry_count)};
    game::skill::RunSkillEvents(
        *this, game::skill::SkillEvent::kForceAtomArrived, event);
  }
}

bool User::TakeNonTargetForceAtomHit(
    const game::combat::AttackRequest& request,
    const std::chrono::steady_clock::time_point now) {
  const std::expected<int32_t, std::string_view> reach =
      non_target_atoms_.TakeHit(request.skill_id,
                                request.force_atom_create_time,
                                request.target_list(), now);
  if (!reach) {
    util::LogWarn("[User] {} non-target atom attack {} refused: {}",
                  character_id_, request.skill_id, reach.error());
    return false;
  }
  const game::field::MobPool& mobs = field_->mob_pool();
  const auto out_of_reach = std::ranges::find_if(
      request.target_list(), [&](const game::combat::AttackTarget& target) {
        const game::mob::Mob* mob = mobs.Find(target.mob_id);
        if (mob == nullptr || mob->dead()) {
          return false;
        }
        const auto point = game::mob::GetMobTargetPoint(
            *mob, {.x = position_.x, .y = position_.y});
        return std::abs(point.x - position_.x) > *reach ||
               std::abs(point.y - position_.y) > *reach;
      });
  if (out_of_reach != request.target_list().end()) {
    util::LogWarn(
        "[User] {} non-target atom attack {} refused: mob {} is past {} of "
        "({}, {})",
        character_id_, request.skill_id, out_of_reach->mob_id, *reach,
        position_.x, position_.y);
    return false;
  }
  return true;
}

void User::OnFlameOrbRequest(const game::combat::FlameOrbRequest& request,
                             const std::chrono::steady_clock::time_point now) {
  const auto drop = [&](const std::string_view reason) {
    util::LogWarn("[User] {} orb of skill {} refused: {}", character_id_,
                  request.skill_id, reason);
  };
  if (field_ == nullptr || dead()) {
    drop("not alive in a field");
    return;
  }
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(request.skill_id);
  const game::skill::RequestSkillLevel resolved =
      ResolveRequestSkillLevel(request.skill_id, request.skill_level, now);
  if (skill == nullptr || resolved.refused()) {
    drop("not learned");
    return;
  }
  if (const std::optional<std::string_view> refused = CheckSkillUseGates(
          *skill, resolved.level,
          game::skill::SkillUseRequest{.skill_id = request.skill_id,
                                       .level = resolved.level,
                                       .update_time = 0,
                                       .affected_member_bits = std::nullopt,
                                       .summon = std::nullopt,
                                       .target_mobs = {},
                                       .point = std::nullopt,
                                       .bullet_item_id = 0,
                                       .target_pulled = false,
                                       .facing_left = false,
                                       .called_mob = std::nullopt,
                                       .pose_auto_cast = false,
                                       .reserve_teleport = std::nullopt})) {
    drop(*refused);
    return;
  }
  game::combat::NonTargetForceAtomPlan plan;
  game::skill::SkillEventData event;
  event.subject_skill_id = request.skill_id;
  event.flame_orb_request = {
      .direction = request.direction, .plan = &plan, .accepted = false};
  game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kFlameOrbRequest,
                              event);
  if (!event.flame_orb_request.accepted || plan.skill_id == 0 ||
      field_ == nullptr) {
    drop("no class hook took the cast");
    return;
  }
  if (non_target_atoms_.CountLive(plan.skill_id, now) >= plan.max_live) {
    drop("the orbs in flight are at the cap");
    return;
  }
  const game::combat::ActiveSkillConsume consume = CheckActiveSkillConsume(
      *this, request.skill_id, resolved.level, now, true);
  if (!consume.ok()) {
    drop(game::combat::ConsumeResultName(consume.result));
    return;
  }
  if (!TakeSkillCooltime(*skill, resolved.level, now)) {
    drop("cooltime");
    return;
  }
  if (consume.mp > 0) {
    IncMp(-consume.mp);
  }
  if (consume.hp > 0) {
    IncHp(-consume.hp);
  }
  PaySurplusSupply(*this, consume.power);
  RunSkillCostPaid(request.skill_id, consume.force, consume.combo, false);
  if (field_ == nullptr || dead()) {
    return;
  }
  next_force_atom_key_ = std::max(next_force_atom_key_ + 1, uint32_t{1});
  last_non_target_create_time_ =
      std::max(static_cast<uint32_t>(util::NowSteadyMillis()),
               last_non_target_create_time_ + 1);
  game::combat::ForceAtomInfo atom = plan.atom;
  atom.key = next_force_atom_key_;
  atom.create_time = last_non_target_create_time_;
  non_target_atoms_.Issue(game::combat::NonTargetForceAtomPermits::Permit{
      .key = atom.key,
      .skill_id = plan.skill_id,
      .create_time = atom.create_time,
      .hits_left = atom.max_hit_count,
      .max_mobs = plan.max_mobs,
      .max_hits_per_mob = plan.max_hits_per_mob,
      .reach = plan.reach,
      .expire = now + game::constants::kNonTargetForceAtomLife});
  // OnEffect 0x14659E0 case 1 plays the cast action CP 617 never relays
  if (TakeRemoteRelay(now, false)) {
    field_->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillUse(
            character_id_, request.skill_id,
            character_data_->character_stat().level, resolved.level, {}),
        this);
  }
  field_->user_pool().Broadcast(net::packets::field::CreateNonTargetForceAtom(
                                    character_id_, plan.skill_id, atom,
                                    request.direction, plan.arrive_distance),
                                nullptr);
}

size_t User::CountNonTargetForceAtoms(
    const int32_t skill_id, const std::chrono::steady_clock::time_point now) {
  return non_target_atoms_.CountLive(skill_id, now);
}

void User::ArmExplosion(const int32_t skill_id, const uint32_t mob_id,
                        const std::chrono::steady_clock::time_point not_before,
                        const std::chrono::steady_clock::time_point expire,
                        const std::chrono::steady_clock::time_point now) {
  explosion_tickets_.Arm(skill_id, mob_id, not_before, expire, now);
}

bool User::IssueExplosionAttack(
    const int32_t skill_id, const uint32_t mob_id,
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || dead()) {
    return false;
  }
  const game::mob::Mob* mob = field_->mob_pool().Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  const game::combat::AttackPoint point{.x = mob->x(), .y = mob->y()};
  const std::optional<uint32_t> key =
      explosion_tickets_.Issue(skill_id, mob_id, point, now,
                               now + game::constants::kExplosionTicketLife);
  if (!key) {
    return false;
  }
  socket_->SendPacket(net::packets::user::UserExplosionAttack(
      skill_id, point.x, point.y, mob_id, *key));
  return true;
}

std::optional<game::combat::AttackPoint> User::TakeExplosionAttackKeyless(
    const int32_t skill_id,
    const std::span<const game::combat::AttackTarget> targets,
    const std::chrono::steady_clock::time_point now) {
  return explosion_tickets_.TakeOldest(skill_id, targets, now);
}

std::optional<game::combat::AttackPoint> User::TakeExplosionAttack(
    const int32_t skill_id, const std::optional<uint32_t> key,
    const std::chrono::steady_clock::time_point now) {
  if (!key) {
    return std::nullopt;
  }
  if (*key != game::combat::kExplosionGoneMobKey) {
    return explosion_tickets_.Take(skill_id, *key, now);
  }
  if (field_ == nullptr) {
    return std::nullopt;
  }
  const game::field::MobPool& mobs = field_->mob_pool();
  return explosion_tickets_.TakeGone(
      skill_id,
      [&mobs](const uint32_t mob_id) {
        const game::mob::Mob* mob = mobs.Find(mob_id);
        return mob == nullptr || mob->dead();
      },
      now);
}

void User::SetAttackOrigin(const int32_t skill_id,
                           const game::combat::AttackPoint point,
                           const int32_t extra_reach_x) {
  attack_origin_ = AttackOrigin{
      .skill_id = skill_id, .point = point, .extra_reach_x = extra_reach_x};
}

std::optional<game::combat::Grenade> User::TakeGrenadeChain(
    const int32_t chain_skill_id, const std::optional<int32_t> near_x,
    const std::chrono::steady_clock::time_point now) {
  return grenades_.TakeChain(chain_skill_id, near_x, now);
}

void User::SetFlashfireTrail(const int32_t level, const int16_t x,
                             const int16_t y) {
  remote_state_.flashfire = Flashfire{
      .position = FlashfirePosition{
          .skill_level = level, .unknown_ignored = 0, .x = x, .y = y}};
  if (field_ != nullptr) {
    field_->user_pool().Broadcast(
        net::packets::user_remote::FlameWizardFlareBlink(
            character_id_, net::packets::user_remote::FlareBlinkChange::kSet,
            level, x, y),
        this);
  }
}

void User::ClearFlashfireTrail(const bool teleported) {
  const std::optional<Flashfire> trail =
      std::exchange(remote_state_.flashfire, std::nullopt);
  if (!trail || !trail->position || field_ == nullptr) {
    return;
  }
  const FlashfirePosition& position = *trail->position;
  field_->user_pool().Broadcast(
      net::packets::user_remote::FlameWizardFlareBlink(
          character_id_,
          teleported ? net::packets::user_remote::FlareBlinkChange::kTeleport
                     : net::packets::user_remote::FlareBlinkChange::kClear,
          position.skill_level, position.x, position.y),
      this);
}

void User::GrantExJablin() {
  if (field_ == nullptr || dead() || ex_jablin_granted_) {
    return;
  }
  ex_jablin_granted_ = true;
  socket_->SendPacket(net::packets::user::UserRequestExJablin());
}

void User::SendDodgeSkillReady(
    const int32_t skill_id, const uint32_t update_time,
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || dead() ||
      now - last_dodge_ready_ < game::constants::kMinDodgeReadyInterval) {
    return;
  }
  last_dodge_ready_ = now;
  pending_dodge_ready_ = PendingDodgeReady{
      .skill_id = skill_id, .update_time = update_time, .sent = now};
  socket_->SendPacket(net::packets::user::DodgeSkillReady());
}

// The client's CP 392 end is its update time plus 1000 * time at the LP 642
void User::OnMicroBuffEndTime(const int32_t skill_id, const uint32_t end_time,
                              const std::chrono::steady_clock::time_point now) {
  const std::optional<PendingDodgeReady> pending = pending_dodge_ready_;
  pending_dodge_ready_.reset();
  const game::stat::LearnedSkill dodge = GetLearnedSkill(skill_id);
  if (!pending || pending->skill_id != skill_id || !dodge.learned()) {
    util::LogWarn("[User] {} micro buff {} end {} dropped: no LP 642 for it",
                  character_id_, skill_id, end_time);
    return;
  }
  const int64_t elapsed =
      std::chrono::duration_cast<std::chrono::milliseconds>(now - pending->sent)
          .count();
  const auto duration = static_cast<uint32_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::seconds(std::max(dodge.data().time(), 0)))
          .count());
  // The client's update times are 32-bit, so the difference wraps
  const int64_t start =
      static_cast<int32_t>(end_time - duration - pending->update_time);
  if (start < 0 ||
      start > elapsed + game::constants::kMicroBuffEndSlack.count()) {
    util::LogWarn(
        "[User] {} micro buff {} end {} dropped: starts {} ms after the hit "
        "of {}",
        character_id_, skill_id, end_time, start, pending->update_time);
    return;
  }
  size_t index = 0;
  while (index < micro_buff_count_ &&
         micro_buffs_[index].skill_id != skill_id) {
    ++index;
  }
  if (index == micro_buffs_.size()) {
    return;
  }
  micro_buff_count_ = std::max(micro_buff_count_, index + 1);
  micro_buffs_[index] = game::combat::MicroBuffEndTime{
      .skill_id = skill_id, .end_time = int64_t{end_time}};
}

namespace {

// KMST FIELDOPT_NOEXPDECREASE, a Map.wz fieldLimit bit the client never reads
constexpr uint32_t kFieldOptNoExpDecrease = 0x80000;

}  // namespace

void User::OnHit(const int32_t damage, const int32_t power_transfer,
                 const bool viper_revenge, const int32_t damage_before_guard,
                 const uint32_t mob_id) {
  if ((damage <= 0 && damage_before_guard <= 0 && power_transfer <= 0 &&
       !viper_revenge) ||
      dead()) {
    return;
  }
  game::skill::SkillEventData hit;
  hit.hit = {.damage = std::max(damage, 0),
             .damage_before_guard = std::max({damage, damage_before_guard, 0}),
             .lethal = damage >= character_data_->character_stat().hp,
             .prevented = false,
             .power_transfer = std::max(power_transfer, 0),
             .viper_revenge = viper_revenge,
             .mob_id = mob_id};
  game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kHit, hit);
  const int32_t taken = std::min(damage, hit.hit.damage);
  if (hit.hit.prevented || taken <= 0) {
    return;
  }
  IncHp(-taken);
}

void User::Die(const DeathHpSend hp_send) {
  if (field_ != nullptr) {
    field_->StopFollowing(*this);
  }
  keydown_hold_.reset();
  death_protection_ = {};
  pending_onekill_.reset();
  lapidification_.reset();
  const CharacterStat& stat = character_data_->character_stat();
  const bool keeps_exp =
      field_ != nullptr &&
      (static_cast<uint32_t>(field_->field_template().field_limit()) &
       kFieldOptNoExpDecrease) != 0;
  int64_t exp_loss =
      keeps_exp
          ? 0
          : std::min(stat.exp, game::character::GetDeathExpLoss(stat.level));
  if (exp_loss > 0 && SpendSafetyCharm(util::NowUnixMillis())) {
    exp_loss = 0;
  }
  if (exp_loss > 0) {
    std::ignore = IncExp(-exp_loss, false);
  }
  RemoveAllSummoned(game::summoned::SummonedLeaveType::kUserDead);
  ClearGrenades();
  CancelRuneStoneUse();
  if (field_ != nullptr) {
    field_->field_attack_obj_pool().RemoveOwned(character_id_,
                                                field_->user_pool());
    field_->affected_area_pool().RemoveOwned(character_id_,
                                             field_->user_pool());
  }
  const int64_t death_field_id =
      field_ != nullptr ? int64_t{field_->field_id()} : int64_t{stat.pos_map};
  util::LogInfo("[User] {} died in field {} and lost {} EXP", character_id_,
                death_field_id, exp_loss);
  PlayAndroidAction(game::constants::AndroidActionSet::kDead);
  OnDied();
  if (hp_send == DeathHpSend::kAfterDeathCounted) {
    SendStatChanged(cs::kHp);
  }
  game::job::RunJobEvent(*this, game::job::JobEvent::kDeath, {});
  game::skill::SkillEventData death;
  game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kDeath, death);
}

void User::ReturnIfRevivedWithoutLives() {
  if (dead() || field_ == nullptr || field_->instance() == nullptr ||
      !field_->instance()->IsOutOfLivesIn(character_id_, field_->field_id())) {
    return;
  }
  util::LogInfo(
      "[User] {} revived in lives field {} with no lives left, sent back",
      character_id_, field_->field_id());
  field_->QueueDeathReturn(*this);
}

int32_t User::OnCounterHit(const int32_t counter) {
  const game::combat::CharacterDataSkillSource skills(*character_data_);
  const int32_t damage = game::combat::ReduceCounterByBlessOfDarkness(
      counter, temporary_stats_, skills);
  // CUserLocal::ShowCounterDamage 0x1510F10 runs only for a non-admin account
  if (damage <= 0 || account_.IsAdminAccount() || dead()) {
    return 0;
  }
  OnHit(damage);
  return damage;
}

bool User::dead() const { return character_data_->character_stat().hp <= 0; }

void User::OnDied() {
  if (field_ != nullptr) {
    field_->OnUserDied(*this);
  }
  if (the_seed_.has_value()) {
    game::field::OnTheSeedUserDied(*this, std::chrono::steady_clock::now());
  }
}

// CWvsContext::OnRevive 0x16CDC10 clears the client's buffs on the SetField
void User::Revive() {
  const game::stat::ClearSecondaryStatMode mode =
      death_protection_.buff_protector_item_id != 0
          ? game::stat::ClearSecondaryStatMode::kBuffProtectorRevive
          : game::stat::ClearSecondaryStatMode::kRevive;
  std::ignore = temporary_stats_.ClearSecondaryStat(
      mode, field_ != nullptr ? field_->field_template().field_type() : 0);
  ForgetEndedMobSkillVictimStates(*this);
  // The client cleared them itself, so no LP 46 takes this change log
  std::ignore = temporary_stats_.TakeChanges();
  RecalcStats(game::stat::StatLayer::kBasic);
  CharacterStat& stat = character_data_->mutable_character_stat();
  const int32_t rate = death_protection_.recovery_rate;
  if (rate > 0) {
    stat.hp = util::ClampToInt32(std::max<int64_t>(
        int64_t{basic_stat_.mhp} * rate / kReviveFullHpPercent, 1));
  } else {
    stat.hp = std::clamp(game::constants::kDeathReturnHp, 1,
                         std::max(basic_stat_.mhp, 1));
  }
  std::ignore = ClampHpMpToMax();
  MarkDirty();
  keydown_hold_.reset();
  repeat_skill_.reset();
  death_protection_ = {};
  if (rate > 0) {
    const int64_t mp = int64_t{basic_stat_.mmp} * rate / kReviveFullHpPercent;
    IncMp(util::ClampToInt32(std::max<int64_t>(mp - stat.mp, 0)));
  }
}

bool User::SpendSafetyCharm(const int64_t now) {
  const std::optional<game::revive::HeldItem> charm =
      game::revive::FindSafetyCharm(*character_data_, now);
  if (!charm) {
    return false;
  }
  const std::expected<game::inventory::InventoryChange,
                      game::inventory::InventoryError>
      change =
          game::inventory::PlanUse(*character_data_, InventoryType::kCash,
                                   charm->position, charm->item_id, 1, now);
  if (!change) {
    util::LogWarn("[User] {} Safety Charm {} at {} not spent", character_id_,
                  charm->item_id, charm->position);
    return false;
  }
  ApplyInventoryChange(*change, false);
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(charm->item_id);
  death_protection_.recovery_rate =
      item != nullptr ? std::max(item->recovery_rate(), 0) : 0;
  const int64_t days =
      charm->date_expire != 0
          ? (charm->date_expire - now + util::kMillisPerDay - 1) /
                util::kMillisPerDay
          : 0;
  socket_->SendPacket(net::packets::user::UserEffectLocalProtectOnDieItemUse(
      {.show_counts = charm->item_id == game::revive::kSafetyCharmItemId,
       .times_left = util::ClampToUint8(charm->count - 1),
       .days_left = util::ClampToUint8(util::ClampToInt32(days)),
       .item_id = charm->item_id}));
  util::LogInfo("[User] {} spent Safety Charm {} ({} left), no EXP lost",
                character_id_, charm->item_id, charm->count - 1);
  return true;
}

bool User::IsUpgradeTombAllowedHere() const {
  if (field_ == nullptr ||
      !game::revive::IsUpgradeTombUsableField(
          field_->field_template().field_type(), field_->field_id())) {
    return false;
  }
  const game::field::FieldInstance* instance = field_->instance();
  const game::revive::UpgradeTombDeathCount death_count{
      .death_count_info_open =
          death_count_ui_.kind == DeathCountUiKind::kDeathCountInfo,
      .remain_life_open = death_count_ui_.kind == DeathCountUiKind::kRemainLife,
      .remain_life_deaths = death_count_ui_.value,
      .out_of_lives =
          instance != nullptr &&
          instance->IsOutOfLivesIn(character_id_, field_->field_id())};
  if (const std::optional<std::string_view> refused =
          game::revive::FindDeathCountUpgradeTombRefusal(
              death_count, field_->field_template().field_type())) {
    util::LogInfo("[User] {} Wheel of Destiny refused in field {}: {}",
                  character_id_, field_->field_id(), *refused);
    return false;
  }
  return true;
}

bool User::UseUpgradeTomb() {
  if (!dead() || !IsUpgradeTombAllowedHere()) {
    return false;
  }
  const int64_t now = util::NowUnixMillis();
  const std::optional<game::revive::HeldItem> tomb =
      game::revive::FindUpgradeTomb(*character_data_, now);
  if (!tomb) {
    return false;
  }
  if (tomb->item_id == game::revive::kPremiumUpgradeTombItemId) {
    socket_->SendPacket(
        net::packets::user::UserEffectLocalPremiumUpgradeTombItemUse(
            tomb->date_expire));
  } else {
    const std::expected<game::inventory::InventoryChange,
                        game::inventory::InventoryError>
        change =
            game::inventory::PlanUse(*character_data_, InventoryType::kCash,
                                     tomb->position, tomb->item_id, 1, now);
    if (!change) {
      return false;
    }
    ApplyInventoryChange(*change, false);
    socket_->SendPacket(net::packets::user::UserEffectLocalUpgradeTombItemUse(
        util::ClampToUint8(tomb->count - 1)));
  }
  util::LogInfo("[User] {} revives in field {} with {}", character_id_,
                field_->field_id(), tomb->item_id);
  return true;
}

void User::OnProtectBuffOnDieItemRequest() {
  if (!dead() || death_protection_.buff_protector_item_id != 0) {
    util::LogWarn("[User] {} buff protector refused: {}", character_id_,
                  dead() ? "already used" : "alive");
    return;
  }
  if (std::ranges::none_of(temporary_stats_.entries(),
                           [](const game::stat::TemporaryStatEntry& entry) {
                             return game::stat::IsBeneficialSecondaryStat(
                                 entry.reason);
                           })) {
    util::LogInfo("[User] {} buff protector refused: no buff to keep",
                  character_id_);
    return;
  }
  const int64_t now = util::NowUnixMillis();
  const std::optional<game::revive::HeldItem> protector =
      game::revive::FindBuffProtector(*character_data_, now);
  if (!protector) {
    util::LogWarn("[User] {} buff protector refused: none held", character_id_);
    return;
  }
  const std::expected<game::inventory::InventoryChange,
                      game::inventory::InventoryError>
      change = game::inventory::PlanUse(*character_data_, InventoryType::kCash,
                                        protector->position, protector->item_id,
                                        1, now);
  if (!change) {
    return;
  }
  ApplyInventoryChange(*change, false);
  death_protection_.buff_protector_item_id = protector->item_id;
  socket_->SendPacket(net::packets::user::SetBuffProtector(protector->item_id));
  util::LogInfo("[User] {} spent buff protector {}", character_id_,
                protector->item_id);
}

void User::OnUpgradeTombEffectRequest(const int32_t item_id,
                                      [[maybe_unused]] const int32_t x,
                                      [[maybe_unused]] const int32_t y) {
  if (!dead() || field_ == nullptr || death_protection_.upgrade_tomb_shown ||
      item_id != game::revive::kUpgradeTombItemId ||
      !IsUpgradeTombAllowedHere() ||
      !game::revive::FindUpgradeTomb(*character_data_, util::NowUnixMillis())) {
    util::LogInfo("[User] {} tomb effect of item {} not relayed", character_id_,
                  item_id);
    return;
  }
  death_protection_.upgrade_tomb_shown = true;
  field_->user_pool().Broadcast(
      net::packets::user_remote::UserShowUpgradeTombEffect(
          character_id_, item_id, position_.x, position_.y),
      this);
}

void User::ReviveInPlace(const int32_t skill_id, const int32_t level,
                         const int32_t hp_percent) {
  if (!dead()) {
    return;
  }
  IncHp(util::ClampToInt32(std::max<int64_t>(
      int64_t{basic_stat_.mhp} * hp_percent / kReviveFullHpPercent, 1)));
  util::LogInfo("[User] {} revived in field {} by skill {}", character_id_,
                character_data_->character_stat().pos_map, skill_id);
  socket_->SendPacket(
      net::packets::user::UserEffectLocalSkillAffected(skill_id, level));
  if (field_ != nullptr) {
    field_->user_pool().Broadcast(
        net::packets::user::UserEffectRemoteSkillAffected(character_id_,
                                                          skill_id, level),
        this);
  }
  ReturnIfRevivedWithoutLives();
}

namespace {

// CUserPool::OnUserRemotePacket 0x155B050 ignores a user past 50 a second
constexpr int64_t kRemoteFloodGuardLimit = 50;
static_assert(game::constants::kRemoteRelayBurst +
                  game::constants::kRemoteRelaysPerSecond <
              kRemoteFloodGuardLimit);
static_assert(game::constants::kMinRemoteRelayBurst > 0 &&
              game::constants::kMinRemoteRelayBurst <=
                  game::constants::kRemoteRelayBurst);
static_assert(game::constants::kMinRemoteRelaysPerSecond > 0 &&
              game::constants::kMinRemoteRelaysPerSecond <=
                  game::constants::kRemoteRelaysPerSecond);
static_assert(game::constants::EffectiveRemoteRelaysPerSecond(1) ==
              game::constants::kRemoteRelaysPerSecond);
static_assert(game::constants::EffectiveRemoteRelaysPerSecond(
                  game::constants::kRemoteRelayDensityPivot) ==
              game::constants::kRemoteRelaysPerSecond);
static_assert(game::constants::EffectiveRemoteRelaysPerSecond(50) <
              game::constants::EffectiveRemoteRelaysPerSecond(
                  game::constants::kRemoteRelayDensityPivot));
static_assert(game::constants::EffectiveRemoteRelaysPerSecond(100) <
              game::constants::EffectiveRemoteRelaysPerSecond(50));
static_assert(game::constants::EffectiveRemoteRelaysPerSecond(1000) ==
              game::constants::kMinRemoteRelaysPerSecond);
static_assert(game::constants::EffectiveRemoteRelayBurst(1) ==
              game::constants::kRemoteRelayBurst);
static_assert(game::constants::EffectiveRemoteRelayBurst(
                  game::constants::kRemoteRelayDensityPivot) ==
              game::constants::kRemoteRelayBurst);
static_assert(game::constants::EffectiveRemoteRelayBurst(50) <
              game::constants::EffectiveRemoteRelayBurst(
                  game::constants::kRemoteRelayDensityPivot));
static_assert(game::constants::EffectiveRemoteRelayBurst(100) <
              game::constants::EffectiveRemoteRelayBurst(50));
static_assert(game::constants::EffectiveRemoteRelayBurst(1000) ==
              game::constants::kMinRemoteRelayBurst);
// The budget counts thousandths of a packet, so a millisecond refills rate
constexpr int64_t kRelayCost = 1000;
// Bounds idle refill duration so multi-hour gaps never overflow int64_t
constexpr int64_t kMaxRelayRefillElapsedMs = 60'000;

int64_t CappedRelayRefillMs(
    const std::chrono::steady_clock::time_point last,
    const std::chrono::steady_clock::time_point now) noexcept {
  if (now <= last) {
    return 0;
  }
  constexpr auto kMaxWindow =
      std::chrono::duration_cast<std::chrono::steady_clock::duration>(
          std::chrono::milliseconds{kMaxRelayRefillElapsedMs});
  if (last <= std::chrono::steady_clock::time_point::max() - kMaxWindow &&
      now >= last + kMaxWindow) {
    return kMaxRelayRefillElapsedMs;
  }
  return std::chrono::duration_cast<std::chrono::milliseconds>(now - last)
      .count();
}

}  // namespace

const game::character::FamiliarRecord* User::FindFamiliarRecord(
    const uint32_t familiar_id) const {
  const std::vector<game::character::FamiliarRecord>& records =
      character_data_->records().familiars;
  const auto found = std::ranges::find(
      records, familiar_id, &game::character::FamiliarRecord::familiar_id);
  return found != records.end() ? &*found : nullptr;
}

game::familiar::Familiar* User::FindActiveFamiliar(const uint8_t slot,
                                                   const uint32_t familiar_id,
                                                   const uint8_t field_key) {
  if (!familiar_ || slot != game::familiar::kFamiliarSlot ||
      familiar_->familiar_id != familiar_id || field_key != field_key_ ||
      dead()) {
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

void User::OnFamiliarRegisterRequest(
    const int16_t position, const int32_t item_id,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Familiar] {} CP 239 card {} at {} refused: {}",
                   character_id_, item_id, position, why);
    ApplyInventoryChange({}, true);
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
      character_data_->mutable_records().familiars;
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
      *character_data_, InventoryType::kConsume, position, item_id,
      game::familiar::kFamiliarCardCount, now_millis);
  if (!change) {
    refuse("no such card at the position");
    return;
  }
  ApplyInventoryChange(*change, true);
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
  MarkDirty();
  socket_->SendPacket(
      net::packets::familiar::FamiliarRegisterResult(*record, false));
}

void User::OnFamiliarSummonRequest(
    const game::familiar::FamiliarSummonRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr) {
    return;
  }
  if (request.mode != game::familiar::kFamiliarSummonMode) {
    if (familiar_ && familiar_->familiar_id == request.familiar_id) {
      DismissFamiliar(false);
    }
    return;
  }
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Familiar] {} summon of {} refused: {}", character_id_,
                   request.familiar_id, why);
  };
  if (now - last_familiar_summon_ < game::familiar::kFamiliarSummonInterval) {
    refuse("too fast");
    return;
  }
  if (dead()) {
    refuse("dead");
    return;
  }
  const wz::FamiliarInfo& familiars = wz::FamiliarInfo::Get();
  const wz::FamiliarTemplate* familiar_template =
      familiars.GetFamiliar(static_cast<int32_t>(request.familiar_id));
  if (familiar_template == nullptr) {
    refuse("no template");
    return;
  }
  if (field_->field_template().field_type() ==
          game::familiar::kFamiliarBlockedFieldType ||
      familiars.IsBlockedField(field_->field_id())) {
    refuse("a blocked field");
    return;
  }
  if (std::cmp_less(character_data_->character_stat().level,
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
  familiar_ = MakeFamiliar(request.familiar_id, position_, now);
  field_->user_pool().Broadcast(net::packets::familiar::FamiliarEnterField(
      character_id_, *familiar_, *record));
}

void User::OnFamiliarRenameRequest(
    const uint32_t familiar_id, const std::string_view name,
    const std::chrono::steady_clock::time_point now) {
  const std::vector<game::character::FamiliarRecord>& records =
      character_data_->records().familiars;
  const auto found = std::ranges::find(
      records, familiar_id, &game::character::FamiliarRecord::familiar_id);
  if (now - last_familiar_rename_ < game::constants::kFamiliarRenameInterval ||
      found == records.end() || found->unknown_flag_21 != 0 ||
      found->name.view() == name ||
      !game::familiar::IsValidFamiliarName(name)) {
    socket_->SendPacket(net::packets::familiar::FamiliarInvalidName());
    return;
  }
  last_familiar_rename_ = now;
  game::character::FamiliarRecord& record =
      character_data_->mutable_records()
          .familiars[static_cast<size_t>(found - records.begin())];
  record.name.assign(name);
  MarkDirty();
  socket_->SendPacket(
      net::packets::familiar::FamiliarRegisterResult(record, true));
  if (familiar_ && familiar_->familiar_id == familiar_id && field_ != nullptr) {
    field_->user_pool().Broadcast(net::packets::familiar::FamiliarRename(
        character_id_, familiar_id, record.name.view()));
  }
}

void User::OnFamiliarSkillRequest(
    const game::familiar::FamiliarSkillRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || !familiar_ ||
      request.slot != game::familiar::kFamiliarSlot ||
      request.familiar_id != familiar_->familiar_id ||
      request.field_key != field_key_ || dead()) {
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
                   character_id_);
    return;
  }
  const game::item::StatChangeEffect effect =
      game::item::GetFamiliarPassiveEffect(*item);
  if (!effect.buff.AllowsField(field_->field_id())) {
    ResetTemporaryStat(-passive_item);
    return;
  }
  if (!effect.buff.empty()) {
    ApplyItemBuff(effect.buff, passive_item, now);
  }
  if (grant != game::familiar::FamiliarPassiveGrant::kFull) {
    return;
  }
  summoned.passive.next_at = now +
                             std::chrono::milliseconds(passive->interval) -
                             game::constants::kFamiliarPassiveSlack;
  if (effect.heals()) {
    const auto heal = [&](User& target) {
      const game::item::StatChangeHeal healed = game::item::ResolveHeal(
          effect, target.basic_stat().mhp, target.basic_stat().mmp);
      target.IncHp(healed.hp);
      if (!game::character::IsNoManaJob(
              target.character_data().character_stat().job)) {
        target.IncMp(healed.mp);
      }
    };
    heal(*this);
    if (passive->party_target) {
      for (const uint32_t member : party_members_.character_ids) {
        User* target = member != 0 && member != character_id_
                           ? field_->user_pool().Find(member)
                           : nullptr;
        if (target != nullptr && !target->dead()) {
          heal(*target);
        }
      }
    }
  }
  game::character::FamiliarRecord* record = nullptr;
  for (game::character::FamiliarRecord& held :
       character_data_->mutable_records().familiars) {
    if (held.familiar_id == summoned.familiar_id) {
      record = &held;
    }
  }
  if (record == nullptr) {
    return;
  }
  if (passive->dec_fatigue > 0) {
    for (game::character::FamiliarRecord& held :
         character_data_->mutable_records().familiars) {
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
      MarkDirty();
      socket_->SendPacket(
          net::packets::familiar::FamiliarFatigueUpdate(character_id_, held));
    }
  }
  if (passive->reward_meso > 0 &&
      record->fatigue + static_cast<uint32_t>(passive->inc_fatigue) <=
          game::familiar::GetFamiliarTotalVitality(*record) &&
      IncMoney(passive->reward_meso, true)) {
    IncFamiliarFatigue(static_cast<uint32_t>(passive->inc_fatigue));
  }
}

void User::DismissFamiliar(const bool escaped) {
  if (!familiar_) {
    return;
  }
  ResetTemporaryStat(-SummonedPassiveItem(*familiar_));
  familiar_.reset();
  if (field_ != nullptr) {
    field_->user_pool().Broadcast(
        net::packets::familiar::FamiliarLeaveField(character_id_));
  }
  if (escaped) {
    socket_->SendPacket(net::packets::user::UserEffectLocal(
        net::packets::user::UserEffectType::kFamiliarEscape));
    if (field_ != nullptr) {
      field_->user_pool().Broadcast(
          net::packets::user::UserEffectRemote(
              character_id_,
              net::packets::user::UserEffectType::kFamiliarEscape),
          this);
    }
  }
}

void User::IncFamiliarFatigue(const uint32_t delta) {
  if (!familiar_ || delta == 0) {
    return;
  }
  for (game::character::FamiliarRecord& record :
       character_data_->mutable_records().familiars) {
    if (record.familiar_id != familiar_->familiar_id) {
      continue;
    }
    familiar_->fatigue_update_pending = true;
    const uint32_t total = game::familiar::GetFamiliarTotalVitality(record);
    record.fatigue = std::min(total, record.fatigue + delta);
    record.last_inc_date = util::NowUnixMillis();
    MarkDirty();
    if (record.fatigue >= total) {
      socket_->SendPacket(
          net::packets::familiar::FamiliarFatigueUpdate(character_id_, record));
      DismissFamiliar(true);
    }
    return;
  }
}

bool User::SetFamiliarFatigue(const uint32_t familiar_id,
                              const uint32_t fatigue) {
  for (game::character::FamiliarRecord& record :
       character_data_->mutable_records().familiars) {
    if (record.familiar_id == familiar_id) {
      record.fatigue = fatigue;
      record.last_inc_date = util::NowUnixMillis();
      MarkDirty();
      socket_->SendPacket(
          net::packets::familiar::FamiliarFatigueUpdate(character_id_, record));
      return true;
    }
  }
  return false;
}

void User::RefreshFamiliarFatigue(const uint32_t familiar_id) {
  if (familiar_ && familiar_->familiar_id == familiar_id) {
    return;
  }
  for (game::character::FamiliarRecord& record :
       character_data_->mutable_records().familiars) {
    if (record.familiar_id == familiar_id &&
        game::familiar::HealFamiliarFatigue(record, util::NowUnixMillis())) {
      MarkDirty();
      socket_->SendPacket(
          net::packets::familiar::FamiliarFatigueUpdate(character_id_, record));
    }
  }
}

void User::UpdateFamiliar(const std::chrono::steady_clock::time_point now) {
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
    socket_->SendPacket(
        net::packets::familiar::FamiliarFatigueUpdate(character_id_, *record));
  }
}

void User::PlaceCompanion(const int32_t npc_template_id) {
  companion_ = game::companion::Companion{
      .x = position_.x,
      .y = position_.y,
      .foothold = position_.foothold,
      .move_action = static_cast<uint8_t>(
          game::constants::kCompanionStandAction | (position_.move_action & 1)),
      .npc_template_id = npc_template_id};
}

void User::MoveCompanion(const int16_t x, const int16_t y,
                         const uint16_t foothold, const uint8_t move_action) {
  if (!companion_) {
    return;
  }
  companion_->x = x;
  companion_->y = y;
  companion_->foothold = foothold;
  companion_->move_action = move_action;
}

bool User::HasCompanionNpc(const int32_t npc_template_id) const {
  return npc_template_id != 0 &&
         ((companion_ && companion_->npc_template_id == npc_template_id) ||
          (skill_pet_ && skill_pet_->npc_template_id == npc_template_id));
}

void User::RemoveCompanion() { companion_.reset(); }

void User::OnFoxManActionSetUseRequest(
    const std::optional<game::skill::SkillEventData::FoxManActionSet>&
        request) {
  if (request) {
    game::skill::SkillEventData event;
    event.fox_man_action_set = *request;
    game::skill::RunSkillEvents(
        *this, game::skill::SkillEvent::kFoxManActionSet, event);
  }
  socket_->SendPacket(net::packets::fox_man::FoxManExclResult(character_id_));
}

void User::PlaceSkillPet(const uint32_t key, const int32_t template_id,
                         const game::skill_pet::SkillPetState state,
                         const int32_t npc_template_id) {
  skill_pet_ = game::skill_pet::SkillPet{
      .key = key,
      .template_id = template_id,
      .state = state,
      .x = position_.x,
      .y = position_.y,
      .move_action = static_cast<uint8_t>(
          game::constants::kCompanionStandAction | (position_.move_action & 1)),
      .foothold = static_cast<int16_t>(position_.foothold),
      .last_action_at = {},
      .npc_template_id = npc_template_id};
}

bool User::SetSkillPetState(const game::skill_pet::SkillPetState state) {
  if (!skill_pet_ || skill_pet_->state == state) {
    return false;
  }
  skill_pet_->state = state;
  return true;
}

void User::MoveSkillPet(const int16_t x, const int16_t y,
                        const int16_t foothold, const uint8_t move_action) {
  if (!skill_pet_) {
    return;
  }
  skill_pet_->x = x;
  skill_pet_->y = y;
  skill_pet_->foothold = foothold;
  skill_pet_->move_action = move_action;
}

bool User::TakeSkillPetAction(const std::chrono::steady_clock::time_point now) {
  if (!skill_pet_ || now - skill_pet_->last_action_at <
                         game::constants::kSkillPetActionInterval) {
    return false;
  }
  skill_pet_->last_action_at = now;
  return true;
}

void User::OnDragonGlide(const game::constants::DragonGlideMode mode,
                         const int32_t vehicle_id) {
  remote_state_.evan_dragon_glide_riding =
      mode == game::constants::DragonGlideMode::kStart ? vehicle_id : 0;
  if (field_ != nullptr &&
      TakeRemoteRelay(std::chrono::steady_clock::now(), true)) {
    field_->user_pool().Broadcast(net::packets::user_remote::UserDragonGlide(
                                      character_id_, mode, vehicle_id),
                                  this);
  }
}

template <typename Edit>
bool User::EditAndroidLook(const Edit& edit) {
  const auto position =
      static_cast<int16_t>(-std::to_underlying(game::item::BodyPart::kAndroid));
  game::inventory::Inventory& equips =
      character_data_->mutable_inventory(InventoryType::kEquip);
  const game::inventory::InventoryItem* found = equips.Find(position);
  if (found == nullptr ||
      !std::holds_alternative<game::item::ItemSlotEquip>(found->item)) {
    return false;
  }
  game::inventory::InventoryItem updated = *found;
  edit(std::get<game::item::ItemSlotEquip>(updated.item).android);
  equips.Put(std::move(updated));
  MarkDirty();
  return true;
}

bool User::EnsureAndroidLook(const game::android::ShownAndroid& shown) {
  if (shown.equip->android.HasLook()) {
    return true;
  }
  util::Rng* rng = field_ != nullptr ? field_->rng() : nullptr;
  if (rng == nullptr) {
    return false;
  }
  const game::android::AndroidInfo look =
      game::android::RollAndroidInfo(*shown.android_template, *rng);
  util::LogInfo("[Android] {} item {} had no look, rolled one", character_id_,
                shown.item_sn);
  return EditAndroidLook(
      [&look](game::android::AndroidInfo& info) { info = look; });
}

void User::PlaceAndroid() {
  android_.reset();
  const std::optional<game::android::ShownAndroid> shown =
      game::android::FindShownAndroid(*character_data_);
  if (!shown) {
    const game::item::ItemSlotEquip* worn =
        game::android::FindWornAndroid(*character_data_);
    if (worn != nullptr &&
        !game::android::NeedsMachineHeart(*character_data_)) {
      util::LogError("[Android] {} item {} names no Etc.wz/Android template",
                     character_id_, worn->base.item_id);
    }
    return;
  }
  if (!EnsureAndroidLook(*shown)) {
    return;
  }
  game::companion::Companion place{
      .x = position_.x,
      .y = position_.y,
      .foothold = position_.foothold,
      .move_action = static_cast<uint8_t>(
          game::constants::kCompanionStandAction | (position_.move_action & 1)),
      .npc_template_id = 0};
  // CAndroid::OnCreated 0x4D3B70 looks the foothold up, a spawn has none
  if (field_ != nullptr) {
    if (const auto floor = game::field::GetSpawnFloor(field_->field_template(),
                                                      place.x, place.y)) {
      place.foothold = static_cast<uint16_t>(floor->foothold);
      place.y = static_cast<int16_t>(floor->y);
    }
  }
  android_ = game::android::Android{.item_sn = shown->item_sn,
                                    .place = place,
                                    .last_emotion = {},
                                    .last_action = {}};
}

void User::OnAndroidEnteredField(const bool session_start) {
  if (field_ == nullptr) {
    return;
  }
  if (const std::optional<net::OutPacket> created = AndroidEnterFieldPacket()) {
    field_->user_pool().Broadcast(*created);
    if (session_start) {
      PlayAndroidAction(game::constants::AndroidActionSet::kHello);
    }
    return;
  }
  if (session_start && game::android::NeedsMachineHeart(*character_data_)) {
    socket_->SendPacket(net::packets::message::AndroidMachineHeartAlert());
  }
}

std::optional<net::OutPacket> User::AndroidEnterFieldPacket() const {
  if (!android_) {
    return std::nullopt;
  }
  const std::optional<game::android::ShownAndroid> shown =
      game::android::FindShownAndroid(*character_data_);
  if (!shown || shown->item_sn != android_->item_sn) {
    return std::nullopt;
  }
  return net::packets::android::AndroidEnterField(
      character_id_, shown->android_template->template_id, android_->place,
      shown->equip->android, game::android::GetCostumeIds(*character_data_));
}

void User::SyncAndroid(const bool android_slots, const bool costume_slots) {
  if (field_ == nullptr || (!android_slots && !costume_slots)) {
    return;
  }
  const std::optional<game::android::ShownAndroid> shown =
      game::android::FindShownAndroid(*character_data_);
  const game::field::UserPool& users = field_->user_pool();
  if (!shown) {
    const bool was_shown = android_.has_value();
    android_.reset();
    if (was_shown) {
      users.Broadcast(net::packets::android::AndroidLeaveField(character_id_));
    }
    if (android_slots && game::android::NeedsMachineHeart(*character_data_)) {
      socket_->SendPacket(net::packets::message::AndroidMachineHeartAlert());
    }
    return;
  }
  if (android_ && android_->item_sn == shown->item_sn) {
    if (costume_slots) {
      users.Broadcast(
          net::packets::android::AndroidModifiedItems(
              character_id_, game::android::GetCostumeIds(*character_data_),
              std::nullopt),
          this);
      socket_->SendPacket(net::packets::android::AndroidModifiedItems(
          character_id_, game::android::GetCostumeIds(*character_data_),
          false));
    }
    return;
  }
  const bool appeared = !android_.has_value();
  if (appeared) {
    PlaceAndroid();
  } else if (!EnsureAndroidLook(*shown)) {
    android_.reset();
  } else if (android_) {
    android_->item_sn = shown->item_sn;
  }
  if (const std::optional<net::OutPacket> created = AndroidEnterFieldPacket()) {
    users.Broadcast(*created);
    if (appeared) {
      PlayAndroidAction(game::constants::AndroidActionSet::kHello);
    }
  }
}

void User::MoveAndroid(const int16_t x, const int16_t y,
                       const uint16_t foothold, const uint8_t move_action) {
  if (!android_) {
    return;
  }
  android_->place.x = x;
  android_->place.y = y;
  android_->place.foothold = foothold;
  android_->place.move_action = move_action;
}

void User::OnAndroidEmotion(const int32_t emotion,
                            const std::chrono::steady_clock::time_point now) {
  if (!android_ || field_ == nullptr || emotion < 0 ||
      emotion > game::constants::kMaxAndroidEmotion ||
      now - android_->last_emotion <
          game::constants::kAndroidEmotionMinInterval) {
    util::LogDebug("[Android] {} CP 116 emotion {} dropped", character_id_,
                   emotion);
    return;
  }
  android_->last_emotion = now;
  field_->user_pool().BroadcastCoalesced(
      net::packets::android::AndroidEmotion(
          character_id_, emotion,
          game::constants::kAndroidEmotionDefaultDuration),
      this);
}

void User::OnAndroidActionSet(const uint8_t action, const uint8_t random,
                              const std::chrono::steady_clock::time_point now) {
  using game::constants::AndroidActionSet;
  if (!android_ || field_ == nullptr ||
      action != std::to_underlying(AndroidActionSet::kAlert) ||
      random >= game::constants::kAndroidActionRandomRange ||
      now - android_->last_action <
          game::constants::kAndroidActionMinInterval) {
    util::LogDebug("[Android] {} CP 517 action {} dropped", character_id_,
                   action);
    return;
  }
  android_->last_action = now;
  field_->user_pool().BroadcastCoalesced(
      net::packets::android::AndroidActionSet(character_id_,
                                              AndroidActionSet::kAlert, random),
      this);
}

void User::PlayAndroidAction(const game::constants::AndroidActionSet action) {
  util::Rng* rng = field_ != nullptr ? field_->rng() : nullptr;
  if (!android_ || rng == nullptr) {
    return;
  }
  const auto random = static_cast<uint8_t>(
      rng->NextInt(0, game::constants::kAndroidActionRandomRange - 1));
  field_->user_pool().Broadcast(
      net::packets::android::AndroidActionSet(character_id_, action, random));
}

void User::OnSelectAndroid(
    const uint32_t owner_id, const uint32_t template_id,
    const std::shared_ptr<const game::shop::ShopInfo>& shops) {
  const std::optional<game::android::ShownAndroid> shown =
      android_ ? game::android::FindShownAndroid(*character_data_)
               : std::nullopt;
  const game::shop::NpcShop* shop =
      shops != nullptr ? shops->GetShop(game::constants::kAndroidShopId)
                       : nullptr;
  const bool shop_template =
      shown && std::ranges::contains(game::constants::kAndroidShopTemplates,
                                     shown->android_template->template_id);
  if (owner_id != character_id_ || !shop_template ||
      shown->android_template->template_id != template_id || shop == nullptr ||
      IsDoing(UserActivity::kConversation) ||
      !OpenShop(shops, *shop, shop->default_npc(), std::nullopt)) {
    util::LogDebug("[Android] {} CP 448 owner {} template {} refused",
                   character_id_, owner_id, template_id);
  }
}

void User::BroadcastAndroidLook(const bool unlock) {
  const game::item::ItemSlotEquip* worn =
      game::android::FindWornAndroid(*character_data_);
  if (worn == nullptr || field_ == nullptr || !android_) {
    return;
  }
  field_->user_pool().Broadcast(net::packets::android::AndroidModifiedLook(
                                    character_id_, worn->android, std::nullopt),
                                this);
  socket_->SendPacket(net::packets::android::AndroidModifiedLook(
      character_id_, worn->android, unlock));
}

void User::OnAndroidRename(const int16_t position, const int32_t item_id,
                           const int64_t serial, const std::string_view name) {
  const game::item::ItemSlotEquip* worn =
      game::android::FindWornAndroid(*character_data_);
  auto change =
      game::inventory::PlanUse(*character_data_, InventoryType::kCash, position,
                               item_id, 1, util::NowUnixMillis());
  if (!android_ || worn == nullptr || worn->sn != serial ||
      worn->sn != android_->item_sn ||
      !game::android::IsAndroidNameItem(item_id) || !change ||
      !game::android::IsAndroidName(name, worn->android)) {
    util::LogDebug("[Android] {} rename to {} refused", character_id_, name);
    ApplyInventoryChange({}, false);
    return;
  }
  if (!EditAndroidLook([name](game::android::AndroidInfo& look) {
        look.name = std::string(name);
      })) {
    ApplyInventoryChange({}, false);
    return;
  }
  ApplyInventoryChange(*change, false);
  BroadcastAndroidLook(true);
}

void User::OnConsumeHairItemUse(const int16_t position, const int32_t item_id,
                                const bool dress_up, const bool android,
                                const bool zero_beta) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[Android] {} CP 292 item {} refused: {}", character_id_,
                   item_id, reason);
    socket_->SendPacket(net::packets::wvs_context::SetExclRequestSent());
  };
  if (!android) {
    refuse("character hair coupons are not handled");
    return;
  }
  const game::item::ItemSlotEquip* worn =
      game::android::FindWornAndroid(*character_data_);
  const std::optional<game::android::ShownAndroid> shown =
      android_ ? game::android::FindShownAndroid(*character_data_)
               : std::nullopt;
  const wz::ItemTemplate* coupon = wz::ItemInfo::Get().GetItem(item_id);
  if (dress_up || zero_beta ||
      !game::android::IsAndroidHairCouponItem(item_id) || coupon == nullptr ||
      !shown || worn == nullptr ||
      shown->android_template->gender !=
          game::android::GetHairCouponGender(item_id)) {
    refuse("not an android hair coupon for the shown android");
    return;
  }
  using game::constants::kAndroidHairColorDivisor;
  const int32_t current = worn->android.HairId();
  const int32_t hair = coupon->spec_cosmetic() / kAndroidHairColorDivisor *
                           kAndroidHairColorDivisor +
                       current % kAndroidHairColorDivisor;
  game::android::AndroidInfo look = worn->android;
  auto change =
      game::inventory::PlanUse(*character_data_, InventoryType::kConsume,
                               position, item_id, 1, util::NowUnixMillis());
  if (hair == current || !change ||
      !game::android::SetAndroidLook(look, game::character::LookKind::kHair,
                                     hair)) {
    refuse("no new hair");
    return;
  }
  static_cast<void>(EditAndroidLook(
      [&look](game::android::AndroidInfo& info) { info = look; }));
  ApplyInventoryChange(*change, true);
  BroadcastAndroidLook(false);
}

void User::OnBeautyAlbumRefreshRequest() {
  socket_->SendPacket(
      net::packets::user::BeautyAlbumRefreshResponse(*character_data_));
}

void User::OnBeautyAlbumChangeRequest(const int32_t slot,
                                      const bool normal_look) {
  using game::character::BeautyAlbumKind;
  using net::packets::user::BeautyAlbumResult;
  const auto refuse = [&](const std::string_view reason) {
    util::LogInfo("[BeautyAlbum] {} change to slot {} refused: {}",
                  character_id_, slot, reason);
    socket_->SendPacket(net::packets::user::BeautyAlbumChangeResponse(
        BeautyAlbumResult::kFailed));
  };
  const std::optional<BeautyAlbumKind> kind =
      game::character::BeautyAlbumKindOfSlot(slot);
  const game::character::BeautyAlbumSlot* saved =
      game::character::FindBeautyAlbumSlot(character_data_->records(), slot);
  if (!kind || saved == nullptr) {
    refuse("no saved look");
    return;
  }
  if (!normal_look) {
    refuse("dress-up and beta looks are not handled");
    return;
  }
  if (game::character::BeautyAlbumSlotIndex(slot) >=
      game::character::BeautyAlbumSlotCount(character_data_->ex(), *kind)) {
    refuse("locked slot");
    return;
  }
  const game::character::LookKind look_kind =
      *kind == BeautyAlbumKind::kHair ? game::character::LookKind::kHair
                                      : game::character::LookKind::kFace;
  if (!game::character::IsValidLook(look_kind, saved->look)) {
    refuse("no Character.wz image");
    return;
  }
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (game::character::IsSameBeautyAlbumLook(
          game::character::WornBeautyAlbumLook(stat, *kind, slot), *saved,
          *kind)) {
    refuse("already worn");
    return;
  }
  if (!CanIncMoney(-game::character::kBeautyAlbumChangePrice)) {
    refuse("not enough mesos");
    return;
  }
  uint64_t flags = cs::kMoney;
  if (*kind == BeautyAlbumKind::kHair) {
    stat.hair = saved->look;
    stat.mix_base_hair_color = saved->mix_base_hair_color;
    stat.mix_add_hair_color = saved->mix_add_hair_color;
    stat.mix_hair_base_prob = saved->mix_hair_base_prob;
    flags |= cs::kHair;
  } else {
    stat.face = saved->look;
    flags |= cs::kFace;
  }
  stat.money -= game::character::kBeautyAlbumChangePrice;
  MarkDirty();
  SendStatChanged(flags);
  BroadcastAvatarModified();
  socket_->SendPacket(net::packets::user::BeautyAlbumChangeResponse(
      BeautyAlbumResult::kSuccess));
  util::LogInfo(
      "[BeautyAlbum] {} wore slot {} look {}", character_id_, slot,
      look_kind == game::character::LookKind::kHair ? stat.hair : stat.face);
}

void User::OnBeautyAlbumSaveRequest(const int32_t slot, const int32_t kind_id,
                                    const bool normal_look) {
  using game::character::BeautyAlbumKind;
  using game::character::BeautyAlbumSlot;
  const auto refuse = [&](const std::string_view reason) {
    util::LogInfo("[BeautyAlbum] {} save into slot {} refused: {}",
                  character_id_, slot, reason);
    socket_->SendPacket(net::packets::user::BeautyAlbumSaveFailed());
  };
  const std::optional<BeautyAlbumKind> kind =
      game::character::BeautyAlbumKindOfSlot(slot);
  if (!kind || std::to_underlying(*kind) != kind_id) {
    refuse("the kind does not match the slot");
    return;
  }
  if (!normal_look) {
    refuse("dress-up and beta looks are not handled");
    return;
  }
  if (game::character::BeautyAlbumSlotIndex(slot) >=
      game::character::BeautyAlbumSlotCount(character_data_->ex(), *kind)) {
    refuse("locked slot");
    return;
  }
  std::vector<BeautyAlbumSlot>& slots =
      character_data_->mutable_records().beauty_album_slots;
  if (game::character::FindBeautyAlbumSlot(character_data_->records(), slot) !=
      nullptr) {
    refuse("slot in use");
    return;
  }
  const BeautyAlbumSlot worn = game::character::WornBeautyAlbumLook(
      character_data_->character_stat(), *kind, slot);
  const bool already_saved =
      std::ranges::any_of(slots, [&](const BeautyAlbumSlot& saved) {
        return saved.look != 0 &&
               game::character::BeautyAlbumKindOfSlot(saved.slot) == kind &&
               game::character::IsSameBeautyAlbumLook(saved, worn, *kind);
      });
  if (already_saved) {
    refuse("the look is already saved");
    return;
  }
  std::erase_if(slots, [slot](const BeautyAlbumSlot& saved) {
    return saved.slot == slot;
  });
  slots.push_back(worn);
  MarkDirty();
  socket_->SendPacket(net::packets::user::BeautyAlbumSaveResponse(worn, *kind));
  util::LogInfo("[BeautyAlbum] {} saved look {} into slot {}", character_id_,
                worn.look, slot);
}

void User::OnBeautyAlbumDeleteRequest(const int32_t slot) {
  using game::character::BeautyAlbumKind;
  using game::character::BeautyAlbumSlot;
  const std::optional<BeautyAlbumKind> kind =
      game::character::BeautyAlbumKindOfSlot(slot);
  if (!kind || game::character::FindBeautyAlbumSlot(character_data_->records(),
                                                    slot) == nullptr) {
    util::LogInfo("[BeautyAlbum] {} delete of slot {} refused: empty slot",
                  character_id_, slot);
    socket_->SendPacket(net::packets::user::BeautyAlbumSaveFailed());
    return;
  }
  std::erase_if(
      character_data_->mutable_records().beauty_album_slots,
      [slot](const BeautyAlbumSlot& saved) { return saved.slot == slot; });
  MarkDirty();
  socket_->SendPacket(net::packets::user::BeautyAlbumSaveResponse(
      BeautyAlbumSlot{.slot = slot}, *kind));
  util::LogInfo("[BeautyAlbum] {} emptied slot {}", character_id_, slot);
}

void User::OnBeautyAlbumSlotCouponUse(const int16_t position,
                                      const int32_t item_id) {
  using game::character::BeautyAlbumKind;
  const auto refuse = [&](const std::string_view reason) {
    util::LogInfo("[BeautyAlbum] {} slot coupon {} at {} refused: {}",
                  character_id_, item_id, position, reason);
    socket_->SendPacket(net::packets::user::BeautyAlbumExtendFailed());
  };
  const std::optional<BeautyAlbumKind> kind =
      game::character::BeautyAlbumSlotCouponKind(item_id);
  const game::item::ItemSlot* coupon =
      character_data_->GetItem(InventoryType::kCash, position);
  if (!kind || coupon == nullptr ||
      game::item::Base(*coupon).item_id != item_id) {
    refuse("no coupon at the position");
    return;
  }
  const int32_t count =
      game::character::BeautyAlbumSlotCount(character_data_->ex(), *kind);
  if (count + game::character::kBeautyAlbumSlotsPerCoupon >
      game::constants::kBeautyAlbumMaxSlotCount) {
    refuse("every slot is unlocked");
    return;
  }
  game::inventory::PlanBuilder builder(*character_data_);
  builder.RemoveAt(InventoryType::kCash, position, item_id, 1);
  const auto change = builder.Finish(available_item_sns());
  if (!change) {
    refuse("the coupon cannot be taken");
    return;
  }
  ApplyInventoryChange(*change, false);
  game::character::CharacterDataEx& ex = character_data_->mutable_ex();
  int32_t& extend = *kind == BeautyAlbumKind::kHair
                        ? ex.beauty_album_hair_slot_extend
                        : ex.beauty_album_face_slot_extend;
  extend += game::character::kBeautyAlbumSlotsPerCoupon;
  MarkDirty();
  const int32_t unlocked = game::character::BeautyAlbumSlotCount(ex, *kind);
  socket_->SendPacket(
      net::packets::user::BeautyAlbumExtendResponse(*kind, unlocked));
  util::LogInfo("[BeautyAlbum] {} coupon {} unlocked slot {} of {}",
                character_id_, item_id, unlocked,
                game::constants::kBeautyAlbumMaxSlotCount);
}

bool User::SetAndroidLook(const int32_t id) {
  const std::optional<game::android::ShownAndroid> shown =
      android_ ? game::android::FindShownAndroid(*character_data_)
               : std::nullopt;
  if (!shown || shown->item_sn != android_->item_sn) {
    return false;
  }
  const game::character::LookKind kind = game::character::LookKindOf(id);
  game::android::AndroidInfo look = shown->equip->android;
  if (!game::android::IsTemplateLook(*shown->android_template, kind, id) ||
      !game::android::SetAndroidLook(look, kind, id) ||
      !EditAndroidLook(
          [&look](game::android::AndroidInfo& info) { info = look; })) {
    return false;
  }
  BroadcastAndroidLook(false);
  return true;
}

void User::PlaceFamiliar(const std::chrono::steady_clock::time_point now) {
  if (familiar_) {
    familiar_->x = position_.x;
    familiar_->y = position_.y;
    familiar_->foothold = position_.foothold;
    familiar_->move_action = position_.move_action;
    familiar_->passive.buffs_pending = true;
  } else {
    RestoreCarriedFamiliar(now);
  }
  if (!familiar_ || field_ == nullptr) {
    return;
  }
  // 0x73CDEC resolves the foothold. A spawn position has none
  if (const auto floor = game::field::GetSpawnFloor(
          field_->field_template(), familiar_->x, familiar_->y)) {
    familiar_->foothold = static_cast<uint16_t>(floor->foothold);
    familiar_->y = static_cast<int16_t>(floor->y);
    familiar_->move_action = static_cast<uint8_t>(
        game::constants::kFamiliarStandAction | (familiar_->move_action & 1));
  }
}

void User::RestoreCarriedFamiliar(
    const std::chrono::steady_clock::time_point now) {
  const uint32_t carried = std::exchange(carried_familiar_id_, 0);
  const game::character::FamiliarRecord* record =
      carried != 0 ? FindFamiliarRecord(carried) : nullptr;
  if (record != nullptr &&
      wz::FamiliarInfo::Get().GetFamiliar(static_cast<int32_t>(carried)) !=
          nullptr &&
      !game::familiar::IsFamiliarExpired(*record, util::NowUnixMillis()) &&
      record->fatigue < game::familiar::GetFamiliarTotalVitality(*record)) {
    familiar_ = MakeFamiliar(carried, position_, now);
  }
}

void User::OnFamiliarEnteredField() {
  if (!familiar_) {
    return;
  }
  const game::character::FamiliarRecord* record =
      FindFamiliarRecord(familiar_->familiar_id);
  if (record == nullptr) {
    familiar_.reset();
    return;
  }
  socket_->SendPacket(net::packets::familiar::FamiliarTransferField(
      character_id_, *familiar_, *record));
  const int32_t passive_item = SummonedPassiveItem(*familiar_);
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(passive_item);
  if (item != nullptr && field_ != nullptr &&
      !game::item::GetFamiliarPassiveEffect(*item).buff.AllowsField(
          field_->field_id())) {
    ResetTemporaryStat(-passive_item);
  }
}

uint32_t User::TakeFamiliarForMigration() {
  if (!familiar_) {
    return 0;
  }
  const uint32_t familiar_id = familiar_->familiar_id;
  ResetTemporaryStat(-SummonedPassiveItem(*familiar_));
  familiar_.reset();
  return familiar_id;
}

namespace {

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

const game::inventory::InventoryItem* User::FindPetItem(
    const int64_t cash_item_sn) const {
  const game::inventory::InventoryItem* found = nullptr;
  if (cash_item_sn == 0) {
    return nullptr;
  }
  character_data_->inventory(InventoryType::kCash)
      .ForEachItem([&](const game::inventory::InventoryItem& slot) {
        if (found == nullptr && slot.position > 0 &&
            std::holds_alternative<game::item::ItemSlotPet>(slot.item) &&
            game::item::Base(slot.item).cash_item_sn == cash_item_sn) {
          found = &slot;
        }
      });
  return found;
}

game::pet::Pet* User::FindPet(const uint32_t slot) {
  if (slot >= pets_.size()) {
    return nullptr;
  }
  std::optional<game::pet::Pet>& pet = pets_[slot];
  return pet ? &*pet : nullptr;
}

const game::item::ItemSlotPet* User::FindOutPetItem(const uint32_t slot) {
  const game::pet::Pet* pet = FindPet(slot);
  return pet != nullptr ? PetOf(FindPetItem(pet->cash_item_sn)) : nullptr;
}

template <typename Edit>
std::optional<int16_t> User::EditPetItem(const int64_t cash_item_sn,
                                         const Edit& edit) {
  const game::inventory::InventoryItem* found = FindPetItem(cash_item_sn);
  if (found == nullptr) {
    return std::nullopt;
  }
  game::inventory::InventoryItem updated = *found;
  const int16_t position = updated.position;
  edit(std::get<game::item::ItemSlotPet>(updated.item));
  character_data_->mutable_inventory(InventoryType::kCash)
      .Put(std::move(updated));
  MarkDirty();
  return position;
}

void User::LeavePet(const uint8_t slot, const PetLeaveReason reason) {
  const std::optional<game::pet::Pet> leaving = pets_[slot];
  if (!leaving) {
    return;
  }
  const game::pet::Pet& pet = *leaving;
  pets_[slot].reset();
  static_cast<void>(EditPetItem(
      pet.cash_item_sn,
      [](game::item::ItemSlotPet& item) { item.active_state = 0; }));
  if (field_ != nullptr) {
    field_->user_pool().Broadcast(
        net::packets::pet::PetDeactivated(character_id_, slot, reason));
  }
}

void User::SendPetEffect(const uint8_t slot, const PetEffect effect) {
  socket_->SendPacket(net::packets::user::UserEffectLocalPet(effect, slot));
  if (field_ != nullptr) {
    field_->user_pool().Broadcast(
        net::packets::user::UserEffectRemotePet(character_id_, effect, slot),
        this);
  }
}

bool User::GivePetTameness(game::item::ItemSlotPet& item,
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

void User::OnActivatePetRequest(const int16_t position) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Pet] {} CP 236 at {} refused: {}", character_id_, position,
                   why);
    ApplyInventoryChange({}, true);
  };
  const game::inventory::InventoryItem* slot =
      character_data_->inventory(InventoryType::kCash).Find(position);
  const game::item::ItemSlotPet* item = PetOf(slot);
  if (item == nullptr || field_ == nullptr) {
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
    ApplyInventoryChange(change, true);
    return;
  }
  if ((static_cast<uint32_t>(field_->field_template().field_limit()) &
       game::constants::kFieldOptPetLimit) != 0) {
    refuse("field limit");
    return;
  }
  const game::pet::PetLife life =
      game::pet::GetPetLife(*item, util::NowUnixMillis());
  if (life == game::pet::PetLife::kExpired) {
    static_cast<void>(EditPetItem(
        sn, [](game::item::ItemSlotPet& pet) { pet.date_dead = 0; }));
    game::inventory::InventoryChange change;
    static_cast<void>(change.Push(PetResend(position)));
    ApplyInventoryChange(change, true);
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
  field_->user_pool().Broadcast(
      net::packets::pet::PetActivated(character_id_, *pet, *out));
  game::inventory::InventoryChange change;
  static_cast<void>(change.Push(PetResend(*placed)));
  ApplyInventoryChange(change, true);
  if (const game::item::ItemSlotPet* sent = FindOutPetItem(index);
      sent != nullptr && sent->exception_count != 0) {
    socket_->SendPacket(
        net::packets::pet::PetLoadExceptionList(character_id_, index, *sent));
  }
}

game::pet::Pet User::MakePet(const int64_t cash_item_sn,
                             const uint8_t slot) const {
  game::pet::Pet pet;
  pet.cash_item_sn = cash_item_sn;
  pet.slot = slot;
  pet.x = position_.x;
  pet.y = position_.y;
  pet.foothold = position_.foothold;
  pet.move_action = position_.move_action;
  if (field_ == nullptr) {
    return pet;
  }
  if (const auto floor =
          game::field::GetSpawnFloor(field_->field_template(), pet.x, pet.y)) {
    pet.foothold = static_cast<uint16_t>(floor->foothold);
    pet.y = static_cast<int16_t>(floor->y);
    pet.move_action = static_cast<uint8_t>(game::constants::kPetStandAction |
                                           (pet.move_action & 1));
  }
  return pet;
}

void User::PlacePets() {
  const game::pet::PetSlots previous = pets_;
  pets_ = {};
  pet_resend_count_ = 0;
  if (field_ == nullptr) {
    return;
  }
  const bool allowed =
      (static_cast<uint32_t>(field_->field_template().field_limit()) &
       game::constants::kFieldOptPetLimit) == 0;
  const game::inventory::Inventory& cash =
      character_data_->inventory(InventoryType::kCash);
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

void User::OnPetsEnteredField() {
  if (pet_resend_count_ != 0) {
    game::inventory::InventoryChange change;
    for (const int16_t position :
         std::span(pet_resends_).first(pet_resend_count_)) {
      static_cast<void>(change.Push(PetResend(position)));
    }
    pet_resend_count_ = 0;
    ApplyInventoryChange(change, false);
  }
  for (const std::optional<game::pet::Pet>& pet : pets_) {
    if (!pet) {
      continue;
    }
    const game::item::ItemSlotPet* item = FindOutPetItem(pet->slot);
    if (item == nullptr) {
      continue;
    }
    socket_->SendPacket(
        net::packets::pet::PetActivated(character_id_, *pet, *item));
    if (item->exception_count != 0) {
      socket_->SendPacket(net::packets::pet::PetLoadExceptionList(
          character_id_, pet->slot, *item));
    }
  }
  if (field_ == nullptr ||
      (static_cast<uint32_t>(field_->field_template().field_limit()) &
       game::constants::kFieldOptPetLimit) == 0) {
    return;
  }
  for (size_t index = 0; index < pets_.size(); ++index) {
    const auto slot = static_cast<uint8_t>(index);
    if (game::inventory::FindActivePet(*character_data_, slot) != nullptr) {
      socket_->SendPacket(net::packets::pet::PetDeactivated(
          character_id_, slot, PetLeaveReason::kNotAllowed));
      return;
    }
  }
}

game::anti_macro::AntiMacroStartResult User::StartAntiMacro(
    const game::anti_macro::AntiMacroType type, const uint32_t requester_id,
    const game::anti_macro::AntiMacroGate gate,
    const std::chrono::steady_clock::time_point now) {
  using game::anti_macro::AntiMacroStartResult;
  if (anti_macro_.active()) {
    return AntiMacroStartResult::kAlreadyOpen;
  }
  if (!in_field()) {
    return AntiMacroStartResult::kNotInField;
  }
  if (gate == game::anti_macro::AntiMacroGate::kChecked) {
    const int64_t last_at = character_data_->ex().anti_macro_last_at;
    const int64_t cooldown =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            game::constants::kAntiMacroCooldown)
            .count();
    if (last_at != 0 && util::NowUnixMillis() - last_at < cooldown) {
      return AntiMacroStartResult::kCooldown;
    }
    if ((static_cast<uint32_t>(field_->field_template().field_limit()) &
         static_cast<uint32_t>(game::constants::kFieldOptAntiMacroLimit)) !=
        0) {
      return AntiMacroStartResult::kFieldLimit;
    }
    if (Busy({UserActivity::kConversation, UserActivity::kShop,
              UserActivity::kTrunk, UserActivity::kMiniRoom,
              UserActivity::kDirectionMode,
              UserActivity::kInGameDirectionMode})) {
      return AntiMacroStartResult::kBusy;
    }
  }
  anti_macro_.Begin(type, requester_id, now,
                    game::anti_macro::QuestionRandom());
  if (!SendAntiMacroQuestion()) {
    static_cast<void>(anti_macro_.End());
    return AntiMacroStartResult::kRenderFailed;
  }
  util::LogInfo("[AntiMacro] start character={} type={} requester={}",
                character_id_, std::to_underlying(type), requester_id);
  return AntiMacroStartResult::kStarted;
}

bool User::SendAntiMacroQuestion() {
  const std::optional<game::anti_macro::AntiMacroQuestion>& question =
      anti_macro_.question();
  if (!question) {
    return false;
  }
  std::vector<uint8_t> jpeg;
  if (!game::anti_macro::RenderQuestion(
          question->answer.view(), game::anti_macro::QuestionRandom(), jpeg)) {
    util::LogError("[AntiMacro] character={} picture render failed",
                   character_id_);
    return false;
  }
  socket_->SendPacket(
      net::packets::wvs_context::AntiMacroQuestion(*question, jpeg));
  return true;
}

void User::AnswerAntiMacro(const std::string_view text,
                           const std::chrono::steady_clock::time_point now) {
  using game::anti_macro::AntiMacroAnswerResult;
  if (!anti_macro_.active()) {
    util::LogDebug("[AntiMacro] {} answer with no open test dropped",
                   character_id_);
    return;
  }
  switch (anti_macro_.Answer(text, now, game::anti_macro::QuestionRandom())) {
    case AntiMacroAnswerResult::kPass:
      EndAntiMacro(game::anti_macro::AntiMacroEnd::kPass);
      return;
    case AntiMacroAnswerResult::kSecondChance:
      if (!SendAntiMacroQuestion()) {
        EndAntiMacro(game::anti_macro::AntiMacroEnd::kCancel);
      }
      return;
    case AntiMacroAnswerResult::kFail:
      EndAntiMacro(game::anti_macro::AntiMacroEnd::kWrong);
      return;
    case AntiMacroAnswerResult::kTimeout:
      UpdateAntiMacro(now);
      return;
  }
}

void User::RefreshAntiMacro() {
  if (!anti_macro_.Refresh(game::anti_macro::QuestionRandom())) {
    util::LogDebug("[AntiMacro] {} refresh dropped: no test or none left",
                   character_id_);
    return;
  }
  if (!SendAntiMacroQuestion()) {
    EndAntiMacro(game::anti_macro::AntiMacroEnd::kCancel);
  }
}

bool User::CancelAntiMacro() {
  if (!anti_macro_.active()) {
    return false;
  }
  EndAntiMacro(game::anti_macro::AntiMacroEnd::kCancel);
  return true;
}

void User::UpdateTheSeed(const std::chrono::steady_clock::time_point now) {
  game::field::UpdateTheSeedClock(*this, now);
}

void User::UpdateAntiMacro(const std::chrono::steady_clock::time_point now) {
  if (!anti_macro_.Expired(now)) {
    return;
  }
  EndAntiMacro(game::anti_macro::AntiMacroEnd::kTimeout);
  if (game::constants::kAntiMacroDisconnectOnTimeout) {
    socket_->Close();
  }
}

void User::ResendAdminAntiMacro(
    const std::chrono::steady_clock::time_point now) {
  if (anti_macro_.ResendAdmin(now, game::anti_macro::QuestionRandom()) &&
      !SendAntiMacroQuestion()) {
    EndAntiMacro(game::anti_macro::AntiMacroEnd::kCancel);
  }
}

void User::EvadeAntiMacro() {
  if (anti_macro_.active()) {
    EndAntiMacro(game::anti_macro::AntiMacroEnd::kEvade);
  }
}

void User::DropAntiMacro() {
  if (const std::optional<game::anti_macro::AntiMacroQuestion> dropped =
          anti_macro_.End()) {
    util::LogInfo("[AntiMacro] dropped character={} type={}", character_id_,
                  std::to_underlying(dropped->type));
  }
}

void User::EndAntiMacro(const game::anti_macro::AntiMacroEnd end) {
  using game::anti_macro::AntiMacroEnd;
  using net::packets::wvs_context::AntiMacroResultType;
  const std::optional<game::anti_macro::AntiMacroQuestion> ended =
      anti_macro_.End();
  if (!ended) {
    return;
  }
  game::character::CharacterDataEx& ex = character_data_->mutable_ex();
  const bool counted = end != AntiMacroEnd::kCancel;
  const bool passed =
      end == AntiMacroEnd::kPass || end == AntiMacroEnd::kCancel;
  if (counted) {
    if (passed) {
      ++ex.anti_macro_pass_count;
    } else {
      ++ex.anti_macro_fail_count;
    }
    ex.anti_macro_last_at = util::NowUnixMillis();
    MarkDirty();
  }
  if (end != AntiMacroEnd::kEvade) {
    socket_->SendPacket(net::packets::wvs_context::AntiMacroEnd(
        passed ? AntiMacroResultType::kResSuccess
               : AntiMacroResultType::kResFail,
        ended->type));
  }
  const std::string_view reason = game::anti_macro::AntiMacroEndName(end);
  const std::string& name = character_data_->character_stat().character_name;
  if (passed) {
    util::LogInfo("[AntiMacro] {} character={} name={} passes={}", reason,
                  character_id_, name, ex.anti_macro_pass_count);
  } else {
    util::LogWarn("[AntiMacro] fail character={} name={} reason={} fails={}",
                  character_id_, name, reason, ex.anti_macro_fail_count);
  }
  if (ended->requester_id != 0 && world_notifier_ != nullptr) {
    world_notifier_->OnAntiMacroEnded(*this, ended->requester_id, end);
  }
}

void User::CountAntiMacroKills(const int32_t count) {
  const int32_t auto_kills = server::GetServerSettings().anti_macro_auto_kills;
  if (auto_kills <= 0 || anti_macro_.active()) {
    return;
  }
  if (anti_macro_kills_left_ <= 0) {
    anti_macro_kills_left_ =
        game::anti_macro::QuestionRandom().NextInt(auto_kills, auto_kills * 2);
  }
  anti_macro_kills_left_ -= count;
  if (anti_macro_kills_left_ > 0) {
    return;
  }
  static_cast<void>(
      StartAntiMacro(game::anti_macro::AntiMacroType::kAutoRequest, 0,
                     game::anti_macro::AntiMacroGate::kChecked,
                     std::chrono::steady_clock::now()));
}

void User::UpdatePets(const std::chrono::steady_clock::time_point now) {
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
      socket_->SendPacket(net::packets::user::UserChatMsg(
          net::packets::user::ChatLogType::kSystem,
          std::format("{} returned home due to hunger.", name)));
    }
  }
  if (!change.empty()) {
    ApplyInventoryChange(change, false);
  }
}

bool User::FeedPet(const uint8_t slot, const InventoryType tab,
                   const int16_t position, const int32_t food_item_id,
                   const bool excl_request_sent) {
  namespace constants = game::constants;
  const game::item::ItemSlotPet* item = FindOutPetItem(slot);
  const wz::PetFood* food = wz::PetInfo::Get().GetFood(food_item_id);
  auto change = game::inventory::PlanUse(
      *character_data_, tab, position, food_item_id, 1, util::NowUnixMillis());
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
  ApplyInventoryChange(*change, excl_request_sent);
  if (leveled) {
    SendPetEffect(slot, PetEffect::kLevelUp);
  }
  return true;
}

void User::OnPetFoodItemUseRequest(const std::optional<uint32_t> pet_index,
                                   const int16_t position,
                                   const int32_t item_id) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Pet] {} food {} at {} refused: {}", character_id_, item_id,
                   position, why);
    ApplyInventoryChange({}, true);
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
    slot = game::pet::FindProperPetToEatFood(*character_data_, pets_,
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
  field_->user_pool().Broadcast(
      net::packets::pet::PetFoodResult(character_id_, *slot, true, item_id));
}

void User::OnCashPetFoodUse(const int16_t position, const int32_t item_id) {
  const std::optional<uint8_t> slot =
      game::pet::FindProperPetToEatFood(*character_data_, pets_, item_id);
  if (!slot ||
      !FeedPet(*slot, InventoryType::kCash, position, item_id, false)) {
    socket_->SendPacket(net::packets::pet::CashPetFoodFailed());
    ApplyInventoryChange({}, false);
    return;
  }
  socket_->SendPacket(net::packets::pet::CashPetFoodSuccess(*slot));
}

void User::OnRewardBoxCashItemUse(const int16_t position,
                                  const int32_t item_id) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[Item] {} reward box {} at {} refused: {}", character_id_,
                   item_id, position, reason);
    ApplyInventoryChange({}, true);
  };
  const game::item::ItemSlot* box =
      character_data_->GetItem(InventoryType::kCash, position);
  if (box == nullptr || game::item::Base(*box).item_id != item_id) {
    refuse("no box at the position");
    return;
  }
  if (field_ == nullptr) {
    refuse("not in a field");
    return;
  }
  const wz::ItemReward* reward = game::item::RollItemReward(
      wz::ItemInfo::Get().GetItemRewards(item_id), *field_->rng());
  if (reward == nullptr) {
    refuse("no reward lines");
    return;
  }
  const int64_t now = util::NowUnixMillis();
  game::inventory::PlanBuilder builder(*character_data_);
  builder.RemoveAt(InventoryType::kCash, position, item_id, 1);
  builder.Add(reward->item_id, reward->count,
              reward->period > 0
                  ? now + (std::chrono::milliseconds(
                               std::chrono::minutes(reward->period)))
                              .count()
                  : 0);
  const auto change = builder.Finish(available_item_sns());
  if (!change) {
    if (change.error() == game::inventory::InventoryError::kInventoryFull) {
      socket_->SendPacket(net::packets::message::DropPickUpRefused(
          net::packets::message::DropPickUpMessageType::kInventoryFull));
    }
    refuse(std::format("reward {} does not fit ({})", reward->item_id,
                       std::to_underlying(change.error())));
    return;
  }
  ApplyInventoryChange(*change, true);
  util::LogInfo("[Item] {} opened reward box {}: {} x{}", character_id_,
                item_id, reward->item_id, reward->count);
  socket_->SendPacket(
      net::packets::user::UserEffectLocalLotteryUse(item_id, reward->effect));
  field_->user_pool().BroadcastCoalesced(
      net::packets::user::UserEffectRemoteLotteryUse(character_id_, item_id,
                                                     reward->effect),
      this);
}

void User::OnKarmaScissorsUse(const int16_t position, const int32_t item_id,
                              const uint32_t target_tab,
                              const uint32_t target_position) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[Item] {} scissors {} on tab {} slot {} refused: {}",
                   character_id_, item_id, target_tab, target_position, reason);
    ApplyInventoryChange({}, true);
  };
  const wz::ItemTemplate* scissors = wz::ItemInfo::Get().GetItem(item_id);
  if (scissors == nullptr || scissors->karma() <= 0) {
    refuse("not scissors");
    return;
  }
  if (target_tab <
          static_cast<uint32_t>(std::to_underlying(InventoryType::kEquip)) ||
      target_tab >=
          static_cast<uint32_t>(std::to_underlying(InventoryType::kCash)) ||
      target_position == 0 ||
      !std::in_range<int16_t>(static_cast<int32_t>(target_position))) {
    refuse("bad target");
    return;
  }
  const auto tab = static_cast<InventoryType>(target_tab);
  const auto slot_position =
      static_cast<int16_t>(static_cast<int32_t>(target_position));
  game::inventory::Inventory& inventory =
      character_data_->mutable_inventory(tab);
  const game::inventory::InventoryItem* target = inventory.Find(slot_position);
  const wz::ItemTemplate* source =
      target != nullptr
          ? wz::ItemInfo::Get().GetItem(game::item::Base(target->item).item_id)
          : nullptr;
  if (source == nullptr) {
    refuse("no item there");
    return;
  }
  if (const auto refused = game::item::CheckKarmaScissors(target->item, *source,
                                                          scissors->karma())) {
    refuse(*refused);
    return;
  }
  auto change = game::inventory::PlanRemoveAt(
      *character_data_, InventoryType::kCash, position, item_id, 1,
      util::NowUnixMillis());
  if (!change) {
    refuse("scissors not at that position");
    return;
  }
  game::inventory::InventoryItem cut = *target;
  game::item::ApplyKarmaScissors(cut.item);
  const int32_t target_id = game::item::Base(cut.item).item_id;
  const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&cut.item);
  const game::inventory::InventoryOperation shown{
      .type = game::inventory::InventoryOperationType::kAdd,
      .tab = tab,
      .position = slot_position,
      .value = bundle != nullptr ? bundle->number : 1,
      .item_id = target_id,
      .date_expire = game::item::Base(cut.item).date_expire,
      .client_only = true};
  if (!change->Push(shown)) {
    refuse("change did not fit");
    return;
  }
  inventory.Put(std::move(cut));
  MarkDirty();
  ApplyInventoryChange(*change, true);
  util::LogInfo("[Item] {} used scissors {} on item {}", character_id_, item_id,
                target_id);
}

void User::OnPetAction(const uint32_t pet_index, const uint8_t type,
                       const uint8_t action, const std::string_view chat,
                       const std::chrono::steady_clock::time_point now) {
  game::pet::Pet* pet = FindPet(pet_index);
  if (pet == nullptr || field_ == nullptr ||
      chat.size() > game::constants::kPetChatMaxLength ||
      now - pet->last_action_at < game::constants::kPetActionInterval) {
    return;
  }
  const game::item::ItemSlotPet* item = PetOf(FindPetItem(pet->cash_item_sn));
  const wz::PetTemplate* pet_template =
      item != nullptr ? wz::PetInfo::Get().GetPet(item->base.item_id) : nullptr;
  if (pet_template == nullptr || action >= pet_template->action_count) {
    util::LogDebug("[Pet] {} CP 486 action {} refused", character_id_, action);
    return;
  }
  pet->last_action_at = now;
  field_->user_pool().Broadcast(
      net::packets::pet::PetAction(character_id_, pet->slot, type, action,
                                   chat),
      this);
}

void User::OnPetInteractionRequest(
    const uint32_t pet_index, const uint8_t index, const uint8_t mode,
    const std::chrono::steady_clock::time_point now) {
  namespace constants = game::constants;
  game::pet::Pet* pet = FindPet(pet_index);
  const game::item::ItemSlotPet* item = FindOutPetItem(pet_index);
  if (pet == nullptr || item == nullptr || field_ == nullptr) {
    return;
  }
  const uint8_t slot = pet->slot;
  const wz::PetInfo& info = wz::PetInfo::Get();
  const wz::PetTemplate* pet_template = info.GetPet(item->base.item_id);
  const std::span<const wz::PetInteraction> entries =
      pet_template != nullptr ? info.interactions(*pet_template)
                              : std::span<const wz::PetInteraction>{};
  const auto answer = [&](const uint8_t sent, const bool success) {
    field_->user_pool().Broadcast(net::packets::pet::PetInteractionResult(
        character_id_, slot, sent, success));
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
    ApplyInventoryChange(change, false);
  }
  answer(index, true);
  if (leveled) {
    SendPetEffect(slot, PetEffect::kLevelUp);
  }
}

void User::OnPetStatChangeItemUseRequest(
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
    util::LogDebug("[Pet] {} CP 489 item {} at {} refused", character_id_,
                   item_id, position);
    ApplyInventoryChange({}, true);
    return;
  }
  OnStatChangeItemUseRequest(position, item_id, now);
}

void User::OnCashPetPickUpOnOffRequest(const bool on) {
  const bool has_pet = std::ranges::any_of(
      pets_, [](const auto& pet) { return pet.has_value(); });
  if (!has_pet) {
    socket_->SendPacket(net::packets::pet::CashPetPickUpOnOffResult(on, false));
    return;
  }
  game::inventory::InventoryChange change;
  const game::inventory::Inventory& cash =
      character_data_->inventory(InventoryType::kCash);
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
    ApplyInventoryChange(change, false);
  }
  socket_->SendPacket(net::packets::pet::CashPetPickUpOnOffResult(on, true));
}

void User::OnCashPetSkillSettingRequest(const uint32_t skill, const bool on) {
  namespace constants = game::constants;
  if (skill == constants::kPetSkillSettingAutoEat) {
    SetQuestEx(constants::kPetSkillSettingQuestId, "autoEat", on ? "1" : "0");
  }
  socket_->SendPacket(net::packets::pet::CashPetSkillSettingResult());
}

void User::OnRegisterPetAutoBuffRequest(const uint32_t slot,
                                        const int32_t skill_id,
                                        const bool stolen) {
  const game::item::ItemSlotPet* item = FindOutPetItem(slot);
  if (item == nullptr || !game::pet::HasSkill(*item, PetSkill::kAutoBuff) ||
      (skill_id != 0 && (!game::pet::IsPetAutoBuffSkill(skill_id) ||
                         (!stolen && GetLearnedSkill(skill_id).level <= 0)))) {
    util::LogDebug("[Pet] {} CP 242 slot {} skill {} refused", character_id_,
                   slot, skill_id);
    return;
  }
  const std::optional<int16_t> position = EditPetItem(
      item->base.cash_item_sn, [skill_id](game::item::ItemSlotPet& pet) {
        pet.auto_buff_skill = skill_id;
      });
  if (position) {
    game::inventory::InventoryChange change;
    static_cast<void>(change.Push(PetResend(*position)));
    ApplyInventoryChange(change, false);
  }
}

void User::OnUpdatePetExceptionListRequest(
    const uint32_t pet_index, const std::span<const int32_t> items) {
  const game::item::ItemSlotPet* item = FindOutPetItem(pet_index);
  if (item == nullptr || items.size() > game::constants::kPetExceptionListMax ||
      !std::ranges::all_of(items, [](const int32_t item_id) {
        return item_id == game::constants::kPetExceptionMesos ||
               wz::ItemInfo::Get().GetItem(item_id) != nullptr;
      })) {
    util::LogDebug("[Pet] {} CP 490 pet {} refused", character_id_, pet_index);
    return;
  }
  static_cast<void>(EditPetItem(
      item->base.cash_item_sn, [items](game::item::ItemSlotPet& pet) {
        std::ranges::copy(items, pet.exception_items.begin());
        pet.exception_count = static_cast<uint8_t>(items.size());
      }));
}

void User::OnPetOpenShop(
    const uint32_t pet_index,
    const std::shared_ptr<const game::shop::ShopInfo>& shops) {
  const game::item::ItemSlotPet* item = FindOutPetItem(pet_index);
  const game::shop::NpcShop* shop = shops->GetShop(game::constants::kPetShopId);
  if (item == nullptr || !game::pet::HasSkill(*item, PetSkill::kShop) ||
      shop == nullptr || IsDoing(UserActivity::kConversation)) {
    util::LogDebug("[Pet] {} CP 492 pet {} refused", character_id_, pet_index);
    return;
  }
  static_cast<void>(OpenShop(shops, *shop, shop->default_npc(), std::nullopt,
                             item->base.item_id));
}

void User::OnCashPetRename(const int16_t position, const int32_t item_id,
                           const int64_t cash_item_sn,
                           const std::string_view name) {
  const game::item::ItemSlotPet* item = PetOf(FindPetItem(cash_item_sn));
  auto change =
      game::inventory::PlanUse(*character_data_, InventoryType::kCash, position,
                               item_id, 1, util::NowUnixMillis());
  if (item == nullptr || !change || name.size() < game::pet::kPetNameMinBytes ||
      !util::IsPrintableAscii(name, game::pet::kPetNameMaxBytes) ||
      game::character::IsForbiddenName(name) || name == item->pet_name) {
    util::LogDebug("[Pet] {} rename to {} refused", character_id_, name);
    ApplyInventoryChange({}, false);
    return;
  }
  const uint8_t active = item->active_state;
  const std::optional<int16_t> at =
      EditPetItem(cash_item_sn, [name](game::item::ItemSlotPet& pet) {
        pet.pet_name = std::string(name);
      });
  if (!at || !change->Push(PetResend(*at))) {
    ApplyInventoryChange({}, false);
    return;
  }
  ApplyInventoryChange(*change, false);
  if (active != 0 && field_ != nullptr &&
      FindPet(static_cast<uint32_t>(active) - 1) != nullptr) {
    field_->user_pool().Broadcast(net::packets::pet::PetNameChanged(
        character_id_, static_cast<uint8_t>(active - 1), name));
  }
}

void User::OnCashPetSkillChange(const int16_t position, const int32_t item_id,
                                const int64_t cash_item_sn) {
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  const game::item::ItemSlotPet* item = PetOf(FindPetItem(cash_item_sn));
  const wz::PetTemplate* pet_template =
      item != nullptr ? wz::PetInfo::Get().GetPet(item->base.item_id) : nullptr;
  auto change =
      game::inventory::PlanUse(*character_data_, InventoryType::kCash, position,
                               item_id, 1, util::NowUnixMillis());
  if (source == nullptr || pet_template == nullptr || !change) {
    ApplyInventoryChange({}, false);
    return;
  }
  const game::pet::PetSkillChange skill = game::pet::GetPetSkillChange(*source);
  if (!game::pet::CanChangePetSkill(*item, *pet_template, skill,
                                    util::NowUnixMillis())) {
    util::LogDebug("[Pet] {} skill item {} refused", character_id_, item_id);
    ApplyInventoryChange({}, false);
    return;
  }
  const std::optional<int16_t> at =
      EditPetItem(cash_item_sn, [skill](game::item::ItemSlotPet& pet) {
        pet.pet_skill =
            static_cast<uint16_t>(skill.add ? pet.pet_skill | skill.mask
                                            : pet.pet_skill & ~skill.mask);
      });
  if (!at || !change->Push(PetResend(*at))) {
    ApplyInventoryChange({}, false);
    return;
  }
  ApplyInventoryChange(*change, false);
  socket_->SendPacket(net::packets::pet::UserPetSkillChanged(
      cash_item_sn, skill.add, skill.mask));
}

void User::OnCashPetDye(const int16_t position, const int32_t item_id,
                        const int64_t cash_item_sn, const int32_t hue) {
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  const game::item::ItemSlotPet* item = PetOf(FindPetItem(cash_item_sn));
  auto change =
      game::inventory::PlanUse(*character_data_, InventoryType::kCash, position,
                               item_id, 1, util::NowUnixMillis());
  bool fits = false;
  if (source != nullptr && item != nullptr) {
    for (const wz::WzProperty entry : source->property()["reqPet"]) {
      fits = fits || entry.GetInt(0) == item->base.item_id;
    }
  }
  if (!fits || !change) {
    socket_->SendPacket(
        net::packets::pet::CashPetDyeingResult(false, cash_item_sn));
    ApplyInventoryChange({}, false);
    return;
  }
  const uint8_t active = item->active_state;
  const std::optional<int16_t> at = EditPetItem(
      cash_item_sn, [hue](game::item::ItemSlotPet& pet) { pet.pet_hue = hue; });
  if (!at || !change->Push(PetResend(*at))) {
    ApplyInventoryChange({}, false);
    return;
  }
  ApplyInventoryChange(*change, false);
  socket_->SendPacket(
      net::packets::pet::CashPetDyeingResult(true, cash_item_sn));
  if (active != 0 && field_ != nullptr &&
      FindPet(static_cast<uint32_t>(active) - 1) != nullptr) {
    field_->user_pool().Broadcast(net::packets::pet::PetHueChanged(
        character_id_, static_cast<uint8_t>(active - 1), hue));
  }
}

void User::OnDestroyPetItemRequest(const int64_t cash_item_sn) {
  const game::inventory::InventoryItem* slot = FindPetItem(cash_item_sn);
  const game::item::ItemSlotPet* item = PetOf(slot);
  const wz::PetTemplate* pet_template =
      item != nullptr ? wz::PetInfo::Get().GetPet(item->base.item_id) : nullptr;
  if (pet_template == nullptr ||
      !game::pet::IsDead(*item, util::NowUnixMillis()) ||
      !pet_template->no_revive) {
    util::LogDebug("[Pet] {} CP 177 sn {} refused", character_id_,
                   cash_item_sn);
    ApplyInventoryChange({}, true);
    return;
  }
  const auto change = game::inventory::PlanRemoveAt(
      *character_data_, InventoryType::kCash, slot->position,
      item->base.item_id, 1, util::NowUnixMillis());
  ApplyInventoryChange(change ? *change : game::inventory::InventoryChange{},
                       true);
}

std::optional<int16_t> User::FindPetLifeItem() const {
  namespace constants = game::constants;
  std::optional<int16_t> found;
  bool premium = false;
  character_data_->inventory(InventoryType::kCash)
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

bool User::RevivePet(const int64_t cash_item_sn, const int32_t life_item_id) {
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
  ApplyInventoryChange(change, false);
  return true;
}

bool User::EvolvePet(const int64_t cash_item_sn) {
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
  ApplyInventoryChange(change, false);
  if (active == 0 || field_ == nullptr) {
    return true;
  }
  const auto index = static_cast<uint8_t>(active - 1);
  const std::optional<game::pet::Pet>& pet = pets_[index];
  if (const game::item::ItemSlotPet* out = FindOutPetItem(index);
      out != nullptr && pet) {
    field_->user_pool().Broadcast(
        net::packets::pet::PetReinitialize(character_id_, *pet, *out));
    SendPetEffect(index, PetEffect::kEvolution);
  }
  return true;
}

bool User::GainPetTameness(const uint32_t slot, const int32_t amount) {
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
  ApplyInventoryChange(change, false);
  if (leveled) {
    SendPetEffect(static_cast<uint8_t>(slot), PetEffect::kLevelUp);
  }
  return true;
}

bool User::SetPetStat(const uint32_t slot, const PetStatEdit& edit) {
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
  ApplyInventoryChange(change, false);
  if (edit.giant_rate && field_ != nullptr) {
    if (const game::item::ItemSlotPet* item = FindOutPetItem(slot)) {
      field_->user_pool().Broadcast(net::packets::pet::PetModified(
          character_id_, static_cast<uint8_t>(slot), *item));
    }
  }
  return true;
}

bool User::TakeRemoteRelay(const std::chrono::steady_clock::time_point now,
                           const bool essential) {
  const size_t field_users =
      field_ != nullptr ? field_->user_pool().users().size() : 0;
  return TakeRemoteRelay(now, essential, field_users);
}

bool User::TakeRemoteRelay(const std::chrono::steady_clock::time_point now,
                           const bool essential, const size_t field_users) {
  const int64_t capped_elapsed =
      CappedRelayRefillMs(remote_relay_refilled_, now);
  remote_relay_refilled_ = now;
  const int64_t rate =
      game::constants::EffectiveRemoteRelaysPerSecond(field_users);
  const int64_t full =
      int64_t{game::constants::EffectiveRemoteRelayBurst(field_users)} *
      kRelayCost;
  remote_relay_budget_ = std::min(
      full, std::max(-full, remote_relay_budget_) + capped_elapsed * rate);
  if (remote_relay_budget_ < kRelayCost && !essential) {
    return false;
  }
  remote_relay_budget_ = std::max(-full, remote_relay_budget_ - kRelayCost);
  return true;
}

void User::OnSkillPrepareRequest(
    const game::combat::SkillPrepareRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || dead()) {
    return;
  }
  if (IsVampDeath(now)) {
    util::LogDebug("[User] {} prepare {} refused: trapped by VampDeath",
                   character_id_, request.skill_id);
    return;
  }
  if (const std::optional<std::string_view> refused =
          game::job::CheckJobSkillGates(*this, request.skill_id)) {
    util::LogWarn("[User] {} prepare {} refused: {}", character_id_,
                  request.skill_id, *refused);
    return;
  }
  if (game::skill::IsPreparedSkill(request.skill_id)) {
    if (!GetLearnedSkill(request.skill_id).learned()) {
      util::LogWarn("[User] {} prepare {} refused: not learned", character_id_,
                    request.skill_id);
      return;
    }
    if (TakeRemoteRelay(now, false)) {
      field_->user_pool().BroadcastCoalesced(
          net::packets::user_remote::UserSkillPrepare(character_id_, request),
          this);
    }
    return;
  }
  if (!game::skill::IsKeydownSkill(request.skill_id)) {
    return;
  }
  if (keydown_hold_ && !keydown_hold_->released &&
      keydown_hold_->skill_id == request.skill_id &&
      now - keydown_hold_->last_request <=
          game::constants::kKeydownHoldTimeout) {
    return;
  }
  const game::skill::RequestSkillLevel resolved =
      ResolveRequestSkillLevel(request.skill_id, request.skill_level, now);
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(request.skill_id);
  if (resolved.refused() || entry == nullptr) {
    util::LogWarn("[User] {} keydown {} level {} refused: not learned",
                  character_id_, request.skill_id, request.skill_level);
    return;
  }
  const int32_t skill_level = resolved.level;
  if (!game::skill::IsEquippedCorrectWeaponForSkill(*character_data_, *entry)) {
    util::LogWarn("[User] {} keydown {} refused: the worn weapon does not fit",
                  character_id_, request.skill_id);
    return;
  }
  const wz::SkillLevelData data = entry->GetLevelData(skill_level);
  // Attacks pay a keydown's MP, a tick skill sends none so its cast pays
  const game::combat::ActiveSkillConsume consume = CheckActiveSkillConsume(
      *this, request.skill_id, skill_level, now,
      !game::skill::IsSkillUseTickSkill(request.skill_id));
  if (!consume.ok()) {
    util::LogWarn("[User] {} keydown {} refused: cost check code {}: {}",
                  character_id_, request.skill_id,
                  static_cast<int32_t>(std::to_underlying(consume.result)),
                  game::combat::ConsumeResultName(consume.result));
    return;
  }
  const auto item_cost = PlanSkillItemCost(*this, consume);
  if (!item_cost) {
    util::LogWarn("[User] {} keydown {} refused: its itemCon cannot be taken",
                  character_id_, request.skill_id);
    return;
  }
  if (!TakeSkillCooltime(*entry, skill_level, now)) {
    util::LogWarn("[User] {} keydown {} refused: cooltime", character_id_,
                  request.skill_id);
    return;
  }
  if (consume.mp > 0) {
    IncMp(-consume.mp);
  }
  if (consume.hp > 0) {
    IncHp(-consume.hp);
  }
  PaySurplusSupply(*this, consume.power);
  if (item_cost->has_value()) {
    ApplyInventoryChange(**item_cost, false);
  }
  if (keydown_hold_ && !keydown_hold_->released) {
    OnSkillCancelRequest(keydown_hold_->skill_id);
  }
  keydown_hold_ = game::combat::KeydownHold{
      .skill_id = request.skill_id,
      .skill_level = util::ClampToUint8(skill_level),
      .started = now,
      .last_request = now,
      .attacks = 0,
      .released = std::nullopt,
      .interval =
          game::combat::GetKeydownAttackInterval(request.skill_id, data),
      .steering_updated = now};
  std::ignore = TakeRemoteRelay(now, true);
  field_->user_pool().BroadcastCoalesced(
      net::packets::user_remote::UserSkillPrepare(character_id_, request),
      this);
  game::skill::SkillEventData prepared;
  prepared.subject_skill_id = request.skill_id;
  game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kSkillPrepared,
                              prepared);
}

bool User::TakeKeydownSteering(const std::chrono::steady_clock::time_point now,
                               const uint8_t records) {
  if (!keydown_hold_ || keydown_hold_->released) {
    return false;
  }
  auto& hold = *keydown_hold_;
  hold.steering_budget = std::min<std::chrono::steady_clock::duration>(
      game::constants::kKeydownSteeringBurst,
      hold.steering_budget + now - hold.steering_updated);
  hold.steering_updated = now;
  const auto cost = game::constants::kKeydownSteeringStep * records;
  if (cost > hold.steering_budget) {
    OnSkillCancelRequest(hold.skill_id);
    return false;
  }
  hold.steering_budget -= cost;
  return true;
}

void User::OnSkillCancelRequest(const int32_t skill_id) {
  if (skill_id != 0 && skill_id == riding_field_skill_ &&
      riding_field_mounted_) {
    util::LogInfo("[Skill] {} cancel of riding field mount {} refused",
                  character_id_, skill_id);
    MountRidingField();
    return;
  }
  const bool own_vehicle_in_riding_field =
      riding_field_skill_ != 0 && skill_id != 0 &&
      temporary_stats_.GetReason(
          game::stat::CharacterTemporaryStat::kRideVehicle) == skill_id;
  const util::ScopeExit remount_riding_field(
      [this, own_vehicle_in_riding_field] {
        if (own_vehicle_in_riding_field &&
            temporary_stats_.GetValue(
                game::stat::CharacterTemporaryStat::kRideVehicle) == 0) {
          MountRidingField();
        }
      });
  OnComboRequest(game::skill::ComboRequestKind::kClear, skill_id);
  if (game::summoned::IsCastSummonedSkill(skill_id)) {
    static_cast<void>(
        RemoveSummoned(skill_id, game::summoned::SummonedLeaveType::kDefault));
  }
  if (!keydown_hold_ || keydown_hold_->skill_id != skill_id ||
      keydown_hold_->released) {
    // HandleRButtonClk 0x14DE777 never cancels 4341002: CP 230 is a release
    if (skill_id !=
        game::skill::SkillIdValue(game::skill::SkillId::kDual5FinalCut)) {
      ResetTemporaryStat(skill_id);
    }
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  keydown_hold_->released = now;
  if (field_ != nullptr) {
    std::ignore = TakeRemoteRelay(now, true);
    field_->user_pool().BroadcastCoalesced(
        net::packets::user_remote::UserSkillCancel(character_id_, skill_id),
        this);
  }
}

void User::OnComboRequest(const game::skill::ComboRequestKind kind,
                          const int32_t skill_id) {
  if (field_ == nullptr || character_data_ == nullptr) {
    return;
  }
  game::skill::SkillEventData request;
  request.combo_request = {.kind = kind, .skill_id = skill_id};
  if (kind == game::skill::ComboRequestKind::kClear) {
    if (skill_id == 0) {
      return;
    }
    request.subject_skill_id = skill_id;
  }
  game::skill::RunSkillEvents(*this, game::skill::SkillEvent::kComboRequest,
                              request);
}

void User::OnSkillPrepareEnd() {
  if (keydown_hold_ && !keydown_hold_->released) {
    OnSkillCancelRequest(keydown_hold_->skill_id);
  }
}

void User::OnMovingShootAttackPrepare(
    const game::combat::MovingShootAttackPrepareRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || dead()) {
    return;
  }
  using game::stat::CharacterTemporaryStat;
  // Jaguar Rider is the RideVehicle reason of every jaguar mount
  const bool on_jaguar =
      temporary_stats_.GetValue(CharacterTemporaryStat::kRideVehicle) != 0 &&
      temporary_stats_.GetReason(CharacterTemporaryStat::kRideVehicle) ==
          game::skill::SkillIdValue(
              game::skill::SkillId::kWildHunterJaguarRider);
  // is_smoothing_movingshoot 0xC726C0 also takes a 33xx basic shot
  const bool basic_shot =
      request.skill_id == 0 &&
      game::job::IsJobBranch(character_data_->character_stat().job,
                             game::job::Job::kWildHunter);
  const game::stat::LearnedSkill learned =
      request.skill_id == 0 ? game::stat::LearnedSkill{}
                            : GetLearnedSkill(request.skill_id);
  const bool rider_shot =
      game::combat::IsWildhunterRidingShotSkill(request.skill_id) &&
      learned.learned();
  if (!on_jaguar || (!basic_shot && !rider_shot)) {
    util::LogWarn(
        "[User] {} moving shoot prepare {} refused: not a learned rider shot "
        "on the jaguar",
        character_id_, request.skill_id);
    return;
  }
  // 0x14C7A10 sends its CP 145 right after CP 110, before the shot it follows
  if (rider_shot && !moving_shoot_prepare_skill_) {
    last_skill_attack_ =
        AcceptedAttack{.skill_id = request.skill_id, .hit = true, .at = now};
  }
  moving_shoot_prepare_skill_ = request.skill_id;
  if (TakeRemoteRelay(now, false)) {
    field_->user_pool().BroadcastCoalesced(
        net::packets::user_remote::UserMovingShootAttackPrepare(
            character_id_, character_data_->character_stat().level,
            util::ClampToUint8(learned.level), request),
        this);
  }
}

bool User::RequestBonusAttack(const int32_t skill_id,
                              const std::span<const uint32_t> mob_ids,
                              const int32_t attack_count,
                              const std::chrono::steady_clock::time_point now,
                              const std::chrono::milliseconds mob_delay) {
  if (field_ == nullptr || mob_ids.empty() || attack_count <= 0 ||
      !game::combat::IsBonusAttackSkill(skill_id)) {
    return false;
  }
  game::combat::BonusAttackTicket ticket;
  ticket.skill_id = skill_id;
  ticket.mob_count = std::min(mob_ids.size(), ticket.mob_ids.size());
  std::ranges::copy(mob_ids.first(ticket.mob_count), ticket.mob_ids.begin());
  ticket.attack_count = std::min(
      attack_count, static_cast<int32_t>(game::combat::kMaxAttackHits));
  ticket.expires = now + game::constants::kBonusAttackTicketWindow;
  socket_->SendPacket(net::packets::user::UserBonusAttackRequest(
      skill_id, ticket.attack_count, ticket.mob_list(), mob_delay));
  const auto expired = std::ranges::remove_if(
      std::span(bonus_attacks_).first(bonus_attack_count_),
      [now](const game::combat::BonusAttackTicket& held) {
        return now > held.expires;
      });
  bonus_attack_count_ -= expired.size();
  if (bonus_attack_count_ == bonus_attacks_.size()) {
    std::ranges::copy(std::span(bonus_attacks_).subspan(1),
                      bonus_attacks_.begin());
    --bonus_attack_count_;
  }
  bonus_attacks_[bonus_attack_count_++] = ticket;
  return true;
}

bool User::HasBonusAttackOn(
    const int32_t skill_id, const uint32_t mob_id,
    const std::chrono::steady_clock::time_point now) const {
  return std::ranges::any_of(
      std::span(bonus_attacks_).first(bonus_attack_count_),
      [skill_id, mob_id, now](const game::combat::BonusAttackTicket& ticket) {
        return ticket.skill_id == skill_id && now <= ticket.expires &&
               std::ranges::contains(ticket.mob_list(), mob_id);
      });
}

std::expected<game::combat::BonusAttackTicket, std::string_view>
User::TakeBonusAttack(const game::combat::AttackRequest& request,
                      const std::chrono::steady_clock::time_point now) {
  if (bonus_attack_count_ == 0) {
    return std::unexpected("no LP 723 asked for it");
  }
  const std::span held = std::span(bonus_attacks_).first(bonus_attack_count_);
  const auto fits = [&request,
                     now](const game::combat::BonusAttackTicket& ticket) {
    if (ticket.skill_id != request.skill_id || now > ticket.expires ||
        std::cmp_greater(request.hit_count, ticket.attack_count) ||
        request.target_count > ticket.mob_count) {
      return false;
    }
    return std::ranges::all_of(
        request.target_list(),
        [&ticket](const game::combat::AttackTarget& target) {
          return target.mob_id == 0 ||
                 std::ranges::contains(ticket.mob_list(), target.mob_id);
        });
  };
  const auto found = std::ranges::find_if(held, fits);
  if (found == held.end()) {
    return std::unexpected("no open LP 723 names these targets and lines");
  }
  const game::combat::BonusAttackTicket ticket = *found;
  std::ranges::copy(std::next(found), held.end(), found);
  --bonus_attack_count_;
  return ticket;
}

bool User::IsDoing(const UserActivity activity) const {
  switch (activity) {
    case UserActivity::kConversation:
      return conversation_.has_value();
    case UserActivity::kShop:
      return open_shop() != nullptr;
    case UserActivity::kTrunk:
      return trunk_open();
    case UserActivity::kTrunkMove:
      return trunk_move_in_flight();
    case UserActivity::kLinkSkillRequest:
      return link_skill_request_pending_;
    case UserActivity::kMiniRoom:
      return mini_room_sn_ != 0;
    case UserActivity::kMiniRoomSave:
      return mini_room_save_in_flight();
    case UserActivity::kRewardBoxClaim:
      return reward_box_.pending_claim().has_value();
    case UserActivity::kDirectionMode:
      return direction_mode();
    case UserActivity::kInGameDirectionMode:
      return in_game_direction_mode();
    case UserActivity::kStoreBank:
      return store_bank_.has_value();
    case UserActivity::kGachapon:
      return open_gachapon() != nullptr;
  }
  return false;
}

bool User::Busy(const UserActivities blockers) const {
  return std::ranges::any_of(
      kUserActivities, [this, blockers](const UserActivity activity) {
        return blockers.Has(activity) && IsDoing(activity);
      });
}

namespace {

constexpr UserActivities kShopBlockers{
    UserActivity::kShop, UserActivity::kTrunk, UserActivity::kMiniRoom,
    UserActivity::kGachapon};

// Every activity that holds the client's one CUniqueModeless window
constexpr UserActivities kGachaponBlockers{
    UserActivity::kShop, UserActivity::kTrunk, UserActivity::kMiniRoom,
    UserActivity::kStoreBank, UserActivity::kGachapon};

}  // namespace

// NPC shops (CShopDlg)

bool User::OpenShop(std::shared_ptr<const game::shop::ShopInfo> snapshot,
                    const game::shop::NpcShop& shop,
                    const int32_t npc_template_id,
                    const std::optional<uint32_t> npc_object_id,
                    const int32_t pet_template_id) {
  if (Busy(kShopBlockers) || field_ == nullptr) {
    return false;
  }
  ResetExpiredBuyLimits(shop, npc_template_id, util::NowUnixMillis());
  npc_dialog_ = OpenShopSession{.snapshot = std::move(snapshot),
                                .shop = &shop,
                                .npc_template_id = npc_template_id,
                                .npc_object_id = npc_object_id};
  socket_->SendPacket(net::packets::shop_dlg::OpenShopDlg(shop, npc_template_id,
                                                          pet_template_id));
  return true;
}

void User::CloseShop() {
  if (open_shop() != nullptr) {
    npc_dialog_ = std::monostate{};
  }
}

bool User::OpenGachapon(
    std::shared_ptr<const game::gachapon::GachaponInfo> snapshot,
    const std::optional<game::gachapon::GachaponTab> tab) {
  using game::gachapon::GachaponTab;
  if (Busy(kGachaponBlockers) || field_ == nullptr ||
      !std::holds_alternative<std::monostate>(npc_dialog_)) {
    util::LogDebug("[Gachapon] {} cannot open the window now", character_id_);
    return false;
  }
  game::gachapon::GachaponTabs tabs;
  if (tab) {
    tabs.Add(*tab);
  } else {
    // CUIGachaponRenewal_Decode 0xF87230 counts every stack in the main slots
    for (size_t index = 0; index < game::gachapon::kOwnedTicketTabCount;
         ++index) {
      const auto owned = static_cast<GachaponTab>(index);
      if (game::inventory::GetSlotItemCount(
              *character_data_, game::gachapon::GachaponTicket(owned)) > 0) {
        tabs.Add(owned);
      }
    }
  }
  if (tabs.empty()) {
    util::LogDebug("[Gachapon] {} holds no ticket of the window's tabs",
                   character_id_);
    return false;
  }
  socket_->SendPacket(net::packets::gachapon_renewal::GachaponOpen(
      tab, *snapshot, gachapon_history_));
  npc_dialog_ =
      OpenGachaponSession{.snapshot = std::move(snapshot), .tabs = tabs};
  return true;
}

void User::CloseGachapon() {
  if (open_gachapon() != nullptr) {
    npc_dialog_ = std::monostate{};
  }
}

std::optional<game::shop::ShopRefusal> User::CheckShopSession() const {
  using game::shop::ShopRefusal;
  using game::shop::ShopResultCode;
  const OpenShopSession* session = open_shop();
  if (session != nullptr && session->npc_object_id &&
      (field_ == nullptr ||
       field_->npc_pool().Find(*session->npc_object_id) == nullptr)) {
    return ShopRefusal{.code = ShopResultCode::kSellIncorrectRequest,
                       .value = std::nullopt,
                       .reason = "the npc left the field"};
  }
  return std::nullopt;
}

void User::RefuseShopRequest(const std::string_view mode,
                             const game::shop::ShopRefusal& refusal) {
  util::LogDebug("[Shop] {} {} refused ({}): {}", character_id_, mode,
                 static_cast<int>(std::to_underlying(refusal.code)),
                 refusal.reason);
  socket_->SendPacket(
      net::packets::shop_dlg::ShopResult(refusal.code, refusal.value));
}

void User::ResetExpiredBuyLimits(const game::shop::NpcShop& shop,
                                 const int32_t npc_template_id,
                                 const int64_t now) {
  if (!std::ranges::contains(shop.npcs, npc_template_id)) {
    return;
  }
  std::vector<game::character::BuyLimitData>& limits =
      character_data_->mutable_records().npc_shop_buy_limits;
  std::vector<uint16_t> reset;
  std::erase_if(limits, [&](const game::character::BuyLimitData& limit) {
    if (std::cmp_not_equal(limit.npc_id, npc_template_id) ||
        limit.item_index >= shop.buy_item_count) {
      return false;
    }
    const game::shop::ShopItem& item = shop.items[limit.item_index];
    if (item.item_id == limit.item_id &&
        !game::shop::IsBuyLimitExpired(item, limit.bought_at, now)) {
      return false;
    }
    reset.push_back(limit.item_index);
    return true;
  });
  if (!reset.empty()) {
    MarkDirty();
    socket_->SendPacket(net::packets::wvs_context::ResetBuyLimitCount(
        static_cast<uint32_t>(npc_template_id), reset));
  }
}

void User::RecordShopBuyLimit(const int32_t npc_template_id,
                              const game::shop::ShopItem& item,
                              const uint16_t count, const int64_t now) {
  const auto npc_id = static_cast<uint32_t>(npc_template_id);
  std::vector<game::character::BuyLimitData>& limits =
      character_data_->mutable_records().npc_shop_buy_limits;
  auto found =
      std::ranges::find_if(limits, [&](const game::character::BuyLimitData& l) {
        return l.npc_id == npc_id && std::cmp_equal(l.item_index, item.index);
      });
  if (found == limits.end()) {
    limits.push_back({.npc_id = npc_id,
                      .item_index = static_cast<uint16_t>(item.index),
                      .item_id = item.item_id,
                      .count = 0,
                      .bought_at = 0});
    found = limits.end() - 1;
  }
  found->item_id = item.item_id;
  found->count = count;
  found->bought_at = now;
  MarkDirty();
  socket_->SendPacket(net::packets::wvs_context::SetBuyLimitCount(*found));
}

void User::ShopBuy(const game::shop::ShopBuyRequest& request) {
  if (open_shop() == nullptr) {
    util::LogDebug("[Shop] {} sent a {} request with no shop open",
                   character_id_, "buy");
    return;
  }
  const OpenShopSession& session = *open_shop();
  if (const auto refusal = CheckShopSession()) {
    RefuseShopRequest("buy", *refusal);
    return;
  }
  const int64_t now = util::NowUnixMillis();
  auto plan = game::shop::PlanShopBuy(
      *character_data_, *session.shop, session.npc_template_id, request,
      passive_skill_data_.dis_count_r, passive_skill_data_.pq_point_r,
      available_item_sns(), now);
  if (!plan) {
    RefuseShopRequest("buy", plan.error());
    return;
  }
  ApplyInventoryChange(plan->change, false,
                       plan->placed_item ? &*plan->placed_item : nullptr);
  if (plan->money != 0 && !IncMoney(plan->money, false)) {
    util::LogError("[Shop] {} money change {} failed after the buy",
                   character_id_, plan->money);
  }
  if (plan->limit_count) {
    RecordShopBuyLimit(session.npc_template_id, *plan->item, *plan->limit_count,
                       now);
  }
  if (plan->point_quest_id != 0) {
    SetQuestEx(plan->point_quest_id, game::shop::kPointQuestExKey,
               std::to_string(plan->points_left));
  }
  util::LogDebug("[Item] shop char={} item={} count={} money={} shop={}",
                 character_id_, request.item_id, plan->bought, plan->money,
                 session.shop->shop_id);
  socket_->SendPacket(net::packets::shop_dlg::ShopBuySuccess());
}

void User::ShopSell(const game::shop::ShopSellRequest& request) {
  if (open_shop() == nullptr) {
    util::LogDebug("[Shop] {} sent a {} request with no shop open",
                   character_id_, "sell");
    return;
  }
  const OpenShopSession& session = *open_shop();
  if (const auto refusal = CheckShopSession()) {
    RefuseShopRequest("sell", *refusal);
    return;
  }
  auto plan = game::shop::PlanShopSell(*character_data_, *session.shop, request,
                                       util::NowUnixMillis());
  if (!plan) {
    RefuseShopRequest("sell", plan.error());
    return;
  }
  ApplyInventoryChange(plan->change, false);
  if (plan->money != 0 && !IncMoney(plan->money, false)) {
    util::LogError("[Shop] {} money change {} failed after the sale",
                   character_id_, plan->money);
  }
  util::LogDebug("[Item] shop sell char={} item={} count={} money={}",
                 character_id_, request.item_id, request.count, plan->money);
  socket_->SendPacket(net::packets::shop_dlg::ShopSellSuccess(
      *session.shop, session.npc_template_id));
}

void User::ShopRecharge(const int16_t position) {
  if (open_shop() == nullptr) {
    util::LogDebug("[Shop] {} sent a {} request with no shop open",
                   character_id_, "recharge");
    return;
  }
  const OpenShopSession& session = *open_shop();
  if (const auto refusal = CheckShopSession()) {
    RefuseShopRequest("recharge", *refusal);
    return;
  }
  auto plan = game::shop::PlanShopRecharge(*character_data_, *session.shop,
                                           position, util::NowUnixMillis());
  if (!plan) {
    RefuseShopRequest("recharge", plan.error());
    return;
  }
  ApplyInventoryChange(plan->change, false);
  if (plan->money != 0 && !IncMoney(plan->money, false)) {
    util::LogError("[Shop] {} money change {} failed after the recharge",
                   character_id_, plan->money);
  }
  socket_->SendPacket(net::packets::shop_dlg::ShopResult(
      game::shop::ShopResultCode::kRechargeSuccess, std::nullopt));
}

// Trunk (CTrunkDlg)

std::optional<uint64_t> User::BeginTrunkLoad(const OpenTrunkSession& session) {
  // A move in flight would answer into the new dialog, which disconnects it
  if (!std::holds_alternative<std::monostate>(npc_dialog_) ||
      trunk_save_ != TrunkSaveState::kSaved || mini_room_sn_ != 0 ||
      !in_field()) {
    util::LogDebug("[Trunk] {} cannot open a trunk now", character_id_);
    return std::nullopt;
  }
  npc_dialog_ =
      LoadingTrunkSession{.session = session, .load = ++trunk_load_seq_};
  return trunk_load_seq_;
}

void User::FinishTrunkLoad(const uint64_t load, const db::TrunkRows* rows) {
  const auto* loading = std::get_if<LoadingTrunkSession>(&npc_dialog_);
  if (loading == nullptr || loading->load != load) {
    return;
  }
  const OpenTrunkSession session = loading->session;
  npc_dialog_ = std::monostate{};
  if (rows == nullptr) {
    socket_->SendPacket(net::packets::user::UserChatMsg(
        net::packets::user::ChatLogType::kSystem,
        "The storage could not be opened. Please try again later."));
    return;
  }
  if (!in_field() ||
      field_->npc_pool().Find(session.npc_object_id) == nullptr) {
    return;
  }
  trunk_ = std::make_unique<world::trunk::Trunk>(*rows);
  npc_dialog_ = session;
  socket_->SendPacket(
      net::packets::trunk_dlg::OpenTrunkDlg(session.npc_template_id, *trunk_));
  util::LogDebug("[Trunk] {} opened the trunk at npc {}", character_id_,
                 session.npc_template_id);
}

void User::ReleaseIdleTrunk() {
  if (!trunk_open() && trunk_save_ == TrunkSaveState::kSaved) {
    trunk_.reset();
  }
}

void User::RefuseTrunkRequest(const world::trunk::TrunkRefusal& refusal) {
  util::LogDebug("[Trunk] {} refused ({}): {}", character_id_,
                 static_cast<int>(std::to_underlying(refusal.result)),
                 refusal.reason);
  // CTrunkDlg::OnPacket 0xDA2E90 result 15 always reads the body
  if (refusal.result == game::constants::TrunkResult::kSortItem) {
    socket_->SendPacket(net::packets::trunk_dlg::TrunkItems(
        refusal.result, *trunk_, game::constants::kTrunkFlagAll));
    return;
  }
  socket_->SendPacket(net::packets::trunk_dlg::TrunkRefused(refusal.result));
}

const OpenTrunkSession* User::CheckTrunkRequest(
    const game::constants::TrunkResult refusal,
    const std::chrono::steady_clock::time_point now) {
  // An unasked result disconnects, so these two answer with nothing
  const auto* open = std::get_if<OpenTrunkSession>(&npc_dialog_);
  if (open == nullptr || trunk_save_ == TrunkSaveState::kSaving) {
    util::LogDebug("[Trunk] {} sent a request with no dialog free",
                   character_id_);
    return nullptr;
  }
  if (!in_field() || field_->npc_pool().Find(open->npc_object_id) == nullptr) {
    RefuseTrunkRequest({.result = refusal, .reason = "the npc left the field"});
    return nullptr;
  }
  if (!TakeRequestBudget(
          {.burst = game::constants::kTrunkRequestBurst,
           .refill_per_second = game::constants::kTrunkRequestRefillPerSecond},
          trunk_request_budget_, trunk_request_refilled_, now)) {
    RefuseTrunkRequest({.result = refusal, .reason = "too many requests"});
    return nullptr;
  }
  return open;
}

std::optional<TrunkReply> User::OnTrunkGet(
    const uint8_t type, const uint8_t index,
    const std::chrono::steady_clock::time_point now) {
  using game::constants::TrunkResult;
  const OpenTrunkSession* session =
      CheckTrunkRequest(TrunkResult::kGetUnknown, now);
  if (session == nullptr) {
    return std::nullopt;
  }
  auto plan = world::trunk::PlanTrunkGet(
      *character_data_, *trunk_, type, index, session->cost_get,
      available_item_sns(), util::NowUnixMillis());
  if (!plan) {
    RefuseTrunkRequest(plan.error());
    return std::nullopt;
  }
  trunk_->Remove(type, index);
  ApplyInventoryChange(plan->change, false, nullptr, std::span(&plan->item, 1));
  if (plan->cost != 0 && !IncMoney(-plan->cost, false)) {
    util::LogError("[Trunk] {} money change {} failed after the get",
                   character_id_, -plan->cost);
  }
  util::LogDebug("[Item] trunk get char={} item={} cost={}", character_id_,
                 game::item::Base(plan->item.item).item_id, plan->cost);
  return TrunkReply{.result = TrunkResult::kGetSuccess,
                    .flags = game::constants::kTrunkFlagTypes[type - 1U]};
}

std::optional<TrunkReply> User::OnTrunkPut(
    const world::trunk::TrunkPutRequest& request,
    const std::chrono::steady_clock::time_point now) {
  using game::constants::TrunkResult;
  const OpenTrunkSession* session =
      CheckTrunkRequest(TrunkResult::kPutIncorrectRequest, now);
  if (session == nullptr) {
    return std::nullopt;
  }
  const int32_t cost = session->cost_put;
  auto plan =
      world::trunk::PlanTrunkPut(*character_data_, *trunk_, request, cost,
                                 available_item_sns(), util::NowUnixMillis());
  if (!plan) {
    RefuseTrunkRequest(plan.error());
    return std::nullopt;
  }
  if (plan->split) {
    plan->item.sn = item_sn_allocator_->Take();
    if (auto* bundle =
            std::get_if<game::item::ItemSlotBundle>(&plan->item.item)) {
      bundle->sn = plan->item.sn;
    }
  }
  ApplyInventoryChange(plan->change, false);
  if (cost != 0 && !IncMoney(-int64_t{cost}, false)) {
    util::LogError("[Trunk] {} money change {} failed after the put",
                   character_id_, -cost);
  }
  trunk_->Add(plan->type, std::move(plan->item));
  util::LogDebug("[Item] trunk put char={} item={} cost={}", character_id_,
                 request.item_id, cost);
  return TrunkReply{
      .result = TrunkResult::kPutSuccess,
      .flags = game::constants::kTrunkFlagTypes[plan->type - size_t{1}]};
}

std::optional<TrunkReply> User::OnTrunkSort(
    const std::chrono::steady_clock::time_point now) {
  using game::constants::TrunkResult;
  if (CheckTrunkRequest(TrunkResult::kSortItem, now) == nullptr) {
    return std::nullopt;
  }
  // Within the interval the list is sent again unsorted, to answer the request
  if (now - last_trunk_sort_ < game::constants::kTrunkSortInterval) {
    socket_->SendPacket(net::packets::trunk_dlg::TrunkItems(
        TrunkResult::kSortItem, *trunk_, game::constants::kTrunkFlagAll));
    return std::nullopt;
  }
  last_trunk_sort_ = now;
  trunk_->Sort();
  MarkDirty();
  return TrunkReply{.result = TrunkResult::kSortItem,
                    .flags = game::constants::kTrunkFlagAll};
}

std::optional<TrunkReply> User::OnTrunkMoney(
    const int64_t amount, const std::chrono::steady_clock::time_point now) {
  using game::constants::TrunkResult;
  if (CheckTrunkRequest(TrunkResult::kMoneyUnknown, now) == nullptr) {
    return std::nullopt;
  }
  const auto delta = world::trunk::PlanTrunkMoney(
      character_data_->character_stat().money, trunk_->money(), amount);
  if (!delta) {
    RefuseTrunkRequest(delta.error());
    return std::nullopt;
  }
  if (!IncMoney(*delta, false)) {
    RefuseTrunkRequest({.result = TrunkResult::kMoneyUnknown,
                        .reason = "the money change failed"});
    return std::nullopt;
  }
  trunk_->AddMoney(-*delta);
  util::LogDebug("[Item] trunk money char={} delta={}", character_id_, *delta);
  return TrunkReply{.result = TrunkResult::kMoneySuccess,
                    .flags = game::constants::kTrunkFlagMoney};
}

void User::CloseTrunk() {
  if (trunk_open()) {
    npc_dialog_ = std::monostate{};
  }
  ReleaseIdleTrunk();
}

void User::FinishSave(const uint64_t edit_seq, const bool committed) {
  if (saves_in_flight_ != 0) {
    --saves_in_flight_;
  }
  if (committed) {
    MarkSaved(edit_seq);
  }
}

uint64_t User::BeginTrunkSave() {
  trunk_save_ = TrunkSaveState::kSaving;
  return BeginSave();
}

void User::FinishTrunkSave(const TrunkReply& reply, const uint64_t edit_seq,
                           const bool committed) {
  trunk_save_ = committed ? TrunkSaveState::kSaved : TrunkSaveState::kUnsaved;
  FinishSave(edit_seq, committed);
  if (trunk_open() && trunk_ != nullptr) {
    socket_->SendPacket(net::packets::trunk_dlg::TrunkItems(
        reply.result, *trunk_, reply.flags));
  }
  if (!committed) {
    util::LogError("[Trunk] {} lost a save, closing so logout carries it",
                   character_id_);
    socket_->Close();
    return;
  }
  ReleaseIdleTrunk();
}

// Mini room (CMiniRoomBaseDlg)

void User::BroadcastAvatarModified(const bool coalesced) const {
  if (field_ == nullptr) {
    return;
  }
  const auto packet = net::packets::user_pool::UserAvatarModified(*this);
  if (coalesced) {
    field_->user_pool().BroadcastCoalesced(packet, this);
  } else {
    field_->user_pool().Broadcast(packet, this);
  }
  if (mini_room_sn_ != 0) {
    field_->mini_room_pool().UpdateMemoryGameAvatar(*this);
  }
}

bool User::TryMiniRoomRequest(const std::chrono::steady_clock::time_point now) {
  return TakeRequestBudget(
      {.burst = game::constants::kMiniRoomRequestBurst,
       .refill_per_second = game::constants::kMiniRoomRequestRefillPerSecond},
      mini_room_request_budget_, mini_room_request_refilled_, now);
}

game::character::MiniGameRecord User::MiniGameRecordOf(
    const int32_t game_id) const {
  using game::character::MiniGameRecord;
  const auto& records = character_data_->records().mini_game_records;
  const auto it = std::ranges::find(records, game_id, &MiniGameRecord::game_id);
  return it == records.end() ? MiniGameRecord{.game_id = game_id} : *it;
}

void User::AddMiniGameResult(const int32_t game_id,
                             const game::mini_room::MiniGameOutcome outcome) {
  using game::character::MiniGameRecord;
  using game::mini_room::MiniGameOutcome;
  auto& records = character_data_->mutable_records().mini_game_records;
  const auto it = std::ranges::find(records, game_id, &MiniGameRecord::game_id);
  MiniGameRecord& record =
      it == records.end()
          ? records.emplace_back(MiniGameRecord{.game_id = game_id})
          : *it;
  const auto add = [](int32_t& value, const int32_t amount) {
    value = util::ClampToInt32(static_cast<int64_t>(value) + amount);
  };
  switch (outcome) {
    case MiniGameOutcome::kWin:
      add(record.win, 1);
      add(record.score, game::constants::kMiniGameWinScore);
      break;
    case MiniGameOutcome::kDraw:
      add(record.draw, 1);
      add(record.score, game::constants::kMiniGameDrawScore);
      break;
    case MiniGameOutcome::kLose:
      add(record.lose, 1);
      break;
  }
  MarkDirty();
}

bool User::TryMiniRoomInvite(const std::chrono::steady_clock::time_point now) {
  if (now - last_mini_room_invite_ < game::constants::kMiniRoomInviteInterval) {
    return false;
  }
  last_mini_room_invite_ = now;
  return true;
}

void User::HoldItem(const game::inventory::InventoryType tab,
                    const int16_t position, const int32_t count) {
  using game::inventory::InventoryOperationType;
  game::inventory::Inventory& inventory =
      character_data_->mutable_inventory(tab);
  const game::inventory::InventoryItem* slot = inventory.Find(position);
  if (slot == nullptr) {
    ApplyInventoryChange({}, true);
    return;
  }
  const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&slot->item);
  const int32_t number = bundle != nullptr ? bundle->number : 1;
  inventory.Hold(position, count);
  game::inventory::InventoryChange change;
  std::ignore = change.Push(
      {.type = count < number ? InventoryOperationType::kUpdateQuantity
                              : InventoryOperationType::kRemove,
       .tab = tab,
       .position = position,
       .value = number - count,
       .client_only = true});
  ApplyInventoryChange(change, true);
}

void User::ReleaseHeldItems(
    const std::span<const game::mini_room::HeldOffer> offers,
    const bool excl_request_sent) {
  using game::inventory::InventoryOperationType;
  game::inventory::InventoryChange change;
  for (const game::mini_room::HeldOffer& offer : offers) {
    game::inventory::Inventory& inventory =
        character_data_->mutable_inventory(offer.tab);
    if (inventory.held(offer.position) == 0) {
      continue;
    }
    inventory.Release(offer.position);
    const game::inventory::InventoryItem* slot = inventory.Find(offer.position);
    if (slot == nullptr) {
      continue;
    }
    const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&slot->item);
    const int32_t number = bundle != nullptr ? bundle->number : 1;
    std::ignore = change.Push(
        {.type = offer.count < number ? InventoryOperationType::kUpdateQuantity
                                      : InventoryOperationType::kAdd,
         .tab = offer.tab,
         .position = offer.position,
         .value = number,
         .item_id = offer.item_id,
         .client_only = true});
  }
  if (!change.empty() || excl_request_sent) {
    ApplyInventoryChange(change, excl_request_sent);
  }
}

std::optional<game::inventory::InventoryItem> User::TakeHeldItem(
    const game::mini_room::HeldOffer& offer, const int32_t take) {
  if (!game::mini_room::IsOfferIntact(*character_data_, offer,
                                      util::NowUnixMillis())) {
    return std::nullopt;
  }
  game::inventory::Inventory& inventory =
      character_data_->mutable_inventory(offer.tab);
  game::inventory::InventoryItem stored = *inventory.Find(offer.position);
  auto* bundle = std::get_if<game::item::ItemSlotBundle>(&stored.item);
  const int32_t number = bundle != nullptr ? bundle->number : 1;
  if (take <= 0 || take > offer.count) {
    return std::nullopt;
  }
  if (take >= number) {
    inventory.Remove(offer.position);
    MarkDirty();
    return stored;
  }
  const std::optional<int64_t> sn = TakeSerialNumber();
  if (!sn) {
    return std::nullopt;
  }
  game::inventory::InventoryItem rest = stored;
  std::get<game::item::ItemSlotBundle>(rest.item).number =
      static_cast<uint16_t>(number - take);
  inventory.Put(std::move(rest));
  if (offer.count > take) {
    inventory.Hold(offer.position, offer.count - take);
  } else {
    inventory.Release(offer.position);
  }
  stored.sn = *sn;
  bundle->sn = *sn;
  bundle->number = static_cast<uint16_t>(take);
  MarkDirty();
  return stored;
}

bool User::PlaceItems(
    const std::span<const game::inventory::InventoryItem> items,
    const bool excl_request_sent) {
  std::vector<game::item::ItemSlot> slots;
  slots.reserve(items.size());
  for (const game::inventory::InventoryItem& item : items) {
    slots.push_back(item.item);
  }
  const auto change = game::inventory::PlanPlaceMany(*character_data_, slots);
  if (!change) {
    return false;
  }
  ApplyInventoryChange(*change, excl_request_sent, nullptr, items);
  return true;
}

bool User::TakeEntrustedShopPermit(const int16_t position,
                                   const int32_t item_id) {
  const bool matches = entrusted_shop_permit_ &&
                       entrusted_shop_permit_->first == position &&
                       entrusted_shop_permit_->second == item_id;
  entrusted_shop_permit_.reset();
  return matches;
}

uint64_t User::BeginMiniRoomSave() {
  ++mini_room_saves_in_flight_;
  return BeginSave();
}

void User::FinishMiniRoomSave(const uint64_t edit_seq, const bool committed) {
  if (mini_room_saves_in_flight_ != 0) {
    --mini_room_saves_in_flight_;
  }
  FinishSave(edit_seq, committed);
  if (committed) {
    return;
  }
  util::LogError("[MiniRoom] {} lost a save, closing so logout carries it",
                 character_id_);
  socket_->Close();
}

void User::OpenGuildNameInput() {
  socket_->SendPacket(net::packets::wvs_context::GuildResultMessage(
      net::packets::wvs_context::GuildResultType::kInputGuildName));
}

bool User::DisbandGuild() const {
  if (world_notifier_ == nullptr ||
      guild_membership_.grade != world::guild::GuildGrade::kMaster) {
    return false;
  }
  world_notifier_->OnGuildDisbandRequested(*this);
  return true;
}

void User::OpenGuildMarkInput() {
  socket_->SendPacket(net::packets::wvs_context::GuildResultMessage(
      net::packets::wvs_context::GuildResultType::kInputMark));
}

namespace {

using world::alliance::AllianceRefusal;

// The fee is in the snapshot, so it is saved with what it paid for
std::shared_ptr<CharacterSnapshot> MakePaidSnapshot(User& user) {
  return std::make_shared<CharacterSnapshot>(
      user.SnapshotCharacterData(std::chrono::steady_clock::now()));
}

bool IsAllianceMaster(const world::guild::GuildMembership& membership) {
  return membership.alliance_id != 0 &&
         membership.alliance_grade == world::guild::AllianceGrade::kMaster;
}

}  // namespace

AllianceRefusal User::CheckAllianceCreate(uint32_t* partner_id) const {
  if (world_notifier_ == nullptr || field_ == nullptr) {
    return AllianceRefusal::kUnavailable;
  }
  if (guild_membership_.grade != world::guild::GuildGrade::kMaster) {
    return AllianceRefusal::kNotGuildMaster;
  }
  if (guild_membership_.alliance_id != 0) {
    return AllianceRefusal::kInAlliance;
  }
  const auto& members = party_members_.character_ids;
  const auto is_set = [](const uint32_t id) { return id != 0; };
  if (party_members_.party_id == 0 ||
      std::ranges::count_if(members, is_set) != 2) {
    return AllianceRefusal::kNeedPartner;
  }
  const auto* const other = std::ranges::find_if(
      members,
      [this](const uint32_t id) { return id != 0 && id != character_id(); });
  const User* partner =
      other != members.end() ? field_->user_pool().Find(*other) : nullptr;
  if (partner == nullptr ||
      partner->guild_membership().grade != world::guild::GuildGrade::kMaster ||
      partner->guild_membership().guild_id == guild_membership_.guild_id) {
    return AllianceRefusal::kNeedPartner;
  }
  if (partner->guild_membership().alliance_id != 0) {
    return AllianceRefusal::kPartnerInAlliance;
  }
  if (character_data_->character_stat().money <
      game::constants::kAllianceCreateMoney) {
    return AllianceRefusal::kNotEnoughMoney;
  }
  if (partner_id != nullptr) {
    *partner_id = partner->character_id();
  }
  return AllianceRefusal::kNone;
}

AllianceRefusal User::CreateAlliance(const std::string_view name) {
  uint32_t partner_id = 0;
  if (const AllianceRefusal refusal = CheckAllianceCreate(&partner_id);
      refusal != AllianceRefusal::kNone) {
    return refusal;
  }
  if (!world::alliance::IsValidAllianceName(name)) {
    return AllianceRefusal::kInvalidName;
  }
  if (!IncMoney(-int64_t{game::constants::kAllianceCreateMoney}, false)) {
    return AllianceRefusal::kNotEnoughMoney;
  }
  world_notifier_->OnAllianceCreateRequested(
      *this, partner_id, std::string(name), MakePaidSnapshot(*this));
  return AllianceRefusal::kNone;
}

AllianceRefusal User::CheckAllianceCapacityRaise() const {
  if (world_notifier_ == nullptr) {
    return AllianceRefusal::kUnavailable;
  }
  if (!IsAllianceMaster(guild_membership_)) {
    return AllianceRefusal::kNotAllianceMaster;
  }
  if (guild_membership_.alliance_max_member_num >=
      game::constants::kAllianceMaxMembers) {
    return AllianceRefusal::kAllianceFull;
  }
  if (character_data_->character_stat().money <
      game::constants::kAllianceIncreaseMaxMembersMoney) {
    return AllianceRefusal::kNotEnoughMoney;
  }
  return AllianceRefusal::kNone;
}

AllianceRefusal User::IncreaseAllianceCapacity() {
  if (const AllianceRefusal refusal = CheckAllianceCapacityRaise();
      refusal != AllianceRefusal::kNone) {
    return refusal;
  }
  if (!IncMoney(-int64_t{game::constants::kAllianceIncreaseMaxMembersMoney},
                false)) {
    return AllianceRefusal::kNotEnoughMoney;
  }
  world_notifier_->OnAllianceCapacityRequested(*this, MakePaidSnapshot(*this));
  return AllianceRefusal::kNone;
}

AllianceRefusal User::ChangeAllianceName(const std::string_view name) const {
  if (world_notifier_ == nullptr) {
    return AllianceRefusal::kUnavailable;
  }
  if (!IsAllianceMaster(guild_membership_)) {
    return AllianceRefusal::kNotAllianceMaster;
  }
  if (!world::alliance::IsValidAllianceName(name)) {
    return AllianceRefusal::kInvalidName;
  }
  world_notifier_->OnAllianceNameChangeRequested(*this, std::string(name));
  return AllianceRefusal::kNone;
}

AllianceRefusal User::SetAllianceNotice(const std::string_view notice) const {
  if (world_notifier_ == nullptr) {
    return AllianceRefusal::kUnavailable;
  }
  const world::guild::AllianceGrade grade = guild_membership_.alliance_grade;
  if (guild_membership_.alliance_id == 0 ||
      (grade != world::guild::AllianceGrade::kMaster &&
       grade != world::guild::AllianceGrade::kSubMaster)) {
    return AllianceRefusal::kNotAllianceMaster;
  }
  if (!util::IsPrintableAscii(notice,
                              game::constants::kAllianceNoticeMaxLength)) {
    return AllianceRefusal::kInvalidName;
  }
  world_notifier_->OnAllianceNoticeRequested(*this, std::string(notice));
  return AllianceRefusal::kNone;
}

world::guild::GuildRefusal User::CheckGuildCapacityRaise() const {
  using world::guild::GuildRefusal;
  if (world_notifier_ == nullptr) {
    return GuildRefusal::kUnavailable;
  }
  if (guild_membership_.guild_id == 0 ||
      guild_membership_.grade != world::guild::GuildGrade::kMaster) {
    return GuildRefusal::kNotGuildMaster;
  }
  if (guild_membership_.max_member_num + game::constants::kGuildMaxMembersStep >
      game::constants::kGuildMaxMembers) {
    return GuildRefusal::kGuildFull;
  }
  if (character_data_->character_stat().money <
      game::constants::kGuildIncreaseMaxMembersMoney) {
    return GuildRefusal::kNotEnoughMoney;
  }
  return GuildRefusal::kNone;
}

world::guild::GuildRefusal User::IncreaseGuildCapacity() {
  using world::guild::GuildRefusal;
  if (const GuildRefusal refusal = CheckGuildCapacityRaise();
      refusal != GuildRefusal::kNone) {
    return refusal;
  }
  if (!IncMoney(-int64_t{game::constants::kGuildIncreaseMaxMembersMoney},
                false)) {
    return GuildRefusal::kNotEnoughMoney;
  }
  world_notifier_->OnGuildCapacityRequested(*this, MakePaidSnapshot(*this));
  return GuildRefusal::kNone;
}

world::guild::GuildRefusal User::ChangeGuildName(
    const std::string_view name) const {
  using world::guild::GuildRefusal;
  if (world_notifier_ == nullptr) {
    return GuildRefusal::kUnavailable;
  }
  if (guild_membership_.guild_id == 0 ||
      guild_membership_.grade != world::guild::GuildGrade::kMaster) {
    return GuildRefusal::kNotGuildMaster;
  }
  if (!world::guild::IsValidGuildName(name)) {
    return GuildRefusal::kInvalidName;
  }
  world_notifier_->OnGuildNameChangeRequested(*this, std::string(name));
  return GuildRefusal::kNone;
}

bool User::ShowGuildRanking() const {
  if (world_notifier_ == nullptr) {
    return false;
  }
  world_notifier_->OnGuildRankingRequested(*this);
  return true;
}

bool User::ShowDojangRanking() const {
  if (world_notifier_ == nullptr) {
    return false;
  }
  world_notifier_->OnDojangRankingRequested(*this);
  return true;
}

bool User::ClaimPendingMoney(const uint64_t request_id, const int64_t money) {
  const int64_t held = character_data_->character_stat().money;
  if (money <= 0 || money > game::constants::kMaxMoney - held ||
      !character_data_->AddPendingMoneyClaim(request_id)) {
    return false;
  }
  return IncMoney(money, false);
}

AllianceRefusal User::DisbandAlliance() const {
  if (world_notifier_ == nullptr) {
    return AllianceRefusal::kUnavailable;
  }
  if (!IsAllianceMaster(guild_membership_)) {
    return AllianceRefusal::kNotAllianceMaster;
  }
  world_notifier_->OnAllianceDestroyRequested(*this);
  return AllianceRefusal::kNone;
}

namespace {

namespace ec = game::constants;
using game::constants::ItemUpgradeResult;
using game::inventory::InventoryOperationType;
using game::item::UpgradeItemUseRequest;
using game::item::UpgradeTarget;
namespace enchant_packet = net::packets::equipment_enchant;
namespace hammer_packet = net::packets::gold_hammer;

[[nodiscard]] bool RollPercent(util::Rng& rng, const int32_t percent) {
  return rng.NextInt(1, ec::kMaxSuccessPercent) <= percent;
}

constexpr int16_t kZeroWeaponPosition = game::item::kZeroLapisPosition;

constexpr UserActivities kUpgradeBlockers{UserActivity::kShop,
                                          UserActivity::kTrunk};

}  // namespace

std::optional<std::string_view> User::CheckUpgradeRequest(
    const std::chrono::steady_clock::time_point now) {
  if (now - last_upgrade_request_ < ec::kUpgradeRequestInterval) {
    return "too fast";
  }
  last_upgrade_request_ = now;
  if (character_data_->character_stat().hp <= 0) {
    return "dead";
  }
  if (Busy(kUpgradeBlockers)) {
    return "a shop or trunk is open";
  }
  if (field_ == nullptr || field_->rng() == nullptr) {
    return "not in a field";
  }
  if (game::item::IsHubsvrCoreField(field_->field_id())) {
    return "hub field";
  }
  return std::nullopt;
}

std::expected<UpgradeTarget, std::string_view> User::FindUpgradeTarget(
    const int32_t position) const {
  if (position == 0 || position < std::numeric_limits<int16_t>::min() ||
      position > std::numeric_limits<int16_t>::max()) {
    return std::unexpected("bad equip position");
  }
  const game::inventory::InventoryItem* slot =
      character_data_->inventory(InventoryType::kEquip)
          .Find(static_cast<int16_t>(position));
  const auto* equip = slot != nullptr
                          ? std::get_if<game::item::ItemSlotEquip>(&slot->item)
                          : nullptr;
  if (equip == nullptr) {
    return std::unexpected("no equip at the position");
  }
  const wz::ItemTemplate* equip_item =
      wz::ItemInfo::Get().GetItem(equip->base.item_id);
  if (equip_item == nullptr) {
    return std::unexpected("equip has no template");
  }
  return UpgradeTarget{
      .equip = *equip,
      .equip_item = *equip_item,
      .indestructible =
          game::item::IsZeroWeaponPosition(position) &&
          game::item::FindZeroWeaponPair(*character_data_).has_value()};
}

game::item::UpgradeRates User::GetUpgradeRates() const {
  return {.item_upgrade_bonus_r = passive_skill_data_.item_upgrade_bonus_r,
          .item_cursed_protect_r = passive_skill_data_.item_cursed_protect_r,
          .item_tuc_protect_r = passive_skill_data_.item_tuc_protect_r};
}

int32_t User::GetHyperUpgradeFailStreak(const int64_t item_sn) const {
  return enchant_session_.fail_streak_sn == item_sn
             ? enchant_session_.fail_streak
             : 0;
}

void User::ApplyEquipUpgrade(const game::inventory::InventoryChange& scroll_use,
                             const int16_t equip_position,
                             const game::item::ItemSlotEquip* updated,
                             const bool excl) {
  game::inventory::InventoryChange change = scroll_use;
  game::inventory::Inventory& equips =
      character_data_->mutable_inventory(InventoryType::kEquip);
  const game::inventory::InventoryItem* found = equips.Find(equip_position);
  if (found == nullptr) {
    ApplyInventoryChange(change, excl);
    return;
  }
  std::optional<game::inventory::InventoryItem> zero_pair_item;
  if (game::item::IsZeroWeaponPosition(equip_position) &&
      game::item::FindZeroWeaponPair(*character_data_)) {
    if (updated == nullptr) {
      util::LogWarn("[Item] {} Zero weapon at {} kept instead of destroyed",
                    character_id_, equip_position);
      ApplyInventoryChange(change, excl);
      return;
    }
    zero_pair_item =
        *equips.Find(game::item::GetZeroWeaponPairPosition(equip_position));
  }
  if (character_data_->ex().memorial_cube_equip_position == equip_position &&
      character_data_->GetItem(InventoryType::kHeld,
                               game::inventory::kMemorialCubeItemPosition) !=
          nullptr) {
    ClearMemorialCube(true);
  }
  const int32_t item_id = game::item::Base(found->item).item_id;
  bool look_changed = false;
  game::inventory::InventoryOperation operation{
      .type = InventoryOperationType::kRemove,
      .tab = InventoryType::kEquip,
      .position = equip_position,
      .value = 0,
      .item_id = item_id};
  if (updated != nullptr) {
    game::inventory::InventoryItem item = *found;
    item.item = *updated;
    equips.Put(std::move(item));
    operation.type = InventoryOperationType::kAdd;
    operation.value = 1;
    operation.date_expire = updated->base.date_expire;
    operation.client_only = true;
  } else {
    look_changed = game::inventory::IsVisibleEquipPosition(equip_position);
  }
  if (!change.Push(operation)) {
    util::LogError("[Item] {} equip {} change did not fit", character_id_,
                   item_id);
  }
  const auto* pair_equip =
      zero_pair_item
          ? std::get_if<game::item::ItemSlotEquip>(&zero_pair_item->item)
          : nullptr;
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const wz::ItemTemplate* source_item =
      pair_equip != nullptr ? items.GetItem(updated->base.item_id) : nullptr;
  const wz::ItemTemplate* pair_item =
      pair_equip != nullptr ? items.GetItem(pair_equip->base.item_id) : nullptr;
  if (zero_pair_item && source_item != nullptr && pair_item != nullptr) {
    const game::item::ItemSlotEquip mirrored = game::item::MirrorZeroWeapon(
        *updated, *source_item, *pair_equip, *pair_item);
    zero_pair_item->item = mirrored;
    const int16_t pair_position = zero_pair_item->position;
    equips.Put(*std::move(zero_pair_item));
    if (!change.Push({.type = InventoryOperationType::kAdd,
                      .tab = InventoryType::kEquip,
                      .position = pair_position,
                      .value = 1,
                      .item_id = mirrored.base.item_id,
                      .date_expire = mirrored.base.date_expire,
                      .client_only = true})) {
      util::LogError("[Item] {} Zero weapon {} mirror did not fit",
                     character_id_, mirrored.base.item_id);
    }
  }
  MarkDirty();
  ApplyInventoryChange(change, excl);
  if (look_changed && field_ != nullptr) {
    BroadcastAvatarModified();
  }
}

void User::ShowItemUpgradeEffect(const UpgradeItemUseRequest& request,
                                 const int32_t equip_id,
                                 const ItemUpgradeResult result) {
  const net::OutPacket packet = net::packets::user::UserShowItemUpgradeEffect(
      character_id_, {.result = result,
                      .enchant_dlg = request.enchant_dlg,
                      .scroll_id = request.scroll_id,
                      .equip_id = equip_id,
                      .enchant_extra = request.enchant_extra});
  if (result == ItemUpgradeResult::kRefused || field_ == nullptr) {
    socket_->SendPacket(packet);
    return;
  }
  field_->user_pool().Broadcast(packet);
}

void User::RefuseUpgradeItemUse(const UpgradeItemUseRequest& request,
                                const std::string_view why) {
  util::LogDebug("[Item] {} upgrade item {} on {} refused: {}", character_id_,
                 request.scroll_id, request.equip_position, why);
  const auto target = FindUpgradeTarget(request.equip_position);
  ApplyInventoryChange({}, true);
  ShowItemUpgradeEffect(request, target ? target->equip.base.item_id : 0,
                        ItemUpgradeResult::kRefused);
}

void User::UseUpgradeScroll(const UpgradeItemUseRequest& request,
                            const InventoryType tab,
                            const std::chrono::steady_clock::time_point now) {
  if (const auto refused = CheckUpgradeRequest(now)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const game::inventory::InventoryItem* slot =
      character_data_->inventory(tab).Find(request.scroll_position);
  const auto* scroll_slot =
      slot != nullptr ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                      : nullptr;
  if (scroll_slot == nullptr ||
      scroll_slot->base.item_id != request.scroll_id) {
    RefuseUpgradeItemUse(request, "scroll not at the position");
    return;
  }
  const wz::ItemTemplate* scroll =
      wz::ItemInfo::Get().GetItem(request.scroll_id);
  if (scroll == nullptr ||
      (tab != InventoryType::kCash && scroll->cash() != 0)) {
    RefuseUpgradeItemUse(request, "scroll has no template or is cash");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          *character_data_, request.equip_position, kZeroWeaponPosition)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const auto target = FindUpgradeTarget(request.equip_position);
  if (!target) {
    RefuseUpgradeItemUse(request, target.error());
    return;
  }
  const bool scroll_protected =
      (scroll_slot->attribute & game::item::kProtectedAttribute) != 0;
  if (const auto refused = game::item::CheckModifyEquipItem(
          *scroll, scroll_protected, *target)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const int32_t equip_id = target->equip.base.item_id;
  const game::item::UpgradeOutcome outcome = game::item::UseUpgradeItem(
      *scroll, *target, GetUpgradeRates(), *field_->rng());
  game::inventory::InventoryChange scroll_use;
  if (outcome.consume_scroll) {
    const auto used =
        game::inventory::PlanUse(*character_data_, tab, request.scroll_position,
                                 request.scroll_id, 1, util::NowUnixMillis());
    if (!used) {
      RefuseUpgradeItemUse(request, "scroll cannot be used");
      return;
    }
    scroll_use = *used;
  }
  util::LogDebug("[Item] {} scroll {} on {}: result {}", character_id_,
                 request.scroll_id, equip_id,
                 static_cast<int>(std::to_underlying(outcome.result)));
  ApplyEquipUpgrade(scroll_use, request.equip_position,
                    outcome.result == ItemUpgradeResult::kDestroyed
                        ? nullptr
                        : &outcome.equip,
                    true);
  ShowItemUpgradeEffect(request, equip_id, outcome.result);
}

void User::OnUpgradeItemUseRequest(
    const UpgradeItemUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  UseUpgradeScroll(request, InventoryType::kConsume, now);
}

void User::OnCashInnocentItemUseRequest(
    const UpgradeItemUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (!game::item::IsInnocentUpgradeItem(request.scroll_id)) {
    RefuseUpgradeItemUse(request, "not an Innocence item");
    return;
  }
  UseUpgradeScroll(request, InventoryType::kCash, now);
}

void User::OnUpgradeAssistItemUseRequest(
    const UpgradeItemUseRequest& request, const bool cash,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} assist {} on {} refused: {}", character_id_,
                   request.scroll_id, request.equip_position, why);
    ApplyInventoryChange({}, true);
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    refuse(*refused);
    return;
  }
  const InventoryType tab =
      cash ? InventoryType::kCash : InventoryType::kConsume;
  if (game::item::GetInventoryType(request.scroll_id) != tab) {
    refuse("assist item from the wrong tab");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          *character_data_, request.equip_position, kZeroWeaponPosition)) {
    refuse(*refused);
    return;
  }
  const auto target = FindUpgradeTarget(request.equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  if (const auto refused =
          game::item::CheckUpgradeAssist(request.scroll_id, *target)) {
    refuse(*refused);
    return;
  }
  const auto used =
      game::inventory::PlanUse(*character_data_, tab, request.scroll_position,
                               request.scroll_id, 1, util::NowUnixMillis());
  if (!used) {
    refuse("assist item not at the position");
    return;
  }
  game::item::ItemSlotEquip updated = target->equip;
  updated.item.attribute = static_cast<int16_t>(
      updated.item.attribute |
      game::item::GetUpgradeAssistAttribute(request.scroll_id));
  ApplyEquipUpgrade(*used, request.equip_position, &updated, true);
}

void User::OnHyperUpgradeItemUseRequest(
    const UpgradeItemUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (const auto refused = CheckUpgradeRequest(now)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const game::inventory::InventoryItem* slot =
      character_data_->inventory(InventoryType::kConsume)
          .Find(request.scroll_position);
  const auto* scroll_slot =
      slot != nullptr ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                      : nullptr;
  const wz::ItemTemplate* scroll =
      wz::ItemInfo::Get().GetItem(request.scroll_id);
  if (scroll_slot == nullptr ||
      scroll_slot->base.item_id != request.scroll_id || scroll == nullptr) {
    RefuseUpgradeItemUse(request, "star scroll not at the position");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          *character_data_, request.equip_position, kZeroWeaponPosition)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const auto target = FindUpgradeTarget(request.equip_position);
  if (!target) {
    RefuseUpgradeItemUse(request, target.error());
    return;
  }
  const bool scroll_protected =
      (scroll_slot->attribute & game::item::kProtectedAttribute) != 0;
  if (const auto refused = game::item::CheckHyperModifyEquipItem(
          *scroll, scroll_protected, *target)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const auto used = game::inventory::PlanUse(
      *character_data_, InventoryType::kConsume, request.scroll_position,
      request.scroll_id, 1, util::NowUnixMillis());
  if (!used) {
    RefuseUpgradeItemUse(request, "star scroll cannot be used");
    return;
  }
  const int32_t equip_id = target->equip.base.item_id;
  const game::item::UpgradeOutcome outcome =
      game::item::UseHyperUpgradeItem(*scroll, *target, *field_->rng());
  util::LogDebug("[Item] {} star scroll {} on {}: result {}", character_id_,
                 request.scroll_id, equip_id,
                 static_cast<int>(std::to_underlying(outcome.result)));
  ApplyEquipUpgrade(*used, request.equip_position,
                    outcome.result == ItemUpgradeResult::kDestroyed
                        ? nullptr
                        : &outcome.equip,
                    true);
  ShowItemUpgradeEffect(request, equip_id, outcome.result);
}

void User::OnExItemUpgradeItemUseRequest(
    const UpgradeItemUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (const auto refused = CheckUpgradeRequest(now)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const game::inventory::InventoryItem* slot =
      character_data_->inventory(InventoryType::kConsume)
          .Find(request.scroll_position);
  const auto* flame_slot =
      slot != nullptr ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                      : nullptr;
  const wz::ItemTemplate* flame =
      wz::ItemInfo::Get().GetItem(request.scroll_id);
  if (flame_slot == nullptr || flame_slot->base.item_id != request.scroll_id ||
      flame == nullptr) {
    RefuseUpgradeItemUse(request, "flame not at the position");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          *character_data_, request.equip_position,
          game::item::kZeroLazuliPosition)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const auto target = FindUpgradeTarget(request.equip_position);
  if (!target) {
    RefuseUpgradeItemUse(request, target.error());
    return;
  }
  const bool flame_protected =
      (flame_slot->attribute & game::item::kProtectedAttribute) != 0;
  if (const auto refused = game::item::CheckUpgradeToExItemEquipItem(
          *flame, flame_protected, *target,
          character_data_->character_stat().job)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const int32_t equip_id = target->equip.base.item_id;
  const int64_t old_lines = target->equip.item.ex_grade_option;
  if (!game::item::DecodeExGradeOption(old_lines)) {
    util::LogWarn("[Item] {} equip {} flame lines {} do not decode, replaced",
                  character_id_, equip_id, old_lines);
  }
  const auto outcome =
      game::item::UseExItemUpgradeItem(*flame, *target, *field_->rng());
  if (!outcome) {
    RefuseUpgradeItemUse(request, outcome.error());
    return;
  }
  const auto used = game::inventory::PlanUse(
      *character_data_, InventoryType::kConsume, request.scroll_position,
      request.scroll_id, 1, util::NowUnixMillis());
  if (!used) {
    RefuseUpgradeItemUse(request, "flame cannot be used");
    return;
  }
  util::LogDebug("[Item] {} flame {} on {}: lines {}", character_id_,
                 request.scroll_id, equip_id,
                 outcome->equip.item.ex_grade_option);
  ApplyEquipUpgrade(*used, request.equip_position, &outcome->equip, true);
  ShowItemUpgradeEffect(request, equip_id, outcome->result);
}

namespace {

using game::item::CubeCashSlotItemType;
namespace cube_packet = net::packets::wvs_context;

// CWhiteAdditionalCubeDlg and CMemorialCubeDlg results CP 218 sends
enum class MemorialCubeChoice : uint16_t {
  kAfter = 6,
  kBefore = 7,
};

// CUIAdditionalSlotExtend takes the 20482xx Bonus Potential Stamps
[[nodiscard]] constexpr bool IsAdditionalSlotExtendItem(const int32_t item_id) {
  return item_id / 100 == 20482;
}

// LP 452 for the Memory Cube, LP 453 for the bonus cube, else LP 450
[[nodiscard]] net::OutPacket MakeCubeEffect(const uint32_t character_id,
                                            const int32_t cube_id,
                                            const bool success) {
  namespace user_packet = net::packets::user;
  switch (game::item::GetCubeCashSlotItemType(cube_id)) {
    case CubeCashSlotItemType::kMemorialCube:
      return user_packet::UserShowItemMemorialCubeEffect(character_id, success,
                                                         cube_id);
    case CubeCashSlotItemType::kAdditionalUnrelease:
      return user_packet::UserShowItemAdditionalUnReleaseEffect(
          character_id, success, cube_id);
    default:
      return user_packet::UserShowItemUnreleaseEffect(character_id, success,
                                                      cube_id);
  }
}

[[nodiscard]] bool IsMemorialCube(const int32_t cube_id) {
  const CubeCashSlotItemType type =
      game::item::GetCubeCashSlotItemType(cube_id);
  return type == CubeCashSlotItemType::kWhiteCube ||
         type == CubeCashSlotItemType::kMemorialCube;
}

// The item used up and, for a cash cube, its fragment in one change
[[nodiscard]] std::expected<game::inventory::InventoryChange,
                            game::inventory::InventoryError>
PlanCubeUse(const game::character::CharacterData& character,
            const InventoryType tab, const int16_t position,
            const int32_t item_id, const bool fragment,
            const size_t available_sns) {
  auto used = game::inventory::PlanUse(character, tab, position, item_id, 1,
                                       util::NowUnixMillis());
  if (!used || !fragment) {
    return used;
  }
  game::inventory::PlanBuilder builder(character);
  builder.Add(game::item::GetCubeBonusItemId(item_id), 1, 0);
  const auto bonus = builder.Finish(available_sns);
  if (!bonus) {
    return std::unexpected(bonus.error());
  }
  for (const game::inventory::InventoryOperation& operation :
       bonus->operations()) {
    if (!used->Push(operation)) {
      return std::unexpected(
          game::inventory::InventoryError::kTooManyOperations);
    }
  }
  return used;
}

}  // namespace

int64_t User::GetItemReleaseFee(const UpgradeTarget& target) const {
  return game::item::GetItemReleaseCostAppliedGlass(
      game::item::GetPotentialLevel(target.equip, target.equip_item),
      game::item::GetMagnifyingGlassesIdFromInsight(basic_stat_.insight));
}

void User::ShowCubeEffect(const int32_t cube_id, const bool success) {
  const net::OutPacket packet = MakeCubeEffect(character_id_, cube_id, success);
  if (!success || field_ == nullptr) {
    socket_->SendPacket(packet);
    return;
  }
  field_->user_pool().Broadcast(packet);
}

void User::RefuseCube(const int32_t cube_id, const int32_t equip_position,
                      const std::string_view why, const bool inventory_full) {
  util::LogDebug("[Item] {} cube {} on {} refused: {}", character_id_, cube_id,
                 equip_position, why);
  ApplyInventoryChange({}, true);
  if (game::item::IsCashCube(cube_id) && !inventory_full) {
    return;
  }
  ShowCubeEffect(cube_id, false);
}

void User::ClearMemorialCube(const bool send) {
  character_data_->mutable_inventory(InventoryType::kHeld)
      .Remove(game::inventory::kMemorialCubeItemPosition);
  auto& ex = character_data_->mutable_ex();
  ex.memorial_cube_item_id = 0;
  ex.memorial_cube_equip_position = 0;
  MarkDirty();
  if (send) {
    socket_->SendPacket(cube_packet::MemorialCubeModified({}));
  }
}

void User::UseCubeItem(const InventoryType tab, const int16_t cube_position,
                       const int32_t cube_id, const int32_t equip_position,
                       const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why,
                          const bool inventory_full = false) {
    RefuseCube(cube_id, equip_position, why, inventory_full);
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    refuse(*refused);
    return;
  }
  const CubeCashSlotItemType type =
      game::item::GetCubeCashSlotItemType(cube_id);
  const bool cash = tab == InventoryType::kCash;
  if (cash ? type == CubeCashSlotItemType::kNone
           : !game::item::IsFreeMiracleCubeItem(cube_id)) {
    refuse("not a cube");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          *character_data_, equip_position, kZeroWeaponPosition)) {
    refuse(*refused);
    return;
  }
  const wz::ItemTemplate* cube = wz::ItemInfo::Get().GetItem(cube_id);
  const game::item::ItemSlot* slot =
      character_data_->GetItem(tab, cube_position);
  if (cube == nullptr || slot == nullptr ||
      game::item::Base(*slot).item_id != cube_id) {
    refuse("cube not at the position");
    return;
  }
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  const bool additional = type == CubeCashSlotItemType::kAdditionalUnrelease;
  if (const auto refused =
          additional ? game::item::CheckAdditionalUnRelease(*target)
                     : game::item::CheckUnReleaseEquipItem(*cube, *target)) {
    refuse(*refused);
    return;
  }
  const int64_t fee =
      game::item::IsCashCube(cube_id) ? GetItemReleaseFee(*target) : 0;
  if (character_data_->character_stat().money < fee) {
    refuse("not enough meso for the reveal fee");
    return;
  }
  const bool memorial = IsMemorialCube(cube_id);
  const size_t held_sns = memorial ? 1 : 0;
  const size_t sns = available_item_sns();
  if (sns < held_sns) {
    refuse("no item serial free");
    return;
  }
  const auto change = PlanCubeUse(*character_data_, tab, cube_position, cube_id,
                                  cash, sns - held_sns);
  if (!change) {
    refuse("cube or fragment does not fit",
           change.error() == game::inventory::InventoryError::kInventoryFull);
    return;
  }
  const int64_t equip_sn = target->equip.sn;
  const auto position = static_cast<int16_t>(equip_position);
  game::item::CubeOutcome outcome =
      game::item::RollCube(cube_id, *target, *field_->rng());
  if (cube_id == game::item::kHermesCubeItemId) {
    outcome.equip.item.attribute = static_cast<int16_t>(
        outcome.equip.item.attribute | game::item::kBindedAttribute);
  }
  util::LogDebug("[Item] {} cube {} on {}: grade 0x{:X} -> 0x{:X}",
                 character_id_, cube_id, equip_position,
                 target->equip.option.grade, outcome.equip.option.grade);
  if (fee > 0 && !IncMoney(-fee, false)) {
    util::LogError("[Item] {} cube {} fee {} not charged", character_id_,
                   cube_id, fee);
  }
  if (!memorial) {
    ApplyEquipUpgrade(*change, position, &outcome.equip, true);
    if (type == CubeCashSlotItemType::kInGameCube) {
      socket_->SendPacket(net::packets::user::UserRedCubeResult(
          character_id_, outcome.grade_up, cube_id, position, outcome.equip));
    }
    ShowCubeEffect(cube_id, true);
    return;
  }
  if (character_data_->GetItem(InventoryType::kHeld,
                               game::inventory::kMemorialCubeItemPosition) !=
      nullptr) {
    ClearMemorialCube(false);
  }
  const std::optional<int64_t> held_sn = TakeSerialNumber();
  if (!held_sn) {
    util::LogError("[Item] {} cube {} lost its held serial", character_id_,
                   cube_id);
    ApplyInventoryChange(*change, true);
    return;
  }
  game::item::ItemSlotEquip held = outcome.equip;
  held.sn = *held_sn;
  character_data_->mutable_inventory(InventoryType::kHeld)
      .Put({.position = game::inventory::kMemorialCubeItemPosition,
            .sn = *held_sn,
            .item = held});
  auto& ex = character_data_->mutable_ex();
  ex.memorial_cube_item_id = cube_id;
  ex.memorial_cube_equip_position = equip_position;
  MarkDirty();
  ApplyInventoryChange(*change, true);
  const cube_packet::MemorialCubeInfo info{.item = &held,
                                           .equip_sn = equip_sn,
                                           .cube_item_id = cube_id,
                                           .equip_position = equip_position};
  const auto token = static_cast<uint64_t>(equip_sn);
  socket_->SendPacket(type == CubeCashSlotItemType::kWhiteCube
                          ? cube_packet::WhiteAddtionalCubeResult(token, info)
                          : cube_packet::MemorialCubeResult(token, info));
  socket_->SendPacket(cube_packet::MemorialCubeModified(info));
}

void User::OnCubeItemUseRequest(
    const int16_t cube_position, const int32_t cube_id,
    const int32_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  const CubeCashSlotItemType type =
      game::item::GetCubeCashSlotItemType(cube_id);
  if (type == CubeCashSlotItemType::kItemOptionSlotExtend ||
      type == CubeCashSlotItemType::kPerfectItemOptionSlotExtend) {
    UseItemSlotExtendItem(InventoryType::kCash, cube_position, cube_id,
                          equip_position, false, now);
    return;
  }
  UseCubeItem(InventoryType::kCash, cube_position, cube_id, equip_position,
              now);
}

void User::OnFreeCubeItemUseRequest(
    const int16_t cube_position, const int16_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  const game::item::ItemSlot* slot =
      character_data_->GetItem(InventoryType::kConsume, cube_position);
  UseCubeItem(InventoryType::kConsume, cube_position,
              slot != nullptr ? game::item::Base(*slot).item_id : 0,
              equip_position, now);
}

std::optional<std::string_view> User::CheckCharacterPotentialRequest() const {
  if (field_ == nullptr || field_->rng() == nullptr) {
    return "not in a field";
  }
  if (dead()) {
    return "dead";
  }
  const std::span<const game::character::CharacterPotentialSkill> lines =
      character_data_->records().character_potential_skills;
  if (lines.empty() ||
      lines.size() > game::character::kMaxCharacterPotentialLines) {
    return "no line to reconfigure";
  }
  if (!game::character::GetCharacterPotentialGrade(lines)) {
    return "lines out of key order";
  }
  return std::nullopt;
}

void User::OnCharacterPotentialItemUse(const int32_t item_id,
                                       const int32_t position) {
  if (position <= 0 || position > std::numeric_limits<int16_t>::max()) {
    util::LogDebug("[InnerAbility] {} circulator {} refused: position {}",
                   character_id_, item_id, position);
    ApplyInventoryChange({}, true);
    return;
  }
  UseCirculatorItem(InventoryType::kConsume, static_cast<int16_t>(position),
                    item_id);
}

void User::OnMiracleCirculatorUse(const int16_t position,
                                  const int32_t item_id) {
  UseCirculatorItem(InventoryType::kCash, position, item_id);
}

void User::UseCirculatorItem(const InventoryType tab, const int16_t position,
                             const int32_t item_id) {
  using game::character::CharacterPotentialGrade;
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[InnerAbility] {} circulator {} at {} refused: {}",
                   character_id_, item_id, position, why);
    ApplyInventoryChange({}, true);
  };
  if (const auto refused = CheckCharacterPotentialRequest()) {
    refuse(*refused);
    return;
  }
  const bool cash = tab == InventoryType::kCash;
  if (cash ? !game::character::IsMiracleCirculatorItem(item_id)
           : !game::character::IsAbilityCirculatorItem(item_id)) {
    refuse("not a circulator of this tab");
    return;
  }
  const std::span<const game::character::CharacterPotentialSkill> lines =
      character_data_->records().character_potential_skills;
  const uint8_t grade =
      game::character::GetCharacterPotentialGrade(lines).value_or(0);
  if (!cash && grade >= static_cast<uint8_t>(std::to_underlying(
                            CharacterPotentialGrade::kLegendary))) {
    refuse("legendary, StringPool 10051");
    return;
  }
  if (cash && grade < static_cast<uint8_t>(
                          std::to_underlying(CharacterPotentialGrade::kEpic))) {
    refuse("below epic, StringPool 10052");
    return;
  }
  const game::item::ItemSlot* slot = character_data_->GetItem(tab, position);
  if (slot == nullptr || game::item::Base(*slot).item_id != item_id) {
    refuse("circulator not at the position");
    return;
  }
  const auto change = game::inventory::PlanUse(
      *character_data_, tab, position, item_id, 1, util::NowUnixMillis());
  if (!change) {
    refuse("circulator cannot be used");
    return;
  }
  ApplyInventoryChange(*change, true);
  const game::character::CharacterPotentialLines rolled =
      game::character::RollCharacterPotentialReset(
          lines,
          cash ? game::character::CharacterPotentialReset::kMiracleCirculator
               : game::character::CharacterPotentialReset::kAbilityCirculator,
          false, {}, *field_->rng());
  ApplyCharacterPotentialLines(rolled.view(), true);
  util::LogInfo("[InnerAbility] {} used circulator {}: grade {} -> {}",
                character_id_, item_id, grade,
                game::character::GetCharacterPotentialGrade(
                    character_data_->records().character_potential_skills)
                    .value_or(0));
}

void User::OnCharacterPotentialUiUse(
    const int32_t rank_lock, const std::span<const int32_t> locked_positions) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug(
        "[InnerAbility] {} honor reset (rank lock {}, {} locks) "
        "refused: {}",
        character_id_, rank_lock, locked_positions.size(), why);
    socket_->SendPacket(
        net::packets::wvs_context::CharacterPotentialSetUnlock());
  };
  if (const auto refused = CheckCharacterPotentialRequest()) {
    refuse(*refused);
    return;
  }
  const std::span<const game::character::CharacterPotentialSkill> lines =
      character_data_->records().character_potential_skills;
  const uint8_t grade =
      game::character::GetCharacterPotentialGrade(lines).value_or(0);
  if (rank_lock != 0 && rank_lock != int32_t{grade}) {
    refuse("rank lock is not the current rank");
    return;
  }
  if (!locked_positions.empty() &&
      (rank_lock == 0 || locked_positions.size() >= lines.size())) {
    refuse("too many locks or no rank lock, StringPool 10054 / 10056");
    return;
  }
  for (size_t index = 0; index < locked_positions.size(); ++index) {
    const int32_t pos = locked_positions[index];
    if (!std::ranges::contains(
            lines, pos, [](const auto& line) { return int32_t{line.pos}; }) ||
        std::ranges::contains(locked_positions.first(index), pos)) {
      refuse("a lock is not a line");
      return;
    }
  }
  const int32_t cost = wz::InnerAbilityInfo::Get().GetResetHonorExp(
      rank_lock, static_cast<int32_t>(locked_positions.size()));
  game::character::CharacterDataEx& ex = character_data_->mutable_ex();
  if (ex.honor_exp < cost) {
    refuse("not enough Honor EXP, StringPool 10055");
    return;
  }
  ex.honor_exp -= cost;
  socket_->SendPacket(
      net::packets::wvs_context::CharacterHonorExp(ex.honor_exp));
  const game::character::CharacterPotentialLines rolled =
      game::character::RollCharacterPotentialReset(
          lines, game::character::CharacterPotentialReset::kHonor,
          rank_lock != 0, locked_positions, *field_->rng());
  ApplyCharacterPotentialLines(rolled.view(), true);
  util::LogInfo("[InnerAbility] {} honor reset for {}: grade {} -> {}",
                character_id_, cost, grade,
                game::character::GetCharacterPotentialGrade(
                    character_data_->records().character_potential_skills)
                    .value_or(0));
}

bool User::UnlockCharacterPotentialLine() {
  util::Rng* rng = field_ != nullptr ? field_->rng() : nullptr;
  const std::span<const game::character::CharacterPotentialSkill> lines =
      character_data_->records().character_potential_skills;
  if (rng == nullptr ||
      (!lines.empty() && !game::character::GetCharacterPotentialGrade(lines))) {
    return false;
  }
  const std::optional<game::character::CharacterPotentialSkill> line =
      game::character::RollNewCharacterPotentialLine(lines, *rng);
  if (!line) {
    return false;
  }
  ApplyCharacterPotentialLines(std::span(&*line, 1), false);
  util::LogInfo("[InnerAbility] {} unlocked line {}: {} level {} grade {}",
                character_id_, line->pos, line->skill_id, line->skill_level,
                line->grade);
  return true;
}

bool User::SetCharacterPotentialLine(
    const game::character::CharacterPotentialSkill& line) {
  const std::span<const game::character::CharacterPotentialSkill> lines =
      character_data_->records().character_potential_skills;
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(line.skill_id);
  const bool pooled = game::constants::GetInnerAbilityIndex(line.skill_id) >= 0;
  if (line.pos < game::character::kFirstCharacterPotentialPos ||
      line.pos > std::min(lines.size() + 1,
                          game::character::kMaxCharacterPotentialLines) ||
      skill == nullptr || !pooled || line.skill_level < 1 ||
      line.skill_level > skill->max_level() ||
      line.grade > static_cast<uint8_t>(std::to_underlying(
                       game::character::CharacterPotentialGrade::kLegendary))) {
    return false;
  }
  ApplyCharacterPotentialLines(std::span(&line, 1), false);
  return true;
}

void User::ClearCharacterPotentialLines() {
  character_data_->mutable_records().character_potential_skills.clear();
  MarkDirty();
  socket_->SendPacket(net::packets::wvs_context::CharacterPotentialResetAll());
  ValidateStat();
}

void User::ApplyCharacterPotentialLines(
    const std::span<const game::character::CharacterPotentialSkill> lines,
    const bool excl_unlock) {
  std::vector<game::character::CharacterPotentialSkill>& records =
      character_data_->mutable_records().character_potential_skills;
  for (size_t index = 0; index < lines.size(); ++index) {
    const game::character::CharacterPotentialSkill& line = lines[index];
    const auto found = std::ranges::find(
        records, line.pos, &game::character::CharacterPotentialSkill::pos);
    if (found != records.end()) {
      *found = line;
    } else {
      records.insert(std::ranges::upper_bound(
                         records, line.pos, {},
                         &game::character::CharacterPotentialSkill::pos),
                     line);
    }
    socket_->SendPacket(net::packets::wvs_context::CharacterPotentialSet(
        line, excl_unlock, index + 1 == lines.size()));
  }
  MarkDirty();
  ValidateStat();
}

void User::UseItemSlotExtendItem(
    const InventoryType tab, const int16_t stamp_position,
    const int32_t stamp_id, const int32_t equip_position, const bool additional,
    const std::chrono::steady_clock::time_point now) {
  namespace user_packet = net::packets::user;
  const auto show = [&](const bool success, const bool destroyed) {
    const net::OutPacket packet =
        additional ? user_packet::UserShowItemAdditionalSlotExtendEffect(
                         character_id_, success, stamp_id, destroyed)
                   : user_packet::UserShowItemUnreleaseEffect(
                         character_id_, success, stamp_id);
    if (!success || field_ == nullptr) {
      socket_->SendPacket(packet);
      return;
    }
    field_->user_pool().Broadcast(packet);
  };
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} stamp {} on {} refused: {}", character_id_,
                   stamp_id, equip_position, why);
    ApplyInventoryChange({}, true);
    show(false, false);
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    refuse(*refused);
    return;
  }
  const bool cash = tab == InventoryType::kCash;
  const bool family =
      additional ? IsAdditionalSlotExtendItem(stamp_id)
                 : game::item::IsItemOptionSlotExtendItem(stamp_id) ||
                       (cash &&
                        game::item::GetCubeCashSlotItemType(stamp_id) ==
                            CubeCashSlotItemType::kPerfectItemOptionSlotExtend);
  if (!family || game::item::GetInventoryType(stamp_id) != tab) {
    refuse("not a stamp of this request");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          *character_data_, equip_position, kZeroWeaponPosition)) {
    refuse(*refused);
    return;
  }
  const wz::ItemTemplate* stamp = wz::ItemInfo::Get().GetItem(stamp_id);
  const game::item::ItemSlot* slot =
      character_data_->GetItem(tab, stamp_position);
  if (stamp == nullptr || slot == nullptr ||
      game::item::Base(*slot).item_id != stamp_id) {
    refuse("stamp not at the position");
    return;
  }
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  if (const auto refused =
          game::item::CheckItemOptionSlotExtend(additional, *target)) {
    refuse(*refused);
    return;
  }
  const bool fragment =
      cash && !game::item::IsItemOptionSlotExtendItem(stamp_id);
  const auto change = PlanCubeUse(*character_data_, tab, stamp_position,
                                  stamp_id, fragment, available_item_sns());
  if (!change) {
    refuse("stamp or fragment does not fit");
    return;
  }
  const auto position = static_cast<int16_t>(equip_position);
  const game::item::SlotExtendOutcome outcome =
      game::item::UseItemOptionSlotExtend(*stamp, additional, *target,
                                          *field_->rng());
  util::LogDebug("[Item] {} stamp {} on {}: success {} destroyed {}",
                 character_id_, stamp_id, equip_position, outcome.success,
                 outcome.destroyed);
  if (outcome.destroyed) {
    ApplyEquipUpgrade(*change, position, nullptr, true);
  } else if (outcome.success) {
    ApplyEquipUpgrade(*change, position, &outcome.equip, true);
  } else {
    ApplyInventoryChange(*change, true);
  }
  show(outcome.success, outcome.destroyed);
}

void User::OnItemSlotExtendItemUseRequest(
    const int16_t stamp_position, const int16_t equip_position,
    const bool additional, const std::chrono::steady_clock::time_point now) {
  const game::item::ItemSlot* slot =
      character_data_->GetItem(InventoryType::kConsume, stamp_position);
  UseItemSlotExtendItem(InventoryType::kConsume, stamp_position,
                        slot != nullptr ? game::item::Base(*slot).item_id : 0,
                        equip_position, additional, now);
}

void User::OnItemReleaseRequest(
    const int16_t glass_position, const int16_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} reveal at {} with {} refused: {}", character_id_,
                   equip_position, glass_position, why);
    ApplyInventoryChange({}, true);
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    refuse(*refused);
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          *character_data_, equip_position, kZeroWeaponPosition)) {
    refuse(*refused);
    return;
  }
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  const bool insight = glass_position == game::item::kInsightReleaseSlot;
  int32_t glass_id = 0;
  int64_t fee = 0;
  if (insight) {
    fee = GetItemReleaseFee(*target);
    if (character_data_->character_stat().money < fee) {
      refuse("not enough meso");
      return;
    }
  } else {
    const game::item::ItemSlot* slot =
        character_data_->GetItem(InventoryType::kConsume, glass_position);
    const auto* glass = slot != nullptr
                            ? std::get_if<game::item::ItemSlotBundle>(slot)
                            : nullptr;
    if (glass == nullptr || !game::item::IsReleaseItem(glass->base.item_id)) {
      refuse("no glass at the position");
      return;
    }
    if ((glass->attribute & game::item::kProtectedAttribute) != 0) {
      refuse("glass sealed");
      return;
    }
    glass_id = glass->base.item_id;
    if (game::item::GetItemReleaseCostAppliedGlass(
            game::item::GetPotentialLevel(target->equip, target->equip_item),
            glass_id) != 0) {
      refuse("glass is not free at the equip's level");
      return;
    }
  }
  if (const auto refused = game::item::CheckItemRelease(glass_id, *target)) {
    refuse(*refused);
    return;
  }
  game::inventory::InventoryChange glass_use;
  if (!insight) {
    const auto used = game::inventory::PlanUse(
        *character_data_, InventoryType::kConsume, glass_position, glass_id, 1,
        util::NowUnixMillis());
    if (!used) {
      refuse("glass cannot be used");
      return;
    }
    glass_use = *used;
  }
  const game::item::ReleaseOutcome outcome =
      game::item::ReleasePotential(*target, *field_->rng());
  if (fee > 0 && !IncMoney(-fee, false)) {
    util::LogError("[Item] {} reveal fee {} not charged", character_id_, fee);
  }
  util::LogDebug("[Item] {} revealed {} for {} meso", character_id_,
                 equip_position, fee);
  ApplyEquipUpgrade(glass_use, equip_position, &outcome.equip, true);
  socket_->SendPacket(net::packets::user::UserShowItemReleaseEffect(
      character_id_, equip_position, outcome.additional_only));
}

void User::OnMemorialCubeOptionRequest(const uint16_t choice,
                                       const uint64_t token) {
  const game::item::ItemSlot* held_slot = character_data_->GetItem(
      InventoryType::kHeld, game::inventory::kMemorialCubeItemPosition);
  const auto* held = held_slot != nullptr
                         ? std::get_if<game::item::ItemSlotEquip>(held_slot)
                         : nullptr;
  const auto picked = static_cast<MemorialCubeChoice>(choice);
  if (held == nullptr || (picked != MemorialCubeChoice::kAfter &&
                          picked != MemorialCubeChoice::kBefore)) {
    util::LogDebug("[Item] {} CP 218 choice {} dropped: nothing pending",
                   character_id_, choice);
    return;
  }
  const game::character::CharacterDataEx& ex = character_data_->ex();
  const int32_t cube_id = ex.memorial_cube_item_id;
  const int32_t equip_position = ex.memorial_cube_equip_position;
  const auto target = FindUpgradeTarget(equip_position);
  const bool matches = target && std::cmp_equal(target->equip.sn, token) &&
                       target->equip.base.item_id == held->base.item_id;
  if (!matches) {
    util::LogDebug("[Item] {} CP 218 token for {} is stale or forged",
                   character_id_, equip_position);
  }
  const bool apply = matches && picked == MemorialCubeChoice::kAfter;
  game::item::ItemSlotEquip updated;
  if (apply) {
    updated = target->equip;
    updated.option.grade = static_cast<uint8_t>(
        (updated.option.grade & game::item::kAdditionalHiddenGrade) |
        (held->option.grade & ~game::item::kAdditionalHiddenGrade));
    std::copy_n(held->option.options.begin(),
                game::item::kMainPotentialOptionCount,
                updated.option.options.begin());
  }
  ClearMemorialCube(true);
  if (apply) {
    ApplyEquipUpgrade({}, static_cast<int16_t>(equip_position), &updated,
                      false);
  }
  if (matches && game::item::GetCubeCashSlotItemType(cube_id) ==
                     CubeCashSlotItemType::kMemorialCube) {
    ShowCubeEffect(cube_id, true);
  }
}

void User::OnItemOptionUpgradeItemUseRequest(
    const UpgradeItemUseRequest& request, const bool additional,
    const std::chrono::steady_clock::time_point now) {
  if (const auto refused = CheckUpgradeRequest(now)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const int32_t scroll_id = request.scroll_id;
  const bool family = additional
                          ? game::item::IsAdditionalOptionUpgradeItem(scroll_id)
                          : game::item::IsItemOptionUpgradeItem(scroll_id) ||
                                game::item::IsEpicUpgradeItem(scroll_id) ||
                                game::item::IsUniqueUpgradeItem(scroll_id);
  const game::inventory::InventoryItem* slot =
      character_data_->inventory(InventoryType::kConsume)
          .Find(request.scroll_position);
  const auto* scroll_slot =
      slot != nullptr ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                      : nullptr;
  const wz::ItemTemplate* scroll = wz::ItemInfo::Get().GetItem(scroll_id);
  if (!family || scroll_slot == nullptr ||
      scroll_slot->base.item_id != scroll_id || scroll == nullptr ||
      scroll->cash() != 0) {
    RefuseUpgradeItemUse(request, "potential scroll not at the position");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          *character_data_, request.equip_position, kZeroWeaponPosition)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const auto target = FindUpgradeTarget(request.equip_position);
  if (!target) {
    RefuseUpgradeItemUse(request, target.error());
    return;
  }
  const bool scroll_protected =
      (scroll_slot->attribute & game::item::kProtectedAttribute) != 0;
  if (const auto refused = additional
                               ? game::item::CheckAdditionalOptModifyEquipItem(
                                     *scroll, scroll_protected, *target)
                               : game::item::CheckItemOptionModifyEquipItem(
                                     *scroll, scroll_protected, *target)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const auto used = game::inventory::PlanUse(
      *character_data_, InventoryType::kConsume, request.scroll_position,
      scroll_id, 1, util::NowUnixMillis());
  if (!used) {
    RefuseUpgradeItemUse(request, "potential scroll cannot be used");
    return;
  }
  const int32_t equip_id = target->equip.base.item_id;
  const game::item::UpgradeOutcome outcome =
      additional ? game::item::UseAdditionalOptUpgradeItem(
                       *scroll, *target, GetUpgradeRates(), *field_->rng())
                 : game::item::UseItemOptionUpgradeItem(
                       *scroll, *target, GetUpgradeRates(), *field_->rng());
  util::LogDebug("[Item] {} potential scroll {} on {}: result {}",
                 character_id_, scroll_id, equip_id,
                 static_cast<int>(std::to_underlying(outcome.result)));
  ApplyEquipUpgrade(*used, request.equip_position,
                    outcome.result == ItemUpgradeResult::kDestroyed
                        ? nullptr
                        : &outcome.equip,
                    true);
  ShowItemUpgradeEffect(request, equip_id, outcome.result);
}

bool User::ReplaceEquip(const int16_t equip_position,
                        const game::item::ItemSlotEquip& updated) {
  const auto target = FindUpgradeTarget(equip_position);
  if (!target || target->equip.sn != updated.sn ||
      target->equip.base.item_id != updated.base.item_id) {
    return false;
  }
  ApplyEquipUpgrade({}, equip_position, &updated, false);
  return true;
}

bool User::WearNewEquip(const int32_t item_id) {
  using game::inventory::InventoryOperationType;
  const int16_t part = std::to_underlying(game::character::GetBodyPartFromItem(
      item_id, static_cast<game::character::Gender>(
                   character_data_->character_stat().gender)));
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const wz::ItemTemplate* source = items.GetItem(item_id);
  const wz::EquipItem* equip =
      source != nullptr ? items.GetEquipItem(*source) : nullptr;
  if (part <= 0 || equip == nullptr || equip->cash ||
      available_item_sns() == 0) {
    return false;
  }
  const auto position = static_cast<int16_t>(-part);
  game::inventory::InventoryChange change;
  if (const game::inventory::InventoryItem* worn =
          character_data_->inventory(InventoryType::kEquip).Find(position)) {
    if (!change.Push({.type = InventoryOperationType::kRemove,
                      .tab = InventoryType::kEquip,
                      .position = position,
                      .item_id = game::item::Base(worn->item).item_id})) {
      return false;
    }
    if (character_data_->ex().memorial_cube_equip_position == position &&
        character_data_->GetItem(InventoryType::kHeld,
                                 game::inventory::kMemorialCubeItemPosition) !=
            nullptr) {
      ClearMemorialCube(true);
    }
  }
  if (!change.Push({.type = InventoryOperationType::kAdd,
                    .tab = InventoryType::kEquip,
                    .position = position,
                    .value = 1,
                    .item_id = item_id})) {
    return false;
  }
  ApplyInventoryChange(change, false);
  if (game::inventory::IsVisibleEquipPosition(position) && field_ != nullptr) {
    BroadcastAvatarModified();
  }
  util::LogInfo("[Item] {} wears new equip {} at {}", character_id_, item_id,
                position);
  return true;
}

void User::OnGoldHammerRequest(
    const int16_t hammer_position, const int32_t hammer_id,
    const int16_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  using game::constants::HammerRefusal;
  const auto refuse = [&](const std::string_view why,
                          const HammerRefusal reason) {
    util::LogDebug("[Item] {} hammer {} on {} refused: {}", character_id_,
                   hammer_id, equip_position, why);
    socket_->SendPacket(hammer_packet::GoldHammerError(reason));
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    refuse(*refused, HammerRefusal::kNotUpgradable);
    return;
  }
  const wz::ItemTemplate* hammer = wz::ItemInfo::Get().GetItem(hammer_id);
  if (!game::item::IsHammerUpgradeItem(hammer_id) || hammer == nullptr) {
    refuse("not a hammer", HammerRefusal::kNotUpgradable);
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          *character_data_, equip_position, kZeroWeaponPosition)) {
    refuse(*refused, HammerRefusal::kNotUpgradable);
    return;
  }
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    refuse(target.error(), HammerRefusal::kNotUpgradable);
    return;
  }
  const bool zero_window =
      game::item::IsZeroWeaponItem(target->equip.base.item_id);
  if (const auto refused =
          game::item::CheckHammerUpgrade(*target, zero_window)) {
    refuse("hammer check", *refused);
    return;
  }
  const auto used = game::inventory::PlanUse(
      *character_data_, InventoryType::kConsume, hammer_position, hammer_id, 1,
      util::NowUnixMillis());
  if (!used) {
    refuse("hammer not at the position", HammerRefusal::kNotUpgradable);
    return;
  }
  game::item::ItemSlotEquip updated = target->equip;
  const bool success = game::item::UseHammer(hammer, updated, *field_->rng());
  ApplyEquipUpgrade(*used, equip_position, &updated, false);
  if (zero_window) {
    enchant_session_.gold_hammer_roll.reset();
  } else {
    enchant_session_.gold_hammer_roll =
        EquipmentEnchantSession::PendingRoll{.success = success};
  }
  socket_->SendPacket(hammer_packet::GoldHammerRolled(success));
}

void User::OnGoldHammerComplete() {
  if (!enchant_session_.gold_hammer_roll) {
    util::LogDebug("[Item] {} CP 848 with no hammer roll", character_id_);
    return;
  }
  socket_->SendPacket(hammer_packet::GoldHammerDone(
      enchant_session_.gold_hammer_roll->success));
  enchant_session_.gold_hammer_roll.reset();
}

void User::OnViciousHammerUseRequest(
    const int16_t hammer_position, const int32_t hammer_id,
    const int16_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  using game::constants::HammerRefusal;
  const auto refuse = [&](const std::string_view why,
                          const HammerRefusal reason) {
    util::LogDebug("[Item] {} Vicious' Hammer {} on {} refused: {}",
                   character_id_, hammer_id, equip_position, why);
    socket_->SendPacket(hammer_packet::ViciousHammerError(reason));
  };
  const game::item::ItemSlot* worn =
      character_data_->GetItem(InventoryType::kEquip, equip_position);
  const bool zero_window =
      equip_position == kZeroWeaponPosition && worn != nullptr &&
      game::item::IsZeroWeaponItem(game::item::Base(*worn).item_id);
  const auto fail = [&](const std::string_view why,
                        const HammerRefusal reason) {
    refuse(why, reason);
    if (zero_window) {
      // CUIEgoEquip has no LP 1233 handler, so the -10 path unlocks by LP 42
      ApplyInventoryChange({}, true);
      socket_->SendPacket(
          net::packets::ego_equip::EgoEquipItemUpgradeEffect(false, false));
    }
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    fail(*refused, HammerRefusal::kNotUpgradable);
    return;
  }
  const wz::ItemTemplate* hammer = wz::ItemInfo::Get().GetItem(hammer_id);
  if (!game::item::IsViciousHammerItem(hammer_id) || hammer == nullptr) {
    fail("not a Vicious' Hammer", HammerRefusal::kNotUpgradable);
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          *character_data_, equip_position, kZeroWeaponPosition)) {
    fail(*refused, HammerRefusal::kNotUpgradable);
    return;
  }
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    fail(target.error(), HammerRefusal::kNotUpgradable);
    return;
  }
  if (const auto refused =
          game::item::CheckHammerUpgrade(*target, zero_window)) {
    fail("hammer check",
         zero_window ? HammerRefusal::kNotUpgradable : *refused);
    return;
  }
  const auto used = game::inventory::PlanUse(
      *character_data_, InventoryType::kCash, hammer_position, hammer_id, 1,
      util::NowUnixMillis());
  if (!used) {
    fail("hammer not at the position", HammerRefusal::kNotUpgradable);
    return;
  }
  game::item::ItemSlotEquip updated = target->equip;
  const bool success = game::item::UseHammer(hammer, updated, *field_->rng());
  ApplyEquipUpgrade(*used, equip_position, &updated, zero_window);
  if (zero_window) {
    enchant_session_.vicious_hammer_roll.reset();
    socket_->SendPacket(
        net::packets::ego_equip::EgoEquipItemUpgradeEffect(success, false));
    return;
  }
  enchant_session_.vicious_hammer_roll =
      EquipmentEnchantSession::PendingRoll{.success = success};
  socket_->SendPacket(hammer_packet::ViciousHammerRolled(success));
}

void User::OnViciousHammerComplete() {
  if (!enchant_session_.vicious_hammer_roll) {
    util::LogDebug("[Item] {} CP 849 with no hammer roll", character_id_);
    return;
  }
  socket_->SendPacket(hammer_packet::ViciousHammerDone(
      enchant_session_.vicious_hammer_roll->success));
  enchant_session_.vicious_hammer_roll.reset();
}

std::optional<std::string_view> User::CheckNebuliteRequest(
    const std::chrono::steady_clock::time_point now) {
  if (const auto refused = CheckUpgradeRequest(now)) {
    return refused;
  }
  if (field_->field_template().field_type() == game::stat::kFieldTypePvp) {
    return "battle mode field";
  }
  return std::nullopt;
}

std::expected<UpgradeTarget, std::string_view> User::FindSocketTarget(
    const int32_t position) const {
  if (position == game::constants::kZeroEgoEquipPosition) {
    if (!game::job::IsZeroJob(character_data_->character_stat().job)) {
      return std::unexpected("Zero weapon position for a non Zero");
    }
    if (const auto refused = game::item::CheckZeroWeaponUpgrade(
            *character_data_, position, kZeroWeaponPosition)) {
      return std::unexpected(*refused);
    }
  } else if (position <= 0) {
    return std::unexpected("worn equip");
  }
  return FindUpgradeTarget(position);
}

void User::ShowNebuliteEffect(const bool success,
                              const std::string_view chat_line) {
  const net::OutPacket packet = net::packets::user::UserShowNebuliteEffect(
      character_id_, success, chat_line);
  if (!success || field_ == nullptr) {
    socket_->SendPacket(packet);
    return;
  }
  field_->user_pool().Broadcast(packet);
}

void User::OnSocketCreateRequest(
    const int16_t creator_position, const int32_t creator_id,
    const int32_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  using game::constants::SocketAddResult;
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} socket creator {} on {} refused: {}",
                   character_id_, creator_id, equip_position, why);
    enchant_session_.socket_create_roll.reset();
    socket_->SendPacket(
        net::packets::user::SocketAddResult(SocketAddResult::kFailure));
  };
  if (const auto refused = CheckNebuliteRequest(now)) {
    refuse(*refused);
    return;
  }
  const wz::ItemTemplate* creator = wz::ItemInfo::Get().GetItem(creator_id);
  if (!game::item::IsSocketCreatorItem(creator_id) || creator == nullptr) {
    refuse("not a socket creator");
    return;
  }
  const auto used = game::inventory::PlanUse(
      *character_data_, InventoryType::kConsume, creator_position, creator_id,
      1, util::NowUnixMillis());
  if (!used) {
    refuse("creator not at the position");
    return;
  }
  const auto target = FindSocketTarget(equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  const auto gender = static_cast<game::character::Gender>(
      character_data_->character_stat().gender);
  if (const auto refused = game::item::CheckSocketCreate(*target, gender)) {
    refuse(*refused);
    return;
  }
  const bool success = game::item::RollSocketCreate(*creator, *field_->rng());
  util::LogDebug("[Item] {} socket creator {} on {}: {}", character_id_,
                 creator_id, equip_position, success ? "added" : "failed");
  if (success) {
    game::item::ItemSlotEquip updated = target->equip;
    game::item::AddSocket(updated);
    ApplyEquipUpgrade(*used, static_cast<int16_t>(equip_position), &updated,
                      false);
  } else {
    ApplyInventoryChange(*used, false);
  }
  if (equip_position == game::constants::kZeroEgoEquipPosition) {
    enchant_session_.socket_create_roll.reset();
  } else {
    enchant_session_.socket_create_roll =
        EquipmentEnchantSession::PendingRoll{.success = success};
  }
  socket_->SendPacket(net::packets::user::SocketAddResult(
      success ? SocketAddResult::kRolledSuccess
              : SocketAddResult::kRolledFailure));
}

void User::OnSocketCreateResultAck() {
  using game::constants::SocketAddResult;
  if (!enchant_session_.socket_create_roll) {
    util::LogDebug("[Item] {} CP 170 with no socket roll", character_id_);
    return;
  }
  socket_->SendPacket(net::packets::user::SocketAddResult(
      enchant_session_.socket_create_roll->success
          ? SocketAddResult::kSuccess
          : SocketAddResult::kFailure));
  enchant_session_.socket_create_roll.reset();
}

void User::OnNebuliteMountRequest(
    const int16_t nebulite_position, const int32_t nebulite_id,
    const int32_t equip_position, const uint32_t socket,
    const std::chrono::steady_clock::time_point now) {
  namespace nc = game::constants;
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} nebulite {} mount on {} refused: {}",
                   character_id_, nebulite_id, equip_position, why);
    ApplyInventoryChange({}, true);
    ShowNebuliteEffect(false, nc::kNebuliteMountFailureText);
  };
  if (const auto refused = CheckNebuliteRequest(now)) {
    refuse(*refused);
    return;
  }
  if (socket != nc::kMountableSocketIndex) {
    refuse("socket index is not 0");
    return;
  }
  if (!game::item::IsNebuliteItem(nebulite_id) ||
      wz::ItemOptionInfo::Get().GetNebulite(nebulite_id) == nullptr) {
    refuse("not a nebulite");
    return;
  }
  const auto used = game::inventory::PlanRemoveAt(
      *character_data_, InventoryType::kInstall, nebulite_position, nebulite_id,
      1, util::NowUnixMillis());
  if (!used) {
    refuse("nebulite not at the position");
    return;
  }
  const auto target = FindSocketTarget(equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  const auto gender = static_cast<game::character::Gender>(
      character_data_->character_stat().gender);
  if (const auto refused =
          game::item::CheckNebuliteMount(*target, gender, nebulite_id)) {
    refuse(*refused);
    return;
  }
  game::item::ItemSlotEquip updated = target->equip;
  game::item::MountNebulite(updated, nebulite_id);
  util::LogDebug("[Item] {} nebulite {} mounted on {}", character_id_,
                 nebulite_id, equip_position);
  ApplyEquipUpgrade(*used, static_cast<int16_t>(equip_position), &updated,
                    true);
  ShowNebuliteEffect(true, nc::kNebuliteMountSuccessText);
}

void User::OnAlienCubeUse(const int16_t cube_position,
                          const int32_t nebulite_position,
                          const std::chrono::steady_clock::time_point now) {
  namespace nc = game::constants;
  const auto refuse = [&](const std::string_view why,
                          const bool inventory_full = false) {
    util::LogDebug("[Item] {} Alien Cube on {} refused: {}", character_id_,
                   nebulite_position, why);
    ApplyInventoryChange({}, true);
    if (inventory_full) {
      ShowNebuliteEffect(false, nc::kNebuliteInventoryFullText);
    }
  };
  if (const auto refused = CheckNebuliteRequest(now)) {
    refuse(*refused);
    return;
  }
  if (nebulite_position <= 0 ||
      nebulite_position > std::numeric_limits<int16_t>::max()) {
    refuse("bad nebulite position");
    return;
  }
  const auto position = static_cast<int16_t>(nebulite_position);
  const game::item::ItemSlot* nebulite =
      character_data_->GetItem(InventoryType::kInstall, position);
  if (nebulite == nullptr) {
    refuse("no nebulite at the position");
    return;
  }
  if (const auto refused = game::item::CheckRerollableNebulite(*nebulite)) {
    refuse(*refused);
    return;
  }
  const int32_t nebulite_id = game::item::Base(*nebulite).item_id;
  const int32_t rolled = game::item::RollAlienCube(nebulite_id, *field_->rng());
  if (rolled == 0) {
    refuse("no nebulite of the grade");
    return;
  }
  const int64_t now_millis = util::NowUnixMillis();
  const int64_t nebulite_expire = game::item::Base(*nebulite).date_expire;
  if ((nebulite_expire != 0 && nebulite_expire <= now_millis) ||
      !game::inventory::PlanRemoveAt(*character_data_, InventoryType::kCash,
                                     cube_position, nc::kAlienCubeItemId, 1,
                                     now_millis)) {
    refuse("cube missing or an item expired");
    return;
  }
  game::inventory::PlanBuilder builder(*character_data_);
  builder.RemoveAt(InventoryType::kCash, cube_position, nc::kAlienCubeItemId,
                   1);
  builder.RemoveAt(InventoryType::kInstall, position, nebulite_id, 1);
  builder.Add(rolled, 1, 0);
  const auto change = builder.Finish(available_item_sns());
  if (!change) {
    refuse("cube or nebulite does not fit",
           change.error() == game::inventory::InventoryError::kInventoryFull);
    return;
  }
  util::LogDebug("[Item] {} Alien Cube: nebulite {} -> {}", character_id_,
                 nebulite_id, rolled);
  ApplyInventoryChange(*change, true);
  const wz::SocketOption* option =
      wz::ItemOptionInfo::Get().GetNebulite(rolled);
  ShowNebuliteEffect(true,
                     std::format(nc::kAlienCubeResultFormat,
                                 wz::StringInfo::Get().GetItemName(rolled),
                                 option != nullptr ? option->string : ""));
}

void User::OnNebuliteDiffuserUse(
    const int16_t diffuser_position, const int32_t equip_position,
    const uint32_t socket, const std::chrono::steady_clock::time_point now) {
  namespace nc = game::constants;
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} Nebulite Diffuser on {} refused: {}",
                   character_id_, equip_position, why);
    ApplyInventoryChange({}, true);
    ShowNebuliteEffect(false, nc::kNebuliteDiffuseFailureText);
  };
  if (const auto refused = CheckNebuliteRequest(now)) {
    refuse(*refused);
    return;
  }
  if (socket != nc::kMountableSocketIndex) {
    refuse("socket index is not 0");
    return;
  }
  const auto used = game::inventory::PlanRemoveAt(
      *character_data_, InventoryType::kCash, diffuser_position,
      nc::kNebuliteDiffuserItemId, 1, util::NowUnixMillis());
  if (!used) {
    refuse("diffuser not at the position");
    return;
  }
  const auto target = FindSocketTarget(equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  const auto gender = static_cast<game::character::Gender>(
      character_data_->character_stat().gender);
  if (const auto refused = game::item::CheckNebuliteDiffuse(*target, gender)) {
    refuse(*refused);
    return;
  }
  game::item::ItemSlotEquip updated = target->equip;
  util::LogDebug("[Item] {} Nebulite Diffuser on {} destroyed socket {}",
                 character_id_, equip_position, updated.option.sockets[0]);
  game::item::EmptySocket(updated);
  ApplyEquipUpgrade(*used, static_cast<int16_t>(equip_position), &updated,
                    true);
  ShowNebuliteEffect(true, nc::kNebuliteDiffuseSuccessText);
}

void User::OnNebuliteFusionRequest(
    const game::item::NebuliteFusionRequest& request,
    const std::chrono::steady_clock::time_point now) {
  namespace nc = game::constants;
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} nebulite fusion {} + {} refused: {}",
                   character_id_, request.first_id, request.second_id, why);
    socket_->SendPacket(net::packets::user::UserNebuliteFusionResult(
        character_id_, false, nc::kNoFusionResultItemId));
  };
  if (const auto refused = CheckNebuliteRequest(now)) {
    refuse(*refused);
    return;
  }
  const game::character::SkillRecord* skill = character_data_->GetSkillRecord(
      game::skill::SkillIdValue(game::skill::SkillId::kCommonNebuliteFusion));
  if (skill == nullptr || skill->level < 1) {
    refuse("no Nebulite Fusion skill");
    return;
  }
  const auto input = [&](const int16_t position, const int32_t item_id)
      -> std::expected<const game::item::ItemSlot*, std::string_view> {
    const game::item::ItemSlot* item =
        position > 0
            ? character_data_->GetItem(InventoryType::kInstall, position)
            : nullptr;
    if (item == nullptr || game::item::Base(*item).item_id != item_id) {
      return std::unexpected("nebulite not at the position");
    }
    if (const auto refused = game::item::CheckRerollableNebulite(*item)) {
      return std::unexpected(*refused);
    }
    if (game::item::Base(*item).IsCashItem()) {
      return std::unexpected("cash nebulite");
    }
    const int64_t expire = game::item::Base(*item).date_expire;
    if (expire != 0 && expire <= util::NowUnixMillis()) {
      return std::unexpected("expired nebulite");
    }
    return item;
  };
  const auto first = input(request.first_position, request.first_id);
  const auto second = input(request.second_position, request.second_id);
  if (!first || !second) {
    refuse(!first ? first.error() : second.error());
    return;
  }
  const bool one_stack = request.first_position == request.second_position;
  if (one_stack) {
    const auto* bundle = std::get_if<game::item::ItemSlotBundle>(*first);
    if (bundle == nullptr || bundle->number < 2) {
      refuse("one nebulite used twice");
      return;
    }
  }
  const std::optional<game::item::FusionFee> fee = game::item::GetFusionFee(
      std::max(game::item::GetNebuliteGrade(request.first_id),
               game::item::GetNebuliteGrade(request.second_id)));
  if (!fee) {
    refuse("no fee for the grade");
    return;
  }
  if (fee->money != request.money || fee->tickets != request.tickets) {
    util::LogDebug("[Item] {} fusion fee {} / {} differs from client {} / {}",
                   character_id_, fee->money, fee->tickets, request.money,
                   request.tickets);
  }
  if (character_data_->character_stat().money < fee->money) {
    refuse("not enough mesos");
    return;
  }
  const int32_t rolled = game::item::RollNebuliteFusion(
      request.first_id, request.second_id, *field_->rng());
  if (rolled == 0) {
    refuse("no nebulite of the grade");
    return;
  }
  game::inventory::PlanBuilder builder(*character_data_);
  if (one_stack) {
    builder.RemoveAt(InventoryType::kInstall, request.first_position,
                     request.first_id, 2);
  } else {
    builder.RemoveAt(InventoryType::kInstall, request.first_position,
                     request.first_id, 1);
    builder.RemoveAt(InventoryType::kInstall, request.second_position,
                     request.second_id, 1);
  }
  if (fee->tickets > 0) {
    builder.Remove(nc::kPremiumFusionTicketItemId, fee->tickets);
  }
  builder.Add(rolled, 1, 0);
  const auto change = builder.Finish(available_item_sns());
  if (!change) {
    refuse("tickets missing or no free Install slot");
    return;
  }
  util::LogDebug("[Item] {} nebulite fusion {} + {} -> {}", character_id_,
                 request.first_id, request.second_id, rolled);
  ApplyInventoryChange(*change, false);
  if (fee->money > 0 && !IncMoney(-fee->money, false)) {
    util::LogError("[Item] {} fusion fee {} not charged", character_id_,
                   fee->money);
  }
  socket_->SendPacket(net::packets::user::UserNebuliteFusionResult(
      character_id_, true, rolled));
  if (field_ != nullptr) {
    field_->user_pool().Broadcast(
        net::packets::user::UserShowFusionEffect(character_id_));
  }
}

int32_t User::RollNebuliteBox() {
  if (field_ == nullptr || field_->rng() == nullptr) {
    return 0;
  }
  return game::item::RollNebuliteBox(*field_->rng());
}

namespace {

// The Soul Weapon records SyncSoulSkill changes at once, removals included
constexpr size_t kMaxSoulSkillChanges = 8;
// The soul skill's record level, the collection's +1 comes on top of it
constexpr int32_t kSoulSkillRecordLevel = 1;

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
  const auto found =
      std::ranges::find(pages, page, &game::character::SoulCollection::page);
  return found != pages.end() ? &*found : nullptr;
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

void User::OnItemSkillSocketUpgradeItemUseRequest(
    const UpgradeItemUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} soul enchanter {} on {} refused: {}",
                   character_id_, request.scroll_id, request.equip_position,
                   why);
    ApplyInventoryChange({}, true);
  };
  if (const auto refused = CheckNebuliteRequest(now)) {
    refuse(*refused);
    return;
  }
  const game::inventory::InventoryItem* slot =
      character_data_->inventory(InventoryType::kConsume)
          .Find(request.scroll_position);
  const auto* use_slot =
      slot != nullptr ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                      : nullptr;
  if (use_slot == nullptr ||
      !game::item::IsItemSkillSocketUpgradeItem(use_slot->base.item_id)) {
    refuse("no soul enchanter at the position");
    return;
  }
  const int32_t enchanter_id = use_slot->base.item_id;
  const wz::ItemTemplate* enchanter = wz::ItemInfo::Get().GetItem(enchanter_id);
  if (enchanter == nullptr) {
    refuse("enchanter has no template");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          *character_data_, request.equip_position, kZeroWeaponPosition)) {
    refuse(*refused);
    return;
  }
  const auto target = FindUpgradeTarget(request.equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  const bool enchanter_protected =
      (use_slot->attribute & game::item::kProtectedAttribute) != 0;
  if (const auto refused = game::item::CheckItemSkillSocketModifyEquipItem(
          *enchanter, enchanter_protected, *target)) {
    refuse(*refused);
    return;
  }
  const auto used = game::inventory::PlanUse(
      *character_data_, InventoryType::kConsume, request.scroll_position,
      enchanter_id, 1, util::NowUnixMillis());
  if (!used) {
    refuse("enchanter cannot be used");
    return;
  }
  const int32_t equip_id = target->equip.base.item_id;
  const bool success =
      game::item::RollItemSkillUpgrade(*enchanter, *field_->rng());
  util::LogDebug("[Item] {} soul enchanter {} on {}: {}", character_id_,
                 enchanter_id, equip_id, success ? "socketed" : "failed");
  if (success) {
    game::item::ItemSlotEquip updated = target->equip;
    game::item::SetSoulSocket(updated,
                              game::item::GetItemSkillSocketId(enchanter_id));
    ApplyEquipUpgrade(*used, request.equip_position, &updated, true);
  } else {
    ApplyInventoryChange(*used, true);
  }
  const net::OutPacket packet =
      net::packets::user::UserShowItemSkillSocketUpgradeEffect(character_id_,
                                                               success);
  if (field_ != nullptr) {
    field_->user_pool().Broadcast(packet);
  } else {
    socket_->SendPacket(packet);
  }
}

void User::OnItemSkillOptionUpgradeItemUseRequest(
    const UpgradeItemUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} soul {} on {} refused: {}", character_id_,
                   request.scroll_id, request.equip_position, why);
    ApplyInventoryChange({}, true);
  };
  if (const auto refused = CheckNebuliteRequest(now)) {
    refuse(*refused);
    return;
  }
  const game::inventory::InventoryItem* slot =
      character_data_->inventory(InventoryType::kConsume)
          .Find(request.scroll_position);
  const auto* use_slot =
      slot != nullptr ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                      : nullptr;
  if (use_slot == nullptr ||
      !game::item::IsItemSkillOptionUpgradeItem(use_slot->base.item_id)) {
    refuse("no soul at the position");
    return;
  }
  const int32_t soul_id = use_slot->base.item_id;
  const wz::ItemTemplate* soul = wz::ItemInfo::Get().GetItem(soul_id);
  const wz::ItemSkillOption* option =
      wz::ItemOptionInfo::Get().GetItemSkillOption(
          game::item::GetItemSkillOptionId(soul_id));
  if (soul == nullptr || option == nullptr) {
    refuse("soul has no template or SkillOption entry");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          *character_data_, request.equip_position, kZeroWeaponPosition)) {
    refuse(*refused);
    return;
  }
  const auto target = FindUpgradeTarget(request.equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  const bool soul_protected =
      (use_slot->attribute & game::item::kProtectedAttribute) != 0;
  if (const auto refused = game::item::CheckItemSkillOptionModifyEquipItem(
          *soul, soul_protected, *target)) {
    refuse(*refused);
    return;
  }
  const uint16_t soul_option =
      game::item::RollSoulOption(*option, *field_->rng());
  if (soul_option == 0) {
    refuse("soul has no tempOption");
    return;
  }
  const auto used = game::inventory::PlanUse(
      *character_data_, InventoryType::kConsume, request.scroll_position,
      soul_id, 1, util::NowUnixMillis());
  if (!used) {
    refuse("soul cannot be used");
    return;
  }
  const int32_t equip_id = target->equip.base.item_id;
  const bool success = game::item::RollItemSkillUpgrade(*soul, *field_->rng());
  util::LogDebug("[Item] {} soul {} on {}: {} (option {})", character_id_,
                 soul_id, equip_id, success ? "applied" : "failed",
                 soul_option);
  if (success) {
    game::item::ItemSlotEquip updated = target->equip;
    game::item::SetSoul(updated, option->option_id, soul_option);
    ApplyEquipUpgrade(*used, request.equip_position, &updated, true);
  } else {
    ApplyInventoryChange(*used, true);
  }
  const net::OutPacket packet =
      net::packets::user::UserShowItemSkillOptionUpgradeEffect(
          character_id_, success, game::constants::kSoulUpgradeDestroysWeapon);
  if (field_ != nullptr) {
    field_->user_pool().Broadcast(packet);
  } else {
    socket_->SendPacket(packet);
  }
}

void User::OnWeaponTempItemOptionRequest(
    const bool on, const std::chrono::steady_clock::time_point now) {
  if (now - last_weapon_temp_item_option_request_ <
      game::constants::kWeaponTempItemOptionRequestInterval) {
    util::LogDebug("[Soul] {} CP 210 too fast", character_id_);
  } else {
    last_weapon_temp_item_option_request_ = now;
    SyncSoulWeapon();
    const bool full =
        temporary_stats_.IsSet(game::stat::CharacterTemporaryStat::kFullSoulMP);
    if (full != on) {
      util::LogDebug("[Soul] {} CP 210 asked {}, the gauge {} / {} keeps {}",
                     character_id_, on, character_data_->ex().soul_mp,
                     GetSoulMpCon(), full);
    }
  }
  socket_->SendPacket(net::packets::wvs_context::StatChanged(
      *character_data_, 0, ExclRequestAnswer()));
}

void User::OnSoulEffectRequest(
    const bool on, const std::chrono::steady_clock::time_point now) {
  if (field_ == nullptr || now - last_soul_effect_request_ <
                               game::constants::kSoulEffectRequestInterval) {
    util::LogDebug("[Soul] {} CP 477 refused: too fast or not in a field",
                   character_id_);
    socket_->SendPacket(net::packets::user::UserSoulEffect(
        character_id_, remote_state_.soul_effect));
    return;
  }
  last_soul_effect_request_ = now;
  remote_state_.soul_effect = on;
  field_->user_pool().Broadcast(
      net::packets::user::UserSoulEffect(character_id_, on));
}

void User::OnChangeSoulCollectionRequest(
    const int32_t page, const int32_t position, const int64_t serial,
    const std::chrono::steady_clock::time_point now) {
  const auto answer = [&] {
    socket_->SendPacket(net::packets::wvs_context::ChangeSoulCollectionResult(
        page, SoulCollectionBits(*character_data_, page)));
  };
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Soul] {} collection page {} slot {} refused: {}",
                   character_id_, page, position, why);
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
      character_data_->inventory(InventoryType::kConsume)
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
  if ((SoulCollectionBits(*character_data_, page) & bit) != 0) {
    refuse("slot already filled");
    return;
  }
  const auto used = game::inventory::PlanUse(
      *character_data_, InventoryType::kConsume, static_cast<int16_t>(position),
      soul_id, 1, util::NowUnixMillis());
  if (!used) {
    refuse("soul cannot be used");
    return;
  }
  ApplyInventoryChange(*used, false);
  if (game::character::SoulCollection* record =
          FindSoulCollection(*character_data_, page)) {
    record->set_soul |= bit;
  } else {
    character_data_->mutable_records().soul_collections.push_back(
        {.page = static_cast<int16_t>(page), .set_soul = bit});
  }
  MarkDirty();
  util::LogDebug("[Soul] {} collection page {} slot {}: soul {}", character_id_,
                 page, soul_slot, soul_id);
  answer();
}

void User::OnSelectSoulSkillUpRequest(
    const int32_t page, const std::chrono::steady_clock::time_point now) {
  namespace sc = game::constants;
  const auto answer = [&] {
    socket_->SendPacket(
        net::packets::wvs_context::SelectSoulCollectionResult());
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    util::LogDebug("[Soul] {} collection page {} select refused: {}",
                   character_id_, page, *refused);
    answer();
    return;
  }
  const wz::SoulCollectionInfo& collection = wz::SoulCollectionInfo::Get();
  const wz::SoulCollectionPage* info = collection.GetPage(page);
  if (info == nullptr ||
      !collection.IsCompleteCollectionPage(
          page, SoulCollectionBits(*character_data_, page))) {
    util::LogDebug("[Soul] {} collection page {} select refused: incomplete",
                   character_id_, page);
    answer();
    return;
  }
  SetQuestEx(sc::kSoulSkillQuest, sc::kSoulSkillKey,
             std::to_string(info->soul_skill));
  SetQuestEx(sc::kSoulSkillQuest, sc::kSoulSkillSecondKey,
             info->soul_skill_h != 0 ? std::to_string(info->soul_skill_h)
                                     : std::string(sc::kNoSecondSoulSkill));
  RecalcStats(game::stat::StatLayer::kPassiveSkill);
  util::LogDebug("[Soul] {} collection page {} selected: {} / {}",
                 character_id_, page, info->soul_skill, info->soul_skill_h);
  answer();
}

int32_t User::GetSoulMpCon() const {
  const int32_t skill_id = worn_soul_weapon_.skill_id;
  if (skill_id <= 0 || !game::combat::IsSoulMpSkill(skill_id)) {
    return 0;
  }
  const game::stat::LearnedSkill learned = GetLearnedSkill(skill_id);
  return learned.learned() ? learned.data().soul_mp_con() : 0;
}

void User::GainSoulMp(const int32_t amount) {
  if (amount <= 0 || !worn_soul_weapon_.worn) {
    return;
  }
  game::character::CharacterDataEx& ex = character_data_->mutable_ex();
  const int32_t gauge =
      std::min(ex.soul_mp + amount, worn_soul_weapon_.soul_max);
  if (std::cmp_less_equal(gauge, ex.soul_mp)) {
    return;
  }
  ex.soul_mp = static_cast<uint16_t>(gauge);
  MarkDirty();
  util::LogDebug("[Soul] {} gauge +{} -> {} / {}", character_id_, amount, gauge,
                 worn_soul_weapon_.soul_max);
  SyncSoulWeapon();
}

bool User::SetSoulMp(const int32_t value) {
  if (!worn_soul_weapon_.worn) {
    return false;
  }
  character_data_->mutable_ex().soul_mp =
      static_cast<uint16_t>(std::clamp(value, 0, worn_soul_weapon_.soul_max));
  MarkDirty();
  SyncSoulWeapon();
  return true;
}

void User::SpendSoulMp(const int32_t amount) {
  game::character::CharacterDataEx& ex = character_data_->mutable_ex();
  if (amount <= 0 || ex.soul_mp == 0) {
    return;
  }
  ex.soul_mp = static_cast<uint16_t>(std::max(ex.soul_mp - amount, 0));
  MarkDirty();
  util::LogDebug("[Soul] {} gauge -{} -> {}", character_id_, amount,
                 ex.soul_mp);
  SyncSoulWeapon();
}

void User::ResetSoulMp() {
  game::character::CharacterDataEx& ex = character_data_->mutable_ex();
  if (ex.soul_mp == 0) {
    return;
  }
  ex.soul_mp = 0;
  MarkDirty();
  util::LogDebug("[Soul] {} gauge reset", character_id_);
  SyncSoulWeapon();
}

void User::SyncSoulWeapon() {
  using Cts = game::stat::CharacterTemporaryStat;
  if (syncing_soul_weapon_ || character_data_ == nullptr || field_ == nullptr ||
      socket_ == nullptr || field_->user_pool().Find(character_id_) != this) {
    return;
  }
  const util::ScopedFlag syncing(syncing_soul_weapon_);
  const game::item::WornSoulWeapon& worn = worn_soul_weapon_;
  game::character::CharacterDataEx& ex = character_data_->mutable_ex();
  const int64_t sn = worn.worn ? worn.sn : 0;
  const bool changed = soul_weapon_sn_.has_value() && *soul_weapon_sn_ != sn;
  soul_weapon_sn_ = sn;
  if ((changed || !worn.worn) && ex.soul_mp != 0) {
    util::LogDebug("[Soul] {} gauge {} reset: the Soul Weapon changed",
                   character_id_, ex.soul_mp);
    ex.soul_mp = 0;
    MarkDirty();
  }
  if (!worn.worn) {
    for (const Cts stat : {Cts::kFullSoulMP, Cts::kSoulMP}) {
      if (temporary_stats_.IsSet(stat)) {
        ResetTemporaryStatByStat(stat);
      }
    }
    return;
  }
  if (std::cmp_greater(ex.soul_mp, worn.soul_max)) {
    ex.soul_mp = static_cast<uint16_t>(worn.soul_max);
    MarkDirty();
  }
  const int32_t gauge = ex.soul_mp;
  const int32_t con = GetSoulMpCon();
  const bool ready = con > 0 && gauge >= con;
  std::array<game::stat::TemporaryStatEntry, 2> entries{};
  size_t count = 0;
  const game::stat::TemporaryStatEntry* held =
      temporary_stats_.Get(Cts::kSoulMP);
  if (held == nullptr || held->value != gauge ||
      held->reason != worn.skill_id ||
      held->extra[game::stat::kSoulMpMaxExtra] != worn.soul_max) {
    entries[count++] =
        MakeSoulTemporaryStat(Cts::kSoulMP, gauge, worn.skill_id,
                              game::stat::kSoulMpMaxExtra, worn.soul_max);
  }
  const game::stat::TemporaryStatEntry* full =
      temporary_stats_.Get(Cts::kFullSoulMP);
  if (ready && (full == nullptr || full->reason != worn.skill_id)) {
    // CTS 320 n has no client reader, so it carries the gauge's max
    entries[count++] =
        MakeSoulTemporaryStat(Cts::kFullSoulMP, worn.soul_max, worn.skill_id,
                              game::stat::kFullSoulMpDelayExtra,
                              game::constants::kFullSoulMpEffectDelayMs);
  }
  if (count != 0) {
    // SoulMP and FullSoulMP feed no stat, so no ValidateStat rebuild follows
    SendTemporaryStatSet(temporary_stats_.Set(std::span(entries).first(count)),
                         true, false);
  }
  if (!ready && temporary_stats_.IsSet(Cts::kFullSoulMP)) {
    ResetTemporaryStatByStat(Cts::kFullSoulMP);
  }
}

void User::SyncSoulSkill() {
  if (syncing_soul_skill_ || character_data_ == nullptr) {
    return;
  }
  using game::character::SkillRecord;
  const int32_t wanted = worn_soul_weapon_.skill_id;
  const std::span<const int32_t> soul_skill_ids =
      wz::ItemOptionInfo::Get().soul_skill_ids();
  std::array<SkillRecord, kMaxSoulSkillChanges> changes{};
  size_t change_count = 0;
  const auto add_change = [&](const SkillRecord& change) {
    if (change_count == changes.size()) {
      util::LogError("[Soul] {} soul skill {} change dropped: too many",
                     character_id_, change.skill_id);
      return;
    }
    changes[change_count++] = change;
  };
  for (const SkillRecord& record : character_data_->skill_records()) {
    if (record.skill_id != wanted &&
        std::ranges::binary_search(soul_skill_ids, record.skill_id)) {
      add_change(SkillRecord{.skill_id = record.skill_id,
                             .level = kRemovedSkillRecordLevel,
                             .master_level = 0,
                             .date_expire = 0});
    }
  }
  if (wanted != 0) {
    const SkillRecord* record = character_data_->GetSkillRecord(wanted);
    if (record == nullptr || record->level != kSoulSkillRecordLevel) {
      add_change(SkillRecord{.skill_id = wanted,
                             .level = kSoulSkillRecordLevel,
                             .master_level = 0,
                             .date_expire = 0});
    }
  }
  if (change_count == 0) {
    return;
  }
  const std::span<const SkillRecord> applied =
      std::span(changes).first(change_count);
  for (const SkillRecord& change : applied) {
    if (change.level == kRemovedSkillRecordLevel) {
      character_data_->RemoveSkillRecord(change.skill_id);
    } else {
      character_data_->SetSkillRecord(change);
    }
  }
  MarkDirty();
  util::LogDebug("[Soul] {} soul skill now {} ({} record changes)",
                 character_id_, wanted, change_count);
  if (field_ != nullptr && socket_ != nullptr &&
      field_->user_pool().Find(character_id_) == this) {
    socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
        *character_data_, applied, false, kShowSetItemSkillChatLog));
  }
  const util::ScopedFlag syncing(syncing_soul_skill_);
  RecalcStats(game::stat::StatLayer::kPassiveSkill);
}

void User::RefuseEquipmentEnchant(const std::string_view request,
                                  const std::string_view why) {
  util::LogDebug("[Item] {} enchant {} refused: {}", character_id_, request,
                 why);
  socket_->SendPacket(enchant_packet::UnknownFailResult(
      character_data_->character_stat().hp <= 0));
}

void User::OnScrollUpgradeDisplayRequest(const int32_t equip_position) {
  std::array<game::item::ScrollUnit, ec::kMaxSpellTraceUnits> units{};
  size_t count = 0;
  const auto target = FindUpgradeTarget(equip_position);
  if (target && !game::item::CheckScrollUpgradeEquip(*target)) {
    count = game::item::GetScrollUpgradeInfos(target->equip, target->equip_item,
                                              units);
  }
  socket_->SendPacket(enchant_packet::ScrollUpgradeDisplay(
      ec::kScrollUpgradeFever, std::span(units).first(count)));
}

void User::OnScrollUpgradeRefreshRequest() {
  socket_->SendPacket(
      enchant_packet::ScrollUpgradeFever(ec::kScrollUpgradeFever));
}

void User::OnScrollUpgradeRequest(
    const int16_t equip_position, const uint32_t index,
    const std::chrono::steady_clock::time_point now) {
  constexpr std::string_view kRequest = "spell trace";
  if (const auto refused = CheckUpgradeRequest(now)) {
    RefuseEquipmentEnchant(kRequest, *refused);
    return;
  }
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    RefuseEquipmentEnchant(kRequest, target.error());
    return;
  }
  if (const auto refused = game::item::CheckScrollUpgradeEquip(*target)) {
    RefuseEquipmentEnchant(kRequest, *refused);
    return;
  }
  std::array<game::item::ScrollUnit, ec::kMaxSpellTraceUnits> units{};
  const size_t count = game::item::GetScrollUpgradeInfos(
      target->equip, target->equip_item, units);
  if (index >= count) {
    RefuseEquipmentEnchant(kRequest, "no such tier");
    return;
  }
  const game::item::ScrollUnit& unit = units.at(index);
  const bool normal = unit.kind == game::item::SpellTraceKind::kNormal;
  if (normal && target->equip.item.ruc == 0) {
    RefuseEquipmentEnchant(kRequest, "no upgrades left");
    return;
  }
  game::inventory::PlanBuilder builder(*character_data_);
  builder.Remove(ec::kSpellTraceItemId, unit.cost);
  const auto spent = builder.Finish(available_item_sns());
  if (!spent) {
    RefuseEquipmentEnchant(kRequest, "not enough Spell Traces");
    return;
  }
  const game::item::ItemSlot before = target->equip;
  game::item::ItemSlotEquip updated = target->equip;
  const game::item::UpgradeRates rates = GetUpgradeRates();
  util::Rng& rng = *field_->rng();
  int32_t chance = unit.chance;
  if (normal) {
    if (updated.HasAttribute(game::item::kLuckyDayAttribute)) {
      chance += ec::kLuckyDayBonusPercent;
    }
    chance += rates.item_upgrade_bonus_r;
  }
  const bool success =
      RollPercent(rng, std::min(chance, ec::kMaxSuccessPercent));
  if (success) {
    switch (unit.kind) {
      case game::item::SpellTraceKind::kNormal:
        game::item::ApplyUpgradeStats(game::item::GetUpgradeStats(unit.option),
                                      updated.item);
        break;
      case game::item::SpellTraceKind::kInnocence:
        game::item::ResetUpgrade(updated, target->equip_item);
        break;
      case game::item::SpellTraceKind::kCleanSlate:
        static_cast<void>(
            game::item::RecoverUpgradeSlot(updated, target->equip_item));
        break;
    }
  } else if (normal &&
             !updated.HasAttribute(game::item::kRucBarrierAttribute) &&
             !RollPercent(rng, rates.item_tuc_protect_r)) {
    --updated.item.ruc;
  }
  if (normal) {
    updated.item.attribute = static_cast<int16_t>(
        updated.item.attribute & ~game::item::kUpgradeAssistAttributes);
  }
  const int32_t equip_id = updated.base.item_id;
  util::LogDebug("[Item] {} spell trace tier {} on {}: {}", character_id_,
                 index, equip_id, success ? "success" : "fail");
  ApplyEquipUpgrade(*spent, equip_position, &updated, false);
  const game::item::ItemSlot after = updated;
  socket_->SendPacket(enchant_packet::ScrollUpgradeResult(
      ec::kScrollUpgradeFever,
      success ? ec::ScrollUpgradeResult::kSuccess
              : ec::ScrollUpgradeResult::kFail,
      before, after));
  ShowItemUpgradeEffect(
      {.scroll_id = ec::kSpellTraceItemId, .equip_position = equip_position},
      equip_id,
      success ? ItemUpgradeResult::kSuccess : ItemUpgradeResult::kFail);
}

void User::OnHyperUpgradeDisplayRequest(const int32_t equip_position) {
  constexpr std::string_view kRequest = "star force display";
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    RefuseEquipmentEnchant(kRequest, target.error());
    return;
  }
  const int32_t type = game::item::GetHyperUpgradeType(0, target->equip_item);
  if (const auto refused = game::item::CheckHyperUpgrade(type, *target)) {
    RefuseEquipmentEnchant(kRequest, *refused);
    return;
  }
  const game::item::HyperUpgradeRates rates = game::item::GetHyperUpgradeRates(
      target->equip, target->equip_item,
      GetHyperUpgradeFailStreak(target->equip.sn));
  socket_->SendPacket(enchant_packet::HyperUpgradeDisplay(
      {.downgrade = rates.downgrade,
       .meso =
           game::item::GetHyperUpgradeCost(target->equip, target->equip_item),
       .success_permille = rates.success,
       .destroy_permille_of_failures =
           game::item::GetDestroyPermilleOfFailures(rates),
       .mini_game_disabled = ec::kHyperUpgradeMiniGameDisabled,
       .option = game::item::GetHyperUpgradeStepStats(
           target->equip, target->equip_item, target->equip.option.chuc)}));
}

void User::OnMiniGameDisplayRequest() {
  if (field_ == nullptr || field_->rng() == nullptr) {
    return;
  }
  const auto seed = static_cast<uint32_t>(field_->rng()->Next());
  enchant_session_.mini_game_seed = seed;
  socket_->SendPacket(enchant_packet::MiniGameDisplay(ec::kMiniGameType, seed));
}

void User::OnHyperUpgradeRequest(
    const int16_t equip_position, const std::optional<uint32_t> proof,
    const std::chrono::steady_clock::time_point now) {
  constexpr std::string_view kRequest = "star force";
  const std::optional<uint32_t> seed = enchant_session_.mini_game_seed;
  enchant_session_.mini_game_seed.reset();
  if (const auto refused = CheckUpgradeRequest(now)) {
    RefuseEquipmentEnchant(kRequest, *refused);
    return;
  }
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    RefuseEquipmentEnchant(kRequest, target.error());
    return;
  }
  const int32_t type = game::item::GetHyperUpgradeType(0, target->equip_item);
  if (const auto refused = game::item::CheckHyperUpgrade(type, *target)) {
    RefuseEquipmentEnchant(kRequest, *refused);
    return;
  }
  const int64_t cost =
      game::item::GetHyperUpgradeCost(target->equip, target->equip_item);
  if (character_data_->character_stat().money < cost) {
    RefuseEquipmentEnchant(kRequest, "not enough mesos");
    return;
  }
  const int64_t sn = target->equip.sn;
  const game::item::HyperUpgradeRates rates = game::item::GetHyperUpgradeRates(
      target->equip, target->equip_item, GetHyperUpgradeFailStreak(sn));
  int32_t success = rates.success;
  if (proof && seed && game::item::GetMiniGameProof(*seed) == *proof) {
    success =
        std::min(ec::kPermille,
                 static_cast<int32_t>(success * ec::kMiniGameSuccessRate));
  } else if (proof) {
    util::LogInfo("[Item] {} star force proof {} does not match its seed",
                  character_id_, *proof);
  }
  const game::item::ItemSlot before = target->equip;
  game::item::ItemSlotEquip updated = target->equip;
  if (!IncMoney(-cost, false)) {
    RefuseEquipmentEnchant(kRequest, "mesos not taken");
    return;
  }
  const int32_t roll = field_->rng()->NextInt(0, ec::kPermille - 1);
  ec::HyperUpgradeResult result = ec::HyperUpgradeResult::kFailKeep;
  if (roll < success) {
    result = ec::HyperUpgradeResult::kSuccess;
    ++updated.option.chuc;
    updated.item.item_state |= game::item::kHyperUpgradeItemState;
  } else if (roll < success + rates.destroy) {
    result = ec::HyperUpgradeResult::kDestroyed;
    updated.item.special_attribute = static_cast<int16_t>(
        updated.item.special_attribute | game::item::kVestigeSpecialAttribute);
  } else if (rates.downgrade && updated.option.chuc > 0) {
    result = ec::HyperUpgradeResult::kFailDrop;
    --updated.option.chuc;
  }
  const bool failed = result == ec::HyperUpgradeResult::kFailKeep ||
                      result == ec::HyperUpgradeResult::kFailDrop;
  enchant_session_.fail_streak = failed ? GetHyperUpgradeFailStreak(sn) + 1 : 0;
  enchant_session_.fail_streak_sn = sn;
  util::LogDebug("[Item] {} star force on {} at {} stars: result {}",
                 character_id_, updated.base.item_id, target->equip.option.chuc,
                 static_cast<int>(std::to_underlying(result)));
  const bool destroyed = result == ec::HyperUpgradeResult::kDestroyed;
  ApplyEquipUpgrade({}, equip_position, &updated, false);
  const game::item::ItemSlot after = updated;
  socket_->SendPacket(
      enchant_packet::HyperUpgradeResult(result, destroyed, before, after));
}

void User::OnTransmissionRequest(
    const int16_t item_position, const int16_t trace_position,
    const std::chrono::steady_clock::time_point now) {
  constexpr std::string_view kRequest = "transmission";
  if (const auto refused = CheckUpgradeRequest(now)) {
    RefuseEquipmentEnchant(kRequest, *refused);
    return;
  }
  if (item_position <= 0 || item_position == trace_position) {
    RefuseEquipmentEnchant(kRequest, "the used item must be in the bag");
    return;
  }
  const auto item = FindUpgradeTarget(item_position);
  const auto trace = FindUpgradeTarget(trace_position);
  if (!item || !trace) {
    RefuseEquipmentEnchant(kRequest, !item ? item.error() : trace.error());
    return;
  }
  if (const auto refused = game::item::CheckEnchantablePair(*item, *trace)) {
    RefuseEquipmentEnchant(kRequest, *refused);
    return;
  }
  const game::item::ItemSlot used = item->equip;
  game::item::ItemSlotEquip restored = trace->equip;
  restored.item.special_attribute = static_cast<int16_t>(
      restored.item.special_attribute & ~game::item::kVestigeSpecialAttribute);
  game::inventory::InventoryChange change;
  if (!change.Push({.type = InventoryOperationType::kRemove,
                    .tab = InventoryType::kEquip,
                    .position = item_position,
                    .item_id = item->equip.base.item_id})) {
    RefuseEquipmentEnchant(kRequest, "change did not fit");
    return;
  }
  util::LogDebug("[Item] {} transmission {} into trace {}", character_id_,
                 item->equip.base.item_id, restored.base.item_id);
  ApplyEquipUpgrade(change, trace_position, &restored, false);
  const game::item::ItemSlot after = restored;
  socket_->SendPacket(enchant_packet::TransmissionResult(used, after));
}

bool User::OpenUI(const uint16_t ui_type) const {
  if (ui_type == ec::kEquipmentEnchantUiType &&
      character_data_->character_stat().level < ec::kEquipmentEnchantMinLevel) {
    return false;
  }
  socket_->SendPacket(net::packets::user::UserOpenUI(ui_type));
  return true;
}

namespace {

namespace ego_packet = net::packets::ego_equip;

// CUIEgoEquip::OnButtonClicked 0xE988C0 arms a 1000 ms gauge before CP 536
constexpr auto kEgoEquipGaugeMinInterval = std::chrono::milliseconds(900);
// Shown by OnCheckUpgradeItemResult 0xE97DC0 through Notice_AutoLineChange
constexpr std::string_view kEgoEquipItemRefusedText =
    "This item cannot be used on Zero's weapons.";
// OnItemUpgradeEffect 0xE97EC0 fades the screen for Change Potential
constexpr bool kPotentialResetFade = true;
// Item.wz info/success is a percent
constexpr int32_t kLuckyItemMaxSuccess = 100;

[[nodiscard]] std::optional<game::item::ItemSlotEquip> MakeZeroWeapon(
    const int32_t item_id, const int64_t sn) {
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  if (source == nullptr) {
    return std::nullopt;
  }
  game::item::ItemSlot made = game::item::MakeItem(*source, item_id, 1, sn, 0);
  auto* equip = std::get_if<game::item::ItemSlotEquip>(&made);
  if (equip == nullptr) {
    return std::nullopt;
  }
  return *equip;
}

}  // namespace

void User::OnEgoEquipGaugeComplete(
    const std::chrono::steady_clock::time_point now) {
  if (const auto refused =
          game::item::CheckZeroWeaponWindow(*character_data_)) {
    util::LogDebug("[Item] {} CP 536 refused: {}", character_id_, *refused);
    return;
  }
  if (now - zero_weapon_session_.last_gauge_complete <
      kEgoEquipGaugeMinInterval) {
    util::LogDebug("[Item] {} CP 536 refused: faster than the gauge",
                   character_id_);
    return;
  }
  zero_weapon_session_.last_gauge_complete = now;
  socket_->SendPacket(ego_packet::EgoEquipGaugeCompleteReturn());
}

void User::OnEgoEquipCostRequest(const uint32_t index, const bool confirm) {
  const std::optional<game::item::EgoEquipCost> cost =
      game::item::GetEgoEquipCost(index);
  if (!cost) {
    util::LogDebug("[Item] {} CP 538 index {} has no cost", character_id_,
                   index);
    return;
  }
  if (const auto refused =
          game::item::CheckZeroWeaponWindow(*character_data_)) {
    util::LogDebug("[Item] {} CP 538 refused: {}", character_id_, *refused);
    return;
  }
  const CharacterStat& stat = character_data_->character_stat();
  const bool disable = cost->mesos > stat.money || cost->wp > stat.wp;
  socket_->SendPacket(ego_packet::EgoEquipCreateUpgradeItemCostInfo(
      {.index = static_cast<game::item::EgoEquipCostIndex>(index),
       .cost = *cost,
       .confirm = confirm && !disable,
       .disable = disable}));
}

void User::OnEgoEquipCreateUpgradeItem(
    const uint32_t index, const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} Change Potential (index {}) refused: {}",
                   character_id_, index, why);
    socket_->SendPacket(ego_packet::EgoEquipItemUpgradeEffect(false, false));
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    refuse(*refused);
    return;
  }
  if (index != std::to_underlying(game::item::EgoEquipCostIndex::kPotential)) {
    refuse("only index 1 asks for CP 537");
    return;
  }
  if (const auto refused =
          game::item::CheckZeroWeaponWindow(*character_data_)) {
    refuse(*refused);
    return;
  }
  const auto target = FindUpgradeTarget(kZeroWeaponPosition);
  if (!target) {
    refuse(target.error());
    return;
  }
  if (const auto refused = game::item::CheckEgoEquipPotentialReset(*target)) {
    refuse(*refused);
    return;
  }
  const game::item::EgoEquipCost cost = game::item::kPotentialResetCost;
  const CharacterStat& stat = character_data_->character_stat();
  if (stat.money < cost.mesos || stat.wp < cost.wp) {
    refuse("not enough mesos or WP");
    return;
  }
  const game::item::ItemSlotEquip rolled =
      game::item::RollEgoEquipPotentialReset(*target, *field_->rng());
  if (!IncMoney(-cost.mesos, false) || !IncWp(-cost.wp)) {
    util::LogError("[Item] {} Change Potential cost not fully taken",
                   character_id_);
  }
  util::LogDebug("[Item] {} Change Potential on {}: lines {} {} {}",
                 character_id_, rolled.base.item_id, rolled.option.options[0],
                 rolled.option.options[1], rolled.option.options[2]);
  ApplyEquipUpgrade({}, kZeroWeaponPosition, &rolled, false);
  socket_->SendPacket(
      ego_packet::EgoEquipItemUpgradeEffect(true, kPotentialResetFade));
}

void User::OnEgoEquipCheckUpgradeItem(const InventoryType tab,
                                      const int16_t position,
                                      const uint32_t visible_index) {
  const auto answer = [&](const std::string_view why) {
    if (!why.empty()) {
      util::LogDebug("[Item] {} CP 540 item at {}/{} refused: {}",
                     character_id_, static_cast<int>(std::to_underlying(tab)),
                     position, why);
    }
    socket_->SendPacket(ego_packet::EgoEquipCheckUpgradeItemResult(
        why.empty(),
        why.empty() ? std::string_view{} : kEgoEquipItemRefusedText,
        visible_index));
  };
  if (tab != InventoryType::kConsume && tab != InventoryType::kCash) {
    answer("not a consume or cash tab");
    return;
  }
  if (const auto refused =
          game::item::CheckZeroWeaponWindow(*character_data_)) {
    answer(*refused);
    return;
  }
  const game::item::ItemSlot* slot = character_data_->GetItem(tab, position);
  const wz::ItemTemplate* item =
      slot != nullptr
          ? wz::ItemInfo::Get().GetItem(game::item::Base(*slot).item_id)
          : nullptr;
  if (item == nullptr) {
    answer("no item at the position");
    return;
  }
  const auto target = FindUpgradeTarget(kZeroWeaponPosition);
  if (!target) {
    answer(target.error());
    return;
  }
  if (const auto refused =
          game::item::CheckEgoEquipUpgradeItem(*item, *target)) {
    answer(*refused);
    return;
  }
  zero_weapon_session_.checked_item =
      game::item::ZeroWeaponSession::CheckedItem{
          .tab = tab, .position = position, .item_id = item->item_id()};
  answer({});
}

void User::OnLuckyItemUseRequest(
    const int16_t position, const int16_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} lucky item at {} on {} refused: {}",
                   character_id_, position, equip_position, why);
    ApplyInventoryChange({}, true);
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    refuse(*refused);
    return;
  }
  if (equip_position != kZeroWeaponPosition) {
    refuse("CUIEgoEquip sends -10");
    return;
  }
  if (const auto refused =
          game::item::CheckZeroWeaponWindow(*character_data_)) {
    refuse(*refused);
    return;
  }
  const game::item::ItemSlot* slot =
      character_data_->GetItem(InventoryType::kConsume, position);
  const int32_t item_id = slot != nullptr ? game::item::Base(*slot).item_id : 0;
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr || !game::item::IsZeroLuckyItem(item_id)) {
    refuse("no lucky item at the position");
    return;
  }
  const int32_t set_item_id = item->set_item_category();
  if (set_item_id <= 0) {
    refuse("the lucky item names no set");
    return;
  }
  const auto used =
      game::inventory::PlanUse(*character_data_, InventoryType::kConsume,
                               position, item_id, 1, util::NowUnixMillis());
  if (!used) {
    refuse("lucky item cannot be used");
    return;
  }
  const bool success = RollPercent(
      *field_->rng(), std::clamp(item->success(), 0, kLuckyItemMaxSuccess));
  util::LogDebug("[Item] {} lucky item {} for set {}: {}", character_id_,
                 item_id, set_item_id, success ? "set" : "failed");
  ApplyInventoryChange(*used, true);
  if (success) {
    SetQuestRecord(game::item::kZeroJokerSetQuestId,
                   std::to_string(set_item_id));
    RecalcStats(game::stat::StatLayer::kBasic);
  }
  const net::OutPacket effect = net::packets::user::UserShowItemLuckyItemEffect(
      character_id_, success, set_item_id);
  if (!success || field_ == nullptr) {
    socket_->SendPacket(effect);
    return;
  }
  field_->user_pool().Broadcast(effect);
}

int32_t User::GetZeroWeaponTier() const {
  const auto pair = game::item::FindZeroWeaponPair(*character_data_);
  return pair ? game::item::GetZeroWeaponTier(pair->lazuli.base.item_id) : -1;
}

bool User::UpgradeZeroWeapon(const bool keep_upgrades) {
  const auto pair = game::item::FindZeroWeaponPair(*character_data_);
  if (!pair) {
    return false;
  }
  const game::item::ItemSlotEquip old_lazuli = pair->lazuli;
  const game::item::ItemSlotEquip old_lapis = pair->lapis;
  const int32_t tier = game::item::GetZeroWeaponTier(old_lazuli.base.item_id);
  const std::optional<int32_t> level = game::item::GetNextZeroWeaponLevel(tier);
  if (tier != game::item::GetZeroWeaponTier(old_lapis.base.item_id) || !level ||
      std::cmp_less(character_data_->character_stat().level, *level)) {
    return false;
  }
  const game::item::ZeroWeaponIds ids = game::item::GetZeroWeaponIds(tier + 1);
  std::optional<game::item::ItemSlotEquip> lazuli =
      MakeZeroWeapon(ids.lazuli, old_lazuli.sn);
  std::optional<game::item::ItemSlotEquip> lapis =
      MakeZeroWeapon(ids.lapis, old_lapis.sn);
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const wz::ItemTemplate* old_lazuli_item =
      items.GetItem(old_lazuli.base.item_id);
  const wz::ItemTemplate* old_lapis_item =
      items.GetItem(old_lapis.base.item_id);
  const wz::ItemTemplate* lazuli_item = items.GetItem(ids.lazuli);
  const wz::ItemTemplate* lapis_item = items.GetItem(ids.lapis);
  if (!lazuli || !lapis || old_lazuli_item == nullptr ||
      old_lapis_item == nullptr || lazuli_item == nullptr ||
      lapis_item == nullptr) {
    return false;
  }
  if (keep_upgrades) {
    lazuli = game::item::MirrorZeroWeapon(old_lazuli, *old_lazuli_item, *lazuli,
                                          *lazuli_item);
    lapis = game::item::MirrorZeroWeapon(old_lapis, *old_lapis_item, *lapis,
                                         *lapis_item);
  }
  if (!ReplaceZeroWeapons(*lazuli, *lapis)) {
    return false;
  }
  util::LogInfo("[Item] {} Zero weapons tier {} -> {} ({})", character_id_,
                tier, tier + 1, keep_upgrades ? "upgrades kept" : "fresh");
  return true;
}

bool User::SetZeroWeaponTier(const int32_t tier) {
  if (tier < 0 || tier >= game::item::kZeroWeaponTierCount ||
      !game::job::IsZeroJob(character_data_->character_stat().job)) {
    return false;
  }
  const game::inventory::Inventory& equips =
      character_data_->inventory(InventoryType::kEquip);
  const auto worn_sn = [&](const int16_t position) -> std::optional<int64_t> {
    const game::inventory::InventoryItem* worn = equips.Find(position);
    if (worn == nullptr) {
      return TakeSerialNumber();
    }
    if (!game::item::IsZeroWeaponItem(game::item::Base(worn->item).item_id)) {
      return std::nullopt;
    }
    return worn->sn;
  };
  const std::optional<int64_t> lazuli_sn =
      worn_sn(game::item::kZeroLazuliPosition);
  const std::optional<int64_t> lapis_sn =
      worn_sn(game::item::kZeroLapisPosition);
  if (!lazuli_sn || !lapis_sn) {
    return false;
  }
  const game::item::ZeroWeaponIds ids = game::item::GetZeroWeaponIds(tier);
  const std::optional<game::item::ItemSlotEquip> lazuli =
      MakeZeroWeapon(ids.lazuli, *lazuli_sn);
  const std::optional<game::item::ItemSlotEquip> lapis =
      MakeZeroWeapon(ids.lapis, *lapis_sn);
  return lazuli && lapis && ReplaceZeroWeapons(*lazuli, *lapis);
}

bool User::ReplaceZeroWeapons(const game::item::ItemSlotEquip& lazuli,
                              const game::item::ItemSlotEquip& lapis) {
  game::inventory::Inventory& equips =
      character_data_->mutable_inventory(InventoryType::kEquip);
  game::inventory::InventoryChange change;
  for (const auto& [position, equip] :
       {std::pair{game::item::kZeroLazuliPosition, &lazuli},
        std::pair{game::item::kZeroLapisPosition, &lapis}}) {
    if (!change.Push({.type = InventoryOperationType::kAdd,
                      .tab = InventoryType::kEquip,
                      .position = position,
                      .value = 1,
                      .item_id = equip->base.item_id,
                      .date_expire = equip->base.date_expire,
                      .client_only = true})) {
      return false;
    }
  }
  for (const auto& [position, equip] :
       {std::pair{game::item::kZeroLazuliPosition, &lazuli},
        std::pair{game::item::kZeroLapisPosition, &lapis}}) {
    if (character_data_->ex().memorial_cube_equip_position == position &&
        character_data_->GetItem(InventoryType::kHeld,
                                 game::inventory::kMemorialCubeItemPosition) !=
            nullptr) {
      ClearMemorialCube(true);
    }
    equips.Put({.position = position, .sn = equip->sn, .item = *equip});
  }
  MarkDirty();
  ApplyInventoryChange(change, false);
  BroadcastAvatarModified();
  return true;
}

}  // namespace lonems::user
