#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_DOJANG_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_DOJANG_PACKET_H_

#include <span>

#include "net/packet.h"

namespace lonems::world::dojang {
struct DojangRanker;
}

namespace lonems::net::packets::wvs_context {

[[nodiscard]] OutPacket DojangRankingResult(
    std::span<const world::dojang::DojangRanker> rows);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_DOJANG_PACKET_H_
