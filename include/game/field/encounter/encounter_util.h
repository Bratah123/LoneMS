#ifndef LONEMS_GAME_FIELD_ENCOUNTER_ENCOUNTER_UTIL_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_ENCOUNTER_UTIL_H_

#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>

#include "game/field/encounter/encounter.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

[[nodiscard]] constexpr EncounterParamSpec RequiredParam(
    const std::string_view key, const int64_t low, const int64_t high) {
  return EncounterParamSpec{
      .key = key, .low = low, .high = high, .fallback = std::nullopt};
}

[[nodiscard]] constexpr EncounterParamSpec OptionalParam(
    const std::string_view key, const int64_t low, const int64_t high,
    const int64_t fallback) {
  return EncounterParamSpec{
      .key = key, .low = low, .high = high, .fallback = fallback};
}

// Nullopt when the param is missing or outside low to high, with no log
[[nodiscard]] std::optional<int32_t> FindInt32Param(
    const EncounterContext& context, std::string_view key,
    int64_t low = std::numeric_limits<int32_t>::min(),
    int64_t high = std::numeric_limits<int32_t>::max());

[[nodiscard]] std::optional<uint32_t> SignalingUser(
    const EncounterContext& context, int32_t field_id, int64_t value);

[[nodiscard]] bool IsInstanceField(const EncounterContext& context,
                                   int32_t field_id);

[[nodiscard]] std::optional<int32_t> FindFieldByType(
    const EncounterContext& context, int32_t field_type);

template <class Predicate>
[[nodiscard]] const wz::FieldLife* FindLifeMob(const int32_t field_id,
                                               const Predicate& predicate) {
  const wz::FieldTemplate* field = wz::FieldInfo::Get().GetField(field_id);
  if (field == nullptr) {
    return nullptr;
  }
  for (const wz::FieldLife& life : field->lives()) {
    if (life.type == wz::LifeType::kMob && predicate(life)) {
      return &life;
    }
  }
  return nullptr;
}

[[nodiscard]] const wz::FieldLife* FindLifePoint(
    int32_t field_id, std::span<const int32_t> template_ids);

[[nodiscard]] int64_t MobFullHp(const wz::MobTemplate& mob);

[[nodiscard]] int64_t CopyCharacterHp(const wz::MobTemplate& mob,
                                      int64_t user_max_hp);

[[nodiscard]] int32_t BossPercentDamage(const user::User& user,
                                        int32_t percent);

[[nodiscard]] bool IsBlowWeatherItem(int32_t item_id);

[[nodiscard]] const wz::FieldReactor* FindFieldReactor(int32_t field_id,
                                                       std::string_view name);

[[nodiscard]] std::optional<int32_t> LastReviveBody(int32_t first);

template <class Variant>
[[nodiscard]] const Variant* FindVariantByField(
    const std::span<const std::type_identity_t<Variant>> variants,
    const int32_t field_id, int32_t Variant::* field) {
  for (const Variant& variant : variants) {
    if (variant.*field == field_id) {
      return &variant;
    }
  }
  return nullptr;
}

}  // namespace lonems::game::field

#endif
