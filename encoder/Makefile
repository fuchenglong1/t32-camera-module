include ../Makefile.param

COMMON_SRC := $(wildcard ../common/*.c)
COMMON_OBJ := $(COMMON_SRC:%.c=%.o)

# 当前目录下的示例源码，排除本地 myapp.c（该文件依赖内核 gpio 头文件，默认环境下无法编译）
SAMPLES_SRC := $(filter-out myapp.c,$(wildcard *.c))
SAMPLES_OBJ := $(SAMPLES_SRC:%.c=%.o)

SAMPLES := $(SAMPLES_OBJ:%.o=%)

all: 	$(SAMPLES)

# 为 sample-Encoder-update 添加特殊规则（使用 C++ 链接器，满足 libimp 的 C++ 依赖）
sample-Encoder-update: sample-Encoder-update.o ../camera-module/src/myapp.o
	$(CPLUSPLUS) $(LDFLAG) -o $@ $^ -lpthread -lm -lrt -L/home/st/curl_76/curl/lib -lcurl
	$(STRIP) $@

# 为 sample-Encoder-update 添加特殊的编译规则，需要 curl 头文件
sample-Encoder-update.o: sample-Encoder-update.c
	$(CC) -c $(CFLAGS) -I/home/st/curl_76/curl/include -I../camera-module/include $< -o $@

# 为 ../camera-module/src/myapp.o 添加头文件搜索路径
../camera-module/src/myapp.o: ../camera-module/src/myapp.c
	$(CC) -c $(CFLAGS) -I../camera-module/include $< -o $@

# 为 sample-Encoder-mmc 添加特殊规则（最小依赖版本）
# 该程序只做挂载/启动脚本等，不需要 IMP/libimp 相关的 ../common 代码和库
sample-Encoder-mmc: sample-Encoder-mmc.o
	$(CC) $(LDFLAG) -o $@ $^ -lpthread
	$(STRIP) $@

# 通用规则，排除 sample-Encoder-update 和 sample-Encoder-mmc
OTHER_SAMPLES := $(filter-out sample-Encoder-update sample-Encoder-mmc, $(SAMPLES))

$(OTHER_SAMPLES):%:%.o $(COMMON_OBJ)
	$(CPLUSPLUS) $(LDFLAG) -o $@ $^ $(LIBS) -lpthread -lm -lrt
	$(STRIP) $@

%.o:%.c sample-common.h
	$(CC) -c $(CFLAGS) $< -o $@

clean:
	rm -f *.o *~; rm -f ../common/*.o

distclean: clean
	rm -f $(SAMPLES)
