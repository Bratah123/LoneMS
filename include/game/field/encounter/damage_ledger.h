#ifndef LONEMS_GAME_FIELD_ENCOUNTER_DAMAGE_LEDGER_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_DAMAGE_LEDGER_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "game/constants/boss/boss_constants.h"

namespace lonems::game::field {

using DamageLedgerClock = std::chrono::steady_clock;

class DamageLedger {
 public:
  void Add(uint32_t character_id, int64_t amount,
           DamageLedgerClock::time_point now);
  [[nodiscard]] std::optional<uint32_t> Top(
      DamageLedgerClock::time_point now,
      std::chrono::milliseconds window) const;
  void Forget(uint32_t character_id);
  void Clear();

 private:
  struct Hit {
    uint32_t character_id = 0;
    int64_t amount = 0;
    DamageLedgerClock::time_point at;
  };

  std::array<Hit, constants::kDamageLedgerEntries> hits_{};
  size_t next_ = 0;
  size_t size_ = 0;
};

}  // namespace lonems::game::field

#endif
