#ifndef LONEMS_USER_USER_H_
#define LONEMS_USER_USER_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "account/account.h"
#include "client/client_environment.h"
#include "client/client_identity.h"
#include "game/android/android.h"
#include "game/android/android_info.h"
#include "game/anti_macro/anti_macro.h"
#include "game/character/character_data.h"
#include "game/character/core_aura/core_aura.h"
#include "game/character/timed_record.h"
#include "game/chat/chat.h"
#include "game/combat/calc_damage/set_damaged.h"
#include "game/combat/combat.h"
#include "game/combat/damage_replay.h"
#include "game/combat/grenade.h"
#include "game/combat/summoned_damage_replay.h"
#include "game/companion/companion.h"
#include "game/constants/companion/android_constants.h"
#include "game/constants/item/trunk_constants.h"
#include "game/constants/job/evan_constants.h"
#include "game/constants/social/friend_constants.h"
#include "game/constants/social/mini_room_constants.h"
#include "game/evolving/evolving_system.h"
#include "game/familiar/familiar.h"
#include "game/field/follow_character.h"
#include "game/field/pool/open_gate_pool.h"
#include "game/field/pool/town_portal_pool.h"
#include "game/field/the_seed/the_seed.h"
#include "game/gachapon/gachapon.h"
#include "game/inventory/bag.h"
#include "game/inventory/inventory_change.h"
#include "game/inventory/item_sn_allocator.h"
#include "game/item/exp_coupon.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "game/item/item_use.h"
#include "game/item/lottery_item.h"
#include "game/item/nebulite.h"
#include "game/item/soul_weapon.h"
#include "game/item/zero_weapon.h"
#include "game/mini_room/mini_room.h"
#include "game/mini_room/shop/shop_scanner.h"
#include "game/pet/pet.h"
#include "game/profession/gather.h"
#include "game/profession/making.h"
#include "game/profession/profession.h"
#include "game/quest/quest_act.h"
#include "game/revive/revive.h"
#include "game/reward_box/reward_box.h"
#include "game/rune_stone/rune_stone.h"
#include "game/shop/shop.h"
#include "game/skill/area_dot_request.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_level.h"
#include "game/skill_pet/skill_pet.h"
#include "game/stat/real_equip.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "net/client_socket.h"
#include "net/packets/field/decomposer_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "script/conversation.h"
#include "user/active_look.h"
#include "user/direction_mode.h"
#include "user/direction_state.h"
#include "user/key_mapped/key_mapped_data.h"
#include "user/mob_skill_victim_state.h"
#include "user/profession/profession_state.h"
#include "user/world_notifier.h"
#include "util/rng.h"
#include "world/alliance/alliance.h"
#include "world/guild/guild.h"
#include "world/party/party.h"
#include "world/trunk/trunk.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

struct CharacterSnapshot;

enum class UserState : uint8_t {
  kEntering,
  kInField,
  kInTransit,
  kMigrated,
  kDetached,
  // In the cash shop: no field, the CashShopServer owns the user
  kInCashShop,
};

struct FieldPosition {
  int16_t x = 0;
  int16_t y = 0;
  uint16_t foothold = 0;
  uint8_t move_action = 0;
};

// CUserRemote::Init 0x1571810 effect flag byte and the values it gates
struct RemoteEffects {
  std::optional<int32_t> pvp_rage_time;
  std::optional<int32_t> pvp_champion_time;
  std::optional<int32_t> hit_period_remain_revive;
};

// CUserRemote::Init 0x1571810 Flashfire 12101025 placement
struct FlashfirePosition {
  int32_t skill_level = 0;
  int32_t unknown_ignored = 0;
  int16_t x = 0;
  int16_t y = 0;
};

// CUserRemote::Init 0x1571810 Flashfire block. The position is optional
struct Flashfire {
  std::optional<FlashfirePosition> position;
};

// Where an attack gate says the skill's hit test is centred
struct AttackOrigin {
  int32_t skill_id = 0;
  game::combat::AttackPoint point;
  int32_t extra_reach_x = 0;
};

// CUserRemote::Init 0x1571810 effect from CUser::SetKeyDownSkillStart 0x15675E0
struct ActiveSkillEffect {
  int32_t skill_id = 0;
  int32_t skill_level = 0;
  int32_t unknown_f7a0 = 0;
  int32_t action_speed = 0;
  int16_t rect_move_x = 0;
  int16_t rect_move_y = 0;
};

// CUserLocal::UpdatePassiveSkillData 0x152C360, the last CP 530 sent
struct PassiveSkillInfoUpdate {
  uint32_t update_time = 0;
  bool character_potential_psd_lock_free = false;
  bool temporary_stat_psd_lock_free = false;
};

// CWvsContext::DecodeStarPlanetRoundInfo 0x1663D00 in CStage::OnSetField
struct StarPlanetRoundInfo {
  int32_t round_id = 0;
  uint8_t round_state = 0;
  uint64_t round_end_date = 0;
};

// CWvsContext::SendGetUpFromChairRequest 0x167A600: CP 102 seat when standing
inline constexpr int16_t kNoFieldSeat = -1;

// ReviveInPlace's percent for a revive to full HP
inline constexpr int32_t kReviveFullHpPercent = 100;

// What other clients draw for this user (CUserRemote::Init 0x1571810)
struct RemoteUserState {
  int32_t name_tag_mark = 0;
  int32_t total_chuc = 0;
  int32_t vehicle_item_id = 0;
  uint32_t driver_character_id = 0;
  std::vector<std::pair<int32_t, uint32_t>> passengers_by_seat;
  int32_t carry_item_effect = 0;
  int32_t active_effect_item = 0;
  int32_t bling_monkey_item = 0;
  int32_t completed_set_item_id = 0;
  int16_t field_seat_id = kNoFieldSeat;
  int32_t portable_chair_id = 0;
  std::string portable_chair_msg;
  int32_t chair_rand_effect = 0;
  bool gm_effect = false;
  // CWvsContext::SetADBoard 0x141FC90, kept by the client across fields
  std::string ad_board;
  RemoteEffects effects;
  int32_t evan_dragon_glide_riding = 0;
  // CUser::CUser 0x147D67E sets +46792 to 1, LP 480 changes it
  bool soul_effect = true;
  std::optional<Flashfire> flashfire;
  std::vector<int32_t> trend_shop_look;
  std::vector<uint32_t> linked_users;
  std::optional<ActiveSkillEffect> active_skill_effect;
  // CUser::OnSetTeam 0x1410930 -> CUser+0xBB40, 0 outside PvP
  int32_t team = 0;
  // CWvsContext+29902, which OnLeaveGame 0x16A1800 clears on every entry
  bool dress_changed = false;
};

// CWvsContext::SendSitOnPortableChairRequest 0x16A4FE0, CP 103
struct PortableChairSitRequest {
  int32_t item_id = 0;
  // CharacterData::GetItem, or GetItemInBag 0x6C2620 when in_bag
  int32_t position = 0;
  bool in_bag = false;
  // Set for is_text_chair_item 0x140DBF0 chairs, which carry a message
  bool has_message = false;
  std::string message;
  // The randEffect child the client rolled, or the child count for none
  int32_t rand_effect = 0;
};

using game::inventory::ItemDelta;

// Who asked for a quest act and how
struct QuestRequest {
  int32_t npc_template_id = 0;
  // CP 253 mode 2 last u32, the chosen prop -1 reward
  int32_t selection = -1;
  // Scripts skip the demand check, never the act check
  bool force = false;
};

enum class QuestActResult : uint8_t {
  kDone,
  kDemandFailed,
  kActFailed,
};

// Running timeLimit quests one user may hold at once
inline constexpr size_t kMaxQuestTimers = 16;

struct QuestActOutcome {
  QuestActResult result = QuestActResult::kDemandFailed;
  // Act.img transferField and portalName, for the caller to warp
  int32_t transfer_field = 0;
  std::string_view portal_name;
};

// An open CShopDlg: the snapshot keeps the slot indices it was shown
struct OpenShopSession {
  std::shared_ptr<const game::shop::ShopInfo> snapshot;
  const game::shop::NpcShop* shop = nullptr;
  int32_t npc_template_id = 0;
  std::optional<uint32_t> npc_object_id;
};

// An open CTrunkDlg: the NPC it opened at and that NPC's Npc.wz costs
struct OpenTrunkSession {
  int32_t npc_template_id = 0;
  uint32_t npc_object_id = 0;
  int32_t cost_get = 0;
  int32_t cost_put = 0;
};

// A CTrunkDlg whose rows are loading. Only the current ticket opens it
struct LoadingTrunkSession {
  OpenTrunkSession session;
  uint64_t load = 0;
};

struct OpenGachaponSession {
  std::shared_ptr<const game::gachapon::GachaponInfo> snapshot;
  game::gachapon::GachaponTabs tabs;
};

// The one shop, trunk or Gachapon window a user has, from open to close
using NpcDialog =
    std::variant<std::monostate, OpenShopSession, LoadingTrunkSession,
                 OpenTrunkSession, OpenGachaponSession>;

// Whether the trunk in memory is known saved. Unsaved rides every snapshot
enum class TrunkSaveState : uint8_t {
  kSaved,
  kSaving,
  kUnsaved,
};

// What a user is in the middle of, for User::Busy
enum class UserActivity : uint16_t {
  kConversation = 1U << 0U,
  kShop = 1U << 1U,
  kTrunk = 1U << 2U,
  kTrunkMove = 1U << 3U,
  kLinkSkillRequest = 1U << 4U,
  kMiniRoom = 1U << 5U,
  kMiniRoomSave = 1U << 6U,
  kRewardBoxClaim = 1U << 7U,
  kDirectionMode = 1U << 8U,
  kInGameDirectionMode = 1U << 9U,
  kStoreBank = 1U << 10U,
  kGachapon = 1U << 11U,
};

inline constexpr std::array kUserActivities{UserActivity::kConversation,
                                            UserActivity::kShop,
                                            UserActivity::kTrunk,
                                            UserActivity::kTrunkMove,
                                            UserActivity::kLinkSkillRequest,
                                            UserActivity::kMiniRoom,
                                            UserActivity::kMiniRoomSave,
                                            UserActivity::kRewardBoxClaim,
                                            UserActivity::kDirectionMode,
                                            UserActivity::kInGameDirectionMode,
                                            UserActivity::kStoreBank,
                                            UserActivity::kGachapon};

// The activities one request is refused for. The rest it tolerates
class UserActivities {
 public:
  constexpr UserActivities(const std::initializer_list<UserActivity> list) {
    for (const UserActivity activity : list) {
      bits_ = static_cast<uint16_t>(bits_ | std::to_underlying(activity));
    }
  }
  [[nodiscard]] constexpr bool Has(const UserActivity activity) const {
    return (bits_ & std::to_underlying(activity)) != 0;
  }

 private:
  uint16_t bits_ = 0;
};

// The guarded LP 1087 a move answers with once it is saved
struct TrunkReply {
  game::constants::TrunkResult result =
      game::constants::TrunkResult::kGetSuccess;
  uint64_t flags = 0;
};

// A tester's edit of one pet's item. Unset values stay
struct PetStatEdit {
  std::optional<uint8_t> level;
  std::optional<int16_t> tameness;
  std::optional<uint8_t> repleteness;
  std::optional<int64_t> date_dead;
  std::optional<uint16_t> skill;
  std::optional<int16_t> giant_rate;
};

enum class DeathHpSend : uint8_t {
  kAfterDeathCounted,
  kClientAlreadyKnows,
};

enum class DeathCountUiKind : uint8_t {
  kNone,
  kRemainLife,
  kDeathCountInfo,
};

struct DeathCountUi {
  DeathCountUiKind kind = DeathCountUiKind::kNone;
  int32_t value = 0;
};

enum class HpRecoveryKind : uint8_t {
  kRecovery,
  kHealSkill,
};

// CalcDamage::SetSeed takes three seeds from SetField
inline constexpr size_t kDamageSeedCount = 3;
using DamageSeeds = std::array<uint32_t, kDamageSeedCount>;

class User : public std::enable_shared_from_this<User> {
  /*
   * Where all the main gameplayer mutators will reside I.E.
   */
 public:
  // A migration passes the buffs it carried, so the first stats include them
  User(std::shared_ptr<net::ClientSocket> socket, uint64_t session,
       account::Account account,
       std::unique_ptr<game::character::CharacterData> character_data,
       KeyMappedData key_mapped,
       game::stat::TemporaryStats temporary_stats = {},
       UserState state = UserState::kEntering);

  [[nodiscard]] net::ClientSocket& socket() const { return *socket_; }
  [[nodiscard]] uint64_t session() const { return session_; }
  [[nodiscard]] uint32_t account_id() const { return account_.id(); }
  [[nodiscard]] uint32_t character_id() const { return character_id_; }
  [[nodiscard]] const account::Account& account() const { return account_; }
  [[nodiscard]] account::Account& mutable_account() { return account_; }

  // Takes a balance the database just saved and shows its Maple Points
  void SetCashBalance(const db::CashBalance& balance);
  bool IncMaplePoint(int32_t amount, bool show_message);

  [[nodiscard]] UserState state() const { return state_; }
  void set_state(UserState state) { state_ = state; }
  // Only OnEnterField sets kInField, with the field, and OnLeaveField ends both
  [[nodiscard]] bool in_field() const {
    return state_ == UserState::kInField && field_ != nullptr;
  }

  [[nodiscard]] const game::character::CharacterData& character_data() const {
    assert(character_data_ != nullptr);
    return *character_data_;
  }
  [[nodiscard]] game::character::CharacterData& mutable_character_data() {
    assert(character_data_ != nullptr);
    return *character_data_;
  }
  [[nodiscard]] const KeyMappedData& key_mapped() const { return key_mapped_; }
  [[nodiscard]] KeyMappedData& mutable_key_mapped() { return key_mapped_; }
  [[nodiscard]] const game::stat::SecondaryStat& secondary_stat() const {
    return secondary_stat_;
  }
  [[nodiscard]] const game::stat::BasicStat& basic_stat() const {
    return basic_stat_;
  }
  [[nodiscard]] const game::stat::ForcedStat& forced_stat() const {
    return forced_stat_;
  }
  [[nodiscard]] const game::stat::PassiveSkillData& passive_skill_data() const {
    return passive_skill_data_;
  }
  // CharacterData +3367 .. +3523 of the client, rebuilt with the stats
  [[nodiscard]] const game::stat::AdditionalItemEffect& additional_item_effect()
      const {
    return additional_item_effect_;
  }
  // CharacterData +2010 of the client, rebuilt with the stats
  [[nodiscard]] const game::stat::EquippedSetItems& equipped_set_items() const {
    return equipped_set_items_;
  }
  // Rebuilds the derived stats from this layer down after an input changed
  void RecalcStats(
      game::stat::StatLayer from = game::stat::StatLayer::kPassiveSkill);
  // The skill event hooks this user runs, rebuilt with the stats
  [[nodiscard]] const game::skill::SkillEventSubscriptions& skill_events()
      const {
    return skill_events_;
  }
  // Hook values the client keeps in CWvsContext members no packet carries
  [[nodiscard]] const game::skill::SkillValues& skill_values() const {
    return skill_values_;
  }
  // The CP 146s whose attack has not come yet, empty in every new field
  [[nodiscard]] game::skill::HeldAreaDotRequests& held_area_dots() {
    return held_area_dots_;
  }
  // False when full. A skill's first or last value rebuilds the subscriptions
  bool SetSkillValue(int32_t skill_id, size_t index, int64_t value);
  void ClearSkillValues(int32_t skill_id);
  // A value a client check keeps in CWvsContext and acknowledges with CP 255
  // (CheckDragonFury 0x16D5BB0): skill_values() holds it at once, the damage
  // replay once the client applied it. False when full
  bool SetClientCalcDamageValue(int32_t skill_id, size_t index, int64_t value);
  // The skill's whole set at once, which one CP 255 acknowledges
  bool SetClientCalcDamageValues(int32_t skill_id,
                                 std::span<const int64_t> values);
  [[nodiscard]] const game::skill::ClientCalcDamageValues&
  client_calc_damage_values() const {
    return client_calc_damage_values_;
  }
  [[nodiscard]] game::skill::ClientCalcDamageValues&
  mutable_client_calc_damage_values() {
    return client_calc_damage_values_;
  }
  // CP 255 kUserCalcDamageStatSetRequest
  void OnCalcDamageStatSetRequest();
  // Sends LP 578 and LP 550 for each passive effect that changed
  void SyncPassiveEffects();
  // kStatChanged of a SetField with CharacterData (0xCF6E3C), whose checks
  // the client runs before its first attack in the field
  void RunSetFieldStatEvents();
  void FinishTemporaryStatExpiry();

  [[nodiscard]] const RemoteUserState& remote_state() const {
    return remote_state_;
  }

  [[nodiscard]] const game::field::FollowCharacterState& follow() const {
    return follow_;
  }
  void set_follow(game::field::FollowCharacterState state) { follow_ = state; }
  bool TakeFollowRequest(std::chrono::steady_clock::time_point now) {
    if (now < next_follow_request_) {
      return false;
    }
    // CWvsContext::SendFollowCharacterRequest 0x17002E1 gates requests for 1 s
    next_follow_request_ = now + std::chrono::seconds(1);
    return true;
  }
  [[nodiscard]] uint32_t driver_id() const {
    return follow_.phase == game::field::FollowPhase::kPassenger
               ? follow_.peer->character_id()
               : game::field::kNoFollowCharacter;
  }
  [[nodiscard]] uint32_t passenger_id() const {
    return follow_.phase == game::field::FollowPhase::kDriver
               ? follow_.peer->character_id()
               : game::field::kNoFollowCharacter;
  }

  [[nodiscard]] const std::vector<std::pair<uint32_t, uint32_t>>&
  client_options() const {
    return client_options_;
  }
  [[nodiscard]] bool dev() const { return dev_; }
  [[nodiscard]] bool can_notify_announced_quest() const {
    return can_notify_announced_quest_;
  }
  [[nodiscard]] const std::vector<std::pair<int32_t, std::string>>&
  text_equip_info() const {
    return text_equip_info_;
  }

  [[nodiscard]] const std::optional<StarPlanetRoundInfo>&
  star_planet_round_info() const {
    return star_planet_round_info_;
  }
  // Present while a Tower of Oz record is attached to this session
  [[nodiscard]] const std::optional<game::field::TheSeedRun>& the_seed() const {
    return the_seed_;
  }
  [[nodiscard]] std::optional<game::field::TheSeedRun>& mutable_the_seed() {
    return the_seed_;
  }
  [[nodiscard]] const std::optional<game::item::PendingLottery>&
  pending_lottery() const {
    return pending_lottery_;
  }
  void set_pending_lottery(std::optional<game::item::PendingLottery> pending) {
    pending_lottery_ = std::move(pending);
  }
  [[nodiscard]] std::optional<game::item::PendingLottery>
  take_pending_lottery() {
    return std::exchange(pending_lottery_, std::nullopt);
  }

  [[nodiscard]] game::field::Field* field() const { return field_; }
  [[nodiscard]] const FieldPosition& position() const { return position_; }
  [[nodiscard]] const std::optional<game::combat::RepeatSkill>& repeat_skill()
      const {
    return repeat_skill_;
  }
  // A new cast replaces the pending one, as the client's single slot does
  void SetSerialAttack(const game::combat::SerialAttack& serial) {
    serial_attack_ = serial;
  }
  [[nodiscard]] std::optional<game::combat::SerialAttack> TakeSerialAttack() {
    return std::exchange(serial_attack_, std::nullopt);
  }
  [[nodiscard]] uint32_t last_shared_field() const {
    return last_shared_field_;
  }

  [[nodiscard]] bool character_data_sent() const {
    return character_data_sent_;
  }
  void set_character_data_sent() { character_data_sent_ = true; }
  [[nodiscard]] const DamageSeeds& damage_seeds() const {
    return damage_seeds_;
  }
  // CalcDamage +0, seeded with damage_seeds() as the client seeds it
  [[nodiscard]] const game::combat::DamageReplay& damage_replay() const {
    return damage_replay_;
  }
  [[nodiscard]] game::combat::DamageReplay& mutable_damage_replay() {
    return damage_replay_;
  }
  // CalcDamage +0x40 and +0x104, which CP 111 draws
  [[nodiscard]] const game::combat::MobHitReplay& mob_hit_replay() const {
    return mob_hit_replay_;
  }
  [[nodiscard]] game::combat::MobHitReplay& mutable_mob_hit_replay() {
    return mob_hit_replay_;
  }
  // CalcDamage +0xA0, which CP 503 summon attacks draw
  [[nodiscard]] const game::combat::SummonedDamageReplay&
  summoned_damage_replay() const {
    return summoned_damage_replay_;
  }
  [[nodiscard]] game::combat::SummonedDamageReplay&
  mutable_summoned_damage_replay() {
    return summoned_damage_replay_;
  }
  // Every P/MDamageForSvM input of one CP 503. skills must outlive it
  [[nodiscard]] game::combat::SummonedReplayInput MakeSummonedReplayInput(
      const game::summoned::Summoned& summoned,
      const game::summoned::SummonedAttackRequest& request,
      const game::combat::CalcDamageSkillSource& skills) const;
  // Every P/MDamageForPvM input of one attack. skills must outlive it
  [[nodiscard]] game::combat::AttackReplayInput MakeAttackReplayInput(
      const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
      const game::combat::CalcDamageSkillSource& skills,
      const game::combat::AttackCount& count) const;
  void RecordFreshMobStatus(const game::mob::Mob& mob,
                            game::mob::MobStatFlag stat,
                            std::chrono::steady_clock::time_point now);
  void ClearFreshMobStatuses() { fresh_mob_status_count_ = 0; }
  [[nodiscard]] std::span<const game::combat::FreshMobStatus>
  fresh_mob_statuses() const {
    return std::span(fresh_mob_statuses_).first(fresh_mob_status_count_);
  }
  // The lines and targets the client's sender gives this attack
  [[nodiscard]] game::combat::AttackCount GetAttackCount(
      const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
      int32_t skill_level,
      const game::combat::CalcDamageSkillSource& skills) const;
  // The same under other temporary stats, such as ones that just ended
  [[nodiscard]] game::combat::AttackCount GetAttackCount(
      const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
      int32_t skill_level, const game::combat::CalcDamageSkillSource& skills,
      const game::stat::TemporaryStats& temporary) const;
  // CUserLocal::GetTotalCHUC 0x149E280
  [[nodiscard]] int32_t GetTotalChuc() const;
  // CUserLocal::GetStarForceClass 0x1488DA0, 5 outside a field
  [[nodiscard]] int32_t GetStarForceClass() const;
  // Every P/MDamageForMvP input of one CP 111. skills must outlive it
  [[nodiscard]] game::combat::MobHitInput MakeMobHitInput(
      const game::combat::HitRequest& hit,
      const game::combat::CalcDamageSkillSource& skills) const;
  // CP 111 lined up with the client's +0x40 and +0x104 streams
  [[nodiscard]] game::combat::HitReplay ReplayMobHit(
      const game::combat::HitRequest& hit,
      std::chrono::steady_clock::time_point now);
  // A CP 504 mob hit on a summon, on the owner's +0x104 stream
  [[nodiscard]] game::combat::HitReplay ReplaySummonedHit(
      const game::combat::HitRequest& hit,
      std::chrono::steady_clock::time_point now);
  // One LP 614 line a second about a mismatch, more counts the rest
  void NotifyDamageMismatch(std::string_view what, int32_t client,
                            int32_t server, uint32_t more,
                            std::chrono::steady_clock::time_point now);
  // One LP 614 line a second per kind, the reason is in the log line
  void NotifyCombatNotice(game::combat::CombatNotice kind,
                          std::string_view what,
                          std::chrono::steady_clock::time_point now);
  // CField+840, from SetField. CP 85 / 100 / 244 / 245 send it back
  [[nodiscard]] uint8_t field_key() const { return field_key_; }
  // CWvsContext+0x6948, which only LP 90 OnSetMapTransferKey 0x1663E50 sets
  [[nodiscard]] uint32_t map_transfer_key() const { return map_transfer_key_; }

  [[nodiscard]] const std::optional<script::ConversationHandle>& conversation()
      const {
    return conversation_;
  }
  void set_conversation(const script::ConversationHandle handle) {
    conversation_ = handle;
  }
  void clear_conversation() { conversation_.reset(); }
  [[nodiscard]] bool IsDoing(UserActivity activity) const;
  // True while any of the blockers runs
  [[nodiscard]] bool Busy(UserActivities blockers) const;

  [[nodiscard]] bool dirty() const { return edit_seq_ > saved_edit_seq_; }
  void MarkDirty() { ++edit_seq_; }
  [[nodiscard]] uint64_t edit_seq() const { return edit_seq_; }
  void MarkSaved(const uint64_t seq) {
    saved_edit_seq_ = std::max(saved_edit_seq_, seq);
  }
  // The edit_seq the save covers. Autosave skips the user until each finishes
  [[nodiscard]] uint64_t BeginSave() {
    ++saves_in_flight_;
    return edit_seq_;
  }
  void FinishSave(uint64_t edit_seq, bool committed);
  [[nodiscard]] bool save_in_flight() const { return saves_in_flight_ != 0; }
  [[nodiscard]] std::chrono::steady_clock::time_point last_snapshot_at() const {
    return last_snapshot_at_;
  }

  // CUser::SetActiveEffectItem 0x1449190 for CP 117, 0 clears it
  [[nodiscard]] ActiveLookChange SetActiveEffectItem(
      int32_t item_id, std::chrono::steady_clock::time_point now);
  // CWvsContext+0x688C, shared by CP 117 and CP 925. False while it waits
  [[nodiscard]] bool StampActiveEffectItemChange(
      std::chrono::steady_clock::time_point now);

  // CP 121: only the job's own wing, never morphed, relayed once per change
  [[nodiscard]] ActiveLookChange AnnounceDefaultWing(
      int32_t item_id, std::chrono::steady_clock::time_point now);
  // CP 415 from SetDressChangedState 0x1675CA0, LP 549 to the others
  void OnSetDressChangedRequest(bool dressed,
                                std::chrono::steady_clock::time_point now);
  // CP 172 of a Dress-Up outfit, exclusive: LP 258 or the unlock alone
  void OnDressUpClotheItemUse(int16_t position, int32_t item_id);
  // LP 258 dresses the client, so the others see the dressed look too
  void SetDressUpInfo(const game::character::DressUpInfo& info);
  // The look UserEnterField and LP 549 show: dressed for a dressed AB
  [[nodiscard]] bool dress_changed() const {
    return remote_state_.dress_changed;
  }

  // CUser::SetActiveNickItem 0x1448B40 for CP 119, kept in QR 7290
  [[nodiscard]] ActiveLookChange SetActiveNickItem(
      int32_t item_id, int32_t position,
      std::chrono::steady_clock::time_point now);
  // CUser::SetActiveDamageSkin 0x140ED60 for CP 120 (CUser+44496)
  [[nodiscard]] ActiveLookChange SetActiveDamageSkin(
      int32_t skin, std::chrono::steady_clock::time_point now);
  [[nodiscard]] int32_t active_damage_skin() const;
  // Writes QR 7291 (LP 58) before LP 479, so the client's CP 120 is a no-op
  [[nodiscard]] DamageSkinChange SetDamageSkin(int32_t skin);
  // CUser::SetCustomizeEffect 0x141F560 for CP 569, kept in QR 7292
  [[nodiscard]] ActiveLookChange SetCustomizeEffect(
      int32_t item_id, int32_t position,
      std::chrono::steady_clock::time_point now);

  [[nodiscard]] std::chrono::steady_clock::time_point
  last_character_info_request() const {
    return last_character_info_request_;
  }
  void set_last_character_info_request(
      const std::chrono::steady_clock::time_point now) {
    last_character_info_request_ = now;
  }
  // CP 700 member search and CP 701 party search, for the server cooldown
  [[nodiscard]] std::chrono::steady_clock::time_point& last_party_search(
      const bool members) {
    return members ? last_party_member_search_ : last_party_search_;
  }
  [[nodiscard]] std::chrono::steady_clock::time_point&
  last_tower_rank_request() {
    return last_tower_rank_request_;
  }
  [[nodiscard]] game::chat::ChatHelper& mutable_chat_helper() {
    return chat_helper_;
  }
  // CWvsContext::SendEmotionChange 0x16FFA80 gate. True takes the slot
  [[nodiscard]] bool TryEmotionChange(
      std::chrono::steady_clock::time_point now);
  // One CP 337 or CP 340 from the budget. False drops it
  [[nodiscard]] bool TryFriendRequest(
      std::chrono::steady_clock::time_point now);
  // CP 337 10. LP 101 43 raises the cap, LP 101 44 refuses it
  [[nodiscard]] bool IncFriendMax();

  [[nodiscard]] bool party_invitable() const { return party_invitable_; }
  // A CP 227 whose database work has not answered yet
  [[nodiscard]] bool link_skill_request_pending() const {
    return link_skill_request_pending_;
  }
  void set_link_skill_request_pending(const bool pending) {
    link_skill_request_pending_ = pending;
  }
  void set_party_invitable(const bool invitable) {
    party_invitable_ = invitable;
  }
  // The PartyService's slots, sent after every membership change
  [[nodiscard]] const world::party::PartyMembers& party_members() const {
    return party_members_;
  }
  // Moves the door data between LP 107 and the party when the party changes
  void set_party_members(const world::party::PartyMembers& members);
  // The GuildService's view of this user's guild, guild id 0 for none
  [[nodiscard]] const world::guild::GuildMembership& guild_membership() const {
    return guild_membership_;
  }
  void set_guild_membership(const world::guild::GuildMembership& membership) {
    guild_membership_ = membership;
  }
  // LP 105 InputGuildName: the client's name input for a new guild
  void OpenGuildNameInput();
  // LP 105 InputMark: the client's guild mark dialog
  void OpenGuildMarkInput();
  // Asks the guild service to disband the user's guild. False when the user
  // is not its master or not on a channel
  [[nodiscard]] bool DisbandGuild() const;
  // The alliance NPC's requests. Each pays its fee here and asks the guild
  // service, which answers the guilds with LP 106
  [[nodiscard]] world::alliance::AllianceRefusal CheckAllianceCreate(
      uint32_t* partner_id) const;
  [[nodiscard]] world::alliance::AllianceRefusal CreateAlliance(
      std::string_view name);
  [[nodiscard]] world::alliance::AllianceRefusal CheckAllianceCapacityRaise()
      const;
  [[nodiscard]] world::alliance::AllianceRefusal IncreaseAllianceCapacity();
  [[nodiscard]] world::alliance::AllianceRefusal ChangeAllianceName(
      std::string_view name) const;
  // The master or a sub master
  [[nodiscard]] world::alliance::AllianceRefusal SetAllianceNotice(
      std::string_view notice) const;
  [[nodiscard]] world::alliance::AllianceRefusal DisbandAlliance() const;
  // Heracle's guild requests. The capacity raise pays its fee here
  [[nodiscard]] world::guild::GuildRefusal CheckGuildCapacityRaise() const;
  [[nodiscard]] world::guild::GuildRefusal IncreaseGuildCapacity();
  [[nodiscard]] world::guild::GuildRefusal ChangeGuildName(
      std::string_view name) const;
  // Case 106, the ranking dialog. False when not on a channel
  [[nodiscard]] bool ShowGuildRanking() const;
  [[nodiscard]] bool ShowDojangRanking() const;
  // Pays a pending_money debt to this session once, so the next save
  // deletes the row. False when it would pass the meso cap
  [[nodiscard]] bool ClaimPendingMoney(uint64_t request_id, int64_t money);
  // Set by the channel the user entered, unset in the cash shop
  void set_world_notifier(WorldNotifier* notifier) {
    world_notifier_ = notifier;
  }
  [[nodiscard]] WorldNotifier* world_notifier() const {
    return world_notifier_;
  }
  // EXP gained since the last report, the guild's commitment source
  [[nodiscard]] int64_t TakeGuildCommitment() {
    return std::exchange(pending_guild_commitment_, 0);
  }
  [[nodiscard]] const std::optional<PassiveSkillInfoUpdate>&
  passive_skill_info_update() const {
    return passive_skill_info_update_;
  }
  void set_passive_skill_info_update(const PassiveSkillInfoUpdate& update) {
    passive_skill_info_update_ = update;
  }

  // From the ticket the user entered with. A channel change reuses it
  [[nodiscard]] const client::ClientIdentity& client_identity() const {
    return client_identity_;
  }
  void set_client_identity(const client::ClientIdentity& identity) {
    client_identity_ = identity;
  }
  // CField::SendTransferChannelRequest 0x78F580 gate. True takes the slot
  [[nodiscard]] bool TryTransferChannelRequest(
      std::chrono::steady_clock::time_point now);

  [[nodiscard]] const client::ClientEnvironment& client_environment() const {
    return client_environment_;
  }
  void set_client_environment(client::ClientEnvironment environment) {
    client_environment_ = std::move(environment);
  }

  // Only Field::AddUser and Field::RemoveUser call these two
  void OnEnterField(game::field::Field& field, uint32_t field_id,
                    const FieldPosition& position);
  void OnLeaveField();

  // LP 599. Set false with a delay releases the client's lock that much later
  void SetDirectionMode(bool set, int32_t delay_ms);
  [[nodiscard]] bool direction_mode() const {
    return direction_state_.direction_mode;
  }
  // LP 600, which also clears the client's visited direction nodes
  void SetInGameDirectionMode(bool set, const InGameDirectionFrame& frame = {});
  [[nodiscard]] bool in_game_direction_mode() const {
    return direction_state_.in_game_direction.has_value();
  }
  // LP 640 ForcedFlip. False while the in-game direction mode is off
  bool SetForcedFlip(InGameForcedFlip flip);
  // Any other LP 640. False while the in-game direction mode is off
  bool SendInGameDirectionEvent(const net::OutPacket& packet);
  // LP 601, hides the other users the way Map.wz standAlone does
  void SetStandAloneMode(bool on);
  // Ends a pending node, releases the camera, the modes and stand-alone
  void ReleaseDirectionModes();
  // LP 47 with the stats a field forces, which BasicStat then uses
  void SetForcedStat(const game::stat::ForcedStat& stat);
  // LP 48 when any stat is forced, run on every field leave
  void ResetForcedStat();
  // LP 602. CUserLocal::Init 0x152E36E re-hires it on each field this session
  void HireTutor(bool hire);
  // LP 603 hint, hiring first when this session has no tutor
  void TutorHint(int32_t hint, int32_t duration_ms);
  // LP 603 text, hiring first when this session has no tutor
  void TutorSay(std::string_view text, int32_t width, int32_t duration_ms);
  [[nodiscard]] DirectionState& direction_state() { return direction_state_; }
  [[nodiscard]] const DirectionState& direction_state() const {
    return direction_state_;
  }
  // CAnimationDisplayer::Effect_Reserved 0x50F280
  [[nodiscard]] bool ShowReservedEffect(
      std::string_view scene, std::chrono::steady_clock::time_point now,
      bool screen_coord = false);
  // True once for the CP 85 target the last scene sends, after its start
  [[nodiscard]] bool TakeReservedTransfer(
      int32_t field_id, std::chrono::steady_clock::time_point now);

  void OnMove(const FieldPosition& position) {
    if (follow_.phase == game::field::FollowPhase::kPassenger) {
      return;
    }
    position_ = position;
    if (follow_.phase == game::field::FollowPhase::kDriver) {
      follow_.peer->position_ = game::field::FollowCharacterPosition(*this);
    }
  }
  void OnMovePathRelayed(const game::field::MovePath& path);
  void TakeAttackPosition(int16_t x, int16_t y);

  // The one StatChanged path every CharacterStat mutator ends in
  void SendStatChanged(uint64_t flags);
  // Sets the level, clears EXP and shows a level up. False out of range
  [[nodiscard]] bool SetLevel(uint8_t level);

  // False when delta is 0 or the mesos would leave [0, kMaxMoney]
  [[nodiscard]] bool CanIncMoney(int64_t delta) const;
  // False leaves the character unchanged and sends nothing
  [[nodiscard]] bool IncMoney(int64_t delta, bool show_message);
  // Levels up while the EXP reaches get_next_level_exp. EXP never goes below 0
  [[nodiscard]] bool IncExp(int64_t delta, bool show_message);
  // The same, with the message's EXP line set from delta minus its bonuses
  [[nodiscard]] bool IncExp(
      int64_t delta, const net::packets::message::IncExpMessage& message);
  // A mob kill's share, its party bonus and this user's buff and item bonuses
  [[nodiscard]] bool GainMobExp(int64_t share, int64_t party_bonus,
                                bool is_last_hit);
  // The worn growth items' share of exp, LP 42 for every item it changed
  void GainEquipExp(int64_t exp, util::Rng& rng);
  // Stops at 0 and int32 max, LP 224. A gain may raise the Honor Level
  [[nodiscard]] bool IncHonorExp(int32_t delta);
  // A mob kill's Honor EXP for its last hitter
  void GainMobHonorExp(int32_t mob_level, bool boss);
  // Each trait stops at 0 and at the level table's end. One LP 44, then LP 58
  [[nodiscard]] bool IncNonCombatStatExp(
      const game::character::NonCombatStatExp& delta, bool show_message);
  [[nodiscard]] bool IncPop(int32_t delta, bool show_message);
  void IncHp(int32_t delta, HpRecoveryKind kind = HpRecoveryKind::kRecovery);
  void IncMp(int32_t delta);
  [[nodiscard]] bool IncMaxHp(int32_t delta);
  [[nodiscard]] bool IncMaxMp(int32_t delta);
  // The base nMMP of a job whose MP is a server resource, one LP 44
  void SetBaseMaxMp(int32_t max_mp);
  // HP and MP the client already applied itself, clamped, with no LP 44
  void ApplyClientHpMp(int32_t hp, int32_t mp);
  // Replaces ZeroInfo. Nonzero fields send LP 192 with those zero_info flags
  void SetZeroInfo(const game::character::ZeroInfo& zero_info,
                   uint16_t send_fields);
  // False when WP would leave [0, int32 max]. LP 193 on a change
  [[nodiscard]] bool IncWp(int32_t delta);
  [[nodiscard]] bool IncAp(int32_t delta);
  // SP of the current job level (ExtendSP book) or the single SP
  [[nodiscard]] bool IncSp(int32_t delta, bool show_message);
  // flag is one of cs::kStr, kDex, kInt and kLuk
  [[nodiscard]] bool IncBasicStat(uint64_t flag, int32_t delta);
  // Moves the other basic stats above 4 into flag. False when none moves
  [[nodiscard]] bool ResetAp(uint64_t flag);
  [[nodiscard]] bool SetJob(int16_t job);
  [[nodiscard]] bool SetSkin(uint8_t skin);
  [[nodiscard]] bool SetFace(int32_t face);
  [[nodiscard]] bool SetHair(int32_t hair);
  // One level gained: AP, SP, max HP and MP from GetLevelUpGain
  [[nodiscard]] uint64_t OnLevelUp();
  // CUIStat::Draw covers a low level beginner's AP, so the server spends it
  [[nodiscard]] uint64_t AutoAssignBeginnerAp() const;
  // Lowers HP and MP to the computed max and returns the flags it changed
  [[nodiscard]] uint64_t ClampHpMpToMax();
  // Rebuilds from the passive layer when the link level up tier changed
  void RecalcStatsForLevelChange(uint8_t old_level);
  // PlanCoreAuraRefresh, LP 351 when send and something changed
  void RefreshCoreAura(bool send);

  // CP 222 / 223 / 225. The first two always answer to unlock the client
  void OnAbilityUpRequest(uint64_t flag);
  void OnAbilityMassUpRequest(
      std::span<const std::pair<uint64_t, int32_t>> ups);
  void OnStatChangeRequest(int32_t hp, int32_t mp, uint8_t option,
                           std::chrono::steady_clock::time_point now);
  // CP 224 from CWvsContext::CheckDotHeal 0x16D9BC0, no answer of its own
  void OnDotHealRequest(uint64_t flag, uint32_t units,
                        std::chrono::steady_clock::time_point now);
  // CP 711. Every path answers LP 636, nullopt for a malformed packet
  void OnRuneStoneUseRequest(
      std::optional<game::rune_stone::RuneStoneUseRequest> request,
      std::chrono::steady_clock::time_point now);
  // CP 712, no answer of its own. Only the prompt holder is heard
  void OnRuneStoneSkillRequest(bool success,
                               std::chrono::steady_clock::time_point now);
  // The field freed the prompt at its deadline: LP 703 and the retry lock
  void OnRuneStonePromptExpired(std::chrono::steady_clock::time_point now);
  // The one rune attack LP 702 opened. False when none is open
  [[nodiscard]] bool TakeRuneStoneAttack(
      int32_t skill_id, std::chrono::steady_clock::time_point now);
  [[nodiscard]] const game::rune_stone::RuneStoneUse& rune_stone_use() const {
    return rune_stone_use_;
  }
  // The later of the saved cooldown and the retry lock, zero for none
  [[nodiscard]] std::chrono::milliseconds GetRuneStoneWait(
      std::chrono::steady_clock::time_point now) const;
  // !rune reset: clears the saved cooldown and the retry lock
  void ResetRuneStoneWait();
  // CP 385 from CStage::OnSetField 0xCF7E87, which expects no answer itself
  void OnRequestSetHpBaseDamage();
  // CP 103. The client sits first, so a refusal stands it up with LP 481
  void OnPortableChairSitRequest(const PortableChairSitRequest& request,
                                 std::chrono::steady_clock::time_point now);
  // CP 162, an empty notice with no answer. Validated and logged only
  void OnStatChangeByPortableChairRequest(
      std::chrono::steady_clock::time_point now);
  // CP 102. kNoFieldSeat leaves a chair or seat, else sits on a Map.wz seat
  void OnSitRequest(int16_t field_seat_id);
  // CP 228. Always answers LP 49 so the client unlocks
  void OnSkillUpRequest(int32_t skill_id, int32_t count);
  // CP 413. Always answers LP 49 so the client unlocks
  void OnHyperSkillUpRequest(int32_t skill_id);
  // CP 179. Always answers LP 72 so the client unlocks
  void OnSkillLearnItemUseRequest(int16_t position, int32_t item_id);
  // CP 180 or CP 172 type 78. Always answers LP 73 so the client unlocks
  void OnSkillResetItemUseRequest(int16_t position, int32_t item_id);
  // CP 181 or CP 172 type 110. Always answers LP 74 so the client unlocks
  void OnAbilityResetItemUseRequest(int16_t position, int32_t item_id);
  // CP 182 or CP 172 type 23. Always answers LP 44 so the client unlocks
  void OnAbilityChangeItemUseRequest(int16_t position, int32_t item_id,
                                     uint64_t to, uint64_t from);
  // CP 172 type 24. Always answers LP 49 so the client unlocks
  void OnSkillChangeItemUseRequest(int16_t position, int32_t item_id,
                                   int32_t to_skill, int32_t from_skill);
  // Sets a skill's level, and its master level when given, then LP 49
  [[nodiscard]] bool TeachSkill(int32_t skill_id, int32_t level,
                                std::optional<int32_t> master_level);
  // Deletes the record, so the skill window no longer lists it. False if none
  [[nodiscard]] bool RemoveSkill(int32_t skill_id);
  // Every owned or job book skill, hyper included, to its max. One LP 49
  size_t MaxSkills();
  // CharacterData::SetStealMemory 0x16DD770: the row and a permanent record
  void SetStealMemory(uint8_t job_level, uint8_t slot, int32_t skill_id,
                      int32_t level, int32_t master_level);
  // CharacterData::RemoveStealMemory 0x16D9C90: the row, record and pairs
  bool RemoveStealMemory(uint8_t job_level, uint8_t slot);
  // Every row, record and pair, how many rows went
  size_t ClearStealMemories();
  // mStealSkillInfo of the memory skill, 0 erases the pair
  void SetStealSkill(int32_t memory_skill_id, int32_t stolen_skill_id);

  [[nodiscard]] int32_t CoreCount(int32_t id) const;
  [[nodiscard]] bool HasCircuitCore(int32_t id) const;
  [[nodiscard]] bool CanGainCore(int32_t id, int32_t count) const;
  [[nodiscard]] bool GainCore(int32_t id, int32_t count);
  [[nodiscard]] bool RemoveCore(int32_t id, int32_t count);
  [[nodiscard]] bool ConsumeCircuitCores(
      const game::evolving::Circuit& circuit);
  void MoveCore(game::evolving::CoreSlot src, game::evolving::CoreSlot dst);
  void SortCores();
  void ThrowCore(game::evolving::CoreSlot src, uint32_t count);

  // CP 253 and the quest bindings. Each answers the client itself
  [[nodiscard]] QuestActOutcome StartQuest(const wz::QuestTemplate& quest,
                                           const QuestRequest& request,
                                           int64_t now);
  [[nodiscard]] QuestActOutcome CompleteQuest(const wz::QuestTemplate& quest,
                                              const QuestRequest& request,
                                              int64_t now);
  [[nodiscard]] bool ResignQuest(const wz::QuestTemplate& quest);
  // QuestEx key=value, sent to the client as LP 58 type 12
  void SetQuestEx(uint16_t quest_id, std::string_view key,
                  std::string_view value);
  // A quest's perform record value, sent as LP 58 type 1 state 1
  void SetQuestRecord(uint16_t quest_id, std::string_view value);
  bool SetTimedRecord(std::string_view key,
                      game::character::TimedRecordPeriod kind, int64_t value,
                      std::chrono::system_clock::time_point now);
  std::optional<int64_t> AddTimedRecord(
      std::string_view key, game::character::TimedRecordPeriod kind,
      int64_t delta, std::chrono::system_clock::time_point now);
  void ClearTimedRecords(std::string_view prefix);
  // Completes the quest with no act, sent as LP 58
  void CompleteQuestWithoutAct(uint16_t quest_id);
  void ResetQuestWithoutAct(uint16_t quest_id);
  // Advances the kill count of every started quest that counts the mob
  void OnMobKilled(int32_t mob_id, int32_t count);
  // CP 449 after its checks: records the entry, then LP 273
  void CompleteNpcSpeech(const wz::QuestTemplate& quest,
                         const wz::QuestNpcSpeech& entry);
  // AddQuestTimer 0x16DF940 appends a window per call, so once per login
  void SendQuestTimers(int64_t now);
  // Resets each timeLimit quest whose deadline passed (LP 587 type 19)
  void UpdateQuestTimers(int64_t now);
  // A riding field's vehicle skill as CTS RideVehicle, unless already riding
  void ApplyRidingField(int32_t skill_id);
  void ClearRidingField();
  [[nodiscard]] int32_t riding_field_skill() const {
    return riding_field_skill_;
  }

  // CP 105 / 106 / 107 once drawn: skill, count, MP, keydown checks, field
  void OnAttack(const game::combat::AttackRequest& request,
                const game::combat::AttackDraws& draws,
                std::chrono::steady_clock::time_point now);
  // CP 111 after Field::OnUserHitByMob bounded it: HP, 0 is death
  void OnHit(int32_t damage, int32_t power_transfer = 0,
             bool viper_revenge = false, int32_t damage_before_guard = 0,
             uint32_t mob_id = 0);
  // A mob's CP 111 hit after its guards: the MP, the Meso Guard mesos, the HP
  void OnMobHit(const game::combat::MobHitLoss& loss, uint32_t mob_id);
  // A mob counter's HP after BlessOfDarkness (0 for an admin). What it took
  int32_t OnCounterHit(int32_t counter);
  [[nodiscard]] bool dead() const;
  void OnDied();
  void ReturnIfRevivedWithoutLives();
  [[nodiscard]] const DeathCountUi& death_count_ui() const {
    return death_count_ui_;
  }
  void set_death_count_ui(const DeathCountUi& ui) { death_count_ui_ = ui; }
  // The death return (CP 85 target 0): HP back, the client's buff clear
  void Revive();
  // CP 85 type 1 under the Respawn Token offer: spends one, the Pass none
  [[nodiscard]] bool UseUpgradeTomb();
  // CP 300 from CWvsContext::UI_CloseBuffProtector 0x16A2A30
  void OnProtectBuffOnDieItemRequest();
  // CP 124 from CUserLocal::RequestUpgradeTombEffect 0x1499430
  void OnUpgradeTombEffectRequest(int32_t item_id, int32_t x, int32_t y);
  // A revive skill: hp_percent of max HP where the user lies, at least 1
  void ReviveInPlace(int32_t skill_id, int32_t level, int32_t hp_percent);
  // One LP 529-575 relay of this user, scaled down past the crowd pivot. An
  // essential one is never refused
  [[nodiscard]] bool TakeRemoteRelay(std::chrono::steady_clock::time_point now,
                                     bool essential);
  [[nodiscard]] bool TakeRemoteRelay(std::chrono::steady_clock::time_point now,
                                     bool essential, size_t field_users);
  // CP 231 / 230 / 927: the keydown hold the attack packets are checked by
  void OnSkillPrepareRequest(const game::combat::SkillPrepareRequest& request,
                             std::chrono::steady_clock::time_point now);
  void OnSkillCancelRequest(int32_t skill_id);
  void OnSkillPrepareEnd();
  [[nodiscard]] bool TakeKeydownSteering(
      std::chrono::steady_clock::time_point now, uint8_t records);
  // CP 382 / 383 and a CP 230's kClear, run as kComboRequest
  void OnComboRequest(game::skill::ComboRequestKind kind, int32_t skill_id);
  [[nodiscard]] const std::optional<game::combat::KeydownHold>& keydown_hold()
      const {
    return keydown_hold_;
  }
  [[nodiscard]] const std::optional<PendingOnekill>& pending_onekill() const {
    return pending_onekill_;
  }
  void ArmOnekill(const PendingOnekill& pending) { pending_onekill_ = pending; }
  void ClearOnekill() { pending_onekill_.reset(); }
  [[nodiscard]] const std::optional<LapidificationState>& lapidification()
      const {
    return lapidification_;
  }
  void set_lapidification(const std::optional<LapidificationState>& state) {
    lapidification_ = state;
  }
  [[nodiscard]] const std::optional<VenomSnakeState>& venom_snake() const {
    return venom_snake_;
  }
  void set_venom_snake(const std::optional<VenomSnakeState>& state) {
    venom_snake_ = state;
  }
  [[nodiscard]] const std::optional<UserBombState>& user_bomb() const {
    return user_bomb_;
  }
  void set_user_bomb(const std::optional<UserBombState>& state) {
    user_bomb_ = state;
  }
  // CP 110: LP 536 to the field for a rider shot on the Wild Hunter jaguar
  void OnMovingShootAttackPrepare(
      const game::combat::MovingShootAttackPrepareRequest& request,
      std::chrono::steady_clock::time_point now);
  // LP 723, and the ticket its one CP 105 / 107 needs. False when refused
  bool RequestBonusAttack(int32_t skill_id, std::span<const uint32_t> mob_ids,
                          int32_t attack_count,
                          std::chrono::steady_clock::time_point now,
                          std::chrono::milliseconds mob_delay =
                              game::constants::kBonusAttackMobDelay);
  void ClearBonusAttack() { bonus_attack_count_ = 0; }
  // An open LP 723 of the skill names the mob, its CP 105 / 107 yet to come
  [[nodiscard]] bool HasBonusAttackOn(
      int32_t skill_id, uint32_t mob_id,
      std::chrono::steady_clock::time_point now) const;
  // CP 145 after an accepted skill attack: LP 672 when the final attack procs
  void OnFinalAttackRequest(const game::skill::FinalAttackRequest& request,
                            std::chrono::steady_clock::time_point now);
  // LP 411 to the field with a new key, and the permit its attack needs
  void IssueForceAtom(int32_t skill_id, game::combat::ForceAtomType type,
                      uint32_t target_mob_id, game::combat::ForceAtomInfo atom,
                      std::chrono::steady_clock::time_point now);
  // LP 411 from a mob's rect, atom i at target i % count, one permit each
  void IssueMobForceAtoms(int32_t skill_id, uint32_t mob_id,
                          std::span<const uint32_t> targets,
                          std::span<game::combat::ForceAtomInfo> atoms,
                          const game::combat::ForceAtomRect& rect,
                          int32_t item_id,
                          std::chrono::steady_clock::time_point now);
  // LP 411 of a mob-start-local type to this user only, each atom rewarded
  void IssueOwnerForceAtoms(int32_t skill_id, game::combat::ForceAtomType type,
                            uint32_t mob_id,
                            std::span<game::combat::ForceAtomInfo> atoms,
                            int32_t value,
                            std::chrono::steady_clock::time_point now);
  // Who a field-wide rewarded atom's CP 293 arrival goes to, and its value
  struct ForceAtomReward {
    int32_t skill_id = 0;
    int32_t value = 0;
  };
  // LP 411 from this user at a list of mobs to the field, each atom rewarded
  void IssueUserForceAtoms(int32_t skill_id, game::combat::ForceAtomType type,
                           std::span<const uint32_t> targets,
                           std::span<game::combat::ForceAtomInfo> atoms,
                           const ForceAtomReward& reward,
                           std::chrono::steady_clock::time_point now);
  // LP 411 of a list type to the field, one attack permit per atom
  void IssueForceAtomAttacks(int32_t skill_id, game::combat::ForceAtomType type,
                             std::span<const uint32_t> targets,
                             std::span<game::combat::ForceAtomInfo> atoms,
                             std::chrono::steady_clock::time_point now);
  // LP 411 from a mob at one mob to the field, the atom rewarded
  void IssueMobForceAtomToMob(int32_t skill_id,
                              game::combat::ForceAtomType type, uint32_t mob_id,
                              uint32_t target_mob_id,
                              game::combat::ForceAtomInfo atom,
                              const ForceAtomReward& reward,
                              std::chrono::steady_clock::time_point now);
  // LP 411 from this user's rect at one mob to the field, the atom rewarded
  void IssueRectForceAtom(int32_t skill_id, game::combat::ForceAtomType type,
                          uint32_t target_mob_id,
                          game::combat::ForceAtomInfo atom,
                          const game::combat::ForceAtomRect& rect,
                          const ForceAtomReward& reward,
                          std::chrono::steady_clock::time_point now);
  // LP 411 from a mob, or the point once it is gone, at one mob, rewarded
  void IssueMobPointForceAtom(int32_t skill_id,
                              game::combat::ForceAtomType type, uint32_t mob_id,
                              uint32_t target_mob_id,
                              game::combat::ForceAtomInfo atom, int32_t x,
                              int32_t y, const ForceAtomReward& reward,
                              std::chrono::steady_clock::time_point now);
  // One CP 105 of the atom skill at the target, for an arrival CP 293 named
  void IssueForceAtomPermit(int32_t skill_id, uint32_t target_mob_id,
                            std::chrono::steady_clock::time_point now);
  // Spends one live permit of the skill, a listed target's first
  [[nodiscard]] bool TakeForceAtomPermit(
      int32_t skill_id, std::span<const game::combat::AttackTarget> targets,
      std::chrono::steady_clock::time_point now);
  // CP 293: the caught rewards, one kForceAtomArrived per skill
  void OnForceAtomCollision(
      std::span<const game::combat::ForceAtomCollision> collisions,
      std::chrono::steady_clock::time_point now);
  // CP 617: the cast's kFlameOrbRequest plans the atom, then the cast pays
  void OnFlameOrbRequest(const game::combat::FlameOrbRequest& request,
                         std::chrono::steady_clock::time_point now);
  // The skill's non-target atoms still in flight
  [[nodiscard]] size_t CountNonTargetForceAtoms(
      int32_t skill_id, std::chrono::steady_clock::time_point now);
  // The skill's LP 619 at the mob may follow a CP 655 inside the window
  void ArmExplosion(int32_t skill_id, uint32_t mob_id,
                    std::chrono::steady_clock::time_point not_before,
                    std::chrono::steady_clock::time_point expire,
                    std::chrono::steady_clock::time_point now);
  // LP 619 at an armed mob with a fresh key. False when none is armed
  bool IssueExplosionAttack(int32_t skill_id, uint32_t mob_id,
                            std::chrono::steady_clock::time_point now);
  // The LP 619 point of the attack's key, its ticket spent
  [[nodiscard]] std::optional<game::combat::AttackPoint> TakeExplosionAttack(
      int32_t skill_id, std::optional<uint32_t> key,
      std::chrono::steady_clock::time_point now);
  // A keyless LP 619 attack: the oldest issued ticket, a target's mob first
  [[nodiscard]] std::optional<game::combat::AttackPoint>
  TakeExplosionAttackKeyless(
      int32_t skill_id, std::span<const game::combat::AttackTarget> targets,
      std::chrono::steady_clock::time_point now);
  // A gate's attack hits around the point, its x reach widened by extra
  void SetAttackOrigin(int32_t skill_id, game::combat::AttackPoint point,
                       int32_t extra_reach_x);
  [[nodiscard]] const std::optional<AttackOrigin>& attack_origin() const {
    return attack_origin_;
  }
  // The live source grenade of a chain attack whose chain is due, kept
  [[nodiscard]] std::optional<game::combat::Grenade> TakeGrenadeChain(
      int32_t chain_skill_id, std::optional<int32_t> near_x,
      std::chrono::steady_clock::time_point now);
  // LP 330 set to the others: the trail the remote view and field 68 draw
  void SetFlashfireTrail(int32_t level, int16_t x, int16_t y);
  // LP 330 teleport or clear to the others, and the remote view ends
  void ClearFlashfireTrail(bool teleported);
  // LP 622: the next shot CheckApplyExJablin passes carries jablin
  void GrantExJablin();
  [[nodiscard]] bool ex_jablin_granted() const { return ex_jablin_granted_; }
  // LP 642 for a hit the dodge skill evaded, at most once per its time
  void SendDodgeSkillReady(int32_t skill_id, uint32_t update_time,
                           std::chrono::steady_clock::time_point now);
  // CP 392: the end time the client stored for the last LP 642
  void OnMicroBuffEndTime(int32_t skill_id, uint32_t end_time,
                          std::chrono::steady_clock::time_point now);

  // CP 229, always answered. A field transfer returns where the caller sends it
  [[nodiscard]] std::optional<game::field::TransferTarget> OnSkillUseRequest(
      const game::skill::SkillUseRequest& request,
      std::chrono::steady_clock::time_point now);
  // CP 257: LP 575 to the others for a learned grenade skill's throw
  void OnThrowGrenade(const game::combat::ThrowGrenadeRequest& request,
                      std::chrono::steady_clock::time_point now);
  // CP 256 of a shot body: no cast packet paid it, so the body pays the skill
  void OnShotBodyRequest(const game::field::B2BodyRequest& request,
                         std::chrono::steady_clock::time_point now);
  // CP 258: LP 563 to the others
  void OnDestroyGrenade(const game::combat::DestroyGrenadeRequest& request);
  // Ends grenades (LP 563) and the door data past their time
  void UpdateSkillObjects(std::chrono::steady_clock::time_point now);
  // Heals the user and each valid member of the bits by percent of max HP
  void ApplyPartyHeal(const wz::SkillEntry& skill, int32_t level,
                      uint8_t affected_member_bits, int32_t percent);
  // Revives each valid dead member of the bits where it lies
  void ReviveParty(const wz::SkillEntry& skill, int32_t level,
                   uint8_t affected_member_bits) const;
  // The members of the bits in this field and the skill's range
  size_t FindAffectedMembers(
      const wz::SkillLevelData& data, uint8_t affected_member_bits, bool dead,
      std::span<User*, world::party::kMaxPartyMembers> out) const;
  // Replaces the user's door with one at point in this field, to town
  void OpenTownPortal(int32_t skill_id, int32_t town_id,
                      game::field::FieldPoint point,
                      std::chrono::steady_clock::duration life);
  // The door leaves its field and the door data is cleared
  void CloseTownPortal(game::field::TownPortalRemoveType remove);
  [[nodiscard]] const std::optional<game::field::TownPortalRecord>&
  town_portal() const {
    return town_portal_;
  }
  // The door data the party or LP 107 carries, none without a door
  [[nodiscard]] world::party::TownPortal TownPortalData() const;
  // CP 343 against the owner's door record. Where it sends the user
  [[nodiscard]] std::optional<game::field::TransferTarget>
  OnEnterTownPortalRequest(
      uint32_t owner_id, game::field::TownPortalEnterMode mode,
      const std::optional<game::field::TownPortalRecord>& owner_portal);
  // CP 344 at a gate of this field, LP 44 always. Accepted moves the user
  void OnEnterOpenGateRequest(uint32_t owner_id, game::field::FieldPoint gate,
                              game::field::OpenGateSlot from);
  // CP 143: shows a learned skill's effect to the field as LP 550. A super
  // nova's opens the repeat when no CP 229 did, once per repeat. No reply
  void OnSkillEffectRequest(const game::combat::SkillEffectRequest& request,
                            std::chrono::steady_clock::time_point now);
  // CP 474 on the open repeat: kRepeatSkillState, then LP 574 when accepted
  void OnRepeatSkillStateRequest(
      const game::combat::RepeatSkillStateRequest& request,
      std::chrono::steady_clock::time_point now);
  // False while the skill cools down, else starts its cooltime with LP 745
  [[nodiscard]] bool TakeSkillCooltime(
      const wz::SkillEntry& skill, int32_t level,
      std::chrono::steady_clock::time_point now);
  // Starts or replaces a cooltime with LP 745. 0 seconds ends it
  void SetSkillCooltime(int32_t skill_id, int32_t seconds,
                        std::chrono::steady_clock::time_point now);
  // Ends every running cooltime but except's with LP 745, returns how many
  void CutSkillCooltime(int32_t skill_id, std::chrono::milliseconds cut,
                        std::chrono::steady_clock::time_point now);
  size_t ResetSkillCooltimes(std::chrono::steady_clock::time_point now,
                             int32_t except);
  // Cuts every running cooltime but the excluded ones, one LP 745 each
  size_t ReduceSkillCooltimes(std::chrono::milliseconds cut,
                              std::span<const int32_t> excluded,
                              std::chrono::steady_clock::time_point now);
  [[nodiscard]] bool IsSkillCoolingDown(
      int32_t skill_id, std::chrono::steady_clock::time_point now) const;
  [[nodiscard]] std::chrono::steady_clock::duration SkillCooltimeLeft(
      int32_t skill_id, std::chrono::steady_clock::time_point now) const;
  // CSkillInfo::GetSkillLevel 0xCDA730 on this character, level 0 if unlearned
  [[nodiscard]] game::stat::LearnedSkill GetLearnedSkill(
      int32_t skill_id) const;
  [[nodiscard]] const game::stat::TemporaryStats& temporary_stats() const {
    return temporary_stats_;
  }
  // A migration carries them: SetField never clears the client's buffs
  [[nodiscard]] game::stat::TemporaryStats TakeTemporaryStats() {
    return std::exchange(temporary_stats_, {});
  }
  void set_temporary_stats(game::stat::TemporaryStats temporary_stats) {
    temporary_stats_ = std::move(temporary_stats);
  }
  // A migration carries the values a class registered for it
  [[nodiscard]] game::skill::SkillValues TakeMigratedSkillValues() const {
    return game::skill::CopyMigratedSkillValues(skill_values_);
  }
  // Before the first field entry, from the migration ticket
  void RestoreSkillValues(const game::skill::SkillValues& values);
  // LP 45 to the user, LP 551 to the field for the stats others see
  void SetTemporaryStat(std::span<const game::stat::TemporaryStatEntry> stats);
  // LP 45 alone, for a change of a remote stat the field's view lacks
  void SetTemporaryStatLocal(
      std::span<const game::stat::TemporaryStatEntry> stats);
  // A change the client already made to its own stats: no LP 45 at all
  void MirrorTemporaryStat(
      std::span<const game::stat::TemporaryStatEntry> stats);
  // Ends every stat the skill set: LP 46, and LP 552 to the field
  void ResetTemporaryStat(int32_t reason);
  // Ends every entry of one stat, whatever its reason: LP 46 and LP 552
  void ResetTemporaryStatByStat(game::stat::CharacterTemporaryStat stat);
  // Mob skill 127 ends each skill entry not marked notRemoved. Reasons counted
  size_t ResetPlayerSkillTemporaryStats();
  // The last CP 111 -4 poison tick, which the client sends every 1000 ms
  [[nodiscard]] std::chrono::steady_clock::time_point last_poison_tick() const {
    return last_poison_tick_;
  }
  void set_last_poison_tick(const std::chrono::steady_clock::time_point at) {
    last_poison_tick_ = at;
  }
  [[nodiscard]] std::chrono::steady_clock::time_point last_dark_tornado_tick()
      const {
    return last_dark_tornado_tick_;
  }
  void set_last_dark_tornado_tick(
      const std::chrono::steady_clock::time_point at) {
    last_dark_tornado_tick_ = at;
  }
  // A timed CP 160 item: one entry per stat with reason -item_id, one LP 45
  void ApplyItemBuff(const game::item::ItemBuffEffect& effect, int32_t item_id,
                     std::chrono::steady_clock::time_point now);
  // CP 161: ends the item's buff, which the client asks for with no reply
  void CancelItemBuff(int32_t item_id);
  // Dice (155) with its 22 values, which ride in the same LP 45
  void SetDice(const game::stat::TemporaryStatEntry& entry,
               const game::stat::DiceInfo& info);
  // StopForceAtomInfo (254) with its blade state, in the same LP 45 / 551
  void SetStopForceAtom(const game::stat::TemporaryStatEntry& entry,
                        const game::stat::StopForceAtom& atom);
  // LP 649: the Larkness gauges and stacks, which the next LP 45 resends
  void SetLarknessState(const game::stat::LarknessState& state);
  // CP 421's answer: sets or resets MobZoneState when the set changed
  void SetMobZoneState(uint32_t mob_id, bool in);
  // Field tick: heals Regen, then ends the stats whose time ran out
  void UpdateTemporaryStats(std::chrono::steady_clock::time_point now);
  // CP 243 kUserTemporaryStatUpdateRequest
  void CheckTemporaryStatDuration();

  // The summon of a CP 229 skill at its requested spot, replacing the user's
  // summons of that skill. nullptr when there is no field or room. The
  // pointer lives until the next change to the field's summons
  const game::summoned::Summoned* CreateSummoned(
      const wz::SkillEntry& skill, int32_t level,
      const game::skill::SkillUseRequest& request);
  const game::summoned::Summoned* CreateSummoned(
      const wz::SkillEntry& skill, int32_t level,
      const game::skill::SkillUseRequest& request,
      game::summoned::SummonedType type);
  // LP 748 for each of the user's summons of the skill, then a
  // kSummonedRemoved event for each. False when there was none
  bool RemoveSummoned(int32_t skill_id,
                      game::summoned::SummonedLeaveType leave);
  void RemoveAllSummoned(game::summoned::SummonedLeaveType leave);
  [[nodiscard]] const game::summoned::Summoned* FindSummoned(
      int32_t skill_id) const;
  // What newcomers see. The owner's client switches its own summon
  bool SetSummonedType(int32_t skill_id, game::summoned::SummonedType type);
  // One summon's type and target after an LP 756 stuck it to a mob
  bool StickSummoned(game::field::ObjectId summoned_id,
                     game::summoned::SummonedType type, uint32_t mob_id);
  // The summons a class's LONEMS_SUMMONED_CAST picks, else CreateSummoned
  void CreateCastSummoned(const wz::SkillEntry& skill, int32_t level,
                          const game::skill::SkillUseRequest& request);
  // A summon of the skill at a spot, keeping the user's others of it
  const game::summoned::Summoned* AddSummoned(
      const wz::SkillEntry& skill, int32_t level,
      const game::summoned::SummonedPosition& position);
  const game::summoned::Summoned* AddSummoned(
      const wz::SkillEntry& skill, int32_t level,
      const game::summoned::SummonedPosition& position,
      game::summoned::SummonedType type,
      const std::optional<game::summoned::SummonedBounds>& bounds =
          std::nullopt);
  // Removes one summon the user owns, with its kSummonedRemoved hooks
  bool RemoveSummonedById(game::field::ObjectId summoned_id,
                          game::summoned::SummonedLeaveType leave);
  // Runs the summon skill's kSummonedRemoved hooks for a summon that left
  void OnSummonedRemoved(const game::summoned::Summoned& summoned,
                         game::summoned::SummonedLeaveType leave);
  // CP 504 on an HP decoy: kSummonedHit hooks, then LP 748 at 0 HP
  void OnSummonedDecoyHit(const game::field::SummonedDecoyHit& hit);
  // CP 509: the summon skill's kSummonedAssistAttackDone hooks
  void OnSummonedAssistAttackDone(const game::summoned::Summoned& summoned);
  // The summons Field::RemoveUser took out and Field::AddUser puts back
  [[nodiscard]] std::vector<game::summoned::Summoned>& carried_summoned() {
    return carried_summoned_;
  }
  // Drops the carried summons for a migration, which takes none along
  void DropCarriedSummoned(game::summoned::SummonedLeaveType leave);

  // The per-job object others see next to the user (CUser+0x8DAC dragon)
  [[nodiscard]] const std::optional<game::companion::Companion>& companion()
      const {
    return companion_;
  }
  // At the user, standing with the user's facing. Its class places it
  void PlaceCompanion(int32_t npc_template_id);
  void MoveCompanion(int16_t x, int16_t y, uint16_t foothold,
                     uint8_t move_action);
  // Whether the companion or the skill pet stands for this NPC
  [[nodiscard]] bool HasCompanionNpc(int32_t npc_template_id) const;
  // CP 513 accepted: the vehicle newcomers see and LP 559 to the others
  void OnDragonGlide(game::constants::DragonGlideMode mode, int32_t vehicle_id);
  // Its class takes the object away, the FoxMan when its stat ended
  void RemoveCompanion();
  // CP 521: the kFoxManActionSet hooks, then LP 509. nullopt: malformed
  void OnFoxManActionSetUseRequest(
      const std::optional<game::skill::SkillEventData::FoxManActionSet>&
          request);

  // The CSkillPet ZMap OnSkillPetPacket 0x1418790 reads, one per user
  [[nodiscard]] const std::optional<game::skill_pet::SkillPet>& skill_pet()
      const {
    return skill_pet_;
  }
  // At the user, standing with the user's facing. Its class places it
  void PlaceSkillPet(uint32_t key, int32_t template_id,
                     game::skill_pet::SkillPetState state,
                     int32_t npc_template_id);
  // False without a skill pet or when it already has the state
  [[nodiscard]] bool SetSkillPetState(game::skill_pet::SkillPetState state);
  void MoveSkillPet(int16_t x, int16_t y, int16_t foothold,
                    uint8_t move_action);
  // False within kSkillPetActionInterval of the last relayed CP 496
  [[nodiscard]] bool TakeSkillPetAction(
      std::chrono::steady_clock::time_point now);

  // CUser+0x8DB4: the android the client draws, which only LP 502 creates
  [[nodiscard]] const std::optional<game::android::Android>& android() const {
    return android_;
  }
  // Field::AddUser before SetField. Rolls a look for an android without one
  void PlaceAndroid();
  // Field::AddUser after the views: LP 502 to all, at login a hello too
  void OnAndroidEnteredField(bool session_start);
  // The shown android's LP 502 for a viewer
  [[nodiscard]] std::optional<net::OutPacket> AndroidEnterFieldPacket() const;
  // CP 516 accepted
  void MoveAndroid(int16_t x, int16_t y, uint16_t foothold,
                   uint8_t move_action);
  // CWvsContext::SendAndroidEmotionChange 0x16DAD00 (CP 116)
  void OnAndroidEmotion(int32_t emotion,
                        std::chrono::steady_clock::time_point now);
  // CAndroid::DoActionSet 0x4D4E20 (CP 517), the alert on a hit
  void OnAndroidActionSet(uint8_t action, uint8_t random,
                          std::chrono::steady_clock::time_point now);
  // LP 504 to every viewer, the owner too
  void PlayAndroidAction(game::constants::AndroidActionSet action);
  // CAndroid::OnOpenShop 0x4CDAC0 (CP 448)
  void OnSelectAndroid(
      uint32_t owner_id, uint32_t template_id,
      const std::shared_ptr<const game::shop::ShopInfo>& shops);
  // CP 172 type 90 after its LP 240, so each ends in LP 42 byte 0
  void OnAndroidRename(int16_t position, int32_t item_id, int64_t serial,
                       std::string_view name);
  // CWvsContext::SendConsumeHairItemUseRequest 0x1692D40 (CP 292), exclusive
  void OnConsumeHairItemUse(int16_t position, int32_t item_id, bool dress_up,
                            bool android, bool zero_beta);
  // BeautyAlbum_SendRefreshRequest 0xE06310 (CP 636), the window's album
  void OnBeautyAlbumRefreshRequest();
  // BeautyAlbum_SendChangeRequest 0xE081D0 (CP 636), wears a saved look
  void OnBeautyAlbumChangeRequest(int32_t slot, bool normal_look);
  // BeautyAlbum_SendSaveRequest 0xE08600 (CP 636), keeps the worn look
  void OnBeautyAlbumSaveRequest(int32_t slot, int32_t kind, bool normal_look);
  // BeautyAlbum_SendDeleteRequest 0xE07D00 (CP 636), answered by a Save
  void OnBeautyAlbumDeleteRequest(int32_t slot);
  // CP 172 from BeautyAlbum_UseSlotCoupon, exclusive until ExtendResponse
  void OnBeautyAlbumSlotCouponUse(int16_t position, int32_t item_id);
  // CP 466 / 467 / 468 with the u32 slot, every path answered with LP 351
  void OnJettCoreRequest(game::character::JettCoreRequest kind, uint32_t slot);
  // Stores the aura and rebuilds the stats, LP 351 when send
  void SetCoreAura(const game::character::CoreAura& aura, bool send);
  // A skin index or a face or hair id on the shown android, LP 505 to all
  [[nodiscard]] bool SetAndroidLook(int32_t id);

  // Client CUser +0xBB30, the one summoned familiar
  [[nodiscard]] const std::optional<game::familiar::Familiar>&
  summoned_familiar() const {
    return familiar_;
  }
  [[nodiscard]] game::familiar::Familiar* mutable_summoned_familiar() {
    return familiar_ ? &*familiar_ : nullptr;
  }
  [[nodiscard]] const game::character::FamiliarRecord* FindFamiliarRecord(
      uint32_t familiar_id) const;
  // The summoned familiar when a CP 525 / 526 from it may attack, else null
  [[nodiscard]] game::familiar::Familiar* FindActiveFamiliar(
      uint8_t slot, uint32_t familiar_id, uint8_t field_key);
  // CP 239, always answered by LP 42. CP 240 and CP 527 refuse with no reply
  void OnFamiliarRegisterRequest(int16_t position, int32_t item_id,
                                 std::chrono::steady_clock::time_point now);
  void OnFamiliarSummonRequest(
      const game::familiar::FamiliarSummonRequest& request,
      std::chrono::steady_clock::time_point now);
  // CP 247. LP 61 with the list on a change
  void OnMapTransferRequest(bool add, uint8_t client_type, int32_t field_id,
                            std::chrono::steady_clock::time_point now);
  // CP 172 type 34. The item stays, it lasts its period
  void OnADBoardItemUse(int16_t position, int32_t item_id,
                        std::string_view message,
                        std::chrono::steady_clock::time_point now);
  // CP 172 type 16. Refusals leave the item, the exclusive lock is answered
  void OnWeatherItemUse(int16_t position, int32_t item_id,
                        std::string_view message,
                        std::chrono::steady_clock::time_point now);
  // CP 114, sent by CUserLocal::HandleLButtonClk 0x1509826 on the board
  void OnADBoardClose();
  // CUserLocal::Init 0x152E232 redraws CWvsContext's board on a channel change
  [[nodiscard]] std::string TakeADBoard() {
    return std::exchange(remote_state_.ad_board, {});
  }
  void RestoreADBoard(std::string message) {
    remote_state_.ad_board = std::move(message);
  }
  // CP 172. The field to warp to, or nullopt after the LP 61 refusal
  [[nodiscard]] std::optional<int32_t> OnHyperTeleportRockUse(
      int16_t position, std::optional<int32_t> target_field, bool by_name,
      std::chrono::steady_clock::time_point now);
  // CP 241. LP 631 and LP 517, or LP 632
  void OnFamiliarRenameRequest(uint32_t familiar_id, std::string_view name,
                               std::chrono::steady_clock::time_point now);
  void OnFamiliarSkillRequest(
      const game::familiar::FamiliarSkillRequest& request,
      std::chrono::steady_clock::time_point now);
  // LP 513 off to the field, and effect 69 when it left tired
  void DismissFamiliar(bool escaped);
  // Dismisses it at full fatigue
  void IncFamiliarFatigue(uint32_t delta);
  // !familiar fatigue: sets the record's fatigue and sends LP 519
  [[nodiscard]] bool SetFamiliarFatigue(uint32_t familiar_id, uint32_t fatigue);
  // The heal of a familiar that is not summoned, with LP 519 when it changed
  void RefreshFamiliarFatigue(uint32_t familiar_id);
  // Field tick: expiry and the batched LP 519
  void UpdateFamiliar(std::chrono::steady_clock::time_point now);
  // Field::AddUser: moves it to the user or restores the one a move carried
  void PlaceFamiliar(std::chrono::steady_clock::time_point now);
  // Field::AddUser, after the enter packets: LP 518 to the owner
  void OnFamiliarEnteredField();
  // Ends its buffs and drops it, and the id comes back on arrival
  [[nodiscard]] uint32_t TakeFamiliarForMigration();
  [[nodiscard]] uint32_t carried_familiar_id() const {
    return carried_familiar_id_;
  }
  void set_carried_familiar_id(const uint32_t familiar_id) {
    carried_familiar_id_ = familiar_id;
  }

  // Client CUser+36052, the pets out in this field. Slots keep their gaps
  [[nodiscard]] const game::pet::PetSlots& pets() const { return pets_; }
  [[nodiscard]] game::pet::Pet* FindPet(uint32_t slot);
  // The pet in the cash tab with that SN, a walk of at most 96 slots
  [[nodiscard]] const game::inventory::InventoryItem* FindPetItem(
      int64_t cash_item_sn) const;
  [[nodiscard]] const game::item::ItemSlotPet* FindOutPetItem(uint32_t slot);
  // CP 236 and CP 177, always answered by LP 42
  void OnActivatePetRequest(int16_t position);
  void OnDestroyPetItemRequest(int64_t cash_item_sn);
  // CP 164 with no index, CP 491 with one, always answered by LP 42
  void OnPetFoodItemUseRequest(std::optional<uint32_t> pet_index,
                               int16_t position, int32_t item_id);
  void OnPetAction(uint32_t pet_index, uint8_t type, uint8_t action,
                   std::string_view chat,
                   std::chrono::steady_clock::time_point now);
  // CP 487. Every path sends LP 498 mode 1 or the pet ignores commands
  void OnPetInteractionRequest(uint32_t pet_index, uint8_t index, uint8_t mode,
                               std::chrono::steady_clock::time_point now);
  // CP 489, always answered by LP 42
  void OnPetStatChangeItemUseRequest(int16_t position, int32_t item_id,
                                     std::chrono::steady_clock::time_point now);
  // CP 174 flag 0, always answered by LP 123
  void OnCashPetPickUpOnOffRequest(bool on);
  // CP 175, always answered by LP 124
  void OnCashPetSkillSettingRequest(uint32_t skill, bool on);
  void OnRegisterPetAutoBuffRequest(uint32_t slot, int32_t skill_id,
                                    bool stolen);
  void OnUpdatePetExceptionListRequest(uint32_t pet_index,
                                       std::span<const int32_t> items);
  void OnPetOpenShop(uint32_t pet_index,
                     const std::shared_ptr<const game::shop::ShopInfo>& shops);
  // CP 172 after its LP 240, so each ends in LP 42 byte 0
  void OnCashPetFoodUse(int16_t position, int32_t item_id);
  // CP 172 type 72: trades a 553 box for one of its Item.wz reward lines
  void OnRewardBoxCashItemUse(int16_t position, int32_t item_id);
  // CUIKarmaDlg::_SendConsumeCashItemUseRequest 0x10438E0: Scissors of Karma
  void OnKarmaScissorsUse(int16_t position, int32_t item_id,
                          uint32_t target_tab, uint32_t target_position);
  void OnCashPetRename(int16_t position, int32_t item_id, int64_t cash_item_sn,
                       std::string_view name);
  void OnCashPetSkillChange(int16_t position, int32_t item_id,
                            int64_t cash_item_sn);
  void OnCashPetDye(int16_t position, int32_t item_id, int64_t cash_item_sn,
                    int32_t hue);
  // The cash position of a Premium Water of Life, else of a Water of Life
  [[nodiscard]] std::optional<int16_t> FindPetLifeItem() const;
  [[nodiscard]] bool RevivePet(int64_t cash_item_sn, int32_t life_item_id);
  [[nodiscard]] bool EvolvePet(int64_t cash_item_sn);
  [[nodiscard]] bool GainPetTameness(uint32_t slot, int32_t amount);
  // !pet commands. Each set value replaces the stored one, skill toggles
  [[nodiscard]] bool SetPetStat(uint32_t slot, const PetStatEdit& edit);
  // Field::AddUser: rebuilds the slots from the items, before the user shows
  void PlacePets();
  // Field::AddUser, after the enter packets: LP 488 to the owner
  void OnPetsEnteredField();
  // Field tick: hunger and life, at most once per kPetUpdateInterval
  void UpdatePets(std::chrono::steady_clock::time_point now);

  [[nodiscard]] const game::anti_macro::AntiMacro& anti_macro() const {
    return anti_macro_;
  }
  // LP 62 mode 7 to this user only. A refusal sends nothing
  [[nodiscard]] game::anti_macro::AntiMacroStartResult StartAntiMacro(
      game::anti_macro::AntiMacroType type, uint32_t requester_id,
      game::anti_macro::AntiMacroGate gate,
      std::chrono::steady_clock::time_point now);
  // CP 444. Every answer to an open test gets one LP 62 back
  void AnswerAntiMacro(std::string_view text,
                       std::chrono::steady_clock::time_point now);
  // CP 251
  void RefreshAntiMacro();
  // Ends an open test as passed without counting it
  bool CancelAntiMacro();
  // Field tick: a test past its deadline fails and the socket closes
  void UpdateAntiMacro(std::chrono::steady_clock::time_point now);
  // The Tower of Oz clock, compared with zero once a second
  void UpdateTheSeed(std::chrono::steady_clock::time_point now);
  // Field::AddUser: the client does not keep an admin dialog
  void ResendAdminAntiMacro(std::chrono::steady_clock::time_point now);
  // A lost socket with a test open counts as a fail, before the save
  void EvadeAntiMacro();
  // A kick or a ban closes the socket without counting the test
  void DropAntiMacro();

  // Sets the allocator new items take their serial numbers from
  void set_item_sn_allocator(game::inventory::ItemSnAllocator* allocator) {
    item_sn_allocator_ = allocator;
  }
  [[nodiscard]] size_t available_item_sns() const;
  // The only inventory writer, one LP 42. Adds take restored items in order
  void ApplyInventoryChange(
      const game::inventory::InventoryChange& change, bool excl_request_sent,
      const game::item::ItemSlot* placed = nullptr,
      std::span<const game::inventory::InventoryItem> restored = {});
  // CP 669: where a picked up item would go, nothing changed yet
  [[nodiscard]] std::expected<game::inventory::InventoryChange,
                              game::inventory::InventoryError>
  PlanPickUp(const game::item::ItemSlot& item) const;
  // Applies a PlanPickUp the field kept, then LP 58 and the unlock
  void ApplyPickUp(
      const game::inventory::InventoryChange& change,
      const game::item::ItemSlot& item, bool excl_request_sent = true,
      std::span<const game::inventory::InventoryItem> restored = {});
  // False when the mesos do not fit, with nothing changed
  [[nodiscard]] bool PickUpMoney(int32_t amount, bool excl_request_sent = true);
  // Unlocks the client, with the LP 58 refusal line when one is given
  void RefusePickUp(
      std::optional<net::packets::message::DropPickUpMessageType> message);
  // The pickup message of a runOnPickup item, which never enters a bag
  void PickUpScriptItem(int32_t item_id, bool excl_request_sent);
  // False when already recorded, which leaves the drop. Unlocks either way
  [[nodiscard]] bool PickUpMonsterCard(int32_t item_id,
                                       bool excl_request_sent = true);
  // CP 129. A set the client's own check would refuse is dropped silently
  void SelectMonsterBookSet(int32_t set_id,
                            std::chrono::steady_clock::time_point now);
  // CP 130: stores the record that stops that tutorial opening again
  void OnMonsterBookTutorialShown(uint32_t mode);
  // CP 131: grants every medal the score reaches, LP 138 when one has no slot
  void SyncMonsterBook(std::chrono::steady_clock::time_point now);
  // CP 132's budget. Over it the request is still answered, with an empty list
  [[nodiscard]] bool TakeMonsterBookMobInfoRequest(
      std::chrono::steady_clock::time_point now);
  // Stores a deactivated set as activated, LP 140, false if it cannot be
  [[nodiscard]] bool ActivateMonsterBookSet(int32_t set_id);
  // Without send it only writes memory, which SetField then carries
  void RefreshCodexEquip(bool send);
  // Plans and applies item gains (count > 0) and losses as one change
  [[nodiscard]] std::optional<game::inventory::InventoryError> ExchangeItems(
      std::span<const ItemDelta> items, int64_t money, bool show_effect);
  [[nodiscard]] std::optional<game::inventory::InventoryError> CanExchangeItems(
      std::span<const ItemDelta> items) const;
  // For a count the database already has, the client learns it from LP 1107
  void SetInventorySlotCount(game::inventory::InventoryType tab, uint8_t count);
  // Grows a tab up to 96 and sends LP 43, false if it is already full
  [[nodiscard]] bool IncInventorySlotCount(game::inventory::InventoryType tab,
                                           int32_t delta);
  void SetEquipExtExpire(int64_t expire);
  // CP 194's refusal, nullopt when the coupon may raise the character slots
  [[nodiscard]] std::optional<std::string_view> CheckCharSlotIncItemUse(
      int16_t position, int32_t item_id) const;
  // CP 172 megaphones: false when no unexpired one is at the cash position
  [[nodiscard]] bool HasSpeakerItem(int16_t position, int32_t item_id) const;
  // Takes one and unlocks the client either way. False when it was not there
  bool TakeSpeakerItem(int16_t position, int32_t item_id);
  // Uses one of item_id at position, in the Consume or Cash tab
  [[nodiscard]] bool UseResetItem(int16_t position, int32_t item_id);
  // CP 160 potions. Every refusal still answers LP 42 with byte 1
  void OnStatChangeItemUseRequest(int16_t position, int32_t item_id,
                                  std::chrono::steady_clock::time_point now);
  bool ApplyStatChangeItemEffect(int32_t item_id,
                                 std::chrono::steady_clock::time_point now);
  // CP 199, always answered by LP 42. The field to warp to, or nullopt
  [[nodiscard]] std::optional<int32_t> OnPortalScrollUse(
      int16_t position, int32_t item_id,
      std::chrono::steady_clock::time_point now);
  // CP 178, always answered. A catch swaps the item for its create item
  void OnBridleItemUse(int16_t position, int32_t item_id, uint32_t mob_id,
                       std::chrono::steady_clock::time_point now);
  // CP 166 box items. Why the request is refused, or nullopt to run the script
  [[nodiscard]] std::optional<std::string_view> CheckScriptItemUse(
      int16_t position, int32_t item_id,
      std::chrono::steady_clock::time_point now);
  [[nodiscard]] const game::inventory::InventoryItem* FindBaggedCashItem(
      game::inventory::InventoryType tab, int32_t position) const;
  [[nodiscard]] std::expected<game::inventory::InventoryChange,
                              std::string_view>
  PlanCashItemDrop(int32_t item_id, int32_t position, int64_t sn,
                   int32_t count) const;
  // CP 155 with to == 0, always answered. The items taken, or nullopt
  [[nodiscard]] std::optional<game::item::ItemSlot> TakeItemToDrop(
      const game::inventory::ChangeSlotPositionRequest& request,
      std::chrono::steady_clock::time_point now);
  // CP 232, always answered. Whether the mesos were taken
  [[nodiscard]] bool TakeMoneyToDrop(int32_t amount,
                                     std::chrono::steady_clock::time_point now);
  void ReturnFailedDrop(const std::optional<game::item::ItemSlot>& item,
                        int32_t meso);
  // CP 233. Null target: not in this field. Answers with LP 57
  void OnGivePopularityRequest(User* target, bool raise,
                               std::chrono::steady_clock::time_point now);
  // CP 155 move, merge, swap, equip or unequip, always answered
  void OnChangeSlotPositionRequest(
      const game::inventory::ChangeSlotPositionRequest& request,
      std::chrono::steady_clock::time_point now);
  // A grenade of this user's in the air, or null
  [[nodiscard]] const game::combat::Grenade* FindGrenade(uint32_t key) const {
    return grenades_.Find(key);
  }
  bool SetMoveGrenade(uint32_t key, int32_t speed_x,
                      std::chrono::steady_clock::time_point now) {
    return grenades_.SetMove(key, speed_x, now);
  }
  // Wears a bag copy, also an unchangeable one WearEquipItem 0x713670 refuses
  [[nodiscard]] bool WearEquip(int32_t item_id);
  // CP 153 gather and CP 154 sort, always answered with LP 42 and LP 82 / 83
  void OnArrangeItemRequest(game::inventory::InventoryType tab,
                            game::inventory::ArrangeOrder order,
                            std::chrono::steady_clock::time_point now);
  // Resends the bag item with its new bag index, then opens the bag window
  void OnBagItemUseRequest(game::inventory::InventoryType tab, int16_t position,
                           int32_t item_id,
                           std::chrono::steady_clock::time_point now);
  // Positions are the wire ones, 0 when the mode sends none
  void OnPopOrPushBagItemRequest(game::inventory::PopOrPushBagMode mode,
                                 game::inventory::InventoryType tab,
                                 int32_t bag_position, int16_t position,
                                 std::chrono::steady_clock::time_point now);
  void OnBagToBagItemRequest(game::inventory::InventoryType tab,
                             int32_t from_bag_position, int32_t to_bag_position,
                             std::chrono::steady_clock::time_point now);
  void OnPourInBagToBagRequest(game::inventory::InventoryType tab,
                               int32_t receive_bag_index,
                               int32_t send_bag_index,
                               std::chrono::steady_clock::time_point now);
  // LP 42 op 10 applied: the BagData record goes with its bag item
  void CloseBag(game::inventory::InventoryType tab, uint8_t bag_index);

  // Locker moves the client applies itself, so no LP 42. Returns the new SN
  [[nodiscard]] std::optional<int64_t> PlaceCashItem(
      game::inventory::InventoryType tab, int16_t position,
      game::item::ItemSlot item);
  [[nodiscard]] std::optional<game::inventory::InventoryItem> TakeCashItem(
      game::inventory::InventoryType tab, int64_t cash_item_sn);
  void RestoreCashItem(game::inventory::InventoryType tab,
                       game::inventory::InventoryItem item);
  // A unique serial number for a row written before the reply, such as a charge
  [[nodiscard]] std::optional<int64_t> TakeSerialNumber();
  // Copies the character and live cooltimes for an online save
  [[nodiscard]] CharacterSnapshot SnapshotCharacterData(
      std::chrono::steady_clock::time_point now);
  // Moves the character out for a save or a migration ticket
  [[nodiscard]] std::unique_ptr<game::character::CharacterData>
  ReleaseCharacterData();

  // NPC shop (CShopDlg). The session keeps the snapshot it opened with
  [[nodiscard]] const OpenShopSession* open_shop() const {
    return std::get_if<OpenShopSession>(&npc_dialog_);
  }
  // The last NPC object CP 134 talked to, for a script's npc:openShop
  [[nodiscard]] uint32_t selected_npc_object_id() const {
    return selected_npc_object_id_;
  }
  void set_selected_npc_object_id(const uint32_t object_id) {
    selected_npc_object_id_ = object_id;
  }
  // Sends LP 1061. False when a shop is already open (the client would
  // disconnect on a second CUniqueModeless)
  [[nodiscard]] bool OpenShop(
      std::shared_ptr<const game::shop::ShopInfo> snapshot,
      const game::shop::NpcShop& shop, int32_t npc_template_id,
      std::optional<uint32_t> npc_object_id, int32_t pet_template_id = 0);
  // CP 137 modes 0-2. Each answers exactly one LP 1062
  void ShopBuy(const game::shop::ShopBuyRequest& request);
  void ShopSell(const game::shop::ShopSellRequest& request);
  void ShopRecharge(int16_t position);
  // CP 137 mode 3, answered with nothing
  void CloseShop();

  [[nodiscard]] OpenGachaponSession* open_gachapon() {
    return std::get_if<OpenGachaponSession>(&npc_dialog_);
  }
  [[nodiscard]] const OpenGachaponSession* open_gachapon() const {
    return std::get_if<OpenGachaponSession>(&npc_dialog_);
  }
  // No tab shows the held tickets of tabs 0 to 4
  [[nodiscard]] bool OpenGachapon(
      std::shared_ptr<const game::gachapon::GachaponInfo> snapshot,
      std::optional<game::gachapon::GachaponTab> tab);
  void CloseGachapon();
  [[nodiscard]] game::gachapon::GachaponHistory& gachapon_history() {
    return gachapon_history_;
  }

  // Trunk (CTrunkDlg). Loaded per dialog and never carried past it
  [[nodiscard]] const world::trunk::Trunk* trunk() const {
    return trunk_.get();
  }
  [[nodiscard]] bool trunk_open() const {
    return std::holds_alternative<OpenTrunkSession>(npc_dialog_);
  }
  [[nodiscard]] bool trunk_loading() const {
    return std::holds_alternative<LoadingTrunkSession>(npc_dialog_);
  }
  [[nodiscard]] bool trunk_dirty() const {
    return trunk_save_ != TrunkSaveState::kSaved;
  }
  [[nodiscard]] bool trunk_move_in_flight() const {
    return trunk_save_ == TrunkSaveState::kSaving;
  }
  // The load ticket, nullopt when the client must not get another LP 22
  [[nodiscard]] std::optional<uint64_t> BeginTrunkLoad(
      const OpenTrunkSession& session);
  // No rows means the load failed. Sends LP 22 if the ticket is still current
  void FinishTrunkLoad(uint64_t load, const db::TrunkRows* rows);
  // CP 139 modes 4-7. A value starts a save, whose reply is that value
  [[nodiscard]] std::optional<TrunkReply> OnTrunkGet(
      uint8_t type, uint8_t index, std::chrono::steady_clock::time_point now);
  [[nodiscard]] std::optional<TrunkReply> OnTrunkPut(
      const world::trunk::TrunkPutRequest& request,
      std::chrono::steady_clock::time_point now);
  [[nodiscard]] std::optional<TrunkReply> OnTrunkSort(
      std::chrono::steady_clock::time_point now);
  [[nodiscard]] std::optional<TrunkReply> OnTrunkMoney(
      int64_t amount, std::chrono::steady_clock::time_point now);
  // CP 139 mode 8, answered with nothing
  void CloseTrunk();
  // The edit_seq the save covers
  [[nodiscard]] uint64_t BeginTrunkSave();
  // A failure still answers the client, then closes the socket
  void FinishTrunkSave(const TrunkReply& reply, uint64_t edit_seq,
                       bool committed);
  // The trunk for a save that must carry it, nullopt once both owners match
  [[nodiscard]] std::optional<world::trunk::TrunkSnapshot> SnapshotDirtyTrunk();

  // Mini room (CMiniRoomBaseDlg). The room lives in the field's pool
  [[nodiscard]] uint32_t mini_room_sn() const { return mini_room_sn_; }
  [[nodiscard]] game::mini_room::ShopScanResults& shop_scanner() {
    return shop_scanner_;
  }
  void BroadcastAvatarModified(bool coalesced = true) const;
  void set_mini_room_sn(const uint32_t sn) { mini_room_sn_ = sn; }
  [[nodiscard]] game::character::MiniGameRecord MiniGameRecordOf(
      int32_t game_id) const;
  void AddMiniGameResult(int32_t game_id,
                         game::mini_room::MiniGameOutcome outcome);
  [[nodiscard]] bool mini_room_save_in_flight() const {
    return mini_room_saves_in_flight_ != 0;
  }
  // One spend of the shared room request budget (chat, actions)
  [[nodiscard]] bool TryMiniRoomRequest(
      std::chrono::steady_clock::time_point now);
  // CWvsContext::IsLimitTradeRequest 0x16CC9E0 keeps invites 2 s apart
  [[nodiscard]] bool TryMiniRoomInvite(
      std::chrono::steady_clock::time_point now);
  // Holds units at a main slot for an offer. LP 42 hides them, unlocking
  void HoldItem(game::inventory::InventoryType tab, int16_t position,
                int32_t count);
  // Ends holds and shows the items again in one LP 42
  void ReleaseHeldItems(std::span<const game::mini_room::HeldOffer> offers,
                        bool excl_request_sent);
  // Takes units of a held offer. A part of a stack gets a new serial
  [[nodiscard]] std::optional<game::inventory::InventoryItem> TakeHeldItem(
      const game::mini_room::HeldOffer& offer, int32_t take);
  // Whole items to the lowest empty slots, keeping their serials
  [[nodiscard]] bool PlaceItems(
      std::span<const game::inventory::InventoryItem> items,
      bool excl_request_sent);
  // A CP 140 check that passed, for the CP 321 create that follows
  void set_entrusted_shop_permit(const int16_t position,
                                 const int32_t item_id) {
    entrusted_shop_permit_ = {position, item_id};
  }
  [[nodiscard]] bool TakeEntrustedShopPermit(int16_t position, int32_t item_id);
  // An open Fredrick dialog, null when none
  [[nodiscard]] game::mini_room::StoreBankSession* store_bank() {
    return store_bank_ ? &*store_bank_ : nullptr;
  }
  void set_store_bank(std::optional<game::mini_room::StoreBankSession> bank) {
    store_bank_ = std::move(bank);
  }
  // The edit_seq a joint save covers. Autosave skips the user meanwhile
  [[nodiscard]] uint64_t BeginMiniRoomSave();
  // A failure closes the socket, so the logout save carries memory
  void FinishMiniRoomSave(uint64_t edit_seq, bool committed);

  // The CWvsContext+31840 reward box list, loaded on entering a channel
  [[nodiscard]] const game::reward_box::RewardBox& reward_box() const {
    return reward_box_;
  }
  [[nodiscard]] game::reward_box::RewardBox& mutable_reward_box() {
    return reward_box_;
  }
  // Set by the channel the user entered, unset in the cash shop
  void set_reward_box_giver(game::reward_box::RewardBoxGiver* giver) {
    reward_box_giver_ = giver;
  }
  // Stores the reward and shows it. Why it is refused, nullopt once queued
  [[nodiscard]] std::optional<std::string_view> GiveRewardBox(
      game::reward_box::RewardBoxItem item,
      std::optional<game::reward_box::DojangRankingGift> ranking_gift =
          std::nullopt);

  // CP 201, always answered by LP 42 and LP 445
  void OnUpgradeItemUseRequest(const game::item::UpgradeItemUseRequest& request,
                               std::chrono::steady_clock::time_point now);
  // CP 202 and the CP 172 assists: sets the nAttribute bit, LP 42
  void OnUpgradeAssistItemUseRequest(
      const game::item::UpgradeItemUseRequest& request, bool cash,
      std::chrono::steady_clock::time_point now);
  // CP 172 type 102: a cash Innocence, answered like CP 201
  void OnCashInnocentItemUseRequest(
      const game::item::UpgradeItemUseRequest& request,
      std::chrono::steady_clock::time_point now);
  // CP 203, always answered by LP 42 and LP 445
  void OnHyperUpgradeItemUseRequest(
      const game::item::UpgradeItemUseRequest& request,
      std::chrono::steady_clock::time_point now);
  // CP 204, a rebirth flame: always answered by LP 42 and LP 445
  void OnExItemUpgradeItemUseRequest(
      const game::item::UpgradeItemUseRequest& request,
      std::chrono::steady_clock::time_point now);
  // CP 204 to 212 families the server does not roll yet: refused, unlocked
  void RefuseUpgradeItemUse(const game::item::UpgradeItemUseRequest& request,
                            std::string_view why);
  // CP 207 / 208: a potential or bonus potential scroll, LP 42 and LP 445
  void OnItemOptionUpgradeItemUseRequest(
      const game::item::UpgradeItemUseRequest& request, bool additional,
      std::chrono::steady_clock::time_point now);
  // CP 172 cube and stamp types, always answered by LP 42
  void OnCubeItemUseRequest(int16_t cube_position, int32_t cube_id,
                            int32_t equip_position,
                            std::chrono::steady_clock::time_point now);
  // CP 213: a Use tab cube, LP 42 and LP 450
  void OnFreeCubeItemUseRequest(int16_t cube_position, int16_t equip_position,
                                std::chrono::steady_clock::time_point now);
  // CP 296: an Ability Circulator from the Use tab, LP 42 then LP 222
  void OnCharacterPotentialItemUse(int32_t item_id, int32_t position);
  // CP 172 type 126: a Miracle Circulator from the Cash tab, LP 42 then LP 222
  void OnMiracleCirculatorUse(int16_t position, int32_t item_id);
  // CP 297: an Honor EXP reset, LP 224 then LP 222, or the LP 222 unlock
  void OnCharacterPotentialUiUse(int32_t rank_lock,
                                 std::span<const int32_t> locked_positions);
  // The next inner ability line, as quests 12394 to 12396 give. False at 3
  [[nodiscard]] bool UnlockCharacterPotentialLine();
  // One line as given, false for a gap in the keys or a skill not in the pool
  [[nodiscard]] bool SetCharacterPotentialLine(
      const game::character::CharacterPotentialSkill& line);
  void ClearCharacterPotentialLines();
  void OnItemSlotExtendItemUseRequest(
      int16_t stamp_position, int16_t equip_position, bool additional,
      std::chrono::steady_clock::time_point now);
  // CP 217: a glass, or Insight for kInsightReleaseSlot. LP 42 and LP 449
  void OnItemReleaseRequest(int16_t glass_position, int16_t equip_position,
                            std::chrono::steady_clock::time_point now);
  // CP 218, not exclusive: applies or drops the pending Black or Memory result
  void OnMemorialCubeOptionRequest(uint16_t choice, uint64_t token);
  // Replaces the equip at the position with an edit of itself, one LP 42
  [[nodiscard]] bool ReplaceEquip(int16_t equip_position,
                                  const game::item::ItemSlotEquip& updated);
  // A new equip worn in place of its body part's item, which is destroyed
  [[nodiscard]] bool WearNewEquip(int32_t item_id);
  // CP 847: LP 1196 mode 0 or 1, or mode 3 refused
  void OnGoldHammerRequest(int16_t hammer_position, int32_t hammer_id,
                           int16_t equip_position,
                           std::chrono::steady_clock::time_point now);
  // CP 848 after the gauge: LP 1196 mode 2 with the stored roll
  void OnGoldHammerComplete();
  // CP 172 type 66: LP 1233 mode 162, or mode 164 refused
  void OnViciousHammerUseRequest(int16_t hammer_position, int32_t hammer_id,
                                 int16_t equip_position,
                                 std::chrono::steady_clock::time_point now);
  // CP 849 after the gauge: LP 1233 mode 163 with the stored roll
  void OnViciousHammerComplete();
  // CP 169: LP 42 for the creator used, then LP 1223, refusals included
  void OnSocketCreateRequest(int16_t creator_position, int32_t creator_id,
                             int32_t equip_position,
                             std::chrono::steady_clock::time_point now);
  // CP 170 after the creator's gauge: LP 1223 with the stored roll
  void OnSocketCreateResultAck();
  // CP 168: LP 42 with the unlock on every path, LP 458
  void OnNebuliteMountRequest(int16_t nebulite_position, int32_t nebulite_id,
                              int32_t equip_position, uint32_t socket,
                              std::chrono::steady_clock::time_point now);
  // CP 172 type 134: LP 42 with the unlock on every path, LP 458
  void OnAlienCubeUse(int16_t cube_position, int32_t nebulite_position,
                      std::chrono::steady_clock::time_point now);
  // CP 172 type 135: LP 42 with the unlock on every path, LP 458
  void OnNebuliteDiffuserUse(int16_t diffuser_position, int32_t equip_position,
                             uint32_t socket,
                             std::chrono::steady_clock::time_point now);
  // CP 171, not exclusive: LP 459 on every path, LP 460 on success
  void OnNebuliteFusionRequest(const game::item::NebuliteFusionRequest& request,
                               std::chrono::steady_clock::time_point now);
  // A Nebulite Box roll on the field's RNG, 0 outside a field
  [[nodiscard]] int32_t RollNebuliteBox();
  // CP 211: an exclusive LP 42 on every path, LP 447 once rolled
  void OnItemSkillSocketUpgradeItemUseRequest(
      const game::item::UpgradeItemUseRequest& request,
      std::chrono::steady_clock::time_point now);
  // CP 212: an exclusive LP 42 on every path, LP 448 once applied
  void OnItemSkillOptionUpgradeItemUseRequest(
      const game::item::UpgradeItemUseRequest& request,
      std::chrono::steady_clock::time_point now);
  // CP 210: CTS FullSoulMP set or reset, then an exclusive LP 44
  void OnWeaponTempItemOptionRequest(bool on,
                                     std::chrono::steady_clock::time_point now);
  // CP 477: LP 480 to the field, the requester included
  void OnSoulEffectRequest(bool on, std::chrono::steady_clock::time_point now);
  // CP 220: LP 303 with the page's bits on every path
  void OnChangeSoulCollectionRequest(int32_t page, int32_t position,
                                     int64_t serial,
                                     std::chrono::steady_clock::time_point now);
  // CP 221: QuestEx 26467 for a complete page, LP 304 on every path
  void OnSelectSoulSkillUpRequest(int32_t page,
                                  std::chrono::steady_clock::time_point now);
  // The worn Soul Weapon's gauge, capped at its soulMax, with CTS SoulMP
  void GainSoulMp(int32_t amount);
  // Sets the gauge. False with no Soul Weapon worn
  bool SetSoulMp(int32_t value);
  // CTS SoulMP and FullSoulMP from the gauge and the worn Soul Weapon
  void SyncSoulWeapon();
  [[nodiscard]] const game::item::WornSoulWeapon& worn_soul_weapon() const {
    return worn_soul_weapon_;
  }
  // CP 214 0x32 / 0x33: the Spell Trace tiers and the fever flag
  void OnScrollUpgradeDisplayRequest(int32_t equip_position);
  void OnScrollUpgradeRefreshRequest();
  // CP 214 0: always answered by LP 319 100 or 104
  void OnScrollUpgradeRequest(int16_t equip_position, uint32_t index,
                              std::chrono::steady_clock::time_point now);
  // CP 214 0x34 / 0x35: the Star Force odds and a mini game seed
  void OnHyperUpgradeDisplayRequest(int32_t equip_position);
  void OnMiniGameDisplayRequest();
  // CP 214 1: always answered by LP 319 101 or 104
  void OnHyperUpgradeRequest(int16_t equip_position,
                             std::optional<uint32_t> proof,
                             std::chrono::steady_clock::time_point now);
  // CP 214 2: always answered by LP 319 103 or 104
  void OnTransmissionRequest(int16_t item_position, int16_t trace_position,
                             std::chrono::steady_clock::time_point now);
  // LP 319/104, which clears the window's request lock
  void RefuseEquipmentEnchant(std::string_view request, std::string_view why);
  // LP 596. False below the enchant window's level for that type
  [[nodiscard]] bool OpenUI(uint16_t ui_type) const;
  // CP 536 after the window's 1 s gauge: LP 1199 sends the selected item
  void OnEgoEquipGaugeComplete(std::chrono::steady_clock::time_point now);
  // CP 537 after the cost dialog: Change Potential on both weapons, LP 1202
  void OnEgoEquipCreateUpgradeItem(uint32_t index,
                                   std::chrono::steady_clock::time_point now);
  // CP 538: LP 1200 for the cost slot
  void OnEgoEquipCostRequest(uint32_t index, bool confirm);
  // CP 540: LP 1201 for the item dropped on the window
  void OnEgoEquipCheckUpgradeItem(game::inventory::InventoryType tab,
                                  int16_t position, uint32_t visible_index);
  // CP 313, exclusive: a lucky item's set on the weapons, LP 42 every path
  void OnLuckyItemUseRequest(int16_t position, int16_t equip_position,
                             std::chrono::steady_clock::time_point now);
  // The worn Zero weapon tier, -1 without the pair
  [[nodiscard]] int32_t GetZeroWeaponTier() const;
  // Both weapons to the next tier when the level allows, in one LP 42
  [[nodiscard]] bool UpgradeZeroWeapon(bool keep_upgrades);
  // Both weapons replaced by fresh items of the tier
  [[nodiscard]] bool SetZeroWeaponTier(int32_t tier);

  // The record of a making skill, level 0 when not learned
  [[nodiscard]] game::profession::MakingSkillRecord GetMakingSkill(
      int32_t skill_id) const;
  // LP 49 for the record. False for an id that is no profession
  bool SetMakingSkill(int32_t skill_id,
                      const game::profession::MakingSkillRecord& record);
  // A master's learn, level up and forget. nullopt when it was done
  std::optional<game::profession::ProfessionRefusal> LearnProfession(
      int32_t skill_id);
  std::optional<game::profession::ProfessionRefusal> LevelUpProfession(
      int32_t skill_id);
  std::optional<game::profession::ProfessionRefusal> ForgetProfession(
      int32_t skill_id);
  // Gains up to the level's cap, promoting a full level 10 or 11 craft
  int32_t IncProfessionProficiency(int32_t skill_id, int32_t amount);
  // Applies the rest first, then the amount, capped at 200, with LP 44
  void IncFatigue(int32_t amount);
  void SetFatigue(int32_t fatigue);
  // The hourly rest. notify sends LP 44 and Message 21 when it lowered
  void UpdateFatigueRest(int64_t now_unix_millis, bool notify);
  // Rest and recipe expiry before the first SetField, which sends them
  void PrepareProfessionForSetField(int64_t now_unix_millis);
  // The field's per minute profession tick: rest and recipe expiry
  void UpdateProfession(std::chrono::steady_clock::time_point now,
                        int64_t now_unix_millis);
  // A recipe record of uses left until date_expire (0 permanent), LP 49
  bool SetRecipeRecord(int32_t recipe_id, int32_t uses, int64_t date_expire,
                       bool excl_request_sent);
  // Deletes expired recipe records, with one LP 49 -1 each when notify
  void ExpireRecipes(int64_t now_unix_millis, bool notify);
  // The Meister box: LP 471 to the field, or to the user alone if refused
  void OnMeisterEffectToggle(bool on,
                             std::chrono::steady_clock::time_point now);
  // The first level 12 craft, as CUserLocal::Init 0x152EE68 picks it
  [[nodiscard]] int32_t GetMeisterSkillId() const;
  [[nodiscard]] bool meister_effect_on() const {
    return profession_state_.meister_effect_on;
  }
  // Takes the user's extractor down, before the user leaves the field
  void CloseDecomposer(net::packets::decomposer::DecomposerLeaveReason reason);
  // Dello's class tier 0-3: LP 684. False when refused
  bool StartMirrorStudy(int32_t skill_id, int32_t tier);
  // Applies the study LP 684 announced, once, for its grade only
  void OnMirrorStudyComplete(int32_t grade);
  // The gauge and the study end with the field
  void ClearProfessionSession();

  // Answered by LP 470 on every path
  void OnMakingSkillRequest(const game::profession::MakingSkillRequest& request,
                            std::chrono::steady_clock::time_point now);
  // Relayed to others as user effect 37
  void OnBroadcastEffectToSplit(std::string_view uol, int32_t period,
                                int32_t option,
                                std::chrono::steady_clock::time_point now);
  // Relayed to others as LP 469. Opens the gauge the next craft needs
  void OnBroadcastOneTimeActionToSplit(
      int32_t action, int32_t period,
      std::chrono::steady_clock::time_point now);
  // Exclusive: LP 49 with the unlock on every path
  void OnRecipeOpenItemUseRequest(int16_t position, int32_t item_id,
                                  std::chrono::steady_clock::time_point now);
  // Takes the user's extractor down when its item left or expired
  void CheckDecomposerItem(int64_t now_unix_millis);
  // Places (item, fee) or takes down (-1) the user's extractor
  void OnDecomposerRequest(int32_t item_id, int32_t fee,
                           std::chrono::steady_clock::time_point now);

  // Exclusive: LP 635 on every path
  void OnGatherRequest(uint32_t reactor_object_id,
                       std::chrono::steady_clock::time_point now);
  // Completes or cancels the claimed gather
  void OnGatherEnd(uint32_t reactor_object_id,
                   std::chrono::steady_clock::time_point now);
  [[nodiscard]] const std::optional<game::profession::GatherSession>& gather()
      const {
    return profession_state_.gather;
  }
  void set_gather(
      const std::optional<game::profession::GatherSession>& gather) {
    profession_state_.gather = gather;
  }

  void BlockConsumablesUntil(std::chrono::steady_clock::time_point until) {
    consumables_blocked_until_ = std::max(consumables_blocked_until_, until);
  }
  [[nodiscard]] bool AreConsumablesBlocked(
      const std::chrono::steady_clock::time_point now) const {
    return now < consumables_blocked_until_;
  }

 private:
  // Counts the result, sends mode 8 or 10 and tells the requester
  void EndAntiMacro(game::anti_macro::AntiMacroEnd end);
  // LP 62 mode 7 with a new picture. False when the render failed
  [[nodiscard]] bool SendAntiMacroQuestion();
  // OnMobKilled: starts an automatic test when the server asks for them
  void CountAntiMacroKills(int32_t count);
  // The gates every upgrade request passes first, nullopt when it may go on
  [[nodiscard]] std::optional<std::string_view> CheckUpgradeRequest(
      std::chrono::steady_clock::time_point now);
  [[nodiscard]] game::item::UpgradeRates GetUpgradeRates() const;
  // One LP 42: the scroll used (when given) and the equip replaced or removed
  void ApplyEquipUpgrade(const game::inventory::InventoryChange& scroll_use,
                         int16_t equip_position,
                         const game::item::ItemSlotEquip* updated, bool excl);
  // A move's newly worn equips: equipTradeBlock binds and the trait EXP
  void ApplyFirstEquip(const game::inventory::InventoryChange& moved);
  // CP 155's move after its rate limit, answered with LP 42 either way
  [[nodiscard]] bool MoveSlotPosition(
      const game::inventory::ChangeSlotPositionRequest& request);
  // WearEquipItem 0x713670's BasicStat::SetFrom totals without left_out
  [[nodiscard]] game::inventory::EquipStatTotals EquipCheckTotals(
      const game::inventory::LeftOutEquips& left_out, int64_t now) const;
  // LP 445 to the field, the user included. A refusal goes to the user only
  void ShowItemUpgradeEffect(const game::item::UpgradeItemUseRequest& request,
                             int32_t equip_id,
                             game::constants::ItemUpgradeResult result);
  // CP 201 or a cash Innocence: the scroll in tab, then LP 42 and LP 445
  void UseUpgradeScroll(const game::item::UpgradeItemUseRequest& request,
                        game::inventory::InventoryType tab,
                        std::chrono::steady_clock::time_point now);
  // The equip and its template, or why the position holds none
  [[nodiscard]] std::expected<game::item::UpgradeTarget, std::string_view>
  FindUpgradeTarget(int32_t position) const;
  // The Star Force fail streak of the item it was counted on
  [[nodiscard]] int32_t GetHyperUpgradeFailStreak(int64_t item_sn) const;
  // A cube or stamp from tab, CP 172, 209 or 213
  void UseCubeItem(game::inventory::InventoryType tab, int16_t cube_position,
                   int32_t cube_id, int32_t equip_position,
                   std::chrono::steady_clock::time_point now);
  void UseItemSlotExtendItem(game::inventory::InventoryType tab,
                             int16_t stamp_position, int32_t stamp_id,
                             int32_t equip_position, bool additional,
                             std::chrono::steady_clock::time_point now);
  // LP 42 unlock and the cube family's failure effect to the user
  void RefuseCube(int32_t cube_id, int32_t equip_position, std::string_view why,
                  bool inventory_full);
  // Why an inner ability reset is refused: no field, dead, no valid lines
  [[nodiscard]] std::optional<std::string_view> CheckCharacterPotentialRequest()
      const;
  // A circulator from tab: the client's grade gate, the item, the roll
  void UseCirculatorItem(game::inventory::InventoryType tab, int16_t position,
                         int32_t item_id);
  // Writes the lines, one LP 222 each with the passive update on the last
  void ApplyCharacterPotentialLines(
      std::span<const game::character::CharacterPotentialSkill> lines,
      bool excl_unlock);
  // The Honor Level's Circulators, LP 230, or QR 3995 when the Use tab is full
  void GiveHonorLevelCirculators(int32_t count);
  // LP 450, 452 or 453 by the cube. Success shows to the field
  void ShowCubeEffect(int32_t cube_id, bool success);
  // CheckUpgradeRequest and the senders' field type 36 refusal
  [[nodiscard]] std::optional<std::string_view> CheckNebuliteRequest(
      std::chrono::steady_clock::time_point now);
  // An Equip tab slot, or the Zero weapon UI position for a Zero
  [[nodiscard]] std::expected<game::item::UpgradeTarget, std::string_view>
  FindSocketTarget(int32_t position) const;
  // Puts both weapons of the pair, one kAdd each, then the pair's look
  [[nodiscard]] bool ReplaceZeroWeapons(const game::item::ItemSlotEquip& lazuli,
                                        const game::item::ItemSlotEquip& lapis);
  // LP 458: success to the field, a refusal to the user only
  void ShowNebuliteEffect(bool success, std::string_view chat_line);
  // The reveal fee by Insight, what the Red and Black Cube charge too
  [[nodiscard]] int64_t GetItemReleaseFee(
      const game::item::UpgradeTarget& target) const;
  // Drops the held Black or Memory result, LP 257 cleared when send
  void ClearMemorialCube(bool send);

  void RestoreCarriedFamiliar(std::chrono::steady_clock::time_point now);
  [[nodiscard]] game::pet::Pet MakePet(int64_t cash_item_sn,
                                       uint8_t slot) const;
  // Applies edit to the pet's item and marks it dirty. Its cash position
  template <typename Edit>
  std::optional<int16_t> EditPetItem(int64_t cash_item_sn, const Edit& edit);
  // Clears the item's state and sends LP 488 off. The caller sends LP 42
  void LeavePet(uint8_t slot, game::pet::PetLeaveReason reason);
  // After an equip change: LP 502 shows, 506 hides, 505 dresses the android
  void SyncAndroid(bool android_slots, bool costume_slots);
  // Rolls a look for an android item made without one. False without a field
  [[nodiscard]] bool EnsureAndroidLook(
      const game::android::ShownAndroid& shown);
  // The look of the -53 android item, edited in place and marked dirty
  template <typename Edit>
  [[nodiscard]] bool EditAndroidLook(const Edit& edit);
  // LP 505 mask 0 to the others, and to the owner with its unlock byte
  void BroadcastAndroidLook(bool unlock);
  void SendPetEffect(uint8_t slot, game::pet::PetEffect effect);
  // True on a level up. There is no level down
  [[nodiscard]] static bool GivePetTameness(game::item::ItemSlotPet& item,
                                            int32_t amount);
  // Eats one food with the pet's new values in the same LP 42
  [[nodiscard]] bool FeedPet(uint8_t slot, game::inventory::InventoryType tab,
                             int16_t position, int32_t food_item_id,
                             bool excl_request_sent);
  [[nodiscard]] std::optional<game::shop::ShopRefusal> CheckShopSession() const;
  // The open session if a CP 139 may run, else the refusal is already sent
  [[nodiscard]] const OpenTrunkSession* CheckTrunkRequest(
      game::constants::TrunkResult refusal,
      std::chrono::steady_clock::time_point now);
  void RefuseTrunkRequest(const world::trunk::TrunkRefusal& refusal);
  void ReleaseIdleTrunk();
  void RefuseShopRequest(std::string_view mode,
                         const game::shop::ShopRefusal& refusal);
  void RecordShopBuyLimit(int32_t npc_template_id,
                          const game::shop::ShopItem& item, uint16_t count,
                          int64_t now);
  void ResetExpiredBuyLimits(const game::shop::NpcShop& shop,
                             int32_t npc_template_id, int64_t now);

  void AdvanceFieldKey();
  void DropUnusedBeastTamerLayouts();
  // A Safety Charm in place of the death's EXP loss. False when none is held
  bool SpendSafetyCharm(int64_t now);
  // Gives the SP and AP of every job level a job change reaches, LP 58
  [[nodiscard]] uint64_t GrantJobAdvance(int32_t old_job);
  // Gives the job's master-level skills their Skill.wz masterLevel, LP 49
  void GrantJobMasterLevels(int16_t job);
  // Leaves a chair or seat. LP 481 also unlocks the user's client
  void StandUp();
  [[nodiscard]] game::stat::ItemOptionContext MakeItemOptionContext(
      int64_t now) const;
  // Grants and takes back the set skill records the worn sets decide, LP 49
  void SyncSetItemSkills();
  // Grants and takes back the Decent skill records the worn potentials give
  void SyncDecentSkills();
  // Grants the worn soul's skill at level 1 and takes back any other, LP 49
  void SyncSoulSkill();
  // CUserLocal::GetSoulMPCon 0x149AE80, 0 when the soul skill cannot cast
  [[nodiscard]] int32_t GetSoulMpCon() const;
  void SpendSoulMp(int32_t amount);
  // The gauge back to 0 on a weapon change or a Giant Potion
  void ResetSoulMp();
  [[nodiscard]] bool IncExp(
      int64_t delta,
      const std::optional<net::packets::message::IncExpMessage>& message);
  void ApplyQuestAct(const wz::QuestTemplate& quest,
                     const game::quest::QuestActPlan& plan, bool start,
                     const QuestRequest& request, int64_t now);
  void RefuseQuestAct(const wz::QuestTemplate& quest,
                      game::quest::QuestActError error, bool start);
  void LoadQuestTimers();
  void MountRidingField();
  [[nodiscard]] bool HasQuestTimerRoom(uint16_t quest_id) const;
  void StartQuestTimer(const wz::QuestTemplate& quest, int64_t now);
  // Drops the timer and its QuestEx deadline. True when one was running
  bool StopQuestTimer(uint16_t quest_id);
  void SendItemEffect(std::span<const game::quest::QuestActItemDelta> items);
  // The request rule over GetSkillLevel, logging a mismatch now and then
  void ReportExpGained(int64_t exp);
  void RefreshOriginalLinkedSkill(uint16_t changed_quest = 0);
  void GrantNebuliteFusionSkill();
  [[nodiscard]] game::skill::RequestSkillLevel ResolveRequestSkillLevel(
      int32_t skill_id, int32_t sent,
      std::chrono::steady_clock::time_point now);
  void SendTemporaryStatReset(
      const game::stat::CharacterTemporaryStatFlag& flag);
  // Queues the CP 255 an LP 45 or LP 46 with this flag makes the client send
  void ExpectCalcDamageStatSet(
      const game::stat::CharacterTemporaryStatFlag& flag);
  // Copies the stats the caster's party skill set to the members FindParty
  // chose, where the server also finds them in range
  void ApplyPartySkill(const wz::SkillEntry& skill, int32_t level,
                       uint8_t affected_member_bits);
  // kSkillCostPaid after an accepted skill paid a forceCon from the gauge
  void RunSkillCostPaid(int32_t skill_id, int32_t force, int32_t combo,
                        bool attack);
  // A new key and create time for the atom, its CP 293 arrival rewarded
  void KeyRewardedForceAtom(game::combat::ForceAtomInfo& atom,
                            const ForceAtomReward& reward,
                            std::chrono::steady_clock::time_point now);
  // LP 45 of stats just set, LP 551 too when to_field
  void SendTemporaryStatSet(const game::stat::CharacterTemporaryStatFlag& flag,
                            bool to_field, bool validate = true);
  // An unchanged PoseType LP 45 whose recast bit fires the parked attack
  void SendQueuedSkillRecast();
  // The skill and held use gates of a CP 229, nullopt when none refuses
  [[nodiscard]] std::optional<std::string_view> CheckSkillUseGates(
      const wz::SkillEntry& skill, int32_t level,
      const game::skill::SkillUseRequest& request) const;
  // The held buffs' gates alone, which refuse skill attacks too
  [[nodiscard]] std::optional<std::string_view> CheckHeldSkillUseGates(
      const wz::SkillEntry& skill, int32_t level,
      const game::skill::SkillUseRequest& request) const;
  // A CP 229 tick of a held skill, always answered with LP 54
  void OnSkillUseTick(const wz::SkillEntry& skill,
                      const game::skill::SkillUseRequest& request,
                      std::chrono::steady_clock::time_point now);
  // A CP 575 tick on its atom's permit, each listed mob in the atom's reach
  [[nodiscard]] bool TakeNonTargetForceAtomHit(
      const game::combat::AttackRequest& request,
      std::chrono::steady_clock::time_point now);
  // The live grenade an attack carries the key of, its pass taken
  [[nodiscard]] bool TakeGrenadePass(const game::combat::AttackRequest& request,
                                     const wz::SkillLevelData& data,
                                     std::chrono::steady_clock::time_point now);
  // Spends the LP 723 ticket the attack fits, or says why none does
  [[nodiscard]] std::expected<game::combat::BonusAttackTicket, std::string_view>
  TakeBonusAttack(const game::combat::AttackRequest& request,
                  std::chrono::steady_clock::time_point now);
  // A CP 109's own live area of its skill, each target inside and paced
  [[nodiscard]] std::optional<std::string_view> CheckAreaDotAttack(
      const game::combat::AttackRequest& request,
      const wz::SkillLevelData& data,
      std::chrono::steady_clock::time_point now);
  void ClearGrenades();
  // The door data to the party when in one, else LP 107
  void PublishTownPortal();
  // Rebuilds every stat layer after a buff change and lowers HP / MP above it
  void ValidateStat();
  void HealRegen(const game::stat::TemporaryStatEntry& regen,
                 std::chrono::steady_clock::time_point now);
  // IncHp and the HP regen effect to the user and the field
  void HealOverTime(int64_t heal);
  [[nodiscard]] bool ChangeHp(int32_t delta);
  void Die(DeathHpSend hp_send);
  [[nodiscard]] int32_t UndeadHpDelta(int32_t heal, HpRecoveryKind kind) const;
  void ShowUndeadHeal(int32_t delta);
  [[nodiscard]] bool IsVampDeath(
      std::chrono::steady_clock::time_point now) const;
  [[nodiscard]] bool IsUpgradeTombAllowedHere() const;
  [[nodiscard]] game::rune_stone::RuneResultType CheckRuneStoneUse(
      const game::rune_stone::RuneStoneUseRequest& request,
      std::chrono::steady_clock::time_point now) const;
  // LP 977, the buff, the cooldown and for Decay or Destruction LP 702
  void LiberateRuneStone(game::rune_stone::RuneStoneType type,
                         std::chrono::steady_clock::time_point now);
  // Death in the prompt: the field frees it, LP 703 and LP 570 end
  void CancelRuneStoneUse();
  // LP 570 to the field's other users
  void BroadcastRuneStoneAction(bool end) const;
  // kStatChanged after an LP 44 with a nonzero mask
  void RunStatChangedEvents(uint64_t flags);
  // Party members in this field redraw this user's HP bar
  void SendPartyHP() const;
  // The CWvsContext values the client may still have computed with
  void AddCalcDamageValuesVariants(
      game::combat::AttackReplayInput& input) const;
  // The mark on the mob it left less than kGuidedBulletStepWindow ago
  void AddGuidedBulletVariant(game::combat::AttackReplayInput& input) const;
  // One variant per LP 45 / 46 below that depth, reverted from those stats
  void AddTemporaryVariants(game::combat::AttackReplayInput& input,
                            const game::combat::ReplaySession& session,
                            const game::combat::CalcDamageSkillSource& skills,
                            const wz::SkillEntry* skill,
                            const game::stat::PassiveSkillData& psd,
                            const game::stat::TemporaryStats& from,
                            size_t below) const;
  // Rebuilds a kLineCount input from the pending depth that gives its lines
  [[nodiscard]] std::optional<size_t> TakeEarlierAttackCount(
      game::combat::AttackReplayInput& input,
      const game::combat::ReplaySession& session,
      const game::combat::CalcDamageSkillSource& skills,
      const wz::SkillEntry* skill,
      const game::stat::PassiveSkillData& psd) const;
  [[nodiscard]] bool FitsPendingAttackCount(
      const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
      int32_t skill_level, const game::combat::CalcDamageSkillSource& skills,
      std::chrono::steady_clock::time_point now) const;
  // -1 unless a GuidedBullet mark moved inside kGuidedBulletStepWindow
  [[nodiscard]] int32_t GetGuidedBulletBefore() const;
  void NoteGuidedBulletStep(const game::stat::TemporaryStatChanges& changes);
  // 0 for the user's own. Nullopt when the user owns no clone of that skill
  [[nodiscard]] std::optional<game::field::ObjectId> FindCloneSummoned(
      uint32_t by_summoned_id) const;
  void ApplyCalcDamageValuesOutcome(
      const game::combat::AttackReplayInput& input,
      const game::combat::AttackResult& result);
  // Pops the clone's fired record, or records the user's own attack on every
  // clone summon (CUser::SetUserCloneSummonedBehavior 0x1416A00)
  void FinishCloneAttack(const game::combat::AttackRequest& request,
                         game::field::ObjectId clone_id);
  // The repeat this attack continues or a held stat opens, nullopt when it
  // is no free repeat (TryDoingRepeatSkill 0x15565A0)
  [[nodiscard]] std::optional<game::combat::RepeatSkill> FindRepeatAttack(
      int32_t skill_id, const wz::SkillLevelData& skill,
      std::chrono::steady_clock::time_point now) const;
  // The CharacterData mSkillCooltime record, which SetField sends, and back
  void LoadSkillCooltimes(std::chrono::steady_clock::time_point now);
  void StoreSkillCooltimes(std::chrono::steady_clock::time_point now);
  void StoreSkillCooltimesTo(
      std::vector<game::character::SkillCooltime>& stored,
      std::chrono::steady_clock::time_point now) const;

  // A running skill cooltime. The record holds it while the user is away
  struct SkillCooltime {
    int32_t skill_id = 0;
    std::chrono::steady_clock::time_point ready;
  };
  // The last skill attack the field accepted, which one CP 145 may extend
  struct AcceptedAttack {
    int32_t skill_id = 0;
    bool hit = false;
    std::chrono::steady_clock::time_point at;
  };
  // An LP 672 final attack, which the next attack with its skill uses up
  struct FinalAttackPermit {
    int32_t skill_id = 0;
    std::chrono::steady_clock::time_point expire;
  };
  // A paid shot whose ReserveToMakePhysicalShape body has not come yet
  struct ShotBodyPermit {
    int32_t skill_id = 0;
    std::chrono::steady_clock::time_point expire;
  };
  // An LP 642 whose CP 392 has not come yet
  struct PendingDodgeReady {
    int32_t skill_id = 0;
    // The CP 111 update time of the evaded hit, the client clock at the send
    uint32_t update_time = 0;
    std::chrono::steady_clock::time_point sent;
  };

  std::shared_ptr<net::ClientSocket> socket_;
  uint64_t session_;
  uint32_t character_id_;
  account::Account account_;
  std::unique_ptr<game::character::CharacterData> character_data_;
  KeyMappedData key_mapped_;
  game::stat::SecondaryStat secondary_stat_;
  std::optional<game::combat::KeydownHold> keydown_hold_;
  std::optional<PendingOnekill> pending_onekill_;
  std::optional<LapidificationState> lapidification_;
  std::optional<VenomSnakeState> venom_snake_;
  std::optional<UserBombState> user_bomb_;
  game::revive::DeathProtection death_protection_;
  // The last CP 229 tick of the held IsSkillUseTickSkill
  std::chrono::steady_clock::time_point last_skill_tick_;
  game::combat::GrenadeSlots grenades_;
  std::optional<game::field::TownPortalRecord> town_portal_;
  std::optional<game::combat::RepeatSkill> repeat_skill_;
  std::optional<game::combat::SerialAttack> serial_attack_;
  std::array<game::combat::BonusAttackTicket,
             game::constants::kMaxBonusAttackTickets>
      bonus_attacks_{};
  size_t bonus_attack_count_ = 0;
  // The skill of the last accepted CP 110, until the next attack logs it
  std::optional<int32_t> moving_shoot_prepare_skill_;
  std::optional<AcceptedAttack> last_skill_attack_;
  std::optional<FinalAttackPermit> final_attack_permit_;
  std::optional<ShotBodyPermit> shot_body_permit_;
  // CUserLocal +0xBC38: the source skill of the last LP 672, 0 since SetField
  int32_t final_attack_source_skill_ = 0;
  game::combat::ForceAtomPermits force_atom_permits_;
  game::combat::ForceAtomRewards force_atom_rewards_;
  game::combat::NonTargetForceAtomPermits non_target_atoms_;
  // FORCE_ATOM_INFO create_time of the last non-target atom, kept unique
  uint32_t last_non_target_create_time_ = 0;
  game::combat::ExplosionTickets explosion_tickets_;
  std::optional<AttackOrigin> attack_origin_;
  uint32_t next_force_atom_key_ = 0;
  // CUserLocal +0xD40C, which LP 622 sets and a jablin shot clears
  bool ex_jablin_granted_ = false;
  // OnEnterField runs before SetField. CP 385 asks for the HP base after it
  bool entering_field_ = false;
  // CUserLocal::CMicroBuff +0xD5B4, empty in every new field like the client's
  std::array<game::combat::MicroBuffEndTime, game::constants::kMaxMicroBuffs>
      micro_buffs_{};
  size_t micro_buff_count_ = 0;
  std::optional<PendingDodgeReady> pending_dodge_ready_;
  // The last LP 642, so a dodge skill sends at most one per its time
  std::chrono::steady_clock::time_point last_dodge_ready_;
  // The remote flood guard budget, in thousandths of a packet
  int64_t remote_relay_budget_ = 0;
  std::chrono::steady_clock::time_point remote_relay_refilled_;
  game::stat::TemporaryStats temporary_stats_;
  game::item::ExpCouponCache exp_coupon_;
  struct PendingTemporaryStatExpiry {
    game::skill::TemporaryStatEndWatch ended;
    game::stat::CharacterTemporaryStatFlag flag;
  };
  std::unique_ptr<PendingTemporaryStatExpiry> pending_temporary_stat_expiry_;
  std::chrono::steady_clock::time_point next_regen_heal_;
  game::rune_stone::RuneStoneUse rune_stone_use_;
  // The DotHealHPPerSecond units CP 224 was paid since the stat's start
  struct DotHealPaid {
    std::chrono::steady_clock::time_point start;
    std::chrono::steady_clock::time_point floor;
    int64_t units = 0;
  };
  DotHealPaid dot_heal_paid_;
  // A migrated heal counts from here, the client recounts from its own start
  std::chrono::steady_clock::time_point dot_heal_floor_ =
      std::chrono::steady_clock::now();
  std::vector<SkillCooltime> skill_cooltimes_;
  // The CP 229 skill being applied, whose entries take nBuffTimeR
  int32_t casting_skill_id_ = 0;
  game::skill::SkillValues skill_values_;
  game::skill::HeldAreaDotRequests held_area_dots_;
  std::array<game::combat::FreshMobStatus,
             game::constants::kMaxFreshMobStatuses>
      fresh_mob_statuses_;
  size_t fresh_mob_status_count_ = 0;
  game::skill::ClientCalcDamageValues client_calc_damage_values_;
  // The mob a GuidedBullet marked before its last set or reset, 0 for none
  struct GuidedBulletStep {
    int32_t previous_mob_id = 0;
    std::chrono::steady_clock::time_point changed_at;
    bool moved = false;
  };
  GuidedBulletStep guided_bullet_step_;
  // The scratch slot TakeEarlierAttackCount keeps the base attacker's stats in
  static constexpr size_t kAttackCountReplayState =
      game::constants::kMaxTemporaryReplayVariants;
  // Scratch for the replay's earlier states, made by the first attack using it
  using TemporaryReplayStates =
      std::array<game::combat::TemporaryReplayState,
                 game::constants::kMaxTemporaryReplayVariants + 1>;
  mutable std::unique_ptr<TemporaryReplayStates> temporary_replay_states_;
  // Set while RunSetFieldStatEvents runs its hooks
  bool in_set_field_stat_events_ = false;
  // The kPassiveEffects bits already sent to the owner and the field
  uint8_t passive_effect_flags_ = 0;
  game::skill::SkillEventSubscriptions skill_events_;
  std::vector<game::summoned::Summoned> carried_summoned_;
  game::stat::BasicStat basic_stat_;
  game::stat::ForcedStat forced_stat_;
  bool tutor_hired_ = false;
  game::stat::PassiveSkillData passive_skill_data_;
  // GetPassiveSkillData 0x1492DD0 bSub: the standby Zero form's, else null
  std::unique_ptr<game::stat::PassiveSkillData> zero_sub_passive_skill_data_;
  // Built against the old bonus, then swapped in, so no rebuild allocates
  game::character::SkillLevelBonus skill_level_bonus_scratch_;
  game::stat::AdditionalItemEffect additional_item_effect_;
  game::stat::EquippedSetItems equipped_set_items_;
  // The last real equip's skill level inputs, read by the next level rebuild
  game::skill::RealEquipSkillBonus real_equip_skill_bonus_;
  // The last real equip weapon's PS enchant skill, read by the next PSD rebuild
  game::stat::ApplySkill real_equip_ps_enchant_skill_;
  // The real equip's ignoreDAM lines SetDamaged rolls on a mob hit
  game::combat::DefenseOptions defense_options_;
  // Set while SyncSetItemSkills reruns the stats
  bool syncing_set_item_skills_ = false;
  bool syncing_decent_skills_ = false;
  // The last real equip's Soul Weapon, read by the soul syncs
  game::item::WornSoulWeapon worn_soul_weapon_;
  // The Soul Weapon the gauge was last synced for, unset before the first
  std::optional<int64_t> soul_weapon_sn_;
  bool syncing_soul_skill_ = false;
  bool syncing_soul_weapon_ = false;
  std::chrono::steady_clock::time_point last_weapon_temp_item_option_request_;
  std::chrono::steady_clock::time_point last_soul_effect_request_;
  std::chrono::steady_clock::time_point last_skill_level_log_;
  int32_t last_skill_level_log_skill_ = 0;
  // CUserLocal ctor 0x1505A00 call: when SetFarmPassiveSkill read the farm
  int64_t farm_potential_time_ = 0;
  client::ClientEnvironment client_environment_;
  client::ClientIdentity client_identity_;
  UserState state_ = UserState::kEntering;

  RemoteUserState remote_state_;
  game::field::FollowCharacterState follow_;
  std::chrono::steady_clock::time_point next_follow_request_;
  std::vector<std::pair<uint32_t, uint32_t>> client_options_;
  bool dev_ = false;
  bool can_notify_announced_quest_ = true;
  struct QuestTimer {
    uint16_t quest_id = 0;
    int64_t deadline = 0;
  };
  // Rebuilt from QuestEx timeEnd on the first SendQuestTimers
  std::array<QuestTimer, kMaxQuestTimers> quest_timers_{};
  size_t quest_timer_count_ = 0;
  bool quest_timers_loaded_ = false;
  bool quest_timers_shown_ = false;
  int32_t riding_field_skill_ = 0;
  bool riding_field_mounted_ = false;
  std::vector<std::pair<int32_t, std::string>> text_equip_info_;
  std::optional<StarPlanetRoundInfo> star_planet_round_info_;
  std::optional<game::field::TheSeedRun> the_seed_;
  std::optional<game::item::PendingLottery> pending_lottery_;

  game::field::Field* field_ = nullptr;
  FieldPosition position_;
  uint32_t last_shared_field_ = 0;
  bool character_data_sent_ = false;
  DamageSeeds damage_seeds_{};
  game::combat::DamageReplay damage_replay_;
  game::combat::MobHitReplay mob_hit_replay_;
  game::combat::SummonedDamageReplay summoned_damage_replay_;
  game::combat::ReplayLogLimit damage_notice_;
  std::array<game::combat::ReplayLogLimit, game::combat::kCombatNoticeKinds>
      combat_notices_{};
  std::chrono::steady_clock::time_point last_poison_tick_;
  std::chrono::steady_clock::time_point last_dark_tornado_tick_;
  std::optional<game::familiar::Familiar> familiar_;
  std::optional<game::companion::Companion> companion_;
  std::optional<game::skill_pet::SkillPet> skill_pet_;
  std::optional<game::android::Android> android_;
  game::pet::PetSlots pets_;
  std::chrono::steady_clock::time_point next_pet_update_at_;
  game::anti_macro::AntiMacro anti_macro_;
  // Kills left before an automatic test, drawn when it reaches 0
  int32_t anti_macro_kills_left_ = 0;
  // The pets PlacePets ended, which OnPetsEnteredField tells the client
  std::array<int16_t, game::constants::kPetSlotCount> pet_resends_{};
  size_t pet_resend_count_ = 0;
  uint32_t carried_familiar_id_ = 0;
  std::chrono::steady_clock::time_point last_familiar_register_;
  std::chrono::steady_clock::time_point last_familiar_summon_;
  std::chrono::steady_clock::time_point last_familiar_rename_;
  std::chrono::steady_clock::time_point last_familiar_fatigue_send_;
  uint8_t field_key_ = 0;
  uint32_t map_transfer_key_ = 0;
  // The field a played Effect.wz scene sends the client to, and from when
  struct ReservedTransfer {
    int32_t field_id = 0;
    std::chrono::steady_clock::time_point not_before;
  };
  std::optional<ReservedTransfer> reserved_transfer_;
  DirectionState direction_state_;
  // The engine's on_close clears it, so a held handle is always open
  std::optional<script::ConversationHandle> conversation_;
  uint64_t edit_seq_ = 0;
  uint64_t saved_edit_seq_ = 0;
  uint32_t saves_in_flight_ = 0;
  std::chrono::steady_clock::time_point last_snapshot_at_;
  std::optional<int32_t> active_damage_skin_;
  std::chrono::steady_clock::time_point last_nick_item_change_;
  std::chrono::steady_clock::time_point last_effect_item_change_;
  std::chrono::steady_clock::time_point last_ad_board_open_;
  std::chrono::steady_clock::time_point last_default_wing_change_;
  // The wing the last LP 544 showed, the job's own after a job change
  int32_t announced_default_wing_ = 0;
  std::chrono::steady_clock::time_point last_dress_change_;
  std::chrono::steady_clock::time_point previous_dress_change_;
  std::chrono::steady_clock::time_point last_customize_effect_change_;
  std::chrono::steady_clock::time_point last_character_info_request_;
  std::chrono::steady_clock::time_point last_party_member_search_;
  std::chrono::steady_clock::time_point last_party_search_;
  std::chrono::steady_clock::time_point last_tower_rank_request_;
  std::chrono::steady_clock::time_point hp_recovery_ready_;
  std::chrono::steady_clock::time_point mp_recovery_ready_;
  std::chrono::steady_clock::time_point last_emotion_change_;
  int64_t friend_request_budget_ = game::constants::kFriendRequestBurst;
  std::chrono::steady_clock::time_point friend_request_refilled_;
  std::chrono::steady_clock::time_point last_damage_skin_change_;
  std::chrono::steady_clock::time_point last_transfer_channel_request_;
  std::chrono::steady_clock::time_point last_field_transfer_skill_;
  std::chrono::steady_clock::time_point last_portable_chair_request_;
  // The sit, by its request time, that already sent CP 162
  std::chrono::steady_clock::time_point portable_chair_stat_change_sit_;
  std::chrono::steady_clock::time_point last_stat_change_item_use_;
  std::chrono::steady_clock::time_point last_portal_scroll_use_;
  std::chrono::steady_clock::time_point last_script_item_use_;
  std::chrono::steady_clock::time_point last_change_slot_position_;
  std::chrono::steady_clock::time_point last_arrange_item_;
  std::chrono::steady_clock::time_point last_bag_request_;
  std::chrono::steady_clock::time_point last_consume_item_use_;
  std::chrono::steady_clock::time_point consumables_blocked_until_;
  std::chrono::steady_clock::time_point last_monster_book_request_;
  std::chrono::steady_clock::time_point last_monster_book_mob_info_;
  std::chrono::steady_clock::time_point last_map_transfer_request_;
  std::chrono::steady_clock::time_point last_give_popularity_;
  std::chrono::steady_clock::time_point last_upgrade_request_;
  // Session only state of the enchant window and the hammers
  struct EquipmentEnchantSession {
    std::optional<uint32_t> mini_game_seed;
    int64_t fail_streak_sn = 0;
    int32_t fail_streak = 0;
    struct PendingRoll {
      bool success = false;
    };
    // A hammer roll waiting for the CP 848 or 849 that ends its gauge
    std::optional<PendingRoll> gold_hammer_roll;
    std::optional<PendingRoll> vicious_hammer_roll;
    // A socket creator roll waiting for the CP 170 that ends its gauge
    std::optional<PendingRoll> socket_create_roll;
  };
  EquipmentEnchantSession enchant_session_;
  game::item::ZeroWeaponSession zero_weapon_session_;
  game::chat::ChatHelper chat_helper_;
  // CConfig m_option.bGameOpt_Party, reported by CP 324 after SetField
  bool party_invitable_ = false;
  bool link_skill_request_pending_ = false;
  world::party::PartyMembers party_members_;
  world::guild::GuildMembership guild_membership_;
  WorldNotifier* world_notifier_ = nullptr;
  int64_t pending_guild_commitment_ = 0;
  int64_t last_guild_commitment_report_ = 0;
  std::optional<PassiveSkillInfoUpdate> passive_skill_info_update_;
  game::inventory::ItemSnAllocator* item_sn_allocator_ = nullptr;
  NpcDialog npc_dialog_;
  game::gachapon::GachaponHistory gachapon_history_;
  std::unique_ptr<world::trunk::Trunk> trunk_;
  uint32_t mini_room_sn_ = 0;
  game::mini_room::ShopScanResults shop_scanner_;
  uint32_t mini_room_saves_in_flight_ = 0;
  std::optional<game::mini_room::StoreBankSession> store_bank_;
  int64_t mini_room_request_budget_ = game::constants::kMiniRoomRequestBurst;
  std::chrono::steady_clock::time_point mini_room_request_refilled_;
  std::chrono::steady_clock::time_point last_mini_room_invite_;
  std::optional<std::pair<int16_t, int32_t>> entrusted_shop_permit_;
  uint64_t trunk_load_seq_ = 0;
  TrunkSaveState trunk_save_ = TrunkSaveState::kSaved;
  int64_t trunk_request_budget_ = game::constants::kTrunkRequestBurst;
  std::chrono::steady_clock::time_point trunk_request_refilled_;
  std::chrono::steady_clock::time_point last_trunk_sort_;
  game::reward_box::RewardBox reward_box_;
  game::reward_box::RewardBoxGiver* reward_box_giver_ = nullptr;
  uint32_t selected_npc_object_id_ = 0;
  DeathCountUi death_count_ui_;
  ProfessionState profession_state_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_USER_H_
