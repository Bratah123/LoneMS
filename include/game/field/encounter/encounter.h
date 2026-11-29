#ifndef LONEMS_GAME_FIELD_ENCOUNTER_ENCOUNTER_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_ENCOUNTER_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <variant>

#include "game/constants/mob/mob_skill_constants.h"
#include "game/field/field_config.h"
#include "game/field/field_state.h"
#include "game/field/object_slots.h"
#include "game/field/pool/falling_catcher_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "net/packet.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/user/user_packet.h"
#include "util/rng.h"

namespace lonems::user {
class User;
}

namespace lonems::wz {
class GameData;
struct Portal;
}  // namespace lonems::wz

namespace lonems::game::field {

using FieldClock = std::chrono::steady_clock;

class Field;
class FieldInstance;
enum class FieldInstanceEndReason : uint8_t;

enum class EncounterResult : uint8_t {
  kCleared,
  kFailed,
};
[[nodiscard]] std::string_view EncounterResultName(EncounterResult result);

enum class EncounterPhase : uint8_t {
  kRunning,
  kEnding,
  kEnded,
};

inline constexpr ObjectId kScriptEncounterSignalSource = 0;

struct UserPosition {
  int16_t x = 0;
  int16_t y = 0;
};

struct EncounterUserView {
  uint32_t character_id = 0;
  int16_t x = 0;
  int16_t y = 0;
};

struct FieldBounds {
  int32_t left = 0;
  int32_t right = 0;
};

struct EncounterMobRef {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
};

using EncounterClosingNoticeBuilder = net::OutPacket (*)(
    net::packets::field::ClosingNoticeKind kind, int32_t minutes);

struct EncounterClosingNotice {
  EncounterClosingNoticeBuilder build = nullptr;
};

struct EncounterTextNotice {
  std::string_view text;
  net::packets::user::ChatLogType type =
      net::packets::user::ChatLogType::kNotice;
};

struct EncounterProgressNotice {
  std::string_view text;
};

using EncounterNotice =
    std::variant<EncounterClosingNotice, EncounterTextNotice,
                 EncounterProgressNotice>;

struct EncounterSpawnMob {
  int32_t field_id = 0;
  int32_t template_id = 0;
  int32_t x = 0;
  int32_t y = 0;
  mob::MobAppearType appear = mob::MobAppearType::kRegen;
  int64_t max_hp = 0;
  mob::MobSpawnTraits traits{};
  int32_t appear_option = 0;
  int64_t hp = 0;
};

struct EncounterRemoveMobs {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
  int32_t template_id = 0;
  mob::MobLeaveType leave = mob::MobLeaveType::kRemove;
};

struct EncounterDamageMob {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
  int64_t amount = 0;
  uint32_t attacker = 0;
};

struct EncounterMobAction {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
  mob::MobActionBody body;
};

struct EncounterClock {
  int32_t field_id = 0;
  int32_t seconds = 0;
};

struct EncounterDestroyClock {
  int32_t field_id = 0;
};

struct EncounterFieldNotice {
  int32_t field_id = 0;
  EncounterNotice notice;
  net::packets::field::ClosingNoticeKind kind =
      net::packets::field::ClosingNoticeKind::kUntilClose;
  int32_t minutes = 0;
};

struct EncounterWarp {
  uint32_t character_id = 0;
  int32_t field_id = 0;
  uint8_t portal = 0;
  bool inside = true;
  bool living_only = false;
  int32_t from_field_id = 0;
  bool carry_dead = false;
};

struct EncounterSetMobHp {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
  int64_t hp = 0;
  uint32_t attacker = 0;
  bool reward = true;
};

struct EncounterTremble {
  bool heavy = false;
  int32_t delay_ms = 0;
  uint16_t force = 0;
};

struct EncounterBgm {
  std::string_view path;
  int32_t start_ms = 0;
  bool keep = false;
};

struct EncounterScreen {
  std::string_view path;
};

struct EncounterSound {
  std::string_view path;
};

struct EncounterBlind {
  net::packets::field::FieldBlind blind;
};

using EncounterEffect =
    std::variant<EncounterTremble, EncounterBgm, EncounterScreen,
                 EncounterSound, EncounterBlind>;

struct EncounterFieldEffect {
  int32_t field_id = 0;
  EncounterEffect effect;
};

using EncounterFieldValueText = std::variant<int64_t, std::string_view>;

struct EncounterFieldValue {
  int32_t field_id = 0;
  uint32_t character_id = 0;
  std::string_view key;
  EncounterFieldValueText value;
};

struct EncounterNpcShow {
  int32_t field_id = 0;
  int32_t template_id = 0;
  bool view = true;
  bool name_tag = true;
};

struct EncounterSpawnNpc {
  int32_t field_id = 0;
  int32_t template_id = 0;
  int32_t x = 0;
  int32_t y = 0;
  bool flip = false;
};

struct EncounterRemoveNpc {
  int32_t field_id = 0;
  int32_t template_id = 0;
};

struct EncounterRefuseTransfer {
  uint32_t character_id = 0;
  net::packets::field::TransferFieldReqIgnoredCode code =
      net::packets::field::TransferFieldReqIgnoredCode::kPortalClosed;
};

struct EncounterShortenTimeLimit {
  std::chrono::seconds limit{};
};

struct EncounterReleaseVampDeath {
  int32_t field_id = 0;
};

struct EncounterCreateObtacleAtoms {
  int32_t field_id = 0;
  std::array<net::packets::field::ObtacleAtomInfo, kMaxObstacleAtomsPerPacket>
      atoms{};
  size_t count = 0;
};

struct EncounterClearObtacleAtoms {
  int32_t field_id = 0;
};

struct EncounterDebuffObj {
  uint32_t key = 0;
  uint32_t data_type = 0;
  std::string_view tag;
  std::string_view effect;
  net::packets::field::DebuffObjKind kind =
      net::packets::field::DebuffObjKind::kPersistent;
  int32_t duration_ms = 0;
};

struct EncounterDebuffObjOn {
  int32_t field_id = 0;
  std::array<EncounterDebuffObj, kMaxDebuffObjs> entries{};
  size_t count = 0;
};

struct EncounterDebuffObjOff {
  int32_t field_id = 0;
};

struct EncounterSetMobZone {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
  int32_t zone = 0;
};

struct EncounterApplyUserDisease {
  int32_t field_id = 0;
  uint32_t character_id = 0;
  int32_t skill = 0;
  int32_t level = 0;
  bool ignore_resist = false;
  bool block_consumables = false;
};

struct EncounterSetMobController {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
  uint32_t character_id = 0;
  std::chrono::milliseconds pin{};
};

struct EncounterNpcEnable {
  int32_t field_id = 0;
  int32_t template_id = 0;
  bool enabled = true;
};

struct EncounterDropItem {
  int32_t field_id = 0;
  int32_t item_id = 0;
  int32_t count = 1;
  int16_t x = 0;
  int16_t y = 0;
  uint32_t owner = 0;
};

struct EncounterDropReactorReward {
  int32_t field_id = 0;
  ObjectId reactor_id = 0;
};

struct EncounterCloseEntry {};

struct EncounterOutsideBusy {
  bool busy = false;
};

struct EncounterShowMobHpTag {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
};

struct EncounterCancelUserDisease {
  int32_t field_id = 0;
  uint32_t character_id = 0;
  int32_t skill = 0;
};

struct EncounterSetReactorState {
  int32_t field_id = 0;
  std::string_view name;
  int32_t state = 0;
};

struct EncounterSetQuestRecord {
  int32_t field_id = 0;
  uint32_t character_id = 0;
  uint16_t quest = 0;
  std::string_view value;
};

struct EncounterCreditMobKill {
  int32_t field_id = 0;
  int32_t template_id = 0;
};

struct EncounterBlowWeather {
  int32_t field_id = 0;
  int32_t item_id = 0;
  std::string_view text;
  int32_t duration_ms = 0;
};

struct EncounterSmartMobNotice {
  int32_t field_id = 0;
  std::string_view text;
};

struct EncounterForceMobAttack {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
  int32_t attack_index = 0;
};

struct EncounterForcedMobAction {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
};

struct EncounterMobSkillAction {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
  int32_t skill = 0;
  int32_t level = 0;
};

struct EncounterCreateFallingCatchers {
  int32_t field_id = 0;
  std::string_view effect;
  std::array<FallingCatcherPoint, kMaxFallingCatcherPoints> points{};
  size_t count = 0;
  FallingCatcherHit hit;
};

struct EncounterSetMobAttackBlock {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
  uint32_t attack_mask = 0;
};

struct EncounterOpenTimerGauge {
  int32_t field_id = 0;
  int32_t total_ms = 0;
};

struct EncounterCloseTimerGauge {
  int32_t field_id = 0;
};

struct EncounterAdjustTimeLimit {
  int32_t delta_seconds = 0;
  int32_t cap_seconds = 0;
};

inline constexpr size_t kMaxForcedDeathFields = 4;

struct EncounterForceUserDeaths {
  std::array<int32_t, kMaxForcedDeathFields> field_ids{};
  size_t count = 0;
  uint8_t effect = 0;
};

struct EncounterSetObjectState {
  int32_t field_id = 0;
  std::string_view name;
  int32_t state = 0;
};

struct EncounterForgetObjectStates {
  int32_t field_id = 0;
};

struct EncounterBreakDownTimeZone {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
};

struct EncounterAreaView {
  ObjectId id = 0;
  uint32_t owner_id = 0;
  int32_t skill_id = 0;
  int32_t level = 0;
  int32_t left = 0;
  int32_t top = 0;
  int32_t right = 0;
  int32_t bottom = 0;
  int16_t x = 0;
  int16_t y = 0;
  FieldClock::time_point created;
  FieldClock::time_point starts;
  FieldClock::time_point expires;
};

struct EncounterEnd {
  EncounterResult result = EncounterResult::kCleared;
};

inline constexpr size_t kMaxEncounterPacketBytes = 512;

struct EncounterPacket {
  int32_t field_id = 0;
  uint32_t character_id = 0;
  std::array<uint8_t, kMaxEncounterPacketBytes> bytes{};
  uint16_t size = 0;
};

struct EncounterMobArea {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
  int32_t skill = 0;
  int32_t level = 0;
  int32_t left = 0;
  int32_t top = 0;
  int32_t right = 0;
  int32_t bottom = 0;
  uint32_t elem_attr = 0;
  uint32_t force = 0;
  int32_t option = 0;
  bool option_flag = false;
  std::chrono::milliseconds duration{};
};

struct EncounterRemoveMobArea {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
  int32_t skill = 0;
};

struct EncounterReviveUsers {
  int32_t field_id = 0;
};

struct EncounterSkillObjectHit {
  int32_t field_id = 0;
  uint32_t character_id = 0;
  int32_t skill = 0;
  int32_t level = 0;
  uint32_t param = 0;
  int16_t x = 0;
  int16_t y = 0;
};

struct EncounterSkillObjectHitResult {
  bool accepted = false;
  int32_t damage_percent = 0;
};

enum class EncounterBanDecision : uint8_t {
  kDefault,
  kRoute,
  kRefuse,
};

struct EncounterBanRoute {
  EncounterBanDecision decision = EncounterBanDecision::kDefault;
  int32_t field_id = 0;
  uint8_t portal = 0;
};

struct EncounterBanRequest {
  int32_t field_id = 0;
  uint32_t character_id = 0;
  int32_t skill = 0;
  int32_t level = 0;
  bool lapidified = false;
};

struct EncounterReactorEvent {
  int32_t field_id = 0;
  int32_t template_id = 0;
  ObjectId object_id = 0;
  std::string_view name;
  uint32_t character_id = 0;
  int32_t old_state = 0;
  int32_t state = 0;
  int16_t x = 0;
  int16_t y = 0;
  bool destroyed = false;
  bool broken = false;
};

struct EncounterReactorView {
  ObjectId object_id = 0;
  int32_t template_id = 0;
  int16_t x = 0;
  int16_t y = 0;
  int32_t state = 0;
};

struct EncounterReactorContact {
  int32_t field_id = 0;
  uint32_t character_id = 0;
  ObjectId reactor_id = 0;
  ObjectId mob_id = 0;
};

struct EncounterDisease {
  int32_t field_id = 0;
  uint32_t character_id = 0;
  ObjectId caster = 0;
  int32_t skill = 0;
  int32_t level = 0;
};

struct EncounterPortalRoute {
  int32_t field_id = 0;
  uint8_t portal = 0;
};

using EncounterActionBody = std::variant<
    EncounterSpawnMob, EncounterRemoveMobs, EncounterDamageMob,
    EncounterMobAction, EncounterClock, EncounterDestroyClock,
    EncounterFieldNotice, EncounterWarp, EncounterShortenTimeLimit,
    EncounterEnd, EncounterSetMobHp, EncounterFieldEffect,
    EncounterRefuseTransfer, EncounterFieldValue, EncounterNpcShow,
    EncounterReleaseVampDeath, EncounterSpawnNpc, EncounterRemoveNpc,
    EncounterCreateObtacleAtoms, EncounterClearObtacleAtoms,
    EncounterDebuffObjOn, EncounterDebuffObjOff, EncounterSetMobZone,
    EncounterApplyUserDisease, EncounterSetMobController, EncounterNpcEnable,
    EncounterDropItem, EncounterCancelUserDisease, EncounterSetReactorState,
    EncounterSetQuestRecord, EncounterBlowWeather, EncounterSmartMobNotice,
    EncounterForceMobAttack, EncounterForcedMobAction, EncounterMobSkillAction,
    EncounterCreateFallingCatchers, EncounterSetMobAttackBlock,
    EncounterOpenTimerGauge, EncounterCloseTimerGauge, EncounterAdjustTimeLimit,
    EncounterForceUserDeaths, EncounterSetObjectState,
    EncounterForgetObjectStates, EncounterBreakDownTimeZone,
    EncounterDropReactorReward, EncounterShowMobHpTag, EncounterCreditMobKill,
    EncounterCloseEntry, EncounterOutsideBusy, EncounterPacket,
    EncounterMobArea, EncounterRemoveMobArea, EncounterReviveUsers>;

struct EncounterLeftover {
  int32_t field_id = 0;
  int32_t template_id = 0;
  mob::MobLeaveType leave = mob::MobLeaveType::kDie;
};

class EncounterActionQueue {
 public:
  bool Push(const EncounterActionBody& action);
  [[nodiscard]] std::optional<EncounterActionBody> Pop();
  [[nodiscard]] bool empty() const { return size_ == 0; }
  size_t Clear();
  [[nodiscard]] size_t TakeRefused();

 private:
  std::array<EncounterActionBody, constants::kMaxQueuedEncounterActions>
      actions_{};
  size_t head_ = 0;
  size_t size_ = 0;
  size_t refused_ = 0;
};

class EncounterContext {
 public:
  EncounterContext(FieldInstance& instance, FieldClock::time_point now);

  [[nodiscard]] FieldClock::time_point now() const { return now_; }
  [[nodiscard]] FieldInstance& instance() const { return *instance_; }
  [[nodiscard]] util::Rng* rng() const;
  [[nodiscard]] uint32_t instance_id() const;
  [[nodiscard]] size_t member_count() const;
  [[nodiscard]] size_t users_inside() const;
  [[nodiscard]] int32_t entry_field_id() const;
  [[nodiscard]] std::span<const int32_t> field_ids() const;
  [[nodiscard]] bool IsLivingUserIn(int32_t field_id,
                                    uint32_t character_id) const;
  [[nodiscard]] size_t CountLivingUsers(int32_t field_id) const;
  [[nodiscard]] size_t FindLivingUsers(int32_t field_id,
                                       std::span<EncounterUserView> out) const;
  [[nodiscard]] size_t FindUsers(int32_t field_id,
                                 std::span<EncounterUserView> out) const;
  [[nodiscard]] std::optional<int32_t> seconds_left() const;
  [[nodiscard]] std::optional<int64_t> Param(std::string_view key) const;
  [[nodiscard]] size_t CountMobs(int32_t field_id, int32_t template_id) const;
  [[nodiscard]] size_t CountMobs(int32_t field_id,
                                 std::span<const int32_t> template_ids) const;
  [[nodiscard]] size_t FindMobs(int32_t field_id, int32_t template_id,
                                std::span<ObjectId> out) const;
  [[nodiscard]] std::optional<ObjectId> FindMob(int32_t field_id,
                                                int32_t template_id) const;
  [[nodiscard]] std::optional<mob::MobView> GetMob(int32_t field_id,
                                                   ObjectId mob_id) const;
  [[nodiscard]] size_t FindReactors(int32_t field_id, int32_t template_id,
                                    std::span<EncounterReactorView> out) const;
  [[nodiscard]] std::optional<UserPosition> GetUserPosition(
      int32_t field_id, uint32_t character_id) const;
  [[nodiscard]] std::optional<FieldBounds> GetFieldBounds(
      int32_t field_id) const;

  bool SpawnMob(int32_t field_id, int32_t template_id, int32_t x, int32_t y,
                mob::MobAppearType appear);
  bool SpawnMob(int32_t field_id, int32_t template_id, int32_t x, int32_t y,
                mob::MobAppearType appear, int64_t max_hp,
                const mob::MobSpawnTraits& traits = {});
  bool SpawnMob(int32_t field_id, int32_t template_id, int32_t x, int32_t y,
                mob::MobAppearType appear, int64_t max_hp,
                int32_t appear_option);
  bool SpawnMobWithHp(int32_t field_id, int32_t template_id, int32_t x,
                      int32_t y, mob::MobAppearType appear, int64_t hp);
  bool RemoveMob(int32_t field_id, ObjectId mob_id, mob::MobLeaveType leave);
  bool RemoveMobs(int32_t field_id, int32_t template_id,
                  mob::MobLeaveType leave);
  bool DamageMob(int32_t field_id, ObjectId mob_id, int64_t amount,
                 uint32_t attacker);
  bool SignalMob(int32_t field_id, ObjectId mob_id, int32_t signal,
                 int64_t value);
  bool RunMobAction(int32_t field_id, ObjectId mob_id,
                    const mob::MobActionBody& body);
  bool Clock(int32_t field_id, int32_t seconds);
  bool DestroyClock(int32_t field_id);
  bool FieldNotice(int32_t field_id, const EncounterNotice& notice,
                   net::packets::field::ClosingNoticeKind kind,
                   int32_t minutes);
  bool FieldNotice(int32_t field_id, const EncounterNotice& notice);
  bool WarpUsers(uint32_t character_id, int32_t field_id, uint8_t portal,
                 bool inside, bool living_only = false,
                 int32_t from_field_id = 0, bool carry_dead = false);
  bool SetMobHp(int32_t field_id, ObjectId mob_id, int64_t hp,
                uint32_t attacker, bool reward = true);
  bool FieldEffect(int32_t field_id, const EncounterEffect& effect);
  bool FieldValue(int32_t field_id, uint32_t character_id, std::string_view key,
                  const EncounterFieldValueText& value);
  bool NpcShow(int32_t field_id, int32_t template_id, bool view,
               bool name_tag = true);
  bool SpawnNpc(int32_t field_id, int32_t template_id, int32_t x, int32_t y,
                bool flip = false);
  bool RemoveNpc(int32_t field_id, int32_t template_id);
  bool RefuseTransfer(uint32_t character_id,
                      net::packets::field::TransferFieldReqIgnoredCode code);
  bool ShowTimeLeft(int32_t field_id,
                    const std::optional<EncounterNotice>& notice,
                    net::packets::field::ClosingNoticeKind kind =
                        net::packets::field::ClosingNoticeKind::kUntilClose);
  bool ShortenTimeLimit(std::chrono::seconds limit);
  bool ReleaseVampDeath(int32_t field_id);
  bool CreateObtacleAtoms(
      int32_t field_id,
      std::span<const net::packets::field::ObtacleAtomInfo> atoms);
  bool ClearObtacleAtoms(int32_t field_id);
  bool DebuffObjOn(int32_t field_id,
                   std::span<const EncounterDebuffObj> entries);
  bool DebuffObjOff(int32_t field_id);
  bool SetMobZone(int32_t field_id, ObjectId mob_id, int32_t zone);
  bool ApplyUserDisease(int32_t field_id, uint32_t character_id, int32_t skill,
                        int32_t level, bool ignore_resist,
                        bool block_consumables);
  bool SetMobController(int32_t field_id, ObjectId mob_id,
                        uint32_t character_id, std::chrono::milliseconds pin);
  bool NpcEnable(int32_t field_id, int32_t template_id, bool enabled);
  bool DropItem(int32_t field_id, int32_t item_id, int32_t count, int16_t x,
                int16_t y, uint32_t owner);
  bool DropReactorReward(int32_t field_id, ObjectId reactor_id);
  bool ShowMobHpTag(int32_t field_id, ObjectId mob_id);
  bool CancelUserDisease(int32_t field_id, uint32_t character_id,
                         int32_t skill);
  bool SetReactorState(int32_t field_id, std::string_view name, int32_t state);
  bool SetQuestRecord(int32_t field_id, uint32_t character_id, uint16_t quest,
                      std::string_view value);
  bool CreditMobKill(int32_t field_id, int32_t template_id);
  bool CloseEntry();
  bool SetOutsideBusy(bool busy);
  bool BlowWeather(int32_t field_id, int32_t item_id, std::string_view text);
  bool BlowWeather(int32_t field_id, int32_t item_id, std::string_view text,
                   int32_t duration_ms);
  bool MobNotice(int32_t field_id, std::string_view text);
  bool ForceMobAttack(int32_t field_id, ObjectId mob_id, int32_t attack_index);
  bool ForcedMobAction(int32_t field_id, ObjectId mob_id);
  bool MobSkillAction(int32_t field_id, ObjectId mob_id, int32_t skill,
                      int32_t level);
  bool CreateFallingCatchers(int32_t field_id, std::string_view effect,
                             std::span<const FallingCatcherPoint> points,
                             FallingCatcherHit hit);
  bool SetMobAttackBlock(int32_t field_id, ObjectId mob_id,
                         uint32_t attack_mask);
  bool OpenTimerGauge(int32_t field_id, int32_t total_ms);
  bool CloseTimerGauge(int32_t field_id);
  bool AdjustTimeLimit(int32_t delta_seconds, int32_t cap_seconds);
  bool ForceUserDeaths(std::span<const int32_t> field_ids, uint8_t effect);
  bool SetObjectState(int32_t field_id, std::string_view name, int32_t state);
  bool ForgetObjectStates(int32_t field_id);
  bool BreakDownTimeZoneTimeOut(int32_t field_id, ObjectId mob_id);
  [[nodiscard]] size_t FindAffectedAreas(
      int32_t field_id, int32_t skill_id,
      std::span<EncounterAreaView> out) const;
  [[nodiscard]] std::optional<int64_t> GetUserMaxHp(
      int32_t field_id, uint32_t character_id) const;
  [[nodiscard]] bool IsPartyLeaderIn(int32_t field_id,
                                     uint32_t character_id) const;
  bool Broadcast(int32_t field_id, const net::OutPacket& packet);
  bool SendTo(int32_t field_id, uint32_t character_id,
              const net::OutPacket& packet);
  bool CreateMobArea(const EncounterMobArea& area);
  bool RemoveMobArea(int32_t field_id, ObjectId mob_id, int32_t skill);
  bool ReviveUsers(int32_t field_id);
  bool End(EncounterResult result);

 private:
  bool Queue(const EncounterActionBody& action);

  FieldInstance* instance_;
  FieldClock::time_point now_;
};

// An event param an encounter reads. Without a fallback it is required
struct EncounterParamSpec {
  std::string_view key;
  int64_t low = 0;
  int64_t high = 0;
  std::optional<int64_t> fallback;
};

class Encounter {
 public:
  Encounter();
  virtual ~Encounter();
  Encounter(const Encounter&) = delete;
  Encounter& operator=(const Encounter&) = delete;
  Encounter(Encounter&&) = delete;
  Encounter& operator=(Encounter&&) = delete;

  [[nodiscard]] std::string_view name() const { return name_; }
  [[nodiscard]] FieldClock::time_point wake_at() const { return wake_at_; }
  [[nodiscard]] EncounterPhase phase() const { return phase_; }
  [[nodiscard]] bool running() const {
    return phase_ == EncounterPhase::kRunning;
  }
  [[nodiscard]] bool ended() const { return phase_ == EncounterPhase::kEnded; }
  [[nodiscard]] static size_t LiveCount();
  void Wake(EncounterContext& context);

  virtual void OnStart(EncounterContext&) {}
  // The user leaves the instance for good, still in its field, ended or not
  virtual void OnMemberLeaving(user::User&) {}
  // Before OnUserLeave, while the user is still in the field's pool
  virtual void OnUserLeaving(EncounterContext&, user::User&, int32_t) {}
  virtual void OnUpdate(EncounterContext&) {}
  virtual void OnUserEnter(EncounterContext&, uint32_t, int32_t) {}
  virtual void OnUserLeave(EncounterContext&, uint32_t, int32_t) {}
  virtual void OnUserDie(EncounterContext&, uint32_t, int32_t) {}
  virtual void OnMobSpawn(EncounterContext&, const mob::Mob&, int32_t) {}
  virtual int64_t AdjustMobDamage(EncounterContext&, const mob::Mob&, int32_t,
                                  uint32_t, int64_t amount,
                                  mob::MobDamageSource) {
    return amount;
  }
  virtual void OnMobDamaged(EncounterContext&, const mob::Mob&, int32_t,
                            const mob::MobDamagedEvent&) {}
  virtual void OnMobHealed(EncounterContext&, const mob::Mob&, int32_t,
                           int64_t) {}
  virtual void OnMobDie(EncounterContext&, const mob::Mob&, int32_t,
                        const mob::MobDeathEvent&) {}
  // CP 111 index -7: a client side field skill hit the user, already applied
  virtual void OnUserFieldSkillHit(EncounterContext&, uint32_t, int32_t,
                                   int32_t) {}
  // A seal_on_death mob took its lethal hit and stays sealed in the field
  virtual void OnMobSealed(EncounterContext&, const mob::Mob&, int32_t,
                           uint32_t) {}
  virtual bool AllowRevive(EncounterContext&, const mob::Mob&, int32_t,
                           int32_t) {
    return running();
  }
  virtual bool OnSignal(EncounterContext&, ObjectId, int32_t, int32_t,
                        int64_t) {
    return true;
  }
  virtual void OnReactorChanged(EncounterContext&,
                                const EncounterReactorEvent&) {}
  virtual EncounterBanRoute RouteMobBan(EncounterContext&, const mob::Mob&,
                                        const EncounterBanRequest&) {
    return EncounterBanRoute{};
  }
  virtual void OnMobSkillUsed(EncounterContext&, const mob::Mob&, int32_t,
                              int32_t, int32_t) {}
  virtual void OnDebuffObjCollision(EncounterContext&, uint32_t, int32_t,
                                    uint32_t, uint32_t) {}
  // Each field the instance builds, and each already built when it starts
  virtual void OnFieldCreated(Field&) {}
  virtual void OnMobRemoved(EncounterContext&, const mob::Mob&, int32_t) {}
  // Only a mob with a MobGeometry, once the field accepted its attack
  virtual void OnMobAttack(EncounterContext&, const mob::Mob&, int32_t,
                           int32_t) {}
  virtual void OnReactorRectInMob(EncounterContext&,
                                  const EncounterReactorContact&) {}
  virtual void OnCatchDebuffCollision(EncounterContext&, uint32_t, int32_t,
                                      uint32_t) {}
  virtual void OnUserDazzleHit(EncounterContext&, uint32_t, int32_t, int32_t) {}
  virtual EncounterSkillObjectHitResult OnUserHitBySkillObject(
      EncounterContext&, const EncounterSkillObjectHit&) {
    return {};
  }
  virtual void OnObtacleAtomHit(EncounterContext&, uint32_t, int32_t,
                                uint32_t) {}
  // A LONEMS_ENCOUNTER_DISEASE level that passed its resist roll. False: none
  virtual bool ApplyUserDisease(EncounterContext&, const EncounterDisease&) {
    return false;
  }
  virtual bool AllowReactorClick(EncounterContext&, uint32_t, int32_t,
                                 const EncounterReactorView&) {
    return true;
  }
  [[nodiscard]] virtual bool KeepsReactorHooksAfterClear() const {
    return false;
  }
  virtual bool AllowPortalTeleport(EncounterContext&, uint32_t, int32_t,
                                   const wz::Portal&) {
    return true;
  }
  // Where a member's CP 85 for an explicit field leads. nullopt: refused
  virtual std::optional<EncounterPortalRoute> RouteTransferRequest(
      EncounterContext&, uint32_t, int32_t, int32_t) {
    return std::nullopt;
  }
  // Where a portal script's useEncounterPortal leads. nullopt: it is closed
  virtual std::optional<EncounterPortalRoute> RoutePortal(EncounterContext&,
                                                          uint32_t, int32_t,
                                                          const wz::Portal&) {
    return std::nullopt;
  }
  virtual bool AllowCallSkill(EncounterContext&, const mob::Mob&, int32_t,
                              int32_t, int32_t) {
    return true;
  }
  virtual void OnTimerGaugeTimeout(EncounterContext&, uint32_t, int32_t) {}
  virtual std::optional<FieldPoint> PlaceTimeZone(EncounterContext&,
                                                  const mob::Mob&, int32_t,
                                                  int32_t) {
    return std::nullopt;
  }
  [[nodiscard]] virtual bool PlacesMobTeleports() const { return false; }
  virtual std::optional<FieldPoint> PlaceMobTeleport(EncounterContext&,
                                                     const mob::Mob&, int32_t,
                                                     int32_t, int32_t) {
    return std::nullopt;
  }
  virtual bool AllowAfterDeadSkill(EncounterContext&, const mob::Mob&, int32_t,
                                   int32_t, int32_t) {
    return true;
  }
  virtual void OnEnd(EncounterContext&, FieldInstanceEndReason) {}

 protected:
  void WakeAt(FieldClock::time_point when);
  void ClearWake();
  void FailStart(EncounterContext& context, std::string_view why);
  // FailStart for a missing required param or one outside its range
  [[nodiscard]] bool ReadParam(EncounterContext& context,
                               const EncounterParamSpec& spec, int64_t& out);
  template <class T>
  [[nodiscard]] bool ReadParam(EncounterContext& context,
                               const EncounterParamSpec& spec, T& out) {
    int64_t read = 0;
    if (!ReadParam(context, spec, read)) {
      return false;
    }
    if constexpr (std::is_same_v<T, std::chrono::milliseconds>) {
      out = std::chrono::milliseconds(read);
    } else {
      out = static_cast<T>(read);
    }
    return true;
  }
  void Clear(EncounterContext& context,
             std::span<const EncounterLeftover> leftovers,
             std::span<const int32_t> clock_fields) const;

 private:
  friend class EncounterContext;
  friend class FieldInstance;
  friend std::unique_ptr<Encounter> CreateEncounter(int32_t field_id);

  std::string_view name_;
  FieldClock::time_point wake_at_ = FieldClock::time_point::max();
  EncounterPhase phase_ = EncounterPhase::kRunning;
};

using EncounterFactory = std::unique_ptr<Encounter> (*)();

template <class Type>
std::unique_ptr<Encounter> MakeEncounter() {
  return std::make_unique<Type>();
}

void RegisterEncounter(int32_t field_id, EncounterFactory factory,
                       std::string_view name);
[[nodiscard]] bool FreezeEncounters();
[[nodiscard]] std::unique_ptr<Encounter> CreateEncounter(int32_t field_id);

using EncounterDataLoader = bool (*)(const wz::GameData& data);
void RegisterEncounterData(EncounterDataLoader loader, std::string_view name);
// Startup, once WZ is loaded. False when a registered loader refused its data
[[nodiscard]] bool LoadEncounterData(const wz::GameData& data);

}  // namespace lonems::game::field

#define LONEMS_ENCOUNTER_CONCAT_INNER(a, b) a##b
#define LONEMS_ENCOUNTER_CONCAT(a, b) LONEMS_ENCOUNTER_CONCAT_INNER(a, b)

#define LONEMS_ENCOUNTER_IMPL(counter, Type, ...)                        \
  [[maybe_unused]] static const bool LONEMS_ENCOUNTER_CONCAT(            \
      kLoneMSEncounterRegistered, counter) = [] {                        \
    for (const int32_t field_id : {__VA_ARGS__}) {                       \
      ::lonems::game::field::RegisterEncounter(                          \
          field_id, &::lonems::game::field::MakeEncounter<Type>, #Type); \
    }                                                                    \
    return true;                                                         \
  }()

#define LONEMS_ENCOUNTER(Type, ...) \
  LONEMS_ENCOUNTER_IMPL(__COUNTER__, Type, __VA_ARGS__)

#define LONEMS_ENCOUNTER_DATA_IMPL(counter, loader)                   \
  [[maybe_unused]] static const bool LONEMS_ENCOUNTER_CONCAT(         \
      kLoneMSEncounterDataRegistered, counter) = [] {                 \
    ::lonems::game::field::RegisterEncounterData(&(loader), #loader); \
    return true;                                                      \
  }()

#define LONEMS_ENCOUNTER_DATA(loader) \
  LONEMS_ENCOUNTER_DATA_IMPL(__COUNTER__, loader)

#define LONEMS_ENCOUNTER_DISEASE_IMPL(counter, skill, ...)         \
  [[maybe_unused]] static const bool LONEMS_ENCOUNTER_CONCAT(      \
      kLoneMSEncounterDiseaseRegistered, counter) = [] {           \
    for (const int32_t level : {__VA_ARGS__}) {                    \
      ::lonems::game::mob::RegisterEncounterDisease(skill, level); \
    }                                                              \
    return true;                                                   \
  }()

#define LONEMS_ENCOUNTER_DISEASE(skill, ...) \
  LONEMS_ENCOUNTER_DISEASE_IMPL(__COUNTER__, skill, __VA_ARGS__)

#endif
