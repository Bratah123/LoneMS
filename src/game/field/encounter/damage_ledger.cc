#include "game/field/encounter/damage_ledger.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "game/constants/boss/boss_constants.h"

namespace lonems::game::field {

namespace {

struct DamageLedgerTotal {
  uint32_t character_id = 0;
  int64_t sum = 0;
};

[[nodiscard]] bool DamageLedgerRanksAbove(const DamageLedgerTotal& candidate,
                                          const DamageLedgerTotal& best) {
  if (candidate.sum != best.sum) {
    return candidate.sum > best.sum;
  }
  return candidate.character_id < best.character_id;
}

}  // namespace

void DamageLedger::Add(const uint32_t character_id, const int64_t amount,
                       const DamageLedgerClock::time_point now) {
  if (character_id == 0 || amount <= 0) {
    return;
  }
  hits_[next_] = Hit{.character_id = character_id, .amount = amount, .at = now};
  next_ = (next_ + 1) % hits_.size();
  if (size_ < hits_.size()) {
    ++size_;
  }
}

std::optional<uint32_t> DamageLedger::Top(
    const DamageLedgerClock::time_point now,
    const std::chrono::milliseconds window) const {
  std::array<DamageLedgerTotal, constants::kDamageLedgerEntries> totals{};
  size_t total_count = 0;
  for (size_t row = 0; row < size_; ++row) {
    const Hit& hit = hits_[row];
    if (hit.character_id == 0 || hit.at > now || now - hit.at > window) {
      continue;
    }
    size_t index = 0;
    while (index < total_count &&
           totals[index].character_id != hit.character_id) {
      ++index;
    }
    if (index == total_count) {
      totals[total_count++] =
          DamageLedgerTotal{.character_id = hit.character_id, .sum = 0};
    }
    totals[index].sum += hit.amount;
  }
  if (total_count == 0) {
    return std::nullopt;
  }
  DamageLedgerTotal best = totals[0];
  for (size_t index = 1; index < total_count; ++index) {
    if (DamageLedgerRanksAbove(totals[index], best)) {
      best = totals[index];
    }
  }
  return best.character_id;
}

void DamageLedger::Forget(const uint32_t character_id) {
  if (character_id == 0) {
    return;
  }
  for (Hit& hit : hits_) {
    if (hit.character_id == character_id) {
      hit = Hit{};
    }
  }
}

void DamageLedger::Clear() {
  hits_.fill(Hit{});
  next_ = 0;
  size_ = 0;
}

}  // namespace lonems::game::field
