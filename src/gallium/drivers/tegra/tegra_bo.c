/*
 * Copyright (c) 2025 Diogo Ivo <diogo.ivo@tecnico.ulisboa.pt>
 * SPDX-License-Identifier: MIT
 */

#include <errno.h>
#include <fcntl.h>

#include "util/log.h"
#include "util/os_mman.h"
#include "util/u_memory.h"

#include "frontend/drm_driver.h"

#include <xf86drm.h>
#include "drm-uapi/tegra_drm.h"

#include "tegra_bo.h"

struct tegra_bo *
tegra_bo_create(struct tegra_screen *screen, uint64_t size, uint32_t flags)
{
   struct drm_tegra_gem_create args = { 0 };
   struct tegra_bo *bo;

   bo = CALLOC(1, sizeof(*bo));
   if (!bo) {
      mesa_loge("failed to allocate tegra_bo\n");
      return NULL;
   }

   args.size = size;
   args.flags = flags;

   if (drmIoctl(screen->fd, DRM_IOCTL_TEGRA_GEM_CREATE, &args)) {
      mesa_loge("TEGRA_GEM_CREATE failed: %s\n", strerror(errno));
      goto free;
   }

   bo->size = size;
   bo->flags = flags;
   bo->handle = args.handle;
   bo->screen = screen;
   p_atomic_set(&bo->refcount, 1);

   return bo;

free:
   FREE(bo);
   return NULL;
}

void tegra_bo_reference(struct tegra_bo *bo)
{
   if (bo)
      p_atomic_inc(&bo->refcount);
}

static void tegra_bo_free(struct tegra_bo *bo)
{
   struct tegra_screen *screen = bo->screen;

   tegra_bo_unmap(bo);
   drmCloseBufferHandle(screen->fd, bo->handle);
   FREE(bo);
}

void tegra_bo_unreference(struct tegra_bo *bo)
{
   if (bo && p_atomic_dec_zero(&bo->refcount))
      tegra_bo_free(bo);
}

void *tegra_bo_map(struct tegra_bo *bo)
{
   struct tegra_screen *screen = bo->screen;
   struct drm_tegra_gem_mmap args = { 0 };

   if (!bo)
      return NULL;

   if (bo->map)
      return bo->map;

   args.handle = bo->handle;

   if (drmIoctl(screen->fd, DRM_IOCTL_TEGRA_GEM_MMAP, &args)) {
      mesa_loge("TEGRA_GEM_MMAP failed: %s\n", strerror(errno));
      return NULL;
   }

   bo->map = os_mmap(NULL, bo->size, PROT_READ | PROT_WRITE,
                     MAP_SHARED, screen->fd, args.offset);
   if (bo->map == MAP_FAILED) {
      mesa_loge("failed to map tegra_bo: %s\n", strerror(errno));
      bo->map = NULL;
   }

   return bo->map;
}

void tegra_bo_unmap(struct tegra_bo *bo)
{
   if (!bo || !bo->map)
      return;

   os_munmap(bo->map, bo->size);
   bo->map = NULL;
}

bool tegra_bo_export(struct tegra_bo *bo, struct winsys_handle *handle)
{
   struct tegra_screen *screen = bo->screen;

   if (drmPrimeHandleToFD(screen->fd, bo->handle, DRM_CLOEXEC,
                          (int *)&handle->handle)) {
      mesa_loge("failed to export BO: %s\n", strerror(errno));
      return false;
   }

   return true;
}
