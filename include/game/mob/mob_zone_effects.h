#ifndef LONEMS_GAME_MOB_MOB_ZONE_EFFECTS_H_
#define LONEMS_GAME_MOB_MOB_ZONE_EFFECTS_H_

#include <chrono>
#include <cstdint>
#include <vector>

namespace lonems::user {
class User;
}

namespace lonems::game::field {
class Field;
}

namespace lonems::game::mob {

enum class MobZoneRecovery : uint8_t {
  kHeal,
  kConsume,
};

inline constexpr int32_t kMobZoneFullRecoveryRate = 100;

struct MobZoneDrainTarget {
  uint32_t character_id = 0;
  int32_t drain = 0;
};

class MobZoneDrain {
 public:
  void Update(field::Field& field, std::chrono::steady_clock::time_point now);

 private:
  void Drain(field::Field& field);

  std::chrono::steady_clock::time_point next_drain_;
  std::vector<MobZoneDrainTarget> targets_;
};

[[nodiscard]] int32_t MobZoneRecoveryRate(const field::Field& field,
                                          const user::User& user,
                                          MobZoneRecovery recovery);

}  // namespace lonems::game::mob

#endif
