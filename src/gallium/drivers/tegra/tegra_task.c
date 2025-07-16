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
#include "tegra_fence.h"
#include "tegra_resource.h"
#include "tegra_task.h"

struct tegra_task *tegra_task_create(struct tegra_engine *engine)
{
   struct tegra_task *task;

   task = CALLOC(1, sizeof(*task));
   if (!task) {
      mesa_loge("failed to allocate task\n");
      return NULL;
   }

   util_dynarray_init(&task->cmds, NULL);
   util_dynarray_init(&task->relocs, NULL);

   task->engine = engine;

   return task;
}

void tegra_task_delete(struct tegra_task *task)
{
   util_dynarray_fini(&task->relocs);
   util_dynarray_fini(&task->cmds);
   FREE(task);
}

void tegra_task_clear(struct tegra_task *task)
{
   util_dynarray_clear(&task->cmds);
   util_dynarray_clear(&task->relocs);
}

void tegra_task_add_cmd(struct tegra_task *task, uint32_t method,
                        uint32_t value)
{
   struct util_dynarray *cmds = &task->cmds;

   /* XXX: Definir NVJPG_UCLASS_METHOD_OFFSET=0x10 */
   util_dynarray_append(cmds, uint32_t, host1x_opcode_incr(0x10, 2));
   util_dynarray_append(cmds, uint32_t, method >> 2);
   util_dynarray_append(cmds, uint32_t, value);
}

bool tegra_task_add_reloc(struct tegra_task *task, uint32_t method,
                          struct tegra_bo *bo)
{
   struct drm_tegra_submit_buf submit_buf = { 0 };
   struct tegra_engine *engine = task->engine;
   uint32_t mapping;

   if (!bo)
      return false;

   mapping = tegra_engine_map_bo(engine, bo, DRM_TEGRA_CHANNEL_MAP_READ_WRITE);
   if (!mapping) {
      mesa_loge("failed to map buf for reloc\n");
      return false;
   }

   tegra_task_add_cmd(task, method, 0xdeadbeef);

   submit_buf.mapping = mapping;
   submit_buf.flags = 0;
   submit_buf.reloc.target_offset = 0;
   submit_buf.reloc.gather_offset_words = util_dynarray_num_elements(&(task->cmds), uint32_t) - 1;
   submit_buf.reloc.shift = 8;

   util_dynarray_append(&(task->relocs), struct drm_tegra_submit_buf,
                        submit_buf);

   return true;
}

void tegra_task_add_syncpoint(struct tegra_task *task,
                              struct pipe_fence_handle *fence)
{
   uint32_t syncpoint_id = tegra_fence_get_id(fence);
   struct util_dynarray *cmds = &(task->cmds);

   util_dynarray_append(cmds, uint32_t, host1x_opcode_nonincr(0, 1));
   util_dynarray_append(cmds, uint32_t, syncpoint_id | (1 << 8));
}

bool tegra_task_submit(struct tegra_task *task,
                       struct pipe_fence_handle *fence)
{
   uint32_t syncpoint_id = tegra_fence_get_id(fence);
   struct drm_tegra_submit_cmd submit_cmd = { 0 };
   struct drm_tegra_channel_submit submit = { 0 };
   struct tegra_engine *engine = task->engine;

   submit_cmd.type = DRM_TEGRA_SUBMIT_CMD_GATHER_UPTR;
   submit_cmd.gather_uptr.words = util_dynarray_num_elements(&task->cmds,
                                                             uint32_t);
   submit.context = engine->context;
   submit.num_bufs = util_dynarray_num_elements(&task->relocs,
                                                struct drm_tegra_submit_buf);
   submit.num_cmds = 1;
   submit.gather_data_words = util_dynarray_num_elements(&task->cmds,
                                                         uint32_t);
   submit.bufs_ptr = (uint64_t)util_dynarray_begin(&task->relocs);
   submit.cmds_ptr = (uint64_t)(&submit_cmd);
   submit.gather_data_ptr = (uint64_t)util_dynarray_begin(&task->cmds);

   submit.syncpt.id = syncpoint_id;
   submit.syncpt.increments = 1;

   if (drmIoctl(engine->screen->fd, DRM_IOCTL_TEGRA_CHANNEL_SUBMIT, &submit)) {
      mesa_loge("DRM_IOCTL_TEGRA_CHANNEL_SUBMIT failed: %s\n", strerror(errno));
      tegra_task_clear(task);
      return false;
   }

   tegra_fence_set_value(fence, submit.syncpt.value);
   /* Clear task here for next work item */
   tegra_task_clear(task);

   return true;
}
