#include "game/field/encounter/gollux/rooms.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/field/encounter/gollux/hazards.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "net/client_socket.h"
#include "net/packets/field/field_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/wz_package.h"

namespace lonems::game::field {
namespace {

namespace boss_packet = net::packets::field;
using constants::kGiantBossHead;
using constants::kGiantBossLeftShoulder;
using constants::kGiantBossRightShoulder;
using constants::kGiantBossRoad;
using constants::kGiantBossRooms;

constexpr size_t kGiantBossObjectCap = 4;
constexpr size_t kGiantBossFootholdCap = 8;
constexpr size_t kGiantBossPlatformStages = 3;
constexpr size_t kGiantBossPortalCap = 32;
constexpr std::chrono::seconds kGiantBossResyncInterval{1};
// CField_GiantBoss::OnSetFieldVariables 0x7F42D0 -> monitor room values
constexpr std::string_view kGiantBossVisited = "1";
// CField_GiantBoss::OnSetFieldVariables 0x7F42D0 -> abdomen clear latch
constexpr std::string_view kGiantBossCleared = "2";

struct GiantBossPortalEnd {
  int32_t room;
  uint8_t portal;
};

struct GiantBossPassage {
  constexpr GiantBossPassage(const int32_t from_room, const uint8_t from_portal,
                             const int32_t to_room, const uint8_t to_portal,
                             const bool limb_shortcut = false)
      : from{.room = from_room, .portal = from_portal},
        to{.room = to_room, .portal = to_portal},
        shortcut(limb_shortcut) {}

  GiantBossPortalEnd from;
  GiantBossPortalEnd to;
  bool shortcut;
};

constexpr std::array<GiantBossPassage, 20> kGiantBossPassages{{
    {100, 6, 300, 2},       {100, 7, 400, 2},       {100, 8, 200, 1},
    {100, 9, 220, 1},       {200, 2, 210, 1},       {220, 2, 230, 1},
    {210, 2, 240, 2},       {230, 2, 240, 1},       {300, 1, 310, 1},
    {400, 1, 410, 1},       {310, 2, 320, 2},       {410, 2, 420, 1},
    {320, 3, 330, 1},       {420, 3, 430, 1},       {320, 1, 500, 1},
    {420, 2, 500, 5},       {240, 3, 500, 2, true}, {330, 3, 500, 4, true},
    {430, 3, 500, 6, true}, {500, 3, 600, 2},
}};

enum class GiantBossObjectGate : uint8_t { kRoomClear, kUncleared, kPlatform };

struct GiantBossObject {
  std::string_view name;
  GiantBossObjectGate gate = GiantBossObjectGate::kRoomClear;
  uint8_t stage = 0;
  bool animated = false;
  size_t foothold_count = 0;
  std::array<int32_t, kGiantBossFootholdCap> footholds{};

  [[nodiscard]] bool Visible(const bool cleared, const uint8_t platform) const {
    switch (gate) {
      case GiantBossObjectGate::kRoomClear:
        return cleared;
      case GiantBossObjectGate::kUncleared:
        return !cleared;
      case GiantBossObjectGate::kPlatform:
        return platform >= stage;
    }
    return false;
  }
};

struct GiantBossPortalRoute {
  int32_t destination = 0;
  uint8_t arrival = 0;
  size_t requires_clear = kGiantBossRooms.size();
};

struct GiantBossRoomData {
  std::string key;
  std::array<GiantBossObject, kGiantBossObjectCap> objects{};
  std::array<GiantBossPortalRoute, kGiantBossPortalCap> routes{};
  size_t object_count = 0;
  bool combat_wave = false;
};

std::array<GiantBossRoomData, kGiantBossRooms.size()>& GiantBossManifest() {
  static std::array<GiantBossRoomData, kGiantBossRooms.size()> rooms;
  return rooms;
}

size_t GiantBossRoomIndex(const int32_t field_id) {
  const auto* it = std::ranges::find(kGiantBossRooms, field_id);
  return static_cast<size_t>(it - kGiantBossRooms.begin());
}

bool IsGiantBossShoulder(const int32_t id) {
  return id == kGiantBossRightShoulder || id == kGiantBossLeftShoulder;
}

bool LoadGiantBossObject(GiantBossRoomData& data,
                         const wz::FieldTemplate& field,
                         const wz::WzProperty prop) {
  if (prop.GetInt("dynamic", 0) == 0 || !prop["name"]) {
    return true;
  }
  if (data.object_count == data.objects.size()) {
    return false;
  }
  auto& object = data.objects[data.object_count++];
  object.name = prop["name"].GetString();
  object.animated =
      object.name == "open" ||
      (object.name == "phase3" && IsGiantBossShoulder(field.field_id()));
  if (object.name == "phase2-1" || object.name == "phase2-2" ||
      object.name == "phase3") {
    object.gate = GiantBossObjectGate::kPlatform;
    object.stage =
        object.name == "phase3" && field.field_id() == kGiantBossHead ? 2 : 1;
  } else if (object.name == "change") {
    object.gate = GiantBossObjectGate::kUncleared;
  } else if (object.name != "open" && object.name != "clear" &&
             object.name != "clear1" && object.name != "clear2") {
    return false;
  }
  const int32_t count = prop.GetInt("SN_count", 0);
  if (count < 0 || std::cmp_greater(count, object.footholds.size())) {
    return false;
  }
  for (int32_t i = 0; i < count; ++i) {
    const int32_t sn = prop.GetInt("SN" + std::to_string(i), -1);
    if (sn <= 0 || field.GetFoothold(sn) == nullptr) {
      return false;
    }
    object.footholds[object.foothold_count++] = sn;
  }
  return true;
}

bool LoadGiantBossRoom(GiantBossRoomData& data, const int32_t field_id) {
  const auto* field = wz::FieldInfo::Get().GetField(field_id);
  if (field == nullptr ||
      field->field_type() != constants::kGiantBossFieldType) {
    return false;
  }
  data.key = std::to_string(field_id);
  for (const auto& life : field->lives()) {
    if (!IsGiantBossWaveTarget(life.id)) {
      continue;
    }
    const auto* mob = wz::MobInfo::Get().GetMobTemplate(life.id);
    if (mob == nullptr || !IsMobGenLife(life) ||
        field->GetFoothold(life.fh) == nullptr) {
      return false;
    }
    for (const int32_t revive : mob->revives()) {
      if (!IsGiantBossWaveTarget(revive) ||
          wz::MobInfo::Get().GetMobTemplate(revive) == nullptr) {
        return false;
      }
    }
    data.combat_wave = true;
  }
  for (int32_t layer = 0; layer < 8; ++layer) {
    const auto key = std::to_string(layer);
    for (const auto object : field->section_property(key)[key]["obj"]) {
      if (!LoadGiantBossObject(data, *field, object)) {
        return false;
      }
    }
  }
  for (const auto& portal : field->portals()) {
    if (portal.script == "dropPortalGiantBoss") {
      if (!IsGiantBossShoulder(field_id) || !std::in_range<size_t>(portal.sn) ||
          std::cmp_greater_equal(portal.sn, data.routes.size())) {
        return false;
      }
      data.routes[portal.sn].destination = kGiantBossRoad;
    }
  }
  return true;
}

bool LoadGiantBossPassage(const GiantBossPortalEnd from,
                          const GiantBossPortalEnd to, const size_t gate) {
  const int32_t source = constants::kGiantBossMemories + from.room;
  const int32_t destination = constants::kGiantBossMemories + to.room;
  const size_t index = GiantBossRoomIndex(source);
  const auto* field = wz::FieldInfo::Get().GetField(source);
  if (field == nullptr || index == kGiantBossRooms.size() ||
      from.portal >= kGiantBossPortalCap) {
    return false;
  }
  const auto portals = field->portals();
  const auto placement =
      std::ranges::find(portals, from.portal, &wz::Portal::sn);
  if (placement == portals.end() || placement->script != "giantBossPortal") {
    return false;
  }
  auto& route = GiantBossManifest()[index].routes[from.portal];
  if (route.destination != 0) {
    return false;
  }
  route = {
      .destination = destination, .arrival = to.portal, .requires_clear = gate};
  return true;
}

void SendRoomPacket(const std::span<const user::User* const> users,
                    const net::OutPacket& packet) {
  if (users.size() == 1) {
    users.front()->socket().SendPacket(packet);
  } else if (!users.empty()) {
    for (const auto* user : users) {
      user->socket().SendBroadcastPacket(packet);
    }
    users.front()->socket().LogBroadcast(packet, users.size());
  }
}

}  // namespace

bool IsGiantBossWaveTarget(const int32_t template_id) {
  return template_id >= 9390630 && template_id <= 9390646;
}

bool LoadGiantBossRooms() {
  auto& manifest = GiantBossManifest();
  for (size_t index = 0; index < kGiantBossRooms.size(); ++index) {
    manifest[index] = {};
    if (!LoadGiantBossRoom(manifest[index], kGiantBossRooms[index])) {
      util::LogError("[Gollux] Invalid room {} in Map.wz",
                     kGiantBossRooms[index]);
      return false;
    }
  }
  for (const auto& passage : kGiantBossPassages) {
    const size_t index =
        GiantBossRoomIndex(constants::kGiantBossMemories + passage.from.room);
    if (index == manifest.size()) {
      return false;
    }
    const size_t gate = manifest[index].combat_wave || passage.shortcut
                            ? index
                            : manifest.size();
    if (!LoadGiantBossPassage(passage.from, passage.to, gate) ||
        !LoadGiantBossPassage(passage.to, passage.from,
                              passage.shortcut ? gate : manifest.size())) {
      util::LogError("[Gollux] Invalid passage {}.{} to {}.{}",
                     passage.from.room, passage.from.portal, passage.to.room,
                     passage.to.portal);
      return false;
    }
  }
  return true;
}

bool GiantBossRooms::IsAtEntry(const Viewer& viewer, const user::User& user) {
  return viewer.character_id == user.character_id() &&
         user.field() != nullptr && viewer.field_key == user.field_key() &&
         viewer.field_id == user.field()->field_id();
}

GiantBossRooms::Viewer* GiantBossRooms::FindViewer(const user::User& user) {
  auto* found = std::ranges::find_if(
      viewers_, [&](const Viewer& viewer) { return IsAtEntry(viewer, user); });
  return found == viewers_.end() ? nullptr : &*found;
}

void GiantBossRooms::Enter(const user::User& user) {
  const auto* field = user.field();
  if (field == nullptr || field->instance() == nullptr ||
      !field->instance()->IsMember(user.character_id())) {
    return;
  }
  const size_t index = GiantBossRoomIndex(field->field_id());
  if (index == rooms_.size()) {
    return;
  }
  Leave(user.character_id());
  auto* slot = std::ranges::find(viewers_, 0U, &Viewer::character_id);
  if (slot == viewers_.end()) {
    return;
  }
  slot->character_id = user.character_id();
  slot->field_key = user.field_key();
  slot->field_id = field->field_id();
  if (rooms_[index].progress == Progress::kUnseen) {
    rooms_[index].progress = field->field_id() == kGiantBossRoad
                                 ? Progress::kCleared
                                 : Progress::kVisited;
    PublishProgress(*field->instance(), index);
  }
}

void GiantBossRooms::Leave(const uint32_t character_id) {
  auto* found =
      std::ranges::find(viewers_, character_id, &Viewer::character_id);
  if (found != viewers_.end()) {
    *found = {};
  }
}

void GiantBossRooms::BeginViewer(const user::User& user) {
  if (auto* viewer = FindViewer(user);
      viewer != nullptr && viewer->phase == ViewerPhase::kEntered) {
    viewer->phase = ViewerPhase::kInitializing;
  }
}

bool GiantBossRooms::SyncViewer(
    const user::User& user, const std::chrono::steady_clock::time_point now) {
  Viewer* viewer = FindViewer(user);
  if (viewer == nullptr || now < viewer->next_sync) {
    return false;
  }
  const bool first = viewer->phase != ViewerPhase::kReady;
  viewer->phase = ViewerPhase::kReady;
  viewer->next_sync = now + kGiantBossResyncInterval;
  std::array<boss_packet::GiantBossFieldVariable, kGiantBossRooms.size()>
      values{};
  size_t count = 0;
  for (size_t index = 0; index < rooms_.size(); ++index) {
    if (rooms_[index].progress != Progress::kUnseen) {
      values[count++] = {
          .room = GiantBossManifest()[index].key,
          .progress = rooms_[index].progress == Progress::kCleared
                          ? kGiantBossCleared
                          : kGiantBossVisited};
    }
  }
  user.socket().SendPacket(
      boss_packet::GiantBossSetFieldVariables(std::span(values).first(count)));
  SendObjects(std::array{&user}, GiantBossRoomIndex(viewer->field_id), nullptr,
              first && viewer->field_id == kGiantBossRoad);
  return true;
}

size_t GiantBossRooms::ReadyViewers(const FieldInstance& instance,
                                    const int32_t field_id,
                                    Recipients& out) const {
  size_t count = 0;
  for (const auto& viewer : viewers_) {
    if (viewer.phase == ViewerPhase::kReady &&
        (field_id == 0 || field_id == viewer.field_id)) {
      const auto* field = instance.FindField(viewer.field_id);
      const auto* user = field == nullptr
                             ? nullptr
                             : field->user_pool().Find(viewer.character_id);
      if (user != nullptr && IsAtEntry(viewer, *user)) {
        out[count++] = user;
      }
    }
  }
  return count;
}

void GiantBossRooms::PublishProgress(const FieldInstance& instance,
                                     const size_t index) const {
  Recipients users{};
  const size_t count = ReadyViewers(instance, 0, users);
  if (count != 0) {
    const std::array values{boss_packet::GiantBossFieldVariable{
        .room = GiantBossManifest()[index].key,
        .progress = rooms_[index].progress == Progress::kCleared
                        ? kGiantBossCleared
                        : kGiantBossVisited}};
    SendRoomPacket(std::span(users).first(count),
                   boss_packet::GiantBossSetFieldVariables(values));
  }
}

void GiantBossRooms::SendObjects(const std::span<const user::User* const> users,
                                 const size_t index, const Room* previous,
                                 const bool animate_road) const {
  const auto& data = GiantBossManifest()[index];
  std::array<boss_packet::ChangingObjectState, kGiantBossObjectCap> states{};
  std::array<boss_packet::FootHoldGroup, kGiantBossObjectCap> footholds{};
  size_t state_count = 0;
  size_t physical_count = 0;
  for (const auto& object : std::span(data.objects).first(data.object_count)) {
    const bool active =
        object.Visible(rooms_[index].progress == Progress::kCleared,
                       rooms_[index].platform_stage);
    if (previous != nullptr &&
        active == object.Visible(previous->progress == Progress::kCleared,
                                 previous->platform_stage)) {
      continue;
    }
    if (object.animated && (previous != nullptr || animate_road)) {
      SendRoomPacket(
          users, boss_packet::GiantBossPortalOpen(object.name, active ? 1 : 0));
    } else {
      states[state_count++] = {.name = object.name, .state = active ? 1 : 0};
    }
    if (object.foothold_count != 0) {
      footholds[physical_count++] = {
          .name = object.name,
          .active = active,
          .serial_numbers =
              std::span(object.footholds).first(object.foothold_count)};
    }
  }
  if (state_count != 0) {
    SendRoomPacket(users, boss_packet::SetChangingObjectStates(
                              std::span(states).first(state_count)));
  }
  if (physical_count != 0) {
    SendRoomPacket(users, boss_packet::FootHoldInfo(
                              std::span(footholds).first(physical_count)));
  }
}

void GiantBossRooms::PublishObjects(const FieldInstance& instance,
                                    const size_t index,
                                    const Room previous) const {
  Recipients users{};
  const size_t count = ReadyViewers(instance, kGiantBossRooms[index], users);
  if (count != 0) {
    SendObjects(std::span(users).first(count), index, &previous, false);
  }
}

void GiantBossRooms::SetPlatformStage(const FieldInstance& instance,
                                      const int32_t field_id,
                                      const uint8_t stage) {
  const size_t index = GiantBossRoomIndex(field_id);
  if (index < rooms_.size() && stage < kGiantBossPlatformStages &&
      stage > rooms_[index].platform_stage) {
    const Room previous = rooms_[index];
    rooms_[index].platform_stage = stage;
    if (Field* field = instance.FindField(field_id)) {
      ApplyFootholds(*field);
    }
    PublishObjects(instance, index, previous);
  }
}

void GiantBossRooms::Clear(const FieldInstance& instance,
                           const int32_t field_id) {
  const size_t index = GiantBossRoomIndex(field_id);
  if (index < rooms_.size() && rooms_[index].progress != Progress::kCleared) {
    const Room previous = rooms_[index];
    rooms_[index].progress = Progress::kCleared;
    if (Field* field = instance.FindField(field_id)) {
      ApplyFootholds(*field);
    }
    PublishProgress(instance, index);
    PublishObjects(instance, index, previous);
  }
}

void GiantBossRooms::MobRemoved(const int32_t field_id,
                                const int32_t template_id) {
  const size_t index = GiantBossRoomIndex(field_id);
  if (index < rooms_.size() && GiantBossManifest()[index].combat_wave &&
      IsGiantBossWaveTarget(template_id) &&
      rooms_[index].progress == Progress::kVisited) {
    pending_clears_.set(index);
  }
}

void GiantBossRooms::Update(const FieldInstance& instance) {
  if (pending_clears_.none()) {
    return;
  }
  for (size_t index = 0; index < rooms_.size(); ++index) {
    if (!pending_clears_.test(index)) {
      continue;
    }
    pending_clears_.reset(index);
    const auto* field = instance.FindField(kGiantBossRooms[index]);
    if (field != nullptr &&
        std::ranges::none_of(field->mob_pool().mobs(), [](const mob::Mob& mob) {
          return IsGiantBossWaveTarget(mob.template_id()) && !mob.dead();
        })) {
      Clear(instance, field->field_id());
    }
  }
}

void GiantBossRooms::ApplyFootholds(Field& field) const {
  const size_t index = GiantBossRoomIndex(field.field_id());
  if (index == rooms_.size()) {
    return;
  }
  const auto& data = GiantBossManifest()[index];
  const auto objects = std::span(data.objects).first(data.object_count);
  // A foothold shared by two objects stays inactive while either is hidden
  for (const bool active : {true, false}) {
    for (const auto& object : objects) {
      if (active ||
          !object.Visible(rooms_[index].progress == Progress::kCleared,
                          rooms_[index].platform_stage)) {
        field.SetFootholdsActive(
            std::span(object.footholds).first(object.foothold_count), active);
      }
    }
  }
}

std::optional<EncounterPortalRoute> GiantBossRooms::Route(
    const user::User& user, const wz::Portal& portal) const {
  const auto* field = user.field();
  if (field == nullptr || field->instance() == nullptr ||
      !field->instance()->IsMember(user.character_id()) || user.dead() ||
      !Field::IsUserAtPortal(user, portal)) {
    return std::nullopt;
  }
  const size_t index = GiantBossRoomIndex(field->field_id());
  if (index == rooms_.size() || !std::in_range<size_t>(portal.sn) ||
      std::cmp_greater_equal(portal.sn, kGiantBossPortalCap) ||
      field->field_template().GetPortalByName(portal.name) != &portal) {
    return std::nullopt;
  }
  const auto& route = GiantBossManifest()[index].routes[portal.sn];
  if (route.destination == 0 ||
      (route.requires_clear < rooms_.size() &&
       rooms_[route.requires_clear].progress != Progress::kCleared) ||
      GiantBossHazards::Marked(user)) {
    return std::nullopt;
  }
  return EncounterPortalRoute{.field_id = route.destination,
                              .portal = route.arrival};
}

bool GiantBossRooms::AllowsTeleport(const int32_t field_id,
                                    const wz::Portal& portal) const {
  const size_t index = GiantBossRoomIndex(field_id);
  if (index == rooms_.size()) {
    return false;
  }
  if (IsGiantBossShoulder(field_id)) {
    return (portal.name == "ph00" || portal.name == "ph01") &&
           rooms_[index].platform_stage >= 1;
  }
  if (field_id == kGiantBossHead) {
    return ((portal.sn == 3 || portal.sn == 4) &&
            rooms_[index].platform_stage >= 1) ||
           ((portal.sn == 5 || portal.sn == 6) &&
            rooms_[index].platform_stage >= 2);
  }
  return false;
}

}  // namespace lonems::game::field
