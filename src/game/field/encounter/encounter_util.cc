#include "game/field/encounter/encounter_util.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/field/encounter/encounter.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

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

}
