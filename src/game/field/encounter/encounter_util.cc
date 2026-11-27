#include "game/field/encounter/encounter_util.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/mob/mob_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/item/item.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

std::optional<int32_t> FindInt32Param(const EncounterContext& context,
                                      const std::string_view key,
                                      const int64_t low, const int64_t high) {
  const std::optional<int64_t> value = context.Param(key);
  if (!value || *value < low || *value > high) {
    return std::nullopt;
  }
  return static_cast<int32_t>(*value);
}

std::optional<uint32_t> SignalingUser(const EncounterContext& context,
                                      const int32_t field_id,
                                      const int64_t value) {
  if (value <= 0 ||
      std::cmp_greater(value, std::numeric_limits<uint32_t>::max())) {
    return std::nullopt;
  }
  const auto character_id = static_cast<uint32_t>(value);
  if (!context.IsLivingUserIn(field_id, character_id)) {
    return std::nullopt;
  }
  return character_id;
}

bool IsInstanceField(const EncounterContext& context, const int32_t field_id) {
  return field_id != 0 && std::ranges::contains(context.field_ids(), field_id);
}

std::optional<int32_t> FindFieldByType(const EncounterContext& context,
                                       const int32_t field_type) {
  const wz::FieldInfo& fields = wz::FieldInfo::Get();
  for (const int32_t field_id : context.field_ids()) {
    const wz::FieldTemplate* field = fields.GetField(field_id);
    if (field != nullptr && field->field_type() == field_type) {
      return field_id;
    }
  }
  return std::nullopt;
}

const wz::FieldLife* FindLifePoint(
    const int32_t field_id, const std::span<const int32_t> template_ids) {
  return FindLifeMob(field_id, [template_ids](const wz::FieldLife& life) {
    return std::ranges::contains(template_ids, life.id);
  });
}

int64_t MobFullHp(const wz::MobTemplate& mob) {
  return mob.final_max_hp() > 0 ? mob.final_max_hp() : mob.max_hp();
}

int32_t BossPercentDamage(const user::User& user, const int32_t percent) {
  return static_cast<int32_t>(int64_t{user.stat().basic_stat().mhp} *
                              std::clamp(percent, 0, util::kPercent32) /
                              util::kPercent32);
}

int64_t CopyCharacterHp(const wz::MobTemplate& mob, const int64_t user_max_hp) {
  if (!mob.has_copy_character()) {
    return 0;
  }
  const int64_t ratio = std::max(mob.copy_character_hp_ratio(), 0);
  const int64_t cap = std::max<int64_t>(MobFullHp(mob), 1);
  const int64_t base = std::clamp<int64_t>(user_max_hp, 0, cap);
  const int64_t copied = ratio != 0 && base > cap / ratio ? cap : base * ratio;
  return std::clamp<int64_t>(copied, 1, cap);
}

bool IsBlowWeatherItem(const int32_t item_id) {
  constexpr int32_t kBlowWeatherItemSubType = 512;
  if (item::ItemSubType(item_id) != kBlowWeatherItemSubType) {
    return false;
  }
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  return item != nullptr && !item->path().empty();
}

const wz::FieldReactor* FindFieldReactor(const int32_t field_id,
                                         const std::string_view name) {
  const wz::FieldTemplate* field = wz::FieldInfo::Get().GetField(field_id);
  if (field == nullptr) {
    return nullptr;
  }
  const auto found =
      std::ranges::find(field->reactors(), name, &wz::FieldReactor::name);
  return found == field->reactors().end() ? nullptr : &*found;
}

std::optional<int32_t> LastReviveBody(const int32_t first) {
  int32_t body = first;
  for (size_t steps = 0; steps <= constants::kMaxReviveChainDepth; ++steps) {
    const wz::MobTemplate* mob = wz::MobInfo::Get().GetMobTemplate(body);
    if (mob == nullptr || mob->revives().size() > 1) {
      return std::nullopt;
    }
    if (mob->revives().empty()) {
      return body;
    }
    body = mob->revives().front();
  }
  return std::nullopt;
}

}  // namespace lonems::game::field
