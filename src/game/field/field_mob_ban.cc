#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/constants/mob/mob_constants.h"
#include "game/field/field.h"
#include "game/field/field_pools.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "user/combat/user_combat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kMobBanCurrentField = -1;

[[nodiscard]] bool IsCurrentFieldBan(const wz::MobBanMap& ban) {
  return ban.field == kMobBanCurrentField;
}

[[nodiscard]] bool BansOnlyInsideField(
    const std::span<const wz::MobBanMap> bans) {
  return !bans.empty() && std::ranges::all_of(bans, IsCurrentFieldBan);
}

[[nodiscard]] const wz::Portal* PickInsideFieldBanPortal(
    const wz::FieldTemplate& field_template, const int32_t field_id,
    const std::span<const wz::MobBanMap> bans, util::Rng* rng) {
  const auto last = static_cast<int32_t>(bans.size()) - 1;
  const size_t first =
      rng != nullptr ? static_cast<size_t>(rng->NextInt(0, last)) : 0;
  for (size_t step = 0; step < bans.size(); ++step) {
    const wz::MobBanMap& ban = bans[(first + step) % bans.size()];
    if (ban.instance_field != 0 && ban.instance_field != field_id) {
      continue;
    }
    if (const wz::Portal* portal = field_template.GetPortalByName(ban.portal)) {
      return portal;
    }
  }
  return nullptr;
}

}

void Field::BanUserOnMobHit(user::User& user, const ObjectId mob_id,
                            const int64_t dealt,
                            const FieldClock::time_point now) {
  if (dealt <= 0 || user.dead() || now < user.combat().mob_ban_ready_at()) {
    return;
  }
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() ||
      mob->mob_template().ban_type() != constants::kBanTypeOnHit) {
    return;
  }
  const std::span<const wz::MobBanMap> bans = mob->mob_template().ban_maps();
  if (!BansOnlyInsideField(bans)) {
    util::LogDebug(
        "[Field {}] mob {} ({}) hit by {}: its banMap leaves the field, no ban",
        field_id(), mob_id, mob->template_id(), user.character_id());
    return;
  }
  const wz::Portal* portal =
      PickInsideFieldBanPortal(*field_template_, field_id(), bans, rng());
  if (portal == nullptr) {
    util::LogWarn("[Field {}] mob {} ({}) hit by {}: no ban portal in the field",
                  field_id(), mob_id, mob->template_id(), user.character_id());
    return;
  }
  user.combat().set_mob_ban_ready_at(now + constants::kMobBanOnHitCooldown);
  if (!TeleportUserToPortal(user, *portal)) {
    util::LogWarn(
        "[Field {}] mob {} ({}) hit by {}: no floor under ban portal '{}'",
        field_id(), mob_id, mob->template_id(), user.character_id(),
        portal->name);
  }
}

}
