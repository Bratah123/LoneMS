#ifndef LONEMS_USER_PROFESSION_PROFESSION_STATE_H_
#define LONEMS_USER_PROFESSION_PROFESSION_STATE_H_

#include <chrono>
#include <optional>

#include "game/profession/gather.h"
#include "game/profession/making.h"
#include "game/profession/profession.h"

namespace lonems::user {

// The gather claim, the gauge, the study and the request limits. Never saved
struct ProfessionState {
  std::optional<game::profession::GatherSession> gather;
  std::optional<game::profession::MakingGauge> making_gauge;
  std::optional<game::profession::MirrorStudy> mirror_study;
  // CWvsContext +0x784C, which starts at 0 on every login
  bool meister_effect_on = false;
  std::chrono::steady_clock::time_point last_making_effect_relay;
  // OnStartMakingSkill 0x14BFF50 relays a second Extract effect
  std::chrono::steady_clock::time_point last_making_extract_relay;
  std::chrono::steady_clock::time_point last_making_action_relay;
  std::chrono::steady_clock::time_point last_meister_toggle;
  std::chrono::steady_clock::time_point last_decomposer_request;
  // CP 287 and CP 288 skip CanSendExclRequest
  std::chrono::steady_clock::time_point last_item_pot_request;
  std::chrono::steady_clock::time_point next_update;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_PROFESSION_PROFESSION_STATE_H_
