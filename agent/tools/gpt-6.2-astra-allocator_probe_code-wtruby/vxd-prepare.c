/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <linux/udmabuf.h>
#include <linux/videodev2.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define AREA (32UL * 1024 * 1024)
#define PAGE 16384UL
#define MEMNAME "a10-vxd-prepare"
static volatile sig_atomic_t stopped;
static const char *phase = "startup";
static long long start_ms, phase_ms;

static long long now_ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static void stop(int sig) { stopped = sig; }

static void bus_error(int sig)
{
	const char msg[] = "result=failed stage=memory_access signal=SIGBUS cleanup=process_exit\n";
	(void)write(STDERR_FILENO, msg, sizeof(msg) - 1);
	_exit(128 + sig);
}

static int fail(int err) { errno = err; return -1; }

static int begin(const char *name)
{
	long long t = now_ms();
	phase = name;
	phase_ms = t;
	printf("begin=%s elapsed_ms=%lld\n", name, t - start_ms);
	return stopped ? fail(EINTR) : 0;
}

static void finish(void)
{
	printf("end=%s duration_ms=%lld\n", phase, now_ms() - phase_ms);
}

/* Pass a syscall result (or a function that sets errno). No operation is retried. */
#define STEP(name, operation) do { \
	if (begin(name) < 0 || (operation) < 0) goto failed; \
	finish(); \
} while (0)

static int geometry(void)
{
	FILE *f = fopen("/sys/kernel/mm/transparent_hugepage/hpage_pmd_size", "re");
	unsigned long pmd = 0;
	long page = sysconf(_SC_PAGESIZE);
	if (!f) return -1;
	int ok = fscanf(f, "%lu", &pmd);
	fclose(f);
	printf("uid=%u euid=%u page_bytes=%ld pmd_bytes=%lu memfd_bytes=%lu\n",
	       (unsigned)getuid(), (unsigned)geteuid(), page, pmd, AREA);
	return ok == 1 && page == (long)PAGE && pmd == AREA ? 0 : fail(ENOTSUP);
}

static int query_vxd(int fd)
{
	struct v4l2_capability c = {0};
	if (ioctl(fd, VIDIOC_QUERYCAP, &c) < 0) return -1;
	uint32_t caps = c.capabilities & V4L2_CAP_DEVICE_CAPS ? c.device_caps : c.capabilities;
	printf("driver=%.16s card=%.32s bus=%.32s caps=0x%x\n", c.driver, c.card, c.bus_info, caps);
	uint32_t required = V4L2_CAP_VIDEO_M2M_MPLANE | V4L2_CAP_STREAMING;
	return !strncmp((const char *)c.driver, "apple-vxd", sizeof(c.driver)) &&
	       (caps & required) == required ? 0 : fail(ENODEV);
}

static int set_format(int fd, struct v4l2_format *fmt, uint32_t type, uint32_t fourcc)
{
	struct v4l2_pix_format_mplane *p = &fmt->fmt.pix_mp;
	fmt->type = type;
	p->width = 1920;
	p->height = 1080;
	p->field = V4L2_FIELD_NONE;
	p->pixelformat = fourcc;
	if (ioctl(fd, VIDIOC_S_FMT, fmt) < 0) return -1;
	printf("type=%u fourcc=0x%x width=%u height=%u planes=%u stride=%u sizeimage=%u\n",
	       fmt->type, p->pixelformat, p->width, p->height, p->num_planes,
	       p->plane_fmt[0].bytesperline, p->plane_fmt[0].sizeimage);
	if (fmt->type != type || p->pixelformat != fourcc || p->num_planes != 1 ||
	    p->width != 1920 || p->height < 1080 || p->height > 1088 ||
	    p->plane_fmt[0].sizeimage == 0)
		return fail(EPROTO);
	if (fourcc == V4L2_PIX_FMT_NV12) {
		uint64_t stride = p->plane_fmt[0].bytesperline;
		uint64_t minimum = stride * p->height * 3 / 2;
		if (stride < p->width || (p->height & 1) ||
		    minimum > p->plane_fmt[0].sizeimage || p->plane_fmt[0].sizeimage > AREA)
			return fail(EPROTO);
	}
	return 0;
}

static int touch_pages(volatile unsigned char *p, bool populate)
{
	/* Reads after collapse refault the mapping before collecting smaps. */
	for (size_t i = 0; i < AREA; i += PAGE) {
		if (stopped) return fail(EINTR);
		if (populate) p[i] = 0x41;
		else if (p[i] != 0x41) return fail(EIO);
	}
	return 0;
}

/* Match both boundaries, backing inode, file offset and unique object name.
 * Ignore all smaps statistics outside this single VMA. */
static int verify_pmd(void *address, ino_t inode)
{
	FILE *f = fopen("/proc/self/smaps", "re");
	if (!f) return -1;
	char line[1024];
	bool match = false;
	unsigned long kb = 0, base = (uintptr_t)address;
	int error = ENODATA;
	while (fgets(line, sizeof(line), f)) {
		unsigned long lo, hi, off, ino;
		char perm[5];
		if (sscanf(line, "%lx-%lx %4s %lx %*s %lu", &lo, &hi, perm, &off, &ino) == 5) {
			match = lo == base && hi == base + AREA && off == 0 && ino == inode &&
				!strcmp(perm, "rw-s") && strstr(line, "/memfd:" MEMNAME " (deleted)") != NULL;
		} else if (match && sscanf(line, "ShmemPmdMapped: %lu kB", &kb) == 1) {
			printf("vma_start=%p vma_end=%p shmem_pmd_kib=%lu expected_kib=%lu\n",
			       address, (void *)(base + AREA), kb, AREA / 1024);
			error = kb == AREA / 1024 ? 0 : ENODATA;
			break;
		}
	}
	if (ferror(f)) error = errno ? errno : EIO;
	fclose(f);
	return error ? fail(error) : 0;
}

static void check_cleanup(const char *name, int rc, int *result)
{
	if (rc < 0) {
		printf("cleanup_failure=%s errno=%d\n", name, errno);
		*result = 1;
	}
}

static const char *error_class(int err)
{
	if (stopped) return "signal";
	if (err == EPERM || err == EACCES) return "permission";
	if (err == ENOTTY || err == EOPNOTSUPP || err == ENOSYS) return "unsupported";
	if (err == ENOMEM || err == ENOSPC || err == EAGAIN || err == EBUSY) return "resource_or_busy";
	if (err == EFAULT && !strcmp(phase, "prepare_capture")) return "dma_import_fault_check_kernel_log";
	if (err == ENODATA) return "full_shmem_pmd_unverified";
	if (err == EINVAL || err == EPROTO) return "invalid_or_unsupported_for_stage";
	return "operating_system";
}

int main(int argc, char **argv)
{
	if (argc == 1 || (argc == 2 && !strcmp(argv[1], "--help"))) {
		puts("Usage: vxd-prepare --prepare-once\nDefault: help only. Requires tablet uid 1000 and 16 KiB pages. One 32 MiB collapse and one capture PREPARE at most.");
		return 0;
	}
	if (argc != 2 || strcmp(argv[1], "--prepare-once")) return 2;

	int vxd = -1, udma = -1, mem = -1, image = -1, result = 1;
	void *reserve = MAP_FAILED, *map = MAP_FAILED;
	bool slots = false;
	struct stat st;
	struct v4l2_format output = {0}, capture = {0};
	struct v4l2_requestbuffers req = {.memory = V4L2_MEMORY_DMABUF, .count = 1};
	struct v4l2_plane plane = {0};
	struct v4l2_buffer buf = {.memory = V4L2_MEMORY_DMABUF, .m.planes = &plane};
	struct sigaction sa = {.sa_handler = stop};
	struct udmabuf_create create = {.flags = UDMABUF_FLAGS_CLOEXEC};
	setvbuf(stdout, NULL, _IOLBF, 0);
	start_ms = now_ms();
	sigemptyset(&sa.sa_mask);
	STEP("signals", sigaction(SIGTERM, &sa, NULL) || sigaction(SIGINT, &sa, NULL) ||
	     sigaction(SIGHUP, &sa, NULL) || sigaction(SIGALRM, &sa, NULL) ? -1 : 0);
	sa.sa_handler = bus_error;
	STEP("bus_signal", sigaction(SIGBUS, &sa, NULL));
	alarm(40);
	STEP("normal_user", getuid() == 1000 && geteuid() == 1000 ? 0 : fail(EPERM));
	STEP("geometry", geometry());
	STEP("open_video", (vxd = open("/dev/video0", O_RDWR | O_CLOEXEC | O_NONBLOCK)));
	STEP("querycap", query_vxd(vxd));
	STEP("output_format", set_format(vxd, &output, V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, V4L2_PIX_FMT_HEVC_SLICE));
	STEP("capture_format", set_format(vxd, &capture, V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, V4L2_PIX_FMT_NV12));
	STEP("open_udmabuf", (udma = open("/dev/udmabuf", O_RDWR | O_CLOEXEC)));
	req.type = capture.type;
	plane.length = capture.fmt.pix_mp.plane_fmt[0].sizeimage;
	create.size = ((uint64_t)plane.length + PAGE - 1) & ~(uint64_t)(PAGE - 1);
	printf("export_offset=0 export_bytes=%" PRIu64 " image_bytes=%u\n", (uint64_t)create.size, plane.length);

	STEP("create_memfd", (mem = memfd_create(MEMNAME, MFD_ALLOW_SEALING | MFD_CLOEXEC)));
	STEP("truncate", ftruncate(mem, AREA));
	STEP("stat_memfd", fstat(mem, &st));
	STEP("reserve", (reserve = mmap(NULL, AREA * 2, PROT_NONE,
	                               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0)) == MAP_FAILED ? -1 : 0);
	/* One thread. MAP_FIXED replaces only a subrange of our live reservation. */
	uintptr_t address = ((uintptr_t)reserve + AREA - 1) & ~(uintptr_t)(AREA - 1);
	STEP("map_shared", (map = mmap((void *)address, AREA, PROT_READ | PROT_WRITE,
	                              MAP_FIXED | MAP_SHARED, mem, 0)) == MAP_FAILED ? -1 : 0);
	printf("file_offset=0 vma_start=%p vma_end=%p aligned=%d\n", map, (void *)(address + AREA), address % AREA == 0);
	STEP("populate", touch_pages(map, true));
	STEP("collapse", madvise(map, AREA, MADV_COLLAPSE));
	STEP("refault", touch_pages(map, false));
	STEP("verify_pmd", verify_pmd(map, st.st_ino));
	STEP("seal", fcntl(mem, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW));
	create.memfd = (uint32_t)mem;
	STEP("export_image", (image = ioctl(udma, UDMABUF_CREATE, &create)));
	printf("requested_slots=%u requested_planes=%u\n", req.count, capture.fmt.pix_mp.num_planes);
	STEP("request_slot", ioctl(vxd, VIDIOC_REQBUFS, &req));
	slots = true;
	printf("requested_slots=1 returned_slots=%u req_caps=0x%x\n", req.count, req.capabilities);
	STEP("validate_slot", req.count >= 1 && req.memory == V4L2_MEMORY_DMABUF &&
	     req.type == capture.type ? 0 : fail(EPROTO));
	buf.type = capture.type;
	buf.length = capture.fmt.pix_mp.num_planes;
	plane.m.fd = image;
	STEP("prepare_capture", ioctl(vxd, VIDIOC_PREPARE_BUF, &buf));
	printf("prepare=accepted buffer_index=%u flags=0x%x planes=%u length=%u offset=%u\n",
	       buf.index, buf.flags, buf.length, plane.length, plane.data_offset);
	result = 0;
	goto cleanup;

failed: {
	int err = errno;
	printf("failure=%s errno=%d category=%s signal=%d duration_ms=%lld\n",
	       phase, err, error_class(err), (int)stopped, now_ms() - phase_ms);
}
cleanup:
	phase_ms = now_ms();
	if (slots) {
		struct v4l2_requestbuffers release = {.type = capture.type, .memory = V4L2_MEMORY_DMABUF};
		int rc = ioctl(vxd, VIDIOC_REQBUFS, &release);
		printf("release_slots_rc=%d errno=%d requested_slots=0 returned_slots=%u\n",
		       rc, rc < 0 ? errno : 0, release.count);
		if (rc < 0) result = 1;
	}
	if (vxd >= 0) check_cleanup("close_video", close(vxd), &result);
	if (image >= 0) check_cleanup("close_image", close(image), &result);
	if (udma >= 0) check_cleanup("close_udmabuf", close(udma), &result);
	if (reserve != MAP_FAILED) check_cleanup("unmap", munmap(reserve, AREA * 2), &result);
	if (mem >= 0) check_cleanup("close_memfd", close(mem), &result);
	alarm(0);
	if (stopped) result = 1;
	printf("result=%s signal=%d cleanup_ms=%lld total_ms=%lld\n",
	       result ? "failed" : "prepare_accepted", (int)stopped, now_ms() - phase_ms, now_ms() - start_ms);
	return result;
}
