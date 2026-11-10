#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_SOUL_COLLECTION_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_SOUL_COLLECTION_PACKET_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// LP 303, CWvsContext::OnChangeSoulCollectionResult 0x167B730 clears the lock
[[nodiscard]] OutPacket ChangeSoulCollectionResult(int32_t page,
                                                   int32_t set_soul);

// LP 304, CWvsContext::OnSelectSoulCollectionResult 0x1676590 clears the lock
[[nodiscard]] OutPacket SelectSoulCollectionResult();

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_SOUL_COLLECTION_PACKET_H_
