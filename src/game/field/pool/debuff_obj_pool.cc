#include "game/field/pool/debuff_obj_pool.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "game/field/field_config.h"
#include "game/field/pool/user_pool.h"
#include "net/packets/field/field_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/effect_art_info.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

using net::packets::field::DebuffObjEntry;
using net::packets::field::DebuffObjKind;

const wz::TaggedObject* FindDebuffObjVent(
    const wz::FieldTemplate& field_template, const std::string_view tag) {
  const std::span<const wz::TaggedObject> objects =
      field_template.tagged_objects();
  const auto found = std::ranges::find(objects, tag, &wz::TaggedObject::tag);
  return found == objects.end() ? nullptr : &*found;
}

DebuffObjEntry DebuffObjEntryOf(const DebuffObjRow& row) {
  return DebuffObjEntry{.key = row.key,
                        .data_type = row.data_type,
                        .tag = row.tag,
                        .effect = row.art->effect,
                        .kind = row.kind};
}

std::string_view DebuffObjRefusal(const DebuffObjRequest& request,
                                  const wz::TaggedObject* vent,
                                  const wz::DebuffObjArt* art,
                                  const bool key_live, const size_t live_rows) {
  if (request.key == 0) {
    return "key 0";
  }
  if (vent == nullptr) {
    return "no object carries the tag";
  }
  if (art == nullptr) {
    return "the effect has no art";
  }
  if (request.kind != DebuffObjKind::kOneShot &&
      request.kind != DebuffObjKind::kPersistent) {
    return "an unknown kind";
  }
  if (request.kind == DebuffObjKind::kPersistent && request.duration_ms <= 0) {
    return "a persistent object with no duration";
  }
  if (key_live) {
    return "the key is live";
  }
  if (live_rows >= kMaxDebuffObjs) {
    return "the field holds the most";
  }
  return {};
}

DebuffObjClock::time_point DebuffObjEndsAt(const DebuffObjRequest& request,
                                           const wz::DebuffObjArt& art,
                                           const DebuffObjClock::time_point now) {
  if (request.kind == DebuffObjKind::kOneShot) {
    return now + std::chrono::milliseconds(int64_t{art.start_ms} +
                                           int64_t{art.ing_ms} +
                                           kDebuffObjOneShotTailMs);
  }
  return now + std::chrono::milliseconds(request.duration_ms);
}

}

size_t DebuffObjPool::On(const std::span<const DebuffObjRequest> requests,
                         const wz::FieldTemplate& field_template,
                         const UserPool& users,
                         const DebuffObjClock::time_point now) {
  std::array<DebuffObjEntry, kMaxDebuffObjs> sent{};
  size_t sent_count = 0;
  for (const DebuffObjRequest& request : requests) {
    const wz::TaggedObject* vent = FindDebuffObjVent(field_template, request.tag);
    const wz::DebuffObjArt* art =
        wz::EffectArtInfo::Get().GetDebuffObjArt(request.effect);
    const std::string_view refusal = DebuffObjRefusal(
        request, vent, art,
        FindRow(request.key, request.data_type) != nullptr, rows_.size());
    if (!refusal.empty()) {
      util::LogWarn(
          "[Field {}] debuff object {} ({}) tag '{}' effect '{}' refused: {}",
          field_template.field_id(), request.key, request.data_type,
          request.tag, request.effect, refusal);
      continue;
    }
    DebuffObjRow& row = rows_.emplace_back();
    row.key = request.key;
    row.data_type = request.data_type;
    row.tag = vent->tag;
    row.art = art;
    row.kind = request.kind;
    row.on_at = now;
    row.ends_at = DebuffObjEndsAt(request, *art, now);
    sent[sent_count++] = DebuffObjEntryOf(row);
  }
  if (sent_count > 0) {
    users.Broadcast(
        net::packets::field::DebuffObjOn(std::span(sent).first(sent_count)));
  }
  return sent_count;
}

void DebuffObjPool::Off(const UserPool& users) {
  rows_.clear();
  users.Broadcast(net::packets::field::DebuffObjOff());
}

void DebuffObjPool::Sweep(const UserPool& users,
                          const DebuffObjClock::time_point now) {
  const size_t removed = std::erase_if(
      rows_, [now](const DebuffObjRow& row) { return row.ends_at <= now; });
  if (removed > 0 && rows_.empty()) {
    users.Broadcast(net::packets::field::DebuffObjOff());
  }
}

bool DebuffObjPool::OnCollision(const user::User& user, const uint32_t key,
                                const uint32_t data_type,
                                const wz::FieldTemplate& field_template,
                                const DebuffObjClock::time_point now) {
  DebuffObjRow* row = FindRow(key, data_type);
  if (row == nullptr || row->ends_at <= now) {
    return false;
  }
  if (!IsAtVent(*row, field_template, user.position().x, user.position().y)) {
    return false;
  }
  const auto report = std::ranges::find(row->reports, user.character_id(),
                                        &DebuffObjReport::character_id);
  if (report == row->reports.end()) {
    row->reports.push_back(
        DebuffObjReport{.character_id = user.character_id(), .at = now});
    return true;
  }
  if (row->kind == DebuffObjKind::kOneShot ||
      now - report->at < std::chrono::milliseconds(kDebuffObjRepeatReportMs)) {
    return false;
  }
  report->at = now;
  return true;
}

void DebuffObjPool::SendEnterField(user::User& user,
                                   const DebuffObjClock::time_point now) const {
  std::array<DebuffObjEntry, kMaxDebuffObjs> live{};
  size_t live_count = 0;
  for (const DebuffObjRow& row : rows_) {
    if (row.ends_at > now && live_count < live.size()) {
      live[live_count++] = DebuffObjEntryOf(row);
    }
  }
  if (live_count > 0) {
    user.socket().SendPacket(
        net::packets::field::DebuffObjOn(std::span(live).first(live_count)));
  }
}

void DebuffObjPool::RemoveUser(const uint32_t character_id) {
  for (DebuffObjRow& row : rows_) {
    std::erase_if(row.reports, [character_id](const DebuffObjReport& report) {
      return report.character_id == character_id;
    });
  }
}

uint32_t DebuffObjPool::NextKey() {
  ++last_key_;
  if (last_key_ == 0) {
    ++last_key_;
  }
  return last_key_;
}

DebuffObjRow* DebuffObjPool::FindRow(const uint32_t key,
                                     const uint32_t data_type) {
  const auto found = std::ranges::find_if(rows_, [&](const DebuffObjRow& row) {
    return row.key == key && row.data_type == data_type;
  });
  return found == rows_.end() ? nullptr : &*found;
}

bool DebuffObjPool::IsAtVent(const DebuffObjRow& row,
                             const wz::FieldTemplate& field_template,
                             const int32_t x, const int32_t y) {
  const wz::EffectArtRect& rect = row.art->ing_rect;
  return std::ranges::any_of(
      field_template.tagged_objects(), [&](const wz::TaggedObject& vent) {
        return vent.tag == row.tag &&
               x >= vent.x + rect.left - kDebuffObjContactSlackPx &&
               x <= vent.x + rect.right + kDebuffObjContactSlackPx &&
               y >= vent.y + rect.top - kDebuffObjContactSlackPx &&
               y <= vent.y + rect.bottom + kDebuffObjContactSlackPx;
      });
}

}
