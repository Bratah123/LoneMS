#include "game/combat/grenade.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <span>

#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/skill/skill_id.h"
#include "net/packet.h"

namespace lonems::game::combat {

namespace {

// CUser::ThrowGrenade 0x143B736 adds 1000 * time for these rush bombs only
constexpr auto kSecondTimeRushBombs = std::to_array<int32_t>({
    skill::SkillIdValue(skill::SkillId::kZero4WindCutterTwister),
    skill::SkillIdValue(skill::SkillId::kZero4StormBreakTwister),
    skill::SkillIdValue(skill::SkillId::kZero4AdvancedStormBreakTwister),
});

struct GrenadeExplosion {
  skill::SkillId grenade;
  skill::SkillId explosion;
  bool keyed = false;
};
// CGrenade::OnLimitTime 0x8D9B32 Bomb pairs, keyed when CP 105 sends the key
constexpr auto kGrenadeExplosions = std::to_array<GrenadeExplosion>({
    {.grenade = skill::SkillId::kCannonShooter2BarrelBomb,
     .explosion = skill::SkillId::kUnknownCannonShooter2Skill7,
     .keyed = false},
    {.grenade = skill::SkillId::kNightWalker3ShadowSpark1022,
     .explosion = skill::SkillId::kNightWalker3ShadowSpark1023,
     .keyed = true},
    {.grenade = skill::SkillId::kLuminous4MorningStar1201,
     .explosion = skill::SkillId::kLuminous4MorningStar211,
     .keyed = true},
});

struct GrenadeChain {
  skill::SkillId grenade;
  skill::SkillId chain;
  std::chrono::milliseconds interval;
};
// CGrenade::Update 0x8DA3C0: TryDoingMagicAttackByGrenade every 1000 ms
constexpr auto kGrenadeChains = std::to_array<GrenadeChain>({
    {.grenade = skill::SkillId::kFlameWizard4BlazingExtinction1001,
     .chain = skill::SkillId::kFlameWizard4BlazingExtinction11,
     .interval = std::chrono::milliseconds{1000}},
});

struct GrenadeThrowOffset {
  skill::SkillId grenade;
  int32_t x;
};
// CUserLocal::ThrowGrenade 0x14CC611 adds x in front before the foothold snap
constexpr auto kGrenadeThrowOffsets = std::to_array<GrenadeThrowOffset>({
    {.grenade = skill::SkillId::kLuminous4MorningStar1201, .x = 242},
    {.grenade = skill::SkillId::kFlameWizard4BlazingExtinction1001, .x = 130},
});

[[nodiscard]] const GrenadeChain* FindGrenadeChain(
    const int32_t chain_skill_id) {
  const auto* const found = std::ranges::find_if(
      kGrenadeChains, [chain_skill_id](const GrenadeChain& chain) {
        return skill::SkillIdValue(chain.chain) == chain_skill_id;
      });
  return found != kGrenadeChains.end() ? found : nullptr;
}

}  // namespace

std::chrono::milliseconds GrenadeLife(const int32_t skill_id,
                                      const int32_t time) {
  const int32_t clamped = std::max(time, 1);
  // 0x143B46F adds every other rush bomb's time to now as ms
  const bool millis = IsRushBombSkill(skill_id) &&
                      !std::ranges::contains(kSecondTimeRushBombs, skill_id);
  return millis ? std::chrono::milliseconds(clamped)
                : std::chrono::seconds(clamped);
}

// CUser::Update 0x14734DD gates each rush bomb's next pass
std::chrono::milliseconds GetRushBombPassInterval(const int32_t skill_id,
                                                  const int32_t attack_delay) {
  if (skill_id ==
          skill::SkillIdValue(skill::SkillId::kLuminous4MorningStar1201) ||
      skill_id ==
          skill::SkillIdValue(skill::SkillId::kArchmageThunderColdFrozenOrb)) {
    return std::chrono::milliseconds{210};
  }
  if (IsReflectBombSkill(skill_id) ||
      skill_id == skill::SkillIdValue(
                      skill::SkillId::kKaiser3WingBeatTransfiguration)) {
    return std::chrono::milliseconds{330};
  }
  return std::chrono::milliseconds{std::max(attack_delay, 0)};
}

int32_t GetGrenadeExplosionSkill(const int32_t skill_id) {
  const auto* const found = std::ranges::find_if(
      kGrenadeExplosions, [skill_id](const GrenadeExplosion& explosion) {
        return skill::SkillIdValue(explosion.grenade) == skill_id;
      });
  return found != kGrenadeExplosions.end()
             ? skill::SkillIdValue(found->explosion)
             : 0;
}

int32_t GetGrenadeThrowOffsetX(const int32_t skill_id) {
  const auto* const found = std::ranges::find_if(
      kGrenadeThrowOffsets, [skill_id](const GrenadeThrowOffset& offset) {
        return skill::SkillIdValue(offset.grenade) == skill_id;
      });
  return found != kGrenadeThrowOffsets.end() ? found->x : 0;
}

int32_t GetGrenadeChainSourceSkill(const int32_t skill_id) {
  const GrenadeChain* chain = FindGrenadeChain(skill_id);
  return chain != nullptr ? skill::SkillIdValue(chain->grenade) : 0;
}

bool IsGrenadeExplosionSkill(const int32_t skill_id) {
  return std::ranges::any_of(
      kGrenadeExplosions, [skill_id](const GrenadeExplosion& explosion) {
        return skill::SkillIdValue(explosion.explosion) == skill_id;
      });
}

bool IsKeyedGrenadeExplosionSkill(const int32_t skill_id) {
  return std::ranges::any_of(
      kGrenadeExplosions, [skill_id](const GrenadeExplosion& explosion) {
        return explosion.keyed &&
               skill::SkillIdValue(explosion.explosion) == skill_id;
      });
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

bool CreateAuraByGrenadeRequest::Decode(net::InPacket& packet) {
  key = packet.Decode4();
  skill_id = static_cast<int32_t>(packet.Decode4());
  x = static_cast<int16_t>(packet.Decode2());
  y = static_cast<int16_t>(packet.Decode2());
  left = packet.Decode1() != 0;
  return !packet.failed() && packet.remaining() == 0;
}

bool SetMoveGrenadeRequest::Decode(net::InPacket& packet) {
  key = packet.Decode4();
  walk_speed = std::bit_cast<double>(packet.Decode8());
  end_x = static_cast<int32_t>(packet.Decode4());
  left = packet.Decode1() != 0;
  return !packet.failed() && packet.remaining() == 0 &&
         std::isfinite(walk_speed);
}

bool IsMovableGrenadeSkill(const int32_t skill_id) {
  return skill_id ==
         skill::SkillIdValue(skill::SkillId::kZero4WindCutterTwister);
}

int32_t GetGrenadeSpeedX(const int32_t skill_id, const double walk_speed) {
  if (skill_id !=
          skill::SkillIdValue(skill::SkillId::kZero4StormBreakTwister) &&
      skill_id != skill::SkillIdValue(
                      skill::SkillId::kZero4AdvancedStormBreakTwister) &&
      !IsMovableGrenadeSkill(skill_id)) {
    return 0;
  }
  return static_cast<int32_t>(
      std::lround(std::max(walk_speed, 0.0) * constants::kGrenadeWalkSpeedPx));
}

int32_t GetGrenadeReachX(const Grenade& grenade,
                         const GrenadeClock::time_point now) {
  if (grenade.speed_x <= 0 || now <= grenade.moving_since) {
    return grenade.travel_x;
  }
  const int64_t walked_ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(
          now - grenade.moving_since)
          .count();
  constexpr int64_t kMillisPerSecond = 1000;
  return grenade.travel_x + static_cast<int32_t>(std::min<int64_t>(
                                walked_ms * grenade.speed_x / kMillisPerSecond,
                                std::numeric_limits<int32_t>::max()));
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
                            const int32_t targets,
                            const GrenadeClock::time_point now) {
  for (size_t i = 0; i < count_; ++i) {
    Grenade& grenade = grenades_[i];
    if (grenade.key != key) {
      continue;
    }
    if (grenade.skill_id != skill_id || now > grenade.expires ||
        (grenade.last_pass && now - *grenade.last_pass < min_interval) ||
        IsSpent(key)) {
      return false;
    }
    grenade.last_pass = now;
    grenade.mob_hits += std::max(targets, 0);
    return true;
  }
  return false;
}

bool GrenadeSlots::SetMove(const uint32_t key, const int32_t speed_x,
                           const GrenadeClock::time_point now) {
  for (size_t i = 0; i < count_; ++i) {
    Grenade& grenade = grenades_[i];
    if (grenade.key != key) {
      continue;
    }
    if (grenade.speed_x <= 0) {
      grenade.moving_since = now;
    }
    grenade.speed_x = std::max(grenade.speed_x, speed_x);
    return true;
  }
  return false;
}

bool GrenadeSlots::IsSpent(const uint32_t key) const {
  const Grenade* grenade = Find(key);
  return grenade != nullptr && grenade->max_mob_hits > 0 &&
         grenade->mob_hits >= grenade->max_mob_hits;
}

std::optional<Grenade> GrenadeSlots::TakeExplosion(
    const int32_t explosion_skill_id, const uint32_t key,
    const GrenadeClock::time_point now) {
  if (explosion_skill_id == 0) {
    return std::nullopt;
  }
  std::optional<size_t> due;
  const bool keyless =
      key == 0 && !IsKeyedGrenadeExplosionSkill(explosion_skill_id);
  for (size_t i = 0; i < count_; ++i) {
    const Grenade& grenade = grenades_[i];
    if ((keyless || grenade.key == key) && now >= grenade.explodes_from &&
        now <= grenade.expires &&
        GetGrenadeExplosionSkill(grenade.skill_id) == explosion_skill_id &&
        (!due || grenade.explodes_from < grenades_[*due].explodes_from)) {
      due = i;
    }
  }
  if (due) {
    const Grenade grenade = grenades_[*due];
    grenades_[*due] = grenades_[--count_];
    return grenade;
  }
  return std::nullopt;
}

std::optional<Grenade> GrenadeSlots::TakeChain(
    const int32_t chain_skill_id, const std::optional<int32_t> near_x,
    const GrenadeClock::time_point now) {
  const GrenadeChain* chain = FindGrenadeChain(chain_skill_id);
  if (chain == nullptr) {
    return std::nullopt;
  }
  const GrenadeClock::duration gap =
      chain->interval - constants::kGrenadeChainSlack;
  Grenade* best = nullptr;
  for (size_t i = 0; i < count_; ++i) {
    Grenade& grenade = grenades_[i];
    if (grenade.skill_id != skill::SkillIdValue(chain->grenade) ||
        now > grenade.expires ||
        (grenade.last_chain && now - *grenade.last_chain < gap)) {
      continue;
    }
    if (best == nullptr || (near_x && std::abs(grenade.x - *near_x) <
                                          std::abs(best->x - *near_x))) {
      best = &grenade;
    }
  }
  if (best == nullptr) {
    return std::nullopt;
  }
  best->last_chain = now;
  return *best;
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
