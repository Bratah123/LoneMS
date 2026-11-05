#ifndef LONEMS_GAME_JOB_JOB_REMOTE_VIEW_H_
#define LONEMS_GAME_JOB_JOB_REMOTE_VIEW_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "game/job/job_event.h"
#include "net/packet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::job {

// The most packets one view hook may build for one user and one view
inline constexpr size_t kMaxRemoteViewPackets = 2;

enum class RemoteView : uint8_t { kEnter, kLeave };

// Packets that show one user's per-job objects to a viewer
class RemoteViewPackets {
 public:
  // Drops a packet past kMaxRemoteViewPackets with an error line
  void Add(net::OutPacket&& packet);
  template <typename Send>
  void ForEach(const Send& send) const {
    for (const std::optional<net::OutPacket>& packet : packets_) {
      if (packet) {
        send(*packet);
      }
    }
  }

 private:
  std::array<std::optional<net::OutPacket>, kMaxRemoteViewPackets> packets_;
  size_t count_ = 0;
};

// Reads the owner and builds packets, never changes anything
using JobRemoteViewHook = void (*)(const user::User& owner, RemoteView view,
                                   RemoteViewPackets& out);

// Static init only, before FreezeJobRemoteViews
void RegisterJobRemoteView(JobScope scope, JobRemoteViewHook hook);
// Sorts hooks broad to narrow. False on two hooks with one scope
[[nodiscard]] bool FreezeJobRemoteViews();
// Runs every hook matching the owner's job
void BuildRemoteView(const user::User& owner, RemoteView view,
                     RemoteViewPackets& out);

}  // namespace lonems::game::job

#define LONEMS_JOB_REMOTE_VIEW_IMPL(scope, counter)                            \
  static void LONEMS_JOB_EVENT_CONCAT(LoneMSJobRemoteView, counter)(           \
      const ::lonems::user::User& owner, ::lonems::game::job::RemoteView view, \
      ::lonems::game::job::RemoteViewPackets& out);                            \
  [[maybe_unused]] static const bool LONEMS_JOB_EVENT_CONCAT(                  \
      kLoneMSJobRemoteViewRegistered, counter) = [] {                          \
    using ::lonems::game::job::JobScope;                                       \
    ::lonems::game::job::RegisterJobRemoteView(                                \
        scope, &LONEMS_JOB_EVENT_CONCAT(LoneMSJobRemoteView, counter));        \
    return true;                                                               \
  }();                                                                         \
  static void LONEMS_JOB_EVENT_CONCAT(LoneMSJobRemoteView, counter)(           \
      [[maybe_unused]] const ::lonems::user::User& owner,                      \
      [[maybe_unused]] ::lonems::game::job::RemoteView view,                   \
      [[maybe_unused]] ::lonems::game::job::RemoteViewPackets& out)
#define LONEMS_JOB_REMOTE_VIEW(scope) \
  LONEMS_JOB_REMOTE_VIEW_IMPL(scope, __COUNTER__)

#endif  // LONEMS_GAME_JOB_JOB_REMOTE_VIEW_H_
