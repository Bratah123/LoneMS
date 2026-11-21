#ifndef LONEMS_GAME_FIELD_POOL_RUNE_STONE_POOL_H_
#define LONEMS_GAME_FIELD_POOL_RUNE_STONE_POOL_H_

#include <chrono>
#include <cstdint>
#include <optional>

#include "game/field/pool/user_pool.h"
#include "game/rune_stone/rune_stone.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::util {
class Rng;
}  // namespace lonems::util

namespace lonems::wz {
class FieldTemplate;
}  // namespace lonems::wz

namespace lonems::game::field {

class MobPool;

using rune_stone::RuneStoneClock;

// Client CRuneStoneMgrForClient: the field's stone, its prompt and its spawn
class RuneStonePool {
 public:
  // Once, after the field built its mob gens
  void Init(const wz::FieldTemplate& field_template, const MobPool& mobs,
            bool instance);

  [[nodiscard]] bool enabled() const { return field_.enabled; }
  [[nodiscard]] int32_t mob_level() const { return field_.mob_level; }
  [[nodiscard]] const rune_stone::RuneStone* stone() const {
    return stone_ ? &*stone_ : nullptr;
  }
  [[nodiscard]] const rune_stone::RuneStonePrompt* prompt() const {
    return prompt_ ? &*prompt_ : nullptr;
  }
  [[nodiscard]] std::optional<RuneStoneClock::time_point> next_spawn() const {
    return next_spawn_;
  }

  // LP 977 for any stone it replaces, then LP 978 to the field
  void Place(const rune_stone::RuneStone& stone, const UserPool& users);
  // LP 977 to the field, then the next spawn. False when there is no stone
  bool Remove(uint32_t character_id, RuneStoneClock::time_point now,
              const UserPool& users, util::Rng* rng);
  // LP 976 with the stone to a user entering, nothing when there is none
  void SendEnterField(const user::User& user) const;
  // Spawns a due stone. The holder whose prompt ran out, which it frees
  std::optional<uint32_t> Update(RuneStoneClock::time_point now,
                                 const UserPool& users, util::Rng* rng);
  void SpawnIfMissing(const UserPool& users, util::Rng* rng);

  void HoldPrompt(uint32_t character_id, RuneStoneClock::time_point now);
  // False when the character does not hold the prompt
  bool ReleasePrompt(uint32_t character_id);

 private:
  void ArmSpawn(RuneStoneClock::time_point now, util::Rng* rng);
  // False when the field has no floor wide enough
  bool Spawn(const UserPool& users, util::Rng& rng);

  const wz::FieldTemplate* field_template_ = nullptr;
  rune_stone::RuneStoneField field_;
  std::optional<rune_stone::RuneStone> stone_;
  std::optional<rune_stone::RuneStonePrompt> prompt_;
  std::optional<RuneStoneClock::time_point> next_spawn_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_RUNE_STONE_POOL_H_
