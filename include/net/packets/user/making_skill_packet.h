#ifndef LONEMS_NET_PACKETS_USER_MAKING_SKILL_PACKET_H_
#define LONEMS_NET_PACKETS_USER_MAKING_SKILL_PACKET_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::net::packets::making_skill {

// CMakingProgressDlg::OnResult 0x1075750 results (KMST MakingRes_* minus 4)
enum class MakingResult : int32_t {
  // result/2 effect
  kSuccessSoSo = 21,
  // result/1 effect
  kSuccessGood = 22,
  // result/0 effect
  kSuccessCool = 23,
  // StringPool 12723, replaced by the client's own reason when it has one
  kFailUnknown = 24,
  // StringPool 8453 "Item crafting failed."
  kFailProb = 25,
  // StringPool 8455, the extractor was turned off
  kFailNoDecomposer = 26,
  // StringPool 8454, the extractor's owner cannot take more mesos
  kFailMesoOverflow = 27,
  // StringPool 8456
  kFailTooHighFee = 28,
  // StringPool 6640
  kFailNotEnoughMeso = 29,
};

// is_success_making_result 0xA35530
[[nodiscard]] constexpr bool IsSuccessMakingResult(const MakingResult result) {
  return result == MakingResult::kSuccessSoSo ||
         result == MakingResult::kSuccessGood ||
         result == MakingResult::kSuccessCool;
}

struct MakingSkillResult {
  uint32_t character_id = 0;
  int32_t recipe_id = 0;
  MakingResult result = MakingResult::kFailUnknown;
  // Read only on a success
  int32_t item_id = 0;
  int32_t count = 0;
  // The proficiency the record actually gained
  int32_t inc_proficiency = 0;
};

// LP 470, CUser::OnMakingSkillResult 0x141F2B0. Unlocks the crafting dialog
[[nodiscard]] OutPacket UserMakingSkillResult(const MakingSkillResult& result);
// The Meister aura of a level 12 craft, for the field
[[nodiscard]] OutPacket UserMakingMeisterSkillEff(uint32_t character_id,
                                                  bool on,
                                                  int32_t meister_skill_id);
// LP 684, CUserLocal::OnMirrorStudyUIOpen 0x148C220. CP 548 echoes the grade
[[nodiscard]] OutPacket MirrorStudyUiOpen(int32_t skill_id, int32_t grade,
                                          int32_t inc_mastery, bool level_up);
// LP 203, CWvsContext::OnCoolTimeSet 0x16753C0: the recipe's next craft time
[[nodiscard]] OutPacket CoolTimeSet(int32_t key, int64_t over_unix_millis);

}  // namespace lonems::net::packets::making_skill

#endif  // LONEMS_NET_PACKETS_USER_MAKING_SKILL_PACKET_H_
