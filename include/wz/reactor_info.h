#ifndef LONEMS_WZ_REACTOR_INFO_H_
#define LONEMS_WZ_REACTOR_INFO_H_

#include <cstddef>
#include <cstdint>
#include <memory>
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
};

struct ReactorState {
  int32_t state = 0;
  int32_t timeout = 0;
  int32_t repeat = 0;
  std::span<const ReactorEvent> events;
};

namespace detail {

struct ReactorInfoData {
  const WzPackage* package = nullptr;
  std::vector<ReactorState> states;
  std::vector<ReactorEvent> events;
  std::vector<int32_t> ints;
};

}  // namespace detail

class ReactorTemplate {
 public:
  [[nodiscard]] int32_t template_id() const noexcept { return template_id_; }

#define LONEMS_REACTOR_GETTER(accessor, key) \
  [[nodiscard]] int32_t accessor() const noexcept { return accessor##_; }
  LONEMS_REACTOR_INFO_INTS(LONEMS_REACTOR_GETTER)
#undef LONEMS_REACTOR_GETTER

  [[nodiscard]] std::string_view name() const noexcept {
    return ResolveString(name_offset_);
  }
  [[nodiscard]] std::string_view info() const noexcept {
    return ResolveString(info_offset_);
  }
  [[nodiscard]] std::string_view view_name() const noexcept {
    return ResolveString(view_name_offset_);
  }
  [[nodiscard]] std::string_view action() const noexcept {
    return ResolveString(action_offset_);
  }
  [[nodiscard]] int32_t quest() const noexcept { return quest_; }
  // From the linked reactor when info/link is set (linked images have none)
  [[nodiscard]] std::span<const ReactorState> states() const noexcept {
    return state_count_ == 0
               ? std::span<const ReactorState>{}
               : std::span<const ReactorState>{
                     data_->states.data() + state_offset_, state_count_};
  }

 private:
  friend class ReactorInfo;

  [[nodiscard]] std::string_view ResolveString(
      const uint32_t offset) const noexcept {
    return offset == 0 ? std::string_view{} : data_->package->string(offset);
  }

  const detail::ReactorInfoData* data_ = nullptr;
  int32_t template_id_ = 0;
#define LONEMS_REACTOR_MEMBER(accessor, key) int32_t accessor##_ = 0;
  LONEMS_REACTOR_INFO_INTS(LONEMS_REACTOR_MEMBER)
#undef LONEMS_REACTOR_MEMBER
  int32_t quest_ = 0;
  uint32_t name_offset_ = 0;
  uint32_t info_offset_ = 0;
  uint32_t view_name_offset_ = 0;
  uint32_t action_offset_ = 0;
  uint32_t state_offset_ = 0;
  uint16_t state_count_ = 0;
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
      const int32_t template_id) const noexcept {
    size_t len = reactor_ids_.size();
    if (len == 0) {
      return nullptr;
    }
    const int32_t* base = reactor_ids_.data();
    while (len > 1) {
      const size_t half = len >> 1;
      base += (base[half] <= template_id) ? half : 0;
      len -= half;
    }
    return *base == template_id
               ? &reactors_[static_cast<size_t>(base - reactor_ids_.data())]
               : nullptr;
  }
  [[nodiscard]] std::span<const ReactorTemplate> reactors() const {
    return reactors_;
  }

 private:
  ReactorInfo() = default;

  std::vector<int32_t> reactor_ids_;
  std::vector<ReactorTemplate> reactors_;
  std::unique_ptr<detail::ReactorInfoData> data_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_REACTOR_INFO_H_
