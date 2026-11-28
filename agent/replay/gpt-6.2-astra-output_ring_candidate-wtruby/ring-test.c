#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include "context.c"
#include "decode.c"

static unsigned int grant = 1, kernel_index = 7, queries, maps, unmaps, closes;
static int fail_request, dq_index = -1;
static char mapping;
static const struct v4l2r_codec test_codec = { .name = "test" };

void v4l2r_log(const char *fmt, ...) { (void)fmt; }
void v4l2r_trace(const char *fmt, ...) { (void)fmt; }
void v4l2r_trace_dmabuf(const char *op, VASurfaceID s, int i, unsigned int p,
                        int fd, uint32_t size) { (void)op; (void)s; (void)i; (void)p; (void)fd; (void)size; }

void v4l2r_convert_kick(struct v4l2r_context *ctx, int i) { (void)ctx; (void)i; assert(0); }
int __wrap_ioctl(int fd, unsigned long op, ...)
{
    (void)fd;
    va_list args;
    va_start(args, op);
    void *arg = va_arg(args, void *);
    va_end(args);
    if (op == VIDIOC_CREATE_BUFS) {
        struct v4l2_create_buffers *b = arg;
        assert(b->count == 1 && b->memory == V4L2_MEMORY_MMAP);
        b->count = grant;
        b->index = kernel_index;
    } else if (op == VIDIOC_QUERYBUF) {
        struct v4l2_buffer *b = arg;
        queries++;
        assert(b->index == kernel_index);
        b->m.planes[0].length = 2 * 1024 * 1024;
    } else if (op == MEDIA_IOC_REQUEST_ALLOC) {
        if (fail_request) { errno = EMFILE; return -1; }
        *(int *)arg = 123;
    } else if (op == VIDIOC_DQBUF) {
        if (dq_index < 0) { errno = EAGAIN; return -1; }
        ((struct v4l2_buffer *)arg)->index = dq_index;
        dq_index = -1;
    } else {
        assert(op == VIDIOC_QBUF);
    }
    return 0;
}
void *__wrap_mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
    assert(!addr && len == 2 * 1024 * 1024);
    (void)prot; (void)flags; (void)fd; (void)off;
    maps++;
    return &mapping;
}
int __wrap_munmap(void *addr, size_t len)
{
    assert(addr == &mapping && len == 2 * 1024 * 1024);
    unmaps++;
    return 0;
}
int __wrap_close(int fd) { assert(fd == 123); closes++; return 0; }

int main(void)
{
    const char *invalid[] = { NULL, "", "1", "5", "0", "02", "+2", " 3", "4 ", "2x", "2\n", "9999999999999" };
    for (size_t i = 0; i < sizeof(invalid)/sizeof(invalid[0]); ++i)
        assert(requested_output_buffers(invalid[i]) == 4);
    assert(requested_output_buffers("2") == 2);
    assert(requested_output_buffers("3") == 3);
    assert(requested_output_buffers("4") == 4);

    struct v4l2r_context ctx = { .mutex = PTHREAD_MUTEX_INITIALIZER, .codec = &test_codec };
    ctx.output_format.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    struct v4l2r_output_buffer slot = { .request_fd = -1 };
    grant = 0;
    assert(output_buffer_setup(&ctx, &slot, 0) == -ENOSPC && queries == 0);
    grant = 1; kernel_index = 32;
    assert(output_buffer_setup(&ctx, &slot, 0) == -ENOSPC && queries == 0);
    kernel_index = 7; fail_request = 1;
    assert(output_buffer_setup(&ctx, &slot, 0) == -EMFILE);
    output_buffer_cleanup(&ctx, &slot);
    assert(maps == 1 && unmaps == 1 && closes == 0);
    fail_request = 0; grant = 3;
    assert(output_buffer_setup(&ctx, &slot, 0) == 3 && slot.index == 7);
    output_buffer_cleanup(&ctx, &slot);
    output_buffer_cleanup(&ctx, &slot);
    assert(maps == 2 && unmaps == 2 && closes == 1);

    for (unsigned n = 2; n <= 4; ++n) {
        ctx.nb_outputs = n;
        ctx.next_output = 0;
        for (unsigned i = 0; i < n * 4; ++i)
            assert(next_output(&ctx) == &ctx.output[i % n]);
    }
    ctx.report_output_ring = true;
    struct v4l2_buffer b = { .index = 7, .type = ctx.output_format.type, .memory = V4L2_MEMORY_MMAP };
    assert(queue_buffer(&ctx, &b) == 0);
    assert(ctx.output_high_water == 1 && ctx.queued_output == (1u << 7));
    b.index = 13; assert(queue_buffer(&ctx, &b) == 0);
    assert(ctx.output_high_water == 2 && ctx.queued_output == ((1u << 7) | (1u << 13)));
    ctx.nb_outputs = 2; ctx.next_output = 0; ctx.output[0].index = 7; dq_index = 7;
    assert(next_output(&ctx) == &ctx.output[0]);
    assert(ctx.queued_output == (1u << 13) && ctx.output_high_water == 2);
    ctx.report_output_ring = false; ctx.output_high_water = 0;
    b.index = 7; assert(queue_buffer(&ctx, &b) == 0 && ctx.output_high_water == 0);
    puts("PASS strict selector, zero/over-grants, mask bound, post-mmap failure, idempotent teardown, all ring depths, sparse indices and queue peaks");
    return 0;
}
