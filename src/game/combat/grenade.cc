#include "game/combat/grenade.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/constants/skill_constants.h"
#include "game/skill/skill_id.h"
#include "net/packet.h"

namespace lonems::game::combat {

namespace {

// CGrenade::Init 0x8DB7D1 reads these skills' time as ms
constexpr auto kMillisecondTimeGrenades = std::to_array<skill::SkillId>({
    skill::SkillId::kArchmageThunderColdFrozenOrb,
    skill::SkillId::kInfighterTornadoUppercut,
    skill::SkillId::kInfighterEnergyVortex,
});

}  // namespace

std::chrono::milliseconds GrenadeLife(const int32_t skill_id,
                                      const int32_t time) {
  const int32_t clamped = std::max(time, 1);
  const bool millis = std::ranges::any_of(
      kMillisecondTimeGrenades, [skill_id](const skill::SkillId id) {
        return skill::SkillIdValue(id) == skill_id;
      });
  return millis ? std::chrono::milliseconds(clamped)
                : std::chrono::seconds(clamped);
}

bool ThrowGrenadeRequest::Decode(net::InPacket& packet) {
  x = static_cast<int32_t>(packet.Decode4());
  y = static_cast<int32_t>(packet.Decode4());
  thrower_y = static_cast<int32_t>(packet.Decode4());
  unknown_throw_arg = static_cast<int32_t>(packet.Decode4());
  skill_id = static_cast<int32_t>(packet.Decode4());
  summoned_id = packet.Decode4();
  left = packet.Decode1() != 0;
  action_speed = static_cast<int32_t>(packet.Decode4());
  key = packet.Decode4();
  return !packet.failed() && packet.remaining() == 0;
}

bool DestroyGrenadeRequest::Decode(net::InPacket& packet) {
  key = packet.Decode4();
  unknown_destroy_flag = packet.Decode1();
  skill_id = static_cast<int32_t>(packet.Decode4());
  return !packet.failed() && packet.remaining() == 0;
}

bool GrenadeSlots::Add(const Grenade& grenade) {
  if (count_ == grenades_.size() || Find(grenade.key) != nullptr) {
    return false;
  }
  grenades_[count_++] = grenade;
  return true;
}

const Grenade* GrenadeSlots::Find(const uint32_t key) const {
  for (size_t i = 0; i < count_; ++i) {
    if (grenades_[i].key == key) {
      return &grenades_[i];
    }
  }
  return nullptr;
}

bool GrenadeSlots::TakePass(const uint32_t key, const int32_t skill_id,
                            const std::chrono::milliseconds min_interval,
                            const GrenadeClock::time_point now) {
  for (size_t i = 0; i < count_; ++i) {
    Grenade& grenade = grenades_[i];
    if (grenade.key != key) {
      continue;
    }
    if (grenade.skill_id != skill_id || now > grenade.expires ||
        (grenade.last_pass && now - *grenade.last_pass < min_interval)) {
      return false;
    }
    grenade.last_pass = now;
    return true;
  }
  return false;
}

bool GrenadeSlots::Remove(const uint32_t key) {
  for (size_t i = 0; i < count_; ++i) {
    if (grenades_[i].key == key) {
      grenades_[i] = grenades_[--count_];
      return true;
    }
  }
  return false;
}

size_t GrenadeSlots::TakeExpired(
    const GrenadeClock::time_point now,
    const std::span<uint32_t, constants::kMaxGrenades> out) {
  size_t taken = 0;
  for (size_t i = count_; i > 0; --i) {
    if (now > grenades_[i - 1].expires) {
      out[taken++] = grenades_[i - 1].key;
      grenades_[i - 1] = grenades_[--count_];
    }
  }
  return taken;
}

size_t GrenadeSlots::TakeAll(
    const std::span<uint32_t, constants::kMaxGrenades> out) {
  const size_t taken = count_;
  for (size_t i = 0; i < count_; ++i) {
    out[i] = grenades_[i].key;
  }
  count_ = 0;
  return taken;
}

}  // namespace lonems::game::combat
