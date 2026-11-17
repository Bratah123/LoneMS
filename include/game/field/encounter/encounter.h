#ifndef LONEMS_GAME_FIELD_ENCOUNTER_ENCOUNTER_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_ENCOUNTER_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <variant>

#include "game/constants/mob_skill_constants.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "net/packets/field/field_packet.h"
#include "util/rng.h"

namespace lonems::game::field {

using FieldClock = std::chrono::steady_clock;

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

// OnSignal's mob id when a script, not a mob, sent the signal
inline constexpr ObjectId kScriptEncounterSignalSource = 0;

struct EncounterMobRef {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
};

// The field closing notices an encounter can show
enum class EncounterNotice : uint8_t {
  // LP 1059 CField::OnZakumTimer 0x7AE4D0
  kZakumTimer,
  // LP 1018 0x7B1380, the same layout with the Horntail strings
  kHorntailCaveClosure,
};

struct EncounterSpawnMob {
  int32_t field_id = 0;
  int32_t template_id = 0;
  int32_t x = 0;
  int32_t y = 0;
  mob::MobAppearType appear = mob::MobAppearType::kRegen;
};

struct EncounterRemoveMobs {
  int32_t field_id = 0;
  // One mob by object id, else every live mob of the template (0: every mob)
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

// A behavior action run on a mob of the instance, as if that mob queued it
struct EncounterMobAction {
  int32_t field_id = 0;
  ObjectId mob_id = 0;
  mob::MobActionBody body;
};

// LP 389 countdown in one field, or every built field for field 0
struct EncounterClock {
  int32_t field_id = 0;
  int32_t seconds = 0;
};

// LP 396
struct EncounterDestroyClock {
  int32_t field_id = 0;
};

struct EncounterFieldNotice {
  int32_t field_id = 0;
  EncounterNotice notice = EncounterNotice::kZakumTimer;
  net::packets::field::ClosingNoticeKind kind =
      net::packets::field::ClosingNoticeKind::kUntilClose;
  int32_t minutes = 0;
};

struct EncounterWarp {
  // Zero warps every user inside the instance
  uint32_t character_id = 0;
  int32_t field_id = 0;
  uint8_t portal = 0;
  bool inside = true;
  bool living_only = false;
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
};

using EncounterEffect = std::variant<EncounterTremble, EncounterBgm>;

struct EncounterFieldEffect {
  int32_t field_id = 0;
  EncounterEffect effect;
};

struct EncounterRefuseTransfer {
  uint32_t character_id = 0;
  net::packets::field::TransferFieldReqIgnoredCode code =
      net::packets::field::TransferFieldReqIgnoredCode::kPortalClosed;
};

struct EncounterShortenTimeLimit {
  std::chrono::seconds limit{};
};

struct EncounterEnd {
  EncounterResult result = EncounterResult::kCleared;
};

using EncounterActionBody =
    std::variant<EncounterSpawnMob, EncounterRemoveMobs, EncounterDamageMob,
                 EncounterMobAction, EncounterClock, EncounterDestroyClock,
                 EncounterFieldNotice, EncounterWarp, EncounterShortenTimeLimit,
                 EncounterEnd, EncounterSetMobHp, EncounterFieldEffect,
                 EncounterRefuseTransfer>;

// One per FieldInstance. A drain empties it before the entry point returns
class EncounterActionQueue {
 public:
  // False when the queue is full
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

// The instance as an encounter hook sees it. Built per hook call
class EncounterContext {
 public:
  EncounterContext(FieldInstance& instance, FieldClock::time_point now);

  [[nodiscard]] FieldClock::time_point now() const { return now_; }
  // The channel's generator, null when the channel has none
  [[nodiscard]] util::Rng* rng() const;
  [[nodiscard]] uint32_t instance_id() const;
  [[nodiscard]] size_t member_count() const;
  [[nodiscard]] size_t users_inside() const;
  [[nodiscard]] int32_t entry_field_id() const;
  [[nodiscard]] std::span<const int32_t> field_ids() const;
  [[nodiscard]] bool IsLivingUserIn(int32_t field_id,
                                    uint32_t character_id) const;
  // Whole seconds before the instance's time limit, nullopt without one
  [[nodiscard]] std::optional<int32_t> seconds_left() const;
  // Live mobs of a template in one built field of the instance (0: every mob)
  [[nodiscard]] size_t CountMobs(int32_t field_id, int32_t template_id) const;
  [[nodiscard]] size_t CountMobs(int32_t field_id,
                                 std::span<const int32_t> template_ids) const;
  [[nodiscard]] size_t FindMobs(int32_t field_id, int32_t template_id,
                                std::span<ObjectId> out) const;
  [[nodiscard]] std::optional<mob::MobView> GetMob(int32_t field_id,
                                                   ObjectId mob_id) const;

  bool SpawnMob(int32_t field_id, int32_t template_id, int32_t x, int32_t y,
                mob::MobAppearType appear);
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
  bool FieldNotice(int32_t field_id, EncounterNotice notice,
                   net::packets::field::ClosingNoticeKind kind,
                   int32_t minutes);
  bool WarpUsers(uint32_t character_id, int32_t field_id, uint8_t portal,
                 bool inside, bool living_only = false);
  bool SetMobHp(int32_t field_id, ObjectId mob_id, int64_t hp,
                uint32_t attacker, bool reward = true);
  bool FieldEffect(int32_t field_id, const EncounterEffect& effect);
  bool RefuseTransfer(uint32_t character_id,
                      net::packets::field::TransferFieldReqIgnoredCode code);
  // LP 389 with the time left, then the notice in whole minutes when given
  bool ShowTimeLeft(int32_t field_id, std::optional<EncounterNotice> notice,
                    net::packets::field::ClosingNoticeKind kind =
                        net::packets::field::ClosingNoticeKind::kUntilClose);
  // Never past the current deadline
  bool ShortenTimeLimit(std::chrono::seconds limit);
  // The event script's onEncounterEnd gets the result once
  bool End(EncounterResult result);

 private:
  bool Queue(const EncounterActionBody& action);

  FieldInstance* instance_;
  FieldClock::time_point now_;
};

// Server-only. The fight of one instance: what spans several mobs or fields
class Encounter {
 public:
  Encounter();
  virtual ~Encounter();
  Encounter(const Encounter&) = delete;
  Encounter& operator=(const Encounter&) = delete;
  Encounter(Encounter&&) = delete;
  Encounter& operator=(Encounter&&) = delete;

  // The registered type name, for logs
  [[nodiscard]] std::string_view name() const { return name_; }
  [[nodiscard]] FieldClock::time_point wake_at() const { return wake_at_; }
  [[nodiscard]] EncounterPhase phase() const { return phase_; }
  [[nodiscard]] bool running() const {
    return phase_ == EncounterPhase::kRunning;
  }
  [[nodiscard]] bool ended() const { return phase_ == EncounterPhase::kEnded; }
  // Every live encounter object, for leak checks
  [[nodiscard]] static size_t LiveCount();
  // FieldInstance::Update once the wake is due: clears it, then OnUpdate
  void Wake(EncounterContext& context);

  virtual void OnStart(EncounterContext& context);
  virtual void OnUpdate(EncounterContext& context);
  virtual void OnUserEnter(EncounterContext& context, uint32_t character_id,
                           int32_t field_id);
  virtual void OnUserLeave(EncounterContext& context, uint32_t character_id,
                           int32_t field_id);
  virtual void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                          int32_t field_id);
  // The amount to deal. 0 gates the damage
  virtual int64_t AdjustMobDamage(EncounterContext& context,
                                  const mob::Mob& mob, int32_t field_id,
                                  uint32_t attacker, int64_t amount,
                                  mob::MobDamageSource source);
  virtual void OnMobDamaged(EncounterContext& context, const mob::Mob& mob,
                            int32_t field_id,
                            const mob::MobDamagedEvent& event);
  virtual void OnMobHealed(EncounterContext& context, const mob::Mob& mob,
                           int32_t field_id, int64_t healed);
  virtual void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                        int32_t field_id, const mob::MobDeathEvent& event);
  virtual bool AllowRevive(EncounterContext& context, const mob::Mob& dead,
                           int32_t field_id, int32_t revive_template_id);
  virtual void OnSignal(EncounterContext& context, ObjectId mob_id,
                        int32_t field_id, int32_t signal, int64_t value);
  // The instance closes while the users are still inside
  virtual void OnEnd(EncounterContext& context, FieldInstanceEndReason reason);

 protected:
  void WakeAt(FieldClock::time_point when);
  void ClearWake();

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

// Static init, or an E2E fixture between two freezes
void RegisterEncounter(int32_t field_id, EncounterFactory factory,
                       std::string_view name);
// Sorts the table and drops every registration it refuses: a field id
// registered twice or one Map.wz lacks
[[nodiscard]] bool FreezeEncounters();
// The encounter registered for an instance's entry field, null for none
[[nodiscard]] std::unique_ptr<Encounter> CreateEncounter(int32_t field_id);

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

#endif  // LONEMS_GAME_FIELD_ENCOUNTER_ENCOUNTER_H_
