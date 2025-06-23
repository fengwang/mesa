/*
 * Copyright © 2025 Valve Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#include "vk_micromap.h"

#include "vk_alloc.h"
#include "vk_buffer.h"
#include "vk_common_entrypoints.h"
#include "vk_device.h"
#include "vk_log.h"

VKAPI_ATTR VkResult VKAPI_CALL
vk_common_CreateMicromapEXT(VkDevice _device, const VkMicromapCreateInfoEXT *pCreateInfo,
                            const VkAllocationCallbacks *pAllocator, VkMicromapEXT *pMicromap)
{
   VK_FROM_HANDLE(vk_device, device, _device);
   VK_FROM_HANDLE(vk_buffer, buffer, pCreateInfo->buffer);

   struct vk_micromap *micromap =
      vk_alloc2(&device->alloc, pAllocator, sizeof(struct vk_micromap), 8, VK_SYSTEM_ALLOCATION_SCOPE_OBJECT);
   if (!micromap)
      return VK_ERROR_OUT_OF_HOST_MEMORY;

   vk_object_base_init(device, &micromap->base, VK_OBJECT_TYPE_MICROMAP_EXT);

   micromap->size = pCreateInfo->size;
   micromap->va = buffer->device_address + pCreateInfo->offset;

   *pMicromap = vk_micromap_to_handle(micromap);
   return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL
vk_common_DestroyMicromapEXT(VkDevice _device, VkMicromapEXT _micromap, const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(vk_device, device, _device);
   VK_FROM_HANDLE(vk_micromap, micromap, _micromap);

   if (!micromap)
      return;

   vk_object_base_finish(&micromap->base);
   vk_free2(&device->alloc, pAllocator, micromap);
}

VKAPI_ATTR VkResult VKAPI_CALL
vk_common_BuildMicromapsEXT(VkDevice _device, VkDeferredOperationKHR deferredOperation, uint32_t infoCount,
                            const VkMicromapBuildInfoEXT *pInfos)
{
   VK_FROM_HANDLE(vk_device, device, _device);
   unreachable("Unimplemented");
   return vk_error(device, VK_ERROR_FEATURE_NOT_PRESENT);
}

VKAPI_ATTR VkResult VKAPI_CALL
vk_common_CopyMicromapEXT(VkDevice _device, VkDeferredOperationKHR deferredOperation, const VkCopyMicromapInfoEXT *pInfo)
{
   VK_FROM_HANDLE(vk_device, device, _device);
   unreachable("Unimplemented");
   return vk_error(device, VK_ERROR_FEATURE_NOT_PRESENT);
}

VKAPI_ATTR VkResult VKAPI_CALL
vk_common_CopyMicromapToMemoryEXT(VkDevice _device, VkDeferredOperationKHR deferredOperation,
                                  const VkCopyMicromapToMemoryInfoEXT *pInfo)
{
   VK_FROM_HANDLE(vk_device, device, _device);
   unreachable("Unimplemented");
   return vk_error(device, VK_ERROR_FEATURE_NOT_PRESENT);
}

VKAPI_ATTR VkResult VKAPI_CALL
vk_common_CopyMemoryToMicromapEXT(VkDevice _device, VkDeferredOperationKHR deferredOperation,
                                  const VkCopyMemoryToMicromapInfoEXT *pInfo)
{
   VK_FROM_HANDLE(vk_device, device, _device);
   unreachable("Unimplemented");
   return vk_error(device, VK_ERROR_FEATURE_NOT_PRESENT);
}

VKAPI_ATTR VkResult VKAPI_CALL
vk_common_WriteMicromapsPropertiesEXT(VkDevice _device, uint32_t micromapCount, const VkMicromapEXT *pMicromaps,
                                      VkQueryType queryType, size_t dataSize, void *pData, size_t stride)
{
   VK_FROM_HANDLE(vk_device, device, _device);
   unreachable("Unimplemented");
   return vk_error(device, VK_ERROR_FEATURE_NOT_PRESENT);
}
