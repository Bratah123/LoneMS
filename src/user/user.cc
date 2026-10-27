#include "user/user.h"

#include <algorithm>
#include <array>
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
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "account/account.h"
#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/job.h"
#include "game/character/level.h"
#include "game/character/non_combat_stat.h"
#include "game/constants/level_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/item_use.h"
#include "game/quest/quest_act.h"
#include "game/quest/quest_demand.h"
#include "game/quest/quest_progress.h"
#include "game/shop/shop.h"
#include "net/client_socket.h"
#include "net/packets/field/user_pool_packet.h"
#include "net/packets/shop_dlg/shop_dlg_packet.h"
#include "net/packets/user/quest_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/buy_limit_packet.h"
#include "net/packets/wvs_context/inventory_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/active_look.h"
#include "user/key_mapped/key_mapped_data.h"
#include "util/log.h"
#include "util/time.h"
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
    seed = generator();
  }
  return seeds;
}

namespace cs = game::character::cs;
using game::character::CharacterStat;

// A GMS AP reset never takes a basic stat below 4
constexpr int32_t kMinBasicStat = 4;
// The lowest max HP or MP a character keeps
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
  open_shop_.reset();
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
  if (message && delta > 0) {
    net::packets::message::IncExpMessage shown = *message;
    shown.inc_exp = ClampToInt32(delta);
    socket_->SendPacket(net::packets::message::IncExp(shown));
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
// OnChangeSkillRecordResult 0x16FF570: a quest skill shows its chat log line
constexpr bool kShowSkillChatLog = true;
// CWvsContext::OnIncEXPMessage 0x1705170: quest EXP goes to the chat log
constexpr bool kQuestExpLastHit = true;
// Act.img quest/<n> state: 0 none, 1 started, 2 completed
constexpr int32_t kActQuestStateNone = 0;
constexpr int32_t kActQuestStatePerform = 1;

// The cs:: flag of each QuestActPlan trait_exp entry, in order
constexpr std::array<uint64_t, game::quest::kTraitCount> kTraitFlags = {
    cs::kCharismaExp, cs::kInsightExp, cs::kWillExp,
    cs::kCraftExp,    cs::kSenseExp,   cs::kCharmExp};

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

bool User::IncTraitExp(const uint64_t flag, const int32_t delta) {
  CharacterStat& stat = character_data_->mutable_character_stat();
  int32_t* exp = TraitExp(stat, flag);
  if (exp == nullptr || delta == 0) {
    return false;
  }
  const auto next = static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{*exp} + delta, 0,
                          game::character::kNonCombatStatNextLevel
                              [game::character::kNonCombatStatMaxLevel]));
  if (next == *exp) {
    return false;
  }
  *exp = next;
  MarkDirty();
  SendStatChanged(flag);
  return true;
}

size_t User::available_item_sns() const {
  return item_sn_allocator_ != nullptr ? item_sn_allocator_->available() : 0;
}

std::optional<int64_t> User::PlaceCashItem(
    const game::inventory::InventoryType tab, const int16_t position,
    game::item::ItemSlot item) {
  game::inventory::Inventory& inventory =
      character_data_->mutable_inventory(tab);
  if (position < 1 || std::cmp_greater(position, inventory.slot_count()) ||
      inventory.Find(position) != nullptr || item_sn_allocator_ == nullptr ||
      item_sn_allocator_->available() == 0) {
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

void User::RestoreCashItem(const game::inventory::InventoryType tab,
                           game::inventory::InventoryItem item) {
  character_data_->mutable_inventory(tab).Put(std::move(item));
  MarkDirty();
}

std::optional<int64_t> User::TakeSerialNumber() {
  if (item_sn_allocator_ == nullptr || item_sn_allocator_->available() == 0) {
    return std::nullopt;
  }
  return item_sn_allocator_->Take();
}

void User::ApplyInventoryChange(const game::inventory::InventoryChange& change,
                                const bool excl_request_sent,
                                const game::item::ItemSlot* placed) {
  using game::inventory::InventoryOperationType;
  for (const game::inventory::InventoryOperation& operation :
       change.operations()) {
    game::inventory::Inventory& inventory =
        character_data_->mutable_inventory(operation.tab);
    switch (operation.type) {
      case InventoryOperationType::kAdd: {
        const wz::ItemTemplate* source =
            wz::ItemInfo::Get().GetItem(operation.item_id);
        if (source == nullptr || item_sn_allocator_ == nullptr ||
            item_sn_allocator_->available() == 0) {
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
      case InventoryOperationType::kUpdateQuantity: {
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
        inventory.Remove(operation.position);
        break;
      case InventoryOperationType::kMove: {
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
                       static_cast<int>(operation.type));
        break;
    }
  }
  if (!change.empty()) {
    MarkDirty();
  }
  socket_->SendPacket(net::packets::wvs_context::InventoryOperation(
      change, *character_data_, excl_request_sent));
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

void User::ApplyPickUp(const game::inventory::InventoryChange& change,
                       const game::item::ItemSlot& item) {
  ApplyInventoryChange(change, true, &item);
  const int32_t item_id = game::item::Base(item).item_id;
  if (const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&item)) {
    socket_->SendPacket(
        net::packets::message::DropPickUpBundle(item_id, bundle->number));
  } else {
    socket_->SendPacket(net::packets::message::DropPickUpItem(item_id));
  }
}

bool User::PickUpMoney(const int32_t amount) {
  if (!IncMoney(amount, false)) {
    return false;
  }
  socket_->SendPacket(net::packets::message::DropPickUpMoney(amount));
  ApplyInventoryChange({}, true);
  return true;
}

void User::RefusePickUp(
    const std::optional<net::packets::message::DropPickUpMessageType> message) {
  if (message) {
    socket_->SendPacket(net::packets::message::DropPickUpRefused(*message));
  }
  ApplyInventoryChange({}, true);
}

namespace {

// CWvsContext::SendStatChangeItemUseRequest 0x16ADC50: CanSendExclRequest(200)
constexpr auto kStatChangeItemUseInterval = std::chrono::milliseconds(200);
// CWvsContext::SendChangeSlotPositionRequest 0x16A3360: CanSendExclRequest(500)
constexpr auto kChangeSlotPositionInterval = std::chrono::milliseconds(500);
// KMST FIELDOPT_STATCHANGEITEMCONSUMELIMIT, checked by 0x16ADC50 on CField+860
constexpr uint32_t kFieldOptStatChangeItemConsumeLimit = 0x400;

}  // namespace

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
  if (field_ != nullptr) {
    const wz::FieldTemplate& field_template = field_->field_template();
    if ((static_cast<uint32_t>(field_template.field_limit()) &
         kFieldOptStatChangeItemConsumeLimit) != 0) {
      refuse("field limit");
      return;
    }
    const int32_t cool_time = field_template.consume_item_cool_time();
    if (cool_time > 0 &&
        now - last_consume_item_use_ < std::chrono::seconds(cool_time)) {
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
  const auto change =
      game::inventory::PlanUse(*character_data_, InventoryType::kConsume,
                               position, item_id, 1, util::NowUnixMillis());
  if (!change) {
    refuse("no such item at the position");
    return;
  }
  last_consume_item_use_ = now;
  ApplyInventoryChange(*change, true);
  const game::item::StatChangeHeal heal =
      game::item::ResolveHeal(effect, stat.max_hp, stat.max_mp);
  if (heal.hp > 0) {
    IncHp(heal.hp);
  }
  if (heal.mp > 0) {
    IncMp(heal.mp);
  }
  if (effect.Partial()) {
    util::LogDebug("[Item] {} item {} has effects the server does not apply",
                   character_id_, item_id);
  }
}

void User::OnChangeSlotPositionRequest(
    const game::inventory::ChangeSlotPositionRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (now - last_change_slot_position_ < kChangeSlotPositionInterval) {
    ApplyInventoryChange({}, true);
    return;
  }
  last_change_slot_position_ = now;
  const auto change = game::inventory::PlanMove(*character_data_, request,
                                                util::NowUnixMillis());
  if (!change) {
    util::LogDebug("[Item] {} CP 155 tab {} {} -> {} refused ({})",
                   character_id_, static_cast<int>(request.tab), request.from,
                   request.to, static_cast<int>(change.error()));
    ApplyInventoryChange({}, true);
    return;
  }
  ApplyInventoryChange(*change, true);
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
    field_->user_pool().Broadcast(
        net::packets::user_pool::UserAvatarModified(*this), this);
  }
}

std::optional<game::inventory::InventoryError> User::CanExchangeItems(
    const std::span<const ItemDelta> items) const {
  game::inventory::PlanBuilder builder(*character_data_);
  for (const ItemDelta& item : items) {
    if (item.count > 0) {
      builder.Add(item.item_id, item.count, 0);
    } else if (item.count < 0) {
      builder.Remove(item.item_id, -item.count);
    }
  }
  const auto change = builder.Finish(available_item_sns());
  return change ? std::nullopt : std::optional(change.error());
}

std::optional<game::inventory::InventoryError> User::ExchangeItems(
    const std::span<const ItemDelta> items, const int64_t money,
    const bool show_effect) {
  const CharacterStat& stat = character_data_->character_stat();
  if ((money < 0 && stat.money < -money) ||
      (money > 0 && stat.money > game::constants::kMaxMoney - money)) {
    return game::inventory::InventoryError::kInvalidCount;
  }
  game::inventory::PlanBuilder builder(*character_data_);
  std::array<game::quest::QuestActItemDelta, game::inventory::kMaxPlanRequests>
      shown{};
  size_t shown_count = 0;
  for (const ItemDelta& item : items) {
    if (item.count > 0) {
      builder.Add(item.item_id, item.count, 0);
    } else if (item.count < 0) {
      builder.Remove(item.item_id, -item.count);
    }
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

void User::RefuseQuestAct(const wz::QuestTemplate& quest,
                          const game::quest::QuestActError error,
                          const bool start) {
  using net::packets::quest::QuestResultType;
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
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
  for (size_t i = 0; i < plan.trait_exp.size(); ++i) {
    if (plan.trait_exp[i] != 0) {
      std::ignore = IncTraitExp(kTraitFlags[i], plan.trait_exp[i]);
    }
  }
  if (!plan.skill_records().empty()) {
    for (const game::character::SkillRecord& skill : plan.skill_records()) {
      character_data_->SetSkillRecord(skill);
    }
    MarkDirty();
    socket_->SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
        plan.skill_records(), false, kShowSkillChatLog));
  }
  for (const wz::QuestActSetEx& set : plan.set_ex) {
    if (const std::optional<uint16_t> target = QuestIdOf(set.qr_id)) {
      SetQuestEx(*target, set.key, set.value);
    }
  }
  for (const wz::QuestRecord& other : plan.quests) {
    const std::optional<uint16_t> target = QuestIdOf(other.id);
    if (!target || *target == quest_id) {
      continue;
    }
    if (other.state == kActQuestStateNone) {
      character_data_->RemoveQuest(*target);
      socket_->SendPacket(
          net::packets::quest::QuestRecordMessageNone(*target, false));
    } else if (other.state == kActQuestStatePerform) {
      character_data_->SetQuest(*target, character_data_->GetQuest(*target));
      socket_->SendPacket(net::packets::quest::QuestRecordMessagePerform(
          *target, character_data_->GetQuest(*target)));
    } else {
      character_data_->SetQuestComplete(*target, now);
      socket_->SendPacket(
          net::packets::quest::QuestRecordMessageComplete(*target, now));
    }
    MarkDirty();
  }
  if (start) {
    const std::string value =
        plan.has_info && plan.info_quest == quest_id
            ? std::string(plan.info)
            : game::quest::InitialMobRecord(quest.complete_demand());
    character_data_->RemoveQuestComplete(quest_id);
    character_data_->SetQuest(quest_id, value);
    socket_->SendPacket(net::packets::quest::QuestRecordMessagePerform(
        quest_id, character_data_->GetQuest(quest_id)));
  } else {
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
}

// CQuest::StartQuest 0xBEE7C0 mode 1. Auto start refusals get no notice
QuestActOutcome User::StartQuest(const wz::QuestTemplate& quest,
                                 const QuestRequest& request,
                                 const int64_t now) {
  const game::quest::QuestDemandContext context{
      .character = *character_data_,
      .npc_template_id = request.npc_template_id,
      .field_id = field_ != nullptr ? field_->field_id() : 0,
      .now = now};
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
  auto plan = game::quest::PlanAct({.quest = quest,
                                    .act = quest.start_act(),
                                    .character = *character_data_,
                                    .selection = request.selection,
                                    .random = QuestRandom(),
                                    .sns_available = available_item_sns(),
                                    .now = now});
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
      .now = now};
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
  auto plan = game::quest::PlanAct({.quest = quest,
                                    .act = quest.complete_act(),
                                    .character = *character_data_,
                                    .selection = request.selection,
                                    .random = QuestRandom(),
                                    .sns_available = available_item_sns(),
                                    .now = now});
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
  if (quest.resign_blocked() != 0) {
    socket_->SendPacket(net::packets::quest::QuestRecordMessagePerform(
        quest_id, character_data_->GetQuest(quest_id)));
    return false;
  }
  character_data_->RemoveQuest(quest_id);
  MarkDirty();
  socket_->SendPacket(net::packets::quest::QuestRecordMessageNone(
      quest_id, kKeepQuestComplete));
  return true;
}

void User::SetQuestRecord(const uint16_t quest_id,
                          const std::string_view value) {
  character_data_->RemoveQuestComplete(quest_id);
  character_data_->SetQuest(quest_id, value);
  MarkDirty();
  socket_->SendPacket(net::packets::quest::QuestRecordMessagePerform(
      quest_id, character_data_->GetQuest(quest_id)));
}

void User::OnMobKilled(const int32_t mob_id, const int32_t count) {
  const wz::QuestInfo& quests = wz::QuestInfo::Get();
  for (const uint16_t quest_id :
       game::quest::QuestIndex::Get().QuestsByMob(mob_id)) {
    if (game::quest::GetQuestState(*character_data_, quest_id) !=
        game::quest::QuestState::kPerform) {
      continue;
    }
    const wz::QuestTemplate* quest = quests.GetQuest(quest_id);
    if (quest == nullptr) {
      continue;
    }
    std::optional<std::string> next =
        game::quest::AddMobKill(character_data_->GetQuest(quest_id),
                                quest->complete_demand(), mob_id, count);
    if (!next) {
      continue;
    }
    character_data_->SetQuest(quest_id, *next);
    MarkDirty();
    socket_->SendPacket(net::packets::quest::QuestRecordMessagePerform(
        quest_id, character_data_->GetQuest(quest_id)));
  }
}

// NPC shops (CShopDlg)

bool User::OpenShop(std::shared_ptr<const game::shop::ShopInfo> snapshot,
                    const game::shop::NpcShop& shop,
                    const int32_t npc_template_id,
                    const std::optional<uint32_t> npc_object_id) {
  if (open_shop_ || field_ == nullptr) {
    return false;
  }
  ResetExpiredBuyLimits(shop, npc_template_id, util::NowUnixMillis());
  open_shop_ = OpenShopSession{.snapshot = std::move(snapshot),
                               .shop = &shop,
                               .npc_template_id = npc_template_id,
                               .npc_object_id = npc_object_id};
  socket_->SendPacket(
      net::packets::shop_dlg::OpenShopDlg(shop, npc_template_id));
  return true;
}

std::optional<game::shop::ShopRefusal> User::CheckShopSession() const {
  using game::shop::ShopRefusal;
  using game::shop::ShopResultCode;
  if (open_shop_ && open_shop_->npc_object_id &&
      (field_ == nullptr ||
       field_->npc_pool().Find(*open_shop_->npc_object_id) == nullptr)) {
    return ShopRefusal{.code = ShopResultCode::kSellIncorrectRequest,
                       .value = std::nullopt,
                       .reason = "the npc left the field"};
  }
  return std::nullopt;
}

void User::RefuseShopRequest(const std::string_view mode,
                             const game::shop::ShopRefusal& refusal) {
  util::LogDebug("[Shop] {} {} refused ({}): {}", character_id_, mode,
                 static_cast<int>(refusal.code), refusal.reason);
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
  if (!open_shop_) {
    util::LogDebug("[Shop] {} sent a {} request with no shop open",
                   character_id_, "buy");
    return;
  }
  const OpenShopSession& session = *open_shop_;
  if (const auto refusal = CheckShopSession()) {
    RefuseShopRequest("buy", *refusal);
    return;
  }
  const int64_t now = util::NowUnixMillis();
  auto plan = game::shop::PlanShopBuy(*character_data_, *session.shop,
                                      session.npc_template_id, request,
                                      available_item_sns(), now);
  if (!plan) {
    RefuseShopRequest("buy", plan.error());
    return;
  }
  ApplyInventoryChange(plan->change, false);
  if (plan->money != 0 && !IncMoney(plan->money, false)) {
    util::LogError("[Shop] {} money change {} failed after the buy",
                   character_id_, plan->money);
  }
  if (plan->limit_count) {
    RecordShopBuyLimit(session.npc_template_id, *plan->item, *plan->limit_count,
                       now);
  }
  util::LogDebug("[Item] shop char={} item={} count={} money={} shop={}",
                 character_id_, request.item_id, plan->bought, plan->money,
                 session.shop->shop_id);
  socket_->SendPacket(net::packets::shop_dlg::ShopBuySuccess());
}

void User::ShopSell(const game::shop::ShopSellRequest& request) {
  if (!open_shop_) {
    util::LogDebug("[Shop] {} sent a {} request with no shop open",
                   character_id_, "sell");
    return;
  }
  const OpenShopSession& session = *open_shop_;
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
  if (!open_shop_) {
    util::LogDebug("[Shop] {} sent a {} request with no shop open",
                   character_id_, "recharge");
    return;
  }
  const OpenShopSession& session = *open_shop_;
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

}  // namespace lonems::user
