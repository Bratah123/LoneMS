#include "game/field/encounter/encounter.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/reactor_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_teleport.h"
#include "game/mob/seperate_soul.h"
#include "net/packets/field/field_packet.h"
#include "user/social/user_party.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/find.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

struct Registration {
  int32_t field_id = 0;
  EncounterFactory factory = nullptr;
  std::string_view name;
};

struct Registry {
  std::vector<Registration> entries;
  bool sorted = false;
};

Registry& GetRegistry() {
  static Registry registry;
  return registry;
}

struct DataLoader {
  EncounterDataLoader load = nullptr;
  std::string_view name;
};

std::vector<DataLoader>& GetDataLoaders() {
  static std::vector<DataLoader> loaders;
  return loaders;
}

std::atomic<size_t>& LiveEncounters() {
  static std::atomic<size_t> count = 0;
  return count;
}

[[nodiscard]] mob::MobView ViewOf(const mob::Mob& mob,
                                  const FieldClock::time_point now) {
  return mob::MobView{.object_id = mob.object_id(),
                      .template_id = mob.template_id(),
                      .hp = mob.hp(),
                      .max_hp = mob.max_hp(),
                      .hp_percent = mob.hp_percent(),
                      .x = mob.x(),
                      .y = mob.y(),
                      .controller = mob.controller(),
                      .alive = !mob.dead(),
                      .cast_disabled = mob::IsMobSkillCastDisabled(mob),
                      .facing_left = mob.facing_left(),
                      .skill_pending = mob.skill_state().HasLivePending(now),
                      .forced_attacks_taken = mob.forced_attacks_taken(),
                      .chain_queued = mob.HasQueuedChainStep(),
                      .damage_sharing = mob.IsDamageSharingOpen(now),
                      .attack_shown_until = mob.ReportedAttackShownUntil()};
}

}  // namespace

std::string_view EncounterResultName(const EncounterResult result) {
  return result == EncounterResult::kCleared ? "cleared" : "failed";
}

bool EncounterActionQueue::Push(const EncounterActionBody& action) {
  if (size_ == actions_.size()) {
    ++refused_;
    return false;
  }
  actions_[(head_ + size_) % actions_.size()] = action;
  ++size_;
  return true;
}

std::optional<EncounterActionBody> EncounterActionQueue::Pop() {
  if (size_ == 0) {
    return std::nullopt;
  }
  const EncounterActionBody action = actions_[head_];
  head_ = (head_ + 1) % actions_.size();
  --size_;
  return action;
}

size_t EncounterActionQueue::Clear() {
  const size_t dropped = size_;
  head_ = 0;
  size_ = 0;
  return dropped;
}

size_t EncounterActionQueue::TakeRefused() {
  return std::exchange(refused_, 0);
}

EncounterContext::EncounterContext(FieldInstance& instance,
                                   const FieldClock::time_point now)
    : instance_(&instance), now_(now) {}

util::Rng* EncounterContext::rng() const { return instance_->rng(); }

uint32_t EncounterContext::instance_id() const { return instance_->id(); }

size_t EncounterContext::member_count() const {
  return instance_->members().size();
}

size_t EncounterContext::users_inside() const {
  return instance_->user_count();
}

int32_t EncounterContext::entry_field_id() const {
  return instance_->entry_field_id();
}

std::span<const int32_t> EncounterContext::field_ids() const {
  return instance_->field_ids();
}

bool EncounterContext::IsLivingUserIn(const int32_t field_id,
                                      const uint32_t character_id) const {
  const Field* field = instance_->FindEncounterField(field_id);
  if (field == nullptr) {
    return false;
  }
  const user::User* user = field->user_pool().Find(character_id);
  return user != nullptr && !user->dead();
}

size_t EncounterContext::CountLivingUsers(const int32_t field_id) const {
  const Field* field = instance_->FindEncounterField(field_id);
  if (field == nullptr) {
    return 0;
  }
  return static_cast<size_t>(std::ranges::count_if(
      field->user_pool().users(),
      [](const user::User* user) { return !user->dead(); }));
}

size_t EncounterContext::FindLivingUsers(
    const int32_t field_id, const std::span<EncounterUserView> out) const {
  const Field* field = instance_->FindEncounterField(field_id);
  if (field == nullptr) {
    return 0;
  }
  size_t found = 0;
  for (const user::User* user : field->user_pool().users()) {
    if (found == out.size()) {
      break;
    }
    if (user->dead()) {
      continue;
    }
    out[found++] = EncounterUserView{.character_id = user->character_id(),
                                     .x = user->position().x,
                                     .y = user->position().y};
  }
  return found;
}

size_t EncounterContext::FindUsers(
    const int32_t field_id, const std::span<EncounterUserView> out) const {
  const Field* field = instance_->FindEncounterField(field_id);
  if (field == nullptr) {
    return 0;
  }
  size_t found = 0;
  for (const user::User* user : field->user_pool().users()) {
    if (found == out.size()) {
      break;
    }
    out[found++] = EncounterUserView{.character_id = user->character_id(),
                                     .x = user->position().x,
                                     .y = user->position().y};
  }
  return found;
}

std::optional<int64_t> EncounterContext::Param(
    const std::string_view key) const {
  return instance_->EncounterParam(key);
}

std::optional<int32_t> EncounterContext::seconds_left() const {
  const std::optional<FieldClock::time_point> deadline = instance_->deadline();
  if (!deadline) {
    return std::nullopt;
  }
  const auto left =
      std::chrono::ceil<std::chrono::seconds>(*deadline - now_).count();
  return static_cast<int32_t>(
      std::clamp<int64_t>(left, 0, std::numeric_limits<int32_t>::max()));
}

size_t EncounterContext::CountMobs(const int32_t field_id,
                                   const int32_t template_id) const {
  if (template_id == 0) {
    const Field* field = instance_->FindEncounterField(field_id);
    return field == nullptr ? 0 : field->CountMobs(0);
  }
  return CountMobs(field_id, std::span(&template_id, 1));
}

size_t EncounterContext::CountMobs(
    const int32_t field_id, const std::span<const int32_t> template_ids) const {
  Field* field = instance_->FindEncounterField(field_id);
  if (field == nullptr) {
    return 0;
  }
  return static_cast<size_t>(std::ranges::count_if(
      field->mob_pool().mobs(), [&template_ids](const mob::Mob& mob) {
        return !mob.dead() && !mob::IsSeperateSoulDummy(mob) &&
               std::ranges::contains(template_ids, mob.template_id());
      }));
}

size_t EncounterContext::FindMobs(const int32_t field_id,
                                  const int32_t template_id,
                                  const std::span<ObjectId> out) const {
  Field* field = instance_->FindEncounterField(field_id);
  if (field == nullptr) {
    return 0;
  }
  size_t count = 0;
  for (const mob::Mob& mob : field->mob_pool().mobs()) {
    if (count == out.size()) {
      break;
    }
    if (!mob.dead() && mob.template_id() == template_id) {
      out[count++] = mob.object_id();
    }
  }
  return count;
}

std::optional<ObjectId> EncounterContext::FindMob(
    const int32_t field_id, const int32_t template_id) const {
  std::array<ObjectId, 1> found{};
  if (FindMobs(field_id, template_id, found) == 0) {
    return std::nullopt;
  }
  return found.front();
}

std::optional<mob::MobView> EncounterContext::GetMob(
    const int32_t field_id, const ObjectId mob_id) const {
  Field* field = instance_->FindEncounterField(field_id);
  const mob::Mob* mob =
      field == nullptr ? nullptr : field->mob_pool().Find(mob_id);
  if (mob == nullptr) {
    return std::nullopt;
  }
  return ViewOf(*mob, now_);
}

bool EncounterContext::SpawnMob(const int32_t field_id,
                                const int32_t template_id, const int32_t x,
                                const int32_t y,
                                const mob::MobAppearType appear) {
  return Queue(EncounterSpawnMob{.field_id = field_id,
                                 .template_id = template_id,
                                 .x = x,
                                 .y = y,
                                 .appear = appear});
}

bool EncounterContext::SpawnMob(const int32_t field_id,
                                const int32_t template_id, const int32_t x,
                                const int32_t y,
                                const mob::MobAppearType appear,
                                const int64_t max_hp,
                                const mob::MobSpawnTraits& traits) {
  return Queue(EncounterSpawnMob{.field_id = field_id,
                                 .template_id = template_id,
                                 .x = x,
                                 .y = y,
                                 .appear = appear,
                                 .max_hp = max_hp,
                                 .traits = traits});
}

bool EncounterContext::SpawnMob(const int32_t field_id,
                                const int32_t template_id, const int32_t x,
                                const int32_t y,
                                const mob::MobAppearType appear,
                                const int64_t max_hp,
                                const int32_t appear_option) {
  return Queue(EncounterSpawnMob{.field_id = field_id,
                                 .template_id = template_id,
                                 .x = x,
                                 .y = y,
                                 .appear = appear,
                                 .max_hp = max_hp,
                                 .appear_option = appear_option});
}

bool EncounterContext::SpawnMobWithHp(const int32_t field_id,
                                      const int32_t template_id,
                                      const int32_t x, const int32_t y,
                                      const mob::MobAppearType appear,
                                      const int64_t hp) {
  if (hp <= 0) {
    return false;
  }
  return Queue(EncounterSpawnMob{.field_id = field_id,
                                 .template_id = template_id,
                                 .x = x,
                                 .y = y,
                                 .appear = appear,
                                 .hp = hp});
}

bool EncounterContext::RemoveMob(const int32_t field_id, const ObjectId mob_id,
                                 const mob::MobLeaveType leave) {
  if (mob_id == 0) {
    return false;
  }
  return Queue(EncounterRemoveMobs{.field_id = field_id,
                                   .mob_id = mob_id,
                                   .template_id = 0,
                                   .leave = leave});
}

bool EncounterContext::RemoveMobs(const int32_t field_id,
                                  const int32_t template_id,
                                  const mob::MobLeaveType leave) {
  return Queue(EncounterRemoveMobs{.field_id = field_id,
                                   .mob_id = 0,
                                   .template_id = template_id,
                                   .leave = leave});
}

bool EncounterContext::DamageMob(const int32_t field_id, const ObjectId mob_id,
                                 const int64_t amount,
                                 const uint32_t attacker) {
  if (amount <= 0) {
    return false;
  }
  return Queue(EncounterDamageMob{.field_id = field_id,
                                  .mob_id = mob_id,
                                  .amount = amount,
                                  .attacker = attacker});
}

bool EncounterContext::SignalMob(const int32_t field_id, const ObjectId mob_id,
                                 const int32_t signal, const int64_t value) {
  return RunMobAction(
      field_id, mob_id,
      mob::SignalMobAction{.target = mob_id, .signal = signal, .value = value});
}

bool EncounterContext::RunMobAction(const int32_t field_id,
                                    const ObjectId mob_id,
                                    const mob::MobActionBody& body) {
  return Queue(
      EncounterMobAction{.field_id = field_id, .mob_id = mob_id, .body = body});
}

bool EncounterContext::Clock(const int32_t field_id, const int32_t seconds) {
  return Queue(EncounterClock{.field_id = field_id, .seconds = seconds});
}

bool EncounterContext::DestroyClock(const int32_t field_id) {
  return Queue(EncounterDestroyClock{.field_id = field_id});
}

bool EncounterContext::FieldNotice(
    const int32_t field_id, const EncounterNotice& notice,
    const net::packets::field::ClosingNoticeKind kind, const int32_t minutes) {
  return Queue(EncounterFieldNotice{.field_id = field_id,
                                    .notice = notice,
                                    .kind = kind,
                                    .minutes = minutes});
}

bool EncounterContext::FieldNotice(const int32_t field_id,
                                   const EncounterNotice& notice) {
  return FieldNotice(field_id, notice,
                     net::packets::field::ClosingNoticeKind::kUntilClose, 0);
}

bool EncounterContext::WarpUsers(const uint32_t character_id,
                                 const int32_t field_id, const uint8_t portal,
                                 const bool inside, const bool living_only,
                                 const int32_t from_field_id,
                                 const bool carry_dead) {
  return Queue(EncounterWarp{.character_id = character_id,
                             .field_id = field_id,
                             .portal = portal,
                             .inside = inside,
                             .living_only = living_only,
                             .from_field_id = from_field_id,
                             .carry_dead = carry_dead});
}

bool EncounterContext::SetMobHp(const int32_t field_id, const ObjectId mob_id,
                                const int64_t hp, const uint32_t attacker,
                                const bool reward) {
  return Queue(EncounterSetMobHp{.field_id = field_id,
                                 .mob_id = mob_id,
                                 .hp = hp,
                                 .attacker = attacker,
                                 .reward = reward});
}

bool EncounterContext::FieldEffect(const int32_t field_id,
                                   const EncounterEffect& effect) {
  return Queue(EncounterFieldEffect{.field_id = field_id, .effect = effect});
}

bool EncounterContext::FieldValue(const int32_t field_id,
                                  const uint32_t character_id,
                                  const std::string_view key,
                                  const EncounterFieldValueText& value) {
  if (key.empty()) {
    return false;
  }
  return Queue(EncounterFieldValue{.field_id = field_id,
                                   .character_id = character_id,
                                   .key = key,
                                   .value = value});
}

bool EncounterContext::NpcShow(const int32_t field_id,
                               const int32_t template_id, const bool view,
                               const bool name_tag) {
  return Queue(EncounterNpcShow{.field_id = field_id,
                                .template_id = template_id,
                                .view = view,
                                .name_tag = name_tag});
}

bool EncounterContext::SpawnNpc(const int32_t field_id,
                                const int32_t template_id, const int32_t x,
                                const int32_t y, const bool flip) {
  return Queue(EncounterSpawnNpc{.field_id = field_id,
                                 .template_id = template_id,
                                 .x = x,
                                 .y = y,
                                 .flip = flip});
}

bool EncounterContext::RemoveNpc(const int32_t field_id,
                                 const int32_t template_id) {
  return Queue(
      EncounterRemoveNpc{.field_id = field_id, .template_id = template_id});
}

bool EncounterContext::RefuseTransfer(
    const uint32_t character_id,
    const net::packets::field::TransferFieldReqIgnoredCode code) {
  return Queue(
      EncounterRefuseTransfer{.character_id = character_id, .code = code});
}

bool EncounterContext::ShowTimeLeft(
    const int32_t field_id, const std::optional<EncounterNotice>& notice,
    const net::packets::field::ClosingNoticeKind kind) {
  const std::optional<int32_t> seconds = seconds_left();
  if (!seconds || !Clock(field_id, *seconds)) {
    return false;
  }
  if (!notice) {
    return true;
  }
  constexpr int32_t kSecondsPerMinute = 60;
  return FieldNotice(field_id, *notice, kind,
                     (*seconds + kSecondsPerMinute - 1) / kSecondsPerMinute);
}

bool EncounterContext::ShortenTimeLimit(const std::chrono::seconds limit) {
  return Queue(EncounterShortenTimeLimit{.limit = limit});
}

bool EncounterContext::ReleaseVampDeath(const int32_t field_id) {
  return Queue(EncounterReleaseVampDeath{.field_id = field_id});
}

bool EncounterContext::CreateObtacleAtoms(
    const int32_t field_id,
    const std::span<const net::packets::field::ObtacleAtomInfo> atoms) {
  if (atoms.empty() || atoms.size() > kMaxObstacleAtomsPerPacket) {
    return false;
  }
  EncounterCreateObtacleAtoms action{.field_id = field_id};
  std::ranges::copy(atoms, action.atoms.begin());
  action.count = atoms.size();
  return Queue(action);
}

bool EncounterContext::ClearObtacleAtoms(const int32_t field_id) {
  return Queue(EncounterClearObtacleAtoms{.field_id = field_id});
}

bool EncounterContext::DebuffObjOn(
    const int32_t field_id, const std::span<const EncounterDebuffObj> entries) {
  if (entries.empty() || entries.size() > kMaxDebuffObjs) {
    return false;
  }
  EncounterDebuffObjOn action{.field_id = field_id};
  std::ranges::copy(entries, action.entries.begin());
  action.count = entries.size();
  return Queue(action);
}

bool EncounterContext::DebuffObjOff(const int32_t field_id) {
  return Queue(EncounterDebuffObjOff{.field_id = field_id});
}

bool EncounterContext::SetMobZone(const int32_t field_id, const ObjectId mob_id,
                                  const int32_t zone) {
  return Queue(EncounterSetMobZone{
      .field_id = field_id, .mob_id = mob_id, .zone = zone});
}

bool EncounterContext::ApplyUserDisease(const int32_t field_id,
                                        const uint32_t character_id,
                                        const int32_t skill,
                                        const int32_t level,
                                        const bool ignore_resist,
                                        const bool block_consumables) {
  return Queue(
      EncounterApplyUserDisease{.field_id = field_id,
                                .character_id = character_id,
                                .skill = skill,
                                .level = level,
                                .ignore_resist = ignore_resist,
                                .block_consumables = block_consumables});
}

size_t EncounterContext::FindReactors(
    const int32_t field_id, const int32_t template_id,
    const std::span<EncounterReactorView> out) const {
  const Field* field = instance_->FindEncounterField(field_id);
  if (field == nullptr) {
    return 0;
  }
  size_t found = 0;
  for (const Reactor& reactor : field->reactor_pool().reactors()) {
    if (found >= out.size()) {
      break;
    }
    if (reactor.reactor_template == nullptr ||
        reactor.reactor_template->template_id() != template_id) {
      continue;
    }
    out[found++] = EncounterReactorView{.object_id = reactor.object_id,
                                        .template_id = template_id,
                                        .x = reactor.x,
                                        .y = reactor.y,
                                        .state = reactor.state};
  }
  return found;
}

std::optional<UserPosition> EncounterContext::GetUserPosition(
    const int32_t field_id, const uint32_t character_id) const {
  const Field* field = instance_->FindEncounterField(field_id);
  const user::User* user =
      field == nullptr ? nullptr : field->user_pool().Find(character_id);
  if (user == nullptr) {
    return std::nullopt;
  }
  return UserPosition{.x = user->position().x, .y = user->position().y};
}

std::optional<FieldBounds> EncounterContext::GetFieldBounds(
    const int32_t field_id) const {
  const Field* field = instance_->FindEncounterField(field_id);
  if (field == nullptr || field->field_template().footholds().empty()) {
    return std::nullopt;
  }
  const mob::MobTeleportBounds bounds = field->MobTeleportBoundsOfField();
  return FieldBounds{.left = bounds.left, .right = bounds.right};
}

bool EncounterContext::SetMobController(const int32_t field_id,
                                        const ObjectId mob_id,
                                        const uint32_t character_id,
                                        const std::chrono::milliseconds pin) {
  return Queue(EncounterSetMobController{.field_id = field_id,
                                         .mob_id = mob_id,
                                         .character_id = character_id,
                                         .pin = pin});
}

bool EncounterContext::NpcEnable(const int32_t field_id,
                                 const int32_t template_id,
                                 const bool enabled) {
  return Queue(EncounterNpcEnable{
      .field_id = field_id, .template_id = template_id, .enabled = enabled});
}

bool EncounterContext::DropItem(const int32_t field_id, const int32_t item_id,
                                const int32_t count, const int16_t x,
                                const int16_t y, const uint32_t owner) {
  return Queue(EncounterDropItem{.field_id = field_id,
                                 .item_id = item_id,
                                 .count = count,
                                 .x = x,
                                 .y = y,
                                 .owner = owner});
}

bool EncounterContext::DropReactorReward(const int32_t field_id,
                                         const ObjectId reactor_id) {
  if (reactor_id == 0) {
    return false;
  }
  return Queue(EncounterDropReactorReward{.field_id = field_id,
                                          .reactor_id = reactor_id});
}

bool EncounterContext::ShowMobHpTag(const int32_t field_id,
                                    const ObjectId mob_id) {
  if (mob_id == 0) {
    return false;
  }
  return Queue(EncounterShowMobHpTag{.field_id = field_id, .mob_id = mob_id});
}

bool EncounterContext::CancelUserDisease(const int32_t field_id,
                                         const uint32_t character_id,
                                         const int32_t skill) {
  return Queue(EncounterCancelUserDisease{
      .field_id = field_id, .character_id = character_id, .skill = skill});
}

bool EncounterContext::SetReactorState(const int32_t field_id,
                                       const std::string_view name,
                                       const int32_t state) {
  return Queue(EncounterSetReactorState{
      .field_id = field_id, .name = name, .state = state});
}

bool EncounterContext::CloseEntry() { return Queue(EncounterCloseEntry{}); }

bool EncounterContext::SetOutsideBusy(const bool busy) {
  return Queue(EncounterOutsideBusy{.busy = busy});
}

bool EncounterContext::SetQuestRecord(const int32_t field_id,
                                      const uint32_t character_id,
                                      const uint16_t quest,
                                      const std::string_view value) {
  return Queue(EncounterSetQuestRecord{.field_id = field_id,
                                       .character_id = character_id,
                                       .quest = quest,
                                       .value = value});
}

bool EncounterContext::CreditMobKill(const int32_t field_id,
                                     const int32_t template_id) {
  return Queue(
      EncounterCreditMobKill{.field_id = field_id, .template_id = template_id});
}

bool EncounterContext::BlowWeather(const int32_t field_id,
                                   const int32_t item_id,
                                   const std::string_view text) {
  return Queue(EncounterBlowWeather{
      .field_id = field_id, .item_id = item_id, .text = text});
}

bool EncounterContext::BlowWeather(const int32_t field_id,
                                   const int32_t item_id,
                                   const std::string_view text,
                                   const int32_t duration_ms) {
  return Queue(EncounterBlowWeather{.field_id = field_id,
                                    .item_id = item_id,
                                    .text = text,
                                    .duration_ms = duration_ms});
}

bool EncounterContext::MobNotice(const int32_t field_id,
                                 const std::string_view text) {
  return Queue(EncounterSmartMobNotice{.field_id = field_id, .text = text});
}

bool EncounterContext::ForceMobAttack(const int32_t field_id,
                                      const ObjectId mob_id,
                                      const int32_t attack_index) {
  return Queue(EncounterForceMobAttack{
      .field_id = field_id, .mob_id = mob_id, .attack_index = attack_index});
}

bool EncounterContext::ForcedMobAction(const int32_t field_id,
                                       const ObjectId mob_id) {
  return Queue(
      EncounterForcedMobAction{.field_id = field_id, .mob_id = mob_id});
}

bool EncounterContext::MobSkillAction(const int32_t field_id,
                                      const ObjectId mob_id,
                                      const int32_t skill,
                                      const int32_t level) {
  return Queue(EncounterMobSkillAction{
      .field_id = field_id, .mob_id = mob_id, .skill = skill, .level = level});
}

bool EncounterContext::CreateFallingCatchers(
    const int32_t field_id, const std::string_view effect,
    const std::span<const FallingCatcherPoint> points,
    const FallingCatcherHit hit) {
  if (effect.empty() || points.empty() ||
      points.size() > kMaxFallingCatcherPoints) {
    return false;
  }
  EncounterCreateFallingCatchers action;
  action.field_id = field_id;
  action.effect = effect;
  std::ranges::copy(points, action.points.begin());
  action.count = points.size();
  action.hit = hit;
  return Queue(action);
}

bool EncounterContext::SetMobAttackBlock(const int32_t field_id,
                                         const ObjectId mob_id,
                                         const uint32_t attack_mask) {
  return Queue(EncounterSetMobAttackBlock{
      .field_id = field_id, .mob_id = mob_id, .attack_mask = attack_mask});
}

bool EncounterContext::OpenTimerGauge(const int32_t field_id,
                                      const int32_t total_ms) {
  if (total_ms <= 0) {
    return false;
  }
  return Queue(
      EncounterOpenTimerGauge{.field_id = field_id, .total_ms = total_ms});
}

bool EncounterContext::CloseTimerGauge(const int32_t field_id) {
  return Queue(EncounterCloseTimerGauge{.field_id = field_id});
}

bool EncounterContext::AdjustTimeLimit(const int32_t delta_seconds,
                                       const int32_t cap_seconds) {
  if (delta_seconds == 0) {
    return true;
  }
  return Queue(EncounterAdjustTimeLimit{.delta_seconds = delta_seconds,
                                        .cap_seconds = cap_seconds});
}

bool EncounterContext::ForceUserDeaths(const std::span<const int32_t> field_ids,
                                       const uint8_t effect) {
  if (field_ids.empty() || field_ids.size() > kMaxForcedDeathFields) {
    return false;
  }
  EncounterForceUserDeaths action;
  std::ranges::copy(field_ids, action.field_ids.begin());
  action.count = field_ids.size();
  action.effect = effect;
  return Queue(action);
}

bool EncounterContext::SetObjectState(const int32_t field_id,
                                      const std::string_view name,
                                      const int32_t state) {
  return Queue(EncounterSetObjectState{
      .field_id = field_id, .name = name, .state = state});
}

bool EncounterContext::ForgetObjectStates(const int32_t field_id) {
  return Queue(EncounterForgetObjectStates{.field_id = field_id});
}

bool EncounterContext::BreakDownTimeZoneTimeOut(const int32_t field_id,
                                                const ObjectId mob_id) {
  return Queue(
      EncounterBreakDownTimeZone{.field_id = field_id, .mob_id = mob_id});
}

size_t EncounterContext::FindAffectedAreas(
    const int32_t field_id, const int32_t skill_id,
    const std::span<EncounterAreaView> out) const {
  const Field* field = instance_->FindEncounterField(field_id);
  if (field == nullptr) {
    return 0;
  }
  size_t found = 0;
  for (const AffectedArea& area : field->affected_area_pool().areas()) {
    if (found == out.size()) {
      break;
    }
    if (area.type != AffectedAreaType::kMob || area.skill_id != skill_id) {
      continue;
    }
    out[found++] = EncounterAreaView{
        .id = area.id,
        .owner_id = area.owner_id,
        .skill_id = area.skill_id,
        .level = area.level,
        .left = area.rect.left,
        .top = area.rect.top,
        .right = area.rect.right,
        .bottom = area.rect.bottom,
        .x = area.x,
        .y = area.y,
        .created = area.created,
        .starts = area.created + kAffectedAreaDelayStep * area.start_delay,
        .expires = area.expires};
  }
  return found;
}

std::optional<int64_t> EncounterContext::GetUserMaxHp(
    const int32_t field_id, const uint32_t character_id) const {
  const Field* field = instance_->FindEncounterField(field_id);
  const user::User* user =
      field == nullptr ? nullptr : field->user_pool().Find(character_id);
  if (user == nullptr) {
    return std::nullopt;
  }
  return int64_t{user->stat().basic_stat().mhp};
}

bool EncounterContext::IsPartyLeaderIn(const int32_t field_id,
                                       const uint32_t character_id) const {
  const Field* field = instance_->FindEncounterField(field_id);
  const user::User* user =
      field == nullptr ? nullptr : field->user_pool().Find(character_id);
  return user != nullptr && user->party().party_members().party_id != 0 &&
         user->party().party_members().leader_id == character_id;
}

bool EncounterContext::Broadcast(const int32_t field_id,
                                 const net::OutPacket& packet) {
  return SendTo(field_id, 0, packet);
}

bool EncounterContext::SendTo(const int32_t field_id,
                              const uint32_t character_id,
                              const net::OutPacket& packet) {
  const std::span<const uint8_t> data = packet.data();
  if (data.empty() || data.size() > kMaxEncounterPacketBytes) {
    util::LogWarn(
        "[Instance {}] encounter packet of {} bytes for field {} refused",
        instance_id(), data.size(), field_id);
    return false;
  }
  EncounterPacket action{.field_id = field_id, .character_id = character_id};
  std::ranges::copy(data, action.bytes.begin());
  action.size = static_cast<uint16_t>(data.size());
  return Queue(action);
}

bool EncounterContext::CreateMobArea(const EncounterMobArea& area) {
  return Queue(area);
}

bool EncounterContext::RemoveMobArea(const int32_t field_id,
                                     const ObjectId mob_id,
                                     const int32_t skill) {
  return Queue(EncounterRemoveMobArea{
      .field_id = field_id, .mob_id = mob_id, .skill = skill});
}

bool EncounterContext::ReviveUsers(const int32_t field_id) {
  return Queue(EncounterReviveUsers{.field_id = field_id});
}

bool EncounterContext::End(const EncounterResult result) {
  if (Encounter* encounter = instance_->encounter();
      encounter != nullptr && encounter->running()) {
    encounter->phase_ = EncounterPhase::kEnding;
  }
  return Queue(EncounterEnd{.result = result});
}

bool EncounterContext::Queue(const EncounterActionBody& action) {
  if (!instance_->QueueEncounterAction(action)) {
    util::LogWarn("[Instance {}] an encounter action was refused",
                  instance_->id());
    return false;
  }
  return true;
}

Encounter::Encounter() {
  LiveEncounters().fetch_add(1, std::memory_order_relaxed);
}

Encounter::~Encounter() {
  LiveEncounters().fetch_sub(1, std::memory_order_relaxed);
}

size_t Encounter::LiveCount() {
  return LiveEncounters().load(std::memory_order_relaxed);
}

void Encounter::Wake(EncounterContext& context) {
  wake_at_ = FieldClock::time_point::max();
  OnUpdate(context);
}

void Encounter::WakeAt(const FieldClock::time_point when) {
  wake_at_ = std::min(wake_at_, when);
}

void Encounter::ClearWake() { wake_at_ = FieldClock::time_point::max(); }

void Encounter::FailStart(EncounterContext& context,
                          const std::string_view why) {
  util::LogError("[Instance {}] {}: cannot start, {}", context.instance_id(),
                 name_, why);
  context.End(EncounterResult::kFailed);
}

bool Encounter::ReadParam(EncounterContext& context,
                          const EncounterParamSpec& spec, int64_t& out) {
  const std::optional<int64_t> value = context.Param(spec.key);
  if (!value && !spec.fallback) {
    FailStart(context, std::format("the event lacks the {} param", spec.key));
    return false;
  }
  const int64_t read = value ? *value : *spec.fallback;
  if (read < spec.low || read > spec.high) {
    FailStart(context,
              std::format("the event's {} param is {}, it must be {} to {}",
                          spec.key, read, spec.low, spec.high));
    return false;
  }
  out = read;
  return true;
}

void Encounter::Clear(EncounterContext& context,
                      const std::span<const EncounterLeftover> leftovers,
                      const std::span<const int32_t> clock_fields) const {
  if (!running()) {
    return;
  }
  for (const EncounterLeftover& leftover : leftovers) {
    context.RemoveMobs(leftover.field_id, leftover.template_id, leftover.leave);
  }
  for (size_t index = 0; index < leftovers.size(); ++index) {
    const int32_t field_id = leftovers[index].field_id;
    if (std::ranges::none_of(leftovers.first(index),
                             [field_id](const EncounterLeftover& earlier) {
                               return earlier.field_id == field_id;
                             })) {
      context.ReleaseVampDeath(field_id);
    }
  }
  for (const int32_t field_id : clock_fields) {
    context.DestroyClock(field_id);
  }
  context.End(EncounterResult::kCleared);
}

void RegisterEncounter(const int32_t field_id, const EncounterFactory factory,
                       const std::string_view name) {
  Registry& registry = GetRegistry();
  registry.entries.push_back(
      Registration{.field_id = field_id, .factory = factory, .name = name});
  registry.sorted = false;
}

bool FreezeEncounters() {
  Registry& registry = GetRegistry();
  std::ranges::stable_sort(registry.entries, {}, &Registration::field_id);
  bool ok = true;
  std::vector<Registration> kept;
  kept.reserve(registry.entries.size());
  for (const Registration& entry : registry.entries) {
    if (!kept.empty() && kept.back().field_id == entry.field_id) {
      util::LogError("[Encounter] field {} is registered twice ({} and {})",
                     entry.field_id, kept.back().name, entry.name);
      ok = false;
      continue;
    }
    if (wz::FieldInfo::Get().GetField(entry.field_id) == nullptr) {
      util::LogError("[Encounter] {} registers field {}, which Map.wz lacks",
                     entry.name, entry.field_id);
      ok = false;
      continue;
    }
    kept.push_back(entry);
  }
  registry.entries = std::move(kept);
  registry.sorted = true;
  util::LogInfo("[Encounter] {} encounters registered",
                registry.entries.size());
  return ok;
}

std::unique_ptr<Encounter> CreateEncounter(const int32_t field_id) {
  const Registry& registry = GetRegistry();
  if (!registry.sorted) {
    return nullptr;
  }
  const Registration* found =
      util::FindSorted(registry.entries, field_id, &Registration::field_id);
  if (found == nullptr) {
    return nullptr;
  }
  std::unique_ptr<Encounter> encounter = found->factory();
  if (encounter != nullptr) {
    encounter->name_ = found->name;
  }
  return encounter;
}

void RegisterEncounterData(const EncounterDataLoader loader,
                           const std::string_view name) {
  GetDataLoaders().push_back(DataLoader{.load = loader, .name = name});
}

bool LoadEncounterData(const wz::GameData& data) {
  bool ok = true;
  for (const DataLoader& loader : GetDataLoaders()) {
    if (!loader.load(data)) {
      util::LogError("[Encounter] {} refused its data", loader.name);
      ok = false;
    }
  }
  return ok;
}

}  // namespace lonems::game::field
