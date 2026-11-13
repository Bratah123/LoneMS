#ifndef LONEMS_GAME_SKILL_RESISTANCE_XENON_XENON_H_
#define LONEMS_GAME_SKILL_RESISTANCE_XENON_XENON_H_

#include <cstdint>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::game::combat {
struct ForceAtomInfo;
}  // namespace lonems::game::combat

namespace lonems::game::skill {

// CTS 298 SurplusSupply n, the Xenon gauge
[[nodiscard]] int32_t GetSurplusSupply(const user::User& user);
// CUISurplus::getMaxGauge 0x1326BE0: 0 outside the Xenon jobs
[[nodiscard]] int32_t GetSurplusSupplyMax(int32_t job);
// LP 45 of SurplusSupply clamped to the job's cap, only when it changes
void SetSurplusSupply(user::User& user, int32_t value);
// Adds amount, clamped to 0 and the cap
void ChargeSurplusSupply(user::User& user, int32_t amount);

// A Pinpoint Salvo rocket or Aegis missile, LP 411 types 6 and 5
[[nodiscard]] combat::ForceAtomInfo MakeXenonForceAtom(
    const field::Field& field, int32_t angle_min, int32_t angle_max,
    int32_t start_delay_ms);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_RESISTANCE_XENON_XENON_H_
