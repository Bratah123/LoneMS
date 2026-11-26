#ifndef LONEMS_GAME_FIELD_MULTI_STAGE_MULTI_STAGE_H_
#define LONEMS_GAME_FIELD_MULTI_STAGE_MULTI_STAGE_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "user/user_fwd.h"

namespace lonems::game::field {

class Field;

// CField::FieldFactory 0x7BBB60 -> CField_MultiStage
inline constexpr int32_t kMultiStageFieldType = 49;
// The shortest time between two LP 919 of one field
inline constexpr std::chrono::milliseconds kMultiStageGaugeInterval{200};
// CField_MultiStage::SetMonsterGauge 0x8165C0 draws a max below 4 all red
inline constexpr int32_t kMultiStageMinGaugeMax = 4;
// CField_MultiStage::OnSessionValue 0x819180 reads DI_Exp with atoi
inline constexpr int64_t kMultiStageMaxRewardExp = 2'147'483'647;

// CField_MultiStage::SetReward 0x817BA0 type, from the DI_UI word
enum class MultiStageRewardType : uint8_t {
  kExp = 0,
  kItem = 1,
  kExpItem = 2,
};
[[nodiscard]] std::optional<MultiStageRewardType> ParseMultiStageRewardType(
    std::string_view word);

struct MultiStageGauge {
  int32_t current = 0;
  int32_t max = 0;
  // Whole seconds the live count has stood at or above max, 0 when below
  int32_t full_seconds = 0;
};

// What the server drew in an instanced fieldType 49 copy
class MultiStageState {
 public:
  void SetStage(const Field& field, uint16_t stage);
  // 0 hides the gauge, else kMultiStageMinGaugeMax up to the spawn cap
  bool SetGauge(const Field& field, int32_t max,
                std::chrono::steady_clock::time_point now);
  [[nodiscard]] MultiStageGauge Gauge(
      const Field& field, std::chrono::steady_clock::time_point now) const;
  // Three LP 146 to a user in this field: DI_Exp, DI_ItemID, then DI_UI
  static bool ShowReward(const Field& field, const user::User& user,
                         MultiStageRewardType type, int64_t exp,
                         int32_t item_id);
  // CField_MultiStage::Init 0x816590 zeroes the stage on every entry
  void OnUserEnter(const Field& field, const user::User& user) const;
  void Update(const Field& field, std::chrono::steady_clock::time_point now);

  [[nodiscard]] uint16_t stage() const { return stage_; }
  [[nodiscard]] int32_t gauge_max() const { return gauge_max_; }

 private:
  [[nodiscard]] int32_t LiveCount(const Field& field) const;
  void SendGauge(const Field& field, int32_t current,
                 std::chrono::steady_clock::time_point now);

  uint16_t stage_ = 0;
  int32_t gauge_max_ = 0;
  int32_t gauge_sent_ = 0;
  std::chrono::steady_clock::time_point sent_at_;
  std::optional<std::chrono::steady_clock::time_point> full_since_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_MULTI_STAGE_MULTI_STAGE_H_
