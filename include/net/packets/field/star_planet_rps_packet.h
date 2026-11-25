#ifndef LONEMS_NET_PACKETS_FIELD_STAR_PLANET_RPS_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_STAR_PLANET_RPS_PACKET_H_

#include <cstdint>
#include <string_view>

#include "net/packet.h"

namespace lonems::net::packets::star_planet_rps {

// CUIMissionRps::SetUserSelectRps 0x85F5B0 / SetSvrSelectRps 0x85F660
enum class RpsSelect : int32_t {
  kRock = 0,
  kPaper = 1,
  kScissors = 2,
  // Any value above 2 hides the hand
  kNone = 3,
};

// CUIMissionRps::SetResult 0x85F710 layers win, draw, lose, lose
enum class RpsResult : int32_t {
  kWin = 0,
  kDraw = 1,
  kLose = 2,
  // The second lose layer: the WZ timeover canvas is never loaded
  kTimeOver = 3,
};

// CField_StarPlanetRps::OnGameState 0x860900 acts on these two only
enum class RpsGameState : int32_t {
  // CUIMissionRps::OnRoundReset and a 3999 ms countdown
  kCountDown = 3,
  // Destroys the window
  kClose = 7,
};

// CUIMissionRps::OnScore 0x85FAF0: hearts and the three %lld numbers
struct RpsScore {
  int32_t life = 0;
  uint64_t score = 0;
  uint64_t save_score = 0;
  uint64_t rank_score = 0;

  void Encode(OutPacket& packet) const;
};

// LP 1022
[[nodiscard]] OutPacket SPRpsGameInit(int32_t round, const RpsScore& score);
// LP 1023
[[nodiscard]] OutPacket SPRpsGameState(RpsGameState state);
// LP 1024
[[nodiscard]] OutPacket SPRpsGameReady(int32_t round);
// A mission the WZ lacks makes the client never open the round
[[nodiscard]] OutPacket SPRpsGameStart(int32_t round, int32_t limit_ms,
                                       RpsSelect server_select,
                                       int32_t mission_type,
                                       int32_t mission_sub);
// LP 1026
[[nodiscard]] OutPacket SPRpsGameScore(const RpsScore& score);
// LP 1027
[[nodiscard]] OutPacket SPRpsGameLeaveAck();
// The client answers when its modal result dialog closes
[[nodiscard]] OutPacket SPRpsGameResult(int32_t round, RpsSelect server_select,
                                        RpsResult result, const RpsScore& score,
                                        std::string_view message);

}  // namespace lonems::net::packets::star_planet_rps

#endif  // LONEMS_NET_PACKETS_FIELD_STAR_PLANET_RPS_PACKET_H_
