#include <chrono>
#include <cstdint>
#include <string_view>

#include "game/field/field.h"
#include "game/skill/instance_table.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/field/user_pool_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "server/server_config.h"
#include "server/server_settings.h"
#include "user/look/user_look.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

// CWvsContext::SendEmotionChange 0x16FFAF5 drops an emotion above 44
constexpr int32_t kMaxEmotion = 44;
// CUserLocal::Update 0x152A359 sends -1: the emotion holds until replaced
constexpr int32_t kEmotionDurationUntilChanged = -1;

}  // namespace

// CWvsContext::RequestInstanceTable 0x171FF70
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRequestInstanceTable) {
  const std::string_view table = packet.DecodeStr();
  const auto row = static_cast<int32_t>(packet.Decode4());
  const auto column = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  const game::skill::InstanceTableResult result =
      game::skill::GetInstanceTable(table, row, column);
  if (!result.right_result) {
    util::LogWarn("[{}] Instance table {} row {} column {} is not known",
                  server.name(), table, row, column);
  }
  client.socket().SendPacket(net::packets::wvs_context::ResultInstanceTable(
      table, row, column, result));
}

// CWvsContext::OnEnterGame 0x16A17A2 sends it empty on every stage entry
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserUpdateMapleTVShowTime) {
  client.socket().SendPacket(net::packets::wvs_context::UpdateMapleTvShowTime(
      kMapleTvShowStartMillis, kMapleTvShowEndMillis));
}

// CWvsContext::CheckOpBoardHasNew 0x1673250. OnUpdateGMBoard compares its u32
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kOpBoardHasNewRequest) {
  const ServerSettings& settings = GetServerSettings();
  client.socket().SendPacket(net::packets::wvs_context::UpdateGmBoard(
      settings.gm_board_index, settings.gm_board_url));
}

// CWvsContext::SendEmotionChange 0x16FFA80 and CUserLocal::Update 0x152A319
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserEmotion) {
  game::field::Field* field = client.field();
  const auto emotion = static_cast<int32_t>(packet.Decode4());
  const auto duration = static_cast<int32_t>(packet.Decode4());
  const bool by_item_option = packet.Decode1() != 0;
  if (field == nullptr || packet.failed()) {
    return;
  }
  if (emotion < 0 || emotion > kMaxEmotion ||
      duration < kEmotionDurationUntilChanged) {
    util::LogWarn("[{}] Character {} sent emotion {} for {} ms", server.name(),
                  client.character_id(), emotion, duration);
    return;
  }
  if (!client.look().TryEmotionChange(std::chrono::steady_clock::now())) {
    return;
  }
  field->OnUserEmotion(client, emotion, duration, by_item_option);
}

// CWvsContext::SendRequestSessionValue 0x16870B0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kRequestSessionValue) {
  const std::string_view key = packet.DecodeStr();
  const bool reset = packet.Decode1() != 0;
  if (packet.failed() || packet.remaining() != 0 || key.empty() ||
      key.size() > user::kMaxSessionValueKeyLength) {
    return;
  }
  if (!client.TakeSessionValueRequest(std::chrono::steady_clock::now())) {
    return;
  }
  const user::SessionValueText value = client.TakeSessionValue(key, reset);
  client.socket().SendPacket(
      net::packets::wvs_context::SessionValue(key, value.view()));
}

}  // namespace lonems::server
