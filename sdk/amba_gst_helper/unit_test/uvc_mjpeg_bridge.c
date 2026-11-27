/*
 * uvc_mjpeg_bridge.c
 *
 * Modular bridge for:
 *   UVC(MJPEG) -> GStreamer appsink(NV12) -> IAV EFR/raw encode path
 *
 * This implementation follows the same class of interfaces used by
 * test_eis_warp_cvflow_with_efr.cpp:
 *   - anonymous raw ring buffer
 *   - IAV_IOC_SET_RAW_ENC_CFG
 *   - IAV_IOC_GET_RAW_ENCODE / IAV_IOC_SET_RAW_ENCODE / IAV_IOC_WAIT_RAW_ENCODE
 *
 * It is not a canvas-source-buffer implementation.
 */

#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/video/video.h>

#include <amba_defines.h>
#include <basetypes.h>
#include <iav_ioctl.h>

#ifndef AM_IOCTL
#define AM_IOCTL(_filp, _cmd, _arg)                                              \
	do {                                                                     \
		if (ioctl((_filp), (_cmd), (_arg)) < 0) {                        \
			perror(#_cmd);                                           \
			return -1;                                               \
		}                                                                \
	} while (0)
#endif

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
#define BRIDGE_DEFAULT_DEVICE "/dev/video0"
#define BRIDGE_DEFAULT_WIDTH 1280
#define BRIDGE_DEFAULT_HEIGHT 720
#define BRIDGE_DEFAULT_FPS 30
#define BRIDGE_DEFAULT_QUALITY 80
#define BRIDGE_DEFAULT_STREAM_ID 0
#define BRIDGE_DEFAULT_VINC_ID 0
#define BRIDGE_RAW_BUF_NUM 4
#define BRIDGE_ALIGN 64U
#define BRIDGE_PROFILE_GENERIC "generic"
#define BRIDGE_PROFILE_HORIZON_LOCK_25FPS "horizon-lock-25fps"

typedef struct {
	char device[128];
	char profile[64];
	gint width;
	gint height;
	gint fps;
	gint stream_id;
	gint vinc_id;
	gint quality;
	gint dst_pitch;
	gint dst_height;
	gsize frame_size;

	int fd_iav;
	u8 *buf_mem;
	unsigned long buf_mem_phy_addr;
	u32 total_buf_size;
	u32 single_buf_size;
	gint anon_part_id;
	u32 raw_buf_rd_idx;
	u32 audio_clock;
	gboolean efr_cfg_ready;

	GstElement *capture_pipeline;
	GstElement *app_sink;

	pthread_t encode_thread;
	pthread_mutex_t lock;
	pthread_cond_t cond;

	volatile sig_atomic_t stop;
	guint64 frame_seq;
	guint64 encoded_seq;
	u32 latest_pts;
	gboolean capture_ready;
} uvc_mjpeg_bridge_t;

static uvc_mjpeg_bridge_t g_bridge;

static const struct option long_options[] = {
	{"device", required_argument, NULL, 'd'},
	{"width", required_argument, NULL, 'W'},
	{"height", required_argument, NULL, 'H'},
	{"fps", required_argument, NULL, 'f'},
	{"stream-id", required_argument, NULL, 's'},
	{"vinc-id", required_argument, NULL, 'v'},
	{"quality", required_argument, NULL, 'q'},
	{"profile", required_argument, NULL, 'p'},
	{"help", no_argument, NULL, 'h'},
	{0, 0, 0, 0},
};

static inline guint align_up(guint value, guint align)
{
	return (value + align - 1U) & ~(align - 1U);
}

static void bridge_usage(const char *prog)
{
	fprintf(stderr,
		"Usage: %s [options]\n"
		"  -d, --device      UVC device path, default %s\n"
		"  -W, --width       Capture width, default %d\n"
		"  -H, --height      Capture height, default %d\n"
		"  -f, --fps         Capture fps, default %d\n"
		"  -s, --stream-id   Downstream encoded stream id hint, default %d\n"
		"  -v, --vinc-id     IAV vinc id for EFR/raw encode, default %d\n"
		"  -q, --quality     MJPEG quality, default %d\n"
		"  -p, --profile     Runtime profile: %s or %s\n",
		prog,
		BRIDGE_DEFAULT_DEVICE,
		BRIDGE_DEFAULT_WIDTH,
		BRIDGE_DEFAULT_HEIGHT,
		BRIDGE_DEFAULT_FPS,
		BRIDGE_DEFAULT_STREAM_ID,
		BRIDGE_DEFAULT_VINC_ID,
		BRIDGE_DEFAULT_QUALITY,
		BRIDGE_PROFILE_GENERIC,
		BRIDGE_PROFILE_HORIZON_LOCK_25FPS);
}

static int bridge_init_defaults(uvc_mjpeg_bridge_t *ctx)
{
	if (!ctx) {
		return -1;
	}

	memset(ctx, 0, sizeof(*ctx));
	snprintf(ctx->device, sizeof(ctx->device), "%s", BRIDGE_DEFAULT_DEVICE);
	snprintf(ctx->profile, sizeof(ctx->profile), "%s", BRIDGE_PROFILE_GENERIC);
	ctx->width = BRIDGE_DEFAULT_WIDTH;
	ctx->height = BRIDGE_DEFAULT_HEIGHT;
	ctx->fps = BRIDGE_DEFAULT_FPS;
	ctx->stream_id = BRIDGE_DEFAULT_STREAM_ID;
	ctx->vinc_id = BRIDGE_DEFAULT_VINC_ID;
	ctx->quality = BRIDGE_DEFAULT_QUALITY;
	ctx->dst_pitch = align_up(ctx->width, BRIDGE_ALIGN);
	ctx->dst_height = align_up(ctx->height, 16U);
	ctx->frame_size = (gsize)ctx->dst_pitch * ctx->dst_height * 3U / 2U;
	ctx->fd_iav = -1;
	ctx->anon_part_id = -1;
	ctx->audio_clock = 12288000U;
	pthread_mutex_init(&ctx->lock, NULL);
	pthread_cond_init(&ctx->cond, NULL);

	return 0;
}

static int bridge_parse_args(uvc_mjpeg_bridge_t *ctx, int argc, char **argv)
{
	int opt = 0;

	while ((opt = getopt_long(argc, argv, "d:W:H:f:s:v:q:p:h", long_options, NULL)) != -1) {
		switch (opt) {
		case 'd':
			snprintf(ctx->device, sizeof(ctx->device), "%s", optarg);
			break;
		case 'W':
			ctx->width = atoi(optarg);
			break;
		case 'H':
			ctx->height = atoi(optarg);
			break;
		case 'f':
			ctx->fps = atoi(optarg);
			break;
		case 's':
			ctx->stream_id = atoi(optarg);
			break;
		case 'v':
			ctx->vinc_id = atoi(optarg);
			break;
		case 'q':
			ctx->quality = atoi(optarg);
			break;
		case 'p':
			snprintf(ctx->profile, sizeof(ctx->profile), "%s", optarg);
			break;
		case 'h':
		default:
			bridge_usage(argv[0]);
			return -1;
		}
	}

	if (strcmp(ctx->profile, BRIDGE_PROFILE_GENERIC) != 0 &&
		strcmp(ctx->profile, BRIDGE_PROFILE_HORIZON_LOCK_25FPS) != 0) {
		fprintf(stderr, "Unsupported profile '%s'.\n", ctx->profile);
		return -1;
	}
	if (ctx->width <= 0 || ctx->height <= 0 || ctx->fps <= 0 ||
		ctx->stream_id < 0 || ctx->vinc_id < 0 || ctx->quality <= 0 || ctx->quality > 100) {
		fprintf(stderr, "Invalid runtime arguments.\n");
		return -1;
	}
	if ((ctx->width & 0x1) || (ctx->height & 0x1)) {
		fprintf(stderr, "NV12 input requires even width/height.\n");
		return -1;
	}

	ctx->dst_pitch = align_up((guint)ctx->width, BRIDGE_ALIGN);
	ctx->dst_height = align_up((guint)ctx->height, 16U);
	ctx->frame_size = (gsize)ctx->dst_pitch * ctx->dst_height * 3U / 2U;
	return 0;
}

static void bridge_print_profile_notes(const uvc_mjpeg_bridge_t *ctx)
{
	if (strcmp(ctx->profile, BRIDGE_PROFILE_HORIZON_LOCK_25FPS) != 0) {
		return;
	}

	fprintf(stdout,
		"[bridge] profile=%s\n"
		"  expected board setup example:\n"
		"    test_encode --resource-cfg ./horizon_lock_25fps.lua --chan-vcap-mode-enable 1 --vout-cfg /usr/share/ambarella/lua_scripts/vout0_dsi.lua --enc-raw-nv12 1\n"
		"  resource assumptions from horizon_lock_25fps.lua:\n"
		"    chan_1.raw_capture=1, vsrc_1=1920x1088@25, stream_1.max_size=1920x1088\n"
		"    stream_1.codec_enable allows MJPEG; canvas[2] source is chan_1.main\n",
		ctx->profile);

	if (ctx->width != 1920 || ctx->height != 1088 || ctx->fps != 25) {
		fprintf(stdout,
			"[bridge] warning: profile %s is typically used with 1920x1088@25, current input is %dx%d@%d.\n",
			ctx->profile, ctx->width, ctx->height, ctx->fps);
	}
	if (ctx->stream_id != 1) {
		fprintf(stdout,
			"[bridge] warning: under horizon_lock_25fps.lua the common downstream stream is stream_1, current stream_id=%d.\n",
			ctx->stream_id);
	}
	fprintf(stdout,
		"[bridge] note: vinc_id is board-topology dependent. Verify which vinc receives the NV12 EFR path on your target.\n");
}

static int bridge_check_iav_state(int fd_iav)
{
	int state = 0;

	AM_IOCTL(fd_iav, IAV_IOC_GET_IAV_STATE, &state);
	if (state != IAV_STATE_PREVIEW && state != IAV_STATE_ENCODING) {
		fprintf(stderr, "IAV state %d is not preview/encoding.\n", state);
		return -1;
	}

	return 0;
}

static int bridge_alloc_raw_ring(uvc_mjpeg_bridge_t *ctx)
{
	struct iav_alloc_mem_part alloc_mem_part = {0};

	alloc_mem_part.length = (u32)(ctx->frame_size * BRIDGE_RAW_BUF_NUM);
	alloc_mem_part.enable_cache = 0;
	alloc_mem_part.from_private = 1;
	alloc_mem_part.accessibility = IAV_MEM_PART_ACS_ARM | IAV_MEM_PART_ACS_DSP;
	AM_IOCTL(ctx->fd_iav, IAV_IOC_ALLOC_ANON_MEM_PART, &alloc_mem_part);
	ctx->anon_part_id = alloc_mem_part.pid;
	ctx->total_buf_size = alloc_mem_part.length;
	ctx->buf_mem_phy_addr = alloc_mem_part.offset;
	ctx->single_buf_size = (u32)ctx->frame_size;

	ctx->buf_mem = (u8 *)mmap(NULL, alloc_mem_part.length, PROT_READ | PROT_WRITE,
		MAP_SHARED, ctx->fd_iav, alloc_mem_part.offset);
	if (ctx->buf_mem == MAP_FAILED) {
		perror("mmap");
		ctx->buf_mem = NULL;
		return -1;
	}

	return 0;
}

static void bridge_fill_pts(uvc_mjpeg_bridge_t *ctx, GstBuffer *buffer)
{
	GstClockTime pts = GST_BUFFER_PTS(buffer);

	if (GST_CLOCK_TIME_IS_VALID(pts)) {
		ctx->latest_pts = (u32)((pts / GST_USECOND) & 0xFFFFFFFFU);
	} else {
		ctx->latest_pts += (u32)(1000000U / (guint)ctx->fps);
	}
}

static void bridge_copy_nv12_plane(u8 *dst, gint dst_pitch, const guint8 *src,
	gint src_stride, gint width, gint height)
{
	gint row = 0;

	for (row = 0; row < height; ++row) {
		memcpy(dst + row * dst_pitch, src + row * src_stride, (size_t)width);
	}
}

static inline u8 *bridge_raw_slot_addr(uvc_mjpeg_bridge_t *ctx, u32 slot)
{
	return ctx->buf_mem + ((gsize)slot * ctx->single_buf_size);
}

static gboolean bridge_copy_sample_to_raw_buf(uvc_mjpeg_bridge_t *ctx, GstSample *sample)
{
	GstCaps *caps = NULL;
	GstVideoInfo info;
	GstVideoFrame frame;
	GstBuffer *buffer = NULL;
	u8 *base = NULL;
	u32 slot = 0;

	caps = gst_sample_get_caps(sample);
	buffer = gst_sample_get_buffer(sample);
	if (!caps || !buffer) {
		return FALSE;
	}

	if (!gst_video_info_from_caps(&info, caps)) {
		fprintf(stderr, "Failed to parse sample caps.\n");
		return FALSE;
	}
	if (GST_VIDEO_INFO_FORMAT(&info) != GST_VIDEO_FORMAT_NV12) {
		fprintf(stderr, "Unsupported sample format %s, expect NV12.\n",
			gst_video_format_to_string(GST_VIDEO_INFO_FORMAT(&info)));
		return FALSE;
	}
	if ((gint)GST_VIDEO_INFO_WIDTH(&info) != ctx->width ||
		(gint)GST_VIDEO_INFO_HEIGHT(&info) != ctx->height) {
		fprintf(stderr, "Unexpected sample size %ux%u, expect %dx%d.\n",
			GST_VIDEO_INFO_WIDTH(&info), GST_VIDEO_INFO_HEIGHT(&info),
			ctx->width, ctx->height);
		return FALSE;
	}

	if (!gst_video_frame_map(&frame, &info, buffer, GST_MAP_READ)) {
		fprintf(stderr, "Failed to map video frame.\n");
		return FALSE;
	}

	slot = ctx->raw_buf_rd_idx;
	base = bridge_raw_slot_addr(ctx, slot);
	memset(base, 0, ctx->single_buf_size);
	bridge_copy_nv12_plane(base, ctx->dst_pitch,
		GST_VIDEO_FRAME_PLANE_DATA(&frame, 0),
		GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 0),
		ctx->width, ctx->height);
	bridge_copy_nv12_plane(base + ((gsize)ctx->dst_pitch * ctx->dst_height), ctx->dst_pitch,
		GST_VIDEO_FRAME_PLANE_DATA(&frame, 1),
		GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 1),
		ctx->width, ctx->height);

	gst_video_frame_unmap(&frame);
	return TRUE;
}

static GstFlowReturn bridge_on_new_sample(GstAppSink *sink, gpointer user_data)
{
	uvc_mjpeg_bridge_t *ctx = (uvc_mjpeg_bridge_t *)user_data;
	GstSample *sample = NULL;
	gboolean ok = FALSE;

	sample = gst_app_sink_pull_sample(sink);
	if (!sample) {
		return GST_FLOW_ERROR;
	}

	pthread_mutex_lock(&ctx->lock);
	ok = bridge_copy_sample_to_raw_buf(ctx, sample);
	if (ok) {
		bridge_fill_pts(ctx, gst_sample_get_buffer(sample));
		ctx->capture_ready = TRUE;
		ctx->frame_seq++;
		pthread_cond_signal(&ctx->cond);
	}
	pthread_mutex_unlock(&ctx->lock);

	gst_sample_unref(sample);
	return ok ? GST_FLOW_OK : GST_FLOW_ERROR;
}

static int bridge_start_capture_pipeline(uvc_mjpeg_bridge_t *ctx)
{
	GError *error = NULL;
	gchar *pipeline_desc = NULL;

	pipeline_desc = g_strdup_printf(
		"v4l2src device=%s do-timestamp=true ! "
		"image/jpeg,width=%d,height=%d,framerate=%d/1 ! "
		"jpegdec ! videoconvert ! "
		"video/x-raw,format=NV12,width=%d,height=%d,framerate=%d/1 ! "
		"appsink name=uvc_sink emit-signals=true sync=false max-buffers=2 drop=true",
		ctx->device,
		ctx->width, ctx->height, ctx->fps,
		ctx->width, ctx->height, ctx->fps);

	fprintf(stdout, "[bridge] capture pipeline: %s\n", pipeline_desc);
	ctx->capture_pipeline = gst_parse_launch(pipeline_desc, &error);
	g_free(pipeline_desc);

	if (!ctx->capture_pipeline) {
		fprintf(stderr, "Failed to create capture pipeline: %s\n",
			error ? error->message : "unknown error");
		if (error) {
			g_error_free(error);
		}
		return -1;
	}

	ctx->app_sink = gst_bin_get_by_name(GST_BIN(ctx->capture_pipeline), "uvc_sink");
	if (!ctx->app_sink) {
		fprintf(stderr, "Failed to get appsink from capture pipeline.\n");
		return -1;
	}

	g_signal_connect(ctx->app_sink, "new-sample", G_CALLBACK(bridge_on_new_sample), ctx);
	if (gst_element_set_state(ctx->capture_pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
		fprintf(stderr, "Failed to start capture pipeline.\n");
		return -1;
	}

	return 0;
}

static int bridge_prepare_raw_encode(uvc_mjpeg_bridge_t *ctx, struct iav_raw_enc_setup *setup)
{
	struct iav_raw_enc_cfg enc_cfg = {0};

	if (!ctx->efr_cfg_ready) {
		enc_cfg.vinc_id = (u32)ctx->vinc_id;
		enc_cfg.total_buf_num = BRIDGE_RAW_BUF_NUM;
		enc_cfg.raw_buf_addr = ctx->buf_mem_phy_addr;
		enc_cfg.raw_pitch = (u32)ctx->dst_pitch;
		enc_cfg.raw_width = (u32)ctx->width;
		enc_cfg.raw_height = (u32)ctx->dst_height;
		if (ioctl(ctx->fd_iav, IAV_IOC_SET_RAW_ENC_CFG, &enc_cfg) < 0) {
			perror("IAV_IOC_SET_RAW_ENC_CFG");
			return -1;
		}
		ctx->efr_cfg_ready = TRUE;
	}

	memset(setup, 0, sizeof(*setup));
	setup->vinc_id = (u32)ctx->vinc_id;
	setup->raw_daddr_buf_idx = ctx->raw_buf_rd_idx;
	setup->raw_hdec_daddr_buf_idx = ctx->raw_buf_rd_idx;
	setup->raw_low_hdec_daddr_buf_idx = ctx->raw_buf_rd_idx;
	setup->frame_pts = 0;
	return 0;
}

static void *bridge_encode_thread(void *arg)
{
	uvc_mjpeg_bridge_t *ctx = (uvc_mjpeg_bridge_t *)arg;
	struct iav_raw_enc_setup setup;
	struct iav_raw_enc_setup current = {0};

	current.vinc_id = (u32)ctx->vinc_id;
	if (ioctl(ctx->fd_iav, IAV_IOC_GET_RAW_ENCODE, &current) == 0) {
		if (current.raw_daddr_buf_idx != IAV_INVALID_RAW_ENC_BUF_ID &&
			current.raw_daddr_buf_idx < BRIDGE_RAW_BUF_NUM) {
			ctx->raw_buf_rd_idx = (current.raw_daddr_buf_idx + 1U) % BRIDGE_RAW_BUF_NUM;
		}
	}

	if (bridge_prepare_raw_encode(ctx, &setup) < 0) {
		ctx->stop = 1;
		return NULL;
	}

	while (!ctx->stop) {
		pthread_mutex_lock(&ctx->lock);
		while (!ctx->stop && (!ctx->capture_ready || ctx->encoded_seq == ctx->frame_seq)) {
			pthread_cond_wait(&ctx->cond, &ctx->lock);
		}
		if (ctx->stop) {
			pthread_mutex_unlock(&ctx->lock);
			break;
		}

		setup.frame_pts = ctx->latest_pts;
		setup.raw_daddr_buf_idx = ctx->raw_buf_rd_idx;
		setup.raw_hdec_daddr_buf_idx = ctx->raw_buf_rd_idx;
		setup.raw_low_hdec_daddr_buf_idx = ctx->raw_buf_rd_idx;
		ctx->encoded_seq = ctx->frame_seq;
		pthread_mutex_unlock(&ctx->lock);

		if (bridge_check_iav_state(ctx->fd_iav) < 0) {
			ctx->stop = 1;
			break;
		}
		if (ioctl(ctx->fd_iav, IAV_IOC_SET_RAW_ENCODE, &setup) < 0) {
			perror("IAV_IOC_SET_RAW_ENCODE");
			ctx->stop = 1;
			break;
		}
		if (ioctl(ctx->fd_iav, IAV_IOC_WAIT_RAW_ENCODE, &setup.vinc_id) < 0) {
			perror("IAV_IOC_WAIT_RAW_ENCODE");
			ctx->stop = 1;
			break;
		}
		pthread_mutex_lock(&ctx->lock);
		ctx->raw_buf_rd_idx = (ctx->raw_buf_rd_idx + 1U) % BRIDGE_RAW_BUF_NUM;
		pthread_mutex_unlock(&ctx->lock);
	}

	return NULL;
}

static void bridge_signal_stop(int signo)
{
	(void)signo;
	g_bridge.stop = 1;
	pthread_cond_broadcast(&g_bridge.cond);
}

static void bridge_print_camera_service_hint(const uvc_mjpeg_bridge_t *ctx)
{
	fprintf(stdout,
		"\n[camera_service hint]\n"
		"This bridge feeds the EFR/raw-encode path on vinc %d.\n"
		"After the board encoder maps that path to stream %d, attach test_camera_service in source-only mode.\n"
		"Recommended runtime parameters:\n"
		"  video_format=mjpeg\n"
		"  video_stream_id=%d\n"
		"  video_width=%d\n"
		"  video_height=%d\n"
		"  video_fps=%d\n"
		"  video_quality=%d\n\n",
		ctx->vinc_id,
		ctx->stream_id,
		ctx->stream_id,
		ctx->width,
		ctx->height,
		ctx->fps,
		ctx->quality);
}

static void bridge_cleanup(uvc_mjpeg_bridge_t *ctx)
{
	ctx->stop = 1;
	pthread_cond_broadcast(&ctx->cond);

	if (ctx->encode_thread) {
		pthread_join(ctx->encode_thread, NULL);
		ctx->encode_thread = 0;
	}

	if (ctx->capture_pipeline) {
		gst_element_set_state(ctx->capture_pipeline, GST_STATE_NULL);
	}
	if (ctx->app_sink) {
		gst_object_unref(ctx->app_sink);
		ctx->app_sink = NULL;
	}
	if (ctx->capture_pipeline) {
		gst_object_unref(ctx->capture_pipeline);
		ctx->capture_pipeline = NULL;
	}

	if (ctx->buf_mem && ctx->total_buf_size) {
		munmap(ctx->buf_mem, ctx->total_buf_size);
		ctx->buf_mem = NULL;
		ctx->total_buf_size = 0;
	}
	if (ctx->anon_part_id >= 0 && ctx->fd_iav >= 0) {
		struct iav_alloc_mem_part alloc_mem_part = {0};
		alloc_mem_part.pid = ctx->anon_part_id;
		ioctl(ctx->fd_iav, IAV_IOC_FREE_MEM_PART, &alloc_mem_part);
		ctx->anon_part_id = -1;
	}

	if (ctx->fd_iav >= 0) {
		close(ctx->fd_iav);
		ctx->fd_iav = -1;
	}

	pthread_mutex_destroy(&ctx->lock);
	pthread_cond_destroy(&ctx->cond);
}

int main(int argc, char **argv)
{
	uvc_mjpeg_bridge_t *ctx = &g_bridge;

	if (bridge_init_defaults(ctx) < 0) {
		return 1;
	}
	if (bridge_parse_args(ctx, argc, argv) < 0) {
		bridge_cleanup(ctx);
		return 1;
	}

	signal(SIGINT, bridge_signal_stop);
	signal(SIGTERM, bridge_signal_stop);
	signal(SIGQUIT, bridge_signal_stop);

	if ((ctx->fd_iav = open("/dev/iav", O_RDWR, 0)) < 0) {
		perror("/dev/iav");
		bridge_cleanup(ctx);
		return 1;
	}
	if (bridge_check_iav_state(ctx->fd_iav) < 0) {
		bridge_cleanup(ctx);
		return 1;
	}
	if (bridge_alloc_raw_ring(ctx) < 0) {
		bridge_cleanup(ctx);
		return 1;
	}

	gst_init(&argc, &argv);
	if (bridge_start_capture_pipeline(ctx) < 0) {
		bridge_cleanup(ctx);
		return 1;
	}
	if (pthread_create(&ctx->encode_thread, NULL, bridge_encode_thread, ctx) != 0) {
		perror("pthread_create");
		bridge_cleanup(ctx);
		return 1;
	}

	fprintf(stdout,
		"[bridge] started: profile=%s, device=%s, %dx%d@%d, vinc_id=%d, stream_id=%d, quality=%d, pitch=%d, aligned_height=%d\n",
		ctx->profile, ctx->device, ctx->width, ctx->height, ctx->fps,
		ctx->vinc_id, ctx->stream_id, ctx->quality, ctx->dst_pitch, ctx->dst_height);
	bridge_print_profile_notes(ctx);
	bridge_print_camera_service_hint(ctx);

	while (!ctx->stop) {
		GstBus *bus = gst_element_get_bus(ctx->capture_pipeline);
		GstMessage *msg = gst_bus_timed_pop_filtered(
			bus,
			100 * GST_MSECOND,
			GST_MESSAGE_ERROR | GST_MESSAGE_EOS);
		if (msg) {
			if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR) {
				GError *err = NULL;
				gchar *dbg = NULL;
				gst_message_parse_error(msg, &err, &dbg);
				fprintf(stderr, "capture pipeline error: %s\n", err ? err->message : "unknown");
				g_free(dbg);
				if (err) {
					g_error_free(err);
				}
				ctx->stop = 1;
			} else if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_EOS) {
				fprintf(stderr, "capture pipeline eos.\n");
				ctx->stop = 1;
			}
			gst_message_unref(msg);
		}
		gst_object_unref(bus);
	}

	bridge_cleanup(ctx);
	return 0;
}
