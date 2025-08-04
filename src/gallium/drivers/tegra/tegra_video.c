/*
 * Copyright (c) 2025 Diogo Ivo <diogo.ivo@tecnico.ulisboa.pt>
 * SPDX-License-Identifier: MIT
 */

#include "drm-uapi/tegra_drm.h"

#include "pipe/p_video_enums.h"
#include "util/log.h"
#include "util/u_math.h"
#include "util/u_video.h"

#include "vl/vl_video_buffer.h"

#include "tegra_engine.h"
#include "tegra_fence.h"
#include "tegra_screen.h"
#include "tegra_task.h"
#include "tegra_video.h"

struct pipe_video_codec *
tegra_video_create_video_codec(struct pipe_context *context,
                               const struct pipe_video_codec *templat)
{
   struct tegra_screen *screen = to_tegra_screen(context->screen);
   struct tegra_engine *engine = NULL;
   struct tegra_video_codec *codec;

   if (u_reduce_video_profile(templat->profile) == PIPE_VIDEO_FORMAT_JPEG &&
       screen->nvjpg && screen->nvjpg->ops->get_video_param(templat->profile,
                                                            templat->entrypoint,
                                                            PIPE_VIDEO_CAP_SUPPORTED))
      engine = screen->nvjpg;

   if (!engine) {
      mesa_loge("no Tegra engine for profile %d\n", templat->profile);
      return NULL;
   }

   codec = to_tegra_codec(engine->ops->create_video_codec(context, templat));
   if (!codec)
      return NULL;

   codec->task = tegra_task_create(engine);
   if (!codec->task)
      goto delete_task;

   codec->base.context = context;
   codec->base.profile = templat->profile;
   codec->base.entrypoint = templat->entrypoint;
   codec->base.chroma_format = templat->chroma_format;
   codec->base.width = templat->width;
   codec->base.height = templat->height;

   codec->base.fence_wait = tegra_fence_wait;
   codec->base.destroy_fence = tegra_fence_destroy;

   return &(codec->base);

delete_task:
   tegra_task_delete(codec->task);
   return NULL;
}

void tegra_video_destroy_video_codec(struct tegra_video_codec *codec)
{
   tegra_task_delete(codec->task);
}

void tegra_video_set_decoded_data(struct tegra_resource *decoded_data[3],
                                  struct pipe_video_buffer *buffer)
{
   unsigned num_planes = util_format_get_num_planes(buffer->buffer_format);
   struct pipe_resource *pres[3];
   int i;

   memset(pres, 0, sizeof(pres));

   buffer->get_resources(buffer, pres);

   for (i = 0; i < num_planes; i++)
      decoded_data[i] = to_tegra_resource(pres[i]);

   for (i = num_planes; i < 3; i++)
      decoded_data[i] = NULL;
}

static int
tegra_get_video_param(struct pipe_screen *pscreen,
                      enum pipe_video_profile profile,
                      enum pipe_video_entrypoint entrypoint,
                      enum pipe_video_cap param)
{
   struct tegra_screen *screen = to_tegra_screen(pscreen);
   int ret = 0;

   if ((u_reduce_video_profile(profile) == PIPE_VIDEO_FORMAT_JPEG ||
        profile == PIPE_VIDEO_PROFILE_UNKNOWN) && screen->nvjpg)
      ret = screen->nvjpg->ops->get_video_param(profile, entrypoint, param);

   return ret;
}

static bool tegra_is_video_format_supported(struct pipe_screen *pscreen,
                                            enum pipe_format format,
                                            enum pipe_video_profile profile,
                                            enum pipe_video_entrypoint entrypoint)
{
   struct tegra_screen *screen = to_tegra_screen(pscreen);
   bool ret = false;

   if ((u_reduce_video_profile(profile) == PIPE_VIDEO_FORMAT_JPEG ||
        profile == PIPE_VIDEO_PROFILE_UNKNOWN) && screen->nvjpg)
      ret = screen->nvjpg->ops->is_video_format_supported(format, profile, entrypoint);

   return ret;
}

void tegra_video_init(struct tegra_screen *screen)
{
   screen->nvjpg = tegra_engine_init(screen, HOST1X_CLASS_NVJPG, 0);
   if (!screen->nvjpg)
      return;

   screen->base.get_video_param = tegra_get_video_param;
   screen->base.is_video_format_supported = tegra_is_video_format_supported;
}

void tegra_video_fini(struct tegra_screen *screen)
{
   tegra_engine_close(screen->nvjpg);
}

void tegra_video_init_context(struct tegra_context *context)
{
   context->base.create_video_codec = tegra_video_create_video_codec;
   context->base.create_video_buffer = vl_video_buffer_create;
}
