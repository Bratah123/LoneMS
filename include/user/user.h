#ifndef LONEMS_USER_USER_H_
#define LONEMS_USER_USER_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "account/account.h"
#include "client/client_environment.h"
#include "client/client_identity.h"
#include "game/chat/chat.h"
#include "game/donor/donor.h"
#include "game/field/follow_character.h"
#include "game/field/multi_ride.h"
#include "game/field/the_seed/the_seed.h"
#include "net/client_socket.h"
#include "user/key_mapped/key_mapped_data.h"
#include "user/user_fwd.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::inventory {
struct ItemDelta;
}  // namespace lonems::game::inventory

namespace lonems::game::stat {
class TemporaryStats;
}  // namespace lonems::game::stat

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

enum class UserState : uint8_t {
  kEntering,
  kInField,
  kInTransit,
  kMigrated,
  kDetached,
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

// CUserRemote::Init 0x1571810 effect from CUser::SetKeyDownSkillStart 0x15675E0
struct ActiveSkillEffect {
  int32_t skill_id = 0;
  int32_t skill_level = 0;
  int32_t unknown_f7a0 = 0;
  int32_t action_speed = 0;
  int16_t rect_move_x = 0;
  int16_t rect_move_y = 0;
};

// CWvsContext::SendGetUpFromChairRequest 0x167A600: CP 102 seat when standing
inline constexpr int16_t kNoFieldSeat = -1;
inline constexpr uint32_t kNoUserPoolIndex =
    std::numeric_limits<uint32_t>::max();

inline constexpr size_t kMaxSessionValues = 8;
inline constexpr size_t kMaxSessionValueKeyLength = 32;
inline constexpr size_t kMaxSessionValueLength = 64;

struct SessionValueText {
  std::array<char, kMaxSessionValueLength> data{};
  uint8_t length = 0;

  [[nodiscard]] std::string_view view() const { return {data.data(), length}; }
};

struct SessionValueEntry {
  std::array<char, kMaxSessionValueKeyLength> key{};
  uint8_t key_length = 0;
  std::array<char, kMaxSessionValueLength> value{};
  uint8_t value_length = 0;
  uint64_t order = 0;
};

// What other clients draw for this user (CUserRemote::Init 0x1571810)
struct RemoteUserState {
  int32_t name_tag_mark = 0;
  int32_t total_chuc = 0;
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

using game::inventory::ItemDelta;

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

class User : public std::enable_shared_from_this<User> {
 public:
  User(std::shared_ptr<net::ClientSocket> socket, uint64_t session,
       account::Account account,
       std::unique_ptr<game::character::CharacterData> character_data,
       KeyMappedData key_mapped, UserState state = UserState::kEntering);
  // A migration passes the buffs it carried, so the first stats include them
  User(std::shared_ptr<net::ClientSocket> socket, uint64_t session,
       account::Account account,
       std::unique_ptr<game::character::CharacterData> character_data,
       KeyMappedData key_mapped, game::stat::TemporaryStats temporary_stats,
       UserState state = UserState::kEntering);
  User(const User&) = delete;
  User& operator=(const User&) = delete;
  User(User&&) = delete;
  User& operator=(User&&) = delete;
  ~User();

  void DropUnusedBeastTamerLayouts();
  [[nodiscard]] FieldPosition& mutable_position() { return position_; }
  [[nodiscard]] UserInventory& inventory() { return *inventory_; }
  [[nodiscard]] const UserInventory& inventory() const { return *inventory_; }
  [[nodiscard]] UserItemUse& item_use() { return *item_use_; }
  [[nodiscard]] const UserItemUse& item_use() const { return *item_use_; }
  [[nodiscard]] UserItemUpgrade& item_upgrade() { return *item_upgrade_; }
  [[nodiscard]] const UserItemUpgrade& item_upgrade() const {
    return *item_upgrade_;
  }
  [[nodiscard]] UserTrunk& trunk() { return *trunk_; }
  [[nodiscard]] const UserTrunk& trunk() const { return *trunk_; }
  [[nodiscard]] UserShop& shop() { return *shop_; }
  [[nodiscard]] const UserShop& shop() const { return *shop_; }
  [[nodiscard]] UserMonsterBook& monster_book() { return *monster_book_; }
  [[nodiscard]] const UserMonsterBook& monster_book() const {
    return *monster_book_;
  }
  [[nodiscard]] UserEvolving& evolving() { return *evolving_; }
  [[nodiscard]] const UserEvolving& evolving() const { return *evolving_; }
  [[nodiscard]] UserStat& stat() { return *stat_; }
  [[nodiscard]] const UserStat& stat() const { return *stat_; }
  [[nodiscard]] UserBuffs& buffs() { return *buffs_; }
  [[nodiscard]] const UserBuffs& buffs() const { return *buffs_; }
  [[nodiscard]] UserInnerAbility& inner_ability() { return *inner_ability_; }
  [[nodiscard]] const UserInnerAbility& inner_ability() const {
    return *inner_ability_;
  }
  [[nodiscard]] UserCombat& combat() { return *combat_; }
  [[nodiscard]] const UserCombat& combat() const { return *combat_; }
  [[nodiscard]] UserForceAtom& force_atom() { return *force_atom_; }
  [[nodiscard]] const UserForceAtom& force_atom() const { return *force_atom_; }
  [[nodiscard]] UserSkills& skills() { return *skills_; }
  [[nodiscard]] const UserSkills& skills() const { return *skills_; }
  [[nodiscard]] UserPets& pets() { return *pets_; }
  [[nodiscard]] const UserPets& pets() const { return *pets_; }
  [[nodiscard]] game::donor::Benefits& donor() { return donor_; }
  [[nodiscard]] const game::donor::Benefits& donor() const { return donor_; }
  [[nodiscard]] UserSummoned& summoned() { return *summoned_; }
  [[nodiscard]] const UserSummoned& summoned() const { return *summoned_; }
  [[nodiscard]] UserFamiliars& familiars() { return *familiars_; }
  [[nodiscard]] const UserFamiliars& familiars() const { return *familiars_; }
  [[nodiscard]] UserAndroid& android() { return *android_; }
  [[nodiscard]] const UserAndroid& android() const { return *android_; }
  [[nodiscard]] UserCompanion& companion() { return *companion_; }
  [[nodiscard]] const UserCompanion& companion() const { return *companion_; }
  [[nodiscard]] UserParty& party() { return *party_; }
  [[nodiscard]] const UserParty& party() const { return *party_; }
  [[nodiscard]] UserGuild& guild() { return *guild_; }
  [[nodiscard]] const UserGuild& guild() const { return *guild_; }
  [[nodiscard]] UserFriends& friends() { return *friends_; }
  [[nodiscard]] const UserFriends& friends() const { return *friends_; }
  [[nodiscard]] UserMiniRoom& mini_room() { return *mini_room_; }
  [[nodiscard]] const UserMiniRoom& mini_room() const { return *mini_room_; }
  [[nodiscard]] UserQuests& quests() { return *quests_; }
  [[nodiscard]] const UserQuests& quests() const { return *quests_; }
  [[nodiscard]] UserConversation& conversation() { return *conversation_; }
  [[nodiscard]] const UserConversation& conversation() const {
    return *conversation_;
  }
  [[nodiscard]] UserLook& look() { return *look_; }
  [[nodiscard]] const UserLook& look() const { return *look_; }
  [[nodiscard]] UserSave& save() { return *save_; }
  [[nodiscard]] const UserSave& save() const { return *save_; }
  [[nodiscard]] UserMigration& migration() { return *migration_; }
  [[nodiscard]] const UserMigration& migration() const { return *migration_; }
  [[nodiscard]] UserProfession& profession() { return *profession_; }
  [[nodiscard]] const UserProfession& profession() const {
    return *profession_;
  }
  [[nodiscard]] UserAntiMacro& anti_macro() { return *anti_macro_; }
  [[nodiscard]] const UserAntiMacro& anti_macro() const { return *anti_macro_; }
  [[nodiscard]] UserRuneStone& rune_stone() { return *rune_stone_; }
  [[nodiscard]] const UserRuneStone& rune_stone() const { return *rune_stone_; }
  [[nodiscard]] UserStarPlanet& star_planet() { return *star_planet_; }
  [[nodiscard]] const UserStarPlanet& star_planet() const {
    return *star_planet_;
  }

  [[nodiscard]] net::ClientSocket& socket() const { return *socket_; }
  [[nodiscard]] bool has_socket() const { return socket_ != nullptr; }
  [[nodiscard]] uint64_t session() const { return session_; }
  [[nodiscard]] uint32_t account_id() const { return account_.id(); }
  [[nodiscard]] uint32_t character_id() const { return character_id_; }
  [[nodiscard]] const account::Account& account() const { return account_; }
  [[nodiscard]] account::Account& mutable_account() { return account_; }

  [[nodiscard]] UserState state() const { return state_; }
  void set_state(UserState state) { state_ = state; }
  // Only OnEnterField sets kInField, with the field, and OnLeaveField ends both
  [[nodiscard]] bool in_field() const {
    return state_ == UserState::kInField && field_ != nullptr;
  }

  [[nodiscard]] bool has_character_data() const {
    return character_data_ != nullptr;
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

  [[nodiscard]] const RemoteUserState& remote_state() const {
    return remote_state_;
  }
  [[nodiscard]] RemoteUserState& mutable_remote_state() {
    return remote_state_;
  }

  [[nodiscard]] const game::field::FollowCharacterState& follow() const {
    return follow_;
  }
  void set_follow(game::field::FollowCharacterState state) { follow_ = state; }
  [[nodiscard]] const game::field::MultiRideState& multi_ride() const {
    return multi_ride_;
  }
  [[nodiscard]] game::field::MultiRideState& mutable_multi_ride() {
    return multi_ride_;
  }
  bool TakeFollowRequest(std::chrono::steady_clock::time_point now) {
    if (now < next_follow_request_) {
      return false;
    }
    // CWvsContext::SendFollowCharacterRequest 0x17002E1 gates requests for 1 s
    next_follow_request_ = now + std::chrono::seconds(1);
    return true;
  }
  bool SetSessionValue(std::string_view key, std::string_view value);
  [[nodiscard]] SessionValueText TakeSessionValue(std::string_view key,
                                                  bool reset);
  bool TakeSessionValueRequest(std::chrono::steady_clock::time_point now);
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
  [[nodiscard]] const std::vector<std::pair<int32_t, std::string>>&
  text_equip_info() const {
    return text_equip_info_;
  }

  // Present while a Tower of Oz record is attached to this session
  [[nodiscard]] const std::optional<game::field::TheSeedRun>& the_seed() const {
    return the_seed_;
  }
  [[nodiscard]] std::optional<game::field::TheSeedRun>& mutable_the_seed() {
    return the_seed_;
  }

  [[nodiscard]] game::field::Field* field() const { return field_; }
  [[nodiscard]] uint32_t user_pool_index() const { return user_pool_index_; }
  void set_user_pool_index(uint32_t index) { user_pool_index_ = index; }
  [[nodiscard]] std::optional<std::chrono::steady_clock::time_point>
  field_arrived_at() const {
    return field_arrived_at_;
  }
  void set_field_arrived_at(
      std::optional<std::chrono::steady_clock::time_point> at) {
    field_arrived_at_ = at;
  }
  [[nodiscard]] const FieldPosition& position() const { return position_; }
  [[nodiscard]] uint32_t last_shared_field() const {
    return last_shared_field_;
  }

  [[nodiscard]] bool entering_field() const { return entering_field_; }
  [[nodiscard]] bool character_data_sent() const {
    return character_data_sent_;
  }
  void set_character_data_sent() { character_data_sent_ = true; }
  // CField+840, from SetField. CP 85 / 100 / 244 / 245 send it back
  [[nodiscard]] uint8_t field_key() const { return field_key_; }
  // CWvsContext+0x6948, which only LP 90 OnSetMapTransferKey 0x1663E50 sets
  [[nodiscard]] uint32_t map_transfer_key() const { return map_transfer_key_; }
  [[nodiscard]] bool IsDoing(UserActivity activity) const;
  // True while any of the blockers runs
  [[nodiscard]] bool Busy(UserActivities blockers) const;

  [[nodiscard]] bool dirty() const { return edit_seq_ > saved_edit_seq_; }
  void MarkDirty() { ++edit_seq_; }
  [[nodiscard]] uint64_t edit_seq() const { return edit_seq_; }
  void MarkSaved(const uint64_t seq) {
    saved_edit_seq_ = std::max(saved_edit_seq_, seq);
  }

  [[nodiscard]] std::chrono::steady_clock::time_point
  last_character_info_request() const {
    return last_character_info_request_;
  }
  void set_last_character_info_request(
      const std::chrono::steady_clock::time_point now) {
    last_character_info_request_ = now;
  }
  [[nodiscard]] std::chrono::steady_clock::time_point
  last_blockbuster_request() const {
    return last_blockbuster_request_;
  }
  void set_last_blockbuster_request(
      const std::chrono::steady_clock::time_point now) {
    last_blockbuster_request_ = now;
  }
  [[nodiscard]] game::chat::ChatHelper& mutable_chat_helper() {
    return chat_helper_;
  }
  // Set by the channel the user entered, unset in the cash shop
  void set_world_notifier(WorldNotifier* notifier) {
    world_notifier_ = notifier;
  }
  [[nodiscard]] WorldNotifier* world_notifier() const {
    return world_notifier_;
  }

  // From the ticket the user entered with. A channel change reuses it
  [[nodiscard]] const client::ClientIdentity& client_identity() const {
    return client_identity_;
  }
  void set_client_identity(const client::ClientIdentity& identity) {
    client_identity_ = identity;
  }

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

  void OnMove(const FieldPosition& position) {
    if (follow_.phase == game::field::FollowPhase::kPassenger) {
      return;
    }
    position_ = position;
    if (follow_.phase == game::field::FollowPhase::kDriver) {
      follow_.peer->position_ = game::field::FollowCharacterPosition(*this);
    }
  }
  [[nodiscard]] bool dead() const;
  // The Tower of Oz clock, compared with zero once a second
  void UpdateTheSeed(std::chrono::steady_clock::time_point now);
  // Moves the character out for a save or a migration ticket
  [[nodiscard]] std::unique_ptr<game::character::CharacterData>
  ReleaseCharacterData();

 private:
  void AdvanceFieldKey();

  std::shared_ptr<net::ClientSocket> socket_;
  uint64_t session_;
  uint32_t character_id_;
  account::Account account_;
  std::unique_ptr<game::character::CharacterData> character_data_;
  KeyMappedData key_mapped_;
  // OnEnterField runs before SetField. CP 385 asks for the HP base after it
  bool entering_field_ = false;
  client::ClientEnvironment client_environment_;
  client::ClientIdentity client_identity_;
  UserState state_ = UserState::kEntering;

  RemoteUserState remote_state_;
  game::field::FollowCharacterState follow_;
  std::chrono::steady_clock::time_point next_follow_request_;
  game::field::MultiRideState multi_ride_;
  std::array<SessionValueEntry, kMaxSessionValues> session_values_{};
  uint64_t session_value_seq_ = 0;
  std::chrono::steady_clock::time_point next_session_value_request_;
  std::vector<std::pair<uint32_t, uint32_t>> client_options_;
  bool dev_ = false;
  std::vector<std::pair<int32_t, std::string>> text_equip_info_;
  std::optional<game::field::TheSeedRun> the_seed_;

  game::field::Field* field_ = nullptr;
  uint32_t user_pool_index_ = kNoUserPoolIndex;
  std::optional<std::chrono::steady_clock::time_point> field_arrived_at_;
  FieldPosition position_;
  uint32_t last_shared_field_ = 0;
  bool character_data_sent_ = false;
  uint8_t field_key_ = 0;
  uint32_t map_transfer_key_ = 0;
  uint64_t edit_seq_ = 0;
  uint64_t saved_edit_seq_ = 0;
  std::chrono::steady_clock::time_point last_character_info_request_;
  std::chrono::steady_clock::time_point last_blockbuster_request_;
  game::chat::ChatHelper chat_helper_;
  WorldNotifier* world_notifier_ = nullptr;

  std::unique_ptr<UserInventory> inventory_;
  std::unique_ptr<UserItemUse> item_use_;
  std::unique_ptr<UserItemUpgrade> item_upgrade_;
  std::unique_ptr<UserTrunk> trunk_;
  std::unique_ptr<UserShop> shop_;
  std::unique_ptr<UserMonsterBook> monster_book_;
  std::unique_ptr<UserEvolving> evolving_;
  std::unique_ptr<UserStat> stat_;
  std::unique_ptr<UserBuffs> buffs_;
  std::unique_ptr<UserInnerAbility> inner_ability_;
  std::unique_ptr<UserCombat> combat_;
  std::unique_ptr<UserForceAtom> force_atom_;
  std::unique_ptr<UserSkills> skills_;
  std::unique_ptr<UserPets> pets_;
  game::donor::Benefits donor_;
  std::unique_ptr<UserSummoned> summoned_;
  std::unique_ptr<UserFamiliars> familiars_;
  std::unique_ptr<UserAndroid> android_;
  std::unique_ptr<UserCompanion> companion_;
  std::unique_ptr<UserParty> party_;
  std::unique_ptr<UserGuild> guild_;
  std::unique_ptr<UserFriends> friends_;
  std::unique_ptr<UserMiniRoom> mini_room_;
  std::unique_ptr<UserQuests> quests_;
  std::unique_ptr<UserConversation> conversation_;
  std::unique_ptr<UserLook> look_;
  std::unique_ptr<UserSave> save_;
  std::unique_ptr<UserMigration> migration_;
  std::unique_ptr<UserProfession> profession_;
  std::unique_ptr<UserAntiMacro> anti_macro_;
  std::unique_ptr<UserRuneStone> rune_stone_;
  std::unique_ptr<UserStarPlanet> star_planet_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_USER_H_
