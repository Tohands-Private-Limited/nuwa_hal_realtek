/*
 * Copyright (c) 2026 Realtek Semiconductor Corp.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * PLATFORM FILE: the Zephyr implementation of nuwa, not synced from the Ameba SDK: the SDK has
 * its own file of this name. See PLATFORM_FILES.rst.
 */

/*
 * usb_audio_adapter.h on the Zephyr I2S, audio codec and DMIC drivers.
 *
 * Playback goes to the codec DAC of the codec-dac devicetree node: the queued PCM is cut into I2S
 * blocks of whole frames and written to the SPORT feeding the DAC, the stream starts once the start
 * threshold is queued. 16 or 32-bit PCM, 1 or 2 channels, no software volume.
 *
 * Record comes from the DMIC of the codec devicetree node through the Zephyr DMIC API. 16 or
 * 32-bit PCM.
 *
 * A board without the node has no stream of that direction: its open fails, as without an audio
 * driver on the SDK.
 */

/* Includes ------------------------------------------------------------------*/

#include <errno.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include "usb_os.h"
#include "usb_audio_adapter.h"

#define USB_AUDIO_HAS_PLAYBACK \
	(DT_NODE_HAS_STATUS(DT_NODELABEL(codec_dac), okay) && IS_ENABLED(CONFIG_I2S) && IS_ENABLED(CONFIG_AUDIO_CODEC_AMEBA))
#define USB_AUDIO_HAS_RECORD \
	(DT_NODE_HAS_STATUS(DT_NODELABEL(codec), okay) && IS_ENABLED(CONFIG_AUDIO_AMEBA_DMIC))

#if USB_AUDIO_HAS_PLAYBACK
#include <zephyr/audio/codec.h>
#include <zephyr/drivers/i2s.h>
#endif
#if USB_AUDIO_HAS_RECORD
#include <zephyr/audio/dmic.h>
#endif

LOG_MODULE_REGISTER(usb_audio_adapter, CONFIG_LOG_DEFAULT_LEVEL);

/* Private defines -----------------------------------------------------------*/

#if USB_AUDIO_HAS_PLAYBACK
#define USB_AUDIO_CODEC_NODE DT_NODELABEL(codec_dac)
#define USB_AUDIO_I2S_NODE   DT_PHANDLE(USB_AUDIO_CODEC_NODE, i2s)

/*
 * An I2S block holds this much audio, in whole frames; the I2S ring holds CONFIG_I2S_TX_BLOCK_COUNT
 * of them, 32 ms with the default 4. A stream fed at its own clock, such as a UAC device without
 * playback feedback, drifts against the SPORT: the deeper ring makes an underrun, one block of
 * silence, rarer
 */
#define USB_AUDIO_BLOCK_MS    8U
#define USB_AUDIO_BLOCK_ALIGN 32U
/* 192 kHz, 2 channels of 32 bits */
#define USB_AUDIO_BLOCK_MAX   ROUND_UP(192U * USB_AUDIO_BLOCK_MS * 2U * 4U, USB_AUDIO_BLOCK_ALIGN)
#define USB_AUDIO_SLAB_BLOCKS (CONFIG_I2S_TX_BLOCK_COUNT + 2)

BUILD_ASSERT(USB_AUDIO_BLOCK_MAX * CONFIG_I2S_TX_BLOCK_COUNT <= CONFIG_I2S_AMEBA_TX_RING_SIZE,
			 "CONFIG_I2S_AMEBA_TX_RING_SIZE too small for the I2S blocks of the stream");
#endif

#if USB_AUDIO_HAS_RECORD
#define USB_AUDIO_DMIC_NODE       DT_NODELABEL(codec)
/* A DMIC block holds this much audio */
#define USB_AUDIO_REC_BLOCK_MS    8U
/* 48 kHz, 2 channels of 32 bits */
#define USB_AUDIO_REC_BLOCK_MAX   ROUND_UP(48U * USB_AUDIO_REC_BLOCK_MS * 2U * 4U, 32U)
#define USB_AUDIO_REC_SLAB_BLOCKS 4U
#define USB_AUDIO_REC_TIMEOUT_MS  100
#endif

/* Private types -------------------------------------------------------------*/

#if USB_AUDIO_HAS_PLAYBACK
typedef struct {
	const struct device *i2s;
	const struct device *codec;
	u32 sample_rate;
	u32 frame_bytes;
	u32 block_bytes;
	u32 start_threshold;
	/* The block being filled, of fill bytes */
	u8 *block;
	u32 fill;
	/* Blocks queued to I2S since the stream (re)started */
	u32 queued_blocks;
	/* Frames queued since the start, and the cycle count the SPORT started playing them at */
	u64 written_frames;
	u64 run_cycles;
	/* Previous raw level, for the two sample average of usb_audio_playback_get_queued_frames() */
	u32 last_queued;
	bool opened;
	bool started;
	bool running;
} usb_audio_playback_ctx_t;
#endif

#if USB_AUDIO_HAS_RECORD
typedef struct {
	const struct device *dmic;
	u32 block_bytes;
	/* The block being drained, of left bytes from offset */
	u8 *block;
	u32 offset;
	u32 left;
	bool opened;
	bool started;
} usb_audio_record_ctx_t;
#endif

/* Private variables ---------------------------------------------------------*/

#if USB_AUDIO_HAS_PLAYBACK
K_MEM_SLAB_DEFINE_STATIC(usb_audio_slab, USB_AUDIO_BLOCK_MAX, USB_AUDIO_SLAB_BLOCKS,
						 USB_AUDIO_BLOCK_ALIGN);

static usb_audio_playback_ctx_t usb_audio_playback_ctx;
#endif

#if USB_AUDIO_HAS_RECORD
K_MEM_SLAB_DEFINE_STATIC(usb_audio_rec_slab, USB_AUDIO_REC_BLOCK_MAX, USB_AUDIO_REC_SLAB_BLOCKS, 32);

static usb_audio_record_ctx_t usb_audio_record_ctx;
#endif

/* Private functions ---------------------------------------------------------*/

#if USB_AUDIO_HAS_PLAYBACK || USB_AUDIO_HAS_RECORD
/* Bytes of a sample, 0 for a format the SPORT can not carry: it has no packed 24-bit PCM */
static u32 usb_audio_format_width(u8 format)
{
	switch (format) {
	case USB_AUDIO_FORMAT_PCM_16:
		return 2U;
	case USB_AUDIO_FORMAT_PCM_32:
		return 4U;
	default:
		return 0U;
	}
}
#endif

#if USB_AUDIO_HAS_PLAYBACK
static int usb_audio_queue_block(usb_audio_playback_ctx_t *ctx)
{
	int ret;

	if (ctx->fill < ctx->block_bytes) {
		memset(ctx->block + ctx->fill, 0, ctx->block_bytes - ctx->fill);
	}
	ret = i2s_write(ctx->i2s, ctx->block, ctx->block_bytes);
	if (ret != 0) {
		k_mem_slab_free(&usb_audio_slab, ctx->block);
	}
	ctx->block = NULL;
	ctx->fill = 0U;
	if (ret != 0) {
		return ret;
	}
	ctx->queued_blocks++;

	return 0;
}

static int usb_audio_run(usb_audio_playback_ctx_t *ctx)
{
	int ret;

	if (ctx->running) {
		return 0;
	}
	ret = i2s_trigger(ctx->i2s, I2S_DIR_TX, I2S_TRIGGER_START);
	if (ret != 0) {
		LOG_ERR("I2S start fail %d", ret);
		return ret;
	}
	audio_codec_start_output(ctx->codec);
	ctx->run_cycles = k_cycle_get_64();
	ctx->running = true;

	return 0;
}

static void usb_audio_halt(usb_audio_playback_ctx_t *ctx)
{
	if (ctx->block != NULL) {
		k_mem_slab_free(&usb_audio_slab, ctx->block);
		ctx->block = NULL;
		ctx->fill = 0U;
	}
	if (ctx->running) {
		audio_codec_stop_output(ctx->codec);
	}
	/*
	 * Blocks are queued to the I2S ring before the stream starts too: drop them whether it runs or
	 * not, else the next start plays them first
	 */
	if (ctx->running || (ctx->queued_blocks != 0U)) {
		(void)i2s_trigger(ctx->i2s, I2S_DIR_TX, I2S_TRIGGER_DROP);
	}
	ctx->running = false;
	ctx->queued_blocks = 0U;
	ctx->written_frames = 0U;
	ctx->last_queued = 0U;
}

/* Frames the SPORT has played since it started: its frame clock runs from the start, the queue never
 * runs dry while the level is above 0
 */
static u64 usb_audio_played_frames(const usb_audio_playback_ctx_t *ctx)
{
	u64 played;

	if (!ctx->running) {
		return 0U;
	}
	played = k_cyc_to_us_floor64(k_cycle_get_64() - ctx->run_cycles) * ctx->sample_rate / 1000000U;

	return MIN(played, ctx->written_frames);
}
#endif

/* Exported functions --------------------------------------------------------*/

u32 usb_audio_playback_get_min_buffer_bytes(u32 sample_rate, u8 channels, u8 format)
{
#if USB_AUDIO_HAS_PLAYBACK
	/* The I2S ring */
	return sample_rate * usb_audio_format_width(format) * channels * USB_AUDIO_BLOCK_MS *
		   CONFIG_I2S_TX_BLOCK_COUNT / 1000U;
#else
	ARG_UNUSED(sample_rate);
	ARG_UNUSED(channels);
	ARG_UNUSED(format);
	return 0U;
#endif
}

int usb_audio_playback_open(const usb_audio_playback_config_t *config)
{
#if USB_AUDIO_HAS_PLAYBACK
	usb_audio_playback_ctx_t *ctx = &usb_audio_playback_ctx;
	struct audio_codec_cfg codec_config = {0};
	struct i2s_config *i2s_config = &codec_config.dai_cfg.i2s;
	u32 width;
	u32 frames;
	u32 ring;
	int ret;

	if (config == NULL) {
		return -RTK_ERR_BADARG;
	}
	if (ctx->opened) {
		return -RTK_ERR_BUSY;
	}
	width = usb_audio_format_width(config->format);
	if ((width == 0U) || ((config->channels != 1U) && (config->channels != 2U)) ||
		(config->sample_rate == 0U)) {
		LOG_ERR("Stream %u Hz %u ch format %u not supported", config->sample_rate,
				config->channels, config->format);
		return -RTK_ERR_BADARG;
	}

	memset(ctx, 0, sizeof(*ctx));
	ctx->i2s = DEVICE_DT_GET(USB_AUDIO_I2S_NODE);
	ctx->codec = DEVICE_DT_GET(USB_AUDIO_CODEC_NODE);
	if (!device_is_ready(ctx->i2s) || !device_is_ready(ctx->codec)) {
		LOG_ERR("I2S or codec not ready");
		return -RTK_ERR_IO;
	}

	ctx->sample_rate = config->sample_rate;
	ctx->frame_bytes = width * config->channels;
	/* Whole frames in whole 32-byte I2S slots: a frame is 2, 4 or 8 bytes, a divisor of 32 */
	frames = config->sample_rate * USB_AUDIO_BLOCK_MS / 1000U;
	ctx->block_bytes = ROUND_UP(frames * ctx->frame_bytes, USB_AUDIO_BLOCK_ALIGN);
	if (ctx->block_bytes > USB_AUDIO_BLOCK_MAX) {
		return -RTK_ERR_BADARG;
	}

	i2s_config->word_size = width * 8U;
	i2s_config->channels = config->channels;
	i2s_config->format = I2S_FMT_DATA_FORMAT_I2S;
	i2s_config->options = I2S_OPT_FRAME_CLK_CONTROLLER | I2S_OPT_BIT_CLK_CONTROLLER;
	i2s_config->frame_clk_freq = config->sample_rate;
	i2s_config->mem_slab = &usb_audio_slab;
	i2s_config->block_size = ctx->block_bytes;
	i2s_config->timeout = 1000;
	ret = i2s_configure(ctx->i2s, I2S_DIR_TX, i2s_config);
	if (ret != 0) {
		LOG_ERR("I2S configure fail %d", ret);
		return -RTK_ERR_IO;
	}

	codec_config.dai_type = AUDIO_DAI_TYPE_I2S;
	codec_config.dai_route = AUDIO_ROUTE_PLAYBACK;
	ret = audio_codec_configure(ctx->codec, &codec_config);
	if (ret != 0) {
		LOG_ERR("Codec configure fail %d", ret);
		return -RTK_ERR_IO;
	}

	/* buffer_bytes only sizes the buffer of a driver that has one: the stream here plays from the
	 * I2S ring, which starts full at most
	 */
	ring = ctx->block_bytes * CONFIG_I2S_TX_BLOCK_COUNT;
	ctx->start_threshold = (config->start_threshold_bytes != 0U) ?
						   MIN(config->start_threshold_bytes, ring) : ring;
	ctx->opened = true;

	return RTK_SUCCESS;
#else
	ARG_UNUSED(config);
	return -RTK_ERR_BADARG;
#endif
}

void usb_audio_playback_close(void)
{
#if USB_AUDIO_HAS_PLAYBACK
	usb_audio_playback_ctx_t *ctx = &usb_audio_playback_ctx;

	if (!ctx->opened) {
		return;
	}
	usb_audio_playback_stop();
	ctx->opened = false;
#endif
}

int usb_audio_playback_start(void)
{
#if USB_AUDIO_HAS_PLAYBACK
	usb_audio_playback_ctx_t *ctx = &usb_audio_playback_ctx;

	if (!ctx->opened) {
		return -RTK_ERR_BADARG;
	}
	/* The I2S stream runs once the start threshold is queued, see usb_audio_playback_queue() */
	ctx->started = true;

	return RTK_SUCCESS;
#else
	return -RTK_ERR_BADARG;
#endif
}

void usb_audio_playback_stop(void)
{
#if USB_AUDIO_HAS_PLAYBACK
	usb_audio_playback_ctx_t *ctx = &usb_audio_playback_ctx;

	if (!ctx->opened) {
		return;
	}
	ctx->started = false;
	usb_audio_halt(ctx);
#endif
}

int usb_audio_playback_queue(const void *buf, u32 len, bool block)
{
#if USB_AUDIO_HAS_PLAYBACK
	usb_audio_playback_ctx_t *ctx = &usb_audio_playback_ctx;
	const u8 *src = buf;
	u32 left = len;
	u32 n;
	int ret;

	if (!ctx->opened || !ctx->started || (buf == NULL)) {
		return -RTK_ERR_BADARG;
	}

	while (left > 0U) {
		if (ctx->block == NULL) {
			ret = k_mem_slab_alloc(&usb_audio_slab, (void **)&ctx->block,
								   block ? K_MSEC(1000) : K_NO_WAIT);
			if (ret != 0) {
				ctx->block = NULL;
				break;
			}
			ctx->fill = 0U;
		}
		n = MIN(left, ctx->block_bytes - ctx->fill);
		memcpy(ctx->block + ctx->fill, src, n);
		ctx->fill += n;
		src += n;
		left -= n;

		if (ctx->fill == ctx->block_bytes) {
			ret = usb_audio_queue_block(ctx);
			if (ret != 0) {
				LOG_WRN("I2S write fail %d", ret);
				/* The stream stopped: start it again with the next blocks */
				usb_audio_halt(ctx);
				break;
			}
			if (!ctx->running &&
				(ctx->queued_blocks * ctx->block_bytes >= ctx->start_threshold)) {
				(void)usb_audio_run(ctx);
			}
		}
	}

	ctx->written_frames += (len - left) / ctx->frame_bytes;

	return (int)(len - left);
#else
	ARG_UNUSED(buf);
	ARG_UNUSED(len);
	ARG_UNUSED(block);
	return -RTK_ERR_BADARG;
#endif
}

bool usb_audio_playback_has_volume(void)
{
	/* No mixer: the application scales the PCM itself */
	return false;
}

int usb_audio_playback_set_volume(float left, float right)
{
	ARG_UNUSED(left);
	ARG_UNUSED(right);

	/* Not supported, -RTK_ERR_BADARG stands for it as on the SDK, see the header */
	return -RTK_ERR_BADARG;
}

int usb_audio_playback_get_position(u64 *frames)
{
#if USB_AUDIO_HAS_PLAYBACK
	const usb_audio_playback_ctx_t *ctx = &usb_audio_playback_ctx;

	if ((frames == NULL) || !ctx->started) {
		return -RTK_ERR_BADARG;
	}
	*frames = usb_audio_played_frames(ctx);

	return RTK_SUCCESS;
#else
	ARG_UNUSED(frames);
	return -RTK_ERR_BADARG;
#endif
}

int usb_audio_playback_get_queued_frames(u32 *frames)
{
#if USB_AUDIO_HAS_PLAYBACK
	usb_audio_playback_ctx_t *ctx = &usb_audio_playback_ctx;
	u32 queued;

	if ((frames == NULL) || !ctx->started) {
		return -RTK_ERR_BADARG;
	}

	/* Written but not played yet, the partial block included: averaged with the previous level,
	 * as the I2S blocks make it jump by a block
	 */
	queued = (u32)(ctx->written_frames - usb_audio_played_frames(ctx));
	*frames = (queued + ctx->last_queued) / 2U;
	ctx->last_queued = queued;

	return RTK_SUCCESS;
#else
	ARG_UNUSED(frames);
	return -RTK_ERR_BADARG;
#endif
}

int usb_audio_record_open(const usb_audio_record_config_t *config)
{
#if USB_AUDIO_HAS_RECORD
	usb_audio_record_ctx_t *ctx = &usb_audio_record_ctx;
	struct pcm_stream_cfg stream = {0};
	struct dmic_cfg cfg = {0};
	u32 width;
	int ret;

	if (config == NULL) {
		return -RTK_ERR_BADARG;
	}
	if (ctx->opened) {
		return -RTK_ERR_BUSY;
	}
	width = usb_audio_format_width(config->format);
	if ((width == 0U) || ((config->channels != 1U) && (config->channels != 2U)) ||
		(config->sample_rate == 0U)) {
		return -RTK_ERR_BADARG;
	}

	memset(ctx, 0, sizeof(*ctx));
	ctx->dmic = DEVICE_DT_GET(USB_AUDIO_DMIC_NODE);
	if (!device_is_ready(ctx->dmic)) {
		LOG_ERR("DMIC not ready");
		return -RTK_ERR_IO;
	}

	ctx->block_bytes = (config->buffer_bytes != 0U) ? config->buffer_bytes :
					   (config->sample_rate * USB_AUDIO_REC_BLOCK_MS / 1000U) * width * config->channels;
	if (ctx->block_bytes > USB_AUDIO_REC_BLOCK_MAX) {
		return -RTK_ERR_BADARG;
	}

	stream.pcm_rate = config->sample_rate;
	stream.pcm_width = width * 8U;
	stream.block_size = ctx->block_bytes;
	stream.mem_slab = &usb_audio_rec_slab;
	cfg.streams = &stream;
	cfg.channel.req_num_streams = 1U;
	cfg.channel.req_num_chan = config->channels;
	cfg.channel.req_chan_map_lo = dmic_build_channel_map(0, 0, PDM_CHAN_LEFT);
	if (config->channels == 2U) {
		cfg.channel.req_chan_map_lo |= dmic_build_channel_map(1, 0, PDM_CHAN_RIGHT);
	}
	ret = dmic_configure(ctx->dmic, &cfg);
	if (ret != 0) {
		LOG_ERR("DMIC configure fail %d", ret);
		return -RTK_ERR_IO;
	}
	ctx->opened = true;

	return RTK_SUCCESS;
#else
	ARG_UNUSED(config);
	return -RTK_ERR_BADARG;
#endif
}

void usb_audio_record_close(void)
{
#if USB_AUDIO_HAS_RECORD
	usb_audio_record_ctx_t *ctx = &usb_audio_record_ctx;

	if (!ctx->opened) {
		return;
	}
	usb_audio_record_stop();
	ctx->opened = false;
#endif
}

int usb_audio_record_start(void)
{
#if USB_AUDIO_HAS_RECORD
	usb_audio_record_ctx_t *ctx = &usb_audio_record_ctx;

	if (!ctx->opened) {
		return -RTK_ERR_BADARG;
	}
	if (ctx->started) {
		return RTK_SUCCESS;
	}
	if (dmic_trigger(ctx->dmic, DMIC_TRIGGER_START) != 0) {
		LOG_ERR("DMIC start fail");
		return -RTK_ERR_IO;
	}
	ctx->started = true;

	return RTK_SUCCESS;
#else
	return -RTK_ERR_BADARG;
#endif
}

void usb_audio_record_stop(void)
{
#if USB_AUDIO_HAS_RECORD
	usb_audio_record_ctx_t *ctx = &usb_audio_record_ctx;

	if (!ctx->started) {
		return;
	}
	(void)dmic_trigger(ctx->dmic, DMIC_TRIGGER_STOP);
	if (ctx->block != NULL) {
		k_mem_slab_free(&usb_audio_rec_slab, ctx->block);
		ctx->block = NULL;
		ctx->left = 0U;
	}
	ctx->started = false;
#endif
}

int usb_audio_record_dequeue(void *buf, u32 len, bool block)
{
#if USB_AUDIO_HAS_RECORD
	usb_audio_record_ctx_t *ctx = &usb_audio_record_ctx;
	u8 *dst = buf;
	u32 got = 0U;
	size_t size;
	void *data;
	u32 n;
	int ret;

	if (!ctx->started || (buf == NULL)) {
		return -RTK_ERR_BADARG;
	}

	while (got < len) {
		if (ctx->left == 0U) {
			ret = dmic_read(ctx->dmic, 0, &data, &size,
							(block && (got == 0U)) ? USB_AUDIO_REC_TIMEOUT_MS : 0);
			if (ret != 0) {
				break;
			}
			ctx->block = data;
			ctx->offset = 0U;
			ctx->left = (u32)size;
		}
		n = MIN(len - got, ctx->left);
		memcpy(dst + got, ctx->block + ctx->offset, n);
		got += n;
		ctx->offset += n;
		ctx->left -= n;
		if (ctx->left == 0U) {
			k_mem_slab_free(&usb_audio_rec_slab, ctx->block);
			ctx->block = NULL;
		}
	}

	return (int)got;
#else
	ARG_UNUSED(buf);
	ARG_UNUSED(len);
	ARG_UNUSED(block);
	return -RTK_ERR_BADARG;
#endif
}
