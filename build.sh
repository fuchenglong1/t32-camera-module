#!/bin/bash

# uclibc 工具链 (目标板使用 uclibc)
TOOLCHAIN_DIR="/home/st/jz/Tassadar-T32-2.1.0.0-20260203/software/pc/toolchain/mips-gcc540-uclibc0.9.33.2-r3.3.7.mxu2.cve2"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

export PATH="$TOOLCHAIN_DIR/bin:$PATH"
export MAKE_OPTS="CROSS_COMPILE=mips-linux-uclibc- CONFIG_UCLIBC_BUILD=y"

cd "$SCRIPT_DIR"

if [ $# -eq 0 ]; then
    make $MAKE_OPTS
elif [ "$1" = "clean" ] || [ "$1" = "distclean" ]; then
    make $MAKE_OPTS $@
else
    target="$1"
    if [ -f "$target" ]; then
        subdir=$(dirname "$target")
        tgt=$(basename "$target")
    elif [ -d "$1" ]; then
        subdir="$1"
        tgt=""
    else
        found=$(find . -maxdepth 2 -name "$1" 2>/dev/null | head -1)
        if [ -n "$found" ]; then
            subdir=$(dirname "$found")
            tgt="$1"
        elif [ -d "encoder" ] && grep -l "int main" encoder/$1.c >/dev/null 2>&1; then
            subdir="encoder"
            tgt="$1"
        elif [ -d "framesource" ] && grep -l "int main" framesource/$1.c >/dev/null 2>&1; then
            subdir="framesource"
            tgt="$1"
        elif [ -d "isp" ] && grep -l "int main" isp/$1.c >/dev/null 2>&1; then
            subdir="isp"
            tgt="$1"
        else
            echo "错误: 找不到目标 $1"
            echo "用法:"
            echo "  ./build.sh                    # 全部编译"
            echo "  ./build.sh clean              # 全部清理"
            echo "  ./build.sh sample-xxx         # 编译指定程序 (自动查找)"
            echo "  ./build.sh encoder            # 编译指定目录所有程序"
            echo "  ./build.sh encoder/sample-xxx # 编译指定目录的指定程序"
            exit 1
        fi
    fi
    
    echo "=== 编译 $subdir $tgt ==="
    cd "$SCRIPT_DIR/$subdir"
    if [ "$tgt" = "sample-Encoder-update" ]; then
        make $MAKE_OPTS CFLAGS="$CFLAGS -I/home/st/curl_76/curl/include -I../camera-module/include -I../../../include" LDFLAG="$LDFLAG -L/home/st/curl_76/curl/lib -lcurl" SAMPLE_ENCODER_UPDATE_OBJS="sample-Encoder-update.o ../common/sample-common-osd.o ../common/sample-common-kernenc.o ../common/sample-common-encoder.o ../common/sample-common.o ../common/sample-common-framesource.o ../camera-module/src/myapp.o" $tgt
    else
        make $MAKE_OPTS $tgt
    fi
fi

echo ""
echo "========================================"
echo "编译完成 (uclibc)"
echo "Build complete (uclibc)"
echo "========================================"
