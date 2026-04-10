/*
 * Copyright (C) 2014 Ingenic Semiconductor Co.,Ltd
 * SnapFrame 快速取图 - 每次完整初始化和退出
 */

#include "sample-common.h"
#include "sample-common-framesource.h"

#define TAG "sample-SnapFrame"

extern struct chn_conf chn[];

static int do_snap_frame()
{
	int i, ret = 0;
	int fd = -1;
	char framefilename[64];
	unsigned char *nv12_buf = NULL;
	IMPFrameInfo frame;

	for (i = 0; i < FS_CHN_NUM; i++) {
		if (!chn[i].enable)
			continue;

		int chnNum = chn[i].index;
		int width = chn[i].fs_chn_attr.picWidth;
		int height = chn[i].fs_chn_attr.picHeight;
		int buf_size = width * ((height + 15) & ~15) * 3 / 2;

		if (PIX_FMT_NV12 == chn[i].fs_chn_attr.pixFmt) {
			sprintf(framefilename, "/tmp/frame%dx%d_%d.nv12", width, height, chnNum);
		} else {
			sprintf(framefilename, "/tmp/frame%dx%d_%d.raw", width, height, chnNum);
		}

		nv12_buf = (unsigned char *)malloc(buf_size);
		if (!nv12_buf) {
			IMP_LOG_ERR(TAG, "malloc %d bytes failed\n", buf_size);
			continue;
		}

		ret = IMP_FrameSource_SnapFrame(chnNum, PIX_FMT_NV12, width, height, nv12_buf, &frame);
		if (ret < 0) {
			IMP_LOG_ERR(TAG, "IMP_FrameSource_SnapFrame(%d) failed ret=%d\n", chnNum, ret);
			free(nv12_buf);
			continue;
		}

		fd = open(framefilename, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (fd < 0) {
			IMP_LOG_ERR(TAG, "open %s failed\n", framefilename);
			free(nv12_buf);
			continue;
		}

		if (write(fd, nv12_buf, frame.size) != frame.size) {
			IMP_LOG_ERR(TAG, "write %s failed\n", framefilename);
		} else {
			printf("Saved %s (%d bytes)\n", framefilename, frame.size);
		}

		close(fd);
		free(nv12_buf);
	}

	return 0;
}

int main(int argc, char *argv[])
{
	int ret = 0;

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

	do_snap_frame();

	sample_framesource_streamoff();
	sample_framesource_exit();
	sample_system_exit();

	return 0;
}
