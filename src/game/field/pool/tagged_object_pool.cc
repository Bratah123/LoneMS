#include "game/field/pool/tagged_object_pool.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "game/field/field.h"
#include "game/field/pool/user_pool.h"
#include "net/packets/field/field_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

namespace tagged_packets = net::packets::field;

}  // namespace

void TaggedObjectPool::Init(const wz::FieldTemplate& field_template) {
  entries_.clear();
  script_tags_.clear();
  script_footholds_.clear();
  for (const wz::TaggedObjectRegen& regen :
       field_template.tagged_object_regens()) {
    if (!regen.footholds().empty()) {
      entries_.push_back({.regen = &regen, .phase = Phase::kShown, .due = {}});
    }
  }
  entries_.shrink_to_fit();
}

bool TaggedObjectPool::IsStoodOn(const Entry& entry, const UserPool& users) {
  const std::span<const int16_t> footholds = entry.regen->footholds();
  return std::ranges::any_of(users.users(), [&](const user::User* user) {
    const uint16_t foothold = user->position().foothold;
    return foothold != 0 && !user->dead() &&
           std::ranges::contains(footholds, static_cast<int16_t>(foothold));
  });
}

bool TaggedObjectPool::IsFootholdOff(const int16_t foothold) const {
  return std::ranges::any_of(entries_, [&](const Entry& entry) {
    return entry.phase == Phase::kRemoved &&
           std::ranges::contains(entry.regen->footholds(), foothold);
  });
}

void TaggedObjectPool::SendFootholds(const Entry& entry, Field& field) const {
  std::array<tagged_packets::FootholdOnOff, wz::kMaxTaggedObjectRegenFootholds>
      changes{};
  std::array<int32_t, wz::kMaxTaggedObjectRegenFootholds> on{};
  std::array<int32_t, wz::kMaxTaggedObjectRegenFootholds> off{};
  size_t count = 0;
  size_t on_count = 0;
  size_t off_count = 0;
  for (const int16_t foothold : entry.regen->footholds()) {
    const bool is_off = IsFootholdOff(foothold);
    changes[count++] = {.foothold_id = foothold, .off = is_off};
    (is_off ? off[off_count++] : on[on_count++]) = foothold;
  }
  field.SetFootholdsActive(std::span(on).first(on_count), true);
  field.SetFootholdsActive(std::span(off).first(off_count), false);
  field.user_pool().Broadcast(
      tagged_packets::FootHoldOnOff(std::span(changes).first(count)));
}

void TaggedObjectPool::Advance(Entry& entry, Field& field,
                               const Clock::time_point now) const {
  const UserPool& users = field.user_pool();
  const wz::TaggedObjectRegen& regen = *entry.regen;
  const tagged_packets::TaggedObjectVisible shown{.tag = regen.tag,
                                                  .visible = true};
  const tagged_packets::TaggedObjectVisible hidden{.tag = regen.tag,
                                                   .visible = false};
  switch (entry.phase) {
    case Phase::kShown:
      return;
    case Phase::kArmed:
      entry.phase = Phase::kFading;
      entry.due = now + kTaggedObjectFadeTime;
      users.Broadcast(tagged_packets::SetMapTaggedObjectSmoothVisible(
          std::span(&hidden, 1)));
      return;
    case Phase::kFading:
      entry.phase = Phase::kRemoved;
      entry.due = now + std::chrono::seconds(std::max(regen.regen_time, 0));
      SendFootholds(entry, field);
      return;
    case Phase::kRemoved:
      entry.phase = Phase::kShown;
      entry.due = {};
      SendFootholds(entry, field);
      users.Broadcast(tagged_packets::SetMapTaggedObjectSmoothVisible(
          std::span(&shown, 1)));
      return;
  }
}

void TaggedObjectPool::Update(Field& field, const Clock::time_point now) {
  const UserPool& users = field.user_pool();
  for (Entry& entry : entries_) {
    if (entry.phase == Phase::kShown) {
      if (users.empty() || !IsStoodOn(entry, users)) {
        continue;
      }
      const auto remove = std::chrono::seconds(entry.regen->remove_time);
      entry.phase = Phase::kArmed;
      entry.due = now + std::max(std::chrono::duration_cast<Clock::duration>(
                                     remove - kTaggedObjectFadeTime),
                                 Clock::duration::zero());
      util::LogDebug("[Field] tag {} stood on, gone in {} s", entry.regen->tag,
                     entry.regen->remove_time);
    }
    if (now >= entry.due) {
      Advance(entry, field, now);
    }
  }
}

void TaggedObjectPool::SendEnterField(const user::User& user) const {
  SendScriptState(user);
  std::vector<tagged_packets::TaggedObjectVisible> hidden;
  std::vector<tagged_packets::FootholdOnOff> footholds;
  for (const Entry& entry : entries_) {
    if (entry.phase != Phase::kFading && entry.phase != Phase::kRemoved) {
      continue;
    }
    hidden.push_back({.tag = entry.regen->tag, .visible = false});
    if (entry.phase != Phase::kRemoved) {
      continue;
    }
    for (const int16_t foothold : entry.regen->footholds()) {
      if (!std::ranges::contains(footholds, foothold,
                                 &tagged_packets::FootholdOnOff::foothold_id)) {
        footholds.push_back({.foothold_id = foothold, .off = true});
      }
    }
  }
  if (!hidden.empty()) {
    user.socket().SendPacket(tagged_packets::SetMapTagedObjectVisible(hidden));
  }
  if (!footholds.empty()) {
    user.socket().SendPacket(tagged_packets::FootHoldOnOff(footholds));
  }
}

bool TaggedObjectPool::RememberScriptTag(
    const wz::FieldTemplate& field_template, const std::string_view tag,
    const bool visible) {
  const std::span<const wz::TaggedObject> objects =
      field_template.tagged_objects();
  const auto object = std::ranges::find(objects, tag, &wz::TaggedObject::tag);
  if (object == objects.end()) {
    return false;
  }
  const auto found = std::ranges::find(script_tags_, tag, &ScriptTag::tag);
  if (found != script_tags_.end()) {
    found->visible = visible;
  } else {
    script_tags_.push_back({.tag = object->tag, .visible = visible});
  }
  return true;
}

bool TaggedObjectPool::RememberScriptFoothold(const int16_t foothold,
                                              const bool off) {
  const auto found = std::ranges::find(script_footholds_, foothold,
                                       &ScriptFoothold::foothold);
  if (found != script_footholds_.end()) {
    found->off = off;
    return true;
  }
  if (script_footholds_.size() >= kMaxScriptFootholdSwitches) {
    return false;
  }
  script_footholds_.push_back({.foothold = foothold, .off = off});
  return true;
}

void TaggedObjectPool::SendScriptState(const user::User& user) const {
  if (!script_tags_.empty()) {
    std::vector<tagged_packets::TaggedObjectVisible> tags;
    tags.reserve(script_tags_.size());
    for (const ScriptTag& tag : script_tags_) {
      tags.push_back({.tag = tag.tag, .visible = tag.visible});
    }
    user.socket().SendPacket(tagged_packets::SetMapTagedObjectVisible(tags));
  }
  if (!script_footholds_.empty()) {
    std::vector<tagged_packets::FootholdOnOff> footholds;
    footholds.reserve(script_footholds_.size());
    for (const ScriptFoothold& foothold : script_footholds_) {
      footholds.push_back(
          {.foothold_id = foothold.foothold, .off = foothold.off});
    }
    user.socket().SendPacket(tagged_packets::FootHoldOnOff(footholds));
  }
}

bool TaggedObjectPool::IsVisible(const std::string_view tag) const {
  return !std::ranges::any_of(entries_, [&](const Entry& entry) {
    return entry.regen->tag == tag &&
           (entry.phase == Phase::kFading || entry.phase == Phase::kRemoved);
  });
}

}  // namespace lonems::game::field
