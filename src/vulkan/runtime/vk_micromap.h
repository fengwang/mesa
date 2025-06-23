/*
 * Copyright © 2025 Valve Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef VK_MICROMAP_H
#define VK_MICROMAP_H

#include "vk_object.h"

struct vk_micromap {
   struct vk_object_base base;

   uint64_t size;
   uint64_t va;
};

VK_DEFINE_NONDISP_HANDLE_CASTS(vk_micromap, base, VkMicromapEXT, VK_OBJECT_TYPE_MICROMAP_EXT)

#endif
