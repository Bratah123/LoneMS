#ifndef LONEMS_GAME_FIELD_ENCOUNTER_GOLLUX_ROOMS_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_GOLLUX_ROOMS_H_

#include <array>
#include <bitset>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/constants/giant_boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/field_state.h"
#include "world/party/party.h"

namespace lonems::user {
class User;
}

namespace lonems::game::field {

class Field;
class FieldInstance;

[[nodiscard]] bool LoadGiantBossRooms();
[[nodiscard]] bool IsGiantBossWaveTarget(int32_t template_id);

class GiantBossRooms {
 public:
  void Enter(const user::User& user);
  void Leave(uint32_t character_id);
  void BeginViewer(const user::User& user);
  bool SyncViewer(const user::User& user,
                  std::chrono::steady_clock::time_point now);
  void MobRemoved(int32_t field_id, int32_t template_id);
  void Update(const FieldInstance& instance);
  void Clear(const FieldInstance& instance, int32_t field_id);
  void SetPlatformStage(const FieldInstance& instance, int32_t field_id,
                        uint8_t stage);
  [[nodiscard]] std::optional<EncounterPortalRoute> Route(
      const user::User& user, const wz::Portal& portal) const;
  [[nodiscard]] bool AllowsTeleport(int32_t field_id,
                                    const wz::Portal& portal) const;
  // The footholds of the room's hidden objects go inactive in the field
  void ApplyFootholds(Field& field) const;

 private:
  enum class Progress : uint8_t { kUnseen, kVisited, kCleared };
  enum class ViewerPhase : uint8_t { kEntered, kInitializing, kReady };
  struct Viewer {
    uint32_t character_id = 0;
    int32_t field_id = 0;
    uint8_t field_key = 0;
    ViewerPhase phase = ViewerPhase::kEntered;
    std::chrono::steady_clock::time_point next_sync;
  };
  struct Room {
    Progress progress = Progress::kUnseen;
    uint8_t platform_stage = 0;
  };

  [[nodiscard]] Viewer* FindViewer(const user::User& user);
  [[nodiscard]] static bool IsAtEntry(const Viewer& viewer,
                                      const user::User& user);
  void PublishProgress(const FieldInstance& instance, size_t index) const;
  void PublishObjects(const FieldInstance& instance, size_t index,
                      Room previous) const;
  using Recipients =
      std::array<const user::User*, world::party::kMaxPartyMembers>;
  [[nodiscard]] size_t ReadyViewers(const FieldInstance& instance,
                                    int32_t field_id, Recipients& out) const;
  void SendObjects(std::span<const user::User* const> users, size_t index,
                   const Room* previous, bool animate_road) const;

  std::array<Room, constants::kGiantBossRooms.size()> rooms_{};
  std::bitset<constants::kGiantBossRooms.size()> pending_clears_;
  std::array<Viewer, world::party::kMaxPartyMembers> viewers_{};
};

}  // namespace lonems::game::field

#endif
