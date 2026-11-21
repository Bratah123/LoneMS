#ifndef LONEMS_GAME_SKILL_AREA_DOT_REQUEST_H_
#define LONEMS_GAME_SKILL_AREA_DOT_REQUEST_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "game/constants/skill/skill_constants.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/skill/skill_id.h"
#include "net/packet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// CP 146, which TryDoingMagicAttack 0x14FAE10 sends before its CP 107
struct CreateAreaDotRequest {
  int32_t skill_id = 0;
  // ATTACKINFO +20, the delay of the target that rolled the area
  uint32_t delay = 0;
  std::array<field::AffectedAreaRect, constants::kMaxAreaDotRects> rects{};
  size_t rect_count = 0;

  [[nodiscard]] std::span<const field::AffectedAreaRect> rect_list() const {
    return std::span(rects).first(rect_count);
  }
  // Keeps the first kMaxAreaDotRects. False on a short packet or extra bytes
  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// How each CP 146 rect must sit against its ticket's box
enum class AreaDotRectRule : uint8_t {
  // Ignite: the rect's centre near a mob the attack hit
  kCenterNearBox,
  // GetFootholdRange 0x172F720 ends {x1, y1, x2, y2}, the sender clips only x
  kFootholdSegment,
};

struct AreaDotRequestLimits {
  // Areas of the skill one caster keeps, the oldest goes first
  size_t max_own_areas = 0;
  AreaDotRectRule rect_rule = AreaDotRectRule::kCenterNearBox;
  // How far the rule lets a rect lie left or right of the box
  int32_t side_slack = constants::kAreaDotRequestRectSlack;
  // How far the rule lets a rect lie above or below the box
  int32_t height_slack = constants::kAreaDotRequestRectSlack;
  // LP 846 option, AFFECTEDAREA+0x74: this skill's level, 0 for none
  int32_t option_skill_id = 0;
};

// A CP 146 waiting for the attack sent after it, its rects in the shared list
struct HeldAreaDotRequest {
  int32_t skill_id = 0;
  uint32_t first_rect = 0;
  uint32_t rect_count = 0;
  std::chrono::steady_clock::time_point received;
};

struct HeldAreaDotRequests {
  std::vector<HeldAreaDotRequest> requests;
  std::vector<field::AffectedAreaRect> rects;

  void Clear() {
    requests.clear();
    rects.clear();
  }
};

// The newest held CP 146s of the skill, at most requests, against the box
void PlaceHeldAreaDots(user::User& user, int32_t area_skill_id,
                       const field::AffectedAreaRect& box, size_t requests,
                       std::chrono::steady_clock::time_point now);

// Static init only, before FreezeSkillHandlers
void RegisterAreaDotRequest(int32_t skill_id, AreaDotRequestLimits limits);
// Sorts the table. False on a duplicate or an id Skill.wz lacks
[[nodiscard]] bool FreezeAreaDotRequests();

// Holds it for PlaceHeldAreaDots. Not exclusive, no reply
void OnUserCreateAreaDotRequest(user::User& user,
                                const CreateAreaDotRequest& request,
                                std::chrono::steady_clock::time_point now);

}  // namespace lonems::game::skill

#define LONEMS_AREA_DOT_REQUEST_CONCAT_INNER(a, b) a##b
#define LONEMS_AREA_DOT_REQUEST_CONCAT(a, b) \
  LONEMS_AREA_DOT_REQUEST_CONCAT_INNER(a, b)
#define LONEMS_AREA_DOT_REQUEST_IMPL(skill_id, counter, ...)         \
  [[maybe_unused]] static const bool LONEMS_AREA_DOT_REQUEST_CONCAT( \
      kLoneMSAreaDotRequestRegistered, counter) = [] {               \
    ::lonems::game::skill::RegisterAreaDotRequest(                   \
        ::lonems::game::skill::SkillIdValue(skill_id),               \
        ::lonems::game::skill::AreaDotRequestLimits __VA_ARGS__);    \
    return true;                                                     \
  }()
#define LONEMS_AREA_DOT_REQUEST(skill_id, ...) \
  LONEMS_AREA_DOT_REQUEST_IMPL(skill_id, __COUNTER__, __VA_ARGS__)

#endif  // LONEMS_GAME_SKILL_AREA_DOT_REQUEST_H_
