/*
 * Copyright © 2025 Valve Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#include "bvh/build_interface.h"
#include "meta/radv_meta.h"

#include "vk_micromap.h"
#include "vk_common_entrypoints.h"

static const uint32_t micromap_copy_spv[] = {
#include "bvh/micromap_copy.spv.h"
};

static const uint32_t micromap_global_prefix_sum_spv[] = {
#include "bvh/micromap_global_prefix_sum.spv.h"
};

static const uint32_t micromap_local_prefix_sum_spv[] = {
#include "bvh/micromap_local_prefix_sum.spv.h"
};

static const uint32_t micromap_transcode_spv[] = {
#include "bvh/micromap_transcode.spv.h"
};

struct micromap_layout {
   uint32_t triangle_count;

   uint32_t data_offset;
   uint32_t data_size;

   uint32_t size;

   /* scratch */
   uint32_t prefix_sum_partition_count;
   uint32_t prefix_sum_partitions_offset;
   uint32_t local_prefix_sum_offset;
   uint32_t scratch_size;
};

static struct micromap_layout
get_micromap_layout(const VkMicromapBuildInfoEXT *pBuildInfo)
{
   struct micromap_layout layout = {0};

   layout.data_offset = sizeof(struct radv_micromap_header);

   for (uint32_t i = 0; i < pBuildInfo->usageCountsCount; i++) {
      const VkMicromapUsageEXT *usage;
      if (pBuildInfo->pUsageCounts)
         usage = pBuildInfo->pUsageCounts + i;
      else
         usage = pBuildInfo->ppUsageCounts[i];

      layout.triangle_count += usage->count;
      layout.data_offset += usage->count * sizeof(struct radv_micromap_triangle_header);

      uint32_t subtriangle_count = 1u << (usage->subdivisionLevel * 2);
      /* Always use 4-state opacity to avoid divergence during traversal. */
      layout.data_size += usage->count * MAX2(DIV_ROUND_UP(subtriangle_count * 2, 8), sizeof(uint32_t));
   }

   layout.size = align(layout.data_offset + layout.data_size, 16);

   layout.prefix_sum_partition_count = DIV_ROUND_UP(layout.triangle_count, 64);

   uint32_t offset = 0;

   layout.prefix_sum_partitions_offset = offset;
   offset += sizeof(struct radv_micromap_prefix_sum_partition) * layout.prefix_sum_partition_count;

   layout.local_prefix_sum_offset = offset;
   offset += sizeof(uint32_t) * layout.triangle_count;

   layout.scratch_size = offset;

   return layout;
}

static void
radv_bvh_build_bind_pipeline(VkCommandBuffer commandBuffer, enum radv_meta_object_key_type type, const uint32_t *spirv,
                             uint32_t spirv_size, uint32_t push_constants_size, uint32_t flags)
{
   VK_FROM_HANDLE(radv_cmd_buffer, cmd_buffer, commandBuffer);
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);

   struct vk_acceleration_structure_build_args build_args = {
      .subgroup_size = 64,
   };

   VkPipeline pipeline;
   VkResult result =
      vk_get_bvh_build_pipeline_spv(&device->vk, &device->meta_state.device, (enum vk_meta_object_key_type)type, spirv,
                                    spirv_size, push_constants_size, &build_args, flags, &pipeline);

   if (result != VK_SUCCESS) {
      vk_command_buffer_set_error(&cmd_buffer->vk, result);
      return;
   }

   device->vk.dispatch_table.CmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
}

static void
radv_bvh_build_set_args(VkCommandBuffer commandBuffer, const void *args, uint32_t size)
{
   VK_FROM_HANDLE(radv_cmd_buffer, cmd_buffer, commandBuffer);
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);

   VkPipelineLayout layout;
   vk_get_bvh_build_pipeline_layout(&device->vk, &device->meta_state.device, size, &layout);

   vk_common_CmdPushConstants(commandBuffer, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, size, args);
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdBuildMicromapsEXT(VkCommandBuffer commandBuffer, uint32_t infoCount, const VkMicromapBuildInfoEXT *pInfos)
{
   VK_FROM_HANDLE(radv_cmd_buffer, cmd_buffer, commandBuffer);
   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);

   struct radv_meta_saved_state saved_state;
   radv_meta_save(&saved_state, cmd_buffer, RADV_META_SAVE_COMPUTE_PIPELINE | RADV_META_SAVE_CONSTANTS);

   STACK_ARRAY(struct micromap_layout, layouts, infoCount);

   for (uint32_t i = 0; i < infoCount; i++) {
      layouts[i] = get_micromap_layout(pInfos + i);

      uint64_t scratch_addr = pInfos[i].scratchData.deviceAddress;

      radv_fill_memory(cmd_buffer, scratch_addr + layouts[i].prefix_sum_partitions_offset,
                       layouts[i].prefix_sum_partition_count * sizeof(struct radv_micromap_prefix_sum_partition), 0,
                       RADV_COPY_FLAGS_DEVICE_LOCAL);
   }

   /* Wait for update scratch initialization to finish.. */
   cmd_buffer->state.flush_bits |= RADV_CMD_FLAG_CS_PARTIAL_FLUSH |
                                   radv_src_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                                                         VK_ACCESS_2_SHADER_WRITE_BIT, 0, NULL, NULL) |
                                   radv_dst_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                                                         VK_ACCESS_2_SHADER_READ_BIT, 0, NULL, NULL);

   radv_bvh_build_bind_pipeline(commandBuffer, RADV_META_OBJECT_KEY_MICROMAP_LOCAL_PREFIX_SUM,
                                micromap_local_prefix_sum_spv, sizeof(micromap_local_prefix_sum_spv),
                                sizeof(struct micromap_prefix_sum_args), 0);

   for (uint32_t i = 0; i < infoCount; i++) {
      uint64_t scratch_addr = pInfos[i].scratchData.deviceAddress;

      struct micromap_prefix_sum_args args = {
         .triangles = pInfos[i].triangleArray.deviceAddress,
         .partitions = scratch_addr + layouts[i].prefix_sum_partitions_offset,
         .local_offsets = scratch_addr + layouts[i].local_prefix_sum_offset,
         .partition_count = layouts[i].prefix_sum_partition_count,
         .stride = pInfos[i].triangleArrayStride,
      };

      radv_bvh_build_set_args(commandBuffer, &args, sizeof(args));

      radv_unaligned_dispatch(cmd_buffer, layouts[i].triangle_count, 1, 1);
   }

   /* Wait for the local pass to finish.. */
   cmd_buffer->state.flush_bits |= RADV_CMD_FLAG_CS_PARTIAL_FLUSH |
                                   radv_src_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                                                         VK_ACCESS_2_SHADER_WRITE_BIT, 0, NULL, NULL) |
                                   radv_dst_access_flush(cmd_buffer, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                                                         VK_ACCESS_2_SHADER_READ_BIT, 0, NULL, NULL);

   radv_bvh_build_bind_pipeline(commandBuffer, RADV_META_OBJECT_KEY_MICROMAP_GLOBAL_PREFIX_SUM,
                                micromap_global_prefix_sum_spv, sizeof(micromap_global_prefix_sum_spv),
                                sizeof(struct micromap_prefix_sum_args), 0);

   for (uint32_t i = 0; i < infoCount; i++) {
      uint64_t scratch_addr = pInfos[i].scratchData.deviceAddress;

      struct micromap_prefix_sum_args args = {
         .triangles = pInfos[i].triangleArray.deviceAddress,
         .partitions = scratch_addr + layouts[i].prefix_sum_partitions_offset,
         .local_offsets = scratch_addr + layouts[i].local_prefix_sum_offset,
         .partition_count = layouts[i].prefix_sum_partition_count,
         .stride = pInfos[i].triangleArrayStride,
      };

      radv_bvh_build_set_args(commandBuffer, &args, sizeof(args));

      radv_CmdDispatchBase(commandBuffer, 0, 0, 0, DIV_ROUND_UP(layouts[i].prefix_sum_partition_count, 64), 1, 1);
   }

   radv_bvh_build_bind_pipeline(commandBuffer, RADV_META_OBJECT_KEY_MICROMAP_TRANSCODE, micromap_transcode_spv,
                                sizeof(micromap_transcode_spv), sizeof(struct micromap_transcode_args), 0);

   for (uint32_t i = 0; i < infoCount; i++) {
      VK_FROM_HANDLE(vk_micromap, micromap, pInfos[i].dstMicromap);

      uint64_t scratch_addr = pInfos[i].scratchData.deviceAddress;

      struct micromap_transcode_args args = {
         .triangles = pInfos[i].triangleArray.deviceAddress,
         .data = pInfos[i].data.deviceAddress,
         .dst = micromap->va,
         .partitions = scratch_addr + layouts[i].prefix_sum_partitions_offset,
         .local_offsets = scratch_addr + layouts[i].local_prefix_sum_offset,
         .triangle_count = layouts[i].triangle_count,
         .data_offset = layouts[i].data_offset + sizeof(struct radv_micromap_header),
         .stride = pInfos[i].triangleArrayStride,
      };

      radv_bvh_build_set_args(commandBuffer, &args, sizeof(args));

      radv_unaligned_dispatch(cmd_buffer, layouts[i].data_size / sizeof(uint32_t), 1, 1);

      struct radv_micromap_header header = {
         .size = layouts[i].size,
         .serialization_size = layouts[i].size + sizeof(struct radv_micromap_serialization_header),
      };

      radv_update_memory_cp(cmd_buffer, micromap->va, &header, sizeof(header));
   }

   if (radv_device_physical(device)->info.cp_sdma_ge_use_system_memory_scope)
      cmd_buffer->state.flush_bits |= RADV_CMD_FLAG_INV_L2;

   STACK_ARRAY_FINISH(layouts);

   radv_meta_restore(&saved_state, cmd_buffer);
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdCopyMicromapEXT(VkCommandBuffer commandBuffer, const VkCopyMicromapInfoEXT *pInfo)
{
   VK_FROM_HANDLE(vk_micromap, src, pInfo->src);
   VK_FROM_HANDLE(vk_micromap, dst, pInfo->dst);

   radv_bvh_build_bind_pipeline(commandBuffer, RADV_META_OBJECT_KEY_MICROMAP_COPY, micromap_copy_spv,
                                sizeof(micromap_copy_spv), sizeof(struct micromap_copy_args), 0);

   struct micromap_copy_args args = {
      .src_addr = src->va,
      .dst_addr = dst->va,
   };
   radv_bvh_build_set_args(commandBuffer, &args, sizeof(args));

   radv_CmdDispatchBase(commandBuffer, 0, 0, 0, 64, 1, 1);
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdCopyMicromapToMemoryEXT(VkCommandBuffer commandBuffer, const VkCopyMicromapToMemoryInfoEXT *pInfo)
{
   VK_FROM_HANDLE(radv_cmd_buffer, cmd_buffer, commandBuffer);
   VK_FROM_HANDLE(vk_micromap, src, pInfo->src);

   struct radv_device *device = radv_cmd_buffer_device(cmd_buffer);
   struct radv_physical_device *pdev = radv_device_physical(device);

   struct radv_micromap_serialization_header header;
   memcpy(&header.driver_uuid, pdev->driver_uuid, VK_UUID_SIZE);
   memcpy(&header.micromap_compat, pdev->cache_uuid, VK_UUID_SIZE);

   radv_bvh_build_bind_pipeline(commandBuffer, RADV_META_OBJECT_KEY_MICROMAP_COPY, micromap_copy_spv,
                                sizeof(micromap_copy_spv), sizeof(struct micromap_copy_args), 0);

   struct micromap_copy_args args = {
      .src_addr = src->va,
      .dst_addr = pInfo->dst.deviceAddress + sizeof(header),
   };
   radv_bvh_build_set_args(commandBuffer, &args, sizeof(args));

   radv_CmdDispatchBase(commandBuffer, 0, 0, 0, 64, 1, 1);

   radv_update_memory_cp(cmd_buffer, pInfo->dst.deviceAddress, &header, sizeof(header));
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdCopyMemoryToMicromapEXT(VkCommandBuffer commandBuffer, const VkCopyMemoryToMicromapInfoEXT *pInfo)
{
   VK_FROM_HANDLE(vk_micromap, dst, pInfo->dst);

   radv_bvh_build_bind_pipeline(commandBuffer, RADV_META_OBJECT_KEY_MICROMAP_COPY, micromap_copy_spv,
                                sizeof(micromap_copy_spv), sizeof(struct micromap_copy_args), 0);

   struct micromap_copy_args args = {
      .src_addr = pInfo->src.deviceAddress + sizeof(struct radv_micromap_serialization_header),
      .dst_addr = dst->va,
   };
   radv_bvh_build_set_args(commandBuffer, &args, sizeof(args));

   radv_CmdDispatchBase(commandBuffer, 0, 0, 0, 64, 1, 1);
}

VKAPI_ATTR void VKAPI_CALL
radv_GetDeviceMicromapCompatibilityEXT(VkDevice _device, const VkMicromapVersionInfoEXT *pVersionInfo,
                                       VkAccelerationStructureCompatibilityKHR *pCompatibility)
{
   VK_FROM_HANDLE(radv_device, device, _device);

   struct radv_physical_device *pdev = radv_device_physical(device);

   bool compat = memcmp(pVersionInfo->pVersionData, pdev->driver_uuid, VK_UUID_SIZE) == 0 &&
                 memcmp(pVersionInfo->pVersionData + VK_UUID_SIZE, pdev->cache_uuid, VK_UUID_SIZE) == 0;

   *pCompatibility = compat ? VK_ACCELERATION_STRUCTURE_COMPATIBILITY_COMPATIBLE_KHR
                            : VK_ACCELERATION_STRUCTURE_COMPATIBILITY_INCOMPATIBLE_KHR;
}

VKAPI_ATTR void VKAPI_CALL
radv_GetMicromapBuildSizesEXT(VkDevice device, VkAccelerationStructureBuildTypeKHR buildType,
                              const VkMicromapBuildInfoEXT *pBuildInfo, VkMicromapBuildSizesInfoEXT *pSizeInfo)
{
   struct micromap_layout layout = get_micromap_layout(pBuildInfo);
   pSizeInfo->micromapSize = layout.size;
   pSizeInfo->buildScratchSize = layout.scratch_size;
   pSizeInfo->discardable = false;
}
