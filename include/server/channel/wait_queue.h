#ifndef LONEMS_SERVER_CHANNEL_WAIT_QUEUE_H_
#define LONEMS_SERVER_CHANNEL_WAIT_QUEUE_H_

#include <array>
#include <asio/steady_timer.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

#include "net/packets/user/wait_queue_packet.h"
#include "world/party/party.h"
#include "wz/waiting_lines_boss_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::server {

class ChannelServer;

using WaitQueueClock = std::chrono::steady_clock;

// What keeps a user, with its party, off a Boss tab line
enum class WaitQueueCheck : uint8_t {
  kAllowed,
  kInvalid,
  kNotHere,
  kCannotMove,
  kLevelOrQuest,
  kMemberOffline,
  kPartyMember,
  kFullParty,
  kAlreadyWaiting,
  kNoDestination,
  kEntryLimit,
};

// Server-only. One channel's Boss tab lines, on its game context
class WaitQueue {
 public:
  explicit WaitQueue(ChannelServer& server);

  // CP 577, answered with LP 710
  void CheckBossParty(user::User& user, uint32_t queue_type, uint32_t queue_id,
                      int32_t boss_index, int32_t difficulty);
  // CP 430 2
  void Register(user::User& user, uint32_t queue_type, uint32_t queue_id);
  // CP 430 3, from CUIWaitQueue. Ends the user's whole entry
  void Cancel(const user::User& user, uint32_t queue_type, uint32_t queue_id);
  // CP 430 4 and 5, the SP 11164 answer
  void AnswerReady(const user::User& user, bool ready);
  // Before the user leaves the channel. Its entry leaves the line
  void OnUserLeave(uint32_t character_id);
  void Stop();

 private:
  // One registration: a solo user, or a party leader with its members
  struct Entry {
    std::array<uint32_t, world::party::kMaxPartyMembers> character_ids{};
    uint8_t count = 0;
    bool party = false;
    WaitQueueClock::time_point registered;

    [[nodiscard]] bool Has(uint32_t character_id) const;
  };

  // The group asked SP 11164, and the members that answered ready
  struct ReadyCheck {
    std::vector<Entry> matched;
    std::vector<uint32_t> ready_ids;
    WaitQueueClock::time_point deadline;

    [[nodiscard]] bool IsReady(uint32_t character_id) const;
    [[nodiscard]] bool IsReady(const Entry& entry) const;
    [[nodiscard]] bool AllReady() const;
  };

  struct Line {
    const wz::WaitingLinesBossGradeInfo* grade = nullptr;
    uint32_t queue_type = 0;
    int32_t field_id = 0;
    uint8_t portal = 0;
    std::vector<Entry> waiting;
    std::optional<ReadyCheck> ready_check;
  };

  struct Group {
    std::array<user::User*, world::party::kMaxPartyMembers> users{};
    uint8_t count = 0;
    bool party = false;
  };

  [[nodiscard]] WaitQueueCheck CheckGroup(
      const user::User& user, const wz::WaitingLinesBossGradeInfo& grade,
      Group& group) const;
  [[nodiscard]] Line* FindLine(uint32_t queue_id);
  void Remove(uint32_t character_id,
              net::packets::wait_queue::WaitQueueNotice self,
              net::packets::wait_queue::WaitQueueNotice members,
              bool tell_self);
  void AfterMatchedLeft(Line& line, WaitQueueClock::time_point now);
  void TryMatch(Line& line, WaitQueueClock::time_point now);
  void EndReadyCheck(Line& line, WaitQueueClock::time_point now);
  void Enter(Line& line);
  void Tick();
  void ScheduleTick();
  void Send(uint32_t character_id, const Line& line,
            net::packets::wait_queue::WaitQueueReponseType type,
            net::packets::wait_queue::WaitQueueNotice notice,
            uint32_t field_id) const;

  ChannelServer& server_;
  asio::steady_timer timer_;
  bool ticking_ = false;
  bool stopped_ = false;
  std::vector<Line> lines_;
  // Character id to the waiting queue id of its line
  std::unordered_map<uint32_t, uint32_t> line_of_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_WAIT_QUEUE_H_
