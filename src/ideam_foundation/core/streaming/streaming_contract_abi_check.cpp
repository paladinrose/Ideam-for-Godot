/**
 * @file streaming_contract_abi_check.cpp
 * @brief Pure C++26 compile-time ABI verification unit for `core/streaming/` headers.
 */

#include "streaming_contract_types.h"
#include "i_streaming_channel_handler.h"
#include "i_streaming_pager_backend.h"

#include <type_traits>

namespace ideam::core {

static_assert(STREAMING_CHANNEL_TYPE_INSTANCING != 0u);
static_assert(STREAMING_CHANNEL_TYPE_PARTICLES != 0u);
static_assert(STREAMING_CHANNEL_TYPE_AGENTS != 0u);
static_assert(STREAMING_CHANNEL_TYPE_CUSTOM != 0u);

static_assert(STREAMING_CHANNEL_TYPE_INSTANCING != STREAMING_CHANNEL_TYPE_PARTICLES);
static_assert(STREAMING_CHANNEL_TYPE_INSTANCING != STREAMING_CHANNEL_TYPE_AGENTS);
static_assert(STREAMING_CHANNEL_TYPE_INSTANCING != STREAMING_CHANNEL_TYPE_CUSTOM);
static_assert(STREAMING_CHANNEL_TYPE_PARTICLES != STREAMING_CHANNEL_TYPE_AGENTS);
static_assert(STREAMING_CHANNEL_TYPE_PARTICLES != STREAMING_CHANNEL_TYPE_CUSTOM);
static_assert(STREAMING_CHANNEL_TYPE_AGENTS != STREAMING_CHANNEL_TYPE_CUSTOM);

static_assert(alignof(StreamingKeyPOD) == 16);
static_assert(alignof(StreamingTargetPOD) == 16);
static_assert(alignof(StreamingTierBandPOD) == 16);
static_assert(alignof(StreamingChannelDescPOD) == 64);
static_assert(alignof(StreamingRequestPOD) == 16);
static_assert(alignof(StreamingCompletionPOD) == 16);

static_assert(std::has_virtual_destructor_v<IStreamingChannelHandler>);
static_assert(std::has_virtual_destructor_v<IStreamingPagerBackend>);

} // namespace ideam::core
