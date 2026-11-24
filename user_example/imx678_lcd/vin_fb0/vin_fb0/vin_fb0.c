/*
 * Capture an Ambarella IAV canvas (VIN preview) and display it on fbdev.
 *
 * The sensor and IAV preview pipeline must already be configured by the board
 * startup scripts. This application only consumes an enabled canvas.
 */

#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <linux/fb.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include <iav_ioctl.h>

struct options {
    const char *iav_device;
    const char *fb_device;
    unsigned int canvas_id;
    unsigned int max_fps;
    int stretch;
    int verbose;
};

struct gdma_buffer {
    uint8_t *addr;
    size_t size;
    unsigned int stride;
    unsigned int height;
    int partition_id;
};

struct framebuffer {
    int fd;
    uint8_t *addr;
    size_t map_size;
    struct fb_fix_screeninfo fix;
    struct fb_var_screeninfo var;
};

static volatile sig_atomic_t g_stop;

static void on_signal(int signo)
{
    (void)signo;
    g_stop = 1;
}

static int install_signal_handlers(void)
{
    struct sigaction action;

    memset(&action, 0, sizeof(action));
    action.sa_handler = on_signal;
    sigemptyset(&action.sa_mask);
    return sigaction(SIGINT, &action, NULL) < 0 ||
        sigaction(SIGTERM, &action, NULL) < 0 ? -1 : 0;
}

static void usage(const char *program)
{
    fprintf(stderr,
        "Usage: %s [options]\n"
        "  -c, --canvas ID       IAV canvas ID (default: 0)\n"
        "  -f, --fb DEVICE       framebuffer device (default: /dev/fb0)\n"
        "  -i, --iav DEVICE      IAV device (default: /dev/iav)\n"
        "  -r, --max-fps FPS     limit display frame rate; 0 is unlimited\n"
        "  -s, --stretch         fill the LCD without preserving aspect ratio\n"
        "  -v, --verbose         print frame information once per second\n"
        "  -h, --help            show this help\n",
        program);
}

static int parse_u32(const char *text, unsigned int *value)
{
    char *end = NULL;
    unsigned long parsed;

    errno = 0;
    parsed = strtoul(text, &end, 0);
    if (errno || !text[0] || !end || *end != '\0' || parsed > UINT32_MAX) {
        return -1;
    }
    *value = (unsigned int)parsed;
    return 0;
}

static int parse_options(int argc, char **argv, struct options *options)
{
    static const struct option long_options[] = {
        {"canvas", required_argument, NULL, 'c'},
        {"fb", required_argument, NULL, 'f'},
        {"iav", required_argument, NULL, 'i'},
        {"max-fps", required_argument, NULL, 'r'},
        {"stretch", no_argument, NULL, 's'},
        {"verbose", no_argument, NULL, 'v'},
        {"help", no_argument, NULL, 'h'},
        {NULL, 0, NULL, 0},
    };
    int option;

    memset(options, 0, sizeof(*options));
    options->iav_device = "/dev/iav";
    options->fb_device = "/dev/fb0";

    while ((option = getopt_long(argc, argv, "c:f:i:r:svh", long_options, NULL)) != -1) {
        switch (option) {
        case 'c':
            if (parse_u32(optarg, &options->canvas_id) < 0 || options->canvas_id > 255) {
                fprintf(stderr, "Invalid canvas ID: %s\n", optarg);
                return -1;
            }
            break;
        case 'f':
            options->fb_device = optarg;
            break;
        case 'i':
            options->iav_device = optarg;
            break;
        case 'r':
            if (parse_u32(optarg, &options->max_fps) < 0 || options->max_fps > 1000) {
                fprintf(stderr, "Invalid frame rate: %s\n", optarg);
                return -1;
            }
            break;
        case 's':
            options->stretch = 1;
            break;
        case 'v':
            options->verbose = 1;
            break;
        case 'h':
            usage(argv[0]);
            exit(EXIT_SUCCESS);
        default:
            usage(argv[0]);
            return -1;
        }
    }
    return 0;
}

static int open_framebuffer(const char *device, struct framebuffer *fb)
{
    memset(fb, 0, sizeof(*fb));
    fb->fd = -1;

    fb->fd = open(device, O_RDWR | O_CLOEXEC);
    if (fb->fd < 0) {
        fprintf(stderr, "open %s: %s\n", device, strerror(errno));
        return -1;
    }
    if (ioctl(fb->fd, FBIOGET_FSCREENINFO, &fb->fix) < 0 ||
        ioctl(fb->fd, FBIOGET_VSCREENINFO, &fb->var) < 0) {
        fprintf(stderr, "query %s: %s\n", device, strerror(errno));
        close(fb->fd);
        fb->fd = -1;
        return -1;
    }
    if (fb->fix.type != FB_TYPE_PACKED_PIXELS ||
        (fb->var.bits_per_pixel != 16 && fb->var.bits_per_pixel != 24 &&
         fb->var.bits_per_pixel != 32)) {
        fprintf(stderr, "%s: unsupported fbdev type=%u, bpp=%u\n",
            device, fb->fix.type, fb->var.bits_per_pixel);
        close(fb->fd);
        fb->fd = -1;
        return -1;
    }

    fb->map_size = fb->fix.smem_len;
    fb->addr = mmap(NULL, fb->map_size, PROT_READ | PROT_WRITE, MAP_SHARED, fb->fd, 0);
    if (fb->addr == MAP_FAILED) {
        fprintf(stderr, "mmap %s: %s\n", device, strerror(errno));
        fb->addr = NULL;
        close(fb->fd);
        fb->fd = -1;
        return -1;
    }

    memset(fb->addr, 0, fb->map_size);
    fprintf(stderr, "fb: %ux%u virtual=%ux%u bpp=%u stride=%u\n",
        fb->var.xres, fb->var.yres, fb->var.xres_virtual, fb->var.yres_virtual,
        fb->var.bits_per_pixel, fb->fix.line_length);
    return 0;
}

static void close_framebuffer(struct framebuffer *fb)
{
    if (fb->addr) {
        munmap(fb->addr, fb->map_size);
        fb->addr = NULL;
    }
    if (fb->fd >= 0) {
        close(fb->fd);
        fb->fd = -1;
    }
}

static int allocate_gdma_buffer(int iav_fd, unsigned int width,
    unsigned int height, struct gdma_buffer *buffer)
{
    struct iav_alloc_mem_part allocation;

    memset(buffer, 0, sizeof(*buffer));
    buffer->partition_id = -1;
    buffer->stride = (width + 127U) & ~127U;
    buffer->height = height;
    buffer->size = (size_t)buffer->stride * height * 3U / 2U;

    memset(&allocation, 0, sizeof(allocation));
    allocation.length = buffer->size;
    allocation.enable_cache = 1;
    allocation.from_private = 1;
    if (ioctl(iav_fd, IAV_IOC_ALLOC_ANON_MEM_PART, &allocation) < 0) {
        fprintf(stderr, "IAV_IOC_ALLOC_ANON_MEM_PART: %s\n", strerror(errno));
        return -1;
    }

    buffer->partition_id = (int)allocation.pid;
    buffer->size = allocation.length;
    buffer->addr = mmap(NULL, buffer->size, PROT_READ | PROT_WRITE,
        MAP_SHARED, iav_fd, allocation.offset);
    if (buffer->addr == MAP_FAILED) {
        struct iav_free_mem_part free_part = { .pid = allocation.pid };
        fprintf(stderr, "mmap GDMA buffer: %s\n", strerror(errno));
        buffer->addr = NULL;
        ioctl(iav_fd, IAV_IOC_FREE_MEM_PART, &free_part);
        buffer->partition_id = -1;
        return -1;
    }
    return 0;
}

static void release_gdma_buffer(int iav_fd, struct gdma_buffer *buffer)
{
    if (buffer->addr) {
        munmap(buffer->addr, buffer->size);
        buffer->addr = NULL;
    }
    if (buffer->partition_id >= 0) {
        struct iav_free_mem_part free_part = { .pid = (u32)buffer->partition_id };
        if (ioctl(iav_fd, IAV_IOC_FREE_MEM_PART, &free_part) < 0) {
            fprintf(stderr, "IAV_IOC_FREE_MEM_PART: %s\n", strerror(errno));
        }
        buffer->partition_id = -1;
    }
}

static int gdma_copy_plane(int iav_fd, unsigned long source_offset,
    unsigned long destination_offset, unsigned int width, unsigned int height,
    unsigned int source_pitch, const struct gdma_buffer *destination)
{
    struct iav_gdma_copy copy;
    unsigned int x;

    if (source_pitch > UINT16_MAX ||
        destination->stride > UINT16_MAX) {
        fprintf(stderr, "frame is too wide for IAV GDMA\n");
        return -1;
    }

    for (x = 0; x < width; x += IAV_GDMA_MAX_WIDTH) {
        unsigned int chunk = width - x;

        if (chunk > IAV_GDMA_MAX_WIDTH) {
            chunk = IAV_GDMA_MAX_WIDTH;
        }
        memset(&copy, 0, sizeof(copy));
        copy.src_offset = source_offset + x;
        copy.dst_offset = destination_offset + x;
        copy.src_pitch = (u16)source_pitch;
        copy.dst_pitch = (u16)destination->stride;
        copy.src_skip_cache_sync = 1;
        copy.width = (u16)chunk;
        copy.height = height;
        copy.src_mmap_type = IAV_PART_DSP;
        copy.dst_mmap_type = (u32)destination->partition_id;
        if (ioctl(iav_fd, IAV_IOC_GDMA_COPY, &copy) < 0) {
            fprintf(stderr, "IAV_IOC_GDMA_COPY: %s\n", strerror(errno));
            return -1;
        }
    }
    return 0;
}

static int copy_canvas_nv12(int iav_fd, const struct iav_yuv_cap *source,
    const struct gdma_buffer *destination)
{
    if (gdma_copy_plane(iav_fd, source->y_addr_offset, 0,
            source->width, source->height, source->pitch, destination) < 0) {
        return -1;
    }
    return gdma_copy_plane(iav_fd, source->uv_addr_offset,
        (unsigned long)destination->stride * source->height,
        source->width, source->height / 2U, source->pitch, destination);
}

static uint32_t scale_channel(uint8_t value, const struct fb_bitfield *field)
{
    uint32_t maximum;

    if (!field->length) {
        return 0;
    }
    maximum = field->length >= 32 ? UINT32_MAX : ((1U << field->length) - 1U);
    return (((uint32_t)value * maximum + 127U) / 255U) << field->offset;
}

static uint32_t make_pixel(const struct framebuffer *fb, uint8_t red,
    uint8_t green, uint8_t blue)
{
    uint32_t pixel = scale_channel(red, &fb->var.red) |
        scale_channel(green, &fb->var.green) |
        scale_channel(blue, &fb->var.blue);

    if (fb->var.transp.length) {
        uint32_t alpha = fb->var.transp.length >= 32 ? UINT32_MAX :
            ((1U << fb->var.transp.length) - 1U);
        pixel |= alpha << fb->var.transp.offset;
    }
    return pixel;
}

static void store_pixel(uint8_t *address, uint32_t pixel, unsigned int bytes)
{
    address[0] = (uint8_t)pixel;
    address[1] = (uint8_t)(pixel >> 8);
    if (bytes >= 3) {
        address[2] = (uint8_t)(pixel >> 16);
    }
    if (bytes == 4) {
        address[3] = (uint8_t)(pixel >> 24);
    }
}

static uint8_t clamp_u8(int value)
{
    if (value < 0) {
        return 0;
    }
    if (value > 255) {
        return 255;
    }
    return (uint8_t)value;
}

static void draw_nv12(const struct gdma_buffer *source, unsigned int source_width,
    unsigned int source_height, struct framebuffer *fb, int stretch)
{
    const uint8_t *y_plane = source->addr;
    const uint8_t *uv_plane = source->addr + (size_t)source->stride * source_height;
    unsigned int fb_width = fb->var.xres;
    unsigned int fb_height = fb->var.yres;
    unsigned int output_width = fb_width;
    unsigned int output_height = fb_height;
    unsigned int offset_x = 0;
    unsigned int offset_y = 0;
    unsigned int bytes_per_pixel = fb->var.bits_per_pixel / 8U;
    unsigned int dy;

    if (!stretch) {
        if ((uint64_t)fb_width * source_height <= (uint64_t)fb_height * source_width) {
            output_height = (unsigned int)((uint64_t)fb_width * source_height / source_width);
        } else {
            output_width = (unsigned int)((uint64_t)fb_height * source_width / source_height);
        }
        offset_x = (fb_width - output_width) / 2U;
        offset_y = (fb_height - output_height) / 2U;
    }

    for (dy = 0; dy < output_height; ++dy) {
        unsigned int sy = (unsigned int)((uint64_t)dy * source_height / output_height);
        const uint8_t *y_row = y_plane + (size_t)sy * source->stride;
        const uint8_t *uv_row = uv_plane + (size_t)(sy / 2U) * source->stride;
        uint8_t *destination = fb->addr +
            (size_t)(dy + offset_y + fb->var.yoffset) * fb->fix.line_length +
            (size_t)(offset_x + fb->var.xoffset) * bytes_per_pixel;
        unsigned int dx;

        for (dx = 0; dx < output_width; ++dx) {
            unsigned int sx = (unsigned int)((uint64_t)dx * source_width / output_width);
            int y = (int)y_row[sx] - 16;
            int u = (int)uv_row[sx & ~1U] - 128;
            int v = (int)uv_row[(sx & ~1U) + 1U] - 128;
            int c = y > 0 ? 298 * y : 0;
            uint8_t red = clamp_u8((c + 409 * v + 128) >> 8);
            uint8_t green = clamp_u8((c - 100 * u - 208 * v + 128) >> 8);
            uint8_t blue = clamp_u8((c + 516 * u + 128) >> 8);
            uint32_t pixel = make_pixel(fb, red, green, blue);

            store_pixel(destination + (size_t)dx * bytes_per_pixel,
                pixel, bytes_per_pixel);
        }
    }
}

static void limit_frame_rate(unsigned int max_fps, struct timespec *next)
{
    struct timespec now;
    uint64_t interval;

    if (!max_fps) {
        return;
    }
    interval = 1000000000ULL / max_fps;
    next->tv_nsec += (long)interval;
    next->tv_sec += next->tv_nsec / 1000000000L;
    next->tv_nsec %= 1000000000L;

    clock_gettime(CLOCK_MONOTONIC, &now);
    if (now.tv_sec < next->tv_sec ||
        (now.tv_sec == next->tv_sec && now.tv_nsec < next->tv_nsec)) {
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, next, NULL);
    } else {
        *next = now;
    }
}

int main(int argc, char **argv)
{
    struct options options;
    struct framebuffer fb;
    struct gdma_buffer gdma;
    struct timespec next_frame;
    struct timespec stats_start;
    unsigned int allocated_width = 0;
    unsigned int allocated_height = 0;
    unsigned int frame_count = 0;
    int iav_fd = -1;
    int status = EXIT_FAILURE;

    memset(&fb, 0, sizeof(fb));
    memset(&gdma, 0, sizeof(gdma));
    fb.fd = -1;
    gdma.partition_id = -1;

    if (parse_options(argc, argv, &options) < 0) {
        return EXIT_FAILURE;
    }

    if (install_signal_handlers() < 0) {
        fprintf(stderr, "install signal handlers: %s\n", strerror(errno));
        goto done;
    }

    iav_fd = open(options.iav_device, O_RDWR | O_CLOEXEC);
    if (iav_fd < 0) {
        fprintf(stderr, "open %s: %s\n", options.iav_device, strerror(errno));
        goto done;
    }
    if (open_framebuffer(options.fb_device, &fb) < 0) {
        goto done;
    }

    clock_gettime(CLOCK_MONOTONIC, &next_frame);
    stats_start = next_frame;
    fprintf(stderr, "Capturing canvas %u; press Ctrl-C to stop.\n", options.canvas_id);

    while (!g_stop) {
        struct iav_querydesc query;
        struct iav_canvasdesc *canvas;
        struct timespec now;

        memset(&query, 0, sizeof(query));
        query.qid = IAV_DESC_CANVAS;
        canvas = &query.arg.canvas;
        canvas->canvas_id = options.canvas_id;
        canvas->discard_cached_items = 1;
        canvas->skip_cache_sync = 1;
        canvas->is_dsp_hw_pts = 1;

        if (ioctl(iav_fd, IAV_IOC_QUERY_DESC, &query) < 0) {
            if (errno == EINTR && g_stop) {
                break;
            }
            fprintf(stderr, "IAV_IOC_QUERY_DESC(canvas %u): %s\n",
                options.canvas_id, strerror(errno));
            goto done;
        }
        if (!canvas->yuv.y_addr_offset || !canvas->yuv.uv_addr_offset ||
            !canvas->yuv.width || !canvas->yuv.height || !canvas->yuv.pitch ||
            (canvas->yuv.width & 1U) || (canvas->yuv.height & 1U)) {
            fprintf(stderr, "canvas %u returned an invalid YUV frame\n", options.canvas_id);
            goto done;
        }
        if (canvas->yuv.format != IAV_YUV_FORMAT_YUV420) {
            fprintf(stderr, "canvas %u YUV format %u is not NV12/YUV420\n",
                options.canvas_id, canvas->yuv.format);
            goto done;
        }

        if (canvas->yuv.width != allocated_width ||
            canvas->yuv.height != allocated_height) {
            release_gdma_buffer(iav_fd, &gdma);
            if (allocate_gdma_buffer(iav_fd, canvas->yuv.width,
                    canvas->yuv.height, &gdma) < 0) {
                goto done;
            }
            allocated_width = canvas->yuv.width;
            allocated_height = canvas->yuv.height;
            fprintf(stderr, "canvas: %ux%u pitch=%u format=NV12\n",
                canvas->yuv.width, canvas->yuv.height, canvas->yuv.pitch);
        }

        if (copy_canvas_nv12(iav_fd, &canvas->yuv, &gdma) < 0) {
            goto done;
        }
        draw_nv12(&gdma, canvas->yuv.width, canvas->yuv.height,
            &fb, options.stretch);
        ++frame_count;

        if (options.verbose) {
            clock_gettime(CLOCK_MONOTONIC, &now);
            if (now.tv_sec > stats_start.tv_sec) {
                double elapsed = (double)(now.tv_sec - stats_start.tv_sec) +
                    (double)(now.tv_nsec - stats_start.tv_nsec) / 1000000000.0;
                fprintf(stderr, "seq=%u display=%.1f fps\n",
                    canvas->yuv.seq_num, frame_count / elapsed);
                frame_count = 0;
                stats_start = now;
            }
        }
        limit_frame_rate(options.max_fps, &next_frame);
    }

    status = EXIT_SUCCESS;

done:
    release_gdma_buffer(iav_fd, &gdma);
    close_framebuffer(&fb);
    if (iav_fd >= 0) {
        close(iav_fd);
    }
    return status;
}
