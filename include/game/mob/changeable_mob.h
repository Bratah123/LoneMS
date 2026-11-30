#ifndef LONEMS_GAME_MOB_CHANGEABLE_MOB_H_
#define LONEMS_GAME_MOB_CHANGEABLE_MOB_H_

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "game/constants/mob/changeable_mob_constants.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

// Which row set a Mob.wz changeableMob template scales by
enum class ChangeableMobKind : uint8_t {
  kNormal,
  // Mob.wz changeableMob_Type partyQuestBoss, a value only the server reads
  kPartyQuestBoss,
  // A mob the party protects. It keeps the unbuffed normal rows
  kEscort,
};

// One level band of data/mob/changeable_mob.toml
struct ChangeableMobRow {
  int32_t level = 0;
  wz::MobScaledStats stats;
};

// A [[typed]] row: changeableMob_Type names on a percent of the level's row
struct ChangeableMobTypedRate {
  std::string type;
  // Set instead of type for a templates = [...] entry
  int32_t template_id = 0;
  ChangeableMobKind kind = ChangeableMobKind::kNormal;
  int32_t hp = 100;
  int32_t exp = 100;
  int32_t attack = 100;
  // HP and EXP also scale by the template's own maxHP and exp against this
  int32_t reference = 0;
};

struct ChangeableMobLoadResult {
  size_t row_count = 0;
  std::vector<std::string> errors;
};

// Server-only stats by level. The client shows the ForcedMobStat it gets
class ChangeableMobTable {
 public:
  [[nodiscard]] static ChangeableMobLoadResult Load(
      const std::filesystem::path& path);
  [[nodiscard]] static const ChangeableMobTable& Get();

  // The highest band at or below the level, else the lowest. Null when empty
  [[nodiscard]] const ChangeableMobRow* Find(ChangeableMobKind kind,
                                             int32_t level,
                                             bool buffed_rows) const;
  [[nodiscard]] std::span<const ChangeableMobRow> rows(ChangeableMobKind kind,
                                                       bool buffed_rows) const;
  // The typed rate of a changeableMob_Type, null for an untyped template
  [[nodiscard]] const ChangeableMobTypedRate* FindTyped(
      std::string_view type) const;
  [[nodiscard]] const ChangeableMobTypedRate* FindTypedTemplate(
      int32_t template_id) const;
  // The rate a templates list gives the template id, else the type's rate
  [[nodiscard]] const ChangeableMobTypedRate* FindTyped(
      const wz::MobTemplate& mob_template) const;

 private:
  // Sorted by level
  std::vector<ChangeableMobRow> normal_;
  std::vector<ChangeableMobRow> boss_;
  std::vector<ChangeableMobRow> buffed_normal_;
  std::vector<ChangeableMobRow> buffed_boss_;
  std::vector<ChangeableMobTypedRate> typed_;
  // Sorted by template id
  std::vector<ChangeableMobTypedRate> typed_templates_;
};

[[nodiscard]] std::filesystem::path ChangeableMobPathFromEnvironment();
[[nodiscard]] ChangeableMobKind ChangeableMobKindOf(
    const wz::MobTemplate& mob_template);

struct ChangeableMobModifiers {
  int32_t hp_rate = 0;
  int32_t attack_rate = 0;
  int32_t defense_rate = 0;
  bool use_boss_flag = false;
  // The [[buffed_normal]] and [[buffed_boss]] rows
  bool buffed_rows = false;
  int32_t lowest_row_level = constants::kPartyQuestLowestChangeableRowLevel;
};

// The buffed rows from level 30 while buffed channels are on, else the plain
[[nodiscard]] ChangeableMobModifiers BuffedRowModifiers();

[[nodiscard]] std::shared_ptr<const wz::MobTemplate> ScaleChangeableMob(
    const wz::MobTemplate& base, int32_t level,
    const ChangeableMobModifiers& modifiers, bool ignore_changeable_flag);

// One owned template per scaled template at a party quest's level
class ChangeableMobScaler {
 public:
  explicit ChangeableMobScaler(int32_t level,
                               ChangeableMobModifiers modifiers = {})
      : level_(level), modifiers_(modifiers) {}

  [[nodiscard]] int32_t level() const { return level_; }
  [[nodiscard]] const ChangeableMobModifiers& modifiers() const {
    return modifiers_;
  }
  [[nodiscard]] std::shared_ptr<const wz::MobTemplate> FindScaled(
      int32_t template_id) const;
  // Null for an unlisted template without changeableMob, or no row
  [[nodiscard]] std::shared_ptr<const wz::MobTemplate> Scale(
      const wz::MobTemplate& base);
  // The template's stats as given, past every table cap. False when full
  [[nodiscard]] bool SetFixedStats(const wz::MobTemplate& base,
                                   const wz::MobScaledStats& stats);

 private:
  int32_t level_;
  ChangeableMobModifiers modifiers_;
  std::vector<std::shared_ptr<const wz::MobTemplate>> cache_;
};

}  // namespace lonems::game::mob

#endif  // LONEMS_GAME_MOB_CHANGEABLE_MOB_H_
