#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "game/character/character_data.h"
#include "game/field/field_manager.h"
#include "game/quest/quest_demand.h"
#include "game/reward/reward.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/user/quest_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/quest_info.h"

namespace lonems::server {

namespace {

using net::packets::quest::kMaxRewardMobLists;
using net::packets::quest::RewardMobList;

// A quest-gated drop is listed until the character completes its quest
bool CanDropFor(const game::character::CharacterData& character,
                const game::reward::ItemDropper& dropper) {
  return dropper.quest_id == 0 ||
         game::quest::GetQuestState(character, dropper.quest_id) !=
             game::quest::QuestState::kComplete;
}

}  // namespace

// CWvsContext::SendRewardMobListRequest 0x16D6490, a quest's demand items
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kRewardMobListRequest) {
  const uint16_t count = packet.Decode2();
  if (packet.failed() || count > kMaxRewardMobLists ||
      packet.remaining() != size_t{count} * sizeof(uint32_t)) {
    util::LogDebug("[{}] Dropped a malformed CP 399 from {}.", server.name(),
                   client.character_id());
    return;
  }
  std::array<int32_t, kMaxRewardMobLists> item_ids{};
  for (size_t i = 0; i < count; ++i) {
    item_ids[i] = static_cast<int32_t>(packet.Decode4());
  }

  const std::shared_ptr<const game::reward::RewardInfo>& rewards =
      server.field_manager().rewards();
  const wz::QuestInfo& quests = wz::QuestInfo::Get();
  std::vector<int32_t> mob_ids;
  std::array<size_t, kMaxRewardMobLists> list_ends{};
  for (size_t i = 0; i < count; ++i) {
    const int32_t item_id = item_ids[i];
    const size_t list_begin = mob_ids.size();
    if (!quests.IsCompleteDemandItem(item_id)) {
      util::LogDebug("[{}] CP 399 from {} asked for {}, no quest demands it.",
                     server.name(), client.character_id(), item_id);
    } else if (rewards != nullptr &&
               !std::ranges::contains(std::span(item_ids).first(i), item_id)) {
      for (const game::reward::ItemDropper& dropper :
           rewards->GetDroppers(item_id)) {
        const bool listed =
            mob_ids.size() > list_begin && mob_ids.back() == dropper.mob_id;
        if (!listed && CanDropFor(client.character_data(), dropper)) {
          mob_ids.push_back(dropper.mob_id);
        }
      }
    }
    list_ends[i] = mob_ids.size();
  }

  std::array<RewardMobList, kMaxRewardMobLists> lists{};
  size_t list_begin = 0;
  for (size_t i = 0; i < count; ++i) {
    lists[i].mob_ids =
        std::span(mob_ids).subspan(list_begin, list_ends[i] - list_begin);
    list_begin = list_ends[i];
  }
  client.socket().SendPacket(
      net::packets::quest::RewardMobListResult(std::span(lists).first(count)));
}

}  // namespace lonems::server
