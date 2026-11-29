#include "wz/reactor_info.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "util/find.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/wz_loader.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

// Reactor.wz events number their args 0 to 14 at most
constexpr int32_t kMaxReactorEventArgs = 32;
constexpr int32_t kTypelessReactorEventC23E10 = -1;

// 15 events (2519000's key) store a number arg as a string
std::optional<int32_t> EventArgValue(const WzProperty arg) {
  if (arg.type() == WzNodeType::kInt) {
    return arg.GetInt(0);
  }
  if (arg.type() == WzNodeType::kString) {
    return util::ParseInt32(arg.GetString());
  }
  return std::nullopt;
}

WzProperty FirstOf(WzProperty parent, const std::string_view key,
                   const std::string_view fallback_key) {
  const WzProperty found = parent[key];
  return found ? found : parent[fallback_key];
}

}  // namespace

ReactorInfo ReactorInfo::Load(const WzPackage& reactor_wz) {
  ReactorInfo info;
  std::vector<Range> template_states;
  std::vector<Range> state_events;
  std::vector<Range> event_args;
  std::vector<Range> event_skills;
  for (const WzProperty image : reactor_wz.root()) {
    const std::optional<int32_t> template_id = ParseImageId(image.name());
    if (!template_id) {
      continue;
    }
    ReactorTemplate reactor;
    reactor.template_id_ = *template_id;
    reactor.property_ = image;
    const WzProperty reactor_info = image["info"];
#define LONEMS_REACTOR_LOAD(accessor, key) \
  reactor.accessor##_ = reactor_info.GetInt(key, 0);
    LONEMS_REACTOR_INFO_INTS(LONEMS_REACTOR_LOAD)
#undef LONEMS_REACTOR_LOAD
#define LONEMS_REACTOR_LOAD(accessor, key) \
  reactor.accessor##_ = reactor_info[key].GetString();
    LONEMS_REACTOR_INFO_STRINGS(LONEMS_REACTOR_LOAD)
#undef LONEMS_REACTOR_LOAD
    reactor.action_ = image["action"].GetString();
    reactor.quest_ = image.GetInt("quest", 0);

    const size_t first_state = info.states_.size();
    for (const WzProperty state : image) {
      const std::optional<int32_t> state_id = util::ParseInt32(state.name());
      if (!state_id || state.type() != WzNodeType::kDirectory) {
        continue;
      }
      const WzProperty event_dir = state["event"];
      const size_t first_event = info.events_.size();
      for (const WzProperty event : event_dir) {
        if (event.type() != WzNodeType::kDirectory) {
          continue;
        }
        const size_t first_arg = info.ints_.size();
        // By name: nine events list "2" or "1" before "0", absent ones are 0
        for (const WzProperty arg : event) {
          const std::optional<int32_t> slot = util::ParseInt32(arg.name());
          if (!slot || *slot < 0 || *slot >= kMaxReactorEventArgs) {
            continue;
          }
          const std::optional<int32_t> value = EventArgValue(arg);
          if (!value) {
            continue;
          }
          const size_t at = first_arg + static_cast<size_t>(*slot);
          if (info.ints_.size() <= at) {
            info.ints_.resize(at + 1, 0);
          }
          info.ints_[at] = *value;
        }
        event_args.push_back(
            {.offset = first_arg, .count = info.ints_.size() - first_arg});
        const size_t first_skill = info.ints_.size();
        for (const WzProperty skill : event["activeSkillID"]) {
          info.ints_.push_back(skill.GetInt(0));
        }
        event_skills.push_back(
            {.offset = first_skill, .count = info.ints_.size() - first_skill});
        const WzProperty click_area = event["clickArea"];
        info.events_.push_back({
            .type = event.GetInt("type", kTypelessReactorEventC23E10),
            .state = event.GetInt("state", 0),
            .lt = event["lt"].GetVector(),
            .rb = event["rb"].GetVector(),
            .message = FirstOf(event, "Message", "message").GetString(),
            .args = {},
            .active_skill_ids = {},
            .click_lt = click_area["lt"].GetVector(),
            .click_rb = click_area["rb"].GetVector(),
            .has_click_area = static_cast<bool>(click_area),
        });
      }
      state_events.push_back(
          {.offset = first_event, .count = info.events_.size() - first_event});
      info.states_.push_back({
          .state = *state_id,
          .timeout = FirstOf(event_dir, "timeOut", "timeout").GetInt(0),
          .repeat = state.GetInt("repeat", 0),
          .events = {},
      });
    }
    template_states.push_back(
        {.offset = first_state, .count = info.states_.size() - first_state});
    info.reactors_.push_back(reactor);
  }

  info.reactors_.shrink_to_fit();
  info.states_.shrink_to_fit();
  info.events_.shrink_to_fit();
  info.ints_.shrink_to_fit();
  for (size_t i = 0; i < info.events_.size(); ++i) {
    info.events_[i].args = Slice(info.ints_, event_args[i]);
    info.events_[i].active_skill_ids = Slice(info.ints_, event_skills[i]);
  }
  for (size_t i = 0; i < info.states_.size(); ++i) {
    info.states_[i].events = Slice(info.events_, state_events[i]);
  }
  for (size_t i = 0; i < info.reactors_.size(); ++i) {
    info.reactors_[i].states_ = Slice(info.states_, template_states[i]);
  }
  std::ranges::sort(info.reactors_, {}, &ReactorTemplate::template_id_);
  for (size_t i = 0; i + 1 < info.reactors_.size(); ++i) {
    if (info.reactors_[i].template_id_ == info.reactors_[i + 1].template_id_) {
      throw std::runtime_error(
          std::format("Reactor.wz reactor {} appears twice",
                      info.reactors_[i].template_id_));
    }
  }
  std::vector<std::span<const ReactorState>> resolved;
  resolved.reserve(info.reactors_.size());
  for (const ReactorTemplate& reactor : info.reactors_) {
    if (reactor.link_ == 0 || !reactor.states_.empty()) {
      resolved.push_back(reactor.states_);
      continue;
    }
    const ReactorTemplate* target = info.GetReactorTemplate(reactor.link_);
    if (target == nullptr) {
      throw std::runtime_error(
          std::format("Reactor.wz reactor {} links to missing reactor {}",
                      reactor.template_id_, reactor.link_));
    }
    resolved.push_back(target->states_);
  }
  for (size_t i = 0; i < info.reactors_.size(); ++i) {
    info.reactors_[i].states_ = resolved[i];
  }
  return info;
}

const ReactorTemplate* ReactorInfo::GetReactorTemplate(
    const int32_t template_id) const {
  return util::FindSorted(reactors_, template_id,
                          &ReactorTemplate::template_id_);
}

const ReactorInfo& ReactorInfo::Get() { return GameData::Get().reactor_info(); }

}  // namespace lonems::wz
