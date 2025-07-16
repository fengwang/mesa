/*
 * Copyright (c) 2025 Diogo Ivo <diogo.ivo@tecnico.ulisboa.pt>
 * SPDX-License-Identifier: MIT
 */

#include "util/log.h"
#include "util/format/u_format.h"
#include "util/u_inlines.h"
#include "util/u_memory.h"

#include "drm-uapi/drm_fourcc.h"

#include "tegra_engine.h"
#include "tegra_resource.h"
#include "tegra_screen.h"

struct pipe_resource *
tegra_resource_create(struct pipe_screen *pscreen,
                      const struct pipe_resource *templat)
{
   struct tegra_screen *screen = to_tegra_screen(pscreen);
   uint32_t width, height, stride;
   struct tegra_resource *res;
   uint64_t size;

   res = CALLOC(1, sizeof(*res));
   if (!res) {
      mesa_loge("failed to allocate tegra_resource\n");
      return NULL;
   }

   res->base = *templat;
   res->base.screen = pscreen;
   pipe_reference_init(&res->base.reference, 1);

   width = align(templat->width0, 64);
   height = templat->height0;
   stride = util_format_get_stride(templat->format, width);
   size = stride * height;

   res->base.width0 = width;

   res->stride = stride;
   res->modifier = DRM_FORMAT_MOD_LINEAR;

   res->bo = tegra_bo_create(screen, size, 0);
   if (!res->bo)
      goto free_res;

   return &res->base;

free_res:
   FREE(res);
   return NULL;
}

void tegra_resource_destroy(struct pipe_screen *pscreen,
                            struct pipe_resource *pres)
{
   struct tegra_screen *screen = to_tegra_screen(pscreen);
   struct tegra_resource *res = to_tegra_resource(pres);

   tegra_engine_unmap_bo(screen->nvjpg, res->bo);
   tegra_bo_unreference(res->bo);
   FREE(res);
}

bool tegra_resource_get_handle(struct pipe_screen *pscreen,
                               struct pipe_context *context,
                               struct pipe_resource *tex,
                               struct winsys_handle *handle,
                               unsigned usage)
{
   struct tegra_resource *res = to_tegra_resource(tex);
   struct tegra_bo *bo = res->bo;

   handle->modifier = res->modifier;
   handle->offset = 0;
   handle->stride = res->stride;
   handle->size = res->bo->size;

   return tegra_bo_export(bo, handle);
}
