#ifndef LONEMS_GAME_FIELD_POOL_DECOMPOSER_POOL_H_
#define LONEMS_GAME_FIELD_POOL_DECOMPOSER_POOL_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "net/packets/field/decomposer_packet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::wz {
class FieldTemplate;
}  // namespace lonems::wz

namespace lonems::game::field {

class UserPool;

// Client CDecomposerCli: one extractor a user placed, keyed by its owner
struct Decomposer {
  uint32_t owner_id = 0;
  std::string owner_name;
  int16_t x = 0;
  int16_t y = 0;
  int16_t foothold = 0;
  int32_t item_id = 0;
  int32_t fee = 0;
  // Fees the owner earned from this extractor while it stood
  int64_t accumulated_income = 0;
};

// Client CPersonalMapObjectPoolCli. At most one extractor per owner
class DecomposerPool {
 public:
  [[nodiscard]] const Decomposer* Find(uint32_t owner_id) const;
  [[nodiscard]] std::span<const Decomposer> decomposers() const {
    return decomposers_;
  }
  // IsAbleToInstallDecomposerAt 0xBB05F0: 150 px from every other extractor
  [[nodiscard]] bool HasDecomposerNear(int16_t x, int16_t y) const;
  // CNpcPool::FindNpc 0xB6BCD0 with 75 px, around each Map.wz NPC's origin
  [[nodiscard]] static bool HasNpcNear(const wz::FieldTemplate& field,
                                       int16_t x, int16_t y);

  // LP 858 to the field. False when the owner already has one
  bool Place(Decomposer decomposer, const UserPool& users);
  // LP 859 to the field. False when the owner has none
  bool Remove(uint32_t owner_id,
              net::packets::decomposer::DecomposerLeaveReason reason,
              const UserPool& users);
  // A fee the owner just received through this extractor
  void AddIncome(uint32_t owner_id, int64_t fee);
  // One LP 858 per extractor to a user who just entered
  void SendEnterField(const user::User& user) const;

 private:
  std::vector<Decomposer> decomposers_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_DECOMPOSER_POOL_H_
