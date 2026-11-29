#ifndef LONEMS_GAME_FIELD_SIDE_SCROLL_FLY_SHOOTING_SIDE_SCROLL_FLY_SHOOTING_H_
#define LONEMS_GAME_FIELD_SIDE_SCROLL_FLY_SHOOTING_SIDE_SCROLL_FLY_SHOOTING_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace lonems::user {
class User;
}

namespace lonems::game::field {

class Field;
enum class ShooterOutcome : uint8_t;

inline constexpr int32_t kSideScrollFlyShootingFieldType = 102;
inline constexpr int32_t kFirstSsfShootingSkill = 80001586;
inline constexpr int32_t kLastSsfShootingSkill = 80001591;
inline constexpr int32_t kSsfShootingShotSkill = 80001587;
inline constexpr int32_t kSsfShootingAttackStatReason = 80001586;
inline constexpr int32_t kSsfShieldAttackSkill = 80001590;
inline constexpr int32_t kSsfEraseAllSkill = 80001589;
inline constexpr int32_t kSsfDarkSightSkill = 80001591;

inline constexpr size_t kShooterBatteryCount = 3;
inline constexpr int32_t kShooterBatteryFullCharges = 4;
inline constexpr int32_t kNoReadyShooterBattery = -1;
inline constexpr int32_t kShooterStartHearts = 3;
inline constexpr int32_t kShooterMaxHearts = 5;
inline constexpr int32_t kShooterMinLevel = 1;
inline constexpr int32_t kShooterMaxLevel = 5;
inline constexpr int32_t kShooterBulletStatCap = 3;
inline constexpr int32_t kMaxShooterStage = 99;
inline constexpr std::chrono::milliseconds kShooterHitInterval{1000};
inline constexpr std::chrono::milliseconds kShooterShotInterval{200};
inline constexpr std::chrono::seconds kShooterShotWindow{1};
inline constexpr uint32_t kShooterShotsPerWindowSlackPercent = 20;
inline constexpr uint32_t kMaxShooterShotsPerWindow =
    static_cast<uint32_t>(kShooterBulletStatCap) *
    static_cast<uint32_t>(kShooterShotWindow / kShooterShotInterval) *
    (100 + kShooterShotsPerWindowSlackPercent) / 100;
inline constexpr uint32_t kShooterShotStallSeconds = 2;
inline constexpr std::chrono::seconds kSsfShieldAttackDuration{5};
inline constexpr std::chrono::seconds kSsfDarkSightDuration{10};

enum class ShooterBattery : uint8_t {
  kShieldAttack = 0,
  kEraseAll = 1,
  kDarkSight = 2,
};

struct ShooterBatterySkill {
  ShooterBattery battery = ShooterBattery::kShieldAttack;
  int32_t skill_id = 0;
};

inline constexpr std::array<ShooterBatterySkill, kShooterBatteryCount>
    kShooterBatterySkills{{
        {.battery = ShooterBattery::kShieldAttack,
         .skill_id = kSsfShieldAttackSkill},
        {.battery = ShooterBattery::kEraseAll, .skill_id = kSsfEraseAllSkill},
        {.battery = ShooterBattery::kDarkSight,
         .skill_id = kSsfDarkSightSkill},
    }};

[[nodiscard]] constexpr bool IsSsfShootingSkill(const int32_t skill_id) {
  return skill_id >= kFirstSsfShootingSkill &&
         skill_id <= kLastSsfShootingSkill;
}

[[nodiscard]] constexpr bool IsSsfShootingBodySkill(const int32_t skill_id) {
  return skill_id == kSsfShootingShotSkill;
}

struct ShooterStatus {
  int32_t hearts = 0;
  int32_t level = 0;
  int32_t stage = 0;
};

struct ShooterStart {
  int32_t hearts = kShooterStartHearts;
  int32_t max_hearts = kShooterMaxHearts;
};

class SideScrollFlyShooting {
 public:
  bool Begin(Field& field, user::User& user, const ShooterStart& start);
  bool Ready(user::User& user, int32_t stage, bool boss);
  bool Clear(user::User& user);
  bool Fail(user::User& user);
  bool AddBattery(Field& field, user::User& user, ShooterBattery battery,
                  int32_t charges);
  bool LevelUp(Field& field, user::User& user);
  bool AddHeart(Field& field, user::User& user);
  [[nodiscard]] std::optional<ShooterStatus> Status(
      uint32_t character_id) const;
  void End(user::User& user);

  void OnHitUser(Field& field, user::User& user,
                 std::chrono::steady_clock::time_point now);
  void OnLethalAttack(Field& field, user::User& user, int32_t ready_battery,
                      std::chrono::steady_clock::time_point now);
  void OnExit(Field& field, user::User& user);
  void OnUserLeave(user::User& user);

  [[nodiscard]] bool IsPlaying(uint32_t character_id) const {
    const Shooter* shooter = Find(character_id);
    return shooter != nullptr && shooter->playing && shooter->hearts > 0;
  }

 private:
  struct Shooter {
    uint32_t character_id = 0;
    int32_t hearts = 0;
    int32_t max_hearts = 0;
    int32_t level = kShooterMinLevel;
    int32_t stage = 0;
    std::array<int32_t, kShooterBatteryCount> charges{};
    bool playing = false;
    bool exit_requested = false;
    std::optional<std::chrono::steady_clock::time_point> last_hit;
  };

  [[nodiscard]] const Shooter* Find(uint32_t character_id) const;
  [[nodiscard]] Shooter* FindMutable(uint32_t character_id);
  void Remove(user::User& user);
  static void SendUserInfo(const Field& field, const Shooter& shooter);
  static void ReportOutcome(Field& field, const user::User& user,
                            ShooterOutcome outcome);

  std::vector<Shooter> shooters_;
};

[[nodiscard]] bool IsLiveShooter(const user::User& user);
[[nodiscard]] bool HasShooterShieldAttack(const user::User& user);

}

#endif
