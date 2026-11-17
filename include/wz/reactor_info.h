#ifndef LONEMS_WZ_REACTOR_INFO_H_
#define LONEMS_WZ_REACTOR_INFO_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "wz/wz_package.h"

namespace lonems::wz {

#define LONEMS_REACTOR_INFO_INTS(F)          \
  F(level, "level")                          \
  F(reset_time, "resetTime")                 \
  F(activate_by_touch, "activateByTouch")    \
  F(not_hitable, "notHitable")               \
  F(remove_in_field_set, "removeInFieldSet") \
  F(not_fatigue, "notFatigue")               \
  F(dc_mark, "dcMark")                       \
  F(back_tile, "backTile")                   \
  F(front_tile, "frontTile")                 \
  F(forced_view_name, "forcedViewName")      \
  F(act_mark, "actMark")                     \
  F(link, "link")

#define LONEMS_REACTOR_INFO_STRINGS(F) \
  F(name, "name")                      \
  F(info, "info")                      \
  F(view_name, "viewName")

// One Reactor.wz <state>/event/<n>: hit type, the state it leads to, and its
// numbered arguments (item id and count for item events)
struct ReactorEvent {
  int32_t type = 0;
  int32_t state = 0;
  WzVector lt;
  WzVector rb;
  std::string_view message;
  std::span<const int32_t> args;
  std::span<const int32_t> active_skill_ids;
  // CheckClick 0xC20C50: the user stands inside clickArea lt / rb when set
  WzVector click_lt;
  WzVector click_rb;
  bool has_click_area = false;
};

struct ReactorState {
  int32_t state = 0;
  int32_t timeout = 0;
  int32_t repeat = 0;
  std::span<const ReactorEvent> events;
};

class ReactorTemplate {
 public:
  [[nodiscard]] int32_t template_id() const { return template_id_; }

#define LONEMS_REACTOR_GETTER(accessor, key) \
  [[nodiscard]] int32_t accessor() const { return accessor##_; }
  LONEMS_REACTOR_INFO_INTS(LONEMS_REACTOR_GETTER)
#undef LONEMS_REACTOR_GETTER
#define LONEMS_REACTOR_GETTER(accessor, key) \
  [[nodiscard]] std::string_view accessor() const { return accessor##_; }
  LONEMS_REACTOR_INFO_STRINGS(LONEMS_REACTOR_GETTER)
#undef LONEMS_REACTOR_GETTER

  [[nodiscard]] std::string_view action() const { return action_; }
  [[nodiscard]] int32_t quest() const { return quest_; }
  // From the linked reactor when info/link is set (linked images have none)
  [[nodiscard]] std::span<const ReactorState> states() const { return states_; }

  [[nodiscard]] WzProperty property() const { return property_; }

 private:
  friend class ReactorInfo;

  int32_t template_id_ = 0;
#define LONEMS_REACTOR_MEMBER(accessor, key) int32_t accessor##_ = 0;
  LONEMS_REACTOR_INFO_INTS(LONEMS_REACTOR_MEMBER)
#undef LONEMS_REACTOR_MEMBER
#define LONEMS_REACTOR_MEMBER(accessor, key) std::string_view accessor##_;
  LONEMS_REACTOR_INFO_STRINGS(LONEMS_REACTOR_MEMBER)
#undef LONEMS_REACTOR_MEMBER
  std::string_view action_;
  int32_t quest_ = 0;
  WzProperty property_;
  std::span<const ReactorState> states_;
};

// Every Reactor.wz/<id>.img. Strings view the package's mapped cache
class ReactorInfo {
 public:
  [[nodiscard]] static ReactorInfo Load(const WzPackage& reactor_wz);
  [[nodiscard]] static const ReactorInfo& Get();

  ReactorInfo(const ReactorInfo&) = delete;
  ReactorInfo& operator=(const ReactorInfo&) = delete;
  ReactorInfo(ReactorInfo&&) noexcept = default;
  ReactorInfo& operator=(ReactorInfo&&) noexcept = default;
  ~ReactorInfo() = default;

  [[nodiscard]] const ReactorTemplate* GetReactorTemplate(
      int32_t template_id) const;
  [[nodiscard]] std::span<const ReactorTemplate> reactors() const {
    return reactors_;
  }

 private:
  ReactorInfo() = default;

  std::vector<ReactorTemplate> reactors_;
  std::vector<ReactorState> states_;
  std::vector<ReactorEvent> events_;
  std::vector<int32_t> ints_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_REACTOR_INFO_H_
