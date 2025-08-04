/*
 * Copyright (c) 2025 Diogo Ivo <diogo.ivo@tecnico.ulisboa.pt>
 * SPDX-License-Identifier: MIT
 */

#include <stdint.h>

#include "pipe/p_video_codec.h"

#include "util/log.h"
#include "util/u_video.h"

#include "tegra_engine.h"
#include "tegra_fence.h"
#include "tegra_resource.h"
#include "tegra_task.h"
#include "tegra_video.h"

#include "cle7d0.h"

struct cle7d0_video_codec
{
   struct tegra_video_codec base;

   struct tegra_resource *decoded_data[3];
   struct tegra_bo *bitstream;

   struct tegra_bo *pic_setup;
};

static inline struct cle7d0_video_codec *
to_cle7d0_codec(struct pipe_video_codec *pcodec)
{
   return (struct cle7d0_video_codec *)pcodec;
}

static bool cle7d0_dec_pic_setup(struct cle7d0_video_codec *codec,
                                 enum pipe_format buffer_format,
                                 struct pipe_mjpeg_picture_desc *pic)
{
   struct tegra_resource **decoded_data = codec->decoded_data;
   struct cle7d0_dec_pic_setup *dec;
   int max_h_sampling_factor = 0;
   int max_v_sampling_factor = 0;
   int mcu_width, mcu_height;
   int i, j;

   assert(decoded_data[0]);

   dec = tegra_bo_map(codec->pic_setup);
   if (!dec)
      return false;

   memset(dec, 0, sizeof(*dec));

   for (i = 0; i < 2; ++i) {
      if (pic->huffman_table.load_huffman_table[i] == 0)
         continue;

      for (j = 0; j < 16; ++j) {
         dec->dc_huff_tab[i].num_codes[j] =
         pic->huffman_table.table[i].num_dc_codes[j];

         dec->ac_huff_tab[i].num_codes[j] =
         pic->huffman_table.table[i].num_ac_codes[j];
      }

      memcpy(&dec->dc_huff_tab[i].symbols[0],
             &pic->huffman_table.table[i].dc_values[0], 12);

      memcpy(&dec->ac_huff_tab[i].symbols[0],
             &pic->huffman_table.table[i].ac_values[0], 162);
   }

   for (i = 0; i < 4; ++i) {
      if (pic->quantization_table.load_quantiser_table[i] == 0)
         continue;

      memcpy(&dec->quantization_table[i][0],
             &pic->quantization_table.quantiser_table[i][0], 64);
   }

   for (i = 0; i < pic->slice_parameter.num_components; ++i) {
      dec->params[i].h_sampling_factor =
      pic->picture_parameter.components[i].h_sampling_factor;

      dec->params[i].v_sampling_factor =
      pic->picture_parameter.components[i].v_sampling_factor;

      max_h_sampling_factor = MAX2(max_h_sampling_factor,
                                   dec->params[i].h_sampling_factor);

      max_v_sampling_factor = MAX2(max_v_sampling_factor,
                                   dec->params[i].v_sampling_factor);

      dec->params[i].quantiser_table_selector =
      pic->picture_parameter.components[i].quantiser_table_selector;

      dec->params[i].ac_table_selector =
      pic->slice_parameter.components[i].ac_table_selector;

      dec->params[i].dc_table_selector =
      pic->slice_parameter.components[i].dc_table_selector;
   }

   dec->picture_width = pic->picture_parameter.picture_width;
   dec->picture_height = pic->picture_parameter.picture_height;
   dec->num_components = pic->picture_parameter.num_components;

   dec->bitstream_offset = pic->slice_parameter.slice_data_offset;
   dec->bitstream_size = pic->slice_parameter.slice_data_size;
   dec->restart_interval = pic->slice_parameter.restart_interval;

   mcu_width = 8 * max_h_sampling_factor;
   mcu_height = 8 * max_v_sampling_factor;

   dec->width_in_mcus = DIV_ROUND_UP(pic->picture_parameter.picture_width,
                                     mcu_width);
   dec->height_in_mcus = DIV_ROUND_UP(pic->picture_parameter.picture_height,
                                      mcu_height);

   /* Only output YUV for now */
   dec->output_pixel_format = CLE7D0_OUTPUT_PIXEL_FORMAT_YUV;

   switch (pipe_format_to_chroma_format(buffer_format)) {
      case PIPE_VIDEO_CHROMA_FORMAT_400:
         dec->stream_chroma_mode = CLE7D0_STREAM_CHROMA_MODE_YUV400;
         dec->output_chroma_mode = CLE7D0_OUTPUT_CHROMA_MODE_YUV400;
         break;
      case PIPE_VIDEO_CHROMA_FORMAT_420:
         dec->stream_chroma_mode = CLE7D0_STREAM_CHROMA_MODE_YUV420;
         dec->output_chroma_mode = CLE7D0_OUTPUT_CHROMA_MODE_YUV420;
         break;
      case PIPE_VIDEO_CHROMA_FORMAT_422:
         dec->stream_chroma_mode = CLE7D0_STREAM_CHROMA_MODE_YUV422H;
         dec->output_chroma_mode = CLE7D0_OUTPUT_CHROMA_MODE_YUV422H;
         break;
      case PIPE_VIDEO_CHROMA_FORMAT_440:
         dec->stream_chroma_mode = CLE7D0_STREAM_CHROMA_MODE_YUV422V;
         dec->output_chroma_mode = CLE7D0_OUTPUT_CHROMA_MODE_YUV422V;
         break;
      case PIPE_VIDEO_CHROMA_FORMAT_444:
         dec->stream_chroma_mode = CLE7D0_STREAM_CHROMA_MODE_YUV444;
         dec->output_chroma_mode = CLE7D0_OUTPUT_CHROMA_MODE_YUV444;
         break;
      default:
         mesa_loge("unknown chroma format\n");
         goto unmap_pic_setup;
   }

   switch (buffer_format) {
      case PIPE_FORMAT_NV12:
         dec->memory_mode = CLE7D0_MEMORY_MODE_NV12;
         break;
      case PIPE_FORMAT_NV21:
         dec->memory_mode = CLE7D0_MEMORY_MODE_NV21;
         break;
      case PIPE_FORMAT_YUYV:
         dec->memory_mode = CLE7D0_MEMORY_MODE_YUY2;
         break;
      default:
         dec->memory_mode = CLE7D0_MEMORY_MODE_PLANAR;
   }

   dec->output_stride_luma = decoded_data[0]->stride;

   if (decoded_data[1]) {
      dec->output_stride_chroma = decoded_data[1]->stride;

      if (decoded_data[2] && (decoded_data[2]->stride != decoded_data[1]->stride)) {
         mesa_loge("NVJPG does not support U,V planes with different strides\n");
         goto unmap_pic_setup;
      }
   }

   tegra_bo_unmap(codec->pic_setup);

   return true;

unmap_pic_setup:
   tegra_bo_unmap(codec->pic_setup);
   return false;
}

static void cle7d0_begin_frame(struct pipe_video_codec *pcodec,
                               struct pipe_video_buffer *target,
                               struct pipe_picture_desc *picture)
{
}

static void cle7d0_decode_bitstream(struct pipe_video_codec *pcodec,
                                    struct pipe_video_buffer *target,
                                    struct pipe_picture_desc *picture,
                                    unsigned num_buffers,
                                    const void * const *buffers,
                                    const unsigned *sizes)
{
   struct cle7d0_video_codec *codec = to_cle7d0_codec(pcodec);
   struct tegra_task *task = codec->base.task;
   struct tegra_screen *screen = task->engine->screen;
   unsigned char *bitstream;

   //TODO: need to properly find the bitstream
   if (!codec->bitstream || codec->bitstream->size < sizes[1]) {
      if (codec->bitstream)
         tegra_bo_unreference(codec->bitstream);

      codec->bitstream = tegra_bo_create(screen, sizes[1], 0);
      if (!codec->bitstream) {
         mesa_loge("failed to allocate bitstream\n");
         return;
      }
   }

   bitstream = tegra_bo_map(codec->bitstream);
   if (!bitstream) {
      mesa_loge("failed to map bitstream\n");
      return;
   }

   memcpy(bitstream, buffers[1], sizes[1]);

   tegra_bo_unmap(codec->bitstream);
}

static int cle7d0_end_frame(struct pipe_video_codec *pcodec,
                            struct pipe_video_buffer *target,
                            struct pipe_picture_desc *pic)
{
   unsigned num_planes = util_format_get_num_planes(target->buffer_format);
   struct cle7d0_video_codec *codec = to_cle7d0_codec(pcodec);
   struct pipe_fence_handle **out_fence = pic->out_fence;
   struct tegra_task *task = codec->base.task;
   struct tegra_engine *engine = task->engine;
   int i;

   tegra_video_set_decoded_data(codec->decoded_data, target);

   switch (pic->entry_point) {
      case PIPE_VIDEO_ENTRYPOINT_BITSTREAM:
         if (!cle7d0_dec_pic_setup(codec, target->buffer_format,
                                   (struct pipe_mjpeg_picture_desc *)pic))
            return 1;
         break;
      default:
         return 1;
   }

   tegra_task_add_cmd(task, CLE7D0_SET_APPLICATION_ID, CLE7D0_SET_APPLICATION_ID_DECODER);
   tegra_task_add_cmd(task, CLE7D0_SET_CONTROL_PARAMS, 0);
   tegra_task_add_cmd(task, CLE7D0_SET_PICTURE_INDEX, 0);

   if (!tegra_task_add_reloc(task, CLE7D0_SET_OUT_STATUS, engine->status))
      goto clear_task;
   if (!tegra_task_add_reloc(task, CLE7D0_SET_IN_DRV_PIC_SETUP, codec->pic_setup))
      goto clear_task;
   if (!tegra_task_add_reloc(task, CLE7D0_SET_BITSTREAM, codec->bitstream))
      goto clear_task;

   for (i = 0; i < num_planes; i++)
      tegra_task_add_reloc(task, CLE7D0_SET_CUR_PIC + 4 * i, codec->decoded_data[i]->bo);

   /* Explicitly zero unused plane addresses */
   for (; i < 3; i++)
      tegra_task_add_cmd(task, CLE7D0_SET_CUR_PIC + 4 * i, 0);

   tegra_task_add_cmd(task, CLE7D0_EXECUTE, CLE7D0_EXECUTE_AWAKEN_ENABLE << 8);

   if (!*out_fence) {
      *out_fence = tegra_fence_create(task->engine);
      if (!*out_fence) {
         mesa_loge("failed to create fence\n");
         goto clear_task;
      }
   }

   tegra_task_add_syncpoint(task, *out_fence);

   return !tegra_task_submit(task, *out_fence);

clear_task:
   tegra_task_clear(task);
   return 1;
}

static void cle7d0_flush(struct pipe_video_codec *pcodec)
{
}

static void cle7d0_destroy(struct pipe_video_codec *pcodec)
{
   struct cle7d0_video_codec *codec = to_cle7d0_codec(pcodec);
   struct tegra_task *task = codec->base.task;

   tegra_video_destroy_video_codec(&codec->base);

   tegra_engine_unmap_bo(task->engine, codec->bitstream);
   tegra_bo_unreference(codec->bitstream);

   tegra_engine_unmap_bo(task->engine, codec->pic_setup);
   tegra_bo_unreference(codec->pic_setup);

   FREE(codec);
}

static struct pipe_video_codec *
cle7d0_create_video_codec(struct pipe_context *context,
                          const struct pipe_video_codec *templat)
{
   struct tegra_screen *screen = to_tegra_screen(context->screen);
   struct cle7d0_video_codec *codec;

   codec = CALLOC(1, sizeof(*codec));
   if (!codec)
      return NULL;

   codec->base.base.destroy = cle7d0_destroy;
   codec->base.base.begin_frame = cle7d0_begin_frame;
   codec->base.base.decode_bitstream = cle7d0_decode_bitstream;
   codec->base.base.end_frame = cle7d0_end_frame;
   codec->base.base.flush = cle7d0_flush;

   codec->pic_setup = tegra_bo_create(screen, 0x1000, 0);
   if (!codec->pic_setup)
      goto free;

   return &(codec->base.base);

free:
   FREE(codec);
   return NULL;
}

static int cle7d0_get_video_param(enum pipe_video_profile profile,
                                  enum pipe_video_entrypoint entrypoint,
                                  enum pipe_video_cap param)
{
   switch (param) {
      case PIPE_VIDEO_CAP_SUPPORTED:
         return u_reduce_video_profile(profile) == PIPE_VIDEO_FORMAT_JPEG &&
                entrypoint == PIPE_VIDEO_ENTRYPOINT_BITSTREAM;
      case PIPE_VIDEO_CAP_NPOT_TEXTURES:
         return 1;
      case PIPE_VIDEO_CAP_MAX_WIDTH:
      case PIPE_VIDEO_CAP_MAX_HEIGHT:
         return 16384;
      case PIPE_VIDEO_CAP_PREFERRED_FORMAT:
         return PIPE_FORMAT_NV12;
      case PIPE_VIDEO_CAP_PREFERS_INTERLACED:
         return 0;
      case PIPE_VIDEO_CAP_SUPPORTS_PROGRESSIVE:
         return 1;
      case PIPE_VIDEO_CAP_SKIP_CLEAR_SURFACE:
         return 1;
      case PIPE_VIDEO_CAP_REQUIRES_FLUSH_ON_END_FRAME:
         return 0;
      case PIPE_VIDEO_CAP_MIN_WIDTH:
      case PIPE_VIDEO_CAP_MIN_HEIGHT:
         return 64; //XXX: Check this
      case PIPE_VIDEO_CAP_ROI_CROP_DEC:
         return 0;
      default:
         return 0;
   }
}

static bool cle7d0_is_video_format_supported(enum pipe_format format,
                                             enum pipe_video_profile profile,
                                             enum pipe_video_entrypoint entrypoint)
{
   if (entrypoint == PIPE_VIDEO_ENTRYPOINT_BITSTREAM) {
      switch (format) {
         case PIPE_FORMAT_Y8_400_UNORM:
         case PIPE_FORMAT_Y8_U8_V8_440_UNORM:
         case PIPE_FORMAT_Y8_U8_V8_422_UNORM:
         case PIPE_FORMAT_Y8_U8_V8_444_UNORM:
         case PIPE_FORMAT_NV12:
         case PIPE_FORMAT_NV21:
         case PIPE_FORMAT_YUYV:
            return true;
         default:
            return false;
      }
   }

   return false;
}

const struct tegra_engine_ops cle7d0_ops = {
   .create_video_codec = cle7d0_create_video_codec,
   .get_video_param = cle7d0_get_video_param,
   .is_video_format_supported = cle7d0_is_video_format_supported,
};
