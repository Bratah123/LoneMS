#include "game/job/job_remote_view.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/job/job_event.h"
#include "net/packet.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::job {

namespace {

struct JobRemoteViewEntry {
  JobScope scope;
  JobRemoteViewHook hook;
};

std::vector<JobRemoteViewEntry>& JobRemoteViewHooks() {
  static std::vector<JobRemoteViewEntry> hooks;
  return hooks;
}

}  // namespace

void RemoteViewPackets::Add(net::OutPacket&& packet) {
  if (count_ >= packets_.size()) {
    util::LogError("[Job] a remote view built more than {} packets",
                   packets_.size());
    return;
  }
  packets_[count_++].emplace(std::move(packet));
}

void RegisterJobRemoteView(const JobScope scope, const JobRemoteViewHook hook) {
  JobRemoteViewHooks().push_back({.scope = scope, .hook = hook});
}

bool FreezeJobRemoteViews() {
  std::vector<JobRemoteViewEntry>& hooks = JobRemoteViewHooks();
  std::ranges::stable_sort(hooks, {}, [](const JobRemoteViewEntry& entry) {
    return entry.scope.kind();
  });
  bool valid = true;
  for (size_t i = 0; i < hooks.size(); ++i) {
    for (size_t j = 0; j < i; ++j) {
      if (hooks[j].scope == hooks[i].scope) {
        util::LogError("[Job] two remote view hooks with one scope");
        valid = false;
      }
    }
  }
  hooks.shrink_to_fit();
  util::LogInfo("[Job] {} remote view hooks registered", hooks.size());
  return valid;
}

void BuildRemoteView(const user::User& owner, const RemoteView view,
                     RemoteViewPackets& out) {
  const int32_t job = owner.character_data().character_stat().job;
  for (const JobRemoteViewEntry& entry : JobRemoteViewHooks()) {
    if (entry.scope.Matches(job)) {
      entry.hook(owner, view, out);
    }
  }
}

}  // namespace lonems::game::job
