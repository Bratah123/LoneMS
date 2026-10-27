#include "user/user.h"

#include <algorithm>
#include <bit>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "account/account.h"
#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/job.h"
#include "game/character/level.h"
#include "game/constants/level_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item_slot.h"
#include "game/quest/quest_demand.h"
#include "net/client_socket.h"
#include "net/packets/field/user_pool_packet.h"
#include "net/packets/user/quest_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/active_look.h"
#include "user/key_mapped/key_mapped_data.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/game_data.h"
#include "wz/item_info.h"
#include "wz/quest_info.h"
#include "wz/string_info.h"
#include "wz/wz_package.h"

namespace lonems::user {

namespace {

DamageSeeds MakeDamageSeeds() {
  thread_local std::mt19937 generator{std::random_device{}()};
  DamageSeeds seeds{};
  for (uint32_t& seed : seeds) {
    seed = static_cast<uint32_t>(generator());
  }
  return seeds;
}

namespace cs = game::character::cs;
using game::character::CharacterStat;

// Server rule: a GMS AP reset never takes a basic stat below 4
constexpr int32_t kMinBasicStat = 4;
// Server rule: the lowest max HP or MP a character keeps
constexpr int32_t kMinMaxHpMp = 1;
// CWvsContext::SendAbilityUpRequest 0x16DA1F0 stats AP can go into
constexpr uint64_t kAbilityUpFlags =
    cs::kStr | cs::kDex | cs::kInt | cs::kLuk | cs::kMhp | cs::kMmp;
// The client's character skin is Character.wz body 2000 + skin
constexpr int32_t kSkinBodyItemBase = 2000;
// AvatarLook face and hair item ranges (id / 10000 is 2 and 3 to 4)
constexpr int32_t kFaceFirst = 20000;
constexpr int32_t kFaceLast = 29999;
constexpr int32_t kHairFirst = 30000;
constexpr int32_t kHairLast = 49999;

bool CharacterImageExists(const std::string& path) {
  const wz::WzPackage* character_wz =
      wz::GameData::Get().package("Character.wz");
  return character_wz != nullptr && character_wz->root().Resolve(path).valid();
}

int32_t ClampToInt32(const int64_t value) {
  return static_cast<int32_t>(
      std::clamp<int64_t>(value, std::numeric_limits<int32_t>::min(),
                          std::numeric_limits<int32_t>::max()));
}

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

net::packets::wvs_context::StatChangedExtra ExclRequestAnswer() {
  return {.excl_request_sent = true,
          .secondary_stat_changed_point = std::nullopt,
          .battle_recovery_info = std::nullopt};
}

}  // namespace

User::User(std::shared_ptr<net::ClientSocket> socket, const uint64_t session,
           account::Account account,
           std::unique_ptr<game::character::CharacterData> character_data,
           KeyMappedData key_mapped)
    : socket_(std::move(socket)),
      session_(session),
      character_id_(character_data->id()),
      account_(std::move(account)),
      character_data_(std::move(character_data)),
      key_mapped_(std::move(key_mapped)),
      damage_seeds_(MakeDamageSeeds()) {
  DropUnusedBeastTamerLayouts();
}

// CFuncKeyMappedMan::OnInit 0x8BB230 reads the 5 layouts for a Beast Tamer
void User::DropUnusedBeastTamerLayouts() {
  if (!game::character::IsBeastTamerJob(
          character_data_->character_stat().job)) {
    key_mapped_.func_key_mapped_man.beast_tamer_func_key_mapped.Release();
  }
}

void User::OnEnterField(game::field::Field& field, const uint32_t field_id,
                        const FieldPosition& position) {
  field_ = &field;
  position_ = position;
  AdvanceFieldKey();
  last_shared_field_ = field_id;
  state_ = UserState::kInField;
}

void User::OnLeaveField() {
  field_ = nullptr;
  state_ = UserState::kInTransit;
}

// A new key per SetField, skipping 0. The counter itself is inferred
void User::AdvanceFieldKey() {
  ++field_key_;
  if (field_key_ == 0) {
    field_key_ = 1;
  }
}

std::unique_ptr<game::character::CharacterData> User::ReleaseCharacterData() {
  return std::move(character_data_);
}

bool User::IncMoney(const int64_t delta, const bool show_message) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (delta == 0 || delta < -stat.money ||
      delta > game::constants::kMaxMoney - stat.money) {
    return false;
  }
  const int64_t money = stat.money + delta;
  stat.money = money;
  MarkDirty();
  if (show_message) {
    socket_->SendPacket(net::packets::message::IncMoney(ClampToInt32(delta)));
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
  if (gain.sp != 0 &&
      game::character::IncSp(stat, game::character::GetSpBook(stat.job),
                             gain.sp)) {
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
  return flags;
}

bool User::IncExp(const int64_t delta, const bool show_message) {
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
    stat.hp = stat.max_hp;
    stat.mp = stat.max_mp;
    flags |= cs::kHp | cs::kMp;
  }
  MarkDirty();
  if (show_message && delta > 0) {
    socket_->SendPacket(
        net::packets::message::IncExp(net::packets::message::IncExpMessage{
            .is_last_hit = true, .inc_exp = ClampToInt32(delta)}));
  }
  SendStatChanged(flags);
  if (levels > 0) {
    socket_->SendPacket(net::packets::user::UserEffectLocal(
        net::packets::user::UserEffectType::kLevelUp));
    if (field_ != nullptr) {
      field_->user_pool().Broadcast(
          net::packets::user::UserEffectRemote(
              character_id_, net::packets::user::UserEffectType::kLevelUp),
          this);
    }
  }
  return true;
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

void User::IncHp(const int32_t delta) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  const auto hp = static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{stat.hp} + delta, 0, stat.max_hp));
  if (hp == stat.hp) {
    return;
  }
  stat.hp = hp;
  MarkDirty();
  SendStatChanged(cs::kHp);
}

void User::IncMp(const int32_t delta) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  const auto mp = static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{stat.mp} + delta, 0, stat.max_mp));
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
  uint64_t flags = cs::kMhp;
  if (stat.hp > stat.max_hp) {
    stat.hp = stat.max_hp;
    flags |= cs::kHp;
  }
  MarkDirty();
  SendStatChanged(flags);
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
  uint64_t flags = cs::kMmp;
  if (stat.mp > stat.max_mp) {
    stat.mp = stat.max_mp;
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

bool User::SetJob(const int16_t job) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (job == stat.job || job < 0 ||
      wz::StringInfo::Get().jobs().Find(job) == nullptr) {
    return false;
  }
  stat.job = job;
  DropUnusedBeastTamerLayouts();
  uint64_t flags = cs::kJob;
  if (game::character::IsExtendSpJob(job)) {
    flags |= cs::kSp;
  }
  if (game::character::IsNoManaJob(job) && (stat.mp != 0 || stat.max_mp != 0)) {
    stat.mp = 0;
    flags |= cs::kMp;
  }
  MarkDirty();
  SendStatChanged(flags);
  socket_->SendPacket(net::packets::user::UserEffectLocal(
      net::packets::user::UserEffectType::kJobChanged));
  if (field_ != nullptr) {
    field_->user_pool().Broadcast(
        net::packets::user::UserEffectRemote(
            character_id_, net::packets::user::UserEffectType::kJobChanged),
        this);
    field_->user_pool().Broadcast(
        net::packets::user_pool::UserAvatarModified(*this), this);
  }
  return true;
}

bool User::SetSkin(const uint8_t skin) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (skin == stat.skin || !CharacterImageExists(std::format(
                               "{:08}.img", kSkinBodyItemBase + skin))) {
    return false;
  }
  stat.skin = skin;
  MarkDirty();
  SendStatChanged(cs::kSkin);
  if (field_ != nullptr) {
    field_->user_pool().Broadcast(
        net::packets::user_pool::UserAvatarModified(*this), this);
  }
  return true;
}

bool User::SetFace(const int32_t face) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (face == stat.face || face < kFaceFirst || face > kFaceLast ||
      !CharacterImageExists(std::format("Face/{:08}.img", face))) {
    return false;
  }
  stat.face = face;
  MarkDirty();
  SendStatChanged(cs::kFace);
  if (field_ != nullptr) {
    field_->user_pool().Broadcast(
        net::packets::user_pool::UserAvatarModified(*this), this);
  }
  return true;
}

bool User::SetHair(const int32_t hair) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  if (hair == stat.hair || hair < kHairFirst || hair > kHairLast ||
      !CharacterImageExists(std::format("Hair/{:08}.img", hair))) {
    return false;
  }
  stat.hair = hair;
  MarkDirty();
  SendStatChanged(cs::kHair);
  if (field_ != nullptr) {
    field_->user_pool().Broadcast(
        net::packets::user_pool::UserAvatarModified(*this), this);
  }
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
  bool valid = !ups.empty();
  for (const auto& [flag, amount] : ups) {
    if (!valid) {
      break;
    }
    spent += amount;
    if (std::popcount(flag) != 1 || (flag & kAbilityUpFlags) == 0 ||
        amount <= 0 || spent > stat.ap ||
        ((flag & (cs::kMhp | cs::kMmp)) != 0 &&
         !game::character::CanIncMhpOrMmp(stat.job, stat.level))) {
      valid = false;
      break;
    }
    if (int16_t* value = BasicStat(next, flag); value != nullptr) {
      const int32_t raised = *value + amount;
      valid = raised <= game::constants::kMaxBasicStat;
      *value = static_cast<int16_t>(
          std::min<int32_t>(raised, game::constants::kMaxBasicStat));
    } else if (flag == cs::kMhp) {
      const int64_t raised =
          next.max_hp + int64_t{amount} * game::constants::kApMaxHpMpGain;
      valid = raised <= game::constants::kMaxHpMp;
      next.max_hp = ClampToInt32(raised);
    } else {
      const int64_t raised =
          next.max_mp + int64_t{amount} * game::constants::kApMaxHpMpGain;
      valid = raised <= game::constants::kMaxHpMp &&
              !game::character::IsNoManaJob(stat.job);
      next.max_mp = ClampToInt32(raised);
    }
    flags |= flag;
  }
  if (!valid) {
    util::LogWarn("[User] {} AP request refused ({} AP)", character_id_,
                  stat.ap);
    socket_->SendPacket(
        net::packets::wvs_context::StatChanged(stat, 0, ExclRequestAnswer()));
    return;
  }
  next.ap = static_cast<int16_t>(stat.ap - spent);
  stat = next;
  MarkDirty();
  socket_->SendPacket(net::packets::wvs_context::StatChanged(
      stat, flags | cs::kAp, ExclRequestAnswer()));
}

namespace {

// CWvsContext::TryRecovery 0x16848D8: a tick needs 10000 ms of 30 ms updates
constexpr auto kRecoveryInterval = std::chrono::milliseconds(10000);
// Server rule: network jitter may bring a tick this much early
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
        static_cast<int16_t>(
            -static_cast<int16_t>(game::item::BodyPart::kClothes)));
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
  CharacterStat& stat = character_data_->mutable_character_stat();
  const bool sitting =
      option == static_cast<uint8_t>(StatChangeOption::kSitting);
  if (field_ == nullptr || stat.hp <= 0 || (hp > 0) == (mp > 0) ||
      (!sitting &&
       option != static_cast<uint8_t>(StatChangeOption::kStanding))) {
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
  const uint64_t flag = hp > 0 ? cs::kHp : cs::kMp;
  int32_t& current = hp > 0 ? stat.hp : stat.mp;
  const int32_t maximum = hp > 0 ? stat.max_hp : stat.max_mp;
  const auto healed = static_cast<int32_t>(std::clamp<int64_t>(
      int64_t{current} + std::max(hp, mp), 0, std::max(maximum, 0)));
  if (healed == current) {
    return;
  }
  current = healed;
  MarkDirty();
  SendStatChanged(flag);
}

void User::SendStatChanged(const uint64_t flags) {
  socket_->SendPacket(net::packets::wvs_context::StatChanged(
      character_data_->character_stat(), flags,
      net::packets::wvs_context::StatChangedExtra{}));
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
  SendStatChanged(cs::kLev | cs::kExp);
  if (level > old_level && field_ != nullptr) {
    field_->user_pool().Broadcast(
        net::packets::user::UserEffectRemote(
            character_id_, net::packets::user::UserEffectType::kLevelUp),
        this);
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

std::optional<int16_t> NickItemBagPosition(const int32_t position) {
  if (position < kNickItemBagPositionBase) {
    return std::nullopt;
  }
  const int32_t offset = position - kNickItemBagPositionBase;
  const int32_t bag = offset / kNickItemBagPositionStride;
  const int32_t slot = offset % kNickItemBagPositionStride;
  if (std::cmp_greater_equal(bag, game::inventory::kInstallBagCount) ||
      slot >= game::inventory::kBagSlotCount) {
    return std::nullopt;
  }
  return game::inventory::BagItemPosition(static_cast<uint8_t>(bag),
                                          static_cast<int16_t>(slot));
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

bool IsNickItem(const int32_t item_id) {
  return item_id / kItemCategoryDivisor == kNickItemCategory;
}

bool IsCustomizeEffectItem(const int32_t item_id) {
  return item_id / kItemCategoryDivisor == kCustomizeEffectItemCategory;
}

int32_t GetActiveNickItem(const CharacterData& character) {
  return ParseQuestInt(character.GetQuest(kActiveNickItemQuestId));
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
  const std::optional<int16_t> bag_position = NickItemBagPosition(position);
  return bag_position && HoldsItem(character, *bag_position, item_id);
}

bool HasCustomizeEffectItemAt(const CharacterData& character,
                              const int32_t item_id, const int32_t position) {
  return InInstallSlots(character, position) &&
         HoldsItem(character, static_cast<int16_t>(position), item_id);
}

ActiveLookChange User::SetActiveNickItem(
    const int32_t item_id, const int32_t position,
    const std::chrono::steady_clock::time_point now) {
  if (Throttled(last_nick_item_change_, now)) {
    return ActiveLookChange::kThrottled;
  }
  if (item_id != 0 && (!IsNickItem(item_id) ||
                       !HasNickItemAt(*character_data_, item_id, position))) {
    return ActiveLookChange::kRejected;
  }
  if (item_id != 0) {
    last_nick_item_change_ = now;
  }
  if (GetActiveNickItem(*character_data_) == item_id) {
    return ActiveLookChange::kUnchanged;
  }
  character_data_->SetQuest(kActiveNickItemQuestId, std::to_string(item_id));
  MarkDirty();
  return ActiveLookChange::kChanged;
}

ActiveLookChange User::SetActiveDamageSkin(
    const int32_t skin, const std::chrono::steady_clock::time_point now) {
  if (skin != 0 && skin != GetDamageSkin(*character_data_)) {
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
// A quest the server can start has no Act.img value, so its record is empty
constexpr std::string_view kNewQuestRecordValue;

uint16_t NextQuestId(const wz::QuestAct& act) {
  const int32_t next = act.next_quest();
  return next > 0 &&
                 std::cmp_less_equal(next, std::numeric_limits<uint16_t>::max())
             ? static_cast<uint16_t>(next)
             : 0;
}

}  // namespace

// CQuest::StartQuest 0xBEE7C0 mode 1. Auto start refusals get no notice
void User::StartQuest(const wz::QuestTemplate& quest,
                      const int32_t npc_template_id, const int64_t now) {
  const game::quest::QuestDemandContext context{
      .character = *character_data_,
      .npc_template_id = npc_template_id,
      .field_id = field_ != nullptr ? field_->field_id() : 0,
      .now = now};
  if (!game::quest::CheckStartDemand(quest, context) ||
      !game::quest::IsActApplicable(quest.start_act())) {
    if (quest.auto_start() == 0) {
      socket_->SendPacket(
          net::packets::quest::UserQuestResultActFailedUnknown());
    }
    return;
  }
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  character_data_->RemoveQuestComplete(quest_id);
  character_data_->SetQuest(quest_id, kNewQuestRecordValue);
  MarkDirty();
  socket_->SendPacket(net::packets::quest::QuestRecordMessagePerform(
      quest_id, character_data_->GetQuest(quest_id)));
  socket_->SendPacket(net::packets::quest::UserQuestResultActSuccess(
      quest_id, npc_template_id, NextQuestId(quest.start_act()),
      quest.start_navi() != 0));
}

// CQuest::StartQuest 0xBEE7C0 mode 2
void User::CompleteQuest(const wz::QuestTemplate& quest,
                         const int32_t npc_template_id, const int64_t now) {
  const game::quest::QuestDemandContext context{
      .character = *character_data_,
      .npc_template_id = npc_template_id,
      .field_id = field_ != nullptr ? field_->field_id() : 0,
      .now = now};
  if (!game::quest::CheckCompleteDemand(quest, context) ||
      !game::quest::IsActApplicable(quest.complete_act())) {
    if (quest.auto_complete() == 0) {
      socket_->SendPacket(
          net::packets::quest::UserQuestResultActFailedUnknown());
    }
    return;
  }
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  character_data_->SetQuestComplete(quest_id, now);
  MarkDirty();
  const auto completes = character_data_->quest_complete();
  const auto done = std::ranges::find(
      completes, quest_id, &game::character::QuestComplete::quest_id);
  socket_->SendPacket(net::packets::quest::QuestRecordMessageComplete(
      quest_id, done->completed_at));
  socket_->SendPacket(net::packets::quest::UserQuestResultActSuccess(
      quest_id, npc_template_id, NextQuestId(quest.complete_act()),
      kNoNavigationAfterComplete));
}

// CWvsContext::ResignQuest 0x16DB9F0 drops its record. A refusal resends it
void User::ResignQuest(const wz::QuestTemplate& quest) {
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  if (game::quest::GetQuestState(*character_data_, quest_id) !=
      game::quest::QuestState::kPerform) {
    return;
  }
  if (quest.resign_blocked() != 0) {
    socket_->SendPacket(net::packets::quest::QuestRecordMessagePerform(
        quest_id, character_data_->GetQuest(quest_id)));
    return;
  }
  character_data_->RemoveQuest(quest_id);
  MarkDirty();
  socket_->SendPacket(net::packets::quest::QuestRecordMessageNone(
      quest_id, kKeepQuestComplete));
}

}  // namespace lonems::user
