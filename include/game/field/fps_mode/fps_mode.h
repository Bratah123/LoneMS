#ifndef LONEMS_GAME_FIELD_FPS_MODE_FPS_MODE_H_
#define LONEMS_GAME_FIELD_FPS_MODE_FPS_MODE_H_

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

class Field;

// CField::IsFPSModeField 0x782760: CField_FPSMode's field types
inline constexpr std::array<int32_t, 3> kFpsModeFieldTypes{67, 69, 103};

[[nodiscard]] constexpr bool IsFpsModeField(const int32_t field_type) {
  return std::ranges::contains(kFpsModeFieldTypes, field_type);
}

// CUserLocal::DoShootInFPSMode 0x14AB3C0 fills at most 15 ATTACKINFO_FPSMODE
inline constexpr int32_t kMaxFpsShotMobs = 15;
// CP 312 per hit: u32 mob, u32 crc, u8 left, u8 action, u8 frame, 4 x i16
inline constexpr size_t kFpsShotHitBytes = 19;
// Etc/MinigameClient.img/FPSMode/GunSpec node names are short
inline constexpr size_t kMaxGunNameLength = 32;
inline constexpr size_t kMaxGunCameraMoveInfoLength = 64;
// The cursor rect may miss the mob's server position by this much
inline constexpr int32_t kFpsHitSlack = 40;
// The rect meets the body, which stands this far above the foot point
inline constexpr int32_t kFpsMobBodyHeight = 100;
// Network jitter shortens the gap between two clicks the client timed
inline constexpr std::chrono::milliseconds kFpsShootDelayTolerance{100};

// The hit rect, relative to the cursor
struct GunRect {
  int32_t left = 0;
  int32_t top = 0;
  int32_t right = 0;
  int32_t bottom = 0;
};

// MGGunSpec::Decode 0xA8E7F0, sent by LP 673
struct GunSpec {
  std::string name;
  std::string camera_move_info;
  int32_t mob_count = 0;
  int32_t shoot_delay_ms = 0;
  GunRect rect;
};

// ATTACKINFO_FPSMODE, one CP 312 hit
struct FpsShotHit {
  uint32_t mob_id = 0;
  uint32_t crc = 0;
  uint8_t left = 0;
  uint8_t action = 0;
  uint8_t frame = 0;
  int16_t x = 0;
  int16_t y = 0;
  int16_t prev_x = 0;
  int16_t prev_y = 0;
};

// CUserLocal::DoShootInFPSMode 0x14AB3C0
struct FpsShot {
  uint32_t update_time = 0;
  int16_t cursor_x = 0;
  int16_t cursor_y = 0;
  std::array<FpsShotHit, kMaxFpsShotMobs> hit{};
  uint8_t hit_count = 0;

  [[nodiscard]] std::span<const FpsShotHit> hits() const {
    return std::span(hit).first(hit_count);
  }
};

// How a shooter's turn ended, the signal's first argument
enum class FpsResult : uint8_t {
  kWon,
  kOutOfAmmo,
  kExit,
  kTimeUp,
};

[[nodiscard]] std::string_view FpsResultName(FpsResult result);

// The rect at the cursor, widened by the slack, meets the mob's body
[[nodiscard]] bool IsInFpsShotRect(const GunRect& rect, int32_t cursor_x,
                                   int32_t cursor_y, int32_t mob_x,
                                   int32_t mob_y);

// The shooting state of a CField_FPSMode field: the gun and one row per user
class FpsModeState {
 public:
  // The name the outcome reaches the event script's onSignal under
  static constexpr std::string_view kSignalName = "fps";

  // Arms every user here and starts the timeLimit clock. Goal 0: no mob left
  size_t SetGun(Field& field, GunSpec gun, int32_t ammo, int32_t goal,
                std::chrono::steady_clock::time_point now);
  // LP 676 to every armed user, with no outcome
  void ClearGun(Field& field);
  // Answers LP 677 on every path
  void OnShootAttack(Field& field, user::User& user, const FpsShot& shot,
                     std::chrono::steady_clock::time_point now);
  // The ESC forfeit
  void OnExitRequest(Field& field, user::User& user);
  void Update(Field& field, std::chrono::steady_clock::time_point now);
  // LP 676 to an armed user who leaves, with no outcome
  void OnUserLeave(user::User& user);

  [[nodiscard]] const GunSpec* gun() const { return gun_ ? &*gun_ : nullptr; }

 private:
  struct Shooter {
    uint32_t character_id = 0;
    int32_t ammo = 0;
    int32_t kills = 0;
    std::chrono::steady_clock::time_point last_shot;
    std::optional<std::chrono::steady_clock::time_point> deadline;
  };

  [[nodiscard]] Shooter* FindShooter(uint32_t character_id);
  // Clears the gun and signals the outcome to the instance owner
  void Finish(Field& field, user::User& user, FpsResult result);
  int32_t KillHitMobs(Field& field, user::User& user, const FpsShot& shot,
                      std::chrono::steady_clock::time_point now) const;

  std::optional<GunSpec> gun_;
  int32_t goal_ = 0;
  std::vector<Shooter> shooters_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_FPS_MODE_FPS_MODE_H_
