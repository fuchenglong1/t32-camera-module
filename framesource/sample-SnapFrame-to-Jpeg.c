/*
 * Copyright (C) 2014 Ingenic Semiconductor Co.,Ltd
 * SnapFrame 快速取图并转 JPEG - 单次初始化，减少系统开销
 * 功能：先获取 NV12 格式图像，然后直接转换为 JPEG 格式
 */

#include "sample-common.h"
#include "sample-common-framesource.h"

#define TAG "sample-SnapFrame-to-Jpeg"

extern struct chn_conf chn[];

static int do_snap_frame_and_encode(int qp)
{
    int i, ret = 0;
    int fd = -1;
    char framefilename[64];
    char jpegfilename[64];
    unsigned char *nv12_buf = NULL;
    unsigned char *jpeg_buf = NULL;
    IMPFrameInfo frame;
    int jpeg_len = 0;
    FILE *fout = NULL;

    for (i = 0; i < FS_CHN_NUM; i++) {
        if (!chn[i].enable)
            continue;

        int chnNum = chn[i].index;
        int width = chn[i].fs_chn_attr.picWidth;
        int height = chn[i].fs_chn_attr.picHeight;
        int buf_size = width * ((height + 15) & ~15) * 3 / 2;

        // 生成文件名
        sprintf(framefilename, "/tmp/frame%dx%d_%d.nv12", width, height, chnNum);
        sprintf(jpegfilename, "/tmp/frame%dx%d_%d.jpg", width, height, chnNum);

        // 分配内存 - 使用VBM分配，与原始sample-Nv12-to-Jpeg保持一致
        nv12_buf = (unsigned char *)IMP_Encoder_VbmAlloc(buf_size, 256);
        if (!nv12_buf) {
            IMP_LOG_ERR(TAG, "IMP_Encoder_VbmAlloc failed\n");
            continue;
        }

        // 增加JPEG缓冲区大小，避免缓冲区不足错误
        int jpeg_buf_size = buf_size * 2; // 分配两倍大小
        jpeg_buf = (unsigned char *)malloc(jpeg_buf_size);
        if (!jpeg_buf) {
            IMP_LOG_ERR(TAG, "malloc jpeg buffer failed\n");
            IMP_Encoder_VbmFree(nv12_buf);
            continue;
        }
        
        // 设置JPEG BS大小
        IMP_Encoder_SetJpegBsSize(jpeg_buf_size);

        // 取帧
        ret = IMP_FrameSource_SnapFrame(chnNum, PIX_FMT_NV12, width, height, nv12_buf, &frame);
        if (ret < 0) {
            IMP_LOG_ERR(TAG, "IMP_FrameSource_SnapFrame(%d) failed ret=%d\n", chnNum, ret);
            IMP_Encoder_VbmFree(nv12_buf);
            free(jpeg_buf);
            continue;
        }

        // 保存 NV12 文件
        fd = open(framefilename, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) {
            IMP_LOG_ERR(TAG, "open %s failed\n", framefilename);
            IMP_Encoder_VbmFree(nv12_buf);
            free(jpeg_buf);
            continue;
        }

        if (write(fd, nv12_buf, frame.size) != frame.size) {
            IMP_LOG_ERR(TAG, "write %s failed\n", framefilename);
        } else {
            printf("Saved %s (%d bytes)\n", framefilename, frame.size);
        }
        close(fd);

        // 编码为 JPEG
        printf("Encoding %s to JPEG...\n", framefilename);
        ret = IMP_Encoder_InputJpege(nv12_buf, jpeg_buf, width, height, qp, &jpeg_len);
        if (ret < 0) {
            IMP_LOG_ERR(TAG, "IMP_Encoder_InputJpege failed\n");
            IMP_Encoder_VbmFree(nv12_buf);
            free(jpeg_buf);
            continue;
        }

        // 保存 JPEG 文件
        fout = fopen(jpegfilename, "wb");
        if (fout == NULL) {
            printf("Error: Cannot create output file %s\n", jpegfilename);
            IMP_Encoder_VbmFree(nv12_buf);
            free(jpeg_buf);
            continue;
        }

        ret = fwrite(jpeg_buf, 1, jpeg_len, fout);
        if (ret != jpeg_len) {
            printf("Error: Write JPEG failed\n");
        } else {
            printf("Success! Output: %s (%d bytes, ratio: %.2f%%)\n", 
                   jpegfilename, jpeg_len, 100.0f * jpeg_len / frame.size);
        }

        fclose(fout);
        IMP_Encoder_VbmFree(nv12_buf);
        free(jpeg_buf);
    }

    return 0;
}

int main(int argc, char *argv[])
{
    int ret = 0;
    int qp = 25; // 默认质量参数

    // 解析命令行参数
    if (argc == 2) {
        qp = atoi(argv[1]);
        if (qp < 1 || qp > 51) {
            printf("Invalid qp value! Must be 1-51\n");
            return -1;
        }
    } else if (argc > 2) {
        printf("Usage: %s [qp]\n", argv[0]);
        printf("  qp: 1-51, smaller value = better quality (default: 25)\n");
        return -1;
    }

    printf("=== sample-SnapFrame-to-Jpeg ===\n");
    printf("Quality parameter: %d\n", qp);

    // 只初始化一次系统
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

    // 执行取帧和编码
    do_snap_frame_and_encode(qp);

    // 只退出一次系统
    sample_framesource_streamoff();
    sample_framesource_exit();
    sample_system_exit();

    return 0;
}
