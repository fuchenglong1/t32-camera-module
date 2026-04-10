/*
 * Copyright (C) 2014 Ingenic Semiconductor Co.,Ltd
 *
 * NV12 转 JPEG 编码工具
 * 使用方法: ./sample-Nv12-to-Jpeg <输入.nv12> <宽> <高> <质量参数>
 * 质量参数: 1-51，越小质量越高
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sample-common.h"

#define TAG "sample-Nv12-to-Jpeg"

int main(int argc, char *argv[])
{
	int ret = 0;
	int width, height, qp;
	int nv12_size, jpeg_len;
	char *in_filename;
	char out_filename[256];
	FILE *fin = NULL, *fout = NULL;
	uint8_t *nv12_buf = NULL;
	uint8_t *jpeg_buf = NULL;

	if (argc < 5) {
		printf("Usage: %s <input.nv12> <width> <height> <qp>\n", argv[0]);
		printf("  qp: 1-51, smaller value = better quality\n");
		printf("Example:\n");
		printf("  %s /tmp/frame1920x1080_0.nv12 1920 1080 25\n", argv[0]);
		return -1;
	}

	in_filename = argv[1];
	width  = atoi(argv[2]);
	height = atoi(argv[3]);
	qp     = atoi(argv[4]);

	if (width <= 0 || height <= 0 || qp < 1 || qp > 51) {
		printf("Invalid parameters!\n");
		printf("  width/height must > 0\n");
		printf("  qp must be 1-51\n");
		return -1;
	}

	nv12_size = width * height * 3 / 2;
	printf("Input: %s (%dx%d, qp=%d)\n", in_filename, width, height, qp);
	printf("NV12 size: %d bytes\n", nv12_size);

	ret = IMP_System_Init();
	if (ret < 0) {
		IMP_LOG_ERR(TAG, "IMP_System_Init failed\n");
		return -1;
	}

	nv12_buf = (uint8_t*)IMP_Encoder_VbmAlloc(nv12_size, 256);
	if (nv12_buf == NULL) {
		IMP_LOG_ERR(TAG, "IMP_Encoder_VbmAlloc failed\n");
		ret = -1;
		goto err_vbm_alloc;
	}

	jpeg_buf = (uint8_t *)malloc(nv12_size);
	if (jpeg_buf == NULL) {
		IMP_LOG_ERR(TAG, "malloc jpeg buffer failed\n");
		ret = -1;
		goto err_malloc_jpeg;
	}

	fin = fopen(in_filename, "rb");
	if (fin == NULL) {
		printf("Error: Cannot open file %s\n", in_filename);
		ret = -1;
		goto err_open_in;
	}

	ret = fread(nv12_buf, 1, nv12_size, fin);
	if (ret != nv12_size) {
		printf("Error: Read only %d bytes, expected %d\n", ret, nv12_size);
		ret = -1;
		goto err_read;
	}
	fclose(fin);
	fin = NULL;

	printf("Encoding...\n");
	ret = IMP_Encoder_InputJpege(nv12_buf, jpeg_buf, width, height, qp, &jpeg_len);
	if (ret < 0) {
		IMP_LOG_ERR(TAG, "IMP_Encoder_InputJpege failed\n");
		ret = -1;
		goto err_encode;
	}

	// 生成输出文件名：去掉 .nv12 后缀，添加 .jpg
	char *dot = strrchr(in_filename, '.');
	if (dot && strcmp(dot, ".nv12") == 0) {
		*dot = '\0'; // 截断 .nv12 后缀
		snprintf(out_filename, sizeof(out_filename), "%s.jpg", in_filename);
		*dot = '.'; // 恢复原文件名
	} else {
		// 如果没有 .nv12 后缀，直接添加 .jpg
		snprintf(out_filename, sizeof(out_filename), "%s.jpg", in_filename);
	}
	fout = fopen(out_filename, "wb");
	if (fout == NULL) {
		printf("Error: Cannot create output file %s\n", out_filename);
		ret = -1;
		goto err_open_out;
	}

	ret = fwrite(jpeg_buf, 1, jpeg_len, fout);
	if (ret != jpeg_len) {
		printf("Error: Write failed\n");
		ret = -1;
		goto err_write;
	}

	printf("Success! Output: %s (%d bytes, ratio: %.2f%%)\n", 
		out_filename, jpeg_len, 100.0f * jpeg_len / nv12_size);

err_write:
	fclose(fout);
err_open_out:
err_encode:
err_read:
	if (fin) fclose(fin);
err_open_in:
	free(jpeg_buf);
err_malloc_jpeg:
	IMP_Encoder_VbmFree(nv12_buf);
err_vbm_alloc:
	IMP_System_Exit();

	return ret;
}
