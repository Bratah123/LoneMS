#ifndef LONEMS_GAME_FIELD_POOL_OPEN_GATE_POOL_H_
#define LONEMS_GAME_FIELD_POOL_OPEN_GATE_POOL_H_

#include <chrono>
#include <cstdint>
#include <expected>
#include <string_view>
#include <vector>

#include "game/field/field_state.h"
#include "game/field/pool/user_pool.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

using OpenGateClock = std::chrono::steady_clock;

// OnOpenGateCreated 0xBA2480 u8 -> OPENGATE+0: 0 plays StringPool 3374 once
enum class OpenGateEnterType : uint8_t {
  kAnimated = 0,
  kStatic = 1,
};

// OnOpenGateRemoved 0xBA2DA0 u8: 0 shows the owner StringPool 7629 and fades
enum class OpenGateRemoveType : uint8_t {
  kNotify = 0,
  kSilent = 1,
};

// LP 851 / 852 and CP 344 u8: 1 is AddOpenGate1's map, 0 AddOpenGate2's
enum class OpenGateSlot : uint8_t {
  kGate2 = 0,
  kGate1 = 1,
};

[[nodiscard]] constexpr OpenGateSlot OtherOpenGateSlot(
    const OpenGateSlot slot) {
  return slot == OpenGateSlot::kGate1 ? OpenGateSlot::kGate2
                                      : OpenGateSlot::kGate1;
}

// One Mechanic gate (client COpenGatePool::OPENGATE), one per owner and slot
struct OpenGate {
  uint32_t owner_id = 0;
  OpenGateSlot slot = OpenGateSlot::kGate1;
  int16_t x = 0;
  int16_t y = 0;
  // The owner's party when sent, 0 without one. Entry compares it
  uint32_t party_id = 0;
  OpenGateClock::time_point created;
  OpenGateClock::time_point expires;
};

// Both gates of one owner in the field, null where a slot is empty
struct OpenGatePair {
  const OpenGate* gate1 = nullptr;
  const OpenGate* gate2 = nullptr;

  [[nodiscard]] const OpenGate* Get(const OpenGateSlot slot) const {
    return slot == OpenGateSlot::kGate1 ? gate1 : gate2;
  }
};

// Who asks to walk through a gate, as TryEnterOpenGate 0xBA1D00 reads it
struct OpenGateEntry {
  uint32_t character_id = 0;
  uint32_t party_id = 0;
  uint32_t owner_id = 0;
  // The source gate's position and slot CP 344 names
  FieldPoint gate;
  OpenGateSlot from = OpenGateSlot::kGate1;
  // The requester's server position
  FieldPoint position;
};

// Client COpenGatePool
class OpenGatePool {
 public:
  // Whether a gate of the owner may go into the slot under the field cap
  [[nodiscard]] bool CanCreate(uint32_t owner_id, OpenGateSlot slot) const;
  // Replaces the owner's gate in the slot: LP 852 silent, then LP 851
  bool Create(const OpenGate& gate, const UserPool& users);
  // LP 852. False when the owner had no gate in the slot
  bool Remove(uint32_t owner_id, OpenGateSlot slot, OpenGateRemoveType remove,
              const UserPool& users);
  // LP 852 silent for each gate of the owner
  void RemoveOwned(uint32_t owner_id, const UserPool& users);

  [[nodiscard]] const OpenGate* Find(uint32_t owner_id,
                                     OpenGateSlot slot) const;
  [[nodiscard]] OpenGatePair FindPair(uint32_t owner_id) const;
  // TryEnterOpenGate 0xBA1D00: the other gate's position, or the refusal
  [[nodiscard]] std::expected<FieldPoint, std::string_view> FindDestination(
      const OpenGateEntry& entry) const;

  // LP 852 silent and LP 851 static per gate of the owner, with the new party
  void OnOwnerPartyChanged(uint32_t owner_id, uint32_t party_id,
                           const UserPool& users);
  // LP 851 static per gate to a user entering
  void SendEnterField(const user::User& user) const;
  // LP 852 notify for every gate past its term
  void Update(OpenGateClock::time_point now, const UserPool& users);

  [[nodiscard]] bool empty() const { return gates_.empty(); }

 private:
  std::vector<OpenGate> gates_;
};

// TryEnterOpenGate 0xBA1DFA: x +-20, y +-50 of the gate, widened by slack
[[nodiscard]] bool IsInOpenGateRect(const OpenGate& gate, FieldPoint point,
                                    int32_t slack);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_OPEN_GATE_POOL_H_
