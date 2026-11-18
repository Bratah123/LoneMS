#include "game/field/encounter/boss_stage_plan.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "game/field/encounter/encounter_util.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

[[nodiscard]] const wz::MobTemplate* FindBossStageMob(
    const int32_t template_id) {
  return template_id > 0 ? wz::MobInfo::Get().GetMobTemplate(template_id)
                         : nullptr;
}

[[nodiscard]] bool IsBossStageBoss(const wz::MobTemplate& mob) {
  return mob.boss() != 0;
}

[[nodiscard]] bool HasBossStageHpTag(const wz::MobTemplate& mob) {
  return mob.hp_tag_color() != 0;
}

[[nodiscard]] bool IsBossStageSpawnerTemplate(const wz::MobTemplate& mob) {
  return mob.remove_after() != 0 && !mob.revives().empty();
}

[[nodiscard]] bool IsBossStageCoreTemplate(const wz::MobTemplate& mob) {
  return mob.revives().empty() && mob.remove_after() == 0 &&
         !HasBossStageHpTag(mob);
}

template <size_t kCapacity>
bool PushUniqueBossStageId(std::array<int32_t, kCapacity>& ids, size_t& count,
                           const int32_t template_id) {
  if (std::ranges::contains(std::span(ids).first(count), template_id)) {
    return true;
  }
  if (count == ids.size()) {
    return false;
  }
  ids[count++] = template_id;
  return true;
}

[[nodiscard]] std::optional<int32_t> FindBossStageFinalListBoss(
    const std::span<const int32_t> children) {
  int32_t boss = 0;
  size_t boss_count = 0;
  for (const int32_t child : children) {
    const wz::MobTemplate* mob = FindBossStageMob(child);
    if (mob == nullptr) {
      return std::nullopt;
    }
    if (IsBossStageBoss(*mob)) {
      boss = child;
      ++boss_count;
    }
  }
  const wz::MobTemplate* mob = FindBossStageMob(boss);
  if (boss_count != 1 || mob == nullptr || !HasBossStageHpTag(*mob)) {
    return std::nullopt;
  }
  return boss;
}

}

std::expected<BossStagePlan, std::string> BossStagePlan::Build(
    const int32_t spawner, const std::span<const int32_t> bridges) {
  BossStagePlan plan;
  plan.spawner_ = spawner;
  if (std::optional<std::string> error = plan.ReadSpawner()) {
    return std::unexpected(std::move(*error));
  }
  if (std::optional<std::string> error = plan.ReadStages(bridges)) {
    return std::unexpected(std::move(*error));
  }
  return plan;
}

std::span<const BossStageLife> BossStagePlan::StageLives(
    const size_t index) const {
  if (index >= stage_count_) {
    return {};
  }
  const BossStage& stage = stages_[index];
  return std::span(stage.lives).first(stage.life_count);
}

std::span<const int32_t> BossStagePlan::ListDummies(const size_t list) const {
  if (list < stage_count_) {
    const BossStage& stage = stages_[list];
    return std::span(stage.dummies).first(stage.dummy_count);
  }
  if (list == stage_count_) {
    return std::span(final_dummies_).first(final_dummy_count_);
  }
  return {};
}

int32_t BossStagePlan::FinalBoss() const {
  return final_life_count_ == 0 ? 0 : final_lives_[final_life_count_ - 1];
}

bool BossStagePlan::IsDummy(const int32_t template_id) const {
  return template_id != 0 && std::ranges::contains(dummies(), template_id);
}

bool BossStagePlan::IsCore(const int32_t template_id) const {
  return template_id != 0 && template_id == core_;
}

bool BossStagePlan::IsBar(const int32_t template_id) const {
  return StageOfBar(template_id).has_value();
}

bool BossStagePlan::IsFinalLife(const int32_t template_id) const {
  return template_id != 0 && std::ranges::contains(final_lives(), template_id);
}

std::optional<size_t> BossStagePlan::StageOfBar(
    const int32_t template_id) const {
  for (size_t index = 0; index < stage_count_; ++index) {
    if (template_id != 0 && stages_[index].bar == template_id) {
      return index;
    }
  }
  return std::nullopt;
}

std::optional<size_t> BossStagePlan::StageOfBridge(
    const int32_t template_id) const {
  for (size_t index = 0; index < stage_count_; ++index) {
    const BossStage& stage = stages_[index];
    if (template_id != 0 && stage.advance == BossStageAdvance::kBridge &&
        stage.bridge == template_id) {
      return index;
    }
  }
  return std::nullopt;
}

std::optional<size_t> BossStagePlan::ListOpenedBy(
    const int32_t template_id) const {
  if (template_id == 0) {
    return std::nullopt;
  }
  for (size_t index = 0; index < stage_count_; ++index) {
    if (stages_[index].opener == template_id) {
      return index;
    }
  }
  if (final_opener_ == template_id) {
    return stage_count_;
  }
  return std::nullopt;
}

bool BossStagePlan::AddDummy(const int32_t template_id) {
  return PushUniqueBossStageId(dummies_, dummy_count_, template_id);
}

std::optional<std::string> BossStagePlan::ReadSpawner() {
  const wz::MobTemplate* spawner = FindBossStageMob(spawner_);
  if (spawner == nullptr || spawner->revives().empty()) {
    return std::format("spawner {} is not in Mob.wz or revives nothing",
                       spawner_);
  }
  size_t stage_spawners = 0;
  size_t cores = 0;
  for (const int32_t child : spawner->revives()) {
    const wz::MobTemplate* mob = FindBossStageMob(child);
    if (mob == nullptr) {
      return std::format("spawner {} revives {}, which Mob.wz lacks", spawner_,
                         child);
    }
    if (!IsBossStageBoss(*mob)) {
      if (!PushUniqueBossStageId(spawner_dummies_, spawner_dummy_count_,
                                 child) ||
          !AddDummy(child)) {
        return std::format("spawner {} passes {} dummies", spawner_,
                           kMaxBossDummies);
      }
      continue;
    }
    if (IsBossStageSpawnerTemplate(*mob)) {
      stage_spawner_ = child;
      ++stage_spawners;
      continue;
    }
    if (IsBossStageCoreTemplate(*mob)) {
      core_ = child;
      ++cores;
      continue;
    }
    return std::format(
        "spawner {} revives {}, which is no stage spawner, core or dummy",
        spawner_, child);
  }
  if (stage_spawners != 1 || cores != 1) {
    return std::format(
        "spawner {} revives {} stage spawners and {} cores, it needs one of "
        "each",
        spawner_, stage_spawners, cores);
  }
  return std::nullopt;
}

std::optional<std::string> BossStagePlan::ReadStages(
    const std::span<const int32_t> bridges) {
  int32_t opener = stage_spawner_;
  while (true) {
    const wz::MobTemplate* parent = FindBossStageMob(opener);
    if (parent == nullptr) {
      return std::format("stage list parent {} is not in Mob.wz", opener);
    }
    if (const std::optional<int32_t> final_boss =
            FindBossStageFinalListBoss(parent->revives())) {
      final_opener_ = opener;
      for (const int32_t child : parent->revives()) {
        if (child == *final_boss) {
          continue;
        }
        if (!PushUniqueBossStageId(final_dummies_, final_dummy_count_,
                                   child) ||
            !AddDummy(child)) {
          return std::format("the final list of {} passes {} dummies", opener,
                             kMaxBossDummies);
        }
      }
      return ReadFinalLives(*final_boss);
    }
    if (stage_count_ == kMaxBossStages) {
      return std::format("the stages pass {}", kMaxBossStages);
    }
    const size_t index = stage_count_++;
    BossStage& stage = stages_[index];
    stage.opener = opener;
    if (std::optional<std::string> error = ReadStageList(opener, stage)) {
      return error;
    }
    const wz::MobTemplate* bar = FindBossStageMob(stage.bar);
    if (bar != nullptr && !bar->revives().empty()) {
      stage.advance = BossStageAdvance::kBarRevive;
      opener = stage.bar;
      continue;
    }
    const int32_t bridge = index < bridges.size() ? bridges[index] : 0;
    const wz::MobTemplate* bridge_mob = FindBossStageMob(bridge);
    if (bridge_mob == nullptr || bridge_mob->revives().empty()) {
      return std::format(
          "bar {} of stage {} revives nothing, and bridge {} is no Mob.wz "
          "template with a revive list",
          stage.bar, index + 1, bridge);
    }
    stage.advance = BossStageAdvance::kBridge;
    stage.bridge = bridge;
    opener = bridge;
  }
}

std::optional<std::string> BossStagePlan::ReadStageList(const int32_t opener,
                                                        BossStage& stage) {
  const wz::MobTemplate* parent = FindBossStageMob(opener);
  for (const int32_t child : parent->revives()) {
    const wz::MobTemplate* mob = FindBossStageMob(child);
    if (mob == nullptr) {
      return std::format("{} revives {}, which Mob.wz lacks", opener, child);
    }
    if (!IsBossStageBoss(*mob)) {
      if (!PushUniqueBossStageId(stage.dummies, stage.dummy_count, child) ||
          !AddDummy(child)) {
        return std::format("the list of {} passes {} dummies", opener,
                           kMaxBossDummies);
      }
      continue;
    }
    if (HasBossStageHpTag(*mob)) {
      if (stage.bar != 0) {
        return std::format("{} revives two HP bars, {} and {}", opener,
                           stage.bar, child);
      }
      stage.bar = child;
      stage.bar_max_hp = MobFullHp(*mob);
      continue;
    }
    if (std::optional<std::string> error = ReadStatueLives(child, stage)) {
      return error;
    }
  }
  if (stage.bar == 0 || stage.bar_max_hp <= 0) {
    return std::format("{} revives no HP bar with max HP", opener);
  }
  if (stage.life_count == 0) {
    return std::format("{} revives no statue", opener);
  }
  return std::nullopt;
}

std::optional<std::string> BossStagePlan::ReadStatueLives(const int32_t statue,
                                                          BossStage& stage) {
  int32_t life = statue;
  const wz::MobTemplate* mob = FindBossStageMob(life);
  while (true) {
    const std::span<const BossStageLife> lives =
        std::span(stage.lives).first(stage.life_count);
    if (std::ranges::contains(lives, life, &BossStageLife::template_id)) {
      return std::format("statue life {} appears twice in the list of {}",
                         life, stage.opener);
    }
    if (stage.life_count == stage.lives.size()) {
      return std::format("the list of {} passes {} statue lives",
                         stage.opener, kMaxBossStageLives);
    }
    const int64_t full_hp = MobFullHp(*mob);
    if (full_hp <= 0) {
      return std::format("statue life {} has no max HP", life);
    }
    stage.lives[stage.life_count++] =
        BossStageLife{.template_id = life, .full_hp = full_hp};
    const std::span<const int32_t> revives = mob->revives();
    if (revives.empty()) {
      return std::nullopt;
    }
    const wz::MobTemplate* child = FindBossStageMob(revives.front());
    if (revives.size() != 1 || child == nullptr) {
      return std::format("statue life {} revives {} templates, it needs one",
                         life, revives.size());
    }
    if (!IsBossStageBoss(*child)) {
      if (!AddDummy(revives.front())) {
        return std::format("the dummies pass {}", kMaxBossDummies);
      }
      return std::nullopt;
    }
    if (HasBossStageHpTag(*child)) {
      return std::format("statue life {} revives the HP bar {}", life,
                         revives.front());
    }
    life = revives.front();
    mob = child;
  }
}

std::optional<std::string> BossStagePlan::ReadFinalLives(
    const int32_t final_boss) {
  int32_t life = final_boss;
  const wz::MobTemplate* mob = FindBossStageMob(life);
  while (true) {
    if (final_life_count_ == final_lives_.size()) {
      return std::format("the final boss {} passes {} lives", final_boss,
                         kMaxBossFinalLives);
    }
    final_lives_[final_life_count_++] = life;
    const std::span<const int32_t> revives = mob->revives();
    if (revives.empty()) {
      return std::nullopt;
    }
    const wz::MobTemplate* child = FindBossStageMob(revives.front());
    if (revives.size() != 1 || child == nullptr || !IsBossStageBoss(*child) ||
        !HasBossStageHpTag(*child)) {
      return std::format(
          "final boss life {} revives something other than one next life",
          life);
    }
    life = revives.front();
    mob = child;
  }
}

}
