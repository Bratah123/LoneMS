#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "game/character/avatar_look.h"
#include "game/character/new_character.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field.h"
#include "game/field/star_planet/rhythm_game_jp.h"
#include "game/field/star_planet/star_planet_rps.h"
#include "game/field/star_planet/typing_game.h"
#include "game/star_planet/star_planet.h"
#include "net/client_socket.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/field/star_planet_rps_packet.h"
#include "net/packets/field/typing_game_packet.h"
#include "net/packets/wvs_context/star_planet_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/star_planet_matching.h"
#include "server/channel/star_planet_world_events.h"
#include "server/server_settings.h"
#include "user/star_planet/user_star_planet.h"
#include "user/user.h"
#include "util/ascii.h"
#include "util/log.h"
#include "util/time.h"
#include "world/channel.h"
#include "world/world.h"

namespace lonems::server {

namespace {

namespace sp = game::star_planet;
namespace spc = game::constants;
namespace spp = net::packets::star_planet;
namespace sp_run = game::field::star_planet;

enum class StarPlanetRankRequest : uint8_t {
  // CWvsContext::GetStarPlanetRankerList 0x169F5B0
  kRankerList = 0,
  // CWvsContext::ResetShiningStarNoticeQREx 0x1676780
  kResetShiningStarNotice = 2,
  // CWvsContext::SearchStarPlanetRankUser 0x16AC130
  kSearchUser = 4,
  // CUser::GetStarPlanetRank 0x141AC70
  kUpdateUserRankInfo = 5,
};

[[nodiscard]] std::span<const sp::StarPlanetBoardRow> StarPlanetTopRows(
    const sp::StarPlanetBoard& board, const uint8_t index,
    const int32_t list_size) {
  const std::vector<sp::StarPlanetBoardRow>& rows = board.rows[index];
  return std::span(rows).first(
      std::min(rows.size(), static_cast<size_t>(std::max(0, list_size))));
}

[[nodiscard]] std::span<const sp::StarPlanetBoardRow> StarPlanetNearRows(
    const sp::StarPlanetBoard& board, const uint8_t index,
    const uint32_t character_id, const int32_t near_rows) {
  const int32_t rank = board.RankOf(index, character_id);
  const std::vector<sp::StarPlanetBoardRow>& rows = board.rows[index];
  if (rank <= 0 || std::cmp_greater(rank, rows.size())) {
    return {};
  }
  const auto around = static_cast<size_t>(std::max(0, near_rows));
  const size_t at = static_cast<size_t>(rank) - 1;
  const size_t first = at > around ? at - around : 0;
  const size_t last = std::min(rows.size(), at + around + 1);
  return std::span(rows).subspan(first, last - first);
}

[[nodiscard]] const sp::StarPlanetBoardRow* FindStarPlanetRowByName(
    const sp::StarPlanetBoard& board, const std::string_view name) {
  for (const std::vector<sp::StarPlanetBoardRow>& rows : board.rows) {
    const auto found =
        std::ranges::find_if(rows, [name](const sp::StarPlanetBoardRow& row) {
          return util::EqualsIgnoreCase(row.name_view(), name);
        });
    if (found != rows.end()) {
      return &*found;
    }
  }
  return nullptr;
}

void SendStarPlanetRankerList(user::User& client, const uint8_t index,
                              const int32_t version) {
  const sp::StarPlanetBoard* board = client.star_planet().board();
  const sp::StarPlanetData* data = client.star_planet().data();
  if (board == nullptr || data == nullptr) {
    return;
  }
  const bool has_list = version != board->version;
  client.socket().SendPacket(spp::StarPlanetRankerList(
      index, board->version, has_list,
      has_list ? StarPlanetTopRows(*board, index, data->ranker_list_size)
               : std::span<const sp::StarPlanetBoardRow>{}));
  client.socket().SendPacket(spp::StarPlanetUserNearRankerList(
      index, StarPlanetNearRows(*board, index, client.character_id(),
                                data->near_rows)));
}

void SearchStarPlanetUser(user::User& client, const std::string_view name) {
  const sp::StarPlanetBoard* board = client.star_planet().board();
  const sp::StarPlanetBoardRow* found =
      board != nullptr ? FindStarPlanetRowByName(*board, name) : nullptr;
  client.socket().SendPacket(spp::StarPlanetSearchUser(
      name,
      found != nullptr ? spp::StarPlanetSearchResult::kSuccess
                       : spp::StarPlanetSearchResult::kUnReg,
      board, found));
}

void ResetShiningStarNotice(user::User& client) {
  if (client.star_planet().record().notice_pending == 0) {
    return;
  }
  client.star_planet().mutable_record().notice_pending = 0;
  client.MarkDirty();
  client.star_planet().SendShiningStarQuestEx();
}

}  // namespace

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kStarPlanetRequest) {
  const auto request = static_cast<StarPlanetRankRequest>(packet.Decode1());
  const auto now = std::chrono::steady_clock::now();
  switch (request) {
    case StarPlanetRankRequest::kRankerList: {
      const uint8_t index = packet.Decode1();
      const auto version = static_cast<int32_t>(packet.Decode4());
      if (packet.failed() || !spc::IsStarPlanetRankIndex(index)) {
        LogMalformed(server, client, "StarPlanetRequest/RankerList");
        client.socket().Close();
        return;
      }
      if (client.star_planet().TryRankerListRequest(index, now)) {
        SendStarPlanetRankerList(client, index, version);
      }
      return;
    }
    case StarPlanetRankRequest::kResetShiningStarNotice:
      if (packet.remaining() != 0) {
        LogMalformed(server, client, "StarPlanetRequest/ResetNotice");
        client.socket().Close();
        return;
      }
      ResetShiningStarNotice(client);
      return;
    case StarPlanetRankRequest::kSearchUser: {
      const std::string_view name = packet.DecodeStr();
      static_cast<void>(packet.Decode4());
      static_cast<void>(packet.Decode4());
      if (packet.failed() ||
          name.size() < game::character::kMinCharacterNameLength ||
          name.size() > game::character::kMaxCharacterNameLength) {
        LogMalformed(server, client, "StarPlanetRequest/SearchUser");
        client.socket().Close();
        return;
      }
      if (client.star_planet().TrySearchRequest(now)) {
        SearchStarPlanetUser(client, name);
      }
      return;
    }
    case StarPlanetRankRequest::kUpdateUserRankInfo: {
      const uint8_t index = packet.Decode1();
      if (packet.failed() || !spc::IsStarPlanetRankIndex(index)) {
        LogMalformed(server, client, "StarPlanetRequest/UpdateUserRankInfo");
        client.socket().Close();
        return;
      }
      if (client.star_planet().TryRankInfoRequest(index, now)) {
        client.star_planet().SendPointInfo(index, util::NowUnixMillis());
      }
      return;
    }
  }
  util::LogWarn("[{}] Character {} sent Star Planet request {}", server.name(),
                client.character_id(), std::to_underlying(request));
}

// CField::SendTransferToHubRequest 0x78F780: u8 channel, u32 field, u32 time
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserTransferToHubRequest) {
  const uint8_t channel_id = packet.Decode1();
  static_cast<void>(packet.Decode4());
  static_cast<void>(packet.Decode4());
  if (packet.failed()) {
    client.socket().Close();
    return;
  }
  const TransferChannelResult result = server.TransferToHub(
      client, channel_id, std::chrono::steady_clock::now());
  if (result == TransferChannelResult::kMigrated) {
    return;
  }
  if (result == TransferChannelResult::kRefused) {
    util::LogInfo("[{}] Star Planet transfer of character {} to {} refused.",
                  server.name(), client.character_id(), channel_id);
  }
  client.socket().SendPacket(net::packets::field::TransferChannelReqIgnored(
      net::packets::field::TransferChannelReqIgnoredCode::
          kCannotMoveToChannel));
}

// CWvsContext::SendUserCountRequest 0x166F930: no fields
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kChannelUserCountRequest) {
  if (!client.star_planet().TryUserCountRequest(util::NowSteadyMillis())) {
    return;
  }
  const ServerSettings& settings = GetServerSettings();
  std::array<net::packets::wvs_context::StarPlanetChannelUserCount,
             spc::kStarPlanetMaxChannels>
      counts{};
  std::size_t size = 0;
  for (uint8_t i = 0; i < settings.StarPlanetChannelCount(); ++i) {
    const auto channel_id =
        static_cast<uint8_t>(spc::kStarPlanetFirstChannel + i);
    const world::Channel* channel = server.world().GetChannel(channel_id);
    if (channel == nullptr) {
      continue;
    }
    counts.at(size++) = {.channel_id = channel_id,
                         .user_count = channel->star_planet_user_count()};
  }
  client.socket().SendPacket(net::packets::wvs_context::StarPlanetUserCount(
      std::span(counts).first(size)));
}

// CUIStarPlanetMiniGameConfig::OnCustomizingOptionIcon 0x129DB50
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kSetStarplanetMiniGameCustomizingOption) {
  const auto game_id = static_cast<int32_t>(packet.Decode4());
  const auto category = static_cast<int32_t>(packet.Decode4());
  const auto option = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || !client.star_planet().TryMatchingRequest(
                             std::chrono::steady_clock::now())) {
    return;
  }
  StarPlanetMatching::SetCustomizingOption(client, game_id, category, option);
}

// CUIStarPlanetMiniGameResult::OnButtonClicked 0x12A0B00, the game is unused
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kStarPlanetMatchingReentrance) {
  static_cast<void>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  server.star_planet_matching().Reenter(client);
}

// CUIStarPlanetMiniGameResult::OnButtonClose 0x12A0A60
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kStarPlanetResultUIExitScript) {
  static_cast<void>(server.star_planet_matching().ReturnToArena(client));
}

// CUIStarPlanetMatching::OnButtonMatchingReq 0x1298700
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kStarPlanetMatchingRegisterReq) {
  const auto game_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  server.star_planet_matching().Register(client, game_id);
}

// CUIStarPlanetMatching::OnButtonMatchingCancle 0x1299E60
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kStarPlanetMatchingUnRegisterReq) {
  const auto game_id = static_cast<int32_t>(packet.Decode4());
  static_cast<void>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  server.star_planet_matching().UnRegister(client, game_id);
}

// CUIStarPlanetMatching::OnButtonPartyPlayStart 0x129A840
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kStarPlanetMatchingJoinPartyPlayReq) {
  const auto game_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  server.star_planet_matching().JoinPartyPlay(client, game_id);
}

// CUIStarPlanetMatching::OnButtonMatchingAccept 0x12987C0
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kStarPlanetMatchingTransferAssent) {
  const auto game_id = static_cast<int32_t>(packet.Decode4());
  static_cast<void>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  server.star_planet_matching().TransferAssent(client, game_id);
}

// CUIStarPlanetMatching::OnButtonHelp 0x1298600
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kStarPlanetMatchingHelpScript) {
  const auto game_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || !client.star_planet().TryMatchingRequest(
                             std::chrono::steady_clock::now())) {
    return;
  }
  server.star_planet_matching().CloseWindow(client, game_id);
}

// CUIStarPlanetTrendShop::OnButtonDressUp 0x12B72B0: u32 n, n item ids
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kStarPlanetTrendShopSetAvatar) {
  const uint32_t count = packet.Decode4();
  if (packet.failed() || count > game::character::kBodyPartCount) {
    util::LogDebug("[StarPlanet] CP 580 from {} with {} items refused",
                   client.character_id(), count);
    return;
  }
  std::array<int32_t, game::character::kBodyPartCount> item_ids{};
  for (uint32_t index = 0; index < count; ++index) {
    item_ids[index] = static_cast<int32_t>(packet.Decode4());
  }
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  client.star_planet().OnTrendShopSetAvatar(
      std::span(item_ids).first(static_cast<size_t>(count)));
}

// CUIStarPlanetTrendShop::OnButtonRestoreAvatar 0x12B8660: header only
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kStarPlanetTrendShopRestoreAvatar) {
  client.star_planet().OnTrendShopRestoreAvatar();
}

// CUIStarPlanetInvitation::CheckInvitation 0xCFDE60
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kStarPlanetInvitationAccept) {
  const auto invitation_type = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  server.star_planet_world_events().AcceptInvitation(client, invitation_type);
}

// CUIStarPlanetInvitationWaiting::OnButtonClicked 0xCFE0C0
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kStarPlanetInvitationCancle) {
  const auto invitation_type = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  server.star_planet_world_events().CancelInvitation(client, invitation_type);
}

// CUIThemeWorldBingo::OnButtonClicked 0x88ABB0: a card cell
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kStarPlanetHBingoCheckNumber) {
  const uint32_t cell = packet.Decode4();
  const uint32_t number = packet.Decode4();
  if (packet.failed()) {
    return;
  }
  server.star_planet_world_events().OnBingoCheckNumber(client, cell, number);
}

// CUIThemeWorldBingo::OnButtonClicked 0x88ABB0: the Bingo button
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kStarPlanetHBingoCheckBingo) {
  const uint32_t round = packet.Decode4();
  if (packet.failed()) {
    return;
  }
  server.star_planet_world_events().OnBingoCheckBingo(client, round);
}

// CUIStarPlanetHundredRps::DoSelect 0x897460
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kStarPlanetHRpsSelected) {
  const uint32_t select = packet.Decode4();
  if (packet.failed()) {
    return;
  }
  server.star_planet_world_events().OnRpsSelect(client, select);
}

// CUIMissionRps::DoSelect 0x862F50
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSPRpsGameUserSelect) {
  const uint32_t select = packet.Decode4();
  sp_run::StarPlanetRpsRun* run = sp_run::StarPlanetRpsRunOf(client);
  if (packet.failed() || run == nullptr ||
      std::cmp_greater(
          select, std::to_underlying(
                      net::packets::star_planet_rps::RpsSelect::kScissors))) {
    return;
  }
  run->OnUserSelect(
      *client.field()->instance(), client,
      static_cast<net::packets::star_planet_rps::RpsSelect>(select));
}

// CUIMissionRps::OnResult 0x862C10: the result echo and a constant 1
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSPRpsGameAnswer) {
  static_cast<void>(packet.Decode4());
  static_cast<void>(packet.Decode4());
  sp_run::StarPlanetRpsRun* run = sp_run::StarPlanetRpsRunOf(client);
  if (packet.failed() || run == nullptr) {
    return;
  }
  run->OnAnswer(*client.field()->instance(), client);
}

// CUIMissionRps::OnButtonClicked 0x863200 after the SP 12562 YesNo
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSPRpsGameLeave) {
  sp_run::StarPlanetRpsRun* run = sp_run::StarPlanetRpsRunOf(client);
  if (run == nullptr) {
    return;
  }
  run->OnLeaveRequest(*client.field()->instance(), client);
}

// CField_TypingGame::OnChatMsg 0x86F0E0: the first word equal to the line
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kTypingGameCheckMsg) {
  const uint32_t mob_id = packet.Decode4();
  const std::string_view text = packet.DecodeStr();
  sp_run::TypingGameRun* run = sp_run::TypingGameRunOf(client);
  if (packet.failed() || run == nullptr ||
      text.size() > sp_run::kTypingWordMaxLength) {
    return;
  }
  run->OnCheckMsg(*client.field()->instance(), client, mob_id, text);
}

// CField_TypingGame::Update 0x8753D0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kTypingGameWordMobAttack) {
  const uint32_t mob_id = packet.Decode4();
  sp_run::TypingGameRun* run = sp_run::TypingGameRunOf(client);
  if (packet.failed() || run == nullptr) {
    return;
  }
  run->OnWordMobAttack(*client.field()->instance(), client, mob_id);
}

// CField_TypingGame::ProcessActionBar 0x86BCB0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kTypingGameSkillAttack) {
  const uint32_t skill = packet.Decode4();
  sp_run::TypingGameRun* run = sp_run::TypingGameRunOf(client);
  if (packet.failed() || run == nullptr) {
    return;
  }
  using net::packets::typing_game::TypingSkillType;
  switch (static_cast<TypingSkillType>(skill)) {
    case TypingSkillType::kBlind:
    case TypingSkillType::kRecoverHp:
    case TypingSkillType::kEliminateSameColor:
      run->OnSkillAttack(*client.field()->instance(), client,
                         static_cast<TypingSkillType>(skill));
      return;
    default:
      return;
  }
}

// CField_TypingGame::ProcessActionBar 0x86BCB0 action id 1
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kTypingGameFieldOut) {
  sp_run::TypingGameRun* run = sp_run::TypingGameRunOf(client);
  if (run == nullptr) {
    return;
  }
  run->OnFieldOut(*client.field()->instance(), client);
}

// CUIRhythmGameJp::SendSequenceRequest 0x131D7F0
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kRhythmGameJpSequenceRequest) {
  const uint32_t sequence_id = packet.Decode4();
  sp_run::RhythmGameJpRun* run = sp_run::RhythmGameJpRunOf(client);
  if (packet.failed() || run == nullptr) {
    return;
  }
  run->OnSequenceRequest(*client.field()->instance(), client, sequence_id);
}

// CUIRhythmGameJp::SendNoteInput 0x131D890
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kRhythmGameJpNoteInput) {
  sp_run::RhythmGameJpNoteInput input;
  input.sequence_id = packet.Decode4();
  input.success = packet.Decode1() != 0;
  input.timeout = packet.Decode1() != 0;
  const uint16_t count = packet.Decode2();
  if (packet.failed() || count > sp_run::kStarStepMaxNotes) {
    return;
  }
  const std::span<const uint8_t> keys = packet.DecodeBuffer(count);
  sp_run::RhythmGameJpRun* run = sp_run::RhythmGameJpRunOf(client);
  if (packet.failed() || run == nullptr) {
    return;
  }
  input.count = static_cast<uint8_t>(count);
  std::ranges::copy(keys, input.keys.begin());
  run->OnNoteInput(*client.field()->instance(), client, input);
}

// CField_RhythmGameJp::SendEmotion 0x867320, an exclusive request
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kRhythmGameJpEmotion) {
  const auto emotion = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    client.socket().Close();
    return;
  }
  sp_run::RhythmGameJpRun* run = sp_run::RhythmGameJpRunOf(client);
  if (run == nullptr ||
      !run->OnEmotion(*client.field()->instance(), client, emotion)) {
    client.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  }
}

}  // namespace lonems::server
