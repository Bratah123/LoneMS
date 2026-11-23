#include "wz/effect_art_info.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "util/find.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

constexpr int32_t kEffectArtDefaultFrameDelayMs = 100;
constexpr int32_t kDebuffEffectDefaultFrameDelayMs = 120;
constexpr int32_t kDebuffEffectStateTailMs = 30;
constexpr int32_t kEffectArtMaxFrames = 1024;
constexpr size_t kEffectArtFrameNameLength = 12;

struct EffectArtAnimation {
  EffectArtRect rect;
  int32_t duration_ms = 0;
  int32_t frames = 0;
};

WzProperty EffectArtFrame(const WzProperty animation, const int32_t index) {
  std::array<char, kEffectArtFrameNameLength> name{};
  const auto [end, error] =
      std::to_chars(name.data(), name.data() + name.size(), index);
  if (error != std::errc{}) {
    return {};
  }
  const WzProperty frame =
      animation[std::string_view(name.data(), end)].ResolveUol();
  return frame.valid() && frame.type() == WzNodeType::kCanvas ? frame
                                                              : WzProperty{};
}

EffectArtRect UniteEffectArtRects(const EffectArtRect& a,
                                  const EffectArtRect& b) {
  return {.left = std::min(a.left, b.left),
          .top = std::min(a.top, b.top),
          .right = std::max(a.right, b.right),
          .bottom = std::max(a.bottom, b.bottom)};
}

EffectArtAnimation ReadEffectArtAnimation(const WzProperty animation,
                                          const int32_t default_delay_ms) {
  EffectArtAnimation read;
  if (!animation) {
    return read;
  }
  int64_t duration_ms = 0;
  for (int32_t index = 0; index < kEffectArtMaxFrames; ++index) {
    const WzProperty frame = EffectArtFrame(animation, index);
    if (!frame) {
      break;
    }
    const WzVector size = frame.GetVector();
    const WzVector origin = frame["origin"].GetVector();
    const EffectArtRect rect{.left = -origin.x,
                             .top = -origin.y,
                             .right = size.x - origin.x,
                             .bottom = size.y - origin.y};
    read.rect = read.frames == 0 ? rect : UniteEffectArtRects(read.rect, rect);
    duration_ms += std::max(frame.GetInt("delay", default_delay_ms), 0);
    ++read.frames;
  }
  read.duration_ms = static_cast<int32_t>(
      std::min<int64_t>(duration_ms, std::numeric_limits<int32_t>::max()));
  return read;
}

int32_t ReadDebuffEffectStateMs(const WzProperty state) {
  const EffectArtAnimation animation =
      ReadEffectArtAnimation(state, kDebuffEffectDefaultFrameDelayMs);
  const int64_t state_ms =
      int64_t{animation.duration_ms} + kDebuffEffectStateTailMs;
  return static_cast<int32_t>(
      std::min<int64_t>(state_ms, std::numeric_limits<int32_t>::max()));
}

std::optional<DebuffEffectArt> ReadDebuffEffectArt(const WzProperty effect) {
  const WzProperty range = effect["info"]["range"];
  const WzProperty lt = range["lt"];
  const WzProperty rb = range["rb"];
  if (!lt || !rb) {
    return std::nullopt;
  }
  const WzVector top_left = lt.GetVector();
  const WzVector bottom_right = rb.GetVector();
  return DebuffEffectArt{
      .effect = std::string(effect.name()),
      .range = {.left = top_left.x,
                .top = top_left.y,
                .right = bottom_right.x,
                .bottom = bottom_right.y},
      .area_warning_ms = ReadDebuffEffectStateMs(effect["areaWarning"]),
      .start_ms = ReadDebuffEffectStateMs(effect["start"]),
      .loop_ms = ReadDebuffEffectStateMs(effect["loop"]),
      .end_ms = ReadDebuffEffectStateMs(effect["end"])};
}

}

EffectArtInfo EffectArtInfo::Load(const WzPackage* effect_wz) {
  EffectArtInfo info;
  if (effect_wz == nullptr) {
    return info;
  }
  const WzProperty root = effect_wz->root();
  for (const WzProperty effect : root["DebuffObjEff.img"]) {
    const EffectArtAnimation ing =
        ReadEffectArtAnimation(effect["ing"], kEffectArtDefaultFrameDelayMs);
    if (ing.frames == 0) {
      continue;
    }
    const EffectArtAnimation start =
        ReadEffectArtAnimation(effect["start"], kEffectArtDefaultFrameDelayMs);
    info.debuff_objs_.push_back({.effect = std::string(effect.name()),
                                 .ing_rect = ing.rect,
                                 .start_ms = start.duration_ms,
                                 .ing_ms = ing.duration_ms,
                                 .ing_frames = ing.frames});
  }
  std::ranges::sort(info.debuff_objs_, {}, &DebuffObjArt::effect);
  for (const WzProperty atom : root["BasicEff.img"]["ObtacleAtom"]) {
    const std::optional<int32_t> type = util::ParseInt32(atom.name());
    if (!type || *type < 0) {
      continue;
    }
    const WzProperty frame = EffectArtFrame(atom["ing"], 0);
    if (!frame) {
      continue;
    }
    const WzVector size = frame.GetVector();
    info.obtacle_atoms_.push_back(
        {.type = static_cast<uint32_t>(*type),
         .ing_size = {.width = size.x, .height = size.y}});
  }
  std::ranges::sort(info.obtacle_atoms_, {}, &ObtacleAtomArt::type);
  for (const WzProperty effect : root["DebuffEffect.img"]) {
    if (std::optional<DebuffEffectArt> art = ReadDebuffEffectArt(effect)) {
      info.debuff_effects_.push_back(std::move(*art));
    }
  }
  std::ranges::sort(info.debuff_effects_, {}, &DebuffEffectArt::effect);
  return info;
}

const EffectArtInfo& EffectArtInfo::Get() {
  return GameData::Get().effect_art_info();
}

const DebuffObjArt* EffectArtInfo::GetDebuffObjArt(
    const std::string_view effect) const {
  return util::FindSorted(debuff_objs_, effect, &DebuffObjArt::effect);
}

std::optional<EffectArtSize> EffectArtInfo::GetObtacleAtomSize(
    const uint32_t type) const {
  const auto found =
      std::ranges::lower_bound(obtacle_atoms_, type, {}, &ObtacleAtomArt::type);
  if (found == obtacle_atoms_.end() || found->type != type) {
    return std::nullopt;
  }
  return found->ing_size;
}

const DebuffEffectArt* EffectArtInfo::GetDebuffEffectArt(
    const std::string_view effect) const {
  const auto found = std::ranges::lower_bound(debuff_effects_, effect, {},
                                              &DebuffEffectArt::effect);
  return found != debuff_effects_.end() && found->effect == effect ? &*found
                                                                   : nullptr;
}

}
