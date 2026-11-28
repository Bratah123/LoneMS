#ifndef LONEMS_GAME_MOB_MOB_GEOMETRY_H_
#define LONEMS_GAME_MOB_MOB_GEOMETRY_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "game/field/field_state.h"
#include "game/mob/mob_skill.h"

namespace lonems::wz {
class MobTemplate;
}

namespace lonems::game::mob {

class Mob;

inline constexpr size_t kMaxMobGeometryAttacks = 10;

// CMob::DoAttack 0xAE04D0 -> attack entries selected by template type
enum class MobAttackShape : int32_t { kRectangle = 0, kArea = 3, kGround = 6 };

struct MobAttackRange {
  MobRect rect;
  int32_t start = 0;
  int32_t area_count = 0;
  int32_t attack_count = 0;
  int32_t attack_after = 0;
  int32_t rand_delay_attack = 0;
  bool only_fsm = false;
};

struct MobGeometry {
  int32_t template_id = 0;
  MobRect body;
  std::array<MobAttackRange, kMaxMobGeometryAttacks> attacks{};
};

// Startup only, before any mob spawns. False when a rect is missing or invalid
[[nodiscard]] bool LoadMobGeometry(int32_t template_id);
[[nodiscard]] const MobGeometry* FindMobGeometry(int32_t template_id);
// Startup only. A reach body without the attack guard a geometry brings
[[nodiscard]] bool LoadMobBody(int32_t template_id);
[[nodiscard]] std::optional<MobRect> GetMobBody(const Mob& mob);
[[nodiscard]] std::optional<MobRect> ReadMobTemplateBody(
    const wz::MobTemplate& mob);
[[nodiscard]] std::optional<MobRect> GetMobLocalBody(const Mob& mob);
[[nodiscard]] MobRect PlaceMobBody(const Mob& mob, const MobRect& local_body);
// The nearest point of the body to origin, or the mob's own point without one
[[nodiscard]] field::FieldPoint GetMobTargetPoint(const Mob& mob,
                                                  field::FieldPoint origin);

}  // namespace lonems::game::mob

#endif
