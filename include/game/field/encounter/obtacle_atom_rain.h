#ifndef LONEMS_GAME_FIELD_ENCOUNTER_OBTACLE_ATOM_RAIN_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_OBTACLE_ATOM_RAIN_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>

#include "game/field/encounter/encounter.h"
#include "wz/field_info.h"

namespace lonems::game::field {

inline constexpr size_t kMaxObtacleAtomRainKinds = 4;
inline constexpr int32_t kObtacleAtomRainFirstStage = 1;
inline constexpr int32_t kObtacleAtomRainStageCount = 4;

struct ObtacleAtomKind {
  uint32_t type = 0;
  uint32_t damage_r = 0;
  int32_t from_stage = kObtacleAtomRainFirstStage;
};

struct ObtacleAtomWave {
  int64_t interval_ms = 0;
  int32_t count = 0;
};

struct ObtacleAtomRainPlan {
  std::array<ObtacleAtomKind, kMaxObtacleAtomRainKinds> kinds{};
  size_t kind_count = 0;
  std::array<ObtacleAtomWave, kObtacleAtomRainStageCount> waves{};
  int32_t speed = 0;
  int32_t speed_factor = 0;
  int32_t spread_ms = 0;
};

struct ObtacleAtomRainFloor {
  int32_t left = 0;
  int32_t right = 0;
  int32_t y = 0;

  [[nodiscard]] int32_t middle() const { return left + ((right - left) / 2); }
  [[nodiscard]] bool Holds(const int32_t x) const {
    return x >= left && x <= right;
  }
};

class ObtacleAtomRain {
 public:
  [[nodiscard]] static std::expected<ObtacleAtomRain, std::string> Build(
      const ObtacleAtomRainPlan& plan, const wz::FieldTemplate& field);
  [[nodiscard]] static std::optional<ObtacleAtomRainFloor> FindFloor(
      const wz::FieldTemplate& field);

  void Start(int32_t stage, FieldClock::time_point now);
  void SetStage(int32_t stage, FieldClock::time_point now);
  [[nodiscard]] FieldClock::time_point next_wave() const { return next_wave_; }
  [[nodiscard]] int32_t stage() const { return stage_; }
  [[nodiscard]] const ObtacleAtomRainFloor& floor() const { return floor_; }
  [[nodiscard]] int32_t start_y() const { return start_y_; }
  void Fire(EncounterContext& context, int32_t field_id,
            FieldClock::time_point now);

 private:
  [[nodiscard]] const ObtacleAtomWave& wave() const;
  [[nodiscard]] FieldClock::duration interval() const;

  ObtacleAtomRainPlan plan_;
  std::array<uint32_t, kMaxObtacleAtomRainKinds> radii_{};
  ObtacleAtomRainFloor floor_;
  int32_t start_y_ = 0;
  uint32_t distance_ = 0;
  int32_t stage_ = kObtacleAtomRainFirstStage;
  FieldClock::time_point next_wave_ = FieldClock::time_point::max();
};

}  // namespace lonems::game::field

#endif
