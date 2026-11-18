#ifndef LONEMS_GAME_FIELD_ENCOUNTER_BOSS_STAGE_PLAN_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_BOSS_STAGE_PLAN_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>

#include "game/field/encounter/hp_sink.h"

namespace lonems::game::field {

inline constexpr size_t kMaxBossStages = 8;
inline constexpr size_t kMaxBossDummies = 16;
inline constexpr size_t kMaxBossFinalLives = 16;
inline constexpr size_t kMaxBossStageLives = kMaxHpSinkParts;

enum class BossStageAdvance : uint8_t {
  kBarRevive,
  kBridge,
};

struct BossStageLife {
  int32_t template_id = 0;
  int64_t full_hp = 0;
};

struct BossStage {
  int32_t opener = 0;
  int32_t bar = 0;
  int64_t bar_max_hp = 0;
  std::array<BossStageLife, kMaxBossStageLives> lives{};
  size_t life_count = 0;
  std::array<int32_t, kMaxBossDummies> dummies{};
  size_t dummy_count = 0;
  BossStageAdvance advance = BossStageAdvance::kBarRevive;
  int32_t bridge = 0;
};

class BossStagePlan {
 public:
  [[nodiscard]] static std::expected<BossStagePlan, std::string> Build(
      int32_t spawner, std::span<const int32_t> bridges);

  [[nodiscard]] int32_t spawner() const { return spawner_; }
  [[nodiscard]] int32_t stage_spawner() const { return stage_spawner_; }
  [[nodiscard]] int32_t core() const { return core_; }
  [[nodiscard]] std::span<const int32_t> spawner_dummies() const {
    return std::span(spawner_dummies_).first(spawner_dummy_count_);
  }
  [[nodiscard]] std::span<const int32_t> dummies() const {
    return std::span(dummies_).first(dummy_count_);
  }
  [[nodiscard]] size_t stage_count() const { return stage_count_; }
  [[nodiscard]] const BossStage& stage(size_t index) const {
    return stages_[index];
  }
  [[nodiscard]] std::span<const BossStageLife> StageLives(size_t index) const;
  [[nodiscard]] std::span<const int32_t> ListDummies(size_t list) const;
  [[nodiscard]] int32_t final_opener() const { return final_opener_; }
  [[nodiscard]] std::span<const int32_t> final_lives() const {
    return std::span(final_lives_).first(final_life_count_);
  }
  [[nodiscard]] int32_t FinalBoss() const;

  [[nodiscard]] bool IsDummy(int32_t template_id) const;
  [[nodiscard]] bool IsCore(int32_t template_id) const;
  [[nodiscard]] bool IsBar(int32_t template_id) const;
  [[nodiscard]] bool IsFinalLife(int32_t template_id) const;
  [[nodiscard]] std::optional<size_t> StageOfBar(int32_t template_id) const;
  [[nodiscard]] std::optional<size_t> StageOfBridge(int32_t template_id) const;
  [[nodiscard]] std::optional<size_t> ListOpenedBy(int32_t template_id) const;

  bool AddDummy(int32_t template_id);

 private:
  [[nodiscard]] std::optional<std::string> ReadSpawner();
  [[nodiscard]] std::optional<std::string> ReadStages(
      std::span<const int32_t> bridges);
  [[nodiscard]] std::optional<std::string> ReadStageList(int32_t opener,
                                                         BossStage& stage);
  [[nodiscard]] std::optional<std::string> ReadStatueLives(int32_t statue,
                                                           BossStage& stage);
  [[nodiscard]] std::optional<std::string> ReadFinalLives(int32_t final_boss);

  int32_t spawner_ = 0;
  int32_t stage_spawner_ = 0;
  int32_t core_ = 0;
  std::array<int32_t, kMaxBossDummies> spawner_dummies_{};
  size_t spawner_dummy_count_ = 0;
  std::array<int32_t, kMaxBossDummies> dummies_{};
  size_t dummy_count_ = 0;
  std::array<BossStage, kMaxBossStages> stages_{};
  size_t stage_count_ = 0;
  int32_t final_opener_ = 0;
  std::array<int32_t, kMaxBossDummies> final_dummies_{};
  size_t final_dummy_count_ = 0;
  std::array<int32_t, kMaxBossFinalLives> final_lives_{};
  size_t final_life_count_ = 0;
};

}

#endif
