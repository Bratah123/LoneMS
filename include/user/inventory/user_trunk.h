#ifndef LONEMS_USER_INVENTORY_USER_TRUNK_H_
#define LONEMS_USER_INVENTORY_USER_TRUNK_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "db/character_repository.h"
#include "game/constants/item/trunk_constants.h"
#include "user/script/user_conversation.h"
#include "user/user.h"
#include "world/trunk/trunk.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

// Whether the trunk in memory is known saved. Unsaved rides every snapshot
enum class TrunkSaveState : uint8_t {
  kSaved,
  kSaving,
  kUnsaved,
};

// The guarded LP 1087 a move answers with once it is saved
struct TrunkReply {
  game::constants::TrunkResult result =
      game::constants::TrunkResult::kGetSuccess;
  uint64_t flags = 0;
};

class UserTrunk {
 public:
  explicit UserTrunk(User& user);
  UserTrunk(const UserTrunk&) = delete;
  UserTrunk& operator=(const UserTrunk&) = delete;
  UserTrunk(UserTrunk&&) = delete;
  UserTrunk& operator=(UserTrunk&&) = delete;
  ~UserTrunk() = default;

  // Trunk (CTrunkDlg). Loaded per dialog and never carried past it
  [[nodiscard]] const world::trunk::Trunk* contents() const {
    return trunk_.get();
  }
  [[nodiscard]] bool trunk_open() const;
  [[nodiscard]] bool trunk_loading() const;
  [[nodiscard]] bool trunk_dirty() const {
    return trunk_save_ != TrunkSaveState::kSaved;
  }
  [[nodiscard]] bool trunk_move_in_flight() const {
    return trunk_save_ == TrunkSaveState::kSaving;
  }
  // The load ticket, nullopt when the client must not get another LP 22
  [[nodiscard]] std::optional<uint64_t> BeginTrunkLoad(
      const OpenTrunkSession& session);
  // No rows means the load failed. Sends LP 22 if the ticket is still current
  void FinishTrunkLoad(uint64_t load, const db::TrunkRows* rows);
  // CP 139 modes 4-7. A value starts a save, whose reply is that value
  [[nodiscard]] std::optional<TrunkReply> OnTrunkGet(
      uint8_t type, uint8_t index, std::chrono::steady_clock::time_point now);
  [[nodiscard]] std::optional<TrunkReply> OnTrunkPut(
      const world::trunk::TrunkPutRequest& request,
      std::chrono::steady_clock::time_point now);
  [[nodiscard]] std::optional<TrunkReply> OnTrunkSort(
      std::chrono::steady_clock::time_point now);
  [[nodiscard]] std::optional<TrunkReply> OnTrunkMoney(
      int64_t amount, std::chrono::steady_clock::time_point now);
  // Answered with nothing
  void CloseTrunk();
  // The edit_seq the save covers
  [[nodiscard]] uint64_t BeginTrunkSave();
  // A failure still answers the client, then closes the socket
  void FinishTrunkSave(const TrunkReply& reply, uint64_t edit_seq,
                       bool committed);
  // The trunk for a save that must carry it, nullopt once both owners match
  [[nodiscard]] std::optional<world::trunk::TrunkSnapshot> SnapshotDirtyTrunk();
  void ReleaseIdleTrunk();

 private:
  User& user_;
  // The open session if a CP 139 may run, else the refusal is already sent
  [[nodiscard]] const OpenTrunkSession* CheckTrunkRequest(
      game::constants::TrunkResult refusal,
      std::chrono::steady_clock::time_point now);
  void RefuseTrunkRequest(const world::trunk::TrunkRefusal& refusal);
  std::unique_ptr<world::trunk::Trunk> trunk_;
  uint64_t trunk_load_seq_ = 0;
  TrunkSaveState trunk_save_ = TrunkSaveState::kSaved;
  int64_t trunk_request_budget_ = game::constants::kTrunkRequestBurst;
  std::chrono::steady_clock::time_point trunk_request_refilled_;
  std::chrono::steady_clock::time_point last_trunk_sort_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_INVENTORY_USER_TRUNK_H_
