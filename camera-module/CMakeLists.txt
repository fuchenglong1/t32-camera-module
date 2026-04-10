cmake_minimum_required(VERSION 3.8.2)

project(camera-module C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED True)

# 设置编译选项
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra -Werror")

# 包含头文件目录
include_directories(include)

# 源文件
set(SOURCE_FILES
    src/memory.c
    src/base64.c
    src/file.c
    src/network.c
    src/serial.c
)

# 头文件
set(HEADER_FILES
    include/memory.h
    include/base64.h
    include/file.h
    include/network.h
    include/serial.h
    include/camera.h
)

# 设置依赖库路径
set(CURL_INCLUDE_DIR /home/st/curl_76/curl/include)
set(CURL_LIBRARY /home/st/curl_76/curl/lib/libcurl.so)
set(CJSON_LIBRARY /home/st/curl_76/curl/lib/libcjson.so)

# 添加可执行文件目标
add_executable(camera-app src/camera-extra.c src/myapp.c)

# 包含头文件目录
target_include_directories(camera-app PRIVATE ${CURL_INCLUDE_DIR} include)

# 链接依赖库
target_link_libraries(camera-app
    ${CURL_LIBRARY}
    ${CJSON_LIBRARY}
    pthread
    m
    rt
)

# 安装可执行文件
install(TARGETS camera-app
    RUNTIME DESTINATION bin
)
