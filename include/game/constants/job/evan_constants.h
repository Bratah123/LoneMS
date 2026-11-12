#ifndef LONEMS_GAME_CONSTANTS_JOB_EVAN_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_EVAN_CONSTANTS_H_

#include <cstdint>

namespace lonems::game::constants {

// CDragon::NeedToTalk 0x6EA550 creates this local CNpc, CP 134 names it
inline constexpr int32_t kMirNpcTemplateId = 1013000;

// A new Evan wakes in the first dream field
inline constexpr int32_t kEvanStartFieldId = 900010000;

// FieldFactory 0x7BBB60 builds CField_NoDragon, DoActiveSkill 0x154CF24
inline constexpr int32_t kFieldTypeNoDragon = 28;
// DoActiveSkill_Glide 0x1532C80 refuses a glide start on this CField+860 bit
inline constexpr uint32_t kFieldOptRocketBoosterLimit = 0x800000;
// DoActiveSkill_Glide skips the rocket booster limit in this field type
inline constexpr int32_t kDragonGlideLimitExemptFieldType = 36;

// CP 513 and LP 559 mode, DoActiveSkill_Glide and ResetEvanDragonGlide
enum class DragonGlideMode : uint32_t {
  kStart = 0,
  kEnd = 1,
};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_EVAN_CONSTANTS_H_
