/*
 * Copyright (C) 2014 Ingenic Semiconductor Co.,Ltd
 */

#include "sample-common.h"
#include "sample-common-framesource.h"
#include "sample-common-encoder.h"

#define TAG "sample-GetFrame-to-Jpeg"

extern struct chn_conf chn[];

// 互斥锁，保护编码操作
static pthread_mutex_t encoder_mutex = PTHREAD_MUTEX_INITIALIZER;

static void *get_frame_to_jpeg(void *args);

int main(int argc, char *argv[])
{
    int ret = 0;
    int qp = 25; // 默认质量参数

    // 解析命令行参数
    if (argc > 1) {
        qp = atoi(argv[1]);
        if (qp < 1 || qp > 51) {
            printf("Quality parameter should be between 1 and 51\n");
            return -1;
        }
    }

    printf("=== sample-GetFrame-to-Jpeg ===\n");
    printf("Quality parameter: %d\n", qp);

    /* Step.1 System init */
    ret = sample_system_init();
    if (ret < 0) {
        IMP_LOG_ERR(TAG, "System init failed\n");
        return -1;
    }

    /* Step.2 FrameSource init */
    ret = sample_framesource_init();
    if (ret < 0) {
        IMP_LOG_ERR(TAG, "FrameSource init failed\n");
        return -1;
    }

    /* Step.3 Stream On */
    ret = sample_framesource_streamon();
    if (ret < 0) {
        IMP_LOG_ERR(TAG, "FrameSource StreamOn failed\n");
        return -1;
    }

    /* Step.4 Set JPEG BS size */
    // 为所有通道设置最大可能的JPEG缓冲区大小
    int max_buf_size = 0;
    for (int i = 0; i < FS_CHN_NUM; i++) {
        if (chn[i].enable) {
            int width = chn[i].fs_chn_attr.picWidth;
            int height = chn[i].fs_chn_attr.picHeight;
            int buf_size = width * ((height + 15) & ~15) * 3 / 2;
            if (buf_size > max_buf_size) {
                max_buf_size = buf_size;
            }
        }
    }
    if (max_buf_size > 0) {
        int jpeg_buf_size = max_buf_size * 2;
        IMP_Encoder_SetJpegBsSize(jpeg_buf_size);
    }

    /* Step.5 Get frame and convert to JPEG */
    int i = 0;
    pthread_t tid[FS_CHN_NUM];

    for (i = 0; i < FS_CHN_NUM; i++) {
        if (chn[i].enable) {
            // 传递质量参数和通道索引
            int *arg = (int *)malloc(sizeof(int) * 2);
            arg[0] = chn[i].index;
            arg[1] = qp;
            ret = pthread_create(&tid[i], NULL, get_frame_to_jpeg, (void *)arg);
            if (ret < 0) {
                IMP_LOG_ERR(TAG, "Create ChnNum%d get_frame_to_jpeg failed\n", chn[i].index);
                return -1;
            }
        }
    }

    for (i = 0; i < FS_CHN_NUM; i++) {
        if (chn[i].enable) {
            pthread_join(tid[i], NULL);
        }
    }

    /* Step.5 Stream Off */
    ret = sample_framesource_streamoff();
    if (ret < 0) {
        IMP_LOG_ERR(TAG, "FrameSource StreamOff failed\n");
        return -1;
    }

    /* Step.6 FrameSource exit */
    ret = sample_framesource_exit();
    if (ret < 0) {
        IMP_LOG_ERR(TAG, "FrameSource exit failed\n");
        return -1;
    }

    /* Step.7 System exit */
    ret = sample_system_exit();
    if (ret < 0) {
        IMP_LOG_ERR(TAG, "System exit failed\n");
        return -1;
    }

    return 0;
}

static void *get_frame_to_jpeg(void *args)
{
    int *arg = (int *)args;
    int index = arg[0];
    int qp = arg[1];
    free(args);

    int chnNum = chn[index].index;
    int ret = 0;
    IMPFrameInfo *frame = NULL;
    char framefilename[64] = { 0 };
    char jpegfilename[64] = { 0 };
    int fd = -1;
    FILE *fout = NULL;
    int width = chn[index].fs_chn_attr.picWidth;
    int height = chn[index].fs_chn_attr.picHeight;
    int buf_size = width * ((height + 15) & ~15) * 3 / 2;
    unsigned char *nv12_buf = NULL;
    unsigned char *jpeg_buf = NULL;
    int jpeg_len = 0;

    // 生成文件名
    sprintf(framefilename, "/tmp/frame%dx%d_%d.nv12", width, height, chnNum);
    sprintf(jpegfilename, "/tmp/frame%dx%d_%d.jpg", width, height, chnNum);

    // 分配内存 - 使用VBM分配，与sample-Nv12-to-Jpeg保持一致
    nv12_buf = (unsigned char *)IMP_Encoder_VbmAlloc(buf_size, 256);
    if (!nv12_buf) {
        IMP_LOG_ERR(TAG, "IMP_Encoder_VbmAlloc failed\n");
        return (void *)-1;
    }

    // 增加JPEG缓冲区大小，避免缓冲区不足错误
    int jpeg_buf_size = buf_size * 2; // 分配两倍大小
    jpeg_buf = (unsigned char *)malloc(jpeg_buf_size);
    if (!jpeg_buf) {
        IMP_LOG_ERR(TAG, "malloc jpeg buffer failed\n");
        IMP_Encoder_VbmFree(nv12_buf);
        return (void *)-1;
    }
    // JPEG BS大小已在主线程中设置，不需要在这里设置

    // 打开NV12文件
    fd = open(framefilename, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        IMP_LOG_ERR(TAG, "open %s failed\n", framefilename);
        IMP_Encoder_VbmFree(nv12_buf);
        free(jpeg_buf);
        return (void *)-1;
    }

    // 设置帧深度
    ret = IMP_FrameSource_SetFrameDepth(chnNum, chn[index].fs_chn_attr.nrVBs * 2);
    if (ret < 0) {
        IMP_LOG_ERR(TAG, "IMP_FrameSource_SetFrameDepth(%d,%d) failed\n", chnNum, chn[index].fs_chn_attr.nrVBs * 2);
        IMP_Encoder_VbmFree(nv12_buf);
        free(jpeg_buf);
        close(fd);
        return (void *)-1;
    }

    // 只获取一帧进行处理
    ret = IMP_FrameSource_GetFrame(chnNum, &frame);
    if (ret < 0) {
        IMP_LOG_ERR(TAG, "IMP_FrameSource_GetFrame(%d) failed\n", chnNum);
        IMP_FrameSource_SetFrameDepth(chnNum, 0);
        IMP_Encoder_VbmFree(nv12_buf);
        free(jpeg_buf);
        close(fd);
        return (void *)-1;
    }

    // 保存 NV12 文件
    if (write(fd, (void *)frame->virAddr, frame->size) != frame->size) {
        IMP_LOG_ERR(TAG, "write %s failed\n", framefilename);
    } else {
        printf("Saved %s (%d bytes)\n", framefilename, frame->size);
    }

    // 复制帧数据到本地缓冲区
    memcpy(nv12_buf, (void *)frame->virAddr, frame->size);

    // 编码为 JPEG
    printf("Encoding %s to JPEG...\n", framefilename);
    
    // 加锁保护编码操作
    pthread_mutex_lock(&encoder_mutex);
    ret = IMP_Encoder_InputJpege(nv12_buf, jpeg_buf, width, height, qp, &jpeg_len);
    pthread_mutex_unlock(&encoder_mutex);
    
    if (ret < 0) {
        IMP_LOG_ERR(TAG, "IMP_Encoder_InputJpege failed\n");
        IMP_FrameSource_ReleaseFrame(chnNum, frame);
        IMP_FrameSource_SetFrameDepth(chnNum, 0);
        IMP_Encoder_VbmFree(nv12_buf);
        free(jpeg_buf);
        close(fd);
        return (void *)-1;
    }

    // 保存 JPEG 文件
    fout = fopen(jpegfilename, "wb");
    if (fout == NULL) {
        printf("Error: Cannot create output file %s\n", jpegfilename);
        IMP_FrameSource_ReleaseFrame(chnNum, frame);
        IMP_FrameSource_SetFrameDepth(chnNum, 0);
        IMP_Encoder_VbmFree(nv12_buf);
        free(jpeg_buf);
        close(fd);
        return (void *)-1;
    }

    ret = fwrite(jpeg_buf, 1, jpeg_len, fout);
    if (ret != jpeg_len) {
        printf("Error: Write JPEG failed\n");
    } else {
        printf("Success! Output: %s (%d bytes, ratio: %.2f%%)\n", 
               jpegfilename, jpeg_len, 100.0f * jpeg_len / frame->size);
    }

    fclose(fout);

    // 释放帧
    ret = IMP_FrameSource_ReleaseFrame(chnNum, frame);
    if (ret < 0) {
        IMP_LOG_ERR(TAG, "IMP_FrameSource_ReleaseFrame(%d) failed\n", chnNum);
        IMP_FrameSource_SetFrameDepth(chnNum, 0);
        IMP_Encoder_VbmFree(nv12_buf);
        free(jpeg_buf);
        close(fd);
        return (void *)-1;
    }

    IMP_FrameSource_SetFrameDepth(chnNum, 0);
    close(fd);
    IMP_Encoder_VbmFree(nv12_buf);
    free(jpeg_buf);

    return (void *)0;
}
