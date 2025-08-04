/*******************************************************************************
    Copyright (c) 1993-2020, NVIDIA CORPORATION. All rights reserved.

    Permission is hereby granted, free of charge, to any person obtaining a
    copy of this software and associated documentation files (the "Software"),
    to deal in the Software without restriction, including without limitation
    the rights to use, copy, modify, merge, publish, distribute, sublicense,
    and/or sell copies of the Software, and to permit persons to whom the
    Software is furnished to do so, subject to the following conditions:

    The above copyright notice and this permission notice shall be included in
    all copies or substantial portions of the Software.

    THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
    IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
    FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
    THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
    LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
    FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
    DEALINGS IN THE SOFTWARE.

*******************************************************************************/

#ifndef TEGRA_NVJPG_CLE7D0_H
#define TEGRA_NVJPG_CLE7D0_H

/*
 * The CLE7D0 NVJPG is a JPEG codec that supports the baseline sequential profile.
 *
 * In the encoder side, it supports:
 *    - 420 pitch linear format
 *    - Programmable Huffman and Quantization tables
 *
 * In the decoder side it supports:
 *    - 400/420/422/444 decoding
 *    - YUV2RGB
 *    - Power2 Downscale: 1/2, 1/4, 1/8
 *    - ChromaSubSample
 */

#define CLE7D0_NOP                                                              (0x00000100)
#define CLE7D0_NOP_PARAMETER                                                    31:0
#define CLE7D0_SET_APPLICATION_ID                                               (0x00000200)
#define CLE7D0_SET_APPLICATION_ID_ID                                            31:0
#define CLE7D0_SET_APPLICATION_ID_DECODER                                       (0x00000001)
#define CLE7D0_SET_APPLICATION_ID_ENCODER                                       (0x00000002)
#define CLE7D0_SET_WATCHDOG_TIMER                                               (0x00000204)
#define CLE7D0_SET_WATCHDOG_TIMER_TIMER                                         31:0
#define CLE7D0_SEMAPHORE_A                                                      (0x00000240)
#define CLE7D0_SEMAPHORE_A_UPPER                                                7:0
#define CLE7D0_SEMAPHORE_B                                                      (0x00000244)
#define CLE7D0_SEMAPHORE_B_LOWER                                                31:0
#define CLE7D0_SEMAPHORE_C                                                      (0x00000248)
#define CLE7D0_SEMAPHORE_C_PAYLOAD                                              31:0
#define CLE7D0_CTX_SAVE_AREA                                                    (0x0000024C)
#define CLE7D0_CTX_SAVE_AREA_OFFSET                                             27:0
#define CLE7D0_CTX_SAVE_AREA_CTX_VALID                                          31:28
#define CLE7D0_CTX_SWITCH                                                       (0x00000250)
#define CLE7D0_CTX_SWITCH_RESTORE                                               0:0
#define CLE7D0_CTX_SWITCH_RESTORE_FALSE                                         (0x00000000)
#define CLE7D0_CTX_SWITCH_RESTORE_TRUE                                          (0x00000001)
#define CLE7D0_CTX_SWITCH_RST_NOTIFY                                            1:1
#define CLE7D0_CTX_SWITCH_RST_NOTIFY_FALSE                                      (0x00000000)
#define CLE7D0_CTX_SWITCH_RST_NOTIFY_TRUE                                       (0x00000001)
#define CLE7D0_CTX_SWITCH_RESERVED                                              7:2
#define CLE7D0_CTX_SWITCH_ASID                                                  23:8
#define CLE7D0_EXECUTE                                                          (0x00000300)
#define CLE7D0_EXECUTE_NOTIFY                                                   0:0
#define CLE7D0_EXECUTE_NOTIFY_DISABLE                                           (0x00000000)
#define CLE7D0_EXECUTE_NOTIFY_ENABLE                                            (0x00000001)
#define CLE7D0_EXECUTE_NOTIFY_ON                                                1:1
#define CLE7D0_EXECUTE_NOTIFY_ON_END                                            (0x00000000)
#define CLE7D0_EXECUTE_NOTIFY_ON_BEGIN                                          (0x00000001)
#define CLE7D0_EXECUTE_AWAKEN                                                   8:8
#define CLE7D0_EXECUTE_AWAKEN_DISABLE                                           (0x00000000)
#define CLE7D0_EXECUTE_AWAKEN_ENABLE                                            (0x00000001)
#define CLE7D0_SEMAPHORE_D                                                      (0x00000304)
#define CLE7D0_SEMAPHORE_D_STRUCTURE_SIZE                                       0:0
#define CLE7D0_SEMAPHORE_D_STRUCTURE_SIZE_ONE                                   (0x00000000)
#define CLE7D0_SEMAPHORE_D_STRUCTURE_SIZE_FOUR                                  (0x00000001)
#define CLE7D0_SEMAPHORE_D_AWAKEN_ENABLE                                        8:8
#define CLE7D0_SEMAPHORE_D_AWAKEN_ENABLE_FALSE                                  (0x00000000)
#define CLE7D0_SEMAPHORE_D_AWAKEN_ENABLE_TRUE                                   (0x00000001)
#define CLE7D0_SEMAPHORE_D_OPERATION                                            17:16
#define CLE7D0_SEMAPHORE_D_OPERATION_RELEASE                                    (0x00000000)
#define CLE7D0_SEMAPHORE_D_OPERATION_RESERVED0                                  (0x00000001)
#define CLE7D0_SEMAPHORE_D_OPERATION_RESERVED1                                  (0x00000002)
#define CLE7D0_SEMAPHORE_D_OPERATION_TRAP                                       (0x00000003)
#define CLE7D0_SEMAPHORE_D_FLUSH_DISABLE                                        21:21
#define CLE7D0_SEMAPHORE_D_FLUSH_DISABLE_FALSE                                  (0x00000000)
#define CLE7D0_SEMAPHORE_D_FLUSH_DISABLE_TRUE                                   (0x00000001)
#define CLE7D0_SET_CONTROL_PARAMS                                               (0x00000700)
#define CLE7D0_SET_CONTROL_PARAMS_GPTIMER_ON                                    0:0
#define CLE7D0_SET_CONTROL_PARAMS_DUMP_CYCLE_COUNT                              1:1
#define CLE7D0_SET_CONTROL_PARAMS_DEBUG_MODE                                    2:2
#define CLE7D0_SET_PICTURE_INDEX                                                (0x00000704)
#define CLE7D0_SET_PICTURE_INDEX_INDEX                                          31:0
#define CLE7D0_SET_IN_DRV_PIC_SETUP                                             (0x00000708)
#define CLE7D0_SET_IN_DRV_PIC_SETUP_OFFSET                                      31:0
#define CLE7D0_SET_OUT_STATUS                                                   (0x0000070C)
#define CLE7D0_SET_OUT_STATUS_OFFSET                                            31:0
#define CLE7D0_SET_BITSTREAM                                                    (0x00000710)
#define CLE7D0_SET_BITSTREAM_OFFSET                                             31:0
#define CLE7D0_SET_CUR_PIC                                                      (0x00000714)
#define CLE7D0_SET_CUR_PIC_OFFSET                                               31:0
#define CLE7D0_SET_CUR_PIC_CHROMA_U                                             (0x00000718)
#define CLE7D0_SET_CUR_PIC_CHROMA_U_OFFSET                                      31:0
#define CLE7D0_SET_CUR_PIC_CHROMA_V                                             (0x0000071C)
#define CLE7D0_SET_CUR_PIC_CHROMA_V_OFFSET                                      31:0

#define CLE7D0_STREAM_CHROMA_MODE_YUV400              0
#define CLE7D0_STREAM_CHROMA_MODE_YUV420              1
#define CLE7D0_STREAM_CHROMA_MODE_YUV422H             2
#define CLE7D0_STREAM_CHROMA_MODE_YUV422V             3
#define CLE7D0_STREAM_CHROMA_MODE_YUV444              4

#define CLE7D0_OUTPUT_CHROMA_MODE_YUV400              0
#define CLE7D0_OUTPUT_CHROMA_MODE_YUV420              1
#define CLE7D0_OUTPUT_CHROMA_MODE_YUV422H             2
#define CLE7D0_OUTPUT_CHROMA_MODE_YUV422V             3
#define CLE7D0_OUTPUT_CHROMA_MODE_YUV444              4

#define CLE7D0_OUTPUT_PIXEL_FORMAT_YUV                0
#define CLE7D0_OUTPUT_PIXEL_FORMAT_RGB                1
#define CLE7D0_OUTPUT_PIXEL_FORMAT_BGR                2
#define CLE7D0_OUTPUT_PIXEL_FORMAT_RGBA               3
#define CLE7D0_OUTPUT_PIXEL_FORMAT_BGRA               4
#define CLE7D0_OUTPUT_PIXEL_FORMAT_ABGR               5
#define CLE7D0_OUTPUT_PIXEL_FORMAT_ARGB               6

#define CLE7D0_OUTPUT_STRIDE_BYTE_ALIGN               64

#define CLE7D0_TILE_MODE_LINEAR                       0
#define CLE7D0_TILE_MODE_GPU_BLOCK_LINEAR             1
#define CLE7D0_TILE_MODE_TEGRA_BLOCK_LINEAR           2

#define CLE7D0_MEMORY_MODE_NV12                       0
#define CLE7D0_MEMORY_MODE_NV21                       1
#define CLE7D0_MEMORY_MODE_YUY2                       2
#define CLE7D0_MEMORY_MODE_PLANAR                     3

#define CLE7D0_LOG2_DOWNSCALE_NONE                    0
#define CLE7D0_LOG2_DOWNSCALE_HALF                    1
#define CLE7D0_LOG2_DOWNSCALE_FOURTH                  2
#define CLE7D0_LOG2_DOWNSCALE_EIGHT                   3

#define CLE7D0_MOTION_JPEG_TYPEA                      0
#define CLE7D0_MOTION_JPEG_TYPEB                      1

#define CLE7D0_ERROR_NONE                                                       (0x00000000)
#define CLE7D0_OS_ERROR_EXECUTE_INSUFFICIENT_DATA                               (0x00000001)
#define CLE7D0_OS_ERROR_SEMAPHORE_INSUFFICIENT_DATA                             (0x00000002)
#define CLE7D0_OS_ERROR_INVALID_METHOD                                          (0x00000003)
#define CLE7D0_OS_ERROR_INVALID_DMA_PAGE                                        (0x00000004)
#define CLE7D0_OS_ERROR_UNHANDLED_INTERRUPT                                     (0x00000005)
#define CLE7D0_OS_ERROR_EXCEPTION                                               (0x00000006)
#define CLE7D0_OS_ERROR_INVALID_CTXSW_REQUEST                                   (0x00000007)
#define CLE7D0_OS_ERROR_APPLICATION                                             (0x00000008)
#define CLE7D0_OS_INTERRUPT_EXECUTE_AWAKEN                                      (0x00000100)
#define CLE7D0_OS_INTERRUPT_BACKEND_SEMAPHORE_AWAKEN                            (0x00000200)
#define CLE7D0_OS_INTERRUPT_CTX_ERROR_FBIF                                      (0x00000300)
#define CLE7D0_OS_INTERRUPT_LIMIT_VIOLATION                                     (0x00000400)
#define CLE7D0_OS_INTERRUPT_LIMIT_AND_FBIF_CTX_ERROR                            (0x00000500)
#define CLE7D0_OS_INTERRUPT_HALT_ENGINE                                         (0x00000600)
#define CLE7D0_OS_INTERRUPT_TRAP_NONSTALL                                       (0x00000700)
#define CLE7D0_OS_INTERRUPT_CTX_SAVE_DONE                                       (0x00000800)
#define CLE7D0_OS_INTERRUPT_CTX_RESTORE_DONE                                    (0x00000900)
#define CLE7D0_ERROR_JPGAPPTIMER_EXPIRED                                        (0x30000001)
#define CLE7D0_ERROR_JPGINVALID_INPUT                                           (0x30000002)
#define CLE7D0_ERROR_JPGHWERR_INTERRUPT                                         (0x30000003)
#define CLE7D0_ERROR_JPGBAD_MAGIC                                               (0x30000004)

struct cle7d0_status
{
   union {
      unsigned int bitstream_size; /* Exact bitstream size of encoded image */
      unsigned int bytes_offset;   /* Bytes consumed from bitstream while decoding */
   };

   /* TODO: figure out the meaning of these fields */
   unsigned int mcu_x;
   unsigned int mcu_y;

   unsigned int pad0;
   unsigned int error_status; /* One of CLE7D0_ERROR_x */
   unsigned char pad1[12];
};

struct cle7d0_huffman_table
{
    int num_codes[16]; /* num_codes[i] = number of huffman codes with length i+1 */
    unsigned char min_code_idx[16]; /* index of the minimum code with length i+1 */
    int min_code[16];  /* code at minimum index of length i+1 */
    unsigned char symbols[162];
    unsigned char pad[2];
};

struct cle7d0_component_parameters
{
    unsigned char h_sampling_factor;
    unsigned char v_sampling_factor;
    unsigned char quantiser_table_selector;
    unsigned char ac_table_selector;
    unsigned char dc_table_selector;
    unsigned char pad[3];
};

struct cle7d0_dec_pic_setup
{
   struct cle7d0_huffman_table dc_huff_tab[4];
   struct cle7d0_huffman_table ac_huff_tab[4];
   struct cle7d0_component_parameters params[4];
   unsigned char quantization_table[4][64];

   int restart_interval;
   int picture_width;
   int picture_height;
   int width_in_mcus;
   int height_in_mcus;
   int num_components;
   int bitstream_offset;
   int bitstream_size;
   int stream_chroma_mode;

   int output_chroma_mode;
   int output_pixel_format;
   int output_stride_luma;    /* Aligned to CLE7D0_OUTPUT_STRIDE_BYTE_ALIGN */
   int output_stride_chroma;  /* Aligned to CLE7D0_OUTPUT_STRIDE_BYTE_ALIGN */

   int alpha_value;
   int yuv2rgb_param[6]; /* [K0, K1, K2, K3, K4, C] in fixed point */
   int tile_mode;
   int block_linear_height;
   int memory_mode;
   int power2_downscale;
   int motion_jpeg_type;

   /* TODO: figure out the meaning of these two fields */
   int start_mcu_x;
   int start_mcu_y;
};

#endif /* TEGRA_NVJPG_CLE7D0_H */
