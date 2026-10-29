#ifndef LONEMS_USER_DIRECTION_MODE_H_
#define LONEMS_USER_DIRECTION_MODE_H_

#include <cstdint>

namespace lonems::user {

// CInGameDirectionEvent m_nForcedFlip. CUser::OnResolveMoveAction 0x1421AC0
// faces left below 0 and right above 0, and 0 leaves the facing alone
enum class InGameForcedFlip : int32_t {
  kNone = 0,
  kLeft = -1,
  kRight = 1,
};

}  // namespace lonems::user

#endif  // LONEMS_USER_DIRECTION_MODE_H_
