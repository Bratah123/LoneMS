#include "user/user.h"

#include <algorithm>
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>

#include "account/account.h"
#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/field/field.h"
#include "game/field/the_seed/the_seed.h"
#include "game/job/job.h"
#include "game/skill/beast_tamer/beast_tamer.h"
#include "game/skill/skill_level.h"
#include "game/stat/stat_bonus.h"
#include "net/client_socket.h"
#include "user/anti_macro/user_anti_macro.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_force_atom.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_android.h"
#include "user/companion/user_companion.h"
#include "user/companion/user_familiars.h"
#include "user/companion/user_pets.h"
#include "user/companion/user_summoned.h"
#include "user/field/user_rune_stone.h"
#include "user/inventory/user_evolving.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/inventory/user_item_use.h"
#include "user/inventory/user_monster_book.h"
#include "user/inventory/user_shop.h"
#include "user/inventory/user_trunk.h"
#include "user/key_mapped/key_mapped_data.h"
#include "user/look/user_look.h"
#include "user/migration/user_migration.h"
#include "user/migration/user_save.h"
#include "user/profession/user_profession.h"
#include "user/quest/user_quests.h"
#include "user/script/user_conversation.h"
#include "user/social/user_friends.h"
#include "user/social/user_guild.h"
#include "user/social/user_mini_room.h"
#include "user/social/user_party.h"
#include "user/star_planet/user_star_planet.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_inner_ability.h"
#include "user/stat/user_stat.h"
#include "util/scope_exit.h"
#include "wz/field_info.h"

namespace lonems::user {

User::User(std::shared_ptr<net::ClientSocket> socket, const uint64_t session,
           account::Account account,
           std::unique_ptr<game::character::CharacterData> character_data,
           KeyMappedData key_mapped, const UserState state)
    : User(std::move(socket), session, std::move(account),
           std::move(character_data), std::move(key_mapped),
           game::stat::TemporaryStats{}, state) {}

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
      state_(state),
      inventory_(std::make_unique<UserInventory>(*this)),
      item_use_(std::make_unique<UserItemUse>(*this)),
      item_upgrade_(std::make_unique<UserItemUpgrade>(*this)),
      trunk_(std::make_unique<UserTrunk>(*this)),
      shop_(std::make_unique<UserShop>(*this)),
      monster_book_(std::make_unique<UserMonsterBook>(*this)),
      evolving_(std::make_unique<UserEvolving>(*this)),
      stat_(std::make_unique<UserStat>(*this)),
      buffs_(std::make_unique<UserBuffs>(*this, std::move(temporary_stats))),
      inner_ability_(std::make_unique<UserInnerAbility>(*this)),
      combat_(std::make_unique<UserCombat>(*this)),
      force_atom_(std::make_unique<UserForceAtom>(*this)),
      skills_(std::make_unique<UserSkills>(*this)),
      pets_(std::make_unique<UserPets>(*this)),
      summoned_(std::make_unique<UserSummoned>(*this)),
      familiars_(std::make_unique<UserFamiliars>(*this)),
      android_(std::make_unique<UserAndroid>(*this)),
      companion_(std::make_unique<UserCompanion>(*this)),
      party_(std::make_unique<UserParty>(*this)),
      guild_(std::make_unique<UserGuild>(*this)),
      friends_(std::make_unique<UserFriends>(*this)),
      mini_room_(std::make_unique<UserMiniRoom>(*this)),
      quests_(std::make_unique<UserQuests>(*this)),
      conversation_(std::make_unique<UserConversation>(*this)),
      look_(std::make_unique<UserLook>(*this)),
      save_(std::make_unique<UserSave>(*this)),
      migration_(std::make_unique<UserMigration>(*this)),
      profession_(std::make_unique<UserProfession>(*this)),
      anti_macro_(std::make_unique<UserAntiMacro>(*this)),
      rune_stone_(std::make_unique<UserRuneStone>(*this)),
      star_planet_(std::make_unique<UserStarPlanet>(*this)) {
  combat_->SeedDamageReplays();
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  save_->mutable_last_snapshot_at() = now;
  if (state_ != UserState::kInCashShop &&
      buffs_->mutable_temporary_stats().HasExpired(now)) {
    skills_->mutable_skill_events().Rebuild(*character_data_,
                                            buffs_->mutable_temporary_stats(),
                                            skills_->mutable_skill_values());
    buffs_->mutable_pending_temporary_stat_expiry() =
        std::make_unique<UserBuffs::PendingTemporaryStatExpiry>(
            game::skill::TemporaryStatEndWatch(
                skills_->mutable_skill_events(),
                buffs_->mutable_temporary_stats()),
            game::stat::CharacterTemporaryStatFlag{});
    buffs_->mutable_pending_temporary_stat_expiry()->flag =
        buffs_->mutable_temporary_stats().ResetExpired(now);
    if (buffs_->mutable_pending_temporary_stat_expiry()->flag.IsEmpty()) {
      buffs_->mutable_pending_temporary_stat_expiry().reset();
    }
  }
  skills_->LoadSkillCooltimes(now);
  const auto& stat = character_data_->character_stat();
  const int32_t original =
      game::skill::GetLinkedRaceEffectSkillForJob(stat.job, stat.sub_job);
  const uint16_t teaching_quest =
      game::skill::GetLinkSkillTeachingQuest(original);
  if (teaching_quest != 0 && character_data_->RemoveQuest(teaching_quest)) {
    MarkDirty();
  }
  // Drop prior quest 7783 records so CUILinkSkill keeps Give enabled
  bool cleared_link_cooldown =
      character_data_->RemoveQuest(game::skill::kChangeLinkTargetQuestId);
  if (character_data_->RemoveQuestComplete(
          game::skill::kChangeLinkTargetQuestId)) {
    cleared_link_cooldown = true;
  }
  if (cleared_link_cooldown) {
    MarkDirty();
  }
  skills_->RefreshOriginalLinkedSkill();
  skills_->GrantNebuliteFusionSkill();
  DropUnusedBeastTamerLayouts();
  // CFuncKeyMappedMan::OnInit 0x8BB230 ends in ApplyBeastTamerLayout 0x8BB1B0
  if (key_mapped_.func_key_mapped_man.beast_tamer_func_key_mapped.allocated()) {
    key_mapped_.func_key_mapped_man.ApplyBeastTamerLayout(std::to_underlying(
        game::skill::GetBeastTamerMode(buffs_->mutable_temporary_stats())));
  }
  if (stat_->AutoAssignBeginnerAp() != 0) {
    MarkDirty();
  }
  stat_->RecalcStats();
  std::ignore = stat_->ClampHpMpToMax();
}

// CFuncKeyMappedMan::OnInit 0x8BB230 reads the 5 layouts for a Beast Tamer
void User::DropUnusedBeastTamerLayouts() {
  if (!game::job::IsBeastTamerJob(character_data_->character_stat().job)) {
    key_mapped_.func_key_mapped_man.beast_tamer_func_key_mapped.Release();
  }
}

void User::OnEnterField(game::field::Field& field, const uint32_t field_id,
                        const FieldPosition& position) {
  combat_->ClearFreshMobStatuses();
  field_ = &field;
  position_ = position;
  AdvanceFieldKey();
  last_shared_field_ = field_id;
  state_ = UserState::kInField;
  combat_->OnEnterField();
  stat_->OnEnterField();
  force_atom_->OnEnterField();
  companion_->OnEnterField();
  android_->OnEnterField();
  star_planet_->OnEnterField(static_cast<int32_t>(field_id));
  inventory_->ScheduleGeneralItemExpiryCheck();
  // The new CUser has no glide
  remote_state_.evan_dragon_glide_riding = 0;
  // CUser::CUser 0x147D67E turns the soul effect on for every new CUser
  remote_state_.soul_effect = true;
  // CUserLocal::Init 0x152E232 drops the board in a personalShop field
  if (field.field_template().personal_shop() != 0) {
    remote_state_.ad_board.clear();
  }

  // CField::Init reruns ValidateStat, and item options depend on the field
  const util::ScopedFlag entering(entering_field_);
  // A first SetField of the session carries the aura, a later one does not
  inner_ability_->RefreshCoreAura(character_data_sent_);
  stat_->RecalcStats(game::stat::StatLayer::kPassiveSkill);
  game::field::OnTheSeedArrival(*this, static_cast<int32_t>(field_id),
                                std::chrono::steady_clock::now());
}

void User::OnLeaveField() {
  combat_->ClearGrenades();
  field_ = nullptr;
  combat_->OnLeaveField();
  buffs_->OnLeaveField();
  // UserLeaveField removes the remote user and its trail with it
  remote_state_.flashfire.reset();
  // The ids belong to this field's mobs, and the client keeps its set
  if (buffs_->temporary_stats().IsSet(
          game::stat::CharacterTemporaryStat::kMobZoneState)) {
    buffs_->SendTemporaryStatReset(buffs_->mutable_temporary_stats().ResetStat(
        game::stat::CharacterTemporaryStat::kMobZoneState));
  }
  remote_state_.field_seat_id = kNoFieldSeat;
  remote_state_.portable_chair_id = 0;
  remote_state_.portable_chair_msg.clear();
  remote_state_.chair_rand_effect = 0;
  conversation_->OnLeaveField();
  trunk_->ReleaseIdleTrunk();
  mini_room_->OnLeaveField();
  skills_->OnLeaveField();
  conversation_->ReleaseDirectionModes();
  stat_->ResetForcedStat();
  // A rune attack never follows the user to another field
  character_data_->set_liberated_rune_skill_id(0);
  rune_stone_->OnLeaveField();
  state_ = UserState::kInTransit;
}

// A new key per SetField, skipping 0. The counter itself is inferred
void User::AdvanceFieldKey() {
  mini_room_->mutable_shop_scanner() = {};
  ++field_key_;
  if (field_key_ == 0) {
    field_key_ = 1;
  }
}

std::unique_ptr<game::character::CharacterData> User::ReleaseCharacterData() {
  if (character_data_ != nullptr) {
    skills_->StoreSkillCooltimes(std::chrono::steady_clock::now());
  }
  return std::move(character_data_);
}

namespace {

constexpr auto kSessionValueRequestInterval = std::chrono::milliseconds(250);

}  // namespace

bool User::SetSessionValue(const std::string_view key,
                           const std::string_view value) {
  if (key.empty() || key.size() > kMaxSessionValueKeyLength ||
      value.size() > kMaxSessionValueLength) {
    return false;
  }
  SessionValueEntry* target = nullptr;
  for (SessionValueEntry& entry : session_values_) {
    if (entry.key_length == key.size() &&
        std::string_view(entry.key.data(), entry.key_length) == key) {
      target = &entry;
      break;
    }
    if (entry.key_length == 0) {
      if (target == nullptr || target->key_length != 0) {
        target = &entry;
      }
    } else if (target == nullptr ||
               (target->key_length != 0 && entry.order < target->order)) {
      target = &entry;
    }
  }
  std::ranges::copy(key, target->key.begin());
  target->key_length = static_cast<uint8_t>(key.size());
  std::ranges::copy(value, target->value.begin());
  target->value_length = static_cast<uint8_t>(value.size());
  target->order = ++session_value_seq_;
  return true;
}

SessionValueText User::TakeSessionValue(const std::string_view key,
                                        const bool reset) {
  SessionValueText result;
  if (key.empty() || key.size() > kMaxSessionValueKeyLength) {
    return result;
  }
  for (SessionValueEntry& entry : session_values_) {
    if (entry.key_length == key.size() &&
        std::string_view(entry.key.data(), entry.key_length) == key) {
      std::ranges::copy(
          std::string_view(entry.value.data(), entry.value_length),
          result.data.begin());
      result.length = entry.value_length;
      if (reset) {
        entry.key_length = 0;
        entry.value_length = 0;
        entry.order = 0;
      }
      return result;
    }
  }
  return result;
}

bool User::TakeSessionValueRequest(
    const std::chrono::steady_clock::time_point now) {
  if (now < next_session_value_request_) {
    return false;
  }
  next_session_value_request_ = now + kSessionValueRequestInterval;
  return true;
}

bool User::dead() const { return character_data_->character_stat().hp <= 0; }

void User::UpdateTheSeed(const std::chrono::steady_clock::time_point now) {
  game::field::UpdateTheSeedClock(*this, now);
}

bool User::IsDoing(const UserActivity activity) const {
  switch (activity) {
    case UserActivity::kConversation:
      return conversation_->handle().has_value();
    case UserActivity::kShop:
      return shop_->open_shop() != nullptr;
    case UserActivity::kTrunk:
      return trunk_->trunk_open();
    case UserActivity::kTrunkMove:
      return trunk_->trunk_move_in_flight();
    case UserActivity::kLinkSkillRequest:
      return skills_->link_skill_request_pending();
    case UserActivity::kMiniRoom:
      return mini_room_->mini_room_sn() != 0;
    case UserActivity::kMiniRoomSave:
      return mini_room_->mini_room_save_in_flight();
    case UserActivity::kRewardBoxClaim:
      return inventory_->reward_box().pending_claim().has_value();
    case UserActivity::kDirectionMode:
      return conversation_->direction_mode();
    case UserActivity::kInGameDirectionMode:
      return conversation_->in_game_direction_mode();
    case UserActivity::kStoreBank:
      return mini_room_->store_bank_state().has_value();
    case UserActivity::kGachapon:
      return shop_->open_gachapon() != nullptr;
  }
  return false;
}

bool User::Busy(const UserActivities blockers) const {
  return std::ranges::any_of(
      kUserActivities, [this, blockers](const UserActivity activity) {
        return blockers.Has(activity) && IsDoing(activity);
      });
}

User::~User() = default;

}  // namespace lonems::user
