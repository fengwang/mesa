/*
 * Copyright (c) 2025 Diogo Ivo <diogo.ivo@tecnico.ulisboa.pt>
 * SPDX-License-Identifier: MIT
 */

#include <errno.h>

#include <xf86drm.h>
#include "drm-uapi/tegra_drm.h"

#include "util/log.h"
#include "util/u_memory.h"

#include "tegra_engine.h"

struct tegra_engine *tegra_engine_init(struct tegra_screen *screen,
                                       uint32_t class, uint32_t flags)
{
   struct drm_tegra_syncpoint_allocate syncpoint_args = { 0 };
   struct drm_tegra_channel_open args = { 0 };
   struct tegra_engine *engine;

   engine = CALLOC(1, sizeof(*engine));
   if (!engine)
      return NULL;

   engine->screen = screen;

   args.host1x_class = class;
   args.flags = flags;

   if (drmIoctl(screen->fd, DRM_IOCTL_TEGRA_CHANNEL_OPEN, &args)) {
      mesa_loge("DRM_IOCTL_TEGRA_CHANNEL_OPEN failed for engine %d: %s\n",
                class, strerror(errno));
      goto close_engine;
   }

   engine->class = class;
   engine->flags = flags;
   engine->context = args.context;
   engine->version = args.version;
   engine->capabilities = args.capabilities;

   if (drmIoctl(screen->fd, DRM_IOCTL_TEGRA_SYNCPOINT_ALLOCATE, &syncpoint_args)) {
      mesa_loge("DRM_IOCTL_TEGRA_SYNCPOINT_ALLOCATE failed for engine %d: %s\n",
                class, strerror(errno));
      goto close_engine;
   }

   engine->syncpoint_id = syncpoint_args.id;

   engine->status = tegra_bo_create(screen, 4096, 0);
   if (!engine->status) {
      mesa_loge("failed to alloc engine status buf\n");
      goto close_engine;
   }

   engine->mapped_bos = util_hash_table_create_ptr_keys();
   if (!engine->mapped_bos) {
      mesa_loge("failed to create hash table\n");
      goto close_engine;
   }

   switch (class) {
      case HOST1X_CLASS_NVJPG:
         engine->ops = &cle7d0_ops;
         break;
   }

   return engine;

close_engine:
   tegra_engine_close(engine);
   return NULL;
}

void tegra_engine_close(struct tegra_engine *engine)
{
   struct drm_tegra_syncpoint_free syncpoint_args = { 0 };
   struct tegra_screen *screen = engine->screen;
   struct drm_tegra_channel_close args = { 0 };

   if (!engine)
      return;

   if (engine->mapped_bos) {
      /* At this point there shouldn't be mapped bo's but let's be safe */
      hash_table_foreach(engine->mapped_bos, entry)
         tegra_engine_unmap_bo(engine, (struct tegra_bo *)entry->key);

      _mesa_hash_table_destroy(engine->mapped_bos, NULL);
   }

   if (engine->status)
      tegra_bo_unreference(engine->status);

   if (engine->syncpoint_id) {
      syncpoint_args.id = engine->syncpoint_id;

      if (drmIoctl(screen->fd, DRM_IOCTL_TEGRA_SYNCPOINT_FREE, &syncpoint_args))
         mesa_loge("DRM_IOCTL_TEGRA_SYNCPOINT_FREE failed for engine %d: %s\n",
                   engine->class, strerror(errno));
   }

   if (engine->context) {
      args.context = engine->context;

      if (drmIoctl(screen->fd, DRM_IOCTL_TEGRA_CHANNEL_CLOSE, &args))
         mesa_loge("DRM_IOCTL_TEGRA_CHANNEL_CLOSE failed for engine %d: %s\n",
                   engine->class, strerror(errno));
   }

   FREE(engine);
}

static uint32_t
tegra_engine_find_bo_mapping(struct tegra_engine *engine,
                             struct tegra_bo *bo)
{
   struct hash_entry *entry;

   entry = _mesa_hash_table_search(engine->mapped_bos, (void *)(uintptr_t)bo);
   if (!entry)
      return 0;

   return (uint32_t)(uintptr_t)entry->data;
}

uint32_t tegra_engine_map_bo(struct tegra_engine *engine, struct tegra_bo *bo,
                             uint32_t flags)
{
   struct tegra_screen *screen = engine->screen;
   struct drm_tegra_channel_map args = { 0 };
   struct hash_entry *entry;
   uint32_t mapping;

   if (!bo)
      return 0;

   mapping = tegra_engine_find_bo_mapping(engine, bo);
   if (mapping)
      return mapping;

   args.context = engine->context;
   args.handle = bo->handle;
   args.flags = flags;

   /* Checking if inserting works first simplifies error handling
    * by not making us undo the CHANNEL_MAP in this function */
   entry = _mesa_hash_table_insert(engine->mapped_bos, (void *)(uintptr_t)bo, NULL);
   if (!entry)
      return 0;

   if (drmIoctl(screen->fd, DRM_IOCTL_TEGRA_CHANNEL_MAP, &args)) {
      mesa_loge("DRM_IOCTL_TEGRA_CHANNEL_MAP failed for engine %d: %s\n",
                engine->class, strerror(errno));
      _mesa_hash_table_remove(engine->mapped_bos, entry);
      return 0;
   }

   entry->data = (void *)(uintptr_t)args.mapping;

   return args.mapping;
}

bool tegra_engine_unmap_bo(struct tegra_engine *engine, struct tegra_bo *bo)
{
   struct tegra_screen *screen = engine->screen;
   struct drm_tegra_channel_unmap args = { 0 };
   uint32_t mapping;

   if (!bo)
      return true;

   mapping = tegra_engine_find_bo_mapping(engine, bo);
   if (!mapping)
      return true;

   args.context = engine->context;
   args.mapping = mapping;

   if (drmIoctl(screen->fd, DRM_IOCTL_TEGRA_CHANNEL_UNMAP, &args)) {
      mesa_loge("DRM_IOCTL_TEGRA_CHANNEL_UNMAP failed for engine %d: %s\n",
                engine->class, strerror(errno));
      return false;
   }

   _mesa_hash_table_remove_key(engine->mapped_bos, (void *)(uintptr_t)bo);

   return true;
}
