#!/bin/bash

# uclibc 工具链 (目标板使用 uclibc)
TOOLCHAIN_DIR="/home/st/jz/Tassadar-T32-2.1.0.0-20260203/software/pc/toolchain/mips-gcc540-uclibc0.9.33.2-r3.3.7.mxu2.cve2"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

export PATH="$TOOLCHAIN_DIR/bin:$PATH"
export MAKE_OPTS="CROSS_COMPILE=mips-linux-uclibc- CONFIG_UCLIBC_BUILD=y"

cd "$SCRIPT_DIR"

BUILD_KIND="static"

# clean / distclean：与静态/动态无关
if [ $# -ge 1 ] && { [ "$1" = "clean" ] || [ "$1" = "distclean" ]; }; then
  BUILD_KIND="clean"
  make $MAKE_OPTS "$@"
  rc=$?
elif [ $# -ge 1 ] && { [ "$1" = "dynamic" ] || [ "$1" = "shared" ]; }; then
  # ./build.sh dynamic   —— 动态链接，产物 camera-app
  BUILD_KIND="dynamic"
  shift
  make $MAKE_OPTS camera-app "$@"
  rc=$?
else
  # 默认：静态方式链接 libcurl（libcurl.a），产物 camera-app-static
  # 显式 ./build.sh static 与默认相同（兼容旧用法）
  if [ "$1" = "static" ]; then
    shift
  fi
  make $MAKE_OPTS STATIC_BUILD=y camera-app-static "$@"
  rc=$?
fi

if [ $rc -eq 0 ]; then
  echo ""
  echo "========================================"
  echo "编译完成 (camera-module)"
  case "$BUILD_KIND" in
  clean)
    echo "Build complete (clean)"
    ;;
  dynamic)
    echo "产物: camera-app (动态链接)"
    echo "Output: camera-app (dynamic)"
    ;;
  *)
    echo "产物: camera-app-static（libcurl 静态库 + SDK 中 libimp/lalog 静态）"
    echo "Output: camera-app-static (curl static; imp/alog per Makefile.param)"
    ;;
  esac
  echo "========================================"
else
  echo "编译失败！"
  exit 1
fi
