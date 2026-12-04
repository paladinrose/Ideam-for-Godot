/**
 * @file compute_bridges_compile_check.cpp
 * @brief Compile-time verification unit ensuring all 10 `ideam_foundation/core/compute`
 *        RenderingDevice bridge headers parse cleanly under C++26.
 */

#include "core/compute/compute_common.h"
#include "core/compute/rd_async_readback_poll_transform_logic.h"
#include "core/compute/rd_compute_dispatch_indirect_prep_transform_logic.h"
#include "core/compute/rd_compute_pipeline_dispatch_transform_logic.h"
#include "core/compute/rd_push_constant_pack_transform_logic.h"
#include "core/compute/rd_selection_bitset_compact_query_logic.h"
#include "core/compute/rd_std140_std430_layout_pack_transform_logic.h"
#include "core/compute/rd_storage_buffer_sync_transform_logic.h"
#include "core/compute/rd_texture_2drd_bridge_transform_logic.h"
#include "core/compute/rd_vertex_attribute_buffer_bridge_transform_logic.h"
#include "core/compute/rd_workgroup_tile_partition_metadata_logic.h"
