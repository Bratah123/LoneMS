#ifndef LONEMS_USER_DIRECTION_MODE_H_
#define LONEMS_USER_DIRECTION_MODE_H_

#include <cstdint>

namespace lonems::user {

// m_nForcedFlip, CUser::OnResolveMoveAction 0x1421AC0: 0 keeps the facing
enum class InGameForcedFlip : int32_t {
  kNone = 0,
  kLeft = -1,
  kRight = 1,
};

// CUserLocal::SetInGameForcedInput 0x14CD8B0: 1-4 held, 5-8 fire once
enum class InGameForcedInput : int32_t {
  kNone = 0,
  kLeft = 1,
  kRight = 2,
  kUp = 3,
  kDown = 4,
  kJumpLeft = 5,
  kJumpRight = 6,
  kJumpUp = 7,
  kDownJump = 8,
};

// CInGameDirectionEvent::UpdateForcedMove 0x8F74A0: up and down need a ladder
enum class InGameForcedMove : int32_t {
  kLeft = 1,
  kRight = 2,
  kUp = 3,
  kDown = 4,
};

// LP 600 set 1 tail, CUserLocal::OnSetInGameDirectionMode 0x1504C60
struct InGameDirectionFrame {
  // 0x1504C9A: nonzero calls CWvsContext::SetInGameBlackFrame
  bool black_frame = false;
  // 0x1504CA7: SetInGameBlackFrame's second argument (1 for Zero jobs)
  uint8_t frame_arg = 0;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_DIRECTION_MODE_H_
