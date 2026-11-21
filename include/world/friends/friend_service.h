#ifndef LONEMS_WORLD_FRIENDS_FRIEND_SERVICE_H_
#define LONEMS_WORLD_FRIENDS_FRIEND_SERVICE_H_

#include <array>
#include <asio/io_context.hpp>
#include <asio/steady_timer.hpp>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "db/database.h"
#include "db/friend_repository.h"
#include "game/constants/social/friend_constants.h"
#include "net/packet.h"
#include "net/packets/field/field_packet.h"
#include "world/friends/friend.h"

namespace lonems::world::friends {

using FriendClock = std::chrono::steady_clock;

// One packet for one character
struct FriendDelivery {
  uint32_t character_id = 0;
  std::shared_ptr<const net::OutPacket> packet;
};

// A find whose target is on the requester's channel, which knows its field
struct FriendFind {
  uint32_t requester_id = 0;
  uint32_t target_id = 0;
  std::string target_name;
  net::packets::field::WhisperType reply =
      net::packets::field::WhisperType::kFindResult;
};

// A channel's inbox. Post may be called from the friend service's thread
class FriendMailbox {
 public:
  FriendMailbox() = default;
  FriendMailbox(const FriendMailbox&) = delete;
  FriendMailbox& operator=(const FriendMailbox&) = delete;
  FriendMailbox(FriendMailbox&&) = delete;
  FriendMailbox& operator=(FriendMailbox&&) = delete;
  virtual ~FriendMailbox() = default;

  virtual void Post(FriendDelivery delivery) = 0;
  virtual void Post(FriendFind find) = 0;
};

// Server-only. Owns the friend lists of one world's online characters
class FriendService {
  struct NameHash {
    using is_transparent = void;
    size_t operator()(std::string_view name) const {
      return std::hash<std::string_view>{}(name);
    }
  };

 public:
  FriendService(asio::io_context& context, db::Database& database,
                uint8_t world_id);

  // Before Start, while no thread runs yet
  void RegisterChannel(uint8_t channel_id, FriendMailbox& mailbox);
  void Start();
  // Blocks until every request posted before the call has run
  void Drain();

  [[nodiscard]] uint8_t world_id() const { return world_id_; }

  void OnUserEnter(FriendCharacter character);
  // A channel change or cash shop entry. OnUserEnter ends it on arrival
  void OnUserMigrate(uint32_t character_id, bool cash_shop);
  void OnUserLeave(uint32_t character_id);
  void OnFriendMaxChanged(uint32_t character_id, uint8_t friend_max);
  void OnCharacterDeleted(uint32_t character_id);

  void LoadFriend(uint32_t character_id);
  void LoadAccountIds(uint32_t character_id);
  void SetFriend(uint32_t character_id, SetFriendRequest request,
                 FriendInviter inviter);
  void AcceptFriend(uint32_t character_id, bool is_account, uint32_t id);
  void DeleteFriend(uint32_t character_id, bool is_account, uint32_t id);
  void RefuseFriend(uint32_t character_id, bool is_account, uint32_t id);
  void ConvertAccountFriend(uint32_t character_id, uint32_t friend_id,
                            FriendInviter inviter);
  void ModifyFriend(uint32_t character_id, ModifyFriendRequest request);
  void ModifyFriendGroup(uint32_t character_id, bool is_account, uint32_t id,
                         std::string group);
  void SetMessengerMode(uint32_t character_id, MessengerMode mode);
  // CP 316 type 0: the client's ids, kept when they are real online friends
  void Chat(uint32_t character_id, FriendChatRecipients ids, std::string text);
  // Chat socket CNP 20: the speaker's online friends on a channel
  void GetFriendChatRecipients(uint32_t character_id,
                               std::function<void(FriendChatRecipients)> reply);
  // Empty ids when the list is not loaded. False when the request was dropped
  [[nodiscard]] bool GetFriendIds(uint32_t character_id,
                                  std::function<void(FriendIds)> reply);
  // LP 375 for the recipients the chat socket missed
  void SendFriendChat(uint32_t character_id, FriendChatRecipients ids,
                      std::string text);
  // False when the request was dropped and the caller must answer the client
  [[nodiscard]] bool Whisper(uint32_t character_id, std::string target,
                             std::string text, bool is_admin);
  [[nodiscard]] bool FindCharacter(uint32_t character_id, std::string target,
                                   net::packets::field::WhisperType reply);
  // CP 318 0x22: the character refused its last whisper, the sender is told
  void RefuseWhisper(uint32_t character_id, std::string sender);
  // Tester: one line per entry of a character, empty name for the asker
  void Describe(uint32_t character_id, std::string name,
                std::function<void(std::vector<std::string>)> reply);

 private:
  enum class ListState : uint8_t {
    kLoading,
    kLoaded,
  };

  // An online character, from its enter until it leaves the game
  struct FriendOnline {
    uint32_t character_id = 0;
    uint32_t account_id = 0;
    std::string name;
    FriendLocation location;
    uint8_t friend_max = 0;
    ListState state = ListState::kLoading;
    // Tells a stale load from the session's own after a quick relog
    uint64_t load_id = 0;
    FriendList list;
    MessengerMode messenger_mode = MessengerMode::kOnline;
    // The only character a refused whisper may be reported to
    uint32_t last_whisper_from = 0;
    FriendClock::time_point last_new_request;
    std::array<db::FriendName, game::constants::kMaxFriendRequestsInFlight>
        in_flight{};
    size_t in_flight_count = 0;

    [[nodiscard]] bool on_channel() const {
      return location.place == FriendPlace::kChannel;
    }
    [[nodiscard]] bool loaded() const { return state == ListState::kLoaded; }
  };

  // The two characters one pair change touches
  struct PairChange {
    bool is_account = false;
    uint32_t own_character = 0;
    uint32_t own_account = 0;
    uint32_t friend_character = 0;
    uint32_t friend_account = 0;
    int64_t requested_at = 0;
  };

  void Submit(std::function<void()> request);
  bool SubmitClientRequest(std::function<void()> request);
  void ScheduleSweep();
  void SweepExpiredRequests();

  [[nodiscard]] FriendOnline* Online(uint32_t character_id);
  [[nodiscard]] FriendOnline* OnlineLoaded(uint32_t character_id);
  [[nodiscard]] FriendOnline* OnlineByAccount(uint32_t account_id);
  [[nodiscard]] FriendOnline* OnlineByName(std::string_view name);
  [[nodiscard]] FriendOnline* PeerOf(const FriendRecord& record);
  [[nodiscard]] FriendOnline* SideOf(bool is_account, uint32_t character_id,
                                     uint32_t account_id);
  [[nodiscard]] static std::optional<FriendLocation> VisibleLocation(
      const FriendOnline& online);
  [[nodiscard]] Friend MakeEntry(const FriendRecord& record);
  [[nodiscard]] static bool Holds(const FriendOnline& online,
                                  const FriendOnline& other);
  void EraseOnline(uint32_t character_id);

  void Deliver(const FriendOnline& online,
               const std::shared_ptr<const net::OutPacket>& packet);
  void Send(const FriendOnline& online, net::OutPacket packet);
  void SendSingle(const FriendOnline& online, const FriendRecord& record);
  void SendList(const FriendOnline& online);
  // shown_online false tells friends the character is offline
  void Notify(const FriendOnline& online, bool shown_online, uint8_t alarm);
  [[nodiscard]] FriendChatRecipients Recipients(const FriendOnline& speaker);

  void BeginLoad(FriendOnline& online);
  void OnLoaded(uint32_t character_id, uint64_t load_id,
                const db::FriendLoad& load);
  void ShowOwnCharacter(const FriendOnline& online);

  void MoveGroup(FriendOnline& online, const FriendRecord& record,
                 std::string_view group, std::string_view memo);
  void NewRequest(FriendOnline& online, const SetFriendRequest& request,
                  FriendInviter inviter);
  [[nodiscard]] bool TakeNewRequestSlot(FriendOnline& online,
                                        std::string_view name);
  void ReleaseInFlight(uint32_t character_id, const db::FriendName& name);
  void Convert(FriendOnline& online, const FriendRecord& record,
               std::string_view nick, FriendInviter inviter);
  void AddRequestPair(const db::FriendRequestWrite& write,
                      const db::FriendTarget& target, FriendInviter inviter,
                      std::string_view requester_name);
  // Ends a request on both sides. Refused tells the requester who said no
  void FinishCancel(const PairChange& pair,
                    const db::FriendCancelResult& result, bool refused);
  // False when the entry is not the pending request the change was made for
  bool EndRequest(FriendOnline& online, const PairChange& pair, uint32_t key,
                  uint32_t restored_character);
  void ApplyAccept(const PairChange& pair);
  void ApplyConvert(const PairChange& pair, const FriendRecord& own_record,
                    std::string_view nick, FriendInviter inviter,
                    std::string_view requester_name);
  void RefuseNewRequest(uint32_t character_id,
                        db::FriendRequestOutcome outcome);
  void ApplyRepoints(const std::vector<db::FriendRepoint>& repoints);

  asio::io_context& context_;
  db::Database& database_;
  uint8_t world_id_;
  std::vector<FriendMailbox*> mailboxes_;
  asio::steady_timer sweep_timer_;
  bool stopped_ = false;

  std::atomic<size_t> posted_client_requests_ = 0;
  uint64_t next_load_id_ = 1;
  std::unordered_map<uint32_t, FriendOnline> online_;
  // One character per account is online, AccountSessions keeps it so
  std::unordered_map<uint32_t, uint32_t> online_by_account_;
  // ASCII-lowercased name to character id, as characters.name compares
  std::unordered_map<std::string, uint32_t, NameHash, std::equal_to<>>
      online_by_name_;
};

// Every world's friend service, built once in main
class FriendServices {
 public:
  FriendService& Add(asio::io_context& context, db::Database& database,
                     uint8_t world_id);
  [[nodiscard]] FriendService* Find(uint8_t world_id) const;
  void Start();
  void Drain();

 private:
  std::vector<std::unique_ptr<FriendService>> services_;
};

}  // namespace lonems::world::friends

#endif  // LONEMS_WORLD_FRIENDS_FRIEND_SERVICE_H_
