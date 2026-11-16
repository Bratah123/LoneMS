#ifndef LONEMS_GAME_MOB_ELITE_MOB_ELITE_STAGE_H_
#define LONEMS_GAME_MOB_ELITE_MOB_ELITE_STAGE_H_

#include <cstdint>

namespace lonems::game::mob {

// CField +0x1818 m_nEliteState, KMST ELITE_STAGE_*. Stage 1 looks like 0
enum class EliteStage : uint32_t {
  kNone = 0,
  kEliteSummon = 1,
  kSpecialEliteSummon = 2,
  kBonus = 3,
};

// CWvsContext::OnEliteMobWMI 0x16AF170 modes, KMST ELITE_NOTICE_*
enum class EliteMobNoticeMode : uint8_t {
  kSummon = 0,
  kRemove = 1,
  kRenew = 2,
};

}  // namespace lonems::game::mob

#endif  // LONEMS_GAME_MOB_ELITE_MOB_ELITE_STAGE_H_
