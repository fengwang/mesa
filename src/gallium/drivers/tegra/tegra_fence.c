/*
 * Copyright (c) 2025 Diogo Ivo <diogo.ivo@tecnico.ulisboa.pt>
 * SPDX-License-Identifier: MIT
 */

#include <xf86drm.h>
#include "drm-uapi/tegra_drm.h"

#include "util/u_memory.h"

#include "tegra_fence.h"
#include "tegra_screen.h"

struct pipe_fence_handle *tegra_fence_create(struct tegra_engine *engine)
{
   struct pipe_fence_handle *fence;

   fence = CALLOC(1, sizeof(*fence));
   if (!fence)
      return NULL;

   fence->engine = engine;

   return fence;
}

void tegra_fence_destroy(struct pipe_video_codec *pcodec,
                         struct pipe_fence_handle *fence)
{
   FREE(fence);
}

uint32_t tegra_fence_get_id(struct pipe_fence_handle *fence)
{
   return fence->engine->syncpoint_id;
}

void tegra_fence_set_value(struct pipe_fence_handle *fence,
                           uint32_t value)
{
   fence->syncpt_value = value;
}

int tegra_fence_wait(struct pipe_video_codec *pcodec,
                     struct pipe_fence_handle *fence,
                     uint64_t timeout_ns)
{
   struct drm_tegra_syncpoint_wait args = { 0 };

   args.threshold = fence->syncpt_value;
   args.id = tegra_fence_get_id(fence);
   args.timeout_ns = timeout_ns;

   return !drmIoctl(fence->engine->screen->fd,
                    DRM_IOCTL_TEGRA_SYNCPOINT_WAIT, &args);
}
