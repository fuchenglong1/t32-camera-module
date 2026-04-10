include ../Makefile.param

SAMPLES_SRC := src/camera-extra.c src/myapp.c cJSON.c
SAMPLES_OBJ := $(SAMPLES_SRC:%.c=%.o)

SAMPLES := camera-app

all:  $(SAMPLES)

$(SAMPLES): $(SAMPLES_OBJ)
	$(CPLUSPLUS) $(LDFLAG) -o $@ $^ $(LIBS) $(SDK_LIB_DIR)/libsysutils.a -lpthread -lm -lrt -L/home/st/curl_76/curl/lib -lcurl
	$(STRIP) $@

# 尽量全静态版本：libcurl 用 .a；libimp/lalog 见 Makefile.param 中 -Wl,-Bstatic
# STATIC_BUILD=y 时由 build.sh 传入，额外静态链接 libgcc（减小运行时依赖）
ifeq ($(STATIC_BUILD),y)
CAMERA_STATIC_EX := -static-libgcc
endif

camera-app-static: $(SAMPLES_OBJ)
	$(CPLUSPLUS) $(LDFLAG) $(CAMERA_STATIC_EX) -o $@ $^ $(LIBS) $(SDK_LIB_DIR)/libsysutils.a /home/st/curl_76/curl/lib/libcurl.a -lpthread -lm -lrt
	$(STRIP) $@

# 单独编译 cJSON.c 文件
cJSON.o: /home/st/nfsroot/cjson_demo/cJSON.c
	$(CC) -c $(CFLAGS) -I/home/st/nfsroot/cjson_demo $< -o $@

# 通用编译规则
%.o:%.c
	$(CC) -c $(CFLAGS) -Iinclude -I/home/st/curl_76/curl/include -I/home/st/nfsroot/cjson_demo $< -o $@

clean:
	rm -f *.o *~; rm -f src/*.o
	rm -f $(SAMPLES) camera-app-static

distclean: clean