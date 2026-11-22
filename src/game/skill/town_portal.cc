#include "game/skill/town_portal.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string_view>
#include <utility>

#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "user/combat/user_skills.h"
#include "user/user.h"
#include "world/party/party.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// DoActiveSkill_TownPortal 0x153B4B0: CField+860 bit 0x8 -> StringPool 1180
constexpr int32_t kTownPortalFieldLimit = 0x8;
// DoActiveSkill_TownPortal 0x153B4B0 via 0x7810C0: (field / 1000000) % 100 == 9
constexpr int32_t kEventFieldDivisor = 1'000'000;
constexpr int32_t kEventFieldModulus = 100;
constexpr int32_t kEventFieldGroup = 9;
// Map.wz start points and town door points, which no one walks into
constexpr int32_t kStartPointPortalType = 0;
constexpr int32_t kTownPortalPointType = 6;
// CPortalList::FindPortal 0xBD6310 reaches 50 above and below the portal
constexpr int32_t kFindPortalHalfHeight = 50;

}  // namespace

bool IsCastPointNearUser(const user::User& user, const field::FieldPoint point,
                         const int32_t slack) {
  return std::abs(point.x - user.position().x) <= slack &&
         std::abs(point.y - user.position().y) <= slack;
}

bool IsCastPointNearPortal(const wz::FieldTemplate& field,
                           const field::FieldPoint point, const int32_t range) {
  return std::ranges::any_of(field.portals(), [&](const wz::Portal& portal) {
    return portal.type != kStartPointPortalType &&
           portal.type != kTownPortalPointType &&
           std::abs(point.x - portal.x) <= range &&
           std::abs(point.y - portal.y) <= kFindPortalHalfHeight;
  });
}

std::optional<std::string_view> CheckTownPortal(
    const user::User& user, const SkillUseRequest& request) {
  const field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return std::string_view("no field or no cast point");
  }
  const wz::FieldTemplate& map = field->field_template();
  const int32_t town = map.return_map();
  if ((map.field_limit() & kTownPortalFieldLimit) != 0) {
    return std::string_view("the field forbids a town portal");
  }
  if ((field->field_id() / kEventFieldDivisor) % kEventFieldModulus ==
      kEventFieldGroup) {
    return std::string_view("an event field");
  }
  if (field->instance() != nullptr) {
    return std::string_view("an instanced field");
  }
  if (!IsCastPointNearUser(user, *request.point,
                           constants::kTownPortalCastSlack)) {
    return std::string_view("the cast point is far from the user");
  }
  if (IsCastPointNearPortal(map, *request.point,
                            constants::kTownPortalPortalDistance)) {
    return std::string_view("a portal is near the cast point");
  }
  if (town == field->field_id() ||
      std::cmp_equal(town, world::party::kNoFieldId) ||
      wz::FieldInfo::Get().GetField(town) == nullptr) {
    return std::string_view("the field returns to no other field");
  }
  return std::nullopt;
}

void CastTownPortal(user::User& user, const wz::SkillEntry& skill,
                    const int32_t level, const SkillUseRequest& request) {
  const field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return;
  }
  user.skills().OpenTownPortal(
      skill.skill_id(), field->field_template().return_map(), *request.point,
      std::chrono::seconds(skill.GetLevelData(level).time()));
}

}  // namespace lonems::game::skill
