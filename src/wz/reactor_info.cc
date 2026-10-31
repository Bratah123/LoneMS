#include "wz/reactor_info.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <vector>

#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

std::optional<int32_t> ParseNumber(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

uint32_t StringOffset(const std::string_view text, const char* string_base) {
  return text.empty() ? 0U : static_cast<uint32_t>(text.data() - string_base);
}

struct Range {
  size_t offset = 0;
  size_t count = 0;
};

template <typename T>
std::span<const T> Slice(const std::vector<T>& values, const Range& range) {
  return std::span(values).subspan(range.offset, range.count);
}

}  // namespace

ReactorInfo ReactorInfo::Load(const WzPackage& reactor_wz) {
  ReactorInfo info;
  info.data_ = std::make_unique<detail::ReactorInfoData>();
  detail::ReactorInfoData& data = *info.data_;
  data.package = &reactor_wz;
  const char* const string_base =
      reactor_wz.node_count() != 0 ? reactor_wz.string(0).data() : nullptr;

  std::vector<Range> state_events;
  std::vector<Range> event_args;
  std::vector<Range> event_skills;

  for (const WzProperty image : reactor_wz.root()) {
    std::string_view name = image.name();
    if (!name.ends_with(".img")) {
      continue;
    }
    name.remove_suffix(4);
    const std::optional<int32_t> template_id = ParseNumber(name);
    if (!template_id) {
      continue;
    }
    ReactorTemplate reactor;
    reactor.data_ = &data;
    reactor.template_id_ = *template_id;

    WzProperty reactor_info;
    const size_t first_state = data.states.size();
    for (const WzProperty child : image) {
      const std::string_view key = child.name();
      if (key == "info") {
        reactor_info = child;
        continue;
      }
      if (key == "action") {
        reactor.action_offset_ = StringOffset(child.GetString(), string_base);
        continue;
      }
      if (key == "quest") {
        reactor.quest_ = child.GetInt(0);
        continue;
      }
      const std::optional<int32_t> state_id = ParseNumber(key);
      if (!state_id || child.type() != WzNodeType::kDirectory) {
        continue;
      }

      WzProperty event_dir;
      int32_t repeat = 0;
      for (const WzProperty state_child : child) {
        const std::string_view skey = state_child.name();
        if (skey == "event") {
          event_dir = state_child;
        } else if (skey == "repeat") {
          repeat = state_child.GetInt(0);
        }
      }

      int32_t timeout = 0;
      bool has_time_out = false;
      const size_t first_event = data.events.size();
      for (const WzProperty event : event_dir) {
        const std::string_view ekey = event.name();
        if (ekey == "timeOut") {
          timeout = event.GetInt(0);
          has_time_out = true;
          continue;
        }
        if (ekey == "timeout") {
          if (!has_time_out) {
            timeout = event.GetInt(0);
          }
          continue;
        }
        if (event.type() != WzNodeType::kDirectory) {
          continue;
        }
        const size_t first_arg = data.ints.size();
        WzProperty skill_dir;
        int32_t ev_type = 0;
        int32_t ev_state = 0;
        WzVector lt{};
        WzVector rb{};
        std::string_view message;
        bool has_upper_message = false;
        for (const WzProperty prop : event) {
          const std::string_view pkey = prop.name();
          if (ParseNumber(pkey) && prop.type() == WzNodeType::kInt) {
            data.ints.push_back(prop.GetInt(0));
          } else if (pkey == "activeSkillID") {
            skill_dir = prop;
          } else if (pkey == "type") {
            ev_type = prop.GetInt(0);
          } else if (pkey == "state") {
            ev_state = prop.GetInt(0);
          } else if (pkey == "lt") {
            lt = prop.GetVector();
          } else if (pkey == "rb") {
            rb = prop.GetVector();
          } else if (pkey == "Message") {
            message = prop.GetString();
            has_upper_message = true;
          } else if (pkey == "message" && !has_upper_message) {
            message = prop.GetString();
          }
        }
        event_args.push_back(
            {.offset = first_arg, .count = data.ints.size() - first_arg});
        const size_t first_skill = data.ints.size();
        for (const WzProperty skill : skill_dir) {
          data.ints.push_back(skill.GetInt(0));
        }
        event_skills.push_back(
            {.offset = first_skill, .count = data.ints.size() - first_skill});
        data.events.push_back({
            .type = ev_type,
            .state = ev_state,
            .lt = lt,
            .rb = rb,
            .message = message,
            .args = {},
            .active_skill_ids = {},
        });
      }
      state_events.push_back(
          {.offset = first_event, .count = data.events.size() - first_event});
      data.states.push_back({
          .state = *state_id,
          .timeout = timeout,
          .repeat = repeat,
          .events = {},
      });
    }

    if (reactor_info.valid()) {
      for (const WzProperty child : reactor_info) {
        const std::string_view key = child.name();
        switch (key.size()) {
          case 4:
            if (key == "link") {
              reactor.link_ = child.GetInt(0);
            } else if (key == "name") {
              reactor.name_offset_ = StringOffset(child.GetString(), string_base);
            } else if (key == "info") {
              reactor.info_offset_ = StringOffset(child.GetString(), string_base);
            }
            break;
          case 5:
            if (key == "level") {
              reactor.level_ = child.GetInt(0);
            }
            break;
          case 6:
            if (key == "dcMark") {
              reactor.dc_mark_ = child.GetInt(0);
            }
            break;
          case 7:
            if (key == "actMark") {
              reactor.act_mark_ = child.GetInt(0);
            }
            break;
          case 8:
            if (key == "backTile") {
              reactor.back_tile_ = child.GetInt(0);
            } else if (key == "viewName") {
              reactor.view_name_offset_ =
                  StringOffset(child.GetString(), string_base);
            }
            break;
          case 9:
            if (key == "resetTime") {
              reactor.reset_time_ = child.GetInt(0);
            } else if (key == "frontTile") {
              reactor.front_tile_ = child.GetInt(0);
            }
            break;
          case 10:
            if (key == "notHitable") {
              reactor.not_hitable_ = child.GetInt(0);
            } else if (key == "notFatigue") {
              reactor.not_fatigue_ = child.GetInt(0);
            }
            break;
          case 14:
            if (key == "forcedViewName") {
              reactor.forced_view_name_ = child.GetInt(0);
            }
            break;
          case 15:
            if (key == "activateByTouch") {
              reactor.activate_by_touch_ = child.GetInt(0);
            }
            break;
          case 16:
            if (key == "removeInFieldSet") {
              reactor.remove_in_field_set_ = child.GetInt(0);
            }
            break;
          default:
            break;
        }
      }
    }

    const size_t added_states = data.states.size() - first_state;
    if (added_states > std::numeric_limits<uint16_t>::max()) {
      throw std::runtime_error(std::format(
          "Reactor.wz reactor {}: state count overflows uint16", *template_id));
    }
    reactor.state_offset_ = static_cast<uint32_t>(first_state);
    reactor.state_count_ = static_cast<uint16_t>(added_states);
    info.reactors_.push_back(reactor);
  }

  info.reactors_.shrink_to_fit();
  data.states.shrink_to_fit();
  data.events.shrink_to_fit();
  data.ints.shrink_to_fit();
  for (size_t i = 0; i < data.events.size(); ++i) {
    data.events[i].args = Slice(data.ints, event_args[i]);
    data.events[i].active_skill_ids = Slice(data.ints, event_skills[i]);
  }
  for (size_t i = 0; i < data.states.size(); ++i) {
    data.states[i].events = Slice(data.events, state_events[i]);
  }

  std::ranges::sort(info.reactors_, {}, &ReactorTemplate::template_id_);
  for (size_t i = 0; i + 1 < info.reactors_.size(); ++i) {
    if (info.reactors_[i].template_id_ == info.reactors_[i + 1].template_id_) {
      throw std::runtime_error(
          std::format("Reactor.wz reactor {} appears twice",
                      info.reactors_[i].template_id_));
    }
  }
  info.reactor_ids_.resize(info.reactors_.size());
  for (size_t i = 0; i < info.reactors_.size(); ++i) {
    info.reactor_ids_[i] = info.reactors_[i].template_id_;
  }
  info.reactor_ids_.shrink_to_fit();

  struct StateSlice {
    uint32_t offset = 0;
    uint16_t count = 0;
  };
  std::vector<StateSlice> resolved;
  resolved.reserve(info.reactors_.size());
  for (const ReactorTemplate& reactor : info.reactors_) {
    if (reactor.link_ == 0 || reactor.state_count_ != 0) {
      resolved.push_back(
          {.offset = reactor.state_offset_, .count = reactor.state_count_});
      continue;
    }
    const ReactorTemplate* target = info.GetReactorTemplate(reactor.link_);
    if (target == nullptr) {
      throw std::runtime_error(
          std::format("Reactor.wz reactor {} links to missing reactor {}",
                      reactor.template_id_, reactor.link_));
    }
    resolved.push_back(
        {.offset = target->state_offset_, .count = target->state_count_});
  }
  for (size_t i = 0; i < info.reactors_.size(); ++i) {
    info.reactors_[i].state_offset_ = resolved[i].offset;
    info.reactors_[i].state_count_ = resolved[i].count;
  }
  return info;
}

const ReactorInfo& ReactorInfo::Get() { return GameData::Get().reactor_info(); }

}  // namespace lonems::wz
