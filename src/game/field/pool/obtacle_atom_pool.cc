#include "game/field/pool/obtacle_atom_pool.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/field/field_config.h"
#include "util/log.h"
#include "util/time.h"

namespace lonems::game::field {

namespace {

ObtacleAtomClock::time_point ObtacleAtomExpiry(
    const net::packets::field::ObtacleAtomInfo& atom,
    const ObtacleAtomClock::time_point now) {
  const int64_t pixels_per_second = std::max<int64_t>(
      1, int64_t{atom.speed} * int64_t{atom.speed_factor});
  const int64_t travel_ms =
      int64_t{atom.distance} * util::kMillisPerSecond / pixels_per_second;
  const int64_t total_ms = int64_t{atom.delay_ms} +
                           kObtacleAtomAccelerationMs + travel_ms +
                           kObtacleAtomExpirySlackMs;
  return now + std::chrono::milliseconds(total_ms);
}

}

size_t ObtacleAtomPool::Create(
    const std::span<net::packets::field::ObtacleAtomInfo> atoms,
    const ObtacleAtomClock::time_point now) {
  const size_t room = kMaxLiveObtacleAtoms - std::min(atoms_.size(),
                                                      kMaxLiveObtacleAtoms);
  const size_t accepted = std::min(atoms.size(), room);
  if (accepted < atoms.size()) {
    util::LogWarn(
        "[ObtacleAtomPool] {} of {} atoms cut: {} of {} already live",
        atoms.size() - accepted, atoms.size(), atoms_.size(),
        kMaxLiveObtacleAtoms);
  }
  for (net::packets::field::ObtacleAtomInfo& atom : atoms.first(accepted)) {
    atom.key = NextKey();
    atoms_.push_back(LiveObtacleAtom{.key = atom.key,
                                     .type = atom.type,
                                     .damage_r = atom.damage_r,
                                     .expires_at = ObtacleAtomExpiry(atom, now)});
  }
  return accepted;
}

std::optional<ObtacleAtomHit> ObtacleAtomPool::TakeHit(
    const uint32_t key, const uint32_t character_id,
    const ObtacleAtomClock::time_point now) {
  LiveObtacleAtom* atom = Find(key);
  if (atom == nullptr || atom->expires_at <= now ||
      !AddReporter(*atom, character_id)) {
    return std::nullopt;
  }
  return ObtacleAtomHit{.damage_r = atom->damage_r, .type = atom->type};
}

bool ObtacleAtomPool::MarkEnded(const uint32_t key,
                                const uint32_t character_id) {
  LiveObtacleAtom* atom = Find(key);
  return atom != nullptr && AddReporter(*atom, character_id);
}

void ObtacleAtomPool::Sweep(const ObtacleAtomClock::time_point now) {
  std::erase_if(atoms_, [now](const LiveObtacleAtom& atom) {
    return atom.expires_at <= now;
  });
}

bool LiveObtacleAtom::HasReported(const uint32_t character_id) const {
  return std::ranges::contains(std::span(reporters).first(reporter_count),
                               character_id);
}

uint32_t ObtacleAtomPool::NextKey() {
  ++last_key_;
  if (last_key_ == 0) {
    ++last_key_;
  }
  return last_key_;
}

LiveObtacleAtom* ObtacleAtomPool::Find(const uint32_t key) {
  if (key == 0) {
    return nullptr;
  }
  const auto found = std::ranges::find(atoms_, key, &LiveObtacleAtom::key);
  return found == atoms_.end() ? nullptr : &*found;
}

bool ObtacleAtomPool::AddReporter(LiveObtacleAtom& atom,
                                  const uint32_t character_id) {
  if (atom.HasReported(character_id)) {
    return false;
  }
  if (atom.reporter_count == atom.reporters.size()) {
    if (!atom.reporters_full_logged) {
      atom.reporters_full_logged = true;
      util::LogWarn(
          "[ObtacleAtomPool] atom {}: {} characters already reported it, "
          "{} refused",
          atom.key, atom.reporter_count, character_id);
    }
    return false;
  }
  atom.reporters[atom.reporter_count++] = character_id;
  return true;
}

}
