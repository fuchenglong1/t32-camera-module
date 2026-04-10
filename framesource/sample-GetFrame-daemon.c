/*
 * Copyright (C) 2014 Ingenic Semiconductor Co.,Ltd
 * 后台服务模式取图 - 第一次初始化后等待信号快速取图
 */

#include "sample-common.h"
#include "sample-common-framesource.h"
#include <signal.h>

#define TAG "sample-GetFrame-daemon"

extern struct chn_conf chn[];

static volatile int g_do_capture = 0;
static volatile int g_running = 1;

static void sig_handler(int sig)
{
	if (sig == SIGUSR1) {
		g_do_capture = 1;
	} else if (sig == SIGINT || sig == SIGTERM) {
		g_running = 0;
		g_do_capture = 1;
	}
}

static int do_get_frame()
{
	int i = 0, ret = 0;
	int fd = -1;
	char framefilename[64];
	IMPFrameInfo *frame = NULL;

	for (i = 0; i < FS_CHN_NUM; i++) {
		if (!chn[i].enable)
			continue;

		int chnNum = chn[i].index;

		if (PIX_FMT_NV12 == chn[i].fs_chn_attr.pixFmt) {
			sprintf(framefilename, "/tmp/frame%dx%d_%d.nv12",
				chn[i].fs_chn_attr.picWidth,
				chn[i].fs_chn_attr.picHeight, chnNum);
		} else {
			sprintf(framefilename, "/tmp/frame%dx%d_%d.raw",
				chn[i].fs_chn_attr.picWidth,
				chn[i].fs_chn_attr.picHeight, chnNum);
		}

		fd = open(framefilename, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (fd < 0) {
			IMP_LOG_ERR(TAG, "open %s failed\n", framefilename);
			continue;
		}

		ret = IMP_FrameSource_GetFrame(chnNum, &frame);
		if (ret < 0) {
			IMP_LOG_ERR(TAG, "IMP_FrameSource_GetFrame(%d) failed, ret=%d\n", chnNum, ret);
			close(fd);
			continue;
		}

		if (write(fd, (void *)frame->virAddr, frame->size) != frame->size) {
			IMP_LOG_ERR(TAG, "chnNum=%d write frame failed\n", chnNum);
		} else {
			printf("Saved %s (%d bytes)\n", framefilename, frame->size);
		}

		IMP_FrameSource_ReleaseFrame(chnNum, frame);
		close(fd);
	}

	return 0;
}

int main(int argc, char *argv[])
{
	int i, ret = 0;

	signal(SIGUSR1, sig_handler);
	signal(SIGINT, sig_handler);
	signal(SIGTERM, sig_handler);

	printf("=== GetFrame Daemon ===\n");
	printf("Usage: \n");
	printf("  kill -USR1 %d  -> 取图\n", getpid());
	printf("  kill -TERM %d  -> 退出\n", getpid());
	printf("  Ctrl+C         -> 退出\n\n");

	IMP_LOG_DBG(TAG, "System init...\n");

	ret = sample_system_init();
	if (ret < 0) {
		IMP_LOG_ERR(TAG, "System init failed\n");
		return -1;
	}

	ret = sample_framesource_init();
	if (ret < 0) {
		IMP_LOG_ERR(TAG, "FrameSource init failed\n");
		sample_system_exit();
		return -1;
	}

	ret = sample_framesource_streamon();
	if (ret < 0) {
		IMP_LOG_ERR(TAG, "FrameSource StreamOn failed\n");
		sample_framesource_exit();
		sample_system_exit();
		return -1;
	}

	for (i = 0; i < FS_CHN_NUM; i++) {
		if (chn[i].enable) {
			IMP_FrameSource_SetFrameDepth(chn[i].index, 2);
		}
	}

	IMP_LOG_DBG(TAG, "Init done! Waiting for signal...\n");
	printf("Ready. Send 'kill -USR1 %d' to capture frame.\n", getpid());

	while (g_running) {
		if (g_do_capture) {
			struct timespec ts;
			long start_ms, end_ms;

			clock_gettime(CLOCK_MONOTONIC, &ts);
			start_ms = ts.tv_sec * 1000 + ts.tv_nsec / 1000000;

			do_get_frame();

			clock_gettime(CLOCK_MONOTONIC, &ts);
			end_ms = ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
			printf("Capture done in %ld ms\n", end_ms - start_ms);

			g_do_capture = 0;
		}
		usleep(10000);
	}

	IMP_LOG_DBG(TAG, "Cleanup...\n");

	sample_framesource_streamoff();
	sample_framesource_exit();
	sample_system_exit();

	IMP_LOG_DBG(TAG, "Exit\n");
	return 0;
}
