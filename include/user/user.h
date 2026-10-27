#ifndef LONEMS_USER_USER_H_
#define LONEMS_USER_USER_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "account/account.h"
#include "client/client_environment.h"
#include "client/client_identity.h"
#include "game/character/character_data.h"
#include "game/chat/chat.h"
#include "game/stat/secondary_stat.h"
#include "net/client_socket.h"
#include "script/conversation.h"
#include "user/active_look.h"
#include "user/key_mapped/key_mapped_data.h"

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::wz {
class QuestTemplate;
}  // namespace lonems::wz

namespace lonems::user {

enum class UserState : uint8_t {
  kEntering,
  kInField,
  kInTransit,
  kMigrated,
  kDetached,
};

struct FieldPosition {
  int16_t x = 0;
  int16_t y = 0;
  uint16_t foothold = 0;
  uint8_t move_action = 0;
};

// CFamiliar_InitFromPacket 0x73C830, one summoned familiar of a remote user
struct RemoteFamiliar {
  int32_t familiar_id = 0;
  int32_t unknown_4 = 0;
  int32_t unknown_8 = 0;
  std::string name;
  int16_t x = 0;
  int16_t y = 0;
  uint8_t move_action = 0;
  uint16_t foothold = 0;
};

// CUserRemote::Init 0x1571810 mini room balloon (CUser+0x8C68)
struct MiniRoomBalloon {
  uint8_t mini_room_type = 0;
  uint32_t mini_room_sn = 0;
  std::string mini_room_title;
  bool is_private = false;
  uint8_t game_kind = 0;
  uint8_t cur_users = 0;
  uint8_t max_users = 0;
  bool game_on = false;
};

// CUserRemote::Init 0x1571810 effect flag byte and the values it gates
struct RemoteEffects {
  bool reincarnation_effect = false;
  bool dragon_effect = false;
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

// CUserRemote::Init 0x1571810 active skill effect started by sub_15675E0
struct ActiveSkillEffect {
  int32_t skill_id = 0;
  int32_t unknown_f79c = 0;
  int32_t unknown_f7a0 = 0;
  int32_t unknown_f7a4 = 0;
  int16_t unknown_f7a8 = 0;
  int16_t unknown_f7ac = 0;
};

// CStage::OnSetField 0xCF6240 sub_1663D00 block at CUser+31472, not named yet
// CUserLocal::UpdatePassiveSkillData 0x152C360, the last CP 530 sent
struct PassiveSkillInfoUpdate {
  uint32_t update_time = 0;
  bool character_potential_psd_lock_free = false;
  bool temporary_stat_psd_lock_free = false;
};

struct UnknownUserState31472 {
  int32_t unknown_31472 = 0;
  uint8_t unknown_31476 = 0;
  uint64_t unknown_31480 = 0;
};

// What other clients draw for this user (CUserRemote::Init 0x1571810)
struct RemoteUserState {
  uint32_t guild_id = 0;
  int32_t name_tag_mark = 0;
  int32_t total_chuc = 0;
  uint32_t driver_id = 0;
  uint32_t passenger_id = 0;
  int32_t unknown_f598 = 0;
  int32_t unknown_f59c = 0;
  std::vector<std::pair<int32_t, int32_t>> unknown_f5a4;
  int32_t carry_item_effect = 0;
  int32_t active_effect_item = 0;
  int32_t bling_monkey_item = 0;
  int32_t default_wing = 0;
  int32_t kaiser_wing = 0;
  int32_t kaiser_tail = 0;
  int32_t completed_set_item_id = 0;
  int16_t field_seat_id = -1;
  int32_t portable_chair_id = 0;
  std::string portable_chair_msg;
  int32_t chair_rand_effect = 0;
  bool gm_effect = false;
  std::vector<RemoteFamiliar> familiars;
  std::optional<MiniRoomBalloon> mini_room;
  std::string ad_board;
  RemoteEffects effects;
  int32_t evan_dragon_glide_riding = 0;
  int32_t kaiser_morph_rotate_hue_extern = 0;
  int32_t kaiser_morph_rotate_hue_innner = 0;
  bool kaiser_morph_primium_black = false;
  bool meister_effect_on = false;
  int32_t making_meister_skill_id = 0;
  bool soul_effect = false;
  std::optional<Flashfire> flashfire;
  std::vector<int32_t> trend_shop_look;
  std::vector<uint32_t> linked_users;
  std::optional<ActiveSkillEffect> active_skill_effect;
  int32_t unknown_bb40 = 0;
};

// CalcDamage::SetSeed takes three seeds from SetField
inline constexpr size_t kDamageSeedCount = 3;
using DamageSeeds = std::array<uint32_t, kDamageSeedCount>;

class User : public std::enable_shared_from_this<User> {
  /*
   * Where all the main gameplayer mutators will reside I.E.
   */
 public:
  User(std::shared_ptr<net::ClientSocket> socket, uint64_t session,
       account::Account account,
       std::unique_ptr<game::character::CharacterData> character_data,
       KeyMappedData key_mapped);

  [[nodiscard]] net::ClientSocket& socket() const { return *socket_; }
  [[nodiscard]] uint64_t session() const { return session_; }
  [[nodiscard]] uint32_t account_id() const { return account_.id(); }
  [[nodiscard]] uint32_t character_id() const { return character_id_; }
  [[nodiscard]] const account::Account& account() const { return account_; }

  [[nodiscard]] UserState state() const { return state_; }
  void set_state(UserState state) { state_ = state; }

  [[nodiscard]] const game::character::CharacterData& character_data() const {
    return *character_data_;
  }
  [[nodiscard]] game::character::CharacterData& mutable_character_data() {
    return *character_data_;
  }
  [[nodiscard]] const KeyMappedData& key_mapped() const { return key_mapped_; }
  [[nodiscard]] KeyMappedData& mutable_key_mapped() { return key_mapped_; }
  [[nodiscard]] const game::stat::SecondaryStat& secondary_stat() const {
    return secondary_stat_;
  }

  [[nodiscard]] const RemoteUserState& remote_state() const {
    return remote_state_;
  }

  [[nodiscard]] const std::vector<std::pair<uint32_t, uint32_t>>&
  client_options() const {
    return client_options_;
  }
  [[nodiscard]] bool dev() const { return dev_; }
  [[nodiscard]] uint32_t old_driver_id() const { return old_driver_id_; }
  [[nodiscard]] bool can_notify_announced_quest() const {
    return can_notify_announced_quest_;
  }
  [[nodiscard]] const std::vector<std::pair<int32_t, std::string>>&
  text_equip_info() const {
    return text_equip_info_;
  }

  [[nodiscard]] const std::optional<UnknownUserState31472>& unknown_31472()
      const {
    return unknown_31472_;
  }

  [[nodiscard]] game::field::Field* field() const { return field_; }
  [[nodiscard]] const FieldPosition& position() const { return position_; }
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
  // CField+840, from SetField. CP 85 / 100 / 244 / 245 send it back
  [[nodiscard]] uint8_t field_key() const { return field_key_; }

  [[nodiscard]] const std::optional<script::ConversationHandle>& conversation()
      const {
    return conversation_;
  }
  void set_conversation(const script::ConversationHandle handle) {
    conversation_ = handle;
  }
  void clear_conversation() { conversation_.reset(); }

  [[nodiscard]] bool dirty() const { return dirty_; }
  void MarkDirty() { dirty_ = true; }

  // CUser::SetActiveNickItem 0x1448B40 for CP 119, kept in QR 7290
  [[nodiscard]] ActiveLookChange SetActiveNickItem(
      int32_t item_id, int32_t position,
      std::chrono::steady_clock::time_point now);
  // CUser::SetActiveDamageSkin 0x140ED60 for CP 120 (CUser+44496)
  [[nodiscard]] ActiveLookChange SetActiveDamageSkin(
      int32_t skin, std::chrono::steady_clock::time_point now);
  [[nodiscard]] int32_t active_damage_skin() const;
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
  [[nodiscard]] game::chat::ChatHelper& mutable_chat_helper() {
    return chat_helper_;
  }
  // CWvsContext::SendEmotionChange 0x16FFA80 gate. True takes the slot
  [[nodiscard]] bool TryEmotionChange(
      std::chrono::steady_clock::time_point now);

  [[nodiscard]] bool party_invitable() const { return party_invitable_; }
  void set_party_invitable(const bool invitable) {
    party_invitable_ = invitable;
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

  void OnMove(const FieldPosition& position) { position_ = position; }

  // The one StatChanged path every CharacterStat mutator ends in
  void SendStatChanged(uint64_t flags);
  // Sets the level, clears EXP and shows a level up. False out of range
  [[nodiscard]] bool SetLevel(uint8_t level);

  // False leaves the character unchanged and sends nothing
  [[nodiscard]] bool IncMoney(int64_t delta, bool show_message);
  // Levels up while the EXP reaches get_next_level_exp. EXP never goes below 0
  [[nodiscard]] bool IncExp(int64_t delta, bool show_message);
  [[nodiscard]] bool IncPop(int32_t delta, bool show_message);
  // HP and MP stop at 0 and at the maximum
  void IncHp(int32_t delta);
  void IncMp(int32_t delta);
  [[nodiscard]] bool IncMaxHp(int32_t delta);
  [[nodiscard]] bool IncMaxMp(int32_t delta);
  [[nodiscard]] bool IncAp(int32_t delta);
  // SP of the current job level (ExtendSP book) or the single SP
  [[nodiscard]] bool IncSp(int32_t delta, bool show_message);
  // flag is one of cs::kStr, kDex, kInt and kLuk
  [[nodiscard]] bool IncBasicStat(uint64_t flag, int32_t delta);
  [[nodiscard]] bool SetJob(int16_t job);
  [[nodiscard]] bool SetSkin(uint8_t skin);
  [[nodiscard]] bool SetFace(int32_t face);
  [[nodiscard]] bool SetHair(int32_t hair);
  // One level gained: AP, SP, max HP and MP from GetLevelUpGain
  [[nodiscard]] uint64_t OnLevelUp();

  // CP 222 / 223 / 225. The first two always answer to unlock the client
  void OnAbilityUpRequest(uint64_t flag);
  void OnAbilityMassUpRequest(
      std::span<const std::pair<uint64_t, int32_t>> ups);
  void OnStatChangeRequest(int32_t hp, int32_t mp, uint8_t option,
                           std::chrono::steady_clock::time_point now);

  // CP 253 start and complete. Both check the demand and answer the client
  void StartQuest(const wz::QuestTemplate& quest, int32_t npc_template_id,
                  int64_t now);
  void CompleteQuest(const wz::QuestTemplate& quest, int32_t npc_template_id,
                     int64_t now);
  void ResignQuest(const wz::QuestTemplate& quest);

  // Moves the character out for a save or a migration ticket
  [[nodiscard]] std::unique_ptr<game::character::CharacterData>
  ReleaseCharacterData();

 private:
  void AdvanceFieldKey();
  void DropUnusedBeastTamerLayouts();

  std::shared_ptr<net::ClientSocket> socket_;
  uint64_t session_;
  uint32_t character_id_;
  account::Account account_;
  std::unique_ptr<game::character::CharacterData> character_data_;
  KeyMappedData key_mapped_;
  game::stat::SecondaryStat secondary_stat_;
  client::ClientEnvironment client_environment_;
  client::ClientIdentity client_identity_;
  UserState state_ = UserState::kEntering;

  RemoteUserState remote_state_;
  std::vector<std::pair<uint32_t, uint32_t>> client_options_;
  bool dev_ = false;
  uint32_t old_driver_id_ = 0;
  bool can_notify_announced_quest_ = true;
  std::vector<std::pair<int32_t, std::string>> text_equip_info_;
  std::optional<UnknownUserState31472> unknown_31472_;

  game::field::Field* field_ = nullptr;
  FieldPosition position_;
  uint32_t last_shared_field_ = 0;
  bool character_data_sent_ = false;
  DamageSeeds damage_seeds_{};
  uint8_t field_key_ = 0;
  std::optional<script::ConversationHandle> conversation_;
  bool dirty_ = false;
  std::optional<int32_t> active_damage_skin_;
  std::chrono::steady_clock::time_point last_nick_item_change_;
  std::chrono::steady_clock::time_point last_customize_effect_change_;
  std::chrono::steady_clock::time_point last_character_info_request_;
  std::chrono::steady_clock::time_point last_party_member_search_;
  std::chrono::steady_clock::time_point last_party_search_;
  std::chrono::steady_clock::time_point hp_recovery_ready_;
  std::chrono::steady_clock::time_point mp_recovery_ready_;
  std::chrono::steady_clock::time_point last_emotion_change_;
  std::chrono::steady_clock::time_point last_damage_skin_change_;
  std::chrono::steady_clock::time_point last_transfer_channel_request_;
  game::chat::ChatHelper chat_helper_;
  // CConfig m_option.bGameOpt_Party, reported by CP 324 after SetField
  bool party_invitable_ = false;
  std::optional<PassiveSkillInfoUpdate> passive_skill_info_update_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_USER_H_
