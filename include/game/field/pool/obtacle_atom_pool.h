#ifndef LONEMS_GAME_FIELD_POOL_OBTACLE_ATOM_POOL_H_
#define LONEMS_GAME_FIELD_POOL_OBTACLE_ATOM_POOL_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "game/field/field_config.h"
#include "net/packets/field/field_packet.h"

namespace lonems::game::field {

using ObtacleAtomClock = std::chrono::steady_clock;

inline constexpr size_t kMaxObtacleAtomReporters = kMaxFieldInstanceMembers;

struct LiveObtacleAtom {
  uint32_t key = 0;
  uint32_t type = 0;
  uint32_t damage_r = 0;
  ObtacleAtomClock::time_point expires_at;
  std::array<uint32_t, kMaxObtacleAtomReporters> reporters{};
  size_t reporter_count = 0;
  bool reporters_full_logged = false;

  [[nodiscard]] bool HasReported(uint32_t character_id) const;
};

struct ObtacleAtomHit {
  uint32_t damage_r = 0;
  uint32_t type = 0;
};

class ObtacleAtomPool {
 public:
  [[nodiscard]] size_t Create(
      std::span<net::packets::field::ObtacleAtomInfo> atoms,
      ObtacleAtomClock::time_point now);
  [[nodiscard]] std::optional<ObtacleAtomHit> TakeHit(
      uint32_t key, uint32_t character_id, ObtacleAtomClock::time_point now);
  bool MarkEnded(uint32_t key, uint32_t character_id);
  void Clear() { atoms_.clear(); }
  void Sweep(ObtacleAtomClock::time_point now);
  [[nodiscard]] bool empty() const { return atoms_.empty(); }
  [[nodiscard]] size_t size() const { return atoms_.size(); }

 private:
  [[nodiscard]] uint32_t NextKey();
  [[nodiscard]] LiveObtacleAtom* Find(uint32_t key);
  static bool AddReporter(LiveObtacleAtom& atom, uint32_t character_id);

  std::vector<LiveObtacleAtom> atoms_;
  uint32_t last_key_ = 0;
};

}  // namespace lonems::game::field

#endif
