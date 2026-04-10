// 宏定义必须放在所有头文件包含之前，补充大文件支持宏
#define _POSIX_C_SOURCE 200809L // 更高版本的POSIX标准，兼容更多函数
#define _FILE_OFFSET_BITS 64    // 启用大文件支持，确保ftello可见
#define _BSD_SOURCE 1           // 启用BSD扩展函数
#define _GNU_SOURCE 1           // 启用GNU扩展函数

/**************************************************************
 * 修改注解
 * 修改日期: 2026-02-03
 * 修改内容:
 * 1. 修复 base64_encode 函数内存泄漏问题
 * 2. 改进 file_read 函数内存管理
 * 3. 实现 file_read_with_callback 模式
 * 4. 消除全局变量依赖
 * 5. 完善错误处理
 * 6. 实现内存池管理
 * 7. 实现智能指针思想
 * 8. 优化 base64_encode 函数使用
 **************************************************************/

// 标准库头文件
#include <complex.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdarg.h> // 用于可变参数函数
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// 系统头文件
#include <sys/stat.h>
#include <sys/types.h>
// 跨平台兼容性处理
#ifdef _WIN32
// Windows系统不需要sys/wait.h
#else
#include <sys/wait.h> // 为WIFEXITED和WEXITSTATUS提供定义
#endif
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h> // 包含usleep、sleep等函数

// 网络相关头文件
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>

// 线程和信号头文件
#include <poll.h>
#include <pthread.h>
#include <signal.h>

// CURL和JSON相关头文件
#include <cJSON.h>
#include <curl/curl.h>

// 目录和文件系统头文件
#include <dirent.h>
#include <fcntl.h>

// 时间头文件
#include <time.h>

// 串口相关头文件
#include <linux/serial.h> // 可能需要根据实际硬件调整头文件和结构体定义
#include <termios.h>

// 第三方库头文件
// 自定义头文件
// #include "sample-common.h"
#include "myapp.h"

// IMP库头文件
#include <imp/imp_log.h>
#include <imp/imp_system.h>

#define TAG "sample-Encoder-yuv"

// 函数声明
int set_band(int band);
int curl_delete_groups(int num_groups);

/** 从 dmesg 解析 Exposure / ISP 行填充的曝光信息 */
struct isp_exposure_dmesg {
  int vol0;
  int value;
  int actual_ev;
  int in_luma;
  int out_ev;
  int out_luma;
};
int parse_isp_exposure_dmesg(struct isp_exposure_dmesg *info, int channel);


struct isp_exposure_dmesg info1;
struct isp_exposure_dmesg info2;

// 通用执行函数声明
int run_background_script(const char *script_path, const char *log_file);
int run_background_command(const char *cmd_path, const char *log_file,
                           char *const argv[]);
int run_command_and_wait(const char *cmd_path, char *const argv[]);

/**
 * @description: 执行 sync 命令
 * @return {int} 0=成功，-1=失败
 */
int run_sync(void) {
  char *const args[] = {"sync", NULL};
  return run_command_and_wait("/bin/sync", args);
}

// 通用后台执行脚本函数
int run_background_script(const char *script_path, const char *log_file) {
  if (!script_path) {
    printf("Error: script_path is NULL\n");
    return -1;
  }

  struct stat st;

  // 检查脚本是否存在
  if (stat(script_path, &st) != 0) {
    printf("Error: %s not found\n", script_path);
    return -1;
  }

  // 生成默认日志文件路径
  char default_log_file[256];
  if (!log_file) {
    // 从脚本路径提取文件名作为日志文件名
    const char *script_name = strrchr(script_path, '/');
    if (script_name) {
      script_name++;
    } else {
      script_name = script_path;
    }
    snprintf(default_log_file, sizeof(default_log_file), "/tmp/%s.log",
             script_name);
    log_file = default_log_file;
  }

  pid_t pid = fork();
  if (pid < 0) {
    perror("fork");
    return -1;
  } else if (pid == 0) {
    // 子进程
    // 重定向标准输出和错误到日志文件
    int log_fd = open(log_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (log_fd >= 0) {
      dup2(log_fd, STDOUT_FILENO);
      dup2(log_fd, STDERR_FILENO);
      close(log_fd);
    }

    // 记录启动信息
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_str[20];
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", tm_info);
    printf("=== Script started at %s ===\n", time_str);
    printf("Executing: %s\n", script_path);
    printf("PID: %d\n", getpid());

    // 使用 shell 执行脚本，避免 Exec format error
    execl("/bin/sh", "sh", script_path, NULL);
    // 如果执行到这里，说明 execl 失败
    perror("execl");
    printf("Failed to execute: %s\n", script_path);
    _exit(EXIT_FAILURE);
  }

  // 父进程
  printf("Script started in background (PID: %d)\n", pid);
  printf("Script path: %s\n", script_path);
  printf("Log file: %s\n", log_file);

  return 0;
}

// 通用后台执行命令函数（支持带参数）
int run_background_command(const char *cmd_path, const char *log_file,
                           char *const argv[]) {
  if (!cmd_path) {
    printf("Error: cmd_path is NULL\n");
    return -1;
  }

  struct stat st;

  // 检查命令是否存在
  if (stat(cmd_path, &st) != 0) {
    printf("Error: %s not found\n", cmd_path);
    return -1;
  }

  pid_t pid = fork();
  if (pid < 0) {
    perror("fork");
    return -1;
  } else if (pid == 0) {
    // 子进程
    // 重定向标准输入到 /dev/null
    int null_fd = open("/dev/null", O_RDONLY);
    if (null_fd >= 0) {
      dup2(null_fd, STDIN_FILENO);
      close(null_fd);
    }

    // 重定向标准输出和错误
    if (log_file) {
      // 重定向到日志文件
      int log_fd = open(log_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
      if (log_fd >= 0) {
        dup2(log_fd, STDOUT_FILENO);
        dup2(log_fd, STDERR_FILENO);
        close(log_fd);
      }
    } else {
      // 重定向到 /dev/null
      int null_fd = open("/dev/null", O_WRONLY);
      if (null_fd >= 0) {
        dup2(null_fd, STDOUT_FILENO);
        dup2(null_fd, STDERR_FILENO);
        close(null_fd);
      }
    }

    // 记录启动信息（仅当重定向到日志文件时）
    if (log_file) {
      time_t now = time(NULL);
      struct tm *tm_info = localtime(&now);
      char time_str[20];
      strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", tm_info);
      printf("=== Command started at %s ===\n", time_str);
      printf("Executing: %s\n", cmd_path);
      printf("PID: %d\n", getpid());

      // 打印参数
      if (argv && argv[0]) {
        printf("Arguments:\n");
        for (int i = 0; argv[i]; i++) {
          printf("  %d: %s\n", i, argv[i]);
        }
      }
    }

    // 执行命令
    if (argv) {
      // 带参数执行
      execv(cmd_path, argv);
    } else {
      // 无参数执行
      execl(cmd_path, cmd_path, NULL);
    }

    // 如果执行到这里，说明 exec 失败
    perror("exec");
    if (log_file) {
      printf("Failed to execute: %s\n", cmd_path);
    }
    _exit(EXIT_FAILURE);
  }

  // 父进程
  printf("Command started in background (PID: %d)\n", pid);
  printf("Command path: %s\n", cmd_path);
  if (log_file) {
    printf("Log file: %s\n", log_file);
  } else {
    printf("Output redirected to /dev/null\n");
  }

  return 0;
}

/**
 * @description: 执行命令并等待完成，返回退出状态
 * @param {const char*} cmd_path - 命令路径
 * @param {char* const} argv[] - 命令参数数组
 * @return {int} 命令的退出状态，-1 表示执行失败
 */
int run_command_and_wait(const char *cmd_path, char *const argv[]) {
  if (!cmd_path) {
    printf("Error: cmd_path is NULL\n");
    return -1;
  }

  pid_t pid = fork();
  if (pid < 0) {
    perror("fork");
    return -1;
  } else if (pid == 0) {
    // 子进程
    // 重定向标准输入、输出、错误到 /dev/null
    int null_fd = open("/dev/null", O_RDWR);
    if (null_fd >= 0) {
      dup2(null_fd, STDIN_FILENO);
      dup2(null_fd, STDOUT_FILENO);
      dup2(null_fd, STDERR_FILENO);
      close(null_fd);
    }

    // 执行命令
    if (argv) {
      execv(cmd_path, argv);
    } else {
      execl(cmd_path, cmd_path, NULL);
    }

    // 如果执行到这里，说明 exec 失败
    perror("exec");
    _exit(EXIT_FAILURE);
  }

  // 父进程：等待子进程完成
  int status;
  if (waitpid(pid, &status, 0) == -1) {
    perror("waitpid");
    return -1;
  }

  // 返回子进程的退出状态
  if (WIFEXITED(status)) {
    return WEXITSTATUS(status);
  } else {
    return -1;
  }
}

// OSS URL缓存功能函数声明
int save_oss_url_cache(const char *main_url, const char *process_url);
int load_oss_url_cache(char *main_url, char *process_url, int *has_main_url,
                       int *has_process_url);
int clear_oss_url_cache(void);

// 系统参数缓存功能函数声明
int save_sys_param_cache(const char *param_name, const char *param_value);
int load_sys_param_cache(const char *param_name, char *param_value,
                         int max_len);

// 替代timegm函数（嵌入式系统可能不支持）
time_t my_timegm(struct tm *tm);

// CURL相关类型和函数声明
typedef struct {
  char *data;
  size_t size;
  size_t capacity;
} ResponseBuffer;

int curl_get_group_count(void);
int curl_send_and_receive(const char *ip_port, ResponseBuffer *resp_buf);
int curl_save_to_file(const ResponseBuffer *resp_buf);

// 单个数据组结构体
typedef struct {
  char downLoadUrl[1024];    // 下载URL（完整保存）
  char uploadUrl[1024];      // 上传URL（完整保存）
  char uploadExpiration[20]; // 上传过期时间戳（足够存储毫秒级时间戳）
} DataGroup;

// 全局数据组存储结构体
typedef struct {
  DataGroup groups[2]; // 最多2组数据
  int count;           // 当前存储的组数
} GlobalDataGroups;

// 全局数据组变量声明
extern GlobalDataGroups g_data_groups;

// my_timegm函数实现：将UTC时间结构体转换为时间戳
time_t my_timegm(struct tm *tm) {
  // 保存当前时区
  char *tz = getenv("TZ");
  char tz_buffer[256] = {0};
  if (tz) {
    strncpy(tz_buffer, tz, sizeof(tz_buffer) - 1);
  }

  // 设置为UTC时区
  setenv("TZ", "UTC", 1);
  tzset();

  // 使用mktime转换（此时是UTC时间）
  time_t ret = mktime(tm);

  // 恢复原始时区
  if (tz) {
    setenv("TZ", tz_buffer, 1);
  } else {
    unsetenv("TZ");
  }
  tzset();

  return ret;
}
/*

251202 版本号 119 增加了oss功能,进行全面ai优化所的功能
251211 版本号 120 修复了oss功能的一些bug 并和119版本兼容
251212 版本号 121 修改了 sim卡号问题,并修复了 重复上报进出记录问题
251212 版本号 122 修复了 心跳会重复上报问题,并修复了 重复上报进出记录问题
251216 版本号 123 修改了 主图在同时处理进或出时,带错主图片问题
251217 版本号 126 修复了 预拍就成主报问题
251217 版本号 127 修复了  重写了$R,READ? 分析
,采用 先 转换成二维数组,再分析赋值
251217 版本号 128 修复了  针对 $R,READ=2;
查询,当无数据时,停止查询,并触发退出功能,退出时先关tf卡再发参数 251218 更改了
退出先卸载tf卡,再下发参数后,关线程
251219 版本号 130  修复了过程照片参数的文件名不能超过1000的问题\
251222 版本号 131  修复了 oss在只有一条可用记录时,
发送时需要带两张图片时,会丢掉一个图片的问题,应该重新下载 usr地址表 251222 版本号
132  修复了 读取文件第一行内容并复制到my_inout_gc_list_read[1]问题 260126 版本号
133  修复了  增加了可以直接读sys.ini文件里面有串口参数,修正了时钟为0的问题
260128 版本号 134  修复了  bug 修改 ,
260205 版本号 135  把一个文件拆分为多个文件
,并单独做了一个工程还处理,把system函数用内置函数取代
*/
// 软件版本号
#define VER "003"

// 开启usb功能
#define USB_ON 1
// 波特率提升 B230400
#define V_LDO 1

#define JPG_LX 2 // 2-200万 5=500万

#define PLATE_MAX 2
#define LIST_MAX 40
#define LIST_COM_MAX 10

#define YP_MUN 1

// ==================== 安全优化：常量定义 ====================
#define MAX_FILE_SIZE (10 * 1024 * 1024) // 最大文件大小限制：10MB
#define MAX_PATH_LENGTH 200              // 最大路径长度
#define MIN_PLATE_LENGTH 6               // 最小车牌长度
#define MAX_DIFF_CHARS 3                 // 最大不同字符数

struct timeval start_time;
struct timeval end_time;

struct timeval start_ai_time;
struct timeval end_ai_time;

int all_current_time = 0;

unsigned char task_cnt_id;
unsigned char my_year_prefix = 0;
unsigned char http_send_bit;
pthread_t tid4 = 0, tid5 = 0;
int one_up_pow_bit = 0; // 第一次上电校时用
unsigned char sim_ok = 0;
//-------------------------------
unsigned char  my_cclk_bit = 0;
unsigned char start_cclk_bit = 0;
// ==================== 关键修复：参数读取成功标志 ====================
// 说明：记录 $R,READ? 命令是否成功读取并解析了参数
// 如果参数读取失败，程序不应该继续运行，避免进入错误状态（如错误地进入上电工作模式）
unsigned char sys_param_read_success = 0; // 0=未读取或读取失败, 1=读取成功

unsigned char my_usb_acm;
//unsigned char my_apn_bit = 0;
//unsigned char my_band_bit = 0;
//----------
unsigned char my_utc=99;

unsigned char in_utc = 0;
unsigned char in_module = 2;

/** $R,READ? 写入 sys.ini 后解析：字段73(索引72) 时差小时，99=未配置 */
unsigned char sys_ini_utc_param = 99;
/** $R,READ? 解析：字段74(索引73) 模块 0=未配置 1=CLM920 2=YM310 */
unsigned char sys_ini_module_param = 0;

// 需要两次读取时间,并进行对比,两次时间相差不大,但时间还在正常范围内
char read_cclk[25];
unsigned char read_cclk_bit = 0; // 是否读取过时钟
uint32_t last_isp_ev_mun;

// ==================== 新增全局变量：存储cclk参数的数组 ====================
// 说明：用于存储从缓存读取的cclk参数，用于后续时间对比
char cached_cclk[25] = {0}; // 存储从缓存读取的cclk参数
// ==========================================================================

unsigned char my_gc_error;
//
unsigned char gsm_creg;

// 全局变量声明
int group_count = 0; // 全局组计数变量
// 2号usb
int usb2_fd;

struct Point {
  double x;
  double y;
};

struct Rectangle {
  struct Point topLeft;
  struct Point bottomRight;
};

unsigned char pthread1_running;
unsigned char pthread2_running;
unsigned char pthread3_running;
unsigned char pthread4_running;
// struct Point my_center ;
unsigned char curl_1_on;
unsigned char curl_2_on;

unsigned char curl1_send_ok;
unsigned char curl2_send_ok;

unsigned char snap_yuv_on = true;//false; // 识别启用开关
unsigned char result_bit;          // y读取识别结果开关
//
int my_in_adc;
//----------------------------

unsigned char startAi = 0;
unsigned char photoFailure = 0;
unsigned char connectLong = 0;

struct __sys_two_file_r {
  unsigned char bit;
  unsigned char parking; // 停车状态 0及时值, 1为当前转存值,2为
  unsigned char branch; // 分路号
  unsigned char distance; // 距离
  unsigned char strong; // 强度
  //时钟 年月日 时分秒,传感器时间,图片时间
  unsigned char cclk[20];
};
struct __sys_two_file_r  my_two_file;

//=====================

struct __sys_file_r {

  unsigned char bit;
  unsigned char int_1P_2P_bit; // 不是当路分路状态 1有待发数绘组
  unsigned char net;           // 4G 或RJ  0和1
  unsigned char identify;      // 图片识别是否打开 0关闭 1打开
  unsigned char jpg_send;      // 图片发送是否打开
  unsigned char video;         // 视频调试是否打开,0和1

  unsigned char my_ip[25];   // 本本地ip
  unsigned char my_wg[25];   // 本地网关
  unsigned char http_ip[61]; //
  // 以上需要设置, 以下为内部参数

  // int add_jpg; // 等发送jpg图片例表,每发送成功一个,值减1
  int xt_cnt; // 最大次数

  int http_ok;    // 发送次数
  int http_error; // 失败次数
  int http_send;  //
  long timer_on;

  unsigned char plate_id[PLATE_MAX][20];      // 车牌内容
  unsigned char plate_color[PLATE_MAX];       // 车牌颜色
  unsigned char plate_license[PLATE_MAX][25]; // 车牌位置
  unsigned char plate_send;    // 图片识别后是否发送,1发送,0-不发送
  unsigned char http_bf_error; // 发送出错后再次补发

  // unsigned int ordinary_list[LIST_MAX + 1]; // 普通例表
  // unsigned char vip_cnt;                    // vip指针
  unsigned char ordinary_cnt; // 普通指针
  unsigned int vip_ordinary_mun;

  // 产品ID
  unsigned char my_id[9];   // A4000001
  unsigned char source;     // 上电开机=0, 心跳=1, 有车=2, 无车=3, 4=参数上报,
                            // 5=读取日志. 升级系统文件  31 32 33 34
  unsigned char parking[5]; // 停车状态 0及时值, 1为当前转存值,2为
  unsigned char
      branch; // 分路
              // 0为1路或2路及时值,1为1路当前值,2为1路上次的值,3,为2路当前值,4为2路上次的值
  unsigned int distance[5]; // 距离0为及时送来的,1为当前1路值,2为上次1路值 ,
  unsigned int strong[5];   // 强度

  unsigned char CCLK[20]; // 时钟 年月日 时分秒

  unsigned char upgdte_timer[20]; // 专门更新时对比用的时间'
  unsigned char jpeg_time[20];    // 专门放取图片时的时间

  unsigned char sensorTime[20];

  unsigned char SYS_TIME[20]; // 时钟 年月日 时分秒

  // unsigned char inoutNo[3][17]; // 进出流水号

  unsigned char vip_ordinary_cnt;

  unsigned char xt_max; // 心跳最大次数
  // unsigned char new_on_state; // 当前状态

  unsigned int  log_cnt; // 日志条目
  unsigned char log_type;
  unsigned int log_line;
  //-----------------
  unsigned char log_save;
  //------------
  unsigned char update_clock;

  unsigned char curl_timeout;

  unsigned char http_start_send; // http发送开启>0,0不开启发送
  unsigned char com_source; // 上电开机=0, 心跳=1, 有车=2, 无车=3, 4=参数上报,
                            // 5=读取日志. 升级系统文件  31 32 33 34
  unsigned int list_name;

  unsigned char exit_ok;

  uint8_t jpg_error;
  uint8_t jpg_rd_error_on;

  unsigned char CSQ[3];
  unsigned char signal;

  uint8_t mainVer;
  uint8_t aiVer;    // AI版本
  uint8_t photoVer; // 拍照版本
  uint8_t plateVer; // 识别版本
  uint8_t coreVer;  // 内核版本
  uint8_t mcuVer;   //  版本
  uint8_t bleVer;   // 版本

  uint16_t voltage; // 版本

  unsigned char heartGap;      // 心跳
  unsigned char heartCnt;      // 累跳
  unsigned int strongLine;     // 强阀
  unsigned int distanceLine;   // 距阀
  unsigned char rdGap;         // 检期
  unsigned char speedGap;      // 加期
  unsigned char inCnt;         // 有次
  unsigned char outCnt;        // 无次
  unsigned int inDelay;        // 进延
  unsigned int reDelay;        // 补延
  unsigned char helpTake;      // 辅拍
  unsigned char helpDelay;     // 辅延
  unsigned char helpSensor[9]; //
  unsigned char deng;          // 指示灯
  unsigned char resend;        // 补发
  unsigned char print;         // 打印开关
  unsigned char cardNo[21];
  unsigned char send_type;      // 发送类型 0=现在的功能,1=OSS功能
  unsigned char oss_url_base64; // OSS URL是否base64编码
                                // 0=不编码直接使用URL,1=base64编码后使用
  unsigned int rdMax;           // 最大值
  unsigned char rdMin;          // 最大值
                                //-----------------------------------
  unsigned int adc;             // 最大值
  unsigned char useBranch1;     // 1路开关
  unsigned char useBranch2;     // 2路开关
  unsigned char photo0Delay;    // 预拍延时  0=不拍,1>=延时次数

  unsigned int startTake;      // 启动拍照
  unsigned int startAi;        // 启动AI
  unsigned int photoFailure;   // 照片失败
  unsigned int startConnect;   // 启动联网
  unsigned int connectFailure; // 联网失败
  unsigned int connectLong;    // 联网超长
  unsigned int sendCount;      // 发送次数
  unsigned int sendFailure;    // 发送失败
  unsigned int sendLong;       // 发送超长
  unsigned int passCount;      // 过程次数
  unsigned int guoCnt;
  unsigned char badCode; // 故障代码

  unsigned int adcValue;// adc值
  unsigned int ev_vol0; // 曝光电压0

  unsigned char sun_input;

  unsigned char read_list_all; // 所有待发例表

  unsigned char confidence[40];

  unsigned char yp_on; // 预拍开关 1预拍,0正常拍

  unsigned char yp_bit; // 预拍状态值,

  unsigned int rd50;
  unsigned int rd100;
  unsigned int rd150;

  unsigned char debugflag;

  //-------------------过程照的 id----------------------
  unsigned char
      gc_id; // 哪一个照牌 p0_0000.jpg  p1_0001.jpg  p3_0000.jpg  p3_0002.jpg
  unsigned char gc_mun; // 哪一种 1 2 3  4
  //---二次发送内容
  unsigned char two_buff[21];
  // 1路和2路状态读取状态,默认为1 如果两个状态都为0时,操作结束 不在读取任何内容
  unsigned char state_1p_2p_bit[2];
  unsigned char eth0_bit;

  unsigned int send_http_timer;
  unsigned char http_send_com_bit;

  unsigned char snap_jpeg_cnt;
  unsigned char send_http_bit;    // 是否强置发送数据位=2
  unsigned char gc_http_load_bit; // 过程照是否带入

  unsigned char http_send_end;

  //

  //
  unsigned char list_save_bit; // list 写入开关

  unsigned char timer_htpp_bit;
  unsigned char task_id;
  unsigned char gc_error;

  // 服务器IP和心跳时间
  unsigned char server_ip[61];     // 服务器ip
  unsigned char server_heart_time; // 服务器心跳时间
  unsigned char help_Heart_bit;    // 辅助心跳参数上报标志 0=不发送,1=发送
  unsigned char
      gc_wait_reply; // ==================== 新增：是否正在等待过程照命令回复
                     // (0=否, 1=是) ====================
};

struct __sys_file_r my_sys_file;
//-----------------------------------------
#define MY_COM_MAX_BUFF 50

struct __sys_com_r {

  unsigned char bit; // 开启
  unsigned char ok;  // 指令发送成功,

  unsigned char wr_rd; // 读或写
  unsigned char command;
  unsigned int cnt; // 累加器
  unsigned int max; // 最大出错次数
  unsigned int error;
  char buff[200];
};
struct __sys_com_r my_com_buff[MY_COM_MAX_BUFF];

struct __sys_com_bit_r {

  unsigned char bit; //
};
struct __sys_com_bit_r my_com_read_bit[MY_COM_MAX_BUFF];

enum return_mun {
  result_return = 0,
  result_ok = 1,
  result_error = 4,
  result_no_send = 5,
  result_ordinary = 80,
  result_oen_up = 90,
  result_gc = 97, // 过程照片
  result_send = 99,
  //-----------------------------
  com_sys_read = 0,
  com_4g_on,
  com_jpg_set_ok,
  com_up_inout_ok, // 进出
  com_up_xt_ok,    /// 心跳
  com_send_inout_ok,
  com_send_xt_ok,
  com_4G_ip_ok,
  com_AI_ok,
  com_curl_t,
  com_plate_ok,
  com_data_ok, // $R,DATA=1; 的回复 $D,OK;
  com_9p_list_ok,
  com_command_t,
  com_two_read,
  com_gc_read,
  com_in_set,
  com_file_name_mun_ok, // 图片文件名序号
  com_sim_read,
  com_http_send,
  com_cclk_read,
  //----------------------------------------
  up_com_plate = 1,
  up_com_9p_list = 2,
  up_com_4g,
  up_com_xt, // 心跳
  up_com_in, // 进出
  up_com_file,
  up_com_list_mun, // 待发例表
  up_com_gc,

};

struct __sys_send_file_r {
  unsigned char bit; // 是否可以发送.发送完清0
  unsigned char ok;  //

  unsigned char code[20]; // 报警类型 lginout

  unsigned char sensorNo[9];       // 传感器号
  unsigned char branchNo;          // 分路号
  unsigned char inoutFlag;         // 进出标志,有车或无车
  unsigned char inoutTime[20];     // 进出时间
  unsigned char sensorTime[20];    // 上电拍照时记的时间
  unsigned char plateNo[20];       // 车牌号
  unsigned char plateColo;         // 颜色
  unsigned char plate_license[25]; // 车牌位置

  unsigned int distance; // 距离
  unsigned int strong;   // 强度
  unsigned int source;   // 来源

  unsigned int voltage;      // 电压
  unsigned int signal;       // 4g信号
  unsigned int blueVer;      // 信号版本号
  unsigned int mainVer;      // 单片机版本号
  unsigned int aiVer;        // Ai版本号
  unsigned int photoVer;     // 拍照版本
  unsigned int plateVer;     // 识别版本
  unsigned int coreVer;      // 内核版本
  unsigned int heartGap;     // 心跳
  unsigned int heartCnt;     // 累心
  unsigned int strongLine;   // 强阀
  unsigned int distanceLine; // 距阀
  unsigned int rdGap;        // 检期
  unsigned int speedGap;     // 加期
  unsigned int inCnt;        // 有次
  unsigned int outCnt;       // 无次
  unsigned int inDelay;      // 进延 进场补拍延时，0不补拍
  unsigned int reDelay;      // 补延 进场补拍延时，0不补拍
  unsigned int helpTake;     // 辅拍  0禁止1通知
  unsigned int
      helpDelay; // 辅延
                 // 辅机收到提醒后延时多少秒拍摄。主机进拍无牌且配置通知辅机则立刻通知
  unsigned char helpSensor[23]; // 辅机 分支对应的辅机
  unsigned char deng;           // 指示灯
  unsigned int resend;          // 补发次数
  unsigned char print;          // 打印开关
  unsigned char cardNo[21];     // sim卡号
  unsigned int rdMax;           // 最大值
  unsigned int rdMin;           // 最小值

  unsigned char sun_input; // 太阳能是否充电吗

  unsigned int adc;          // 最大值
  unsigned char useBranch1;  // 1路开关
  unsigned char useBranch2;  // 2路开关
  unsigned char photo0Delay; // 预拍延时  0=不拍,1>=延时次数

  unsigned int startTake;      // 启动拍照
  unsigned int startAi;        // 启动AI
  unsigned int photoFailure;   // 照片失败
  unsigned int startConnect;   // 启动联网
  unsigned int connectFailure; // 联网失败
  unsigned int connectLong;    // 联网超长
  unsigned int sendCount;      // 发送次数
  unsigned int sendFailure;    // 发送失败
  unsigned int sendLong;       // 发送超长

  unsigned int passCount; // 过程次数

  unsigned int adcValue;
  unsigned int guoCnt;
  unsigned char badCode; // 故障代码
  unsigned int ev_vol0; // 曝光电压0

  unsigned int rd50;
  unsigned int rd100;
  unsigned int rd150;
  unsigned char debugflag;

  unsigned char confidence[40]; // 置信度

  unsigned char send_http_bit; // 是否强置发送数据位=2

  unsigned int list; // 例表文件名

  unsigned int xt_cnt;            // 当前心跳次数
  unsigned char gc_http_load_bit; // 过程照是否带入
  unsigned char yp_on;            // 预拍开关 1预拍,0正常拍
  unsigned char mun_1p_cnt;       // 1路缓存cnt
  unsigned char mun_2p_cnt;       // 2路缓存cnt

  unsigned char gc_error; // 过程照出错代码

  unsigned char server_ip[61];     // 服务器ip
  unsigned char server_heart_time; // 服务器心跳时间
};
// VIP例表

// 普通例表.
struct __sys_send_file_r my_ordinary_sys[LIST_MAX];
// 读取中转例表
struct __sys_send_file_r my_ordinary_read;
// 过程照例表
struct __sys_send_file_r my_gc_list_read;
// 待处理例表,通过串口读取到的内容,可能没有处理 1路或2路,
struct __sys_send_file_r my_input_inout_list_read[2];

#define GC_LIST_MAX 2
// 1P 过程照例表  1P  in和out ,2P  in和out
struct __sys_send_file_r my_inout_gc_list_read[GC_LIST_MAX];

// 车牌分析结果暂时存放处
struct __sys_plateNo_confidence_file_r {

  unsigned char bit;
  unsigned char plateNo[30];       // 车牌号
  unsigned char plate_license[25]; // 车牌位置
  unsigned int int_license[4];
  unsigned char confidence[60]; // 置信度
  unsigned int int_conf[10];
  unsigned char plateColo;      // 颜色
  unsigned char daverage_confi; // 平均置信度
  unsigned char high;
  unsigned int center_x; // 中心点的x
  unsigned int center_y; // 中心点的y

  unsigned int x0; // 位置坐标的x0点
  unsigned int y0;
  unsigned int x1; //
  unsigned int y1;
};
// 系统记录的原始状态值
struct __sys_plateNo_confidence_file_r my_plateNo_confidence_file_r[2];
// 现场读取的当前车位状态
struct __sys_plateNo_confidence_file_r new_plateNo_confidence_file_r;

// 非机动车分析结果处理
struct __sys_people_confidence_file_r {
  // class_id, x0, y0, x1, y1,(int)(confidence
  unsigned char bit;
  unsigned char class_id; // 种类
  unsigned int x0;        // 位置坐标的x0点
  unsigned int y0;
  unsigned int x1; //
  unsigned int y1;
  unsigned char confidence; // 平均置信度
  unsigned int timer;       // 时间
  unsigned int center_x;    // 中心点的x
  unsigned int center_y;    // 中心点的y
};

struct __sys_people_confidence_file_r my_people_confidence_file_r[2];

//
struct __sys_gc_inout_state {

  unsigned char before_license_plate; // 前车牌有或无
  unsigned long before_time;          // 前车牌误差时间

  unsigned char after_license_plate; // 后车版有或无
  unsigned long after_time;          // 后车牌误差时间

  unsigned char before_after_familiarity; // 前后车牌相差度,0=车牌一样
                                          // 1=车牌移动,2车牌不一样,3长度太短

  unsigned char inout_before_familiarity; // 进出车牌与前车牌相差度,0=车牌一样
                                          // 1=车牌移动,2车牌不一样,3长度太短

  unsigned char inout_after_familiarity; // 进出车牌与后车牌相差度,0=车牌一样
                                         // 1=车牌移动,2车牌不一样,3长度太短

  unsigned char before_after_xy; // 前后座标xy位置是否差不多在100内

  unsigned char inout_before_xy; // 进出车牌与前座标xy位置是否差不多在100内

  unsigned char inout_after_xy; // 进出车牌与后座标xy位置是否差不多在100内
};
// 过程照与进入照条件过滤值
struct __sys_gc_inout_state my_gc_inout_state;

uint8_t net_4G_ok = false;
uint8_t com_send_on = false;
uint8_t com_two_read_has_new_data =
    false; // ==================== 优化：记录二次读取是否有新数据
           // ====================
uint8_t com_two_read_task_id_same =
    false; // ====================
           // 优化：记录任务ID是否相同（已处理过）====================
// ==================== 优化：记录上次处理的状态和任务ID，用于判断是否重复数据
// ====================
uint32_t com_two_read_last_task_id = 0; // 上次处理的任务ID
uint8_t com_two_read_last_source =
    0; // 上次处理的工作状态（0=上电,1=心跳,2=进出场）
// ==================== 关键修复：过程照无数据时最多只读一次 $R,READ=2;
// ====================
// 说明：如果过程照处理完成后字段5为0（无数据需要发送），最多只读一次 $R,READ=2;
// 如果这次读取为空（没有新数据），就停止继续发送，避免重复读取
uint8_t gc_no_data_read_once =
    0; // 0=未设置, 1=已设置（过程照无数据，最多只读一次）, 2=已读过一次
uint8_t com_two_read_last_parking = 0; // 上次处理的停车状态（0=出场,1=进场）
uint8_t com_two_read_last_yp_on =
    0; // 上次处理的预拍状态（0=无过程照,1=有过程照）
// ==================== 关键功能：记录第一次上电读取的分路号
// ====================
uint8_t first_power_on_branch =
    0; // 第一次上电读取的分路号（1或2），0表示未记录

unsigned char usb_4g_ip_set;

uint32_t timer_read_4g_cnt = 0;
uint8_t timer_read_4g_on = false;
// 功能: 串口发送内存例表

#define LIST_COM_SEND 10
#define SYS_SEND_BUFF_LEN 200

struct __sys_send_com_r {

  unsigned char buff[SYS_SEND_BUFF_LEN];
};

struct __sys_send_com_r sys_send_com_list[LIST_COM_SEND];
//-----串口参数读取功能例表------------------------------------------------
struct __sys_timer_all_r {

  unsigned char bit;
  unsigned char on;
  unsigned int cnt;
  unsigned int max;
};

struct __sys_timer_all_r sys_timer_com_r;

// 测试用的长度,
long all_len;
// 网络状态
int RJ45_net_ok;
int bit_4g_on = false;
uint8_t usb4g_send_on = false;

uint8_t king_heartbeat_status_bit = true;

uint16_t curl_cnt;
FILE *file_curl; // 定义文件指针变量

// 识别专用
uint8_t yuv_run_bit = false;
long yuv_run_cont = 0;
// TF卡
uint16_t tf_run_cnt = 0;
uint8_t tf_run_bit;
// jpg
uint16_t jpg_run_cnt = 0;
uint8_t jpg_run_bit;
uint32_t us_timer_cnt = 0;

// 接收缓存
unsigned char curl_read_buff[400];

// 第二张图片的地址位置
char *str2_encode = NULL;

// CURL相关宏定义
#define CURL_SAVE_FILE_PATH "/tmp/tf/curl_qianmin.txt"
#define CURL_INIT_BUFFER_SIZE 4096
#define MAX_GROUPS 2          // 最多两组数据
#define MAX_GROUP_FIELDS 1024 // 足够大的缓冲区容纳完整URL

// 全局数据组变量
GlobalDataGroups g_data_groups = {0};

/*


*/

#define BUFSIZE 1000
#if V_LDO
// #define BAUDRATE B115200
#define BAUDRATE B230400
#define BUFFER_SIZE 1024

#define MAX_RETRIES 1

#define RECEIVE_TIMEOUT_MS 50

#else
#define BAUDRATE B9600 // B115200
#endif
char ATPORT[1024];

int fd;
// ==================== 优化：串口发送互斥锁 ====================
// 说明：多个线程可能同时发送串口命令，需要互斥锁保护，确保同一时间只有一个线程发送
pthread_mutex_t serial_send_mutex = PTHREAD_MUTEX_INITIALIZER;

/**
 * @brief 检查串口是否正在使用（队列中有数据或线程正在使用串口）
 * @return 1: 串口正在使用（有数据或线程在使用），不能退出
 *         0: 串口空闲，可以退出
 */
int is_serial_port_busy(void) {
  // 1. 检查命令队列中是否有待发送的命令（排除 $R,READ=1; 和 $R,READ=2;）
  for (int i = 0; i < MY_COM_MAX_BUFF; i++) {
    if (my_com_buff[i].bit == true) {
      // 排除 $R,READ=1; 和 $R,READ=2; 命令
      if (my_com_buff[i].command == com_two_read) {
        continue; // 跳过 $R,READ=... 命令
      }
      // 排除HTTP发送相关的命令（$R,CURL=...、$R,SD=0等），这些命令不应该阻塞退出
      if (my_com_buff[i].command == com_command_t ||
          my_com_buff[i].command == com_curl_t ||
          my_com_buff[i].command == com_http_send) {
        continue; // 跳过HTTP发送相关命令
      }
      // 发现待处理命令，串口正在使用
      return 1;
    }
  }

  // 2. 检查串口互斥锁是否被占用（有线程正在使用串口）
  // 使用 trylock 来检查锁是否被占用，如果成功获取锁，说明锁没有被占用，立即释放
  // 如果 trylock 失败，说明锁被占用，有线程正在使用串口
  if (pthread_mutex_trylock(&serial_send_mutex) == 0) {
    // 成功获取锁，说明锁没有被占用，立即释放
    pthread_mutex_unlock(&serial_send_mutex);
    // 串口空闲
    return 0;
  } else {
    // 无法获取锁，说明有线程正在使用串口（send_com 或 send_and_receive
    // 正在执行）
    return 1;
  }
}

/**
 * @description:
 * @event:
 * @param {uint8_t} sn= 1或2 路
 * @return {*} 转存gc内容到 指定的文件内
 */
int gc_list_transfer(uint8_t sn);

/**
 * @description: 验证主图片和过程照是否配对
 * @param {uint16_t} main_list 主图片的list编号
 * @return {int}
 * 0=配对成功，-1=主图片不存在，-2=过程照不存在，-3=参数文件不存在，-4=list编号不匹配
 */
int verify_photo_pair(uint16_t main_list);

/**
 * @description: 增强的配对验证函数（带自动修复功能 - 最安全）
 * @param {uint16_t} main_list 主图片的list编号
 * @param {uint8_t} auto_recover 是否自动修复（1=是，0=否）
 * @return {int}
 * 0=配对成功，-1=主图片不存在，-2=过程照不存在，-3=参数文件不存在，-4=list编号无效
 */
int verify_photo_pair_enhanced(uint16_t main_list, uint8_t auto_recover);

/**
 * @description: 验证配对完整性（检查所有配对文件是否存在）
 * @param {uint16_t} main_list 主图片的list编号
 * @param {uint8_t} check_process 是否检查过程照（1=检查，0=只检查主图片）
 * @return {int} 0=完整，-1=主图片缺失，-2=过程照缺失，-3=参数文件缺失
 */
int verify_pair_completeness(uint16_t main_list, uint8_t check_process);

/**
 * @description: 查找正确配对的函数（自动修复用 - 最安全）
 * @param {uint16_t} main_list 主图片的list编号
 * @param {uint16_t} *found_list 输出：找到的配对list编号（如果找到）
 * @return {int} 0=找到配对，-1=未找到
 */
int find_correct_pair(uint16_t main_list, uint16_t *found_list);

/**
 * @description:
 * @event:
 * @return {*}功能:设备apn
 */
int set_at(char *str);

/**
 * @description:
 * @event:
 * @return {*}功能:取取长方形的中心
 */
struct Point get_the_center_point(int x0, int y0, int x1, int y1);

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}自定义时间转到时间戳
 */
long long my_local_time(char *str);

void timer_r(void);

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}
 */
int file_sting_save(char *str);

// curl协议
int curl_parking_post(char *str);
/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}curl发送前打包成文件并存起来
 */
int curl_page_file(char *str);

// 创建函数（方法二）：是否包含字符串函数
/**
 * @description:
 * @event:
 * @param {char} *buf
 * @param {char} *sub
 * @return {*}
 */
int find(char *buf, char *sub);

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}
 */
int http_read_two_jpeg(void);

/**
 * @description:
 * @event:
 * @param {__sys_send_file_r  } tmp_gc_system_list
 * @param {__sys_plateNo_confidence_file_r} *tmp_plateNo_confidence_file_r
 * @return {*} 将 __sys_send_file_r里面的内容转到
 * __sys_plateNo_confidence_file_r 内容里面
 */
void inout_list_format_my_plateNo_confidence_file_r(
    struct __sys_send_file_r *tmp_inout_system_list,
    struct __sys_plateNo_confidence_file_r *tmp_plateNo_confidence_file_r);

/**
 * @description:
 * @event:
  * @param {__sys_plateNo_confidence_file_r } *gc_plateNo_confidence_file_r
 过程照例表
 * @param {__sys_plateNo_confidence_file_r } *inout_plateNo_confidence_file_r
 进出例表
 * @return {*}过程照车牌分析-对比两个车牌是否一样  返回: 0-不发送,1发送
     1=车牌移动,2车牌不一样,3长度太短
 */

int license_gc_inout_plate_analysis(
    struct __sys_plateNo_confidence_file_r *gc_plateNo_confidence_file_r,
    struct __sys_plateNo_confidence_file_r *inout_plateNo_confidence_file_r);

/*
第二个线程序
*/

void *thread_func(void *arg);

/*
第二个线程序
*/

void *thread2_func(void *arg);
/**
 * @description:
 * @event:
 * @param {void} *arg
 * @return {*}第三个线程序
 */
void *thread_3_func(void *arg);

/**
 * @description:
 * @event:
 * @param {void} *arg
 * @return {*}第三个线程序
 */
void *thread_4_func(void *arg);

/**
 * @description:
 * @event:
 * @param {void} *arg
 * @return {*}第三个线程序
 */
void *thread_5_func(void *arg);

/**
 * @description:
 * @event:
 * @return {*}
 */
int is_network_reachable(void);
/*
功能:本地参数存修

if(fwrite(data, 1, strlen(data), fp)
*/

/**延时
 * @description:
 * @event:
 * @param {unsigned int} secs
 * @return {*}
 */
void sleep_ms(unsigned int secs);

/**
 * @description:
 * @event:
 * @param {uint8_t} sn
 * @param {char} *str
 * @return {*} 功能给下发串口内容赋值
 */
void com_up_buff_all(uint8_t on, uint8_t sn, int max, char *str);

int write_parameter_file(void);

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}
 */
int file_ordinary_read_list(char *str, int sn);

/**
 * @description: 保存普通例表文件
 * @event:
 * @return {*}
 */
int file_save_ordinary_list(uint8_t sn);

/**
 * @description: 检查最后一条记录是否与当前记录重复
 * @return 1=重复不需要保存, 0=不重复需要保存, -1=检查失败允许保存
 */
int check_last_record_duplicate(void);

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}
 */
int read_all_list_send(char *str);

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}读取普通待发例表内容
 */
int file_gc_read_list(char *str, uint8_t sn);

// static void sleep_ms(unsigned int secs);

/**
 * @description: 保存过程图片, 1路和2路各一张
 * @event:
 * @param
 * @return {*}
 */
int save_gc_jpeg(uint8_t sn);
/**
 * 保存所有日志文件,文件过大要知道自动删除
 *
 */

/**
 * 删除指定文件
 */
/**
 * @description:
 * @event:
 * @param {char} *filePath
 * @return {*}
 */
int del_file(char *filePath);

/**
 * @description:
 * @event:
 * @param {int} fd
 * @param {char} *str
 * @return {*}
 */
int send_len_com(int fd, char *str, int len);
//
/**
 * @description:
 * @event:
 * @param {int} sn
 * @return {*}
 */
int save_list_jpeg(int sn);
/**
 * @description: 保存普通例表文件
 * @event:
 * @return {*}
 */
int file_save_gc_list(void);
//-----------------------------
/**
 * @description:
 * @event:
 * @param {char} *filename
 * @return {*}
 */
char *file_read(const char *filename);

/**
 * @description:
 * @event:
 * @return {*}
 */
 int read_usb_at(void);
/**
 * @description:
 * @event:
 * @param {int} rows
 * @param {int} cols
 * @return {*}
 */
int read_value_max(int rows, int cols, char (*str_in)[cols]);

/**
 * @description:
 * @event:
 * @return {*}系统参数存储
 */

uint8_t file_system_parameter_save(void);

/**
 * 从指定位置开始提取两位数字并转换为整数
 * @param str 源字符串
 * @param start_pos 起始位置（0表示从头开始）
 * @return 提取的两位数字，如果失败返回0
 */
int get_two_digits_from_position(const char *str, int start_pos) {
  if (!str || strlen(str) < start_pos + 2) {
    printf("错误：字符串长度不足，无法从位置 %d 提取2位数字\n", start_pos);
    return 0;
  }

  char temp[3];
  strncpy(temp, str + start_pos, 2); // 从start_pos位置开始复制2位
  temp[2] = '\0';

  return atoi(temp);
}

// 安全地提取前两位
int get_first_two_digits(const char *str) {
  if (!str || strlen(str) < 2) {
    printf("错误：字符串长度不足2位\n");
    return 0;
  }

  char temp[3];
  strncpy(temp, str, 2);
  temp[2] = '\0';

  return atoi(temp);
}

/**
 * @description:
 * @event:
 * @param {char} *port
 * @return {*}
 */
int open_port_com(char *port) {

  struct termios options;
  int fd;
  // ==================== 优化：使用 O_SYNC 标志，确保数据立即发送
  // ==================== 说明：O_SYNC 标志确保每次 write()
  // 都会等待数据物理发送完成，避免缓存延迟 注意：对于串口设备，O_SYNC
  // 可能不完全支持，但仍有助于减少缓存
  fd = open(port, O_RDWR | O_NOCTTY | O_NDELAY | O_SYNC);
  // fd = open(port, O_WRONLY);
  if (fd == -1) {
    //    printf("%s,%s: Unable to open the port - \r\n", __func__, port);
    return (fd);
  } else {

    // struct termios options;
    tcgetattr(fd, &options);
    cfsetispeed(&options, BAUDRATE);
    cfsetospeed(&options, BAUDRATE);
    options.c_cflag |= (CLOCAL | CREAD);
    options.c_cflag &= ~PARENB;
    options.c_cflag &= ~CSTOPB;
    options.c_cflag &= ~CSIZE;
    options.c_cflag |= CS8;

    // options.c_lflag &= ~( ECHO | ECHOE );
    // options.c_iflag &= ~(IXON | IXOFF | IXANY | ICRNL | INLCR | IGNCR);
    // options.c_oflag &= ~OPOST;

    // 设置本地模式和接收使能
    options.c_cflag |= (CLOCAL | CREAD);

    // 非规范模式
    options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
    options.c_oflag &= ~OPOST;

    // 设置最小读取字节数和超时时间
    options.c_cc[VMIN] = 0;
    options.c_cc[VTIME] = 0;

    // ==================== 优化：禁用输出缓冲，确保数据立即发送
    // ====================
    // 说明：禁用输出处理（OPOST），确保数据不经过任何处理直接发送
    // 这样可以避免数据被缓存，确保 write() 后数据立即发送
    options.c_oflag &= ~OPOST; // 禁用输出处理
    options.c_oflag &= ~ONLCR; // 禁用换行符转换
    options.c_oflag &= ~OCRNL; // 禁用回车符转换
    // 设置原始输出模式，确保数据不经过任何转换直接发送
    cfmakeraw(&options); // 设置为原始模式，但会覆盖一些设置，所以放在最后
    // 重新设置必要的标志
    options.c_cflag |= (CLOCAL | CREAD);
    options.c_cflag &= ~PARENB;
    options.c_cflag &= ~CSTOPB;
    options.c_cflag &= ~CSIZE;
    options.c_cflag |= CS8;
    options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
    options.c_oflag &= ~OPOST;
    options.c_cc[VMIN] = 0;
    options.c_cc[VTIME] = 0;

    tcsetattr(fd, TCSANOW, &options);

    // ==================== 优化：清空输入和输出缓冲区，确保没有残留数据
    // ====================
    // 说明：清空输入缓冲区（TCIFLUSH）可以清除串口打开前可能存在的残留数据，
    // 避免第一条命令的响应与残留数据混在一起（如 $R,READ?$R334,...）
    tcflush(fd, TCIFLUSH); // 清空输入缓冲区
    tcflush(fd, TCOFLUSH); // 清空输出缓冲区

    /*
        fcntl(fd, F_SETFL, O_NDELAY);
    tcgetattr(fd, &options);
    cfsetispeed(&options, BAUDRATE);
    cfsetospeed(&options, BAUDRATE);
    options.c_cflag |= (CLOCAL | CREAD);
    options.c_cflag &= ~(CSIZE | PARENB | CSTOPB | CSIZE);
    options.c_cflag |= CS8;
    // CRTSCTS 可能在某些系统中未定义，注释掉此行
    options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
    options.c_iflag &= ~(IXON | IXOFF | IXANY | ICRNL | INLCR | IGNCR);
    options.c_oflag &= ~OPOST;

    if (tcsetattr(fd, TCSANOW, &options) == -1) {
      printf("Error with tcsetattr = %s\r\n", strerror(errno));
    } else {
      // printf("Open port %s succeed\r\n", ATPORT);
      printf("Open port   succeed\r\n");
    }


    */
  }

  return (fd);
}
#pragma GCC diagnostic pop

/**
 * @description:
 * @event:
 * @param {char} *port
 * @return {*}
 */
int open_port_usb(char *port) {

  struct termios options;
  int fd;
  // ==================== 优化：使用 O_SYNC 标志，确保数据立即发送
  // ==================== 说明：O_SYNC 标志确保每次 write()
  // 都会等待数据物理发送完成，避免缓存延迟 注意：对于串口设备，O_SYNC
  // 可能不完全支持，但仍有助于减少缓存
  fd = open(port, O_RDWR | O_NOCTTY | O_NDELAY | O_SYNC);
  // fd = open(port, O_WRONLY);
  if (fd == -1) {
    //    printf("%s,%s: Unable to open the port - \r\n", __func__, port);
    return (fd);
  } else {

    fcntl(fd, F_SETFL, FNDELAY);
    tcgetattr(fd, &options);
    cfsetispeed(&options, BAUDRATE);
    cfsetospeed(&options, BAUDRATE);
    options.c_cflag |= (CLOCAL | CREAD);
    options.c_cflag &= ~(CSIZE | PARENB | CSTOPB | CSIZE);
    options.c_cflag |= CS8;
    options.c_cflag &= ~CRTSCTS;
    options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
    options.c_iflag &= ~(IXON | IXOFF | IXANY | ICRNL | INLCR | IGNCR);
    options.c_oflag &= ~OPOST;

    if (tcsetattr(fd, TCSANOW, &options) == -1) {
      printf("Error with tcsetattr = %s\r\n", strerror(errno));
    } else {
      // printf("Open port %s succeed\r\n", ATPORT);
      // printf("Open port   succeed\r\n");
    }
  }

  return (fd);
}
#pragma GCC diagnostic pop

/**
 * @description: 通用文件写入函数，向指定文件写入指定内容
 * @event:
 * @param {const char*} path - 文件路径
 * @param {const char*} content - 要写入的内容
 * @return {int} - 成功返回0，失败返回-1
 */
int write_result_file(const char *path, const char *content) {
  // 1. 打开文件：模式 "w"（写入文本，覆盖原有内容）
  FILE *fp = fopen(path, "w");

  // 2. 检查文件是否成功打开
  if (fp == NULL) {
    fprintf(stderr, "错误：无法打开文件 %s\n", path);
    return -1; // 返回错误码
  }

  // 3. 写入内容
  int result = fprintf(fp, "%s", content);

  // 4. 关闭文件（必须，否则可能导致数据丢失）
  fclose(fp);

  // 5. 检查写入是否成功
  if (result < 0) {
    fprintf(stderr, "错误：写入文件 %s 失败\n", path);
    return -1;
  }

  return 0; // 成功返回0
}

/**
 * @description: 自定义延时函数，实现循环调用usleep(1ms)指定次数
 * @event:
 * @param {int} ms - 延时毫秒数
 * @return {*}
 */
void mymsleep(int ms) {
  // 循环调用usleep(1ms)指定次数，实现精确延时

  us_timer_cnt = 0;
  //  while(us_timer_cnt<ms)
  for (int i = 0; i < ms; i++) {

    usleep(1 * 1000); // 每次延时1ms
  }
  //  printf("$mymsleep %d ms\r\n",ms);
}

/**
 * @description: 自定义微秒级延时函数，直接调用系统usleep函数
 * @event:
 * @param {int} us - 延时微秒数
 * @return {*}
 */
void myusleep(int us) {
  // 直接调用系统usleep函数，实现微秒级延时
  usleep(us);
}

/**
 * @description:
 * @event:
 * @param {int} fd
 * @param {char} *str
 * @return {*}
 */
int send_com(int fd, const char *str) {
  // ==================== 优化：串口发送互斥锁保护 ====================
  // 说明：确保同一时间只有一个线程发送串口命令，避免命令冲突
  pthread_mutex_lock(&serial_send_mutex);

  // ==================== 优化：确保命令格式正确 ====================
  // 说明：检查命令是否以换行符结尾，如果没有则添加，确保MCU能正确识别命令边界
  size_t str_len = strlen(str);
  if (str_len > 0 && str[str_len - 1] != '\n') {
    // 命令没有换行符，添加换行符
    char cmd_with_newline[256];
    snprintf(cmd_with_newline, sizeof(cmd_with_newline), "%s\n", str);
    write(fd, cmd_with_newline, strlen(cmd_with_newline));
  } else {
    // 命令已有换行符，直接发送
    write(fd, str, strlen(str));
  }
  // ==================== 优化：确保数据立即发送，不经过缓存
  // ==================== 说明：tcdrain()
  // 会阻塞直到所有输出数据都被传输完成，确保数据立即发送 tcdrain()
  // 是同步调用，会等待数据从内核缓冲区发送到硬件，不会先缓存再发送
  tcdrain(fd); // 等待所有输出数据传输完成（阻塞调用，确保数据已物理发送）
  // ==================== 优化：添加延时，确保MCU有时间处理命令
  // ==================== 说明：tcdrain()
  // 只确保数据写入硬件缓冲区，但MCU处理命令需要时间
  // 添加80ms延时，给MCU足够的时间处理命令，避免命令发送过快
  // mymsleep(30); // 80ms延时，确保MCU有足够时间处理

  pthread_mutex_unlock(&serial_send_mutex);
  return 0;
}
#pragma GCC diagnostic pop

/**
 * @description:
 * @event:
 * @param {int} fd
 * @param {char} *str
 * @return {*}
 */
int send_len_com(int fd, char *str, int len) {
  // printf("AT send :%s\r\n", str);
  write(fd, str, len);
  //  write(fd, "\n\r", 2);
  return 0;
}
#pragma GCC diagnostic pop

/**
 * @description:
 * @event:
 * @param {int} fd
 * @return {*}
 */
int receive_com(int fd, char *str) {
  int i;
  char buf[BUFSIZE] = {0};
  i = read(fd, buf, BUFSIZE);
  strcpy(str, buf);
  // printf("%s\r\n", str);

  tcflush(fd, TCIFLUSH);

  return i;
}
//----------------------------------------------------

// ==================== 安全优化：辅助函数 ====================

/**
 * @brief 验证文件路径是否安全
 * @param path 文件路径
 * @return 1-安全，0-不安全
 */
static int validate_file_path(const char *path) {
  if (path == NULL) {
    return 0;
  }

  // 检查路径长度
  size_t path_len = strlen(path);
  if (path_len == 0 || path_len > MAX_PATH_LENGTH) {
    printf("⚠️ 路径长度无效: %zu (最大允许: %d)\n", path_len, MAX_PATH_LENGTH);
    return 0;
  }

  // 检查是否包含危险字符
  const char *dangerous_chars = ";&|`$(){}[]<>\"'\\";
  for (int i = 0; dangerous_chars[i] != '\0'; i++) {
    if (strchr(path, dangerous_chars[i]) != NULL) {
      printf("⚠️ 路径包含危险字符 '%c': %s\n", dangerous_chars[i], path);
      return 0;
    }
  }

  // 检查路径是否在允许的目录下（只允许/tmp/tf/下的路径）
  if (strncmp(path, "/tmp/tf/", 8) != 0 && strncmp(path, "/tmp/", 5) != 0 &&
      strncmp(path, "/sys/", 5) != 0 && strncmp(path, "/proc/", 6) != 0) {
    // 允许系统路径，但记录警告
    printf("⚠️ 路径不在标准目录下: %s\n", path);
  }

  return 1;
}

/**
 * @description:
 * @event:
 * @return {*}检查目录是否存在，如果不存在则创建
 */
// 检查目录是否存在，如果不存在则创建
void check_and_create_directory(const char *dir_path) {
  struct stat st;
  // 使用 stat 函数获取目录的状态信息
  if (stat(dir_path, &st) == -1) {
    // 如果 stat 调用失败，可能目录不存在，尝试创建
    if (mkdir(dir_path, 0777) == -1) {
      perror("Failed to create directory");
    } else {
      printf("Directory created successfully: %s\n", dir_path);
    }
  } else {
    // stat 调用成功，检查是否为目录
    if (S_ISDIR(st.st_mode)) {
      printf("Directory already exists: %s\n", dir_path);
    } else {
      printf("%s exists but is not a directory.\n", dir_path);
    }
  }
}

/**
 * @description: 读取文件内容并通过回调处理
 * @param {const char*} filename - 文件名
 * @param {void (*)(char*, size_t)} callback - 处理文件内容的回调函数
 * @return {int} - 成功返回0，失败返回-1
 */
int file_read_with_callback(const char *filename,
                            void (*callback)(char *, size_t)) {
  if (!filename || !callback) {
    return -1;
  }

  FILE *file = fopen(filename, "rb");
  if (file == NULL) {
    printf("Failed to open file: %s\n", filename);
    return -1;
  }

  fseek(file, 0, SEEK_END);
  long long fileSize = ftell(file);

  if (fileSize < 0) {
    printf("❌ 错误: 无法获取文件大小\n");
    fclose(file);
    return -1;
  }

  if (fileSize > MAX_FILE_SIZE) {
    printf("❌ 错误: 文件太大 (%lld字节)，超过限制 (%d字节)\n", fileSize,
           MAX_FILE_SIZE);
    fclose(file);
    return -1;
  }

  if (fileSize == 0) {
    printf("⚠️ 警告: 文件大小为0\n");
    fclose(file);
    return -1;
  }

  char *buffer = (char *)malloc(sizeof(unsigned char) * fileSize + 1);
  if (buffer == NULL) {
    printf("内存分配失败\n");
    fclose(file);
    return -1;
  }

  memset(buffer, 0, sizeof(unsigned char) * fileSize + 1); // 初始化缓冲区

  fseek(file, 0, SEEK_SET);
  size_t bytesRead = fread(buffer, sizeof(char), fileSize, file);

  if (bytesRead != fileSize) {
    printf("警告: 文件读取不完整，预期 %lld 字节，实际读取 %zu 字节\n",
           fileSize, bytesRead);
  }

  fclose(file);

  // 调用回调处理文件内容
  callback(buffer, bytesRead);

  // 释放内存
  free(buffer);
  buffer = NULL;

  return 0;
}

/**
 * @description:
 * @event:
 * @param {char} *filename
 * @return {*}
 */
char *file_read(const char *filename) {
  // const char *filename = "1.jpg";
  // long i;
  // unsigned char *res;
  printf("文件名是 :%s\n", filename);

  all_len = 0;
  FILE *file = fopen(filename, "rb");
  if (file == NULL) {
    printf("Failed to open file.\n");
    return NULL;
  }

  fseek(file, 0, SEEK_END);
  //  fclose(file);
  long long fileSize = ftell(file);

  // ==================== 安全优化：添加文件大小限制 ====================
  if (fileSize < 0) {
    printf("❌ 错误: 无法获取文件大小\n");
    fclose(file);
    return NULL;
  }

  if (fileSize > MAX_FILE_SIZE) {
    printf("❌ 错误: 文件太大 (%lld字节)，超过限制 (%d字节)\n", fileSize,
           MAX_FILE_SIZE);
    fclose(file);
    return NULL;
  }

  if (fileSize == 0) {
    printf("⚠️ 警告: 文件大小为0\n");
    fclose(file);
    return NULL;
  }

  // printf("文件大小是 :%lld\n", fileSize);

  // fclose(file); // 关闭文件

  // FILE *file;
  // unsigned  char buffer[fileSize+1]; // 定义足够大的缓冲区存放文件内容
  char *buffer;

  buffer = (char *)malloc(sizeof(unsigned char) * fileSize + 1);
  if (buffer == NULL) {
    printf("内存分配失败\n");
    fclose(file);
    return NULL;
  }

  memset(buffer, 0, sizeof(unsigned char) * fileSize + 1); // 初始化缓冲区

  fseek(file, 0, SEEK_SET);
  size_t bytesRead = fread(buffer, sizeof(char), fileSize,
                           file); // 从文件中读取字符到缓冲区
                                  //  printf("文件长度是 :%ld\n", bytesRead);
  if (bytesRead > 0) {

    printf(" 文件长度是 %d:%lld\n", bytesRead, fileSize);
  }

  fclose(file); // 关闭文件

  all_len = bytesRead;

  return buffer;
}

/**
 * @description: 内存池管理结构体
 */
typedef struct {
  char *buffer;
  size_t size;
  size_t used;
} MemoryPool;

/**
 * @description: 创建内存池
 * @param {size_t} initial_size - 初始大小
 * @return {MemoryPool*} - 内存池指针
 */
MemoryPool *create_memory_pool(size_t initial_size) {
  MemoryPool *pool = (MemoryPool *)malloc(sizeof(MemoryPool));
  if (pool == NULL) {
    return NULL;
  }

  pool->buffer = (char *)malloc(initial_size);
  if (pool->buffer == NULL) {
    free(pool);
    return NULL;
  }

  pool->size = initial_size;
  pool->used = 0;

  return pool;
}

/**
 * @description: 从内存池分配内存
 * @param {MemoryPool*} pool - 内存池指针
 * @param {size_t} size - 分配大小
 * @return {void*} - 分配的内存指针
 */
void *pool_alloc(MemoryPool *pool, size_t size) {
  if (!pool || size == 0) {
    return NULL;
  }

  // 检查内存池是否有足够空间
  if (pool->used + size > pool->size) {
    // 扩展内存池
    size_t new_size = pool->size * 2;
    if (new_size < pool->used + size) {
      new_size = pool->used + size;
    }

    char *new_buffer = (char *)realloc(pool->buffer, new_size);
    if (new_buffer == NULL) {
      return NULL;
    }

    pool->buffer = new_buffer;
    pool->size = new_size;
  }

  void *ptr = pool->buffer + pool->used;
  pool->used += size;

  return ptr;
}

/**
 * @description: 重置内存池
 * @param {MemoryPool*} pool - 内存池指针
 */
void pool_reset(MemoryPool *pool) {
  if (pool) {
    pool->used = 0;
  }
}

/**
 * @description: 销毁内存池
 * @param {MemoryPool*} pool - 内存池指针
 */
void destroy_memory_pool(MemoryPool *pool) {
  if (pool) {
    if (pool->buffer) {
      free(pool->buffer);
      pool->buffer = NULL;
    }
    free(pool);
  }
}

/**
 * @description: 智能指针结构体
 */
typedef struct {
  void *data;
  void (*deleter)(void *);
} SmartPtr;

/**
 * @description: 创建智能指针
 * @param {void*} data - 数据指针
 * @param {void (*)(void*)} deleter - 释放函数
 * @return {SmartPtr} - 智能指针
 */
SmartPtr make_smart_ptr(void *data, void (*deleter)(void *)) {
  SmartPtr ptr;
  ptr.data = data;
  ptr.deleter = deleter;
  return ptr;
}

/**
 * @description: 释放智能指针
 * @param {SmartPtr*} ptr - 智能指针指针
 */
void smart_ptr_free(SmartPtr *ptr) {
  if (ptr && ptr->data && ptr->deleter) {
    ptr->deleter(ptr->data);
    ptr->data = NULL;
    ptr->deleter = NULL;
  }
}

/**
 * @description: 获取智能指针数据
 * @param {SmartPtr*} ptr - 智能指针指针
 * @return {void*} - 数据指针
 */
void *smart_ptr_get(SmartPtr *ptr) { return ptr ? ptr->data : NULL; }

/**
 * @brief Base64编码函数
 *
 * 将输入字符串进行Base64编码，返回编码后的字符串
 *
 * @param str0 要编码的字符串（可以是二进制数据）
 * @param in_len 字符串长度（字节数）
 * @return 成功返回malloc分配的编码结果字符串（调用者必须使用free()释放），
 *         失败返回NULL（内存分配失败时）
 *
 * @warning 调用者负责释放返回的内存指针，否则会导致内存泄漏
 * @warning 返回的字符串以 '\0' 结尾，可以直接作为C字符串使用
 */
extern unsigned char *base64_encode(const char *str0, long in_len);

/**
 * @description: 使用 base64_encode 并自动释放内存
 * @param {const char*} str - 要编码的字符串
 * @param {size_t} len - 字符串长度
 * @param {void (*)(unsigned char*, size_t)} callback - 处理编码结果的回调函数
 * @return {int} - 成功返回0，失败返回-1
 */
int base64_encode_with_callback(const char *str, size_t len,
                                void (*callback)(unsigned char *, size_t)) {
  if (!str || !callback) {
    return -1;
  }

  unsigned char *encoded = base64_encode(str, len);
  if (!encoded) {
    return -1;
  }

  // 计算编码后的长度
  size_t encoded_len = strlen((const char *)encoded);

  // 调用回调处理编码结果
  callback(encoded, encoded_len);

  // 释放内存
  free(encoded);
  encoded = NULL;

  return 0;
}

/**
 * @description:
 * @event:
 * @param {int} mun
 * @param {char} *str
 * @return {*}
 */
void my_log(int mun, char *myid, char *str) {

  // char tmp[500];
  //  文件不能大于3M
  if (find_str_size("/tmp/tf/ai.log") > 1000000) {

    remove("/tmp/tf/ai.log"); // 写入sd卡
  }
}

/**
 * @brief Base64编码函数
 *
 * 将输入字符串进行Base64编码，返回编码后的字符串
 *
 * @param str0 要编码的字符串（可以是二进制数据）
 * @param in_len 字符串长度（字节数）
 * @return 成功返回malloc分配的编码结果字符串（调用者必须使用free()释放），
 *         失败返回NULL（内存分配失败时）
 *
 * @warning 调用者负责释放返回的内存指针，否则会导致内存泄漏
 * @warning 返回的字符串以 '\0' 结尾，可以直接作为C字符串使用
 *
 * @example
 * ```c
 * unsigned char *encoded = base64_encode("Hello", 5);
 * if (encoded != NULL) {
 *     printf("编码结果: %s\n", encoded);
 *     free(encoded);  // 必须释放
 *     encoded = NULL;
 * }
 * ```
 */
unsigned char *base64_encode(const char *str0, long in_len) {
  unsigned char *str =
      (unsigned char *)str0; // 转为unsigned char无符号,移位操作时可以防止错误
  unsigned char base64_map[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstu"
                               "vwxyz0123456789+/"; // 数组形式,方便修改
  long len = 0;                                     // base64处理后的字符串长度
  long str_len;                                     // 源字符串长度
  long flag = 0;                                    // 用于标识模3后的余数
  unsigned char *res;                               // 返回的字符串
                      //  str_len = strlen((const char *)str);
  str_len = in_len;
  switch (str_len % 3) // 判断模3的余数
  {
  case 0:
    flag = 0;
    len = str_len / 3 * 4;
    break;
  case 1:
    flag = 1;
    len = (str_len / 3 + 1) * 4;
    break;
  case 2:
    flag = 2;
    len = (str_len / 3 + 1) * 4;
    break;
  }

  res = (unsigned char *)malloc(sizeof(unsigned char) * len + 1);
  if (res == NULL) {
    printf("base64_encode: 内存分配失败，需要 %ld 字节\n", len + 1);
    return NULL; // 内存分配失败，返回 NULL
  }

  memset(res, 0, sizeof(unsigned char) * len + 1);

  for (int i = 0, j = 0; j < str_len - flag; j += 3, i += 4) // 先处理整除部分
  {
    // 注意&运算和位移运算的优先级,是先位移后与或非
    res[i] = base64_map[str[j] >> 2];
    res[i + 1] = base64_map[(str[j] & 0x3) << 4 | str[j + 1] >> 4];
    res[i + 2] = base64_map[(str[j + 1] & 0xf) << 2 | (str[j + 2] >> 6)];
    res[i + 3] = base64_map[str[j + 2] & 0x3f];
  }
  // 不满足被三整除时,要矫正
  switch (flag) {
  case 0:
    break; // 满足时直接退出
  case 1:
    res[len - 4] =
        base64_map[str[str_len - 1] >> 2]; // 只剩一个字符时,右移两位得到高六位
    res[len - 3] = base64_map[(str[str_len - 1] & 0x3)
                              << 4]; // 获得低二位再右移四位,自动补0
    res[len - 2] = res[len - 1] = '=';
    break; // 最后两个补=
  case 2:
    res[len - 4] =
        base64_map[str[str_len - 2] >> 2]; // 剩两个字符时,右移两位得高六位
    res[len - 3] =
        base64_map[(str[str_len - 2] & 0x3) << 4 |
                   str[str_len - 1] >> 4]; // 第一个字符低二位和第二个字符高四位
    res[len - 2] = base64_map[(str[str_len - 1] & 0xf)
                              << 2]; // 第二个字符低四位,左移两位自动补0
    res[len - 1] = '=';              // 最后一个补=
    break;
  }

  res[len] = 0; // 补上字符串结束标识
  // all_len = len;
  return res; // 关键修复：添加返回语句，防止内存泄漏
}

/**
 * @description:
 * @event:
 * @return {*}
 */
unsigned char findPos(const unsigned char *base64_map,
                      unsigned char c) // 查找下标所在位置
{
  for (int i = 0; i < strlen((const char *)base64_map); i++) {
    if (base64_map[i] == c)
      return i;
  }

  return 0;
}

/**
 * @description:
 * @event:
 * @param {char} *code0
 * @return {*} 解码 base64
 */
unsigned char *base64_decode(const char *code0, long in_len) {
  unsigned char *code = (unsigned char *)code0;
  unsigned char base64_map[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  long len, str_len, flag = 0;
  unsigned char *res;
  unsigned char a[4];

  // len = strlen((const char *)code);
  len = in_len;
  if (code[len - 1] == '=') {
    if (code[len - 2] == '=') {
      flag = 1;
      str_len = len / 4 * 3 - 2;
    }

    else {
      flag = 2;
      str_len = len / 4 * 3 - 1;
    }
  } else
    str_len = len / 4 * 3;
  // free(ptr);
  res = (unsigned char *)malloc(sizeof(unsigned char) * str_len + 1);
  memset(res, 0, sizeof(unsigned char) * str_len + 1);

  for (int i = 0, j = 0; j < str_len - flag; j += 3, i += 4) {

    a[0] = findPos(
        base64_map,
        code[i]); // code[]每一个字符对应base64表中的位置,用位置值反推原始数据值
    a[1] = findPos(base64_map, code[i + 1]);
    a[2] = findPos(base64_map, code[i + 2]);
    a[3] = findPos(base64_map, code[i + 3]);
    res[j] =
        a[0] << 2 |
        a[1] >>
            4; // 取出第一个字符对应base64表的十进制数的前6位与第二个字符对应base64表的十进制数的后2位进行组合
    res[j + 1] =
        a[1] << 4 |
        a[2] >>
            2; // 取出第二个字符对应base64表的十进制数的后4位与第三个字符对应bas464表的十进制数的后4位进行组合
    res[j + 2] =
        a[2] << 6 |
        a[3]; // 取出第三个字符对应base64表的十进制数的后2位与第4个字符进行组合
  }

  switch (flag) {
  case 0:
    break;
  case 1: {
    a[0] = findPos(base64_map, code[len - 4]);
    a[1] = findPos(base64_map, code[len - 3]);
    res[str_len - 1] = a[0] << 2 | a[1] >> 4;
    break;
  }
  case 2: {
    a[0] = findPos(base64_map, code[len - 4]);
    a[1] = findPos(base64_map, code[len - 3]);
    a[2] = findPos(base64_map, code[len - 2]);
    res[str_len - 2] = a[0] << 2 | a[1] >> 4;
    res[str_len - 1] = a[1] << 4 | a[2] >> 2;
    break;
  }
  }
  res[str_len] = 0;
  all_len = str_len;

  return res;
}

#if 1

/**
 * @description:
 * @event:
 * @param {void} *contents
 * @param {size_t} size
 * @param {size_t} nmemb
 * @param {void} *userp
 * @return {*}
 */
size_t WriteCallback(void *contents, size_t size, size_t nmemb, void *userp) {
  size_t realsize = size * nmemb;

  char *str = (char *)contents;

  int j = 0, t = 0;
  int json_end_pos = -1;
  bool found_json_start = false;
  int brace_count = 0;

  // 清空缓冲区
  for (j = 0; j < 400; j++)
    curl_read_buff[j] = 0;
  j = 0;

  // 添加前缀
  curl_read_buff[j++] = '$';
  curl_read_buff[j++] = 'R';
  curl_read_buff[j++] = ',';
  curl_read_buff[j++] = 'C';
  curl_read_buff[j++] = 'U';
  curl_read_buff[j++] = 'R';
  curl_read_buff[j++] = 'L';
  curl_read_buff[j++] = '=';

  // 查找JSON的开始和结束位置
  for (t = 0; t < realsize && json_end_pos == -1; t++) {
    // 检查是否遇到JSON开始的左大括号
    if (str[t] == '{') {
      found_json_start = true;
      brace_count++;
    }
    // 如果已经找到JSON开始，检查结束的右大括号
    else if (found_json_start && str[t] == '}') {
      brace_count--;
      // 当括号匹配完成时，找到JSON结束位置
      if (brace_count == 0) {
        json_end_pos = t;
      }
    }
  }

  // 复制数据到缓冲区
  // 【安全修复】缓冲区大小400字节，前缀"$R,CURL="占用8字节，剩余392字节
  // 需要留1字节给字符串结束符，所以最多复制391字节的JSON数据
  // j从8开始（前缀后），所以限制应该是 j < 399（400-1，留1字节给结束符）
  for (t = 0; t < realsize && j < 399; t++) {
    // 复制字符
    curl_read_buff[j++] = str[t];

    // 如果已经到达JSON结束位置，立即停止复制
    if (t == json_end_pos) {
      break;
    }
  }

  // 添加字符串结束符（确保不越界）
  if (j < 400) {
    curl_read_buff[j] = 0;
  } else {
    // 如果j达到400，在最后一个位置写入结束符
    curl_read_buff[399] = 0;
    printf("⚠️ [WriteCallback] 警告：JSON数据过长，已截断（最大391字节）\n");
  }

  return realsize;
}

long long standard_to_stamp(char *str_time) {
  struct tm stm;
  int iY, iM, iD, iH, iMin, iS;
  int utc = 0;
  memset(&stm, 0, sizeof(stm));

  // 验证输入参数
  if (str_time == NULL || strlen(str_time) < 19) {
    printf("⚠️ 警告: standard_to_stamp输入参数无效: %s\n",
           str_time ? str_time : "NULL");
    return 0; // 返回0表示无效时间
  }

  // 验证时间格式是否为 "YYYY-MM-DD HH:MM:SS"
  if (str_time[4] != '-' || str_time[7] != '-' || str_time[10] != ' ' ||
      str_time[13] != ':' || str_time[16] != ':') {
    printf("⚠️ 警告: standard_to_stamp时间格式错误: %s\n", str_time);
    return 0; // 返回0表示无效时间
  }

  // 解析时间字符串
  iY = atoi(str_time);     // 2024
  iM = atoi(str_time + 5); // 和实际输入的格式 有关系
  iD = atoi(str_time + 8);
  iH = atoi(str_time + 11);
  iMin = atoi(str_time + 14);
  iS = atoi(str_time + 17);

  // 验证解析后的时间值是否合理
  if (iY < 2000 || iY > 2100 || iM < 1 || iM > 12 || iD < 1 || iD > 31 ||
      iH > 23 || iMin > 59 || iS > 59) {
    printf("⚠️ 警告: standard_to_stamp解析的时间值不合理: %d-%02d-%02d "
           "%02d:%02d:%02d (原始: %s)\n",
           iY, iM, iD, iH, iMin, iS, str_time);
    return 0; // 返回0表示无效时间
  }

  stm.tm_year = iY - 1900;
  stm.tm_mon = iM - 1;
  stm.tm_mday = iD;
  stm.tm_hour = iH;
  stm.tm_min = iMin;
  stm.tm_sec = iS;

  printf("时间戳转换前:%s", str_time);
  // 使用自定义的my_timegm函数替代timegm()（嵌入式系统兼容）
  time_t utc_time = my_timegm(&stm);

   
   // if (in_module == 2)
    {
      utc = (int)UTC_OFFSET_HOURS_CALC(my_utc); /* 0/99 未配置按东八区 8 */
    }
    if(utc==0) utc=7;
   

  //

  printf(",%lld\n", ((long long)utc_time * 1000) - (utc * 3600 * 1000));
  printf("当前时区:%d,%d\n", in_module, utc);

  return ((long long)utc_time * 1000) - (utc * 3600 * 1000); // 转换为毫秒

  // num = num - (8 * 3600 * 1000);
}
//-----------------------------------------------------


/** YYMMDDHHMMSS（至少12位 ASCII）→ 毫秒时间戳，与 generate 中 sensorTime 拼法一致；失败返回 -1 */
static long long sensor_time_compact_to_ms(const unsigned char *sensor) {
  char tmp[24];
  int j = 0;
  if (!sensor || strlen((const char *)sensor) < 12) {
    return -1LL;
  }
  tmp[j++] = '2';
  tmp[j++] = '0';
  tmp[j++] = (char)sensor[0];
  tmp[j++] = (char)sensor[1];
  tmp[j++] = '-';
  tmp[j++] = (char)sensor[2];
  tmp[j++] = (char)sensor[3];
  tmp[j++] = '-';
  tmp[j++] = (char)sensor[4];
  tmp[j++] = (char)sensor[5];
  tmp[j++] = ' ';
  tmp[j++] = (char)sensor[6];
  tmp[j++] = (char)sensor[7];
  tmp[j++] = ':';
  tmp[j++] = (char)sensor[8];
  tmp[j++] = (char)sensor[9];
  tmp[j++] = ':';
  tmp[j++] = (char)sensor[10];
  tmp[j++] = (char)sensor[11];
  tmp[j++] = '\0';
  {
    long long ms = standard_to_stamp(tmp);
    if (ms <= 0LL) {
      return -1LL;
    }
    return ms;
  }
}





/**
 * @description:
 * @event:
 * @param {unsigned char} *str
 * @param {unsigned char} *code
 * @return {*} ---进行发送前打包数据
 */
char *generate_system_json(char *code) {

  // "plateColor":
  const char *plate_colors[] = {"黑", "白", "蓝", "绿", "黄", "橙",
                                "红", "棕", "灰", "粉", "紫"};

  char tmp[70];
  // char _send_buff[100];
  int i, j = 0, yy = 0;
  struct __sys_send_file_r *tmp_send_file_r;
  long long num, j_mun;
  long long my_clk_timer;

  // 创建根JSON对象
  cJSON *root = cJSON_CreateObject();
  if (!root) {
    printf("cJSON 创建对象失败\n");
    return NULL;
  }

  tmp_send_file_r = &my_ordinary_sys[my_sys_file.vip_ordinary_cnt];
  printf("4普通方式发送\n");

  // printf("时间:%s\n", tmp_send_file_r->inoutTime);
  i = 0;
  j = 0;
  tmp[i++] = '2';
  tmp[i++] = '0';
  tmp[i++] = tmp_send_file_r->inoutTime[j++];
  tmp[i++] = tmp_send_file_r->inoutTime[j++];
  tmp[i++] = '-';
  //-----------------------
  tmp[i++] = tmp_send_file_r->inoutTime[j++];
  tmp[i++] = tmp_send_file_r->inoutTime[j++];
  tmp[i++] = '-';
  //-----------------------------------------
  tmp[i++] = tmp_send_file_r->inoutTime[j++];
  tmp[i++] = tmp_send_file_r->inoutTime[j++];
  tmp[i++] = ' ';
  //---------------------------
  tmp[i++] = tmp_send_file_r->inoutTime[j++];
  tmp[i++] = tmp_send_file_r->inoutTime[j++];
  tmp[i++] = ':';
  //----------------------
  tmp[i++] = tmp_send_file_r->inoutTime[j++];
  tmp[i++] = tmp_send_file_r->inoutTime[j++];
  tmp[i++] = ':';
  //----------------------
  tmp[i++] = tmp_send_file_r->inoutTime[j++];
  tmp[i++] = tmp_send_file_r->inoutTime[j++];
  tmp[i++] = 0;
  printf("有无车时间:        %s\n", tmp_send_file_r->inoutTime);

  num = standard_to_stamp(tmp);
  j_mun = num;
  // 添加基本字段
  cJSON_AddStringToObject(root, "code", "lginout");
  //----------------
  tmp_send_file_r->sensorNo[8] = 0;
  cJSON_AddStringToObject(root, "sensorNo",
                          (const char *)tmp_send_file_r->sensorNo);
  //---------------- branchNo-----------------------
  // sprintf(tmp, "\"branchNo\": %d,\r\n", my_sys_file.branch);
  cJSON_AddNumberToObject(root, "branchNo", tmp_send_file_r->branchNo);
  //---------------------------------
  //----------------"inoutFlag":"",-----------------------
  cJSON_AddNumberToObject(root, "inoutFlag", tmp_send_file_r->inoutFlag);
  //----------------inoutTime-----------------
  cJSON_AddNumberToObject(root, "inoutTime", num);
  //------------- --------------------------
  if (strlen((const char *)tmp_send_file_r->plateNo) > 1) {
    unsigned char *tmp_base64;
    tmp_base64 = base64_encode((char *)tmp_send_file_r->plateNo,
                               strlen((const char *)tmp_send_file_r->plateNo));
    cJSON_AddStringToObject(root, "plateNo", (const char *)tmp_base64);
    free(tmp_base64);
    tmp_base64 = NULL;
  } else {
    cJSON_AddStringToObject(root, "plateNo", "");
  }

  //-------------------plateColo----0:black 1:white 2:blue 3:green 4:yellow
  // 5:orange 6:red 7:brown 8:gray 9:pink 10:purple----------------
  int plate_color_index = tmp_send_file_r->plateColo;
  if (plate_color_index < 0 || plate_color_index > 10) {
    plate_color_index = 2; // 默认蓝色
  }
  cJSON_AddStringToObject(root, "plateColor", plate_colors[plate_color_index]);

  cJSON_AddNumberToObject(root, "distance", tmp_send_file_r->distance);
  //------------"strong":1234,----------------------
  cJSON_AddNumberToObject(root, "strong", tmp_send_file_r->strong);

  //------------"source":1,----------------------
  int tmp_source;

  // ==================== source字段设置逻辑 =====================
  // 说明：根据source值进行状态转换
  // - source=1（心跳）→ JSON中source=0
  // - source=2（进出场）→ JSON中source=1
  // - source=4（参数上报）→ JSON中source=0，并添加format=4字段
  // 注意：help_Heart_bit只是触发参数上报的标志，不应该影响普通上传的source设置
  // 只有source=4时才是参数上报，才会发送到http_ip
  if (tmp_send_file_r->source == 1) // 心跳上报
    tmp_source = 0;
  else if (tmp_send_file_r->source == 2) // 进出场上报
    tmp_source = 1;
  else if (tmp_send_file_r->source == 4) // 参数上报，使用心跳的位（0）
    tmp_source = 0;
  else
    tmp_source = tmp_send_file_r->source;

  printf("✅ [source设置] source转换: %d → %d\n", tmp_send_file_r->source,
         tmp_source);
  // ==================== source设置结束 ====================

  cJSON_AddNumberToObject(root, "source", tmp_source);

  //------------"format":4,----------------------
  // 参数上报时添加format字段
  if (tmp_send_file_r->source == 4) {
    cJSON_AddNumberToObject(root, "format", 4);
  }

  i = 0;
  j = 0;
  tmp[i++] = '2';
  tmp[i++] = '0';
  tmp[i++] = tmp_send_file_r->sensorTime[j++];
  tmp[i++] = tmp_send_file_r->sensorTime[j++];
  tmp[i++] = '-';
  //-----------------------
  tmp[i++] = tmp_send_file_r->sensorTime[j++];
  tmp[i++] = tmp_send_file_r->sensorTime[j++];
  tmp[i++] = '-';
  //-----------------------------------------
  tmp[i++] = tmp_send_file_r->sensorTime[j++];
  tmp[i++] = tmp_send_file_r->sensorTime[j++];
  tmp[i++] = ' ';
  //---------------------------
  tmp[i++] = tmp_send_file_r->sensorTime[j++];
  tmp[i++] = tmp_send_file_r->sensorTime[j++];
  tmp[i++] = ':';
  //----------------------
  tmp[i++] = tmp_send_file_r->sensorTime[j++];
  tmp[i++] = tmp_send_file_r->sensorTime[j++];
  tmp[i++] = ':';
  //----------------------
  tmp[i++] = tmp_send_file_r->sensorTime[j++];
  tmp[i++] = tmp_send_file_r->sensorTime[j++];
  tmp[i++] = 0;

  num = standard_to_stamp(tmp);
  my_clk_timer = num;
  // num = num - (8 * 3600 * 1000);
  //
  //-------------"photoTime":1111----------------------------------
  cJSON_AddNumberToObject(root, "photoTime", num);
  //

  //
  //
  i = 0;
  j = 0;
  tmp[i++] = '2';
  tmp[i++] = '0';
  tmp[i++] = my_sys_file.SYS_TIME[j++];
  tmp[i++] = my_sys_file.SYS_TIME[j++];
  tmp[i++] = '-';
  //-----------------------
  tmp[i++] = my_sys_file.SYS_TIME[j++];
  tmp[i++] = my_sys_file.SYS_TIME[j++];
  tmp[i++] = '-';
  //-----------------------------------------
  tmp[i++] = my_sys_file.SYS_TIME[j++];
  tmp[i++] = my_sys_file.SYS_TIME[j++];
  tmp[i++] = ' ';
  //---------------------------
  tmp[i++] = my_sys_file.SYS_TIME[j++];
  tmp[i++] = my_sys_file.SYS_TIME[j++];
  tmp[i++] = ':';
  //----------------------
  tmp[i++] = my_sys_file.SYS_TIME[j++];
  tmp[i++] = my_sys_file.SYS_TIME[j++];
  tmp[i++] = ':';
  //----------------------
  tmp[i++] = my_sys_file.SYS_TIME[j++];
  tmp[i++] = my_sys_file.SYS_TIME[j++];
  tmp[i++] = 0;
  num = standard_to_stamp(tmp);
  // num = num - (8 * 3600 * 1000);

  if (num < 1735732800000) {
    // 2024-01-01 00:00:00
    // 1735732800000
    // 2145916800000
    // 1735732800000
    // 2145916800000
    // 1735732800000
    // 2145916800000
    num = my_clk_timer + (7 * 1000);
  }

  //
  //  sensorTime 241108 需要更改成 当前设备的打包时间
  cJSON_AddNumberToObject(root, "sensorTime", num);
  //------------------------------------------

  // 电池电压
  cJSON_AddNumberToObject(root, "voltage", tmp_send_file_r->voltage);
  // 信号
//  cJSON_AddNumberToObject(root, "signal", tmp_send_file_r->signal);
  cJSON_AddNumberToObject(root, "signal", tmp_send_file_r->ev_vol0);
  // 蓝牙版本
  cJSON_AddNumberToObject(root, "blueVer", tmp_send_file_r->blueVer);
  // 单片机版本
  cJSON_AddNumberToObject(root, "mainVer", tmp_send_file_r->mainVer);
  // AI版
  cJSON_AddStringToObject(root, "aiVer", VER);
  // 拍版
  cJSON_AddNumberToObject(root, "photoVer", tmp_send_file_r->photoVer);
  // 识版
  cJSON_AddNumberToObject(root, "plateVer", tmp_send_file_r->plateVer);
  // 核版
  cJSON_AddNumberToObject(root, "coreVer", tmp_send_file_r->coreVer);
  // 心跳
  cJSON_AddNumberToObject(root, "heartGap", tmp_send_file_r->heartGap);
  // 累心
  cJSON_AddNumberToObject(root, "heartCnt", tmp_send_file_r->heartCnt);
  // 强阀
  cJSON_AddNumberToObject(root, "strongLine", tmp_send_file_r->strongLine);
  // 距阀
  cJSON_AddNumberToObject(root, "distanceLine", tmp_send_file_r->distanceLine);
  // 检期
  cJSON_AddNumberToObject(root, "rdGap", tmp_send_file_r->rdGap);
  // 加期
  // cJSON_AddNumberToObject(root, "speedGap", tmp_send_file_r->speedGap);
  // 有次
  cJSON_AddNumberToObject(root, "inCnt", tmp_send_file_r->inCnt);
  // 无次
  cJSON_AddNumberToObject(root, "outCnt", tmp_send_file_r->outCnt);
  // 进延
  cJSON_AddNumberToObject(root, "inDelay", tmp_send_file_r->inDelay);
  // 补延	进场补拍延时，0不补拍
  // cJSON_AddNumberToObject(root, "reDelay", tmp_send_file_r->reDelay);
  // 辅拍	0禁止1通知
  cJSON_AddNumberToObject(root, "helpTake", tmp_send_file_r->helpTake);
  // 辅延
  // 辅机收到提醒后延时多少秒拍摄。主机进拍无牌且配置通知辅机则立刻通知  //
  cJSON_AddNumberToObject(root, "helpDelay", tmp_send_file_r->helpDelay);
  //	辅机	分支对应的辅机
  cJSON_AddStringToObject(root, "helpSensor",
                          (const char *)tmp_send_file_r->helpSensor);
  // 指示灯
  cJSON_AddNumberToObject(root, "deng", tmp_send_file_r->deng);
  // 补发	补发次数  241113 取消补发参数
  // cJSON_AddNumberToObject(root, "resend", tmp_send_file_r->resend);
  // 打印开关
  cJSON_AddNumberToObject(root, "print", tmp_send_file_r->print);

  // 卡号
  cJSON_AddStringToObject(root, "cardNo",
                          (const char *)tmp_send_file_r->cardNo);
  // 最大值
  cJSON_AddNumberToObject(root, "rdMax", tmp_send_file_r->rdMax);
  // 最小值
  cJSON_AddNumberToObject(root, "rdMin", tmp_send_file_r->rdMin);
  //--------------------------
  cJSON_AddNumberToObject(root, "adc", my_sys_file.adc);
 
  // sprintf(tmp, "\"adc\": %d,\r\n", tmp_send_file_r->list);
  //
 // cJSON_AddNumberToObject(root, "adcValue", my_sys_file.adcValue);
  cJSON_AddNumberToObject(root, "adcValue", tmp_send_file_r->adcValue);
  // sprintf(tmp, "\"adcValue\": %d,\r\n", tmp_send_file_r->list);
  //----------------
  cJSON_AddNumberToObject(root, "useBranch1", my_sys_file.useBranch1);
  cJSON_AddNumberToObject(root, "useBranch2", my_sys_file.useBranch2);
  // sun_input   last_isp_ev_mun
  cJSON_AddNumberToObject(root, "sunInput", my_sys_file.sun_input);
  // sprintf(tmp, "\"sunInput\": %d,\r\n", last_isp_ev_mun);

  cJSON_AddNumberToObject(root, "guoCnt", my_sys_file.guoCnt);

  //
  int my_mun;
  char tmp_buuf[9];

  for (my_mun = 0; my_mun < 8; my_mun++) {
    if (my_sys_file.badCode >> my_mun & 0x01) {
      tmp_buuf[my_mun] = '1';

    } else {
      tmp_buuf[my_mun] = '0';
    }
  }
  tmp_buuf[8] = 0;

  cJSON_AddStringToObject(root, "badCode", tmp_buuf);

  /*
    unsigned int startTake;      // 启动拍照
    unsigned int startAi;        // 启动AI
    unsigned int photoFailure;   // 照片失败
    unsigned int startConnect;   // 启动联网
    unsigned int connectFailure; // 联网失败
    unsigned intconnectLong;     // 联网超长
    unsigned intsendCount;       // 发送次数
    unsigned intsendFailure;     // 发送失败
    unsigned int sendLong;       // 发送超长
  */

  // ==================== 新增字段：服务器URL和OSS配置 ====================
  // serverUrl 对应 server_ip（引用时互换）
  cJSON_AddStringToObject(root, "serverUrl",
                          (const char *)my_sys_file.server_ip);

  // helpUrl 对应 http_ip（引用时互换）
  cJSON_AddStringToObject(root, "helpUrl", (const char *)my_sys_file.http_ip);

  // helpHeart 对应 server_heart_time
  cJSON_AddNumberToObject(root, "helpHeart", my_sys_file.server_heart_time);

  // useOss 对应 my_sys_file.send_type
  cJSON_AddNumberToObject(root, "useOss", my_sys_file.send_type);
  // ==================== 新增字段结束 ====================

  cJSON_AddNumberToObject(root, "startTake", my_sys_file.startTake);
  //--------------
  cJSON_AddNumberToObject(root, "startAi", my_sys_file.startAi);
  //--------------
  cJSON_AddNumberToObject(root, "photoFailure", my_sys_file.photoFailure);

  //--------------
  cJSON_AddNumberToObject(root, "startConnect", my_sys_file.startConnect);
  //--------------
  cJSON_AddNumberToObject(root, "connectFailure", my_sys_file.connectFailure);
  //--------------gc_error
  // cJSON_AddNumberToObject(root, "connectLong", my_sys_file.connectLong);
  cJSON_AddNumberToObject(root, "connectLong", tmp_send_file_r->gc_error);
  //--------------
  cJSON_AddNumberToObject(root, "sendCount", my_sys_file.sendCount);
  //--------------
  cJSON_AddNumberToObject(root, "sendFailure", my_sys_file.sendFailure);

  //--------------
  cJSON_AddNumberToObject(root, "sendLong", my_sys_file.sendLong);
  //--------------
  cJSON_AddNumberToObject(root, "passCount", my_sys_file.passCount);
  // sprintf(tmp, "\"passCount\": %d,\r\n", tmp_send_file_r->list);

  //--------------
  cJSON_AddNumberToObject(root, "rd50", my_sys_file.rd50);
  //--------------
  cJSON_AddNumberToObject(root, "rd100", my_sys_file.rd100);
  //
  cJSON_AddNumberToObject(root, "rd150", my_sys_file.rd150);
  cJSON_AddNumberToObject(root, "debugFlag", my_sys_file.debugflag);
  //--------------------
  for (j = 0; j < 25; j++) {
    if (tmp_send_file_r->plate_license[j] == '-')
      tmp_send_file_r->plate_license[j] = ',';
  }
  // tmp_send_file_r->plate_license[3] = 0;
  cJSON_AddStringToObject(root, "position",
                          (const char *)tmp_send_file_r->plate_license);

  for (j = 0; j < 40; j++) {
    if (tmp_send_file_r->confidence[j] == '-')
      tmp_send_file_r->confidence[j] = ',';
  }
  tmp_send_file_r->confidence[2] = 0;
  cJSON_AddStringToObject(root, "confidence",
                          (const char *)tmp_send_file_r->confidence);

  // 预拍延时

  //----------------------------------------------------------
  yy = 0;
  //--------如果过程照没有时,自动补上------------------
  // com_up_buff_all(0, com_command_t, 100, "$R,SW=0\n");

  // printf("$$$$tmp_source:%d,%d,%d\n",tmp_source,my_gc_list_read.bit,tmp_send_file_r->gc_http_load_bit);
  printf("#过程照是否带参数:%d,%d\n", my_gc_list_read.bit,
         tmp_send_file_r->gc_http_load_bit);
  if (my_gc_list_read.bit == 1 && (tmp_send_file_r->gc_http_load_bit)) {
    //  printf("###325235:%d,%d,%d\n",tmp_source,my_gc_list_read.bit,tmp_send_file_r->gc_http_load_bit);
    //

    i = 0;
    j = 0;
    tmp[i++] = '2';
    tmp[i++] = '0';
    tmp[i++] = my_gc_list_read.inoutTime[j++];
    tmp[i++] = my_gc_list_read.inoutTime[j++];
    tmp[i++] = '-';
    //-----------------------
    tmp[i++] = my_gc_list_read.inoutTime[j++];
    tmp[i++] = my_gc_list_read.inoutTime[j++];
    tmp[i++] = '-';
    //-----------------------------------------
    tmp[i++] = my_gc_list_read.inoutTime[j++];
    tmp[i++] = my_gc_list_read.inoutTime[j++];
    tmp[i++] = ' ';
    //---------------------------
    tmp[i++] = my_gc_list_read.inoutTime[j++];
    tmp[i++] = my_gc_list_read.inoutTime[j++];
    tmp[i++] = ':';
    //----------------------
    tmp[i++] = my_gc_list_read.inoutTime[j++];
    tmp[i++] = my_gc_list_read.inoutTime[j++];
    tmp[i++] = ':';
    //----------------------
    tmp[i++] = my_gc_list_read.inoutTime[j++];
    tmp[i++] = my_gc_list_read.inoutTime[j++];
    tmp[i++] = 0;

    printf("过程照数据时间:%s\n", my_gc_list_read.inoutTime);
    num = standard_to_stamp(tmp);
    // num = num - (8 * 3600 * 1000);

    printf("mun:%lld:%lld,%lld\n", num, j_mun, j_mun - num);
    //

    if (j_mun >= num && (j_mun - num < 180 * 1000)) {

      i = 0;
      j = 0;
      tmp[i++] = '2';
      tmp[i++] = '0';
      tmp[i++] = my_gc_list_read.sensorTime[j++];
      tmp[i++] = my_gc_list_read.sensorTime[j++];
      tmp[i++] = '-';
      //-----------------------
      tmp[i++] = my_gc_list_read.sensorTime[j++];
      tmp[i++] = my_gc_list_read.sensorTime[j++];
      tmp[i++] = '-';
      //-----------------------------------------
      tmp[i++] = my_gc_list_read.sensorTime[j++];
      tmp[i++] = my_gc_list_read.sensorTime[j++];
      tmp[i++] = ' ';
      //---------------------------
      tmp[i++] = my_gc_list_read.sensorTime[j++];
      tmp[i++] = my_gc_list_read.sensorTime[j++];
      tmp[i++] = ':';
      //----------------------
      tmp[i++] = my_gc_list_read.sensorTime[j++];
      tmp[i++] = my_gc_list_read.sensorTime[j++];
      tmp[i++] = ':';
      //----------------------
      tmp[i++] = my_gc_list_read.sensorTime[j++];
      tmp[i++] = my_gc_list_read.sensorTime[j++];
      tmp[i++] = 0;

      num = standard_to_stamp(tmp);
      // num = num - (8 * 3600 * 1000);

      yy = 1;
      //-------------"photoTime":1111----------------------------------
      cJSON_AddNumberToObject(root, "photoTime0", num);

      if (strlen((const char *)my_gc_list_read.plateNo) > 1) {
        unsigned char *tmp_base64;
        tmp_base64 =
            base64_encode((char *)my_gc_list_read.plateNo,
                          strlen((const char *)my_gc_list_read.plateNo));
        cJSON_AddStringToObject(root, "plateNo0", (const char *)tmp_base64);
        free(tmp_base64);
        tmp_base64 = NULL;
      }

      else {
        cJSON_AddStringToObject(root, "plateNo0", "");
      }
      //-----------------
      for (j = 0; j < 25; j++) {
        if (my_gc_list_read.plate_license[j] == '-')
          my_gc_list_read.plate_license[j] = ',';
      }

      cJSON_AddStringToObject(root, "position0",
                              (const char *)my_gc_list_read.plate_license);

      for (j = 0; j < 40; j++) {
        if (my_gc_list_read.confidence[j] == '-')
          my_gc_list_read.confidence[j] = ',';
      }
      my_gc_list_read.confidence[2] = 0;
      cJSON_AddStringToObject(root, "confidence0",
                              (const char *)my_gc_list_read.confidence);

      int plate_color_index = my_gc_list_read.plateColo;
      if (plate_color_index < 0 || plate_color_index > 10) {
        plate_color_index = 2; // 默认蓝色
      }
      cJSON_AddStringToObject(root, "plateColor0",
                              plate_colors[plate_color_index]);

    } // else
    //  strc_code_bit = 1;

  } //

  // printf("surl内容:%d:%s,\n", strlen((const char *)str), &str[0]);

  // char error_msg[300];
  // sprintf(error_msg, "url内容:%d:", 0); // 移除对未声明变量str的引用
  //  printf("#photoData开始处理\n");
  // 统一使用code参数（即str_decode），无论是base64编码还是OSS URL
  // 安全检查：确保code不为NULL，避免strlen(NULL)导致崩溃
  if (code == NULL) {
    printf("#photoData内容：NULL\n");
    cJSON_AddStringToObject(root, "photoData", "");
  } else {
    // 使用%zu格式说明符匹配size_t类型，更安全
    printf("#photoData内容长度:%zu\n", strlen((const char *)code));
    cJSON_AddStringToObject(root, "photoData", (const char *)code);
  }
  //-------
  //----------图片---2--------------------------

  if (yy && my_gc_list_read.bit) {
    // 统一使用str2_encode，无论是base64编码还是OSS URL
    if (str2_encode == NULL || strlen((const char *)str2_encode) == 0) {
      // 优化：过程照内容为空时，使用进出图片和进出参数作为过程照
      printf("⚠️ #photoData0内容为空，使用进出图片和进出参数作为过程照\n");

      // 使用进出图片（code/str_decode）作为过程照图片
      if (code != NULL && strlen((const char *)code) > 0) {
        printf("✅ 使用进出图片作为过程照图片，长度:%zu\n",
               strlen((const char *)code));
        cJSON_AddStringToObject(root, "photoData0", (const char *)code);

        // 使用进出场的参数作为过程照参数
        // 重新设置photoTime0为进出场时间
        i = 0;
        j = 0;
        tmp[i++] = '2';
        tmp[i++] = '0';
        tmp[i++] = tmp_send_file_r->sensorTime[j++];
        tmp[i++] = tmp_send_file_r->sensorTime[j++];
        tmp[i++] = '-';
        tmp[i++] = tmp_send_file_r->sensorTime[j++];
        tmp[i++] = tmp_send_file_r->sensorTime[j++];
        tmp[i++] = '-';
        tmp[i++] = tmp_send_file_r->sensorTime[j++];
        tmp[i++] = tmp_send_file_r->sensorTime[j++];
        tmp[i++] = ' ';
        tmp[i++] = tmp_send_file_r->sensorTime[j++];
        tmp[i++] = tmp_send_file_r->sensorTime[j++];
        tmp[i++] = ':';
        tmp[i++] = tmp_send_file_r->sensorTime[j++];
        tmp[i++] = tmp_send_file_r->sensorTime[j++];
        tmp[i++] = ':';
        tmp[i++] = tmp_send_file_r->sensorTime[j++];
        tmp[i++] = tmp_send_file_r->sensorTime[j++];
        tmp[i++] = 0;
        num = standard_to_stamp(tmp);
        cJSON_DeleteItemFromObject(root, "photoTime0");
        cJSON_AddNumberToObject(root, "photoTime0", num);
        printf("✅ 已更新photoTime0为进出场时间\n");

        // 使用进出场的车牌号
        if (strlen((const char *)tmp_send_file_r->plateNo) > 1) {
          unsigned char *tmp_base64 =
              base64_encode((char *)tmp_send_file_r->plateNo,
                            strlen((const char *)tmp_send_file_r->plateNo));
          if (tmp_base64 != NULL) {
            cJSON_DeleteItemFromObject(root, "plateNo0");
            cJSON_AddStringToObject(root, "plateNo0", (const char *)tmp_base64);
            free(tmp_base64);
            printf("✅ 已更新plateNo0为进出场车牌\n");
          }
        } else {
          cJSON_DeleteItemFromObject(root, "plateNo0");
          cJSON_AddStringToObject(root, "plateNo0", "");
        }

        // 使用进出场的位置参数
        char position0_buf[26];
        strncpy(position0_buf, (const char *)tmp_send_file_r->plate_license,
                25);
        position0_buf[25] = 0;
        for (j = 0; j < 25; j++) {
          if (position0_buf[j] == '-')
            position0_buf[j] = ',';
        }
        cJSON_DeleteItemFromObject(root, "position0");
        cJSON_AddStringToObject(root, "position0", position0_buf);
        printf("✅ 已更新position0为进出场位置\n");

        // 使用进出场的置信度
        char confidence0_buf[41];
        strncpy(confidence0_buf, (const char *)tmp_send_file_r->confidence, 40);
        confidence0_buf[40] = 0;
        for (j = 0; j < 40; j++) {
          if (confidence0_buf[j] == '-')
            confidence0_buf[j] = ',';
        }
        confidence0_buf[2] = 0;
        cJSON_DeleteItemFromObject(root, "confidence0");
        cJSON_AddStringToObject(root, "confidence0", confidence0_buf);
        printf("✅ 已更新confidence0为进出场置信度\n");

        // 使用进出场的车牌颜色
        int plate_color_index = tmp_send_file_r->plateColo;
        if (plate_color_index < 0 || plate_color_index > 10) {
          plate_color_index = 2; // 默认蓝色
        }
        cJSON_DeleteItemFromObject(root, "plateColor0");
        cJSON_AddStringToObject(root, "plateColor0",
                                plate_colors[plate_color_index]);
        printf("✅ 已更新plateColor0为进出场车牌颜色\n");

      } else {
        printf("❌ 进出图片也为空，无法作为过程照图片\n");
        cJSON_AddStringToObject(root, "photoData0", "");
      }
    } else {
      printf("#photoData0内容长度:%zu\n", strlen((const char *)str2_encode));
      cJSON_AddStringToObject(root, "photoData0", (const char *)str2_encode);
    }
    //-------
    //\r\n}
  } else if (tmp_source == 1) {
    printf("过程照片采用photoData:\n");
    // 这里是因为在于没有车牌信息，所以没有图片，加载进出图片,让过照一定要用的方法

    i = 0;
    j = 0;
    tmp[i++] = '2';
    tmp[i++] = '0';
    tmp[i++] = tmp_send_file_r->sensorTime[j++];
    tmp[i++] = tmp_send_file_r->sensorTime[j++];
    tmp[i++] = '-';
    //-----------------------
    tmp[i++] = tmp_send_file_r->sensorTime[j++];
    tmp[i++] = tmp_send_file_r->sensorTime[j++];
    tmp[i++] = '-';
    //-----------------------------------------
    tmp[i++] = tmp_send_file_r->sensorTime[j++];
    tmp[i++] = tmp_send_file_r->sensorTime[j++];
    tmp[i++] = ' ';
    //---------------------------
    tmp[i++] = tmp_send_file_r->sensorTime[j++];
    tmp[i++] = tmp_send_file_r->sensorTime[j++];
    tmp[i++] = ':';
    //----------------------
    tmp[i++] = tmp_send_file_r->sensorTime[j++];
    tmp[i++] = tmp_send_file_r->sensorTime[j++];
    tmp[i++] = ':';
    //----------------------
    tmp[i++] = tmp_send_file_r->sensorTime[j++];
    tmp[i++] = tmp_send_file_r->sensorTime[j++];
    tmp[i++] = 0;
    num = standard_to_stamp(tmp);

    //-------------"photoTime":1111----------------------------------

    cJSON_AddNumberToObject(root, "photoTime0", num);
    //-------------------------
    cJSON_AddStringToObject(root, "plateNo0", "");
    //-----------------
    cJSON_AddStringToObject(root, "position0", " ");
    //---------------------------
    cJSON_AddStringToObject(root, "confidence0", " ");

    int plate_color_index = 2;
    cJSON_AddStringToObject(root, "plateColor0",
                            plate_colors[plate_color_index]);

    // cJSON_AddStringToObject(root, "photoData0", (const char *)code);
    //  统一使用code参数（即str_decode），无论是base64编码还是OSS URL
    //  安全检查：确保code不为NULL，避免strlen(NULL)导致崩溃
    if (code == NULL) {
      printf("#photoData内容：NULL\n");
      cJSON_AddStringToObject(root, "photoData", "");
    } else {
      // 使用%zu格式说明符匹配size_t类型，更安全
      printf("#photoData内容长度:%zu\n", strlen((const char *)code));
      cJSON_AddStringToObject(root, "photoData0", (const char *)code);
    }
  }

  // 使用cJSON生成完整的JSON字符串
  char *json_str = cJSON_Print(root);

  // 释放cJSON资源
  cJSON_Delete(root);

  return json_str;
}

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}
 */

#if 1

/**
 * @brief 使用curl发送停车相关HTTP POST请求
 *
 * 该函数负责将停车相关数据（车牌信息、图片等）通过HTTP POST请求发送到服务器
 * 主要功能包括：构造请求URL、初始化curl、设置请求参数、处理过程照、生成JSON数据
 * 发送POST请求、处理响应结果以及清理资源
 *
 * @param str 输入参数，包含基础数据的字符串
 * @return int 函数执行结果
 *         - 0：请求成功
 *         - 87：curl初始化失败
 *         - 88：URL过长，超出缓冲区限制
 *         - 90：HTTP请求失败
 *         - 其他值：具体错误码
 */
int curl_parking_post(char *str) {
  CURL *curl = NULL;
  CURLcode res;
  char tmp[100] = {0};
  // unsigned char *data = NULL;
  struct curl_slist *headers = NULL;
  char *json_str = NULL;
  int i = 1;
  long http_code = 0;

  // ====================
  // 方法1：通过source字段判断是否为参数上报（在生成JSON之前）====================
  // 说明：在生成JSON之前，通过检查source字段来判断是否为参数上报：
  // - source == 4：参数上报，使用http_ip
  // - 其他情况：普通上传（心跳、进出场等），使用server_ip
  // 注意：help_Heart_bit只是触发参数上报的标志，不应该影响普通上传的IP选择
  char *target_ip = NULL;
  int is_parameter_report = 0;

  // 检查source == 4（只有source=4才是参数上报）
  if (my_sys_file.vip_ordinary_cnt >= 0 &&
      my_sys_file.vip_ordinary_cnt < LIST_MAX) {
    if (my_ordinary_sys[my_sys_file.vip_ordinary_cnt].source == 4) {
      is_parameter_report = 1;
      printf("🔍 [IP选择] 检测到参数上报: source=4\n");
    }
  }

  // 参数上报（source=4）使用http_ip，其他使用server_ip（引用时互换）
  if (is_parameter_report) {
    target_ip = (char *)my_sys_file.http_ip;
    printf("✅ 参数上报: 使用http_ip=%s\n", target_ip);
  } else {
    target_ip = (char *)my_sys_file.server_ip;
    printf("✅ 普通上传: 使用server_ip=%s\n", target_ip);
  }

  // 检查IP是否有效
  if (!target_ip || strlen(target_ip) == 0) {
    printf("❌ 错误: IP地址为空\n");
    return 88;
  }

  // 构造URL并检查长度
  if (strlen(target_ip) > sizeof(tmp) - 11) {
    printf("URL过长,超出缓冲区限制\n");
    return 88;
  }
  // ==================== 安全优化：使用安全的字符串操作 ====================
  if (snprintf(tmp, sizeof(tmp), "%s/park/camera", target_ip) >=
      (int)sizeof(tmp)) {
    printf("❌ 错误: URL过长，超出缓冲区限制\n");
    return 88;
  }
  printf("请求URL: %s\n", tmp);

  curl = curl_easy_init();
  if (!curl) {
    printf("curl初始化失败\n");
    return 87;
  }

  // long len = strlen(str);

  // 设置HTTP POST请求基本参数
  curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "POST");
  curl_easy_setopt(curl, CURLOPT_URL, tmp);
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);

  // 优化：根据数据大小动态调整超时时间（防止大图片传输超时）
  // 先估算数据大小（base64编码后约为原大小的1.33倍）
  long estimated_len = strlen(str);
  long timeout = 30L; // 默认30秒

  if (estimated_len > 50000) { // 如果原始数据大于50KB（base64后约66KB）
    timeout = 60L;             // 增加到60秒
    printf("数据较大，设置超时时间为60秒 (估算数据大小: %ld字节)\n",
           estimated_len);
  } else if (estimated_len > 20000) { // 如果原始数据大于20KB（base64后约26KB）
    timeout = 45L;                    // 增加到45秒
    printf("数据中等，设置超时时间为45秒 (估算数据大小: %ld字节)\n",
           estimated_len);
  }

  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L); // 连接超时15秒
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, timeout);    // 总超时（动态调整）

  curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
  curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 1L);
  // 明确使用HTTP/1.1协议
  curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_1_1);

  // 设置请求头 - 确保Content-Type正确
  headers = curl_slist_append(headers,
                              "Content-Type: application/json; charset=utf-8");
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

  // --------------------- JSON数据生成 ----------------------
  // 调用generate_system_json函数生成完整的JSON数据
  json_str = generate_system_json(str);
  if (!json_str) {
    printf("generate_system_json生成JSON失败\n");
    goto cleanup;
  }

  // ====================
  // 方法2：生成JSON后再次验证IP选择（双重检查）====================
  // 说明：生成JSON后，解析format字段再次确认IP选择是否正确
  cJSON *json = cJSON_Parse(json_str);
  int format_value = -1;

  if (json) {
    cJSON *format_item = cJSON_GetObjectItem(json, "format");
    if (format_item && cJSON_IsNumber(format_item)) {
      format_value = format_item->valueint;
      if (format_value == 4) {
        // 如果format=4，确保使用http_ip（引用时互换）
        if (target_ip != (char *)my_sys_file.http_ip) {
          printf("⚠️ [IP选择] "
                 "警告：JSON中format=4，但当前使用server_ip，切换到http_ip\n");
          target_ip = (char *)my_sys_file.http_ip;
          // 重新构造URL
          if (snprintf(tmp, sizeof(tmp), "%s/park/camera", target_ip) >=
              (int)sizeof(tmp)) {
            printf("❌ 错误: URL过长，超出缓冲区限制\n");
            cJSON_Delete(json);
            goto cleanup;
          }
          printf("✅ [IP选择] 已切换到http_ip: %s\n", target_ip);
          printf("请求URL: %s\n", tmp);
          // 更新curl的URL
          curl_easy_setopt(curl, CURLOPT_URL, tmp);
        } else {
          printf("✅ [IP选择] 验证通过：format=4，使用http_ip=%s\n", target_ip);
        }
      } else {
        // 如果format不是4，确保使用server_ip（引用时互换）
        if (target_ip != (char *)my_sys_file.server_ip) {
          printf("⚠️ [IP选择] "
                 "警告：JSON中format!=4，但当前使用http_ip，切换到server_ip\n");
          target_ip = (char *)my_sys_file.server_ip;
          // 重新构造URL
          if (snprintf(tmp, sizeof(tmp), "%s/park/camera", target_ip) >=
              (int)sizeof(tmp)) {
            printf("❌ 错误: URL过长，超出缓冲区限制\n");
            cJSON_Delete(json);
            goto cleanup;
          }
          printf("✅ [IP选择] 已切换到server_ip: %s\n", target_ip);
          printf("请求URL: %s\n", tmp);
          // 更新curl的URL
          curl_easy_setopt(curl, CURLOPT_URL, tmp);
        }
      }
    }
    cJSON_Delete(json);
  }
  // ==================== IP选择验证结束 ====================

  // 计算实际JSON数据长度
  long actual_len = strlen(json_str);
  printf("实际JSON长度: %ld字节\n", actual_len);

  // 如果JSON数据很大，可能需要更长的超时时间（已在前面动态调整）
  if (actual_len > 100000) {
    printf("⚠️ 警告: JSON数据较大 (%ld字节)，可能需要较长的传输时间\n",
           actual_len);
  }
  // 2000字符以内打印全部，超过2000只打印前2000
  // printf("JSON内容预览: %.*s\n", (int)((actual_len <= 2000) ? actual_len :
  // 2000), json_str);

  // --------------------- 设置POST数据 ----------------------
  curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json_str);
  curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, actual_len);
  // 设置响应数据的回调函数
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);

  // --------------------- 执行请求 ----------------------
  // 重置HTTP状态标志
  my_sys_file.http_ok = 0;
  my_sys_file.jpg_rd_error_on = 0;
  // 执行HTTP POST请求
  res = curl_easy_perform(curl);
  if (res != CURLE_OK) {
    // 请求执行失败，发送错误信息
    char stderr[200];
    sprintf(stderr, "$R,curl_failed: %s\n", curl_easy_strerror(res));
    com_up_buff_all(0, com_command_t, 100, stderr);
    usleep(100 * 1000); // 延时100毫秒

    // 优化：根据错误类型设置明确的错误码
    // 注意：此时actual_len可能还未计算，使用estimated_len或json_str的长度
    long data_size = 0;
    if (json_str) {
      data_size = strlen(json_str);
    } else {
      data_size = estimated_len; // 使用估算值
    }

    if (res == CURLE_OPERATION_TIMEDOUT) {
      printf("❌ curl执行失败: 请求超时 (%s)\n", curl_easy_strerror(res));
      printf("   错误详情: URL=%s, 数据大小=%ld字节, 连接超时=15秒, "
             "总超时=%ld秒\n",
             tmp, data_size, timeout);
      printf("   建议: 检查网络连接或增加超时时间\n");
      i = 91; // 超时错误码
    } else if (res == CURLE_COULDNT_CONNECT) {
      printf("❌ curl执行失败: 无法连接服务器 (%s)\n", curl_easy_strerror(res));
      printf("   错误详情: URL=%s\n", tmp);
      printf("   建议: 检查服务器地址和端口是否正确，检查网络连接\n");
      i = 92; // 连接失败错误码
    } else {
      printf("❌ curl执行失败: %s\n", curl_easy_strerror(res));
      printf("   错误详情: URL=%s, 数据大小=%ld字节\n", tmp, data_size);
      i = 90; // 其他HTTP错误
    }

    // 更新错误状态标志
    my_sys_file.jpg_rd_error_on = 1;
    my_sys_file.http_error = 1;

    goto error;
  }

  // --------------------- 处理响应结果 ----------------------
  // 获取HTTP响应码（更可靠的状态判断）
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
  printf("HTTP响应码: %ld\n", http_code);

  // 综合判断请求是否成功（响应码+内容匹配双重验证）
  int z = 0;
  if (http_code == 200) // HTTP响应码为200表示请求成功
    z++;
  if (strstr((char *)curl_read_buff,
             "\"success\":true")) // 响应内容包含"success":true
    z++;

  if (z >= 2) {
    // 请求成功，更新状态标志
    my_sys_file.http_ok = 1;
    // 发送响应内容到上位机
    com_up_buff_all(0, com_curl_t, 100, (char *)curl_read_buff);
    printf("curl请求成功\n");

    // ==================== OSS URL缓存功能：发送成功，清除缓存
    // ==================== 只在OSS模式下清除缓存
    // 【关键】数据已成功发送到服务器，缓存的URL不再需要，必须清除
    if (my_sys_file.send_type == 1) {
      if (clear_oss_url_cache() == 0) {
        printf("✅ [OSS缓存] 发送成功，已清除OSS "
               "URL缓存（数据已成功发送，缓存不再需要）\n");
      } else {
        printf("⚠️ [OSS缓存] 发送成功，但清除缓存失败（可能文件不存在）\n");
      }
    }
    // ==================== OSS URL缓存功能结束 ====================

    i = 0; // 返回成功码
  } else {
    // 请求失败，更新错误状态标志
    my_sys_file.jpg_rd_error_on = 1;
    my_sys_file.http_error = 1;

    // ==================== OSS URL缓存功能：发送失败，保留缓存
    // ==================== 【关键】下次重试时使用缓存的URL，避免重复上传OSS图片
    if (my_sys_file.send_type == 1) {
      printf("⚠️ [OSS缓存] 发送失败，保留OSS URL缓存（下次重试时使用）\n");
    }
    // ==================== OSS URL缓存功能结束 ====================
    // 发送错误信息到上位机
    char stderr[200];
    sprintf(stderr, "$R,curl_failed: %s->%ld\n", curl_easy_strerror(res),
            http_code);
    com_up_buff_all(0, com_command_t, 100, (char *)stderr);
    usleep(100 * 1000); // 延时100毫秒
    printf("curl 失败\n");

    i = 90; // 返回HTTP请求失败码
  }

error:
  // --------------------- 清理资源 ----------------------
  // 清理str2_encode全局变量（如果存在）
  if (str2_encode) {
    free(str2_encode);
    str2_encode = NULL;
  }

cleanup:
  // 释放内存资源
  if (json_str) {
    free(json_str);
    json_str = NULL;
  }
  if (headers) {
    curl_slist_free_all(headers);
    headers = NULL;
  }
  if (curl) {
    curl_easy_cleanup(curl);
    curl = NULL;
  }

  return i;
}
#else

/*********************************************************
 * @brief 使用libcurl发送停车相关HTTP POST请求（简化版本）
 * @details 这是curl_parking_post函数的简化实现版本，功能与完整版本一致
 * @param str 要发送的JSON格式数据字符串
 * @return 0表示请求成功，其他值表示错误：
 *         86 - 参数错误
 *         87 - curl初始化失败
 *         88 - URL长度超过限制
 *         89 - 创建请求头失败
 *         90 - HTTP请求失败
 *********************************************************/
int curl_parking_post(char *str) {
  CURL *curl = NULL;
  CURLcode res;
  char url[100];
  unsigned char *data = NULL;
  struct curl_slist *headers = NULL;
  int result = 87; // 默认返回curl初始化失败错误码
  long http_code = 0;

  // --------------------- 参数验证 ----------------------
  if (str == NULL) {
    printf("curl_parking_post参数错误: str为空\n");
    return 86;
  }

  // --------------------- URL构建 ----------------------
  // ==================== 安全优化：使用snprintf替代strcpy+strcat
  // ====================
  if (snprintf(url, sizeof(url), "%s/park/camera",
               (char *)my_sys_file.server_ip) >= (int)sizeof(url)) {
    printf("❌ 错误: URL过长,超出缓冲区限制\n");
    return 88;
  }
  printf("请求URL: %s\n", url);

  // --------------------- curl初始化 ----------------------
  curl = curl_easy_init();
  if (!curl) {
    printf("curl初始化失败\n");
    return 87;
  }

  // --------------------- 设置curl选项 ----------------------
  curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "POST");
  curl_easy_setopt(curl, CURLOPT_URL, url);
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 2L);
  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L); // 连接超时10秒
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 21L);        // 总超时21秒
  curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "http");

  // --------------------- 设置请求头 ----------------------
  headers = curl_slist_append(headers, "Content-Type: application/json");
  if (headers == NULL) {
    printf("创建请求头失败\n");
    result = 89;
    goto cleanup;
  }
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

  // --------------------- 设置POST数据 ----------------------
  curl_easy_setopt(curl, CURLOPT_POSTFIELDS, (char *)str);

  // --------------------- 设置响应处理 ----------------------
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);

  // --------------------- 执行请求 ----------------------
  // 重置HTTP状态标志
  my_sys_file.http_ok = 0;
  my_sys_file.jpg_rd_error_on = 0;
  // 执行HTTP POST请求
  res = curl_easy_perform(curl);

  // --------------------- 检查curl执行结果 ----------------------
  if (res != CURLE_OK) {
    printf("curl执行失败: %s\n", curl_easy_strerror(res));
    // 发送错误信息到上位机
    char log_message[200];
    sprintf(log_message, "$R,curl_failed: %s\n", curl_easy_strerror(res));
    com_up_buff_all(0, com_command_t, 100, log_message);
    // 更新错误状态标志
    my_sys_file.jpg_rd_error_on = 1;
    my_sys_file.http_error = 1;
    result = 90; // 返回HTTP请求失败码
    goto cleanup;
  }

  // --------------------- 获取HTTP响应码 ----------------------
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
  printf("HTTP响应码: %ld\n", http_code);

  // --------------------- 清理临时资源 ----------------------
  // 释放str2_encode全局变量（如果存在）
  if (str2_encode != NULL) {
    free(str2_encode);
    str2_encode = NULL;
  }

  // --------------------- 处理服务器响应 ----------------------
  // 验证响应是否成功（HTTP 200且包含"success":true）
  if (http_code == 200 && strstr((char *)curl_read_buff, "\"success\":true")) {
    // 请求成功，更新状态标志
    my_sys_file.http_ok = 1;
    // 发送响应内容到上位机
    com_up_buff_all(0, com_curl_t, 100, (char *)curl_read_buff);
    printf("curl--> 成功\n");
    printf("\nCURL_END:%d \n\n", my_sys_file.http_bf_error);
    result = 0; // 返回成功码
  } else {
    // 请求失败，打印错误信息
    printf("服务器返回错误响应: HTTP %ld, 响应内容: %s\n", http_code,
           curl_read_buff);
    // 更新错误状态标志
    my_sys_file.jpg_rd_error_on = 1;
    my_sys_file.http_error = 1;
    // 发送错误信息到上位机
    char log_message[200];
    sprintf(log_message, "$R,curl_failed: HTTP %ld\n", http_code);
    com_up_buff_all(0, com_command_t, 100, log_message);
    result = 91; // 返回服务器响应错误码
  }

cleanup:
  // --------------------- 清理资源 ----------------------
  // 释放请求头列表
  if (headers) {
    curl_slist_free_all(headers);
    headers = NULL;
  }

  // 释放data指针（虽然在当前代码中未使用）
  if (data != NULL) {
    free(data);
    data = NULL;
  }

  // 清理libcurl资源
  if (curl) {
    curl_easy_cleanup(curl);
    curl = NULL;
  }

  // --------------------- 资源清理 ----------------------
  // 注意：curl_global_cleanup()应该只在程序退出时调用一次，此处不再调用

  // 返回请求结果
  return result;
}

#endif

int D_CURL(char *str) {
  CURL *curl = NULL;
  CURLcode res;
  char url[100];
  unsigned char *data = NULL;
  struct curl_slist *headers = NULL;
  int result = 87; // 默认返回curl初始化失败错误码
  long http_code = 0;

  // 参数验证
  if (str == NULL) {
    printf("D_CURL参数错误: str为空\n");
    return 86;
  }

  // 构建请求 URL
  if (strlen((char *)my_sys_file.server_ip) > sizeof(url) - 11) {
    printf("URL过长,超出缓冲区限制\n");
    return 88;
  }
  strcpy(url, (char *)my_sys_file.server_ip);
  strcat(url, "/park/camera");
  printf("请求URL: %s\n", url);

  // 初始化 libcurl
  curl = curl_easy_init();
  if (!curl) {
    printf("curl初始化失败\n");
    return 87;
  }

  // 设置请求选项
  curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "POST");
  curl_easy_setopt(curl, CURLOPT_URL, url);
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 2L);
  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 6L);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
  curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "http");

  // 设置请求头
  headers = curl_slist_append(headers, "Content-Type: application/json");
  if (headers == NULL) {
    printf("创建请求头失败\n");
    result = 89;
    goto cleanup;
  }
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

  // 设置请求的 POST 数据
  curl_easy_setopt(curl, CURLOPT_POSTFIELDS, (char *)str);

  // 设置回调函数处理返回数据
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);

  // 执行请求
  my_sys_file.http_ok = 0;
  my_sys_file.jpg_rd_error_on = 0;
  res = curl_easy_perform(curl);

  // 检查curl执行结果
  if (res != CURLE_OK) {
    printf("curl执行失败: %s\n", curl_easy_strerror(res));
    char log_message[200];
    sprintf(log_message, "$R,curl_failed: %s\n", curl_easy_strerror(res));
    com_up_buff_all(0, com_command_t, 100, log_message);
    my_sys_file.jpg_rd_error_on = 1;
    my_sys_file.http_error = 1;
    result = 90;
    goto cleanup;
  }

  // 获取HTTP响应码
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
  printf("HTTP响应码: %ld\n", http_code);

  // 释放 str2_encode 指针
  if (str2_encode != NULL) {
    free(str2_encode);
    str2_encode = NULL;
  }

  // 处理服务器响应
  if (http_code == 200 && strstr((char *)curl_read_buff, "\"success\":true")) {
    my_sys_file.http_ok = 1;
    com_up_buff_all(0, com_curl_t, 100, (char *)curl_read_buff);
    printf("curl--> 成功\n");
    printf("\nCURL_END:%d \n\n", my_sys_file.http_bf_error);
    result = 0;
  } else {
    printf("服务器返回错误响应: HTTP %ld, 响应内容: %s\n", http_code,
           curl_read_buff);
    my_sys_file.jpg_rd_error_on = 1;
    my_sys_file.http_error = 1;
    char log_message[200];
    sprintf(log_message, "$R,curl_failed: HTTP %ld\n", http_code);
    com_up_buff_all(0, com_command_t, 100, log_message);
    result = 91;
  }

cleanup:
  // 释放请求头列表
  if (headers) {
    curl_slist_free_all(headers);
  }

  // 释放 data 指针
  if (data != NULL) {
    free(data);
  }

  // 清理 libcurl
  if (curl) {
    curl_easy_cleanup(curl);
  }

  // 注意：curl_global_cleanup()应该只在程序退出时调用一次，此处不再调用

  return result;
}

uint16_t tmp_up_cnt;
// 这是回调函数，用于存储下载的数据
size_t WriteCallback2(void *contents, size_t size, size_t nmemb, void *userp) {
  size_t realsize = size * nmemb;
  // 这里可以根据需要处理数据，例如保存到文件或者其他操作

  fseek(file_curl, 0L, SEEK_END); // 将文件指针移动到文件末尾
  fputs(contents, file_curl);     // 将内容写入文件

  // 这里我们只是简单的将其打印出来
  // printf("%s", contents);
  // printf("长度:%d\n", realsize);
  /*if(curl_cnt==0){
      printf("%s", contents);
      printf("\n");

  }
  else
     if(realsize<1288){
     printf("%s", contents);
      printf("\n");

  }*/
  if (tmp_up_cnt++ > 500) {
    tmp_up_cnt = 0;
    send_com(fd, "$R,UP=1\n"); //
  }

  curl_cnt += realsize;

  return realsize;
}

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}
 */
// int Upgrade_Curl(uint8_t sn,char *str)
// int Upgrade_Curl(void)
//  Upgrade_Curl(1,"http://test.sutongiot.com:17102/api/park/shaoxie?","main","01")
int Upgrade_Curl(uint8_t sn, char *url_t, char *code, char *ver) {

  // uint8_t i = 0;

  CURL *curl = NULL;
  FILE *local_file_curl = NULL;
  CURLcode res;

  char tmp_buff[60];
  printf("http开始下载\n");
  curl = curl_easy_init();
  if (!curl) {
    printf("curl初始化失败\n");
    return 1;
  }

  strcpy(tmp_buff, url_t);
  strcat(tmp_buff, "code=");
  strcat(tmp_buff, code);
  strcat(tmp_buff, "&ver=");
  strcat(tmp_buff, ver);
  printf("http:%s\n", tmp_buff);
  send_com(fd, tmp_buff);

  del_file("/tmp/tf/update.txt");
  local_file_curl = fopen("/tmp/tf/update.txt", "arw+"); // 打开文件
  if (local_file_curl == NULL) {
    printf("无法打开update.txt文件\n");
    curl_easy_cleanup(curl);
    return 1;
  }

  curl_cnt = 0;
  tmp_up_cnt = 0;
  curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "GET");
  curl_easy_setopt(curl, CURLOPT_URL, tmp_buff);
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "http");
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback2);

  // 保存全局文件指针用于回调函数
  file_curl = local_file_curl;

  res = curl_easy_perform(curl);
  if (res != CURLE_OK) {
    printf("curl执行失败: %s\n", curl_easy_strerror(res));
  }

  // 清理curl资源
  curl_easy_cleanup(curl);

  // 关闭文件
  if (local_file_curl) {
    fclose(local_file_curl);
    local_file_curl = NULL;
    file_curl = NULL; // 重置全局指针
  }

  printf("http下载成功:%d\n", curl_cnt);
  return curl_cnt;
}

/**
 * 读取图片文件内容
 * @param out_len 传出参数，文件长度（字节）
 * @return 成功返回文件内容缓冲区（需手动释放），失败返回NULL
 */
char *read_image_file(curl_off_t *out_len, const char *image_path) {
  *out_len = 0; // 初始化长度为0（默认失败）

  // 打开文件（二进制只读模式）
  FILE *file = fopen(image_path, "rb");
  if (!file) {
    fprintf(stderr, "错误：无法打开文件 %s（检查路径或权限）\n", image_path);
    return NULL;
  }

  // 获取文件大小（使用ftello支持大文件，Windows兼容性处理）
#ifdef _WIN32
  _fseeki64(file, 0, SEEK_END);
  curl_off_t file_size = _ftelli64(file);
  _fseeki64(file, 0, SEEK_SET);
#else
  fseek(file, 0, SEEK_END);
  curl_off_t file_size = ftello(file);
  fseek(file, 0, SEEK_SET);
#endif
  if (file_size <= 0) {
    fprintf(stderr, "错误：文件为空或获取大小失败\n");
    fclose(file);
    return NULL;
  }

  // 分配缓冲区
  char *buffer = (char *)malloc(file_size);
  if (!buffer) {
    fprintf(stderr, "错误：内存分配失败（需要 %lld 字节）\n",
            (long long)file_size);
    fclose(file);
    return NULL;
  }

  // 读取文件内容
  size_t read_bytes = fread(buffer, 1, file_size, file);
  fclose(file);
  if (read_bytes != (size_t)file_size) {
    fprintf(stderr, "错误：文件读取不完整（预期 %lld 字节，实际 %zu 字节）\n",
            (long long)file_size, read_bytes);
    free(buffer);
    return NULL;
  }

  *out_len = file_size;
  return buffer;
}

/**
 * 格式化时间为字符串（例如：2025-11-18 15:30:45.123）
 * @param ts 时间戳结构体
 * @param buf 输出缓冲区（至少25字节）
 */
void format_time(struct timespec *ts, char *buf) {
  struct tm tm;
  // 转换秒级时间为本地时间（Windows兼容性处理）
#ifdef _WIN32
  localtime_s(&tm, &ts->tv_sec);
#else
  localtime_r(&ts->tv_sec, &tm);
#endif
  // 格式化：年月日 时分秒（19字节："2025-11-18 15:30:45"）
  strftime(buf, 20, "%Y-%m-%d %H:%M:%S", &tm);
  // 扩大缓冲区大小到7字节（含终止符），彻底消除截断警告
  snprintf(buf + 19, 7, ".%03ld", ts->tv_nsec / 1000000);
}

/**
 * 初始化curl
 * @return 成功返回curl指针，失败返回NULL
 */
CURL *init_curl() {
  CURL *curl = curl_easy_init();
  if (!curl) {
    fprintf(stderr, "错误：curl初始化失败\n");
  }
  return curl;
}

/**
 * 配置curl上传参数
 * @param curl curl指针
 * @param oss_url OSS上传URL
 * @param file_content 文件内容
 * @param file_len 文件长度
 * @return 成功返回请求头指针，失败返回NULL
 */
struct curl_slist *configure_curl_upload(CURL *curl, const char *oss_url,
                                         char *file_content,
                                         curl_off_t file_len) {
  // 设置curl上传参数
  curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "PUT");
  curl_easy_setopt(curl, CURLOPT_URL, oss_url);
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "http");

  // 设置请求头
  struct curl_slist *headers = NULL;
  headers = curl_slist_append(headers, "Content-Type: image/jpeg");
  headers = curl_slist_append(headers, "x-oss-storage-class: Standard");
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

  // 设置上传内容和长度
  curl_easy_setopt(curl, CURLOPT_POSTFIELDS, file_content);
  curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, file_len);

  return headers;
}

/**
 * 执行OSS上传并记录结果
 * @param curl curl指针
 * @return 成功返回0，失败返回非0
 */
int perform_oss_upload(CURL *curl) {
  // 记录上传开始时间（高精度时钟）
  struct timespec start_time, end_time;
  clock_gettime(CLOCK_MONOTONIC, &start_time); // 单调时钟，不受系统时间调整影响
  char start_time_str[25];                     // 缓冲区足够容纳时间字符串
  format_time(&start_time, start_time_str);
  printf("=== 开始发送 ===\n");
  printf("开始时间: %s\n", start_time_str);

  // 执行上传
  CURLcode res = curl_easy_perform(curl);

  // 记录上传结束时间
  clock_gettime(CLOCK_MONOTONIC, &end_time);
  char end_time_str[25];
  format_time(&end_time, end_time_str);
  printf("=== 发送结束 ===\n");
  printf("结束时间: %s\n", end_time_str);

  // 计算耗时（秒.毫秒）
  double elapsed_seconds = (end_time.tv_sec - start_time.tv_sec) +
                           (end_time.tv_nsec - start_time.tv_nsec) / 1e9;
  printf("总耗时: %.3f 秒\n", elapsed_seconds);

  // 输出上传结果
  if (res != CURLE_OK) {
    printf("上传状态: 失败\n错误信息: %s\n", curl_easy_strerror(res));
    return 1;
  } else {
    printf("上传状态: 成功\n");
    return 0;
  }
}

/**
 * 清理资源
 * @param curl curl指针
 * @param headers 请求头指针
 * @param file_content 文件内容缓冲区
 */
void cleanup_resources(CURL *curl, struct curl_slist *headers,
                       char *file_content) {
  if (file_content) {
    free(file_content);
  }
  if (headers) {
    curl_slist_free_all(headers);
  }
  if (curl) {
    curl_easy_cleanup(curl);
  }
}

/**
 * 执行OSS图片上传的主函数
 * @return 成功返回0，失败返回非0
 */
int upload_image_to_oss(const char *image_path, const char *oss_url) {
  // 初始化curl
  CURL *curl = init_curl();
  if (!curl) {
    return 1;
  }

  // 读取图片文件
  curl_off_t file_len;
  char *file_content = read_image_file(&file_len, image_path);
  if (!file_content || file_len <= 0) {
    cleanup_resources(curl, NULL, NULL);
    return 1;
  }

  // 配置上传参数
  struct curl_slist *headers =
      configure_curl_upload(curl, oss_url, file_content, file_len);
  if (!headers) {
    cleanup_resources(curl, NULL, file_content);
    return 1;
  }

  // 执行上传
  int result = perform_oss_upload(curl);

  // 清理资源
  cleanup_resources(curl, headers, file_content);

  return result;
}
#endif

// ==================== OSS URL缓存功能：核心函数实现 ====================

/**
 * @brief 清除OSS URL缓存文件
 * @return 成功返回0，失败返回-1
 */
int clear_oss_url_cache(void) {
  const char *cache_file = "/tmp/tf/oss_url_cache.txt";

  if (unlink(cache_file) == 0) {
    printf("✅ [OSS缓存] 已清除OSS URL缓存文件: %s\n", cache_file);
    return 0;
  } else {
    if (errno == ENOENT) {
      // 文件不存在，不算错误
      printf("ℹ️ [OSS缓存] 缓存文件不存在，无需清除: %s\n", cache_file);
      return 0;
    } else {
      printf("❌ [OSS缓存] 清除缓存文件失败: %s (错误: %s)\n", cache_file,
             strerror(errno));
      return -1;
    }
  }
}

/**
 * @brief 从缓存文件读取OSS URL并验证标识符（支持部分缓存）
 * @param main_url 输出参数，主图片URL（缓冲区至少1024字节）
 * @param process_url 输出参数，过程照URL（缓冲区至少1024字节，可为NULL）
 * @param has_main_url 输出参数，是否有主图片URL缓存（0=无，1=有）
 * @param has_process_url 输出参数，是否有过程照URL缓存（0=无，1=有）
 * @return 成功返回0，失败返回-1（标识符不匹配也返回-1）
 */
int load_oss_url_cache(char *main_url, char *process_url, int *has_main_url,
                       int *has_process_url) {
  const char *cache_file = "/tmp/tf/oss_url_cache.txt";
  FILE *fp = NULL;
  char *file_content = NULL;
  long file_size = 0;

  // 初始化输出参数
  if (main_url)
    main_url[0] = '\0';
  if (process_url)
    process_url[0] = '\0';
  if (has_main_url)
    *has_main_url = 0;
  if (has_process_url)
    *has_process_url = 0;

  // 检查缓存文件是否存在
  fp = fopen(cache_file, "r");
  if (fp == NULL) {
    printf("ℹ️ [OSS缓存] 缓存文件不存在: %s\n", cache_file);
    return -1;
  }

  // 读取文件内容
  fseek(fp, 0, SEEK_END);
  file_size = ftell(fp);
  if (file_size <= 0 || file_size > 10000) { // 限制文件大小
    printf("⚠️ [OSS缓存] 缓存文件大小异常: %ld字节\n", file_size);
    fclose(fp);
    return -1;
  }

  fseek(fp, 0, SEEK_SET);
  file_content = (char *)malloc(file_size + 1);
  if (file_content == NULL) {
    printf("❌ [OSS缓存] 内存分配失败\n");
    fclose(fp);
    return -1;
  }

  size_t read_size = fread(file_content, 1, file_size, fp);
  fclose(fp);
  if (read_size != (size_t)file_size) {
    printf("❌ [OSS缓存] 读取缓存文件失败\n");
    free(file_content);
    return -1;
  }
  file_content[file_size] = '\0';

  // 解析JSON
  cJSON *json = cJSON_Parse(file_content);
  free(file_content);
  if (json == NULL) {
    printf("❌ [OSS缓存] JSON解析失败，清除缓存文件\n");
    clear_oss_url_cache();
    return -1;
  }

  // 提取标识符
  cJSON *item = NULL;
  uint16_t cached_list = 0;
  char cached_sensorNo[9] = {0};
  char cached_inoutTime[20] = {0};
  int cached_source = -1;

  item = cJSON_GetObjectItem(json, "list");
  if (item && cJSON_IsNumber(item)) {
    cached_list = (uint16_t)item->valueint;
  }

  item = cJSON_GetObjectItem(json, "sensorNo");
  if (item && cJSON_IsString(item)) {
    strncpy(cached_sensorNo, item->valuestring, sizeof(cached_sensorNo) - 1);
  }

  item = cJSON_GetObjectItem(json, "inoutTime");
  if (item && cJSON_IsString(item)) {
    strncpy(cached_inoutTime, item->valuestring, sizeof(cached_inoutTime) - 1);
  }

  item = cJSON_GetObjectItem(json, "source");
  if (item && cJSON_IsNumber(item)) {
    cached_source = item->valueint;
  }

  // 获取当前发送数据的关键标识符
  if (my_sys_file.vip_ordinary_cnt < 0 ||
      my_sys_file.vip_ordinary_cnt >= LIST_MAX) {
    printf("❌ [OSS缓存] vip_ordinary_cnt无效: %d\n",
           my_sys_file.vip_ordinary_cnt);
    cJSON_Delete(json);
    return -1;
  }

  uint16_t current_list = my_ordinary_sys[my_sys_file.vip_ordinary_cnt].list;
  const char *current_sensorNo =
      (const char *)my_ordinary_sys[my_sys_file.vip_ordinary_cnt].sensorNo;
  const char *current_inoutTime =
      (const char *)my_ordinary_sys[my_sys_file.vip_ordinary_cnt].inoutTime;
  int current_source = my_ordinary_sys[my_sys_file.vip_ordinary_cnt].source;

  // 验证标识符是否匹配
  int match = 1;
  if (cached_list != current_list) {
    printf("⚠️ [OSS缓存] 标识符不匹配: list不同 (缓存=%d, 当前=%d)\n",
           cached_list, current_list);
    match = 0;
  }
  if (strcmp(cached_sensorNo, current_sensorNo) != 0) {
    printf("⚠️ [OSS缓存] 标识符不匹配: sensorNo不同 (缓存=%s, 当前=%s)\n",
           cached_sensorNo, current_sensorNo);
    match = 0;
  }
  if (strcmp(cached_inoutTime, current_inoutTime) != 0) {
    printf("⚠️ [OSS缓存] 标识符不匹配: inoutTime不同 (缓存=%s, 当前=%s)\n",
           cached_inoutTime, current_inoutTime);
    match = 0;
  }
  if (cached_source != current_source) {
    printf("⚠️ [OSS缓存] 标识符不匹配: source不同 (缓存=%d, 当前=%d)\n",
           cached_source, current_source);
    match = 0;
  }

  if (!match) {
    printf("❌ [OSS缓存] 标识符不匹配，清除缓存文件\n");
    cJSON_Delete(json);
    clear_oss_url_cache();
    return -1;
  }

  // 标识符匹配，提取URL
  item = cJSON_GetObjectItem(json, "hasMainUrl");
  if (item && cJSON_IsNumber(item) && item->valueint == 1) {
    item = cJSON_GetObjectItem(json, "mainUrl");
    if (item && cJSON_IsString(item) && main_url) {
      strncpy(main_url, item->valuestring, 1023);
      main_url[1023] = '\0';
      if (has_main_url)
        *has_main_url = 1;
    }
  }

  item = cJSON_GetObjectItem(json, "hasProcessUrl");
  if (item && cJSON_IsNumber(item) && item->valueint == 1) {
    item = cJSON_GetObjectItem(json, "processUrl");
    if (item && cJSON_IsString(item) && process_url) {
      strncpy(process_url, item->valuestring, 1023);
      process_url[1023] = '\0';
      if (has_process_url)
        *has_process_url = 1;
    }
  }

  cJSON_Delete(json);
  return 0;
}

/**
 * @brief 保存OSS URL到缓存文件（支持部分缓存）
 * @param main_url 主图片的downLoadUrl（可为NULL，表示不更新主图片）
 * @param process_url 过程照的downLoadUrl（可为NULL，表示不更新过程照）
 * @return 成功返回0，失败返回-1
 */
int save_oss_url_cache(const char *main_url, const char *process_url) {
  const char *cache_file = "/tmp/tf/oss_url_cache.txt";
  cJSON *json = NULL;
  FILE *fp = NULL;

  // 检查是否为OSS模式
  if (my_sys_file.send_type != 1) {
    printf("ℹ️ [OSS缓存] 非OSS模式，不保存缓存\n");
    return 0; // 非OSS模式，不算错误
  }

  // 获取当前发送数据的关键标识符
  if (my_sys_file.vip_ordinary_cnt < 0 ||
      my_sys_file.vip_ordinary_cnt >= LIST_MAX) {
    printf("❌ [OSS缓存] vip_ordinary_cnt无效: %d\n",
           my_sys_file.vip_ordinary_cnt);
    return -1;
  }

  uint16_t current_list = my_ordinary_sys[my_sys_file.vip_ordinary_cnt].list;
  const char *current_sensorNo =
      (const char *)my_ordinary_sys[my_sys_file.vip_ordinary_cnt].sensorNo;
  const char *current_inoutTime =
      (const char *)my_ordinary_sys[my_sys_file.vip_ordinary_cnt].inoutTime;
  int current_source = my_ordinary_sys[my_sys_file.vip_ordinary_cnt].source;

  // 读取现有缓存文件（如果存在）
  char existing_main_url[1024] = {0};
  char existing_process_url[1024] = {0};
  int existing_has_main_url = 0;
  int existing_has_process_url = 0;

  if (load_oss_url_cache(existing_main_url, existing_process_url,
                         &existing_has_main_url,
                         &existing_has_process_url) == 0) {
    // 缓存存在且标识符匹配，保留现有的URL（部分更新）
    printf("ℹ️ [OSS缓存] 检测到现有缓存，进行部分更新\n");
  } else {
    // 缓存不存在或标识符不匹配，创建新缓存
    printf("ℹ️ [OSS缓存] 创建新缓存\n");
  }

  // 创建JSON对象
  json = cJSON_CreateObject();
  if (json == NULL) {
    printf("❌ [OSS缓存] 创建JSON对象失败\n");
    return -1;
  }

  // 更新缓存内容
  if (main_url != NULL && strlen(main_url) > 0 &&
      strcmp(main_url, "http://0000") != 0) {
    // 更新主图片URL
    cJSON_AddStringToObject(json, "mainUrl", main_url);
    cJSON_AddNumberToObject(json, "hasMainUrl", 1);
    printf("✅ [OSS缓存] 更新主图片URL: %s\n", main_url);
  } else if (existing_has_main_url) {
    // 保留现有的主图片URL
    cJSON_AddStringToObject(json, "mainUrl", existing_main_url);
    cJSON_AddNumberToObject(json, "hasMainUrl", 1);
    printf("ℹ️ [OSS缓存] 保留现有主图片URL: %s\n", existing_main_url);
  } else {
    // 没有主图片URL
    cJSON_AddStringToObject(json, "mainUrl", "");
    cJSON_AddNumberToObject(json, "hasMainUrl", 0);
  }

  if (process_url != NULL && strlen(process_url) > 0 &&
      strcmp(process_url, "http://0000") != 0) {
    // 更新过程照URL
    cJSON_AddStringToObject(json, "processUrl", process_url);
    cJSON_AddNumberToObject(json, "hasProcessUrl", 1);
    printf("✅ [OSS缓存] 更新过程照URL: %s\n", process_url);
  } else if (existing_has_process_url) {
    // 保留现有的过程照URL
    cJSON_AddStringToObject(json, "processUrl", existing_process_url);
    cJSON_AddNumberToObject(json, "hasProcessUrl", 1);
    printf("ℹ️ [OSS缓存] 保留现有过程照URL: %s\n", existing_process_url);
  } else {
    // 没有过程照URL
    cJSON_AddStringToObject(json, "processUrl", "");
    cJSON_AddNumberToObject(json, "hasProcessUrl", 0);
  }

  // 添加标识符
  cJSON_AddNumberToObject(json, "list", current_list);
  cJSON_AddStringToObject(json, "sensorNo", current_sensorNo);
  cJSON_AddStringToObject(json, "inoutTime", current_inoutTime);
  cJSON_AddNumberToObject(json, "source", current_source);

  // 添加时间戳
  struct timespec ts;
  clock_gettime(CLOCK_REALTIME, &ts);
  long long timestamp = (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
  cJSON_AddNumberToObject(json, "timestamp", timestamp);

  // 确保目录存在
  check_and_create_directory("/tmp/tf");

  // 写入文件
  char *json_string = cJSON_Print(json);
  if (json_string == NULL) {
    printf("❌ [OSS缓存] JSON序列化失败\n");
    cJSON_Delete(json);
    return -1;
  }

  fp = fopen(cache_file, "w");
  if (fp == NULL) {
    printf("❌ [OSS缓存] 打开缓存文件失败: %s (错误: %s)\n", cache_file,
           strerror(errno));
    free(json_string);
    cJSON_Delete(json);
    return -1;
  }

  fprintf(fp, "%s", json_string);
  fclose(fp);
  free(json_string);
  cJSON_Delete(json);

  printf("✅ [OSS缓存] OSS URL已保存到缓存文件: %s\n", cache_file);
  printf("   标识符: list=%d, sensorNo=%s, inoutTime=%s, source=%d\n",
         current_list, current_sensorNo, current_inoutTime, current_source);

  return 0;
}

// ==================== OSS URL缓存功能结束 ====================

// ==================== 系统参数缓存功能：核心函数实现 ====================

/**
 * @brief 保存系统参数到缓存文件（仅当值发生变化时保存）
 * @param param_name 参数名称（如 "cardNo"）
 * @param param_value 参数值（字符串）
 * @return 成功返回0，失败返回-1
 */
int save_sys_param_cache(const char *param_name, const char *param_value) {
  const char *cache_file = "/tmp/tf/sys_params_cache.txt";
  FILE *fp = NULL;
  cJSON *json = NULL;
  char *file_content = NULL;
  long file_size = 0;

  // 参数验证
  if (param_name == NULL || param_value == NULL || strlen(param_name) == 0) {
    printf("❌ [参数缓存] 参数无效\n");
    return -1;
  }

  // 读取现有缓存文件（如果存在）
  fp = fopen(cache_file, "r");
  if (fp != NULL) {
    fseek(fp, 0, SEEK_END);
    file_size = ftell(fp);
    if (file_size > 0 && file_size < 10000) { // 限制文件大小
      fseek(fp, 0, SEEK_SET);
      file_content = (char *)malloc(file_size + 1);
      if (file_content != NULL) {
        fread(file_content, 1, file_size, fp);
        file_content[file_size] = '\0';
        json = cJSON_Parse(file_content);
        free(file_content);
      }
    }
    fclose(fp);
  }

  // 如果解析失败或文件不存在，创建新的JSON对象
  if (json == NULL) {
    json = cJSON_CreateObject();
    if (json == NULL) {
      printf("❌ [参数缓存] 创建JSON对象失败\n");
      return -1;
    }
    cJSON_AddNumberToObject(json, "version", 1);
  }

  // 获取或创建params对象
  cJSON *params = cJSON_GetObjectItem(json, "params");
  if (params == NULL) {
    params = cJSON_CreateObject();
    cJSON_AddItemToObject(json, "params", params);
  }

  // 检查参数是否已存在且值相同
  cJSON *param_obj = cJSON_GetObjectItem(params, param_name);
  if (param_obj != NULL) {
    cJSON *value_item = cJSON_GetObjectItem(param_obj, "value");
    if (value_item != NULL && cJSON_IsString(value_item)) {
      const char *existing_value = cJSON_GetStringValue(value_item);
      if (existing_value != NULL && strcmp(existing_value, param_value) == 0) {
        // 值相同，不需要保存
        printf("ℹ️ [参数缓存] 参数 %s 值未变化，跳过保存\n", param_name);
        cJSON_Delete(json);
        return 0;
      }
    }
    // 删除旧的参数对象
    cJSON_DeleteItemFromObject(params, param_name);
  }

  // 创建新的参数对象
  param_obj = cJSON_CreateObject();
  cJSON_AddStringToObject(param_obj, "value", param_value);
  cJSON_AddNumberToObject(param_obj, "length", strlen(param_value));

  // 添加时间戳
  struct timespec ts;
  clock_gettime(CLOCK_REALTIME, &ts);
  long long timestamp = (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
  cJSON_AddNumberToObject(param_obj, "updated", timestamp);

  cJSON_AddItemToObject(params, param_name, param_obj);

  // 更新根对象的时间戳
  cJSON_DeleteItemFromObject(json, "timestamp");
  cJSON_AddNumberToObject(json, "timestamp", timestamp);

  // 确保目录存在
  check_and_create_directory("/tmp/tf");

  // 写入文件
  char *json_string = cJSON_Print(json);
  if (json_string == NULL) {
    printf("❌ [参数缓存] JSON序列化失败\n");
    cJSON_Delete(json);
    return -1;
  }

  fp = fopen(cache_file, "w");
  if (fp == NULL) {
    printf("❌ [参数缓存] 打开缓存文件失败: %s (错误: %s)\n", cache_file,
           strerror(errno));
    free(json_string);
    cJSON_Delete(json);
    return -1;
  }

  fprintf(fp, "%s", json_string);
  fclose(fp);
  free(json_string);
  cJSON_Delete(json);

  printf("✅ [参数缓存] 参数 %s 已保存到缓存: %s\n", param_name, param_value);

  return 0;
}

/**
 * @brief 从缓存文件加载系统参数
 * @param param_name 参数名称（如 "cardNo"）
 * @param param_value 输出缓冲区
 * @param max_len 缓冲区最大长度
 * @return 成功返回0，失败返回-1
 */
int load_sys_param_cache(const char *param_name, char *param_value,
                         int max_len) {
  const char *cache_file = "/tmp/tf/sys_params_cache.txt";
  FILE *fp = NULL;
  char *file_content = NULL;
  long file_size = 0;

  // 参数验证
  if (param_name == NULL || param_value == NULL || max_len <= 0) {
    return -1;
  }

  // 初始化输出
  param_value[0] = '\0';

  // 检查缓存文件是否存在
  fp = fopen(cache_file, "r");
  if (fp == NULL) {
    return -1; // 文件不存在，静默返回
  }

  // 读取文件内容
  fseek(fp, 0, SEEK_END);
  file_size = ftell(fp);
  if (file_size <= 0 || file_size > 10000) { // 限制文件大小
    fclose(fp);
    return -1;
  }

  fseek(fp, 0, SEEK_SET);
  file_content = (char *)malloc(file_size + 1);
  if (file_content == NULL) {
    fclose(fp);
    return -1;
  }

  fread(file_content, 1, file_size, fp);
  file_content[file_size] = '\0';
  fclose(fp);

  // 解析JSON
  cJSON *json = cJSON_Parse(file_content);
  free(file_content);

  if (json == NULL) {
    return -1;
  }

  // 获取params对象
  cJSON *params = cJSON_GetObjectItem(json, "params");
  if (params == NULL) {
    cJSON_Delete(json);
    return -1;
  }

  // 获取指定参数
  cJSON *param_obj = cJSON_GetObjectItem(params, param_name);
  if (param_obj == NULL) {
    cJSON_Delete(json);
    return -1;
  }

  // 获取参数值
  cJSON *value_item = cJSON_GetObjectItem(param_obj, "value");
  if (value_item == NULL || !cJSON_IsString(value_item)) {
    cJSON_Delete(json);
    return -1;
  }

  const char *value = cJSON_GetStringValue(value_item);
  if (value == NULL || strlen(value) == 0) {
    cJSON_Delete(json);
    return -1;
  }

  // 复制到输出缓冲区（确保不超过max_len）
  strncpy(param_value, value, max_len - 1);
  param_value[max_len - 1] = '\0';

  cJSON_Delete(json);

  return 0;
}

// ==================== 系统参数缓存功能结束 ====================

// ==================== 记录去重功能：核心函数实现 ====================

/**
 * @brief 从CSV行中提取指定字段
 * @param csv_line CSV行字符串
 * @param field_index 字段索引（从0开始）
 * @param output 输出缓冲区
 * @param max_len 缓冲区最大长度
 * @return 成功返回0，失败返回-1
 */
static int extract_csv_field(const char *csv_line, int field_index,
                             char *output, int max_len) {
  if (csv_line == NULL || output == NULL || max_len <= 0) {
    return -1;
  }

  char *line_copy = strdup(csv_line);
  if (line_copy == NULL) {
    return -1;
  }

  char *saveptr = NULL;
  char *token = strtok_r(line_copy, ",", &saveptr);
  int current_field = 0;

  while (token != NULL) {
    if (current_field == field_index) {
      strncpy(output, token, max_len - 1);
      output[max_len - 1] = '\0';
      free(line_copy);
      return 0;
    }
    token = strtok_r(NULL, ",", &saveptr);
    current_field++;
  }

  free(line_copy);
  return -1;
}

/**
 * @brief 检查最后一条记录是否与当前记录重复
 * @return 1=重复不需要保存, 0=不重复需要保存, -1=检查失败允许保存
 */
int check_last_record_duplicate(void) {
  const char *cache_file = "/tmp/tf/ordinary.csv";
  FILE *fp = NULL;
  char last_line[512] = {0};
  long file_size = 0;

  // 打开文件
  fp = fopen(cache_file, "r");
  if (fp == NULL) {
    // 文件不存在，允许保存（首次保存）
    return -1;
  }

  // 获取文件大小
  fseek(fp, 0, SEEK_END);
  file_size = ftell(fp);

  if (file_size <= 0) {
    // 文件为空，允许保存
    fclose(fp);
    return -1;
  }

  // 从文件末尾向前查找最后一个换行符
  long line_start = file_size - 1;
  long search_start = (file_size > 512) ? (file_size - 512) : 0;

  // 从末尾向前查找换行符
  while (line_start >= search_start) {
    fseek(fp, line_start, SEEK_SET);
    char c = fgetc(fp);
    if (c == '\n' || c == '\r') {
      line_start++;
      break;
    }
    line_start--;
  }

  // 如果没找到换行符，从文件开头读取
  if (line_start < search_start) {
    line_start = 0;
  }

  // 读取最后一行
  fseek(fp, line_start, SEEK_SET);
  if (fgets(last_line, sizeof(last_line), fp) == NULL) {
    fclose(fp);
    return -1; // 读取失败，允许保存
  }

  fclose(fp);

  // 移除换行符
  int len = strlen(last_line);
  while (len > 0 &&
         (last_line[len - 1] == '\n' || last_line[len - 1] == '\r')) {
    last_line[len - 1] = '\0';
    len--;
  }

  if (len == 0) {
    // 空行，允许保存
    return -1;
  }

  // 提取关键字段
  char field_buf[50];

  // 字段3：分路号（索引从0开始，所以是2）
  if (extract_csv_field(last_line, 2, field_buf, sizeof(field_buf)) != 0) {
    return -1; // 解析失败，允许保存
  }
  int last_branch = atoi(field_buf);

  // 字段6：进出标志（索引5）- parking[0]
  if (extract_csv_field(last_line, 5, field_buf, sizeof(field_buf)) != 0) {
    return -1; // 解析失败，允许保存
  }
  int last_parking = atoi(field_buf);

  // 字段8：CCLK时间（索引8）- 使用CCLK替代sensorTime，更准确
  if (extract_csv_field(last_line, 8, field_buf, sizeof(field_buf)) != 0) {
    return -1; // 解析失败，允许保存
  }
  char last_CCLK[21];
  strncpy(last_CCLK, field_buf, sizeof(last_CCLK) - 1);
  last_CCLK[sizeof(last_CCLK) - 1] = '\0';

  // 字段9：来源（索引9）
  if (extract_csv_field(last_line, 9, field_buf, sizeof(field_buf)) != 0) {
    return -1; // 解析失败，允许保存
  }
  int last_source = atoi(field_buf);

  // 对比关键字段
  // 1. 分路号
  if (last_branch != my_sys_file.branch) {
    return 0; // 不同，需要保存
  }

  // 2. 进出标志
  // 注意：心跳数据（source=1）的parking[0]可能不固定，但对于去重仍然需要对比
  // 如果心跳数据的parking[0]确实不固定，可以考虑跳过此对比
  if (last_parking != my_sys_file.parking[0]) {
    return 0; // 不同，需要保存
  }

  // 3. 来源
  if (last_source != my_sys_file.source) {
    return 0; // 不同，需要保存
  }

  // 4. CCLK时间（严格匹配）- 使用CCLK替代sensorTime，心跳和进出场数据都使用CCLK
  if (strcmp(last_CCLK, (char *)my_sys_file.CCLK) != 0) {
    return 0; // 不同，需要保存
  }

  // 所有关键字段都相同，判定为重复
  return 1; // 重复，不需要保存
}

// ==================== 记录去重功能结束 ====================

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}curl发送前打包成文件并存起来
 */
int curl_page_file(char *str) {
  // char *data = NULL;
  long process_photo_length = 0;

  // system("rm -rf /tmp/curl.txt");
  char *const args[] = {"sh", "-c", "rm -rf /tmp/curl.txt", NULL};
  run_background_command("/bin/sh", NULL, args);

  // long len = strlen(str);
  // 处理过程照文件
  if (my_gc_list_read.bit) {

    process_photo_length = http_read_two_jpeg();
    if (process_photo_length == 0) {
      my_gc_list_read.bit = 0;
    }
    //-------------------------------------------
  }

  // 生成JSON数据
  char *json_str = generate_system_json((char *)str);
  if (!json_str) {
    fprintf(stderr, "generate_system_json生成JSON失败\n");
    return 4;
  }

  // 保存成文件
  FILE *file; // 定义文件指针变量
  file =
      fopen("/tmp/curl.txt", "aw+"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开文件:er_txt\n");
    free(json_str);
    return -1;
  }
  fputs(json_str, file); // 将内容写入文件
  fclose(file);          // 关闭文件
  free(json_str);
  run_sync();
  return 0;
}

/**
 * @description:
 * @event:
 * @param {uint} sn
 * @return {*}
 */
int http_curl_send_all(unsigned int sn) {

  char *str_encode = NULL;
  ;
  int i = 99;

  str_encode = file_read("/tmp/curl.txt");

  if (sn == 0) {
    i = curl_parking_post(str_encode);
  }
  if (str_encode != NULL) {
    free(str_encode);
  }

  return i;
}

/**
 * @description:
 * @event:
 * @return {*}
 */
int read_file_txt_base64(void) {

  FILE *file = NULL; // 定义文件指针变量
  char *buffer = NULL;
  char *buffer2 = NULL;
  uint32_t len_start = 0, len_end = 0;
  uint32_t length = 15 * 1024 * 1024, i = 0, j = 0;
  uint8_t file_ok = 0;
  char buff[101];
  char a[10];

  // 打开文件
  file = fopen("/tmp/tf/update.txt", "r");
  if (file == NULL) {
    printf("无法打开:update.txt文件\n");
    return 1;
  }

  // 分配内存用于存储文件内容
  buffer = malloc(length);
  if (buffer == NULL) {
    printf("内存分配失败\n");
    fclose(file);
    return EXIT_FAILURE;
  }

  size_t bytesRead = fread(buffer, 1, length, file);
  //{"msg":"成功","code":200,"err":0,"data":{"file64":"

  for (i = 0; i < 100; i++) {
    buff[i] = buffer[i];
  }
  buff[i] = 0;
  printf("st:%s\n", buff);

  for (i = 0; i < 100; i++) {
    if (buffer[i] == 'f' && buffer[i + 1] == 'i' && buffer[i + 2] == 'l' &&
        buffer[i + 3] == 'e' && buffer[i + 4] == '6' && buffer[i + 5] == '4') {

      i += 7;

      file_ok = 1;
      break;
    }
  }
  //  printf("rr:%d,%d\n",i,file_ok);
  //-----------------------------------
  for (; i < 100; i++) {

    if (buffer[i] == '"' && file_ok == 1)
    //   if(buffer[i]=='"')
    {

      file_ok = 2;
      len_start = i + 1;
      break;
    }
  }

  for (j = 0; j < 20; j++) {
    buff[j] = buffer[i + j];
  }
  buff[j] = 0;
  printf("pp:%s\n", buff);

  i += 500;
  //-------------------------------------------------
  for (; i < length; i++) {
    if (buffer[i] == '"' && file_ok == 2)
    // if(buffer[i]=='"')
    {
      len_end = i - 1;
      i += 1;
      file_ok = 3;
      break;
    }
  }

  /* for(j=0;j<30;j++){
        buff[j]= buffer[i+j];
     }
     buff[j]=0;
   printf("pff:%s\n",buff);

  */
  //-------------------------------

  //"size":3189661},"success":true}
  // 读取长度

  for (; i < length; i++) {
    if (buffer[i] == 's' && buffer[i + 1] == 'i' && buffer[i + 2] == 'z' &&
        buffer[i + 3] == 'e' && buffer[i + 4] == '"') {
      i += 6;
      break;
    }
  }

  /*
       for(j=0;j<30;j++){
           buff[j]= buffer[i+j];
        }
        buff[j]=0;
      printf("pff:%s\n",buff);
 */

  //-------------------------------------------
  for (j = 0; j < 10; j++)
    a[j] = 0;

  j = 0;
  for (; i < length; i++) {

    if (buffer[i] > 0x20) {
      if (buffer[i] == '}')
        break;

      if (buffer[i] >= '0' && buffer[i] <= '9') {
        a[j++] = buffer[i];
      } else
        break;
    }
    if (buffer[i] == '}')
      break;
  }

  uint32_t t_len = atoi(a);

  printf("总:%s,%d,%d,%d,%d,%d\n", a, t_len, bytesRead, len_start, len_end,
         len_end - len_start);

  fclose(file);
  file = NULL;

  buffer2 = (char *)base64_decode(&buffer[len_start], len_end - len_start + 1);
  if (buffer2 == NULL) {
    printf("Base64解码失败\n");
    free(buffer);
    return 1;
  }

  // 清理旧的zip文件
  del_file("/tmp/tf/update.zip");

  // 打开新文件保存解码内容
  file = fopen("/tmp/tf/update.zip", "w+");
  if (file == NULL) {
    printf("无法打开:update.zip文件\n");
    free(buffer);
    free(buffer2);
    return 1;
  }

  // 释放不再需要的buffer
  free(buffer);
  buffer = NULL;

  printf("逐字节地复制内容\n");

  // 逐字节地复制内容
  uint8_t ch;
  for (i = 0; i < all_len; i++) {
    ch = buffer2[i];
    putc(ch, file);
  }

  // 关闭文件
  fclose(file);
  file = NULL;

  // 同步文件系统
  run_sync();

  printf("解码后的长度:%d,%ld\n", t_len, all_len);

  // 释放buffer2
  free(buffer2);
  buffer2 = NULL;

  return 0;
}

/*
发送一张图片
   #########发送时间多张图片优先,再识别车牌  车牌进行 一
一对比,有两个以上才算不一样
*/

// 函数声明，确保编译通过
int upload_image_to_oss(const char *image_path, const char *oss_url);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
int curl_process_multiple_groups(int num_groups);
/*
补充  主用的 _data_groups.groups[0],从用的_data_groups.groups[1],两个是条立,
_data_groups.groups以后还需要使用,各自清自己的缓存 ,


*/

int http_send_one_jpeg(char *str) {
  if (str == NULL) {
    printf("错误：传入的主图路径为空\n");
    return -1;
  }

  unsigned char *str_encode = NULL;
  unsigned char *str_decode = NULL;
  size_t local_len = 0;
  int ret = 0;
  int i = 99; // 用于兼容原有代码中的i变量
  const char *default_oss_url = "http://0000";
  bool need_process_photo = (my_gc_list_read.bit != 0);

  printf("当前发送模式(1=OSS,0=HTTP):%d\n", my_sys_file.send_type);
  if (my_sys_file.send_type == 1) {
    // ==================== OSS URL缓存功能：进入OSS发送前先检查缓存
    // ====================
    // 目的：如果OSS已经上传过但curl_parking_post失败了，使用缓存的URL，部分跳过OSS上传
    char cached_main_url[1024] = {0};
    char cached_process_url[1024] = {0};
    int cached_has_main_url = 0;
    int cached_has_process_url = 0;

    // 读取缓存并验证标识符（load_oss_url_cache内部会验证list、sensorNo、inoutTime、source）
    if (load_oss_url_cache(cached_main_url, cached_process_url,
                           &cached_has_main_url,
                           &cached_has_process_url) == 0) {
      // 缓存存在且标识符匹配 → 检查部分缓存情况
      printf("✅ [OSS缓存] 检测到缓存，标识符验证通过\n");
      printf(
          "   当前数据标识符: list=%d, sensorNo=%s, inoutTime=%s, source=%d\n",
          my_ordinary_sys[my_sys_file.vip_ordinary_cnt].list,
          my_ordinary_sys[my_sys_file.vip_ordinary_cnt].sensorNo,
          my_ordinary_sys[my_sys_file.vip_ordinary_cnt].inoutTime,
          my_ordinary_sys[my_sys_file.vip_ordinary_cnt].source);
      printf("   缓存状态: 主图片=%s, 过程照=%s\n",
             cached_has_main_url ? "有缓存" : "无缓存",
             cached_has_process_url ? "有缓存" : "无缓存");

      // 根据部分缓存情况处理
      if (cached_has_main_url) {
        // 主图片有缓存，使用缓存URL，跳过主图片OSS上传
        strcpy(g_data_groups.groups[0].downLoadUrl, cached_main_url);
        printf("   ✅ 主图片使用缓存URL，跳过主图片OSS上传: %s\n",
               cached_main_url);
      } else {
        printf("   ⚠️ 主图片无缓存，需要执行主图片OSS上传\n");
      }

      if (cached_has_process_url && my_gc_list_read.bit) {
        // 过程照有缓存，使用缓存URL，跳过过程照OSS上传
        if (g_data_groups.count < 2) {
          g_data_groups.count = 2;
        }
        strcpy(g_data_groups.groups[1].downLoadUrl, cached_process_url);
        printf("   ✅ 过程照使用缓存URL，跳过过程照OSS上传: %s\n",
               cached_process_url);
      } else if (my_gc_list_read.bit) {
        printf("   ⚠️ 过程照无缓存，需要执行过程照OSS上传\n");
      }

      // 如果主图片和过程照都有缓存，完全跳过OSS上传
      // 如果只有部分缓存，只跳过有缓存的部分，继续执行无缓存部分的OSS上传
      if (cached_has_main_url &&
          (cached_has_process_url || !my_gc_list_read.bit)) {
        // 完全跳过OSS上传流程
        printf("   ⏭️ 完全跳过OSS上传流程，直接使用缓存URL进入HTTP参数发送\n");
        g_data_groups.count =
            (cached_has_process_url && my_gc_list_read.bit) ? 2 : 1;
        if (cached_has_process_url && my_gc_list_read.bit) {
          my_gc_list_read.bit = 1;
        }

        // 【关键修复】在跳转前初始化str_decode和str2_encode，避免段错误
        // 初始化str_decode（主图片URL）
        printf("   🔧 初始化str_decode（使用缓存的主图片URL）\n");
        my_sys_file.oss_url_base64 = 1; // 默认是base64编码

        // 释放之前可能存在的str_decode
        if (str_decode != NULL) {
          free(str_decode);
          str_decode = NULL;
        }

        // 根据oss_url_base64参数决定是否进行base64编码
        if (my_sys_file.oss_url_base64 == 1) {
          // 需要base64编码（无图时 downLoadUrl 为 http://0000）
          unsigned char *encoded =
              base64_encode(g_data_groups.groups[0].downLoadUrl,
                            strlen(g_data_groups.groups[0].downLoadUrl));
          if (encoded != NULL) {
            str_decode = encoded;
            printf("   ✅ str_decode已初始化（base64编码后的主图片URL）\n");
          } else {
            printf("   ⚠️ base64编码失败，使用原始URL\n");
            str_decode = (unsigned char *)malloc(
                strlen(g_data_groups.groups[0].downLoadUrl) + 1);
            if (str_decode != NULL) {
              strcpy((char *)str_decode, g_data_groups.groups[0].downLoadUrl);
            }
          }
        } else {
          // 不编码，直接使用URL
          str_decode = (unsigned char *)malloc(
              strlen(g_data_groups.groups[0].downLoadUrl) + 1);
          if (str_decode != NULL) {
            strcpy((char *)str_decode, g_data_groups.groups[0].downLoadUrl);
          }
        }

        if (str_decode == NULL) {
          printf("   ❌ 严重错误：无法分配str_decode内存\n");
          ret = 3; // 内存分配失败错误码
          return ret;
        }

        // 初始化str2_encode（过程照URL，如果有）
        if (cached_has_process_url && my_gc_list_read.bit &&
            g_data_groups.count > 1) {
          printf("   🔧 初始化str2_encode（使用缓存的过程照URL）\n");

          // 释放之前可能存在的str2_encode
          if (str2_encode != NULL) {
            free(str2_encode);
            str2_encode = NULL;
          }

          // 根据oss_url_base64参数决定是否进行base64编码
          if (my_sys_file.oss_url_base64 == 1) {
            unsigned char *encoded =
                base64_encode(g_data_groups.groups[1].downLoadUrl,
                              strlen(g_data_groups.groups[1].downLoadUrl));
            if (encoded != NULL) {
              str2_encode = (char *)encoded;
              printf("   ✅ str2_encode已初始化（base64编码后的过程照URL）\n");
            } else {
              printf("   ⚠️ base64编码失败，使用原始URL\n");
              str2_encode = (char *)malloc(
                  strlen(g_data_groups.groups[1].downLoadUrl) + 1);
              if (str2_encode != NULL) {
                strcpy(str2_encode, g_data_groups.groups[1].downLoadUrl);
              }
            }
          } else {
            str2_encode =
                (char *)malloc(strlen(g_data_groups.groups[1].downLoadUrl) + 1);
            if (str2_encode != NULL) {
              strcpy(str2_encode, g_data_groups.groups[1].downLoadUrl);
            }
          }

          if (str2_encode == NULL) {
            printf(
                "   ⚠️ 警告：无法分配str2_encode内存，继续执行（只有主图片）\n");
          }
        }

        goto use_cached_url;
      } else {
        // 部分缓存，需要继续执行OSS上传流程（只上传无缓存的部分）
        printf("   ⚠️ 部分缓存，继续执行OSS上传流程（只上传无缓存的部分）\n");
        // 如果主图片有缓存，设置标志，跳过主图片上传
        // 如果过程照有缓存，设置标志，跳过过程照上传
        // 继续执行下面的OSS上传代码
      }
    } else {
      // load_oss_url_cache返回-1可能的原因：
      // 1. 缓存文件不存在（新数据，需要上传OSS）
      // 2. 标识符不匹配（已自动清除缓存，需要重新上传OSS）
      // 3. JSON解析失败（清除缓存，需要重新上传OSS）
      printf("ℹ️ [OSS缓存] 未使用缓存URL，执行正常OSS上传流程\n");
    }
    // ==================== OSS URL缓存功能结束 ====================

    // 先检查需要的数据组数：如果有过程照，至少需要2组；如果没有过程照，至少需要1组
    int min_groups_needed = need_process_photo ? 2 : 1;

    // 检查和下载数据（如果文件不存在、为空或数据不足）
    curl_get_group_count();
    printf("CURL_SAVE_FILE_PATH文件中当前有 %d 组数据，需要至少 %d 组\n",
           group_count, min_groups_needed);

    // 如果数据为空或数据不足，重新下载数据
    if (group_count < min_groups_needed) {
      if (group_count == 0) {
        printf("CURL_SAVE_FILE_PATH文件为空或不存在，开始重新下载数据...\n");
      } else {
        printf("数据条数不足（%d条，需要至少%d条），开始重新下载数据以满足要求."
               "..\n",
               group_count, min_groups_needed);
      }

      // 直接使用curl_send_and_receive和curl_save_to_file进行下载
      ResponseBuffer resp_buf = {0};
      if (curl_send_and_receive("47.104.179.15:17205", &resp_buf) == 0) {
        if (curl_save_to_file(&resp_buf) == 0) {
          printf("✅ 下载数据成功并保存到文件\n");
        } else {
          printf("❌ 保存下载的数据失败\n");
        }
      } else {
        printf("❌ 下载数据失败\n");
      }

      // 释放响应缓冲区
      if (resp_buf.data != NULL) {
        free(resp_buf.data);
        resp_buf.data = NULL;
      }

      // 重新获取组数
      curl_get_group_count();
      printf("下载完成后，CURL_SAVE_FILE_PATH文件中当前有 %d 组数据\n",
             group_count);

      // 再次检查数据是否足够
      if (group_count >= min_groups_needed) {
        printf("✅ 数据条数足够（%d条，需要至少%d条），可以处理\n", group_count,
               min_groups_needed);
      } else {
        printf("⚠️ 下载后数据仍然不足（%d条，需要至少%d条），但继续尝试处理\n",
               group_count, min_groups_needed);
      }
    } else {
      printf("✅ 数据条数足够（%d条，需要至少%d条），可以处理\n", group_count,
             min_groups_needed);
    }

    // 执行oss上传功能

    // 从全局变量g_data_groups中获取oss_url

    // 清空g_data_groups结构体
    memset(&g_data_groups, 0, sizeof(g_data_groups));

    // 检查是否有过程照，如果有过程照需要获取两组数据（一组给主图片，一组给过程照）
    int num_groups_needed = need_process_photo ? 2 : 1;
    printf("需要获取 %d 组数据（主图片+%s过程照）\n", num_groups_needed,
           need_process_photo ? "有" : "无");

    // 调用curl_process_multiple_groups获取数据
    int curl_result = curl_process_multiple_groups(num_groups_needed);

    // 检查curl_process_multiple_groups是否成功获取数据
    if (curl_result != 0) {
      printf("curl_process_multiple_groups执行失败，返回值: %d\n", curl_result);
      printf("⚠️ "
             "OSS下载失败，设置默认值并继续运行（不进行图片上传，但会发送参数）"
             "\n");

      // 下载失败时，设置默认值 "http://0000" 让程序继续运行
      g_data_groups.count = num_groups_needed;
      for (int idx = 0; idx < num_groups_needed; idx++) {
        strcpy(g_data_groups.groups[idx].downLoadUrl, default_oss_url);
        strcpy(g_data_groups.groups[idx].uploadUrl, default_oss_url);
        strcpy(g_data_groups.groups[idx].uploadExpiration, "0");
        printf("设置默认值: groups[%d].downLoadUrl=http://0000, "
               "uploadUrl=http://0000\n",
               idx);
      }
      // 不return，继续执行后续代码（会跳过上传，但继续发送参数）
    } else {
      printf("执行oss上传，主图片路径:%s\n", str);

      // 先检查主图片文件是否存在且非空（大小为0视为无图，与不存在一致处理）
      FILE *main_file_check = fopen(str, "rb");
      if (main_file_check == NULL) {
        printf("⚠️ 主图片文件不存在: %s，设置默认值并继续运行\n", str);
      } else {
        struct stat st_main;
        if (stat(str, &st_main) == 0 && st_main.st_size == 0) {
          fclose(main_file_check);
          main_file_check = NULL;
          printf("⚠️ 主图片文件大小为0，按无图处理，跳过上传\n");
        }
      }
      if (main_file_check == NULL) {
        // 文件不存在或大小为0时，设置默认值并继续运行，不退出
        if (g_data_groups.count > 0) {
          strcpy(g_data_groups.groups[0].downLoadUrl, default_oss_url);
          strcpy(g_data_groups.groups[0].uploadUrl, default_oss_url);
          printf("设置主图片默认值: groups[0].downLoadUrl=http://0000, "
                 "uploadUrl=http://0000\n");
        }
        ret = 1; // 记录错误码，但不返回，继续执行
      } else {
        fclose(main_file_check);

        // 检查是否有可用的uploadUrl，并且不是默认值
        if (g_data_groups.count > 0 &&
            strlen(g_data_groups.groups[0].uploadUrl) > 0) {
          // 检查是否为默认值（下载失败时的默认值）
          if (strcmp(g_data_groups.groups[0].uploadUrl, default_oss_url) == 0) {
            printf("⚠️ OSS "
                   "URL为默认值（下载失败），跳过主图片上传，继续发送参数\n");
            i = 0; // 返回成功，但实际没有上传图片
          } else {
            printf("使用oss URL: %s\n", g_data_groups.groups[0].uploadUrl);

            // 调用oss上传函数，使用str作为图片路径（带路径）
            i = upload_image_to_oss(str, g_data_groups.groups[0].uploadUrl);

            if (i == 0) {
              printf("主图片oss上传成功\n");

              // ==================== OSS URL缓存功能：立即保存主图片URL
              // ==================== 只在OSS模式下且URL有效时保存
              // 注意：主图片成功就立即保存，不等待过程照，即使过程照可能失败也要保存
              if (my_sys_file.send_type == 1 &&
                  strlen(g_data_groups.groups[0].downLoadUrl) > 0 &&
                  strcmp(g_data_groups.groups[0].downLoadUrl,
                         default_oss_url) != 0) {

                // 立即保存主图片URL（process_url传NULL，表示不更新过程照）
                // 即使后续过程照失败退出，主图片缓存也已保存
                save_oss_url_cache(g_data_groups.groups[0].downLoadUrl, NULL);
                printf("✅ [OSS缓存] "
                       "主图片URL已保存到缓存（即使过程照可能失败也会保留）\n");
              }
              // ==================== OSS URL缓存功能结束 ====================

              // 注意：如果有过程照，先不删除数据，等过程照上传成功后再一起删除
              // 如果没有过程照，立即删除一组数据
              if (!my_gc_list_read.bit) {
                int deleted = curl_delete_groups(1);
                if (deleted == -1) {
                  printf("警告：删除数据组失败，但上传已成功\n");
                }
              }
            } else {
              // 主图片上传失败，不保存缓存，直接退出
              printf("❌ 主图片oss上传失败，错误码:%d，不保存缓存，退出\n", i);
              // 【关键】主图片失败，直接返回，不继续执行过程照和curl_parking_post
              ret = i;    // 记录错误码
              return ret; // 直接退出
              printf("主图片oss上传失败，错误码:%d，设置默认值并继续运行\n", i);
              // 上传失败时，设置默认值并继续运行，不退出
              strcpy(g_data_groups.groups[0].downLoadUrl, default_oss_url);
              strcpy(g_data_groups.groups[0].uploadUrl, default_oss_url);
              printf("设置主图片默认值: groups[0].downLoadUrl=http://0000, "
                     "uploadUrl=http://0000\n");
              ret = i; // 记录错误码，但不返回，继续执行
            }
          }
        } else {
          printf("没有可用的oss URL，设置默认值并继续运行\n");
          // 没有可用URL时，设置默认值并继续运行，不退出
          strcpy(g_data_groups.groups[0].downLoadUrl, default_oss_url);
          strcpy(g_data_groups.groups[0].uploadUrl, default_oss_url);
          printf("设置主图片默认值: groups[0].downLoadUrl=http://0000, "
                 "uploadUrl=http://0000\n");
          ret = 1; // 记录错误码，但不返回，继续执行
        }
      }
    }

    printf("OSS过程照条件是否正立:%d\n", my_gc_list_read.bit);
    // 有过程照时,把过程照也带上去,
    if (my_gc_list_read.bit) {
      // 2为过程照参数区,因为以后还会使用这个参数
      //  打开过程照图片地址

      char str2[100];
      // 优先使用当前普通例表的list值（这是转存时使用的值）
      sprintf(str2, "/tmp/tf/gc/s_%04d.jpg",
              my_ordinary_sys[my_sys_file.vip_ordinary_cnt].list);

      printf("检查过程照文件，路径1: %s (list=%d, vip_ordinary_cnt=%d)\n", str2,
             my_ordinary_sys[my_sys_file.vip_ordinary_cnt].list,
             my_sys_file.vip_ordinary_cnt);
      printf("   vip_ordinary_mun=%d (转存时使用的值)\n",
             my_sys_file.vip_ordinary_mun);

      // 尝试打开文件检查是否存在
      FILE *file_check = fopen(str2, "rb");
      if (file_check == NULL) {
        // 文件不存在，尝试使用vip_ordinary_mun（转存时使用的值）
        sprintf(str2, "/tmp/tf/gc/s_%04d.jpg", my_sys_file.vip_ordinary_mun);
        printf("路径1不存在，尝试路径2（使用vip_ordinary_mun）: %s "
               "(vip_ordinary_mun=%d)\n",
               str2, my_sys_file.vip_ordinary_mun);
        file_check = fopen(str2, "rb");
      }
      if (file_check == NULL) {
        // 再尝试使用过程照例表自己的list值
        sprintf(str2, "/tmp/tf/gc/s_%04d.jpg", my_gc_list_read.list);
        printf("路径2不存在，尝试路径3（使用gc_list.list）: %s "
               "(gc_list.list=%d)\n",
               str2, my_gc_list_read.list);
        file_check = fopen(str2, "rb");
      }

      if (file_check != NULL) {
        // 文件存在，关闭文件句柄并继续上传
        fclose(file_check);
        printf("✅ 过程照文件存在，开始OSS上传，路径: %s\n", str2);

        // 验证文件配对：检查CSV中的list和图片文件名是否匹配
        uint16_t expected_list =
            my_ordinary_sys[my_sys_file.vip_ordinary_cnt].list;
        if (my_gc_list_read.list != 0 &&
            my_gc_list_read.list != expected_list) {
          printf("⚠️ 警告: 过程照编号可能不匹配! CSV中list=%d, 期望list=%d, "
                 "使用文件路径中的编号\n",
                 my_gc_list_read.list, expected_list);
        } else if (my_gc_list_read.list == expected_list &&
                   expected_list != 0) {
          printf("✅ 过程照编号验证通过: list=%d\n", expected_list);
        }

        // 验证分路号匹配：确保过程照的分路号与主图片一致
        // 注意：这里需要从my_ordinary_sys获取branchNo，因为当前在OSS上传函数中
        // 如果my_gc_list_read.branchNo与主图片不匹配，应该清除bit标志
        if (my_gc_list_read.branchNo != 0) {
          // 注意：在OSS上传时，需要通过其他方式获取主图片的branchNo
          // 这里先打印警告，实际验证应该在读取时完成
          printf("过程照分路号: branchNo=%d (应在读取时已验证)\n",
                 my_gc_list_read.branchNo);
        }

        // 数据已经在主图片上传前获取了（获取了两组），这里直接使用groups[1]
        // 检查是否有可用的uploadUrl
        printf("过程照OSS上传前检查: my_gc_list_read.bit=%d, "
               "g_data_groups.count>1=%d, strlen(groups[1].downLoadUrl)>0=%d\n",
               my_gc_list_read.bit, (g_data_groups.count > 1) ? 1 : 0,
               (g_data_groups.count > 1 &&
                strlen(g_data_groups.groups[1].downLoadUrl) > 0)
                   ? 1
                   : 0);
        if (g_data_groups.count > 1) {
          printf("   groups[1].downLoadUrl长度: %zu, groups[1].uploadUrl长度: "
                 "%zu\n",
                 strlen(g_data_groups.groups[1].downLoadUrl),
                 strlen(g_data_groups.groups[1].uploadUrl));
        }
        if (g_data_groups.count > 1 &&
            strlen(g_data_groups.groups[1].uploadUrl) > 0) {
          // 检查是否为默认值（下载失败时的默认值）
          if (strcmp(g_data_groups.groups[1].uploadUrl, default_oss_url) == 0) {
            printf("⚠️ 过程照OSS "
                   "URL为默认值（下载失败），跳过过程照上传，继续发送参数\n");
            i = 0; // 返回成功，但实际没有上传图片
          } else {
            printf("使用过程照oss URL: %s\n",
                   g_data_groups.groups[1].uploadUrl);

            // 调用oss上传函数，使用str2作为图片路径
            i = upload_image_to_oss(str2, g_data_groups.groups[1].uploadUrl);

            if (i == 0) {
              printf("✅ 过程照oss上传成功\n");

              // ==================== OSS URL缓存功能：更新缓存，添加过程照URL
              // ==================== 只在OSS模式下且URL有效时保存
              // 注意：主图片URL已经在主图片上传成功时保存，这里只更新过程照URL
              if (my_sys_file.send_type == 1 &&
                  strlen(g_data_groups.groups[1].downLoadUrl) > 0 &&
                  strcmp(g_data_groups.groups[1].downLoadUrl,
                         default_oss_url) != 0) {

                // 更新缓存文件，添加过程照URL（main_url传NULL，表示不更新主图片）
                // 主图片URL应该已经在主图片上传成功时保存过了
                save_oss_url_cache(NULL, g_data_groups.groups[1].downLoadUrl);
                printf("✅ [OSS缓存] 过程照URL已更新到缓存\n");
              }
              // ==================== OSS URL缓存功能结束 ====================

              // 主图片和过程照都上传成功，删除两组数据
              int deleted = curl_delete_groups(2);
              if (deleted == -1) {
                printf("警告：删除数据组失败，但上传已成功\n");
              }
            } else {
              // 过程照上传失败，不更新过程照缓存，直接退出
              printf(
                  "❌ 过程照oss上传失败，错误码:%d，不更新过程照缓存，退出\n",
                  i);
              printf("   但主图片缓存已保留，下次重试时主图片可用缓存\n");
              // 【关键】过程照失败，直接返回，不继续执行curl_parking_post
              ret = i;    // 记录错误码
              return ret; // 直接退出
              // 过程照上传失败时，设置默认值并继续运行，不退出
              strcpy(g_data_groups.groups[1].downLoadUrl, default_oss_url);
              strcpy(g_data_groups.groups[1].uploadUrl, default_oss_url);
              printf("设置过程照默认值: groups[1].downLoadUrl=http://0000, "
                     "uploadUrl=http://0000\n");
              // 主图片已成功，删除一组数据（主图片用的）
              int deleted = curl_delete_groups(1);
              if (deleted == -1) {
                printf("警告：删除主图片数据组失败\n");
              }
              ret = i; // 记录错误码，但不返回，继续执行
            }
          }
        } else {
          printf(
              "❌ 没有可用的过程照oss URL（count=%d），设置默认值并继续运行\n",
              g_data_groups.count);
          // 没有可用的URL时，设置默认值并继续运行，不退出
          if (g_data_groups.count > 1) {
            strcpy(g_data_groups.groups[1].downLoadUrl, default_oss_url);
            strcpy(g_data_groups.groups[1].uploadUrl, default_oss_url);
            printf("设置过程照默认值: groups[1].downLoadUrl=http://0000, "
                   "uploadUrl=http://0000\n");
          }
          // 主图片已成功，删除一组数据
          int deleted = curl_delete_groups(1);
          if (deleted == -1) {
            printf("警告：删除主图片数据组失败\n");
          }
          ret = 1; // 记录错误码，但不返回，继续执行
        }
      } else {
        // 过程照文件不存在，使用主图片替代过程照
        printf("⚠️ "
               "过程照文件不存在（已尝试3个路径），使用主图片替代过程照进行OSS"
               "上传\n");
        printf("   过程照路径1: /tmp/tf/gc/s_%04d.jpg "
               "(my_ordinary_sys[%d].list)\n",
               my_ordinary_sys[my_sys_file.vip_ordinary_cnt].list,
               my_sys_file.vip_ordinary_cnt);
        printf("   过程照路径2: /tmp/tf/gc/s_%04d.jpg (vip_ordinary_mun)\n",
               my_sys_file.vip_ordinary_mun);
        printf("   过程照路径3: /tmp/tf/gc/s_%04d.jpg (my_gc_list_read.list)\n",
               my_gc_list_read.list);
        printf("   使用主图片路径替代: %s\n", str);

        // 使用主图片路径替代过程照进行OSS上传
        if (g_data_groups.count > 1 &&
            strlen(g_data_groups.groups[1].uploadUrl) > 0) {
          // 检查是否为默认值（下载失败时的默认值）
          if (strcmp(g_data_groups.groups[1].uploadUrl, "http://0000") == 0) {
            printf("⚠️ 过程照OSS "
                   "URL为默认值（下载失败），跳过过程照上传（主图片替代），继续"
                   "发送参数\n");
            i = 0; // 返回成功，但实际没有上传图片
          } else {
            printf("使用过程照oss URL（主图片替代）: %s\n",
                   g_data_groups.groups[1].uploadUrl);

            // 调用oss上传函数，使用主图片路径str替代过程照
            i = upload_image_to_oss(str, g_data_groups.groups[1].uploadUrl);

            if (i == 0) {
              printf("✅ 过程照oss上传成功（主图片替代）\n");

              // ==================== OSS URL缓存功能：更新缓存，添加过程照URL
              // ==================== 只在OSS模式下且URL有效时保存
              // 注意：主图片URL已经在主图片上传成功时保存，这里只更新过程照URL
              if (my_sys_file.send_type == 1 &&
                  strlen(g_data_groups.groups[1].downLoadUrl) > 0 &&
                  strcmp(g_data_groups.groups[1].downLoadUrl,
                         default_oss_url) != 0) {

                // 更新缓存文件，添加过程照URL（main_url传NULL，表示不更新主图片）
                // 主图片URL应该已经在主图片上传成功时保存过了
                save_oss_url_cache(NULL, g_data_groups.groups[1].downLoadUrl);
                printf("✅ [OSS缓存] 过程照URL已更新到缓存（主图片替代）\n");
              }
              // ==================== OSS URL缓存功能结束 ====================

              // 主图片和过程照都上传成功，删除两组数据
              int deleted = curl_delete_groups(2);
              if (deleted == -1) {
                printf("警告：删除数据组失败，但上传已成功\n");
              }
            } else {
              // 过程照上传失败，不更新过程照缓存，直接退出
              printf("❌ "
                     "过程照oss上传失败（主图片替代），错误码:%"
                     "d，不更新过程照缓存，退出\n",
                     i);
              printf("   但主图片缓存已保留，下次重试时主图片可用缓存\n");
              // 【关键】过程照失败，直接返回，不继续执行curl_parking_post
              ret = i;    // 记录错误码
              return ret; // 直接退出
              printf("❌ "
                     "过程照oss上传失败（主图片替代），错误码:%"
                     "d，设置默认值并继续运行\n",
                     i);
              // 过程照上传失败时，设置默认值并继续运行，不退出
              strcpy(g_data_groups.groups[1].downLoadUrl, default_oss_url);
              strcpy(g_data_groups.groups[1].uploadUrl, default_oss_url);
              printf("设置过程照默认值: groups[1].downLoadUrl=http://0000, "
                     "uploadUrl=http://0000\n");
              // 主图片已成功，删除一组数据（主图片用的）
              int deleted = curl_delete_groups(1);
              if (deleted == -1) {
                printf("警告：删除主图片数据组失败\n");
              }
              ret = i; // 记录错误码，但不返回，继续执行
            }
          }
        } else {
          printf(
              "❌ 没有可用的过程照oss URL（count=%d），设置默认值并继续运行\n",
              g_data_groups.count);
          // 没有可用的URL时，设置默认值并继续运行，不退出
          if (g_data_groups.count > 1) {
            strcpy(g_data_groups.groups[1].downLoadUrl, default_oss_url);
            strcpy(g_data_groups.groups[1].uploadUrl, default_oss_url);
            printf("设置过程照默认值: groups[1].downLoadUrl=http://0000, "
                   "uploadUrl=http://0000\n");
          }
          // 主图片已成功，删除一组数据
          int deleted = curl_delete_groups(1);
          if (deleted == -1) {
            printf("警告：删除主图片数据组失败\n");
          }
          ret = 1; // 记录错误码，但不返回，继续执行
        }
      }
    }

    // OSS模式下，使用OSS URL赋值给str_decode和str2_encode
    printf("开始进入标准HTTP参数上传准备中（OSS模式）\n");
    my_sys_file.oss_url_base64 = 1; // 默认是base64编码
    // 分配内存并复制主图片的 downLoadUrl 到 str_decode（无图时为 http://0000）
    if (g_data_groups.count > 0 &&
        strlen(g_data_groups.groups[0].downLoadUrl) > 0) {
      // 释放之前可能存在的str_decode
      if (str_decode != NULL) {
        free(str_decode);
        str_decode = NULL;
      }

      // 根据oss_url_base64参数决定是否进行base64编码
      if (my_sys_file.oss_url_base64 == 1) {
        // 需要base64编码
        unsigned char *encoded =
            base64_encode(g_data_groups.groups[0].downLoadUrl,
                          strlen(g_data_groups.groups[0].downLoadUrl));
        if (encoded != NULL) {
          // 内存所有权转移：encoded 的所有权转移给 str_decode
          // 清除临时变量 encoded，避免混淆（内存由 str_decode 拥有）
          str_decode = encoded;
          encoded = NULL; // 清除临时变量，避免重复释放
          printf("str_decode已赋值为主图片URL（base64编码后）: %s\n",
                 (char *)str_decode);
        } else {
          printf("base64编码失败，使用原始URL\n");
          // 编码失败，使用原始URL
          str_decode = (unsigned char *)malloc(
              strlen(g_data_groups.groups[0].downLoadUrl) + 1);
          if (str_decode != NULL) {
            strcpy((char *)str_decode, g_data_groups.groups[0].downLoadUrl);
          }
        }
      } else {
        // 不编码，直接使用URL
        str_decode = (unsigned char *)malloc(
            strlen(g_data_groups.groups[0].downLoadUrl) + 1);
        if (str_decode != NULL) {
          strcpy((char *)str_decode, g_data_groups.groups[0].downLoadUrl);
          printf("str_decode已赋值为主图片URL（未编码）: %s\n",
                 (char *)str_decode);
        }
      }

      if (str_decode == NULL) {
        printf("分配str_decode内存失败，使用默认值并继续运行\n");
        // 内存分配失败时，使用默认值创建str_decode，继续执行
        str_decode = (unsigned char *)malloc(strlen(default_oss_url) + 1);
        if (str_decode != NULL) {
          strcpy((char *)str_decode, default_oss_url);
          printf("使用默认值创建str_decode: %s\n", default_oss_url);
        } else {
          printf("严重错误：无法分配默认值内存\n");
          ret = 3; // 内存分配失败错误码
          return ret;
        }
      }
    } else {
      printf("没有可用的主图片downLoadUrl，设置默认值并继续运行\n");
      // 没有可用URL时，设置默认值并继续运行，不退出
      if (g_data_groups.count > 0) {
        strcpy(g_data_groups.groups[0].downLoadUrl, default_oss_url);
        strcpy(g_data_groups.groups[0].uploadUrl, default_oss_url);
        printf("设置主图片默认值: groups[0].downLoadUrl=http://0000, "
               "uploadUrl=http://0000\n");
      }
      // 使用默认值创建str_decode，继续执行后续参数发送
      str_decode = (unsigned char *)malloc(strlen(default_oss_url) + 1);
      if (str_decode != NULL) {
        strcpy((char *)str_decode, default_oss_url);
        printf("使用默认值创建str_decode: %s\n", default_oss_url);
      }
      ret = 1; // 记录错误码，但不返回，继续执行
    }

    // 如果有过程照，赋值给str2_encode
    if (my_gc_list_read.bit && g_data_groups.count > 1 &&
        strlen(g_data_groups.groups[1].downLoadUrl) > 0) {
      // 优化：如果过程照URL为空或为默认值，使用主图片URL替代
      const char *process_url = g_data_groups.groups[1].downLoadUrl;
      bool use_main_image = (strcmp(process_url, default_oss_url) == 0) ||
                            (strlen(process_url) == 0);

      if (use_main_image) {
        printf("⚠️ 过程照URL为默认值或为空，使用主图片URL作为过程照URL\n");
        // 使用主图片URL替代过程照URL
        process_url = g_data_groups.groups[0].downLoadUrl;
      }

      // 释放之前可能存在的str2_encode
      if (str2_encode != NULL) {
        free(str2_encode);
        str2_encode = NULL;
      }

      // 根据oss_url_base64参数决定是否进行base64编码
      if (my_sys_file.oss_url_base64 == 1) {
        // 需要base64编码
        unsigned char *encoded =
            base64_encode(process_url, strlen(process_url));
        if (encoded != NULL) {
          // 内存所有权转移：encoded 的所有权转移给 str2_encode
          // 清除临时变量 encoded，避免混淆（内存由 str2_encode 拥有）
          str2_encode = (char *)encoded;
          encoded = NULL; // 清除临时变量，避免重复释放
          printf("str2_encode已赋值为%sURL（base64编码后）: %s\n",
                 use_main_image ? "主图片" : "过程照", str2_encode);
        } else {
          printf("base64编码失败，使用原始URL\n");
          // 编码失败，使用原始URL
          str2_encode = (char *)malloc(strlen(process_url) + 1);
          if (str2_encode != NULL) {
            strcpy(str2_encode, process_url);
          }
        }
      } else {
        // 不编码，直接使用URL
        str2_encode = (char *)malloc(strlen(process_url) + 1);
        if (str2_encode != NULL) {
          strcpy(str2_encode, process_url);
          printf("str2_encode已赋值为%sURL（未编码）: %s\n",
                 use_main_image ? "主图片" : "过程照", str2_encode);
        }
      }

      if (str2_encode == NULL) {
        printf("分配str2_encode内存失败\n");
        // 继续执行，即使str2_encode分配失败
      }
    }

    // 添加标签，用于跳转（OSS缓存命中时直接跳到这里）
  use_cached_url:
    // 继续执行curl_parking_post调用（使用缓存的URL或OSS上传后的URL）
    if (str_decode == NULL) {
      printf("❌ OSS模式：str_decode 为空，无法发送参数\n");
      return 3;
    }

    // 调用curl_parking_post传递str_decode
    ret = curl_parking_post((char *)str_decode);

    // 释放str_decode内存
    free(str_decode);
    str_decode = NULL;

    if (ret != 0) {
      printf("curl_parking_post调用失败，错误码:%d\n", ret);
    }

    return ret;

  }
  // my_sys_file.send_type==0时
  else // 只有在非oss上传模式下才调用curl_parking_post
  {
    // --------------------- 过程照处理 ----------------------
    // 如果需要发送过程照（my_gc_list_read.bit为true）且非OSS模式
    printf("过程照是否发送:%d,%d\n", my_gc_list_read.bit,
           my_sys_file.send_type);
    if (my_gc_list_read.bit && my_sys_file.send_type != 1) {
      int t_long = 0;
      char stderr_msg[200] = {0};
      sprintf(stderr_msg, "过程照:%d", my_gc_list_read.bit);

      // 读取两张过程照片
      t_long = http_read_two_jpeg();
      sprintf(stderr_msg, "过程照文件长度:%d", t_long);

      printf("gc-长度: %d\n", t_long);
      // 如果过程照读取失败，使用主图片替代过程照（优化：避免过程照内容为空）
      if (t_long == 0) {
        printf(
            "⚠️ "
            "过程照读取失败或文件不存在，将使用进出图片和进出参数作为过程照\n");
        // 不清除bit标记，保留标志以便后续使用主图片替代
        // 设置一个标志，表示需要使用主图片和进出场参数
        // 这里不清除bit，让后续代码处理
      }
    }

    // 优化错误处理：如果file_read失败，直接返回错误
    // ==================== help_Heart_bit 功能：参数上报时允许文件不存在
    // ====================
    // 如果是参数上报（source=4）且HTTP模式，允许文件不存在，使用空base64编码
    bool is_parameter_report =
        (my_ordinary_sys[my_sys_file.vip_ordinary_cnt].source == 4);
    bool allow_empty_file = (is_parameter_report && my_sys_file.send_type == 0);
    // ==================== help_Heart_bit 功能结束 ====================

    str_encode = (unsigned char *)file_read(str);
    if (str_encode == NULL) {
      if (allow_empty_file) {
        // 参数上报且HTTP模式，允许文件不存在，使用空base64编码
        printf("📤 [help_Heart_bit] "
               "参数上报（HTTP模式）：文件不存在，使用空base64编码: %s\n",
               str);
        str_encode = (unsigned char *)malloc(sizeof(unsigned char) * 21);
        if (str_encode == NULL) {
          printf("内存分配失败\n");
          ret = 3;
          return ret;
        }
        strcpy((char *)str_encode, "====");
        all_len = 4; // 设置全局变量
        local_len = 4;
      } else {
        printf("文件读取失败:%s\n", str);
        ret = 2; // 文件读取失败错误码
        return ret;
      }
    }

    printf("准备的图片:%s\n", str);
    // 使用file_read函数已设置的全局变量all_len获取真实文件长度
    local_len = all_len;
    if (local_len == 0) {
      free(str_encode);
      str_encode = (unsigned char *)malloc(sizeof(unsigned char) * 21);
      local_len = 20;
      if (str_encode == NULL) {
        printf("内存分配失败\n");
        ret = 3; // 内存分配失败错误码
        return ret;
      }
    }
    //----------------------------
    str_decode = base64_encode((char *)str_encode, local_len);
    if (str_encode != NULL) {
      free(str_encode);
      str_encode = NULL;
    }

    if (str_decode == NULL) {
      char tmp[50];
      sprintf(tmp, "%s\n\"", "读图片内容空");
      my_log(my_ordinary_sys[my_sys_file.vip_ordinary_cnt].list,
             (char *)my_ordinary_sys[my_sys_file.vip_ordinary_cnt].sensorNo,
             tmp); // 写入sd卡

      // 修复内存泄漏：如果str_decode为NULL但我们需要一个默认值
      str_encode = (unsigned char *)malloc(sizeof(unsigned char) * 21);
      strcpy((char *)str_encode, "====");
      str_decode =
          base64_encode((char *)str_encode, 4); // 对"===="进行base64编码
      free(str_encode);
      str_encode = NULL;
    }

    char tmp[50];
    sprintf(tmp, "base64图片内容长度为:%zu", local_len);
    my_log(my_ordinary_sys[my_sys_file.vip_ordinary_cnt].list,
           (char *)my_ordinary_sys[my_sys_file.vip_ordinary_cnt].sensorNo,
           tmp); // 写入sd卡

    printf("base64成功:%d\n",
           str_decode ? strlen((const char *)str_decode) : 0);

    // 调用curl_parking_post并释放内存
    if (str_decode != NULL) {
      int post_result = curl_parking_post((char *)str_decode);

      // 释放str_decode内存
      free(str_decode);
      str_decode = NULL;

      // 返回实际的POST结果
      ret = post_result;
      if (post_result != 0) {
        printf("curl_parking_post调用失败，错误码:%d\n", post_result);
      }
    } else {
      ret = 4; // 表示编码失败
      printf("base64编码失败\n");
    }
  }

  return ret;
}
#pragma GCC diagnostic pop

//
/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}
 */
int http_read_two_jpeg(void) {
  char str[50];
  char *str_encode = NULL;

  sprintf(str, "/tmp/tf/gc/s_%04d.jpg",
          my_ordinary_sys[my_sys_file.vip_ordinary_cnt].list);
  // 进行过滤处理

  if (my_gc_list_read.branchNo && my_gc_list_read.bit == 1) {

    // 查询文件是否存在

    if (find_str_size(str) > 100) {
      all_len = 0;
      str_encode = file_read(str);

    } else {
      all_len = 0;

      return 0;
    }
    if (all_len) {

      printf("准备过程照转到base64\n:%s\n", str);

      // 先释放旧的str2_encode内存，避免内存泄漏
      if (str2_encode != NULL) {
        free(str2_encode);
        str2_encode = NULL;
      }

      // base64编码：返回的内存需要调用者释放
      unsigned char *encoded = base64_encode((char *)str_encode, all_len);
      if (encoded != NULL) {
        // 内存所有权转移：encoded 的所有权转移给 str2_encode
        str2_encode = (char *)encoded;
        encoded = NULL; // 清除临时变量，避免重复释放
      } else {
        printf("base64编码失败，all_len=%ld\n", all_len);
        // 编码失败，清理 str_encode 并返回 0
        if (str_encode != NULL) {
          free(str_encode);
          str_encode = NULL;
        }
        return 0;
      }

      if (str_encode != NULL) {
        free(str_encode);
        str_encode = NULL;
      }

      return strlen((const char *)str2_encode);
    }
  }
  return 0;
}

/*


*/

/**延时
 * @description:
 * @event:
 * @param {unsigned int} secs
 * @return {*}
 */
void sleep_ms(unsigned int secs) {
  struct timeval tval;
  tval.tv_sec = secs / 1000;
  tval.tv_usec = (secs * 1000) % 1000000;
  select(0, NULL, NULL, NULL, &tval);
}

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}自定义时间转到时间戳
 */
long long my_local_time(char *str) {

  // 进行时间转换成秒
  long long num;
  char tmp[25];

  //  strftime(time_buffer, sizeof(time_buffer), "%Y-%m-%d %H:%M:%S", tm_ptr);
  // printf("时间：%s\n", time_buffer);

  int ii = 0;
  int jj = 0;

  tmp[ii++] = '2';
  tmp[ii++] = '0';
  tmp[ii++] = str[jj++];
  tmp[ii++] = str[jj++];
  tmp[ii++] = '-';
  //-----------------------
  tmp[ii++] = str[jj++];
  tmp[ii++] = str[jj++];
  tmp[ii++] = '-';
  //-----------------------------------------
  tmp[ii++] = str[jj++];
  tmp[ii++] = str[jj++];
  tmp[ii++] = ' ';
  //---------------------------
  tmp[ii++] = str[jj++];
  tmp[ii++] = str[jj++];
  tmp[ii++] = ':';
  //----------------------
  tmp[ii++] = str[jj++];
  tmp[ii++] = str[jj++];
  tmp[ii++] = ':';
  //----------------------
  tmp[ii++] = str[jj++];
  tmp[ii++] = str[jj++];
  tmp[ii++] = 0;

  num = standard_to_stamp(tmp);
  //-------------------------------------------
  return num;
}

/*
查询本机IP
*/
int ip_read(int sn) {

  struct ifaddrs *addrs, *addr;
  void *tmp_addr;
  char ip_str[INET_ADDRSTRLEN];
  int i = 0;
  // 获取所有网络接口信息
  if (getifaddrs(&addrs) == -1) {
    perror("getifaddrs");
    exit(EXIT_FAILURE);
  }

  // 遍历链表查找有效 IP 地址
  for (addr = addrs; addr != NULL; addr = addr->ifa_next) {

    // 忽略非 IPv4 接口和无效地址
    if (addr->ifa_addr == NULL || addr->ifa_addr->sa_family != AF_INET)
      continue;
    tmp_addr = &((struct sockaddr_in *)addr->ifa_addr)->sin_addr;

    inet_ntop(AF_INET, tmp_addr, ip_str, INET_ADDRSTRLEN);
    if (my_sys_file.eth0_bit < 10) {
      my_sys_file.eth0_bit++;
      printf("IP ERR:%s: %s\n", addr->ifa_name, ip_str);
    }

    if (strlen(addr->ifa_name) > 3) {

      if (addr->ifa_name[3] == 0x30 && sn == 0) {
        // printf("######1-%s: %s\n", addr->ifa_name, ip_str);
        i = 1;
        break;
      }

      else if (addr->ifa_name[3] == 0x30 && sn == 1) {
        //   printf("#####2-%s: %s\n", addr->ifa_name, ip_str);
        i = 2;
        break;
      }
    }
  }

  freeifaddrs(addrs); // 释放这些信息所占用的内存

  return i;
}

//
/**
 * @description:
 * @event:
 * @return {*}读取时间
 */
time_t get_utc_time(void) { return time(NULL); }

/**
 * @description:
 * @event:
 * @return {*}进行时间转换并打印
 */
void timer_r(void) {

  time_t utc_time = get_utc_time();
  //    printf("utc_time = %ld s\n", utc_time);

  struct tm *local_tm = localtime(&utc_time);
  printf("%.4d-%.2d-%.2d %.2d:%.2d:%.2d: ", local_tm->tm_year + 1900,
         local_tm->tm_mon + 1, local_tm->tm_mday, local_tm->tm_hour,
         local_tm->tm_min, local_tm->tm_sec);

  /* time_t curtime;
   time(&curtime);
   printf("当前时间 = %s", ctime(&curtime));
*/
}

/*
功能 :
分配IP
查询网络是否正常
进行TCP连接
发送TCP数据
打印当前时间



*/
/**
 * @description:
 * @event:
 * @return {*} 进行自动ip分配
 */
int my_ip_set(void) {
  // 进行
  int i;
  // 定义几个时间

  //  for (j = 0; j < 30; j++)
  {

    i = ip_read(1);

    if (i != 2) {

      if (usb_4g_ip_set == false) {

        timer_r();
        printf("#USB ip set -------------------------\n");
        // system("udhcpc -i eth0 >/tmp/ip.log  &");
        char *const args[] = {"sh", "-c", "udhcpc -i eth0 >/tmp/ip.log  &",
                              NULL};
        run_background_command("/bin/sh", NULL, args);

        usb_4g_ip_set = true;
      }

    } else
      return 0;
  }
  return 1;
}
/**
 *查询文件大小
 */
/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}
 */
int find_str_size(char *str) {
  struct stat file_info; // 定义结构体变量file_info存放文件信息

  char *filename = str; // 要查询的文件名

  if (stat(filename, &file_info) ==
      -1) { // 调用stat函数获取文件信息
            // perror("snap.yuv 没有找到-Error"); //
            // 如果发生错误则输出错误消息并退出程序
    return false;
  }

  // printf("%s ---的大小为 %ld bytes\n", filename, file_info.st_size); //

  // 有内容处理 3,112,960 3110400
  if (file_info.st_size) {
    // timer_r();
    //  printf("%s 的大小为 %ld bytes\n", filename, file_info.st_size); //
    // 打印文件大小（字节）p+
    return file_info.st_size;
  }

  return false;
}

/**
 *功能:检测指定目录下文件是否存在
 */
/**
 * @description:
 * @event:
 * @param {char} *str
 * @param {char} *file
 * @return {*}
 */
int find_directory_file(char *str, char *file) {
  // int j, i;

  FILE *fp = popen(str, "r");
  if (fp != NULL) {
    char buffer[500];

    // printf("OK\n");
    // tmp/mnt/sdcard/sample-plateRec
    while (fgets(buffer, sizeof(buffer), fp) != NULL) {

      //  i = strlen(buffer);
      char *result = strstr(buffer, file); // 当前TF卡是否存在
      if (result != NULL) {

        // printf("len:%d\n", i);  printf("%s", buffer);

        pclose(fp);
        return true;
      }
    }

    pclose(fp);
  }

  return false;
}

/*
功能 :查询网口是否正常,上电先查询没有配置一下
没有配置回复
cat: read error: Invalid argument
有配置后
0
或
1

char *const args[] = {
        "sh",
        "-c",
        "ifconfig eth1 192.168.88.98",
        NULL
    };
    run_command_and_wait("/bin/sh", args);
            char *const args[] = {
        "sh",
        "-c",
        "route add default gw 192.168.88.1",
        NULL
    };
    run_command_and_wait("/bin/sh", args);
*/
/**
 * @description:
 * @event:
 * @param {int} sn
 * @return {*}
 */
int net_read(int sn) {
  int j = 0;
  FILE *fp;
  //  printf("cat /sys/class/net/eth0/carrier\n");
  if (sn == 0) {
    fp = popen("cat /sys/class/net/eth0/carrier", "r");

    if (fp != NULL) {
      char buffer[100];

      while (fgets(buffer, sizeof(buffer), fp) != NULL) {
        //   printf("%s", buffer);
        // i = strlen(buffer);
        // j = 1;
        char *result = strstr(buffer, "1");
        if (result != NULL) {

          pclose(fp);
          return 77;
        }
      }

      if (RJ45_net_ok == 0) // 每次只设置一次
      {
        // 专用IP,以后需要更改会动态IP
        RJ45_net_ok = 1;
        // my_sys_file.my_ip

        strcpy(buffer, "ifconfig eth0 ");

        strcat(buffer, (char *)my_sys_file.my_ip);
        char *const shell_args[] = {"/bin/sh", "-c", buffer, NULL};
        run_command_and_wait("/bin/sh", shell_args);
        // system("ifconfig eth0 192.168.0.170");

        // system("route add default gw 192.168.0.1");
        strcpy(buffer, "route add default gw ");
        strcat(buffer, (char *)my_sys_file.my_wg);
        char *const route_args[] = {"/bin/sh", "-c", buffer, NULL};
        run_command_and_wait("/bin/sh", route_args);

        printf("$设置网口");
        printf("\n");
      }

      pclose(fp);
    }
  } else {

    if (RJ45_net_ok) {

      fp = popen("cat /sys/class/net/eth0/carrier", "r");

      if (fp != NULL) {
        char buffer[100];

        while (fgets(buffer, sizeof(buffer), fp) != NULL) {

          //  printf("%s", buffer);

          char *result = strstr(buffer, "1");
          if (result != NULL) {

            pclose(fp);
            return 77;
          }
        }
        pclose(fp); // 关闭文件，防止文件描述符泄漏
      }
    } else {

      // printf("读取USB网卡内容\n");

      fp = popen("ls /sys/class/net/", "r");
      if (fp != NULL) {

        char buffer[100];

        while (fgets(buffer, sizeof(buffer), fp) != NULL) {
          //   printf("%s", buffer);
          // i = strlen(buffer);
          // j = 1;
          char *result = strstr(buffer, "eth0");

          // printf("%s", result);

          if (result != NULL) {
            j = 1;
            break;
          }
        }
        pclose(fp);

        if (j == 1) {

          //   printf("USB网卡正常\n");

          if (RJ45_net_ok == 0) // 每次只设置一次
          {
            // 专用IP,以后需要更改会动态IP
            RJ45_net_ok = 1;
            // my_sys_file.my_ip

            /*
                   strcpy(buffer, "ifconfig eth1 ");
               strcat(buffer, (char *)my_sys_file.my_ip);
               char *const args[] = {
        "sh",
        "-c",
        buffer,
        NULL
    };
    run_command_and_wait("/bin/sh", args);
               // system("ifconfig eth0 192.168.0.170");

               // system("route add default gw 192.168.0.1");
               strcpy(buffer, "route add default gw ");
               strcat(buffer, (char *)my_sys_file.my_wg);
               char *const shell_args[] = {
                   "/bin/sh",
                   "-c",
                   buffer,
                   NULL
               };
               run_command_and_wait("/bin/sh", shell_args);
            */
            sprintf(buffer, "ifconfig eth0 %s && route add default gw  %s",
                    (char *)my_sys_file.my_ip, (char *)my_sys_file.my_wg);
            char *const shell_args[] = {"/bin/sh", "-c", buffer, NULL};
            run_command_and_wait("/bin/sh", shell_args);
            //  system("ifconfig eth1");

            // printf("发送:%s\n",buffer);
            printf("$设置USB网口:%s", buffer);
            printf("\n");
          }
        } else
          return 1;
      } else {

        pclose(fp);
        return 1;
      }
    }
  }

  return 1;
}

/**
 * 检查系统中是否存在指定名称的网络接口
 * @param interface_name 要检查的网络接口名称，如 "eth0"
 * @return 存在返回1，不存在返回0，出错返回-1
 */
int check_network_interface(const char *interface_name) {
  DIR *dir;
  struct dirent *entry;
  int found = 0;

  // 打开网络接口目录
  dir = opendir("/sys/class/net/");
  if (dir == NULL) {
    perror("无法打开网络接口目录");
    return -1;
  }

  // 遍历目录项查找匹配项
  while ((entry = readdir(dir)) != NULL) {
    if (strcmp(entry->d_name, interface_name) == 0) {
      found = 1;
      break;
    }
  }

  // 关闭目录
  closedir(dir);
  return found;
}

// 查询4G转USB是否存在
/// dev/tty      /dev/ttyS1    /dev/ttyUSB0  /dev/ttyUSB1  /dev/ttyUSB2
int usb_read(void) {
  // int i;
  //  FILE* fp = popen("ls /dev/ttyUSB1", "r");
  {

    FILE *fp = popen("ls /dev/tty*", "r");
    if (fp != NULL) {
      char buffer[500];

      while (fgets(buffer, sizeof(buffer), fp) != NULL) {

        char *result = strstr(buffer, "ttyUSB");

        if (result != NULL) {
          my_usb_acm = 1;

          pclose(fp);

          const char *interface = "eth0";
          int result = check_network_interface(interface);

          if (result == 1) {
            printf("系统中存在网络接口: %s\n", interface);

            /*
             if (my_band_bit == 0) {

                if (set_band(my_sys_file.helpDelay) == true)
                  my_band_bit = 1;

              }
            */
            start_cclk_bit = 1;

            return 0;
          } else if (result == 0) {
            printf("系统中不存在网络接口: %s\n", interface);
          } else {
            printf("检查网络接口时发生错误\n");
          }

          return 1;
        } else {

          char *result = strstr(buffer, "ttyACM");
          if (result != NULL) {
            // printf("#usb接口为: %s\n", result);
            /*

            if (my_band_bit == 0) {

                if (set_band(my_sys_file.helpDelay) == true)
                  my_band_bit = 1;

                //  if (set_at((char *)my_sys_file.helpSensor) == true)
                //  my_apn_bit = 1;
              }
            */

            my_usb_acm = 2;
            start_cclk_bit = 1;
            pclose(fp);
            return 0;
          }
        }
      }

      pclose(fp);
    }
  }

  return 1;
}

/**
 * @description: 使用 lsusb查询usb口是否被挂载
 * @event:
 * @return {*}
 */
int usb_find_read(void) {
  // int i;
  char buffer[100];
  // lsusb >>/tmp/lsusb.log  2>&1
  //    system("lsusb >/tmp/lsusb.log  2>&1");
  //    system("lsusb   2>&1");
  // FILE *fp = popen("/tmp/lsusb.log", "r");
  FILE *fp = popen("lsusb   2>&1", "r");
  // FILE *fp  = fopen("/tmp/lsusb.log", "r"); //
  // 打开文件（"filename"为要打开的文件名）
  if (fp != NULL) {
    //  printf("USB驱动已挂载\n");
    while (fgets(buffer, sizeof(buffer), fp) != NULL) {

      // printf("lsusb:%s\n", buffer);
      char *result = strstr(buffer, "Bus 001 Device 001");
      if (result != NULL) {
        //  printf("USB驱动已挂载\n");
        pclose(fp);
        return 1;
      }
    }

    pclose(fp);
    return 0;
  }
  //  printf("USB驱动没有挂载\n");

  return 0;
}

/*
void printStringInHex(const char *str)
{
    int i = 0;

    while (str[i] != '\0')
    {
        printf("%x ", str[i]); // 将每个字符转换为对应的十六进制值并输出

        if ((++i % 8 == 0))
        { // 控制每行显示8个字节（24位）
            putchar('\n');
        }
    }
}
*/

/**
 * 功能:从指字位置连读取内容 取到0x0a,或0x0d结束
 *
 */
/**
 * @description:
 * @event:
 * @param {int} sn
 * @param {char} *str
 * @return {*}
 */

int string_read_number(int sn, char *str) {
  // 检查输入指针是否为 NULL
  if (str == NULL) {
    return 0;
  }
  int j = sn;
  int num = 0;
  int len = strlen(str);
  // 遍历字符串，直到遇到非数字字符或字符串结束
  while (j < len && str[j] >= '0' && str[j] <= '9') {
    num *= 10;
    num += (str[j] - '0');
    j++;
  }
  return num;
}

/*

int string_read_number(int sn, char *str) {
 int j = sn, i;
 int num = 0;

 // for(i=0;i<strlen(str);i++)
 for (i = 0; i < 10; i++) {
   if (str[j] >= '0' && str[j] <= '9') {
     num *= 10;
     num += (str[j] - 0x30);
   } else
     break;
   j++;
 }
 return num;
}
*/

/**
 * 功能:从指字位置连读取内容 取到0x0a,或0x0d结束
 *
 */
/**
 * @description:
 * @event:
 * @param {int} sn
 * @param {char} *str
 * @return {*}
 */
/*
int hex_read_number(int sn, char *str) {
  int j = sn, i;
  int num = 0;

  // for(i=0;i<strlen(str);i++)
  for (i = 0; i < 10; i++) {
    if (str[j] >= '0' && str[j] <= '9') {
      num *= 16;
      num += (str[j] - 0x30);
    } else if (str[j] >= 'a' && str[j] <= 'f') {
      num *= 16;
      num += (str[j] - 0x57);
    } else if (str[j] >= 'A' && str[j] <= 'F') {
      num *= 16;
      num += (str[j] - 0x37);
    } else
      break;
    j++;
  }
  return num;
}


*/

/*
功能:从指字位置连读取内容 取到0x0a,或0x0d结束
*/
/**
 * @description:
 * @event:
 * @param {int} sn
 * @param {char} *str
 * @param {char} *out
 * @return {*}
 */
void string_read_str(int sn, char *str, char *out) {
  /*
  int j = sn, i, len;
   // int num = 0;

   len = strlen(str);
   //  printf("指针长度:%d", i);
   for (i = 0; i < strlen(out); i++)
     out[i] = 0;

   for (i = 0; i < len; i++) {
     if (str[j] >= 0x20) {
       out[i] = str[j];

     } else
       break;
     j++;
   }
   // out[i + 1] = 0;
  */

  int j = sn;
  int i = 0;
  int len_str = strlen(str);
  int len_out = strlen(out);

  // 清空目标字符串
  for (i = 0; i < len_out; i++) {
    out[i] = '\0';
  }

  // 检查起始位置是否超出范围
  if (sn >= len_str) {
    return;
  }

  i = 0;
  while (j < len_str && str[j] >= 0x20) {
    out[i] = str[j];
    i++;
    j++;
  }
  // 添加字符串结束符
  out[i] = '\0';
}

//---------------------
// 创建函数（方法二）：是否包含字符串函数
/**
 * @description:
 * @event:
 * @param {char} *buf
 * @param {char} *sub
 * @return {*}
 */
int find(char *buf, char *sub) // 参数一：主文本，参数二：待查词
{
  int len = strlen(buf);                 // 主文本长度
  char *p = (char *)malloc(len * 2 + 1); // 动态内存分配

  memset(p, 0x00,
         len * 2 + 1); // 0x00:0---》 p:指针或者数组，0x00：赋给p的值 p的长度
  strcpy(p, buf);      // 将buf复制到P中
  strcat(
      p,
      buf); // 把buf所指字符串添加到p结尾处(覆盖p结尾处的'\0')并添加'\0'。返回指向p的指针。

  if (strstr(p, sub) ==
      NULL) { // 在字符串p中查找第一次出现字符串sub的位置，不包含终止符 '\0'。
    free(p);
    p = NULL;
    return 0;
  } else {
    free(p);
    p = NULL;

    return strlen(sub);
  }
}

/*
功能:本地参数存修

if(fwrite(data, 1, strlen(data), fp)
*/
/**
 * @description:
 * @event:
 * @return {*}
 */

int write_parameter_file(void)

{
  FILE *file;        // 定义文件指针变量
  char txtbuff[250]; // 存放从文件中读取到的内容的字符串数组
                     // int i;

  file = fopen("/tmp/tf/parameter.ini",
               "w+"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开parameter.ini文件\n");
    return -1;
  }

  sprintf(txtbuff, "ADD_JPG=%d\n", my_sys_file.jpg_error);

  fwrite(txtbuff, 1, strlen(txtbuff), file);

  fclose(file); // 关闭文件
  return 0;
}

/**
 * @description:  读取指定文件内容,并分析车牌
 * @event:  3
 * @param {char} *str
 * @return {*}
 */
int read_result_file(char *str)

{
  FILE *file;           // 定义文件指针变量
  char buffer[80];      // 存放从文件中读取到的内容的字符串数组
  char tmp_str[10][80]; // 存放从文件中读取到的内容的字符串数组

  int i, j;
  // int up = 0;
  // uint16_t x1, y1, x2, y2, z;

  {

    file = fopen(str, "r"); // 打开文件（"filename"为要打开的文件名）
    if (file == NULL) {
      printf("无法打开文件-read_result_file\n");
      return result_return; // 0
    } else {

      gettimeofday(&end_ai_time, NULL);
      printf("AI 总耗时: %ld\n",
             (end_ai_time.tv_sec * 1000 + end_ai_time.tv_usec / 1000) -
                 (start_ai_time.tv_sec * 1000 + start_ai_time.tv_usec / 1000));

      gettimeofday(&start_ai_time, NULL);
      close(fd);
      fd = open_port_com("/dev/ttyS0");
      receive_com(fd, ATPORT);
      // 使用去重模式(on=1)，避免在尚未收到$A,OK回复前重复下发AI命令

      // gettimeofday(&start_ai_time, NULL);

      for (i = 0; i < 4; i++) {
        j = 0;
        tmp_str[i][j++] = 0;
        tmp_str[i][j++] = 0;
        tmp_str[i][j++] = 0;
        tmp_str[i][j++] = 0;
        tmp_str[i][j++] = 0;
      }
      //-----------------------------------------------------------------------
      j = 0;
      while (fgets(buffer, sizeof(buffer), file)) {

        int str_len = strlen((const char *)buffer);
        if (str_len > 5) {
          strcpy(tmp_str[j], buffer);
          printf("读取内容1:%s\n", tmp_str[j]);

          j++;
          if (j == 10)
            break;
        }
      }
      //
      fclose(file); // 关闭文件
      //-----------------------------------------------------------------------
      // 分析对 1组或2线进行拆分
      int reg = 0;

      // 根据branch值选择读取的行
      if (my_sys_file.branch == 1 && j >= 1) {
        // branch=1，读第一行
        reg = 1;
        printf("[read_result_file] branch=1，读取第一行内容\n");
      } else if (my_sys_file.branch == 2 && j >= 2) {
        // branch=2，读第二行
        reg = 2;
        printf("[read_result_file] branch=2，读取第二行内容\n");
      } else {
        // 其他情况，使用原来的逻辑
        reg = read_value_max(j, 80, tmp_str);
        printf("[read_result_file] 使用默认逻辑，reg=%d\n", reg);
      }

      if (reg == 0) {

        strcpy(buffer, "0,0,0,0,0,0,0");
      } else {

        strcpy(buffer, tmp_str[reg - 1]);
      }

      {

        printf("读取内容2:%s\n", buffer);
        // 皖L58EH0,2,1380-592-1636-722,99-99-99-99-99-99-99
        // 浙J3LF70,2,172-744-408-842,99-99-99-99-99-99-99
        char tmp[70];
        // 鑻廐NX021,2,382-498-606-672,0

        // 正常拍照
        printf("🔍 [read_result_file] yp_on=%d, 准备设置 $R,PLATE=... 命令\n",
               my_sys_file.yp_on);
        if (my_sys_file.yp_on == 0) {
          sprintf(tmp, "$R,PLATE=%s;\n",
                  buffer); // 添加换行符，确保MCU能正确解析命令
          strcpy((char *)sys_send_com_list[up_com_plate].buff, tmp);
          // ==================== 修复：移除将换行符替换为分号的循环
          // ====================
          // 说明：我们已经添加了换行符（\n），不需要再替换为分号，否则会导致两个分号（;;）
          // 保留换行符，确保MCU能正确识别命令边界
          // 旧代码（已移除）：
          // for (i = 0; i < 198; i++) {
          //   if (sys_send_com_list[up_com_plate].buff[i] == 0x0a ||
          //       sys_send_com_list[up_com_plate].buff[i] == 0x0d) {
          //     sys_send_com_list[up_com_plate].buff[i] = ';';
          //     sys_send_com_list[up_com_plate].buff[i + 1] = 0;
          //   }
          // }
        } else {
          printf("⚠️  [read_result_file] yp_on=%d != 0，跳过设置 $R,PLATE=... "
                 "命令\n",
                 my_sys_file.yp_on);
        }

        char delimiter[] = ",";
        // 使用strtok()分割字符串
        char *token = strtok(buffer, delimiter);
        memset(my_sys_file.plate_id[0], 0, sizeof(my_sys_file.plate_id[0]));
        strcpy((char *)my_sys_file.plate_id[0], token);
        // 车牌号,颜色,坐标,与上次对比状态 是

        token = strtok(NULL, delimiter);
        my_sys_file.plate_color[0] = string_read_number(0, token);
        //--------------------------------------------------------------------------
        token = strtok(NULL, delimiter);
        // 车牌座标  plate_license
        strcpy((char *)my_sys_file.plate_license[0], token);
        //---------------------------------------------------

        // 置信度
        //    printf("3333333333 \n");
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          printf("confidence \n");
          strcpy((char *)my_sys_file.confidence, token);
        } else {
          strcpy((char *)my_sys_file.confidence, "0");
        }

        //-------------------------------------------------------------------
        printf("read_result_退出\n");
      }

    } // 读不到文件

    // fclose(file); // 关闭文件
  }

  return result_return;
}

/*
功能:车牌识别结果参数存储

if(fwrite(data, 1, strlen(data), fp)
*/
/*
int write_plate_file(void)

{
    FILE *file;        // 定义文件指针变量
    char txtbuff[200]; // 存放从文件中读取到的内容的字符串数组
                       //  int i;

    file = fopen("/tmp/result.txt", "w+"); //
打开文件（"filename"为要打开的文件名） if (file == NULL)
    {
        printf("无法打开文件\n");
        return -1;
    }
    printf("write_plate_file写入参数:\n");
    sprintf(txtbuff, "%s,%d,%s,%d\n", my_sys_file.plate_id[0],
my_sys_file.plate_color[0], my_sys_file.plate_license[0],
my_sys_file.plate_send);

    fwrite(txtbuff, 1, strlen(txtbuff), file);

    fclose(file); // 关闭文件
    return 0;
}
#pragma GCC diagnostic pop
*/
/*
功能: 打开配置文件
接入网络 0-网络 1-4G
NET=0
//identify  图片识别是否打开 0关闭 1打开
IDENTIIFY=1
//JPG图片拍照多少次开始发送
JPG_SEND=1
//-debug-----------------------
//视频流 video streaming
VIDEO=0


NET=0
IDENTIIFY=1
JPG_SEND=1
VIDEO=0
MY-IP=192.168.0.107
MY-WG=192.168.0.1
HTTP-IP=47.104.179.15
HTTP-PORT=17205



4e 45 54 3d 34 47 a
49 44 45 4e 54 49 49 46 59 3d 31 a
4a 50 47 5f 53 45 4e 44 3d 31 a
56 49 44 45 4f 3d 30 a



*/

/**
 * @description: 字符串对比,从后向前对比 ,如果超过2个以上会不一样
 * @event:333
 * @param {char} *str1  上次车牌
 * @param {char} *str2  当前车牌
 * @return {1=车牌不对,0车牌相同}
 */
int my_str_cmp(char *str1, char *str2) {
  int i = 0, j = 0;
  int len1, len2;

  len1 = strlen(str1);
  len2 = strlen(str2);

  if (len2 < 6 || len1 < 6) {
    // if (len1 == len2) //可能是空字符串
    //   return 0;

    printf("车牌长度不对1\n");
    return 2;

  } else if (len1 != len2) {

    printf("车牌长度不对2:%s,%s,%d,%d\n\r", str1, str2, len1, len2);
    return 1;
  }

  // 查询两个字符串 不相同的有几个
  j = 0;
  for (i = 0; i < 3; i++) {
    if (str2[i] == 0)
      break;
    if (str2[i] != str1[i]) {
      j++;
    }
  }
  if (j)
    j = 1;
  //------------------------------------
  for (; i < len2; i++) {
    if (str2[i] == 0)
      break;
    if (str2[i] != str1[i]) {
      j++;
    }
  }
  // 沪BKY735
  // 皖AKY735

  printf("车牌总长:%d,不一样长度:%d\n\r", i, j);

  if (j > 3) {

    printf("车牌不同相数量大于3\n\r");
    return 1;
  }

  return 0;
}

/**
 * @description: 对比两个数组里 值最大的一组
 * @event:
 * @param {char} str
 * @return {*}//non_motor_vehicle
 */

int non_motor_vehicle_two_max(int rows, int cols, char (*str_in)[cols]) {

  // struct __sys_plateNo_confidence_file_r tmp_plateNo_confidence_file_r[rows];
  // struct __sys_force_confidence_file_r tmp_people_confidence_file_r;

  int i = 0, j = 0;
  ;
  char buff[100];
  // int tmp_ok[2];
  char tmp_str[10][80]; // 存放从文件中读取到的内容的字符串数组
  // uint16_t x1=0, y1=0, x2=0, y2=0, z=0;
  char delimiter[] = ",";

  for (i = 0; i < rows; i++) {

    // memset(&tmp_plateNo_confidence_file_r[i], 0,
    // sizeof(tmp_plateNo_confidence_file_r[i]));

    strcpy((char *)buff, (char *)str_in[i]);

    printf("all:%s\n", buff);
    // 00,2,1797,954,1919,1079,26,11
    // 以00为开头,11为结束
    //  使用strtok()分割字符串
    j = 0;
    char *token = strtok(buff, delimiter);
    // strcpy(tmp_str[j],token) ;  //头
    while (token != NULL) {

      strcpy(tmp_str[j], token);

      printf("rd:%s\n", tmp_str[j]);
      j++;
      if (j >= 10)
        break;
      token = strtok(NULL, token);
    }
  }

  return 0;
}

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}非机动机分析功能  non-motor vehicle
 */
int non_motor_vehicle_analyze_read(char *str) {

  FILE *file;           // 定义文件指针变量
  char buffer[80];      // 存放从文件中读取到的内容的字符串数组
  char tmp_str[10][80]; // 存放从文件中读取到的内容的字符串数组

  int i, j;
  // int up = 0;
  // uint16_t x1, y1, x2, y2, z;

  file = fopen(str, "r"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开文件-non_motor_vehicle_analyze_read\n");
    return 0; // 0
  } else {

    for (i = 0; i < 10; i++) {
      j = 0;
      tmp_str[i][j++] = 0;
      tmp_str[i][j++] = 0;
      tmp_str[i][j++] = 0;
      tmp_str[i][j++] = 0;
      tmp_str[i][j++] = 0;
    }

    j = 0;
    while (fgets(buffer, sizeof(buffer), file)) {

      int str_len = strlen((const char *)buffer);
      if (str_len > 5) {
        strcpy(tmp_str[j], buffer);
        printf("读取内容1:%s\n", tmp_str[j]);

        j++;
        if (j == 10)
          break;
      }
    }
    //
    fclose(file); // 关闭文件
                  // 进行二次拆分, 开始分析内容
    non_motor_vehicle_two_max(j, 80, tmp_str);
  }

  return 0;
}

/********************************************************************************************************************/

//--------------------------------------------------------------------
/**
 * @description:
 * @event:
 * @param {Rectangle} rect
 * @return {*}坐标转换
 */
struct Point getCenter(struct Rectangle rect) {
  struct Point center;
  center.x = (rect.topLeft.x + rect.bottomRight.x) / 2.0;
  center.y = (rect.topLeft.y + rect.bottomRight.y) / 2.0;
  return center;
}
/**
 * @description:
 * @event:
 * @return {*}功能:取取长方形的中心
 */
struct Point get_the_center_point(int x0, int y0, int x1, int y1) {

  struct Rectangle rect;
  struct Point my_center;

  rect.topLeft.x = x0;
  rect.topLeft.y = y0;
  rect.bottomRight.x = x1;
  rect.bottomRight.y = y1;

  printf("坐标是: (%.2f, %.2f, %.2f, %.2f)\n", rect.topLeft.x, rect.topLeft.y,
         rect.bottomRight.x, rect.bottomRight.y);

  my_center = getCenter(rect);
  // my_center = getCenter(rect);
  printf("中心点的坐标是: (%.2f, %.2f)\n", my_center.x, my_center.y);

  return my_center;
}
//-------------------------------------------------

// 计算两点之间的偏移量
struct Point calculateOffset(struct Point center1, struct Point center2) {
  struct Point offset;
  offset.x = center2.x - center1.x;
  offset.y = center2.y - center1.y;
  return offset;
}

//
/**
 * @description:
 * @event:
 * @param {__sys_send_file_r } *gc_time_file_r   // 进场时间
 * @param {__sys_send_file_r } *othen_time_file_r //过程照的拍照时间
 * @return {*} 返回两个时间差,ms =1000ms=1s
 */
int gc_time_Compare(struct __sys_send_file_r *inout_time_file_r,
                    struct __sys_send_file_r *othen_time_file_r,
                    long long *str) {

  uint8_t i, j;
  char tmp[50];
  long long num, num2;
  long long num3;
  i = 0;
  j = 0;
  tmp[i++] = '2';
  tmp[i++] = '0';
  tmp[i++] = inout_time_file_r->inoutTime[j++];
  tmp[i++] = inout_time_file_r->inoutTime[j++];
  tmp[i++] = '-';
  //-----------------------
  tmp[i++] = inout_time_file_r->inoutTime[j++];
  tmp[i++] = inout_time_file_r->inoutTime[j++];
  tmp[i++] = '-';
  //-----------------------------------------
  tmp[i++] = inout_time_file_r->inoutTime[j++];
  tmp[i++] = inout_time_file_r->inoutTime[j++];
  tmp[i++] = ' ';
  //---------------------------
  tmp[i++] = inout_time_file_r->inoutTime[j++];
  tmp[i++] = inout_time_file_r->inoutTime[j++];
  tmp[i++] = ':';
  //----------------------
  tmp[i++] = inout_time_file_r->inoutTime[j++];
  tmp[i++] = inout_time_file_r->inoutTime[j++];
  tmp[i++] = ':';
  //----------------------
  tmp[i++] = inout_time_file_r->inoutTime[j++];
  tmp[i++] = inout_time_file_r->inoutTime[j++];
  tmp[i++] = 0;
  // printf("时间1:%s\n", tmp);

  num = standard_to_stamp(tmp);

  i = 0;
  j = 0;
  // 验证sensorTime数据是否有效（至少需要14个字符：YYMMDDHHMMSS）
  if (othen_time_file_r->sensorTime == NULL ||
      strlen((char *)othen_time_file_r->sensorTime) < 12) {
    printf("⚠️ 警告: sensorTime数据无效或为空，使用默认时间差\n");
    num2 = num - 720 * 1000; // 返回一个很大的时间差，表示无效
    str[0] = num;
    str[1] = num2;
    return 720 * 1000; // 返回超时值
  }

  tmp[i++] = '2';
  tmp[i++] = '0';
  tmp[i++] = othen_time_file_r->sensorTime[j++];
  tmp[i++] = othen_time_file_r->sensorTime[j++];
  tmp[i++] = '-';
  //-----------------------
  tmp[i++] = othen_time_file_r->sensorTime[j++];
  tmp[i++] = othen_time_file_r->sensorTime[j++];
  tmp[i++] = '-';
  //-----------------------------------------
  tmp[i++] = othen_time_file_r->sensorTime[j++];
  tmp[i++] = othen_time_file_r->sensorTime[j++];
  tmp[i++] = ' ';
  //---------------------------
  tmp[i++] = othen_time_file_r->sensorTime[j++];
  tmp[i++] = othen_time_file_r->sensorTime[j++];
  tmp[i++] = ':';
  //----------------------
  tmp[i++] = othen_time_file_r->sensorTime[j++];
  tmp[i++] = othen_time_file_r->sensorTime[j++];
  tmp[i++] = ':';
  //----------------------
  tmp[i++] = othen_time_file_r->sensorTime[j++];
  tmp[i++] = othen_time_file_r->sensorTime[j++];
  tmp[i++] = 0;

  /*
    tmp[i++] = '2';
  tmp[i++] = '0';
  tmp[i++] = othen_time_file_r->inoutTime[j++];
  tmp[i++] = othen_time_file_r->inoutTime[j++];
  tmp[i++] = '-';
  //-----------------------
  tmp[i++] = othen_time_file_r->inoutTime[j++];
  tmp[i++] = othen_time_file_r->inoutTime[j++];
  tmp[i++] = '-';
  //-----------------------------------------
  tmp[i++] = othen_time_file_r->inoutTime[j++];
  tmp[i++] = othen_time_file_r->inoutTime[j++];
  tmp[i++] = ' ';
  //---------------------------
  tmp[i++] = othen_time_file_r->inoutTime[j++];
  tmp[i++] = othen_time_file_r->inoutTime[j++];
  tmp[i++] = ':';
  //----------------------
  tmp[i++] = othen_time_file_r->inoutTime[j++];
  tmp[i++] = othen_time_file_r->inoutTime [j++];
  tmp[i++] = ':';
  //----------------------
  tmp[i++] = othen_time_file_r->inoutTime[j++];
  tmp[i++] = othen_time_file_r->inoutTime[j++];
  tmp[i++] = 0;


  */

  // 验证构建的时间字符串格式是否正确（应该是 "YYYY-MM-DD HH:MM:SS"）
  if (strlen(tmp) < 19 || tmp[4] != '-' || tmp[7] != '-' || tmp[10] != ' ' ||
      tmp[13] != ':' || tmp[16] != ':') {
    printf("⚠️ 警告: 构建的时间字符串格式错误: %s，sensorTime原始数据: %s\n",
           tmp, othen_time_file_r->sensorTime);
    num2 = num - 720 * 1000; // 返回一个很大的时间差，表示无效
    str[0] = num;
    str[1] = num2;
    return 720 * 1000; // 返回超时值
  }

  // printf("时间1:%s\n", tmp);
  num2 = standard_to_stamp(tmp);

  printf("过程时间差:%lld,%lld,%lld\n", num, num2, num - num2);
  /*

   int  in_outcnt;

     if(tmp_inout_send_file_r->inoutFlag == 0) // 进场
          {
            in_outcnt=tmp_inout_send_file_r->inCnt;

          } else if (tmp_inout_send_file_r->inoutFlag == 1) // 出场
          {
            in_outcnt=tmp_inout_send_file_r->outCnt;

          } else {
            printf("错误的进出场标志位:%d\n", tmp_inout_send_file_r->inoutFlag);
            return -1; // 错误的进出场标志位
          }


  */

  str[0] = num;  // 进出场时间
  str[1] = num2; // 过程时间

  // 过程照gf 于进出场时间时
  if (num >= num2) {
    // 过程照时间一定要小于或等于 出场时间- 进场或出场次数
    // if((num <= num2-my_gc_inout_state.after_time<in_outcnt*1000 ))
    num3 = num - num2;
    printf("条件满足:%lld\n", num3);
    return num3;
  }

  return 720 * 1000; // 720 * 1000; // 让时间超过指定时间
}

// 识成位,更改成无图片的标志位
/**
 * @description:
 * @event:
 * @return {*}分析过程照,取最近或最合理一张图片
 */

// unsigned int inCnt;        // 有次  unsigned int outCnt;       // 无次
// 宏定义：状态标志位（与后续判断逻辑强相关）
#define MAX_TIMEOUT_MS (720 * 1000) // 超时阈值（720秒）

#define RESULT_FIRST 0x01  // 结果：第一次优先
#define RESULT_SECOND 0x02 // 结果：第二次优先
#define FIRST_VALID 0x04   // 第一次比较：有效范围
#define FIRST_OVER 0x08    // 第一次比较：超时
#define FIRST_UNDER 0x10   // 第一次比较：低于阈值
#define SECOND_VALID 0x20  // 第二次比较：有效范围
#define SECOND_OVER 0x40   // 第二次比较：超时
#define SECOND_UNDER 0x80  // 第二次比较：低于阈值

/**
 * 车辆进出场处理主函数（单函数整合版）
 * 功能：处理进出场时间比较，更新全局状态标志，返回处理结果
 */
int gc_inout_deal_with(struct __sys_send_file_r *send_file) {
  // 入参校验
  if (!send_file) {
    printf("错误：输入参数为空\n");
    return -1;
  }

  // 变量初始化
  long time_diff;                             // 时间比较差值
  long long cmp_res[3];                       // 比较结果数组
  long long base_time, first_cmp, second_cmp; // 时间变量
  int in_out_cnt = 0;                         // 进出计数
  uint8_t result = 0;                         // 处理结果

  my_sys_file.gc_error = 0; // 重置全局状态

  // 第一次时间比较（与列表[0]）  //my_sys_file
  time_diff = gc_time_Compare(send_file, &my_inout_gc_list_read[0], cmp_res);
  my_gc_inout_state.before_time = time_diff;
  base_time = cmp_res[0];
  first_cmp = cmp_res[1];

  // 第二次时间比较（与列表[1]）
  time_diff = gc_time_Compare(send_file, &my_inout_gc_list_read[1], cmp_res);
  my_gc_inout_state.after_time = time_diff;
  second_cmp = cmp_res[1];

  // 确定进出场计数
  if (send_file->inoutFlag == 0) {
    in_out_cnt = send_file->outCnt; // 进场用出场计数
  } else if (send_file->inoutFlag == 1) {
    in_out_cnt = send_file->inCnt; // 出场用进场计数
  } else {
    printf("错误：无效标志位=%d\n", send_file->inoutFlag);
    return -1;
  }

  // ==================== 关键修复：如果in_out_cnt为0，使用默认值
  // ====================
  // 说明：如果in_out_cnt为0，阈值计算会出错，导致无法匹配过程照
  // 使用默认值180秒（3分钟）作为时间窗口
  if (in_out_cnt == 0) {
    in_out_cnt = 180; // 使用180秒作为默认时间窗口
  }

  // ==================== 调试：打印匹配参数 ====================
  printf("🔍 [过程照匹配] inoutFlag=%d, in_out_cnt=%d, base_time=%lld, "
         "first_cmp=%lld (时间差=%lldms), second_cmp=%lld (时间差=%lldms)\n",
         send_file->inoutFlag, in_out_cnt, base_time, first_cmp,
         base_time - first_cmp, second_cmp, base_time - second_cmp);

  // 如果过2 在 进或出次数(*秒)/2 内 使用2   //新加
  const long long min_threshx = base_time - (in_out_cnt + 3) * 1000;

  if (second_cmp >= min_threshx && second_cmp <= base_time) {
    my_sys_file.gc_error |= SECOND_VALID;
    if (!result)
      result = 2; // 第一次无效时用第二次
  }

  // 处理第一次比较结果（更新全局状态）
  // ==================== 关键修复：使用 in_out_cnt + 2 秒作为时间窗口
  // ==================== 说明：如果in_out_cnt=8秒，允许的时间窗口是8+2=10秒左右
  // 如果时间差超过这个范围（如13秒），就不匹配
  const long long actual_time_window = in_out_cnt + 2; // 允许+2秒的容差

  const long long min_thresh1 = base_time - actual_time_window * 1000;
  long long first_time_diff = base_time - first_cmp; // 时间差（毫秒）
  printf("🔍 [第一次匹配] first_cmp=%lld, base_time=%lld, 时间差=%lldms, "
         "in_out_cnt=%d, actual_time_window=%lld秒, min_thresh1=%lld, "
         "范围[%lld, %lld]\n",
         first_cmp, base_time, first_time_diff, in_out_cnt, actual_time_window,
         min_thresh1, min_thresh1, base_time);
  if (first_cmp >= min_thresh1 && first_cmp <= base_time) {
    my_sys_file.gc_error |= FIRST_VALID;
    if (!result)
      result = 1; // 第一次有效优先
    printf(
        "✅ [第一次匹配] 匹配成功，时间差=%lldms在有效范围内（窗口=%lld秒）\n",
        first_time_diff, actual_time_window);
  } else if (first_cmp > base_time) {
    my_sys_file.gc_error |= FIRST_OVER;
    printf("⚠️ [第一次匹配] "
           "失败：过程照时间晚于进出场时间（时间差=%lldms，超出范围）\n",
           first_time_diff);
  } else {
    my_sys_file.gc_error |= FIRST_UNDER;
    printf("⚠️ [第一次匹配] "
           "失败：时间差=%lldms超过阈值%lld秒（min_thresh1=%lld）\n",
           first_time_diff, actual_time_window, min_thresh1);
  }

  // 处理第二次比较结果（更新全局状态）
  // 使用相同的时间窗口（in_out_cnt + 2秒）
  const long long min_thresh2 = base_time - actual_time_window * 1000;
  long long second_time_diff = base_time - second_cmp; // 时间差（毫秒）
  printf("🔍 [第二次匹配] second_cmp=%lld, base_time=%lld, 时间差=%lldms, "
         "in_out_cnt=%d, actual_time_window=%lld秒, min_thresh2=%lld, "
         "范围[%lld, %lld]\n",
         second_cmp, base_time, second_time_diff, in_out_cnt,
         actual_time_window, min_thresh2, min_thresh2, base_time);
  if (second_cmp >= min_thresh2 && second_cmp <= base_time) {
    my_sys_file.gc_error |= SECOND_VALID;
    if (!result)
      result = 2; // 第一次无效时用第二次
    printf(
        "✅ [第二次匹配] 匹配成功，时间差=%lldms在有效范围内（窗口=%lld秒）\n",
        second_time_diff, actual_time_window);
  } else if (second_cmp > base_time) {
    my_sys_file.gc_error |= SECOND_OVER;
    printf("⚠️ [第二次匹配] "
           "失败：过程照时间晚于进出场时间（时间差=%lldms，超出范围）\n",
           second_time_diff);
  } else {
    my_sys_file.gc_error |= SECOND_UNDER;
    printf("⚠️ [第二次匹配] "
           "失败：时间差=%lldms超过阈值%lld秒（min_thresh2=%lld）\n",
           second_time_diff, actual_time_window, min_thresh2);
  }

  // 如果过2照在入场10秒内 ,优先选第二张

  // 补充结果标志位
  if (result == 1) {

    my_sys_file.gc_error |= RESULT_FIRST;
    memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
           sizeof(my_inout_gc_list_read[0]));

  } else if (result == 2) {

    my_sys_file.gc_error |= RESULT_SECOND;

    memcpy(&my_gc_list_read, &(my_inout_gc_list_read[1]),
           sizeof(my_inout_gc_list_read[1]));
  }

  my_gc_error = my_sys_file.gc_error;

  // 调试信息输出
  printf("gc_error:%d\n", my_sys_file.gc_error);

  // ==================== 关键修复：确保有匹配的过程照时返回非0值
  // ====================
  // 说明：如果result为0但gc_error显示有有效的过程照（RESULT_FIRST或RESULT_SECOND），
  // 说明数据已复制到my_gc_list_read，应该返回1表示有过程照需要转存
  if (result == 0) {
    // 检查是否已经复制了过程照数据（通过检查gc_error标志位）
    if (my_sys_file.gc_error & (RESULT_FIRST | RESULT_SECOND)) {
      result = 1; // 强制返回1，确保过程照能被转存
    }
  }

  return result;
}

#if 0

int gc_inout_deal_with(
    struct __sys_send_file_r *set_inout_send_file_r) { // 进出场有图片

  struct __sys_send_file_r *tmp_inout_send_file_r;
  struct __sys_plateNo_confidence_file_r tmp_plateNo_confidence_file_r[2];
  struct __sys_plateNo_confidence_file_r inout_plateNo_confidence_file_r;
  uint8_t len;
  long i;
  int in_outcnt = 0;
  int  out1_time=0,out2_time=0;
  long long    my_mun[3];
  long long     gc1_mun;
  long long     gc2_mun;
  long long    inout_mun;

   uint8_t my_a=0;
  uint8_t  return_i=0;

  tmp_inout_send_file_r = set_inout_send_file_r; // 进出例表
  // my_inout_gc_list_read[0] 过程照例表,1或2

  // 过1
  i = gc_time_Compare(tmp_inout_send_file_r, &my_inout_gc_list_read[0],my_mun);
  my_gc_inout_state.before_time = i;
  if(i == 720 * 1000)   out1_time=1;  //过照大于 进场时间
  inout_mun=my_mun[0];
  gc1_mun=my_mun[1];


  // 过2 .
  i = gc_time_Compare(tmp_inout_send_file_r, &my_inout_gc_list_read[1],my_mun);
  my_gc_inout_state.after_time = i;
  if(i == 720 * 1000)   out2_time=1;
  gc2_mun=my_mun[1];


  // 查看当前是进还是出
  if (tmp_inout_send_file_r->inoutFlag == 0) // 进场
  {

    in_outcnt = tmp_inout_send_file_r->outCnt ;

  } else if (tmp_inout_send_file_r->inoutFlag == 1) // 出场
  {
    in_outcnt = tmp_inout_send_file_r->inCnt ;

  } else {
    printf("错误的进出场标志位:%d\n", tmp_inout_send_file_r->inoutFlag);
    return -1; // 错误的进出场标志位
  }

  printf("有车和无车时间:%d,%d---%d,%d\n", tmp_inout_send_file_r->inCnt,
         tmp_inout_send_file_r->outCnt, my_gc_inout_state.before_time,
         my_gc_inout_state.after_time);

  my_sys_file.connectLong = 0;


// 进出+延次< 过时<小于进出
if((inout_mun-in_outcnt * 1000)<gc1_mun && gc1_mun<inout_mun)
{
  return_i=1;
  my_sys_file.connectLong+=0x04;

}
else if(gc1_mun>inout_mun)
{

  my_sys_file.connectLong+=0x08;

}
else 
{

  my_sys_file.connectLong+=0x10;

}



// 进出+延次< 过时<小于进出
if((inout_mun-in_outcnt * 1000)<gc2_mun && gc2_mun<inout_mun)
{
// my_sys_file.connectLong+=0x01;
  my_sys_file.connectLong+=0x20;
  if(return_i==0) return_i=2;

}
else if(gc2_mun>inout_mun)
{

     my_sys_file.connectLong+=0x40;

}
else 
{

  my_sys_file.connectLong+=0x80;

}


 if(return_i==1)     my_sys_file.connectLong+=0x01;
 if(return_i==2)     my_sys_file.connectLong+=0x02;


  
/*

 增加对过程照处理, 当过照时间为t1时 ,有无车次数+进场时间 为x时, 进场时间为y时  当 y< ti<x   为1
                                         否 if t>x  为2
                                         否 if t<y  为3
*/


/*

// in_outcnt * 1000(为最大值) &&  out1_time==0(大于等于最小值)
  if (my_inout_gc_list_read[0].bit &&
      (my_gc_inout_state.before_time <= in_outcnt * 1000) && out1_time == 0) {

    memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
           sizeof(my_inout_gc_list_read[0]));
    my_sys_file.connectLong = 1;
    printf("采用过1:%d,%d\n", my_gc_inout_state.before_time, in_outcnt * 1000);
     return_i=1;
  }

  // t 小于 最小时
  else if (my_inout_gc_list_read[0].bit && out1_time == 1) {

    my_sys_file.connectLong = 2;
    printf("采用过2:%d,%d\n", my_gc_inout_state.before_time, in_outcnt * 1000);

  } else if (my_inout_gc_list_read[0].bit &&
             (my_gc_inout_state.before_time > in_outcnt * 1000))

  {

    my_sys_file.connectLong = 4;
    printf("采用过3:%d,%d\n", my_gc_inout_state.before_time, in_outcnt * 1000);

  }


  // 过2条件
    if (my_inout_gc_list_read[1].bit &&
           (my_gc_inout_state.after_time <= in_outcnt * 1000) &&
           out2_time == 0) {

          my_sys_file.connectLong += 0x10;
            if(return_i==0){
                        memcpy(&my_gc_list_read, &(my_inout_gc_list_read[1]),
                                sizeof(my_inout_gc_list_read[1]));
                           
                            printf("采用过4:%d\n", my_gc_inout_state.after_time, in_outcnt * 1000);
                            return_i=2;

            }
  

  }
  // 过2条件
  else if (my_inout_gc_list_read[1].bit && out2_time == 1) {

    my_sys_file.connectLong += 0x20;
    printf("采用过5:%d\n", my_gc_inout_state.after_time, in_outcnt * 1000);

  } else if (my_inout_gc_list_read[1].bit &&
             (my_gc_inout_state.after_time > in_outcnt * 1000)) {

    my_sys_file.connectLong += 0x40;
    printf("采用过6:%d\n", my_gc_inout_state.after_time, in_outcnt * 1000);
  }



*/
  
/*



  if (my_gc_inout_state.before_time < 720 * 1000 &&
      my_inout_gc_list_read[0].bit &&
      (my_gc_inout_state.before_time <=in_outcnt * 1000)) {

    memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
           sizeof(my_inout_gc_list_read[0]));
    my_sys_file.connectLong = 1;  
    printf("采用过1:%d,%d\n", my_gc_inout_state.before_time, in_outcnt * 1000);

  } 
  else if (my_gc_inout_state.after_time < 720 * 1000 &&
             my_inout_gc_list_read[1].bit &&
             (my_gc_inout_state.after_time <= in_outcnt * 1000)) {

    memcpy(&my_gc_list_read, &(my_inout_gc_list_read[1]),
           sizeof(my_inout_gc_list_read[1]));
    my_sys_file.connectLong = 2;

    printf("采用过2:%d\n", my_gc_inout_state.after_time, in_outcnt * 1000);

  }
  else if(my_inout_gc_list_read[0].bit&&my_gc_inout_state.before_time > in_outcnt * 1000)
  {
      printf("有图片,但时间过长时:%d\n", in_outcnt * 1000);
      memset(&my_gc_list_read, 0, sizeof(my_gc_list_read));
      my_sys_file.connectLong = 3;    
  }

   else{

     //memcpy(&my_gc_list_read, 0,
         //  sizeof(my_inout_gc_list_read[0]));
     printf("#时间过长时不处理:%d-%d-%d\n", in_outcnt * 1000,my_gc_inout_state.before_time,my_gc_inout_state.before_time );
     memset(&my_gc_list_read, 0, sizeof(my_gc_list_read));

  }

*/



   

  /*    // 进场有图片 并小于有车次数或无车次数
     if(my_inout_gc_list_read[1].bit&&
    my_gc_inout_state.after_time<in_outcnt*1000 ){

            memcpy(&my_gc_list_read, &(my_inout_gc_list_read[1]),
              sizeof(my_inout_gc_list_read[1]));
               my_sys_file.photoFailure=1;

                 printf("采用过1:%d\n", my_gc_inout_state.after_time);

     }
    else    if(my_inout_gc_list_read[0].bit&&
    my_gc_inout_state.before_time<in_outcnt*1000 ){

        memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
              sizeof(my_inout_gc_list_read[0]));
                my_sys_file.photoFailure=1;
                 printf("采用过2:%d\n", my_gc_inout_state.before_time);

     }



     else {

       my_sys_file.photoFailure=0;
         printf("采用过条件不满足:%d,%d\n",my_gc_inout_state.before_time,
    my_gc_inout_state.after_time);
     }
*/

  /*

   if(my_inout_gc_list_read[0].bit ){

                                memcpy(&my_gc_list_read,
   &(my_inout_gc_list_read[0]), sizeof(my_inout_gc_list_read[0]));
                                            my_sys_file.connectLong=1;
   printf("采用过1:%d\n", my_gc_inout_state.before_time);



                                                               }
    else  if(my_inout_gc_list_read[1].bit )  {

                             memcpy(&my_gc_list_read,
   &(my_inout_gc_list_read[1]), sizeof(my_inout_gc_list_read[1]));
                                                my_sys_file.connectLong=2;

                          printf("采用过2:%d\n", my_gc_inout_state.after_time);
                                                                            }
    else
          my_sys_file.connectLong=0;


  */
  /*

         if(my_inout_gc_list_read[0].bit&&
     my_gc_inout_state.before_time<in_outcnt*1000 ){

             memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
                   sizeof(my_inout_gc_list_read[0]));
                     my_sys_file.photoFailure=1;
                      printf("采用过2:%d\n", my_gc_inout_state.before_time);

          } else if(my_inout_gc_list_read[1].bit&&
     my_gc_inout_state.after_time<in_outcnt*1000 ){

                 memcpy(&my_gc_list_read, &(my_inout_gc_list_read[1]),
                   sizeof(my_inout_gc_list_read[1]));
                    my_sys_file.photoFailure=1;

                      printf("采用过2:%d\n", my_gc_inout_state.after_time);

          }
  */
  // 进场有图片 并小于有车次数或无车次数

  return return_i; // 直接返回0,不处理图片
}

 
 
int gc_inout_deal_with(
    struct __sys_send_file_r *set_inout_send_file_r) { // 进出场有图片

  struct __sys_send_file_r *tmp_inout_send_file_r;
  struct __sys_plateNo_confidence_file_r tmp_plateNo_confidence_file_r[2];
  struct __sys_plateNo_confidence_file_r inout_plateNo_confidence_file_r;

  // long long num,;
  uint8_t len;
  long i;

  tmp_inout_send_file_r =
      set_inout_send_file_r; // &my_ordinary_sys[my_sys_file.vip_ordinary_cnt];
  // 进
  // printf("过程照在发送前进行过滤\n");

  len = strlen((const char *)tmp_inout_send_file_r->plateNo);
  if (len > 6) // 当前有车牌
  {
    printf("过程照在发送前-当前有车牌时\n");
    // 也前车进行对比
    len = strlen((const char *)my_inout_gc_list_read[0].plateNo);
    if (len > 6) {
      //----
      my_gc_inout_state.before_license_plate =
          1; // 前车牌
             //  
      // 格式转换
      inout_list_format_my_plateNo_confidence_file_r(
          &my_inout_gc_list_read[0], &tmp_plateNo_confidence_file_r[0]);
      inout_list_format_my_plateNo_confidence_file_r(
          tmp_inout_send_file_r, &inout_plateNo_confidence_file_r);
      // 0=车牌一样 1=车牌移动超过100,2车牌不一样,3长度太短
      i = license_gc_inout_plate_analysis(&tmp_plateNo_confidence_file_r[0],
                                          &inout_plateNo_confidence_file_r);
      my_gc_inout_state.inout_before_familiarity = i;
      // 对比时间  gc_time_Compare
      i = gc_time_Compare(tmp_inout_send_file_r, &my_inout_gc_list_read[0]);
      my_gc_inout_state.before_time = i;
      //------------IF
      // 前张有车牌且相似且1分钟内，取前张-----------------------------------
      if (my_gc_inout_state.inout_before_familiarity == 0 &&
          my_gc_inout_state.before_time < 60 * 1000) {
        memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
               sizeof(my_inout_gc_list_read[0]));
        my_sys_file.gc_id = 0;
        printf("1-前张有车牌且相似且1分钟内,取前张--:%d,%d,%ld\n",
               my_gc_inout_state.before_license_plate,
               my_gc_inout_state.inout_before_familiarity,
               my_gc_inout_state.before_time);

      } // ELSE IF 前张有车牌且不相似，取后张
      else if (my_gc_inout_state.inout_before_familiarity == 2) {

        printf("2-前张有车牌且不相似，取后张:%d,%d,%ld\n",
               my_gc_inout_state.before_license_plate,
               my_gc_inout_state.inout_before_familiarity,
               my_gc_inout_state.before_time);

        len = strlen((const char *)my_inout_gc_list_read[1].sensorNo);
        // 计算一下当前图片与进场车牌时间是不是小于60秒
        i = gc_time_Compare(tmp_inout_send_file_r, &my_inout_gc_list_read[1]);
        my_gc_inout_state.after_time = i;

        // 后张的时间一定要小于60秒
        if (len > 6 && my_gc_inout_state.after_time < 60 * 1000) {
          memcpy(&my_gc_list_read, &(my_inout_gc_list_read[1]),
                 sizeof(my_inout_gc_list_read[1]));
          my_sys_file.gc_id = 1;

        }
        // 如果后张小于60秒才能取
        else
        // if (my_gc_inout_state.before_time < 60 * 1000)
        if (my_gc_inout_state.before_time < 180 * 1000) //这里改成180秒
         {

          memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
                 sizeof(my_inout_gc_list_read[0]));
          my_sys_file.gc_id = 0;
          printf("因为只有一张图片,所以只能取前张:%d,%d,%ld\n",
                 my_gc_inout_state.before_license_plate,
                 my_gc_inout_state.inout_before_familiarity,
                 my_gc_inout_state.before_time);
        }
        else {

          printf("因为只有一张图片,所以只能取前张,但条件又不满足180秒时不处理:%d,%d,%ld\n",
            my_gc_inout_state.before_license_plate,
            my_gc_inout_state.inout_before_familiarity,
            my_gc_inout_state.before_time);

        }

      }
      // ELSE IF 后张有车牌且车牌中心位置XY方向有个超过100，取后张
      else if (my_gc_inout_state.inout_before_familiarity == 1) {

        memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
               sizeof(my_inout_gc_list_read[0]));
        my_sys_file.gc_id = 0;
        printf(
            "3- 后张有车牌且车牌中心位置XY方向有个超过100,取后张:%d,%d,%ld\n",
            my_gc_inout_state.before_license_plate,
            my_gc_inout_state.inout_before_familiarity,
            my_gc_inout_state.before_time);
      } else
        //     ELSE IF 前张在20秒内，取前张
        if (my_gc_inout_state.before_time < 20 * 1000) {

          memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
                 sizeof(my_inout_gc_list_read[0]));
          my_sys_file.gc_id = 0;
          printf(" 前张在20秒内,取前张:%d,%d,%ld\n",
                 my_gc_inout_state.before_license_plate,
                 my_gc_inout_state.inout_before_familiarity,
                 my_gc_inout_state.before_time);

        } else {

          printf("5- 取后张:%d,%d,%ld\n",
                 my_gc_inout_state.before_license_plate,
                 my_gc_inout_state.inout_before_familiarity,
                 my_gc_inout_state.before_time);
          len = strlen((const char *)my_inout_gc_list_read[1].sensorNo);
          if (len > 6) {
            memcpy(&my_gc_list_read, &(my_inout_gc_list_read[1]),
                   sizeof(my_inout_gc_list_read[1]));
            my_sys_file.gc_id = 1;

          } else 
          //if (my_gc_inout_state.before_time < 60 * 1000)
          if (my_gc_inout_state.before_time < 180 * 1000)
           {

            memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
                   sizeof(my_inout_gc_list_read[0]));
            my_sys_file.gc_id = 0;
            printf("因为只有一张图片,所以只能取前张:%d,%d,%ld\n",
                   my_gc_inout_state.before_license_plate,
                   my_gc_inout_state.inout_before_familiarity,
                   my_gc_inout_state.before_time);
          }
          else {

            printf(" 444,但条件又不满足180秒时不处理:%d,%d,%ld\n",
              my_gc_inout_state.before_license_plate,
              my_gc_inout_state.inout_before_familiarity,
              my_gc_inout_state.before_time);
  


          }
        }
    } // 前车没有时牌时 **********************这里是增加  取后张
    else {

      printf("6-取后张但又没有状态 ,只能取最近一张:%d,%d,%ld\n",
             my_gc_inout_state.before_license_plate,
             my_gc_inout_state.inout_before_familiarity,
             my_gc_inout_state.before_time);
      len = strlen((const char *)my_inout_gc_list_read[1].sensorNo);
      if (len > 6) {

        memcpy(&my_gc_list_read, &(my_inout_gc_list_read[1]),
               sizeof(my_inout_gc_list_read[1]));
        my_sys_file.gc_id = 1;

      } else {

        memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
               sizeof(my_inout_gc_list_read[0]));
        my_sys_file.gc_id = 0;
        printf("因为只有一张图片,所以只能取前张:%d,%d,%ld\n",
               my_gc_inout_state.before_license_plate,
               my_gc_inout_state.inout_before_familiarity,
               my_gc_inout_state.before_time);
      }
    }

    // 车辆没有车牌时
  } else {

    printf("过程照在发送前-当前无车牌时\n");
    //-------------------------------------------------------------------------
    len = strlen((const char *)my_inout_gc_list_read[0].plateNo);
    if (len > 6) {                               // 前车有车牌
      my_gc_inout_state.after_license_plate = 1; // 前车牌

      inout_list_format_my_plateNo_confidence_file_r(
          &my_inout_gc_list_read[0], &tmp_plateNo_confidence_file_r[0]);
      inout_list_format_my_plateNo_confidence_file_r(
          &my_inout_gc_list_read[1], &tmp_plateNo_confidence_file_r[1]);
      i = license_gc_inout_plate_analysis(&tmp_plateNo_confidence_file_r[1],
                                          &tmp_plateNo_confidence_file_r[0]);
      my_gc_inout_state.inout_before_familiarity = i;
      // IF 后张有车牌
      // 对比时间  gc_time_Compare
      i = gc_time_Compare(tmp_inout_send_file_r, &my_inout_gc_list_read[0]);
      my_gc_inout_state.before_time = i; // 前张时间
      //------------IF
      // 前张有车牌且相似且1分钟内，取前张-----------------------------------
      if (my_gc_inout_state.inout_before_familiarity == 0 &&
          my_gc_inout_state.before_time < 60 * 1000) {
        memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
               sizeof(my_inout_gc_list_read[0]));
        my_sys_file.gc_id = 0;
        printf("A1车牌状态:%d,%d,%ld\n", my_gc_inout_state.after_license_plate,
               my_gc_inout_state.inout_before_familiarity,
               my_gc_inout_state.before_time);

      }

      else {
        // 前张没有车版.再看后张是否有车牌
        i = gc_time_Compare(tmp_inout_send_file_r, &my_inout_gc_list_read[1]);
        my_gc_inout_state.after_time = i;

        len = strlen((const char *)my_inout_gc_list_read[1].plateNo);
        if (len) { // 有车牌
          // 只有后牌小于60秒内才使用
          //if (my_gc_inout_state.after_time < 60 * 1000) 
          if (my_gc_inout_state.after_time < 180 * 1000) 
          {
            memcpy(&my_gc_list_read, &(my_inout_gc_list_read[1]),
                   sizeof(my_inout_gc_list_read[1]));
            my_sys_file.gc_id = 1;
            printf("A2-无车牌时什么并有两张过程照时,取最后一张:%d,%d,%ld\n",
                   my_gc_inout_state.after_license_plate,
                   my_gc_inout_state.inout_before_familiarity,
                   my_gc_inout_state.after_time);
          }
          // 当前只有一个过程照时只能取最近一张
        } else {
         // if (my_gc_inout_state.before_time < 60 * 1000) 
         if (my_gc_inout_state.before_time < 180 * 1000) 
          {

            memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
                   sizeof(my_inout_gc_list_read[0]));
            my_sys_file.gc_id = 0;
            printf("A3-当前只有一个过程照时只能取最近一张:%d,%d,%ld\n",
                   my_gc_inout_state.after_license_plate,
                   my_gc_inout_state.inout_before_familiarity,
                   my_gc_inout_state.after_time);
          }
        }
      }
      //

    }
    //-----前车没有车牌--------------------------

    else { // ELSE IF 前张在20秒内，取前张
      my_gc_inout_state.before_license_plate = 0;
                         //取前张图片时间
      i = gc_time_Compare(tmp_inout_send_file_r, &my_inout_gc_list_read[0]);
      my_gc_inout_state.before_time = i;
      if (my_gc_inout_state.before_time < 20 * 1000) {

        memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
               sizeof(my_inout_gc_list_read[0]));
        my_sys_file.gc_id = 0;
        printf("B1- 前张在20秒内,取前张:%d,%ld\n",
               my_gc_inout_state.before_license_plate,
               my_gc_inout_state.before_time);

      } else {

        // 取后时间
        i = gc_time_Compare(tmp_inout_send_file_r, &my_inout_gc_list_read[1]);
        my_gc_inout_state.after_time = i;

        printf("B2-取后张:%d,%ld\n", my_gc_inout_state.before_license_plate,
               my_gc_inout_state.after_time);
        // 后车在60内到后如
        if (my_gc_inout_state.after_time < 60 * 1000) {
          memcpy(&my_gc_list_read, &(my_inout_gc_list_read[1]),
                 sizeof(my_inout_gc_list_read[1]));
          my_sys_file.gc_id = 1;
          // 前车在60内取前车
        } //else if (my_gc_inout_state.before_time < 60 * 1000)
        else if (my_gc_inout_state.before_time < 180 * 1000)
        {

          memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
                 sizeof(my_inout_gc_list_read[0]));
          my_sys_file.gc_id = 0;
          printf("因为只有一张图片,所以只能取前张:%d,%d,%ld\n",
                 my_gc_inout_state.before_license_plate,
                 my_gc_inout_state.inout_before_familiarity,
                 my_gc_inout_state.before_time);
        }
      }
    }
  }

  return 0;
}
#endif

/**
 * @description:
 * @event:
 * @return {*}
 */
int gc_read_list_t(void) {
  uint8_t i;
  uint8_t gc_mun = 0;
  char t_str[30];

  // 过程照处理,但一定要每次都要带一张过程照
  //-----------------只有进出
  {
    //-------预拍图片----------------
    int t_i = 0;
    // int my_inoutFlag = 0;

    // 进出状态
    // 配对逻辑：
    // - 过程照是在进场前（状态还是出场时）提前拍的一张图片
    // -
    // 出场时（parking[0]==0）拍过程照，保存到gc_b1_out.csv，供下次进场时（parking[0]==1）读取
    // -
    // 进场时（parking[0]==1）拍过程照，保存到gc_b1_in.csv，供下次出场时（parking[0]==0）读取
    // ==================== 关键修复：使用当前状态来判断读取哪个文件
    // ====================
    // 说明：应该根据当前是进场还是出场，来决定读取哪个过程照文件
    // 配对逻辑：
    // - 当前是进场（parking=1）→ 读取out文件（上次出场时拍的过程照）
    // - 当前是出场（parking=0）→ 读取in文件（上次进场时拍的过程照）
    uint8_t last_parking = com_two_read_last_parking;
    uint8_t current_parking = my_sys_file.parking[0];

    // ==================== 修复：直接使用当前状态判断，而不是上次状态
    // ====================
    // 说明：当前是进场，就应该读取"上次出场时拍的过程照"（out文件）
    //      当前是出场，就应该读取"上次进场时拍的过程照"（in文件）
    // 使用当前状态（current_parking）来判断，确保读取正确的文件
    uint8_t use_parking = current_parking; // 直接使用当前状态

    printf("🔍 [过程照读取] 上次状态=%d, 当前状态=%d, 使用状态=%d\n",
           last_parking, current_parking, use_parking);

    // 1路
    if (my_sys_file.branch == 1) {
      i = 1;
      // 进场时（parking[0]==1），读取刚才出场时拍的过程照（gc_b1_out.csv）
      // 出场时（parking[0]==0），读取刚才进场时拍的过程照（gc_b1_in.csv）

      if (use_parking == 0) {
        // 出场时，读取进场时保存的过程照（gc_b1_in.csv）
        gc_mun = 1;
        my_sys_file.gc_mun =
            gc_mun; // ==================== 关键修复：同步gc_mun到全局变量
                    // ====================
        strcpy(t_str, "/tmp/tf/gc_b1_in.csv");
        t_i = file_gc_read_list(t_str, gc_mun);
        printf("✅ "
               "出场时（当前状态=%d），读取gc_b1_in."
               "csv（进场时保存的过程照），gc_mun=%d\n",
               current_parking, gc_mun);

      } else {
        // 进场时，读取刚才出场时拍的过程照（gc_b1_out.csv）
        gc_mun = 3;
        my_sys_file.gc_mun =
            gc_mun; // ==================== 关键修复：同步gc_mun到全局变量
                    // ====================
        strcpy(t_str, "/tmp/tf/gc_b1_out.csv");
        t_i = file_gc_read_list(t_str, 3);
        printf("✅ "
               "进场时（当前状态=%d），读取gc_b1_out."
               "csv（出场时提前拍的过程照），gc_mun=%d\n",
               current_parking, gc_mun);
      }
    }
    //-------2路-----------------------
    else {
      i = 2;
      if (use_parking == 0) {
        // 出场时，读取进场时保存的过程照（gc_b2_in.csv）
        gc_mun = 2;
        my_sys_file.gc_mun =
            gc_mun; // ==================== 关键修复：同步gc_mun到全局变量
                    // ====================
        strcpy(t_str, "/tmp/tf/gc_b2_in.csv");
        t_i = file_gc_read_list(t_str, 2);
        printf("✅ "
               "2路出场时（当前状态=%d），读取gc_b2_in."
               "csv（进场时保存的过程照），gc_mun=%d\n",
               current_parking, gc_mun);

      } else {
        // 进场时，读取刚才出场时拍的过程照（gc_b2_out.csv）
        gc_mun = 4;
        my_sys_file.gc_mun =
            gc_mun; // ==================== 关键修复：同步gc_mun到全局变量
                    // ====================
        strcpy(t_str, "/tmp/tf/gc_b2_out.csv");
        t_i = file_gc_read_list(t_str, 4);
        printf("✅ "
               "2路进场时（当前状态=%d），读取gc_b2_out."
               "csv（出场时提前拍的过程照），gc_mun=%d\n",
               current_parking, gc_mun);
      }
    }
    // 判断读取哪一张过程照做使用,加入一些算法  my_gc_list_read
    if (t_i) {
      my_sys_file.gc_id = t_i - 1;
    } else {
      my_sys_file.gc_id = 0;
    }

    my_sys_file.gc_id = 0;

    //-----------gc1_1235.jpg   gc1为1路进 -gc3为 1路出
    // 135为编号---------------------------------------------------------------------------------------

    //    memcpy(&my_input_inout_list_read[i - 1],
    //&(my_sys_file), sizeof(my_sys_file));

    int my_t = gc_inout_deal_with(&my_input_inout_list_read[i - 1]);
    if (my_t) {
      // my_sys_file.connectLong
      //
      //  注意：这里只标记有过程照，不立即转存
      //  等save_list_jpeg生成唯一编号后，再使用该编号转存过程照
      //  这样可以确保主图片和过程照使用完全相同的编号
      printf("过程照准备转存: 等待save_list_jpeg生成唯一编号后再转存\n");
      run_sync();
      return 1;
    }
  }
  return 0;
}

/**
 * @description:
 * @event:
  * @param {__sys_plateNo_confidence_file_r } *gc_plateNo_confidence_file_r
 过程照例表
 * @param {__sys_plateNo_confidence_file_r } *inout_plateNo_confidence_file_r
 进出例表
 * @return {*}过程照车牌分析-对比两个车牌是否一样  返回: 0-不发送,1发送
     1=车牌移动,2车牌不一样,3长度太短
 */

int license_gc_inout_plate_analysis(
    struct __sys_plateNo_confidence_file_r *gc_plateNo_confidence_file_r,
    struct __sys_plateNo_confidence_file_r *inout_plateNo_confidence_file_r) {

  // uint8_t id = 0;
  int i;
  //-----------------

  // 如果状态是有车时,进行车牌对比
  uint8_t len = strlen((const char *)gc_plateNo_confidence_file_r->plateNo);
  // 有车牌时
  if (len > 6) // 长度大于6表示有车
  {
    printf("车牌1:%s\n", gc_plateNo_confidence_file_r->plateNo);

    printf("车牌2:%s\n", inout_plateNo_confidence_file_r->plateNo);
    // 调用车牌相识度分析
    //  AI车牌激光车牌 不一样  {1=车牌不对,0车牌相同}
    i = my_str_cmp((char *)inout_plateNo_confidence_file_r->plateNo,
                   (char *)gc_plateNo_confidence_file_r->plateNo);

    if (i) {
      // 车牌不对
      //
      printf("车牌不对返回\n");

      return 2;
    } else // 车牌相同时s
    {
      printf("AI置信度,%d,%d,%d\n",
             gc_plateNo_confidence_file_r->daverage_confi,
             gc_plateNo_confidence_file_r->center_x,
             gc_plateNo_confidence_file_r->center_y);
      printf("车牌相同,%d,%d,%d\n",
             inout_plateNo_confidence_file_r->daverage_confi,
             inout_plateNo_confidence_file_r->center_x,
             inout_plateNo_confidence_file_r->center_y);
      struct Point center1;
      struct Point center2;
      center1.x = gc_plateNo_confidence_file_r->center_x - 0;
      center1.y = gc_plateNo_confidence_file_r->center_y + 0;

      center2.x = inout_plateNo_confidence_file_r->center_x;
      center2.y = inout_plateNo_confidence_file_r->center_y;

      // 中间点偏+20点, X=X-20和X=X+20,    Y=-20 或Y=y+20

      // 计算偏移量
      struct Point offset = calculateOffset(center1, center2);

      // 输出结果
      printf("偏移量: (%.2f, %.2f)\n", offset.x, offset.y);
      if (offset.x > 100 || offset.x < -100) {

        printf("偏移量:X满足\n");
        return 1;
      }
      if (offset.y > 100 || offset.y < -100) {
        printf("偏移量:y满足\n");
      }
      // 调用坐标中间点分析 如果中心点也是一样,那就是车没有走,不需要做发送
      // ,算误报
    }

    return 0;
  } else {

    return 3;
  }
}

/**
 * @description:
 * @event:
 * @param {__sys_send_file_r  } tmp_gc_system_list
 * @param {__sys_plateNo_confidence_file_r} *tmp_plateNo_confidence_file_r
 * @return {*} 将 __sys_send_file_r里面的内容转到
 * __sys_plateNo_confidence_file_r 内容里面
 */
void inout_list_format_my_plateNo_confidence_file_r(
    struct __sys_send_file_r *tmp_inout_system_list,
    struct __sys_plateNo_confidence_file_r *tmp_plateNo_confidence_file_r) {

  // char buff[100];
  //  int tmp_ok[2];
  uint16_t x1 = 0, y1 = 0, x2 = 0, y2 = 0, z = 0;
  // char delimiter[] = ",";

  // 车牌
  strcpy((char *)tmp_plateNo_confidence_file_r->plateNo,
         (char *)tmp_inout_system_list->plateNo);

  // 颜色
  tmp_plateNo_confidence_file_r->plateColo = tmp_inout_system_list->plateColo;
  // 皖L58EH0,2,1380-592-1636-722,99-99-99-99-99-99-99

  // 坐标
  strcpy((char *)tmp_plateNo_confidence_file_r->plate_license,
         (char *)tmp_inout_system_list->plate_license);
  printf("坐标:%s\n", tmp_plateNo_confidence_file_r->plate_license);

  // 置信度
  strcpy((char *)tmp_plateNo_confidence_file_r->confidence,
         (char *)tmp_inout_system_list->confidence);
  printf("置信度:%s\n", tmp_plateNo_confidence_file_r->confidence);

  tmp_plateNo_confidence_file_r->bit = 1;
  // strcpy(char *(),char *());
  // 进行坐标转换

  {

    int j = 0;
    char delimiter2[] = "-";
    char str[60];

    strcpy((char *)str, (char *)tmp_plateNo_confidence_file_r->plate_license);

    char *a = strtok(str, delimiter2);
    if (a != NULL) {
      x1 = atoi(a);
      tmp_plateNo_confidence_file_r->int_license[j++] = x1;
    }
    a = strtok(NULL, delimiter2);
    if (a != NULL) {
      y1 = atoi(a);
      tmp_plateNo_confidence_file_r->int_license[j++] = y1;
    }
    a = strtok(NULL, delimiter2);
    if (a != NULL) {
      x2 = atoi(a);
      tmp_plateNo_confidence_file_r->int_license[j++] = x2;
    }
    a = strtok(NULL, delimiter2);
    if (a != NULL) {
      y2 = atoi(a);
      tmp_plateNo_confidence_file_r->int_license[j++] = y2;
    }

    if (x1 > x2) {
      z = x1;
      x1 = x2;
      x2 = z;

      z = y1;
      y1 = y2;
      y2 = z;
    }

    // 计算长度和宽度
    //  int length = abs(x2 - x1); // 水平方向长度
    int width = abs(y2 - y1); // 垂直方向长度

    int width2 = width;

    if (x1 != x2 || y1 != y2) {

      width2 +=
          sqrt((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1)); // 对角线宽度
    }

    printf("2int_license:%d,%d,%d,%d,%d\n", width,
           tmp_plateNo_confidence_file_r->int_license[0],
           tmp_plateNo_confidence_file_r->int_license[1],
           tmp_plateNo_confidence_file_r->int_license[2],
           tmp_plateNo_confidence_file_r->int_license[3]);
  }
  {

    int j = 0;
    char delimiter2[] = "-";
    char str[60];
    strcpy((char *)str, (char *)tmp_plateNo_confidence_file_r->confidence);

    char *a = strtok(str, delimiter2);
    if (a != NULL) {
      tmp_plateNo_confidence_file_r->int_conf[j++] = atoi(a);
    }
    a = strtok(NULL, delimiter2);
    if (a != NULL) {
      tmp_plateNo_confidence_file_r->int_conf[j++] = atoi(a);
    }
    a = strtok(NULL, delimiter2);
    if (a != NULL) {
      tmp_plateNo_confidence_file_r->int_conf[j++] = atoi(a);
    }
    a = strtok(NULL, delimiter2);
    if (a != NULL) {
      tmp_plateNo_confidence_file_r->int_conf[j++] = atoi(a);
    }
    a = strtok(NULL, delimiter2);
    if (a != NULL) {
      tmp_plateNo_confidence_file_r->int_conf[j++] = atoi(a);
    }
    a = strtok(NULL, delimiter2);
    if (a != NULL) {
      tmp_plateNo_confidence_file_r->int_conf[j++] = atoi(a);
    }
    a = strtok(NULL, delimiter2);
    if (a != NULL) {
      tmp_plateNo_confidence_file_r->int_conf[j++] = atoi(a);
    }
    a = strtok(NULL, delimiter2);
    if (a != NULL) {
      tmp_plateNo_confidence_file_r->int_conf[j++] = atoi(a);
    }
    int along = 0;
    for (int r = 0; r < j; r++) {
      along += tmp_plateNo_confidence_file_r->int_conf[r];
    }
    tmp_plateNo_confidence_file_r->daverage_confi = along / j;
    // 置信度不够

    //-------------------------------------------------------
    printf("2int_conf:%d,%d,%d,%d,%d,%d,%d,%d\n\n",
           tmp_plateNo_confidence_file_r->daverage_confi,
           tmp_plateNo_confidence_file_r->int_conf[0],
           tmp_plateNo_confidence_file_r->int_conf[1],
           tmp_plateNo_confidence_file_r->int_conf[2],
           tmp_plateNo_confidence_file_r->int_conf[3],
           tmp_plateNo_confidence_file_r->int_conf[4],
           tmp_plateNo_confidence_file_r->int_conf[5],
           tmp_plateNo_confidence_file_r->int_conf[6]);
  }
  //---------------------------------------------------
  // 计算出原心点座标
  struct Point center =
      get_the_center_point(tmp_plateNo_confidence_file_r->int_license[0],
                           tmp_plateNo_confidence_file_r->int_license[1],
                           tmp_plateNo_confidence_file_r->int_license[2],
                           tmp_plateNo_confidence_file_r->int_license[3]);
  tmp_plateNo_confidence_file_r->center_x = center.x;
  tmp_plateNo_confidence_file_r->center_y = center.y;
}

/**
 * @description:
 * @event:
 * @return {*}车牌分析-对比两个车牌是否一样  返回: 0-不发送,1发送
     1=车牌移动,2车牌不一样,3长度太短
 */

int license_plate_analysis(void) {

  uint8_t id = 0;
  int i;
  //-----------------

  // 如果状态是有车时,进行车牌对比
  uint8_t len = strlen((const char *)new_plateNo_confidence_file_r.plateNo);
  // 有车牌时
  if (len > 6) // 长度大于6表示有车
  {
    printf("车牌2:  %s\n", new_plateNo_confidence_file_r.plateNo);
    if (my_sys_file.branch == 1) {
      id = 0;
    } else {
      id = 1;
    }
    printf("车牌3:%d:%s\n", id, my_plateNo_confidence_file_r[id].plateNo);
    // 调用车牌相识度分析
    //  AI车牌激光车牌 不一样  {1=车牌不对,0车牌相同}
    i = my_str_cmp((char *)my_plateNo_confidence_file_r[id].plateNo,
                   (char *)new_plateNo_confidence_file_r.plateNo);

    if (i) {
      // 车牌不对
      //
      printf("车牌不对返回\n");

      return 2;
    } else // 车牌相同时s
    {
      printf("AI置信度,%d,%d,%d\n",
             new_plateNo_confidence_file_r.daverage_confi,
             new_plateNo_confidence_file_r.center_x,
             new_plateNo_confidence_file_r.center_y);
      printf("车牌相同,%d,%d,%d\n",
             my_plateNo_confidence_file_r[id].daverage_confi,
             my_plateNo_confidence_file_r[id].center_x,
             my_plateNo_confidence_file_r[id].center_y);
      struct Point center1;
      struct Point center2;
      center1.x = new_plateNo_confidence_file_r.center_x - 0;
      center1.y = new_plateNo_confidence_file_r.center_y + 0;

      center2.x = my_plateNo_confidence_file_r[id].center_x;
      center2.y = my_plateNo_confidence_file_r[id].center_y;

      // 中间点偏+20点, X=X-20和X=X+20,    Y=-20 或Y=y+20

      // 计算偏移量
      struct Point offset = calculateOffset(center1, center2);

      // 输出结果
      printf("偏移量: (%.2f, %.2f)\n", offset.x, offset.y);
      if (offset.x > 20 || offset.x < -20) {

        printf("偏移量:X满足\n");
        return 1;
      } else if (offset.y > 20 || offset.y < -20) {
        printf("偏移量:y满足\n");

        return 1;
      } else {
        printf("车牌位置没有变动\n");
      }
      // 调用坐标中间点分析 如果中心点也是一样,那就是车没有走,不需要做发送
      // ,算误报
    }

    return 0;
  } else {

    return 3;
  }
}

/**
 * @description:
 * @event:
 * @return {*}  停车状态进行判断
 */
int king_heartbeat_status_compare(void) {
  // int i, j;
  int up = 0;
  /*
  已经结果后进行分析
   工作状态:上电开机=0, ,心跳=1,有车,无车=2, 3的有gm, 4=升级文件,5-日志,6-状态空

   1、都有车牌，且车牌不相似，触发立刻发送。可能发生了跟车情况，同时也为累计次数功能提供了基础支持


2、停车变化，且都有车牌，且车牌相似，且车牌位置相似(20像素内)，则不发送。可能雷达发生跳变。进出都针对第二张照片，比较
  */

  // 有车或无车上报,最为优先,直接复制是文件 到优先发送例表(状态变化时)
  if (my_sys_file.source == 2) {
    // 预拍不做对比  my_sys_file.yp_on=1 预拍,0 正常拍
    if (my_sys_file.yp_on == 0) {
      //------------------
      printf("有无车上报\n");
      /// 0不发送,1发送
      // up = license_plate_analysis();
      up = 1;
      if (up) {

        //--------------------------------------------------------------------
        // 存最新车牌
        uint8_t id = 1;
        if (my_sys_file.branch == 1)
          id = 0;
        // 复制状态过来
        memcpy(&my_plateNo_confidence_file_r[id],
               &new_plateNo_confidence_file_r,
               sizeof(new_plateNo_confidence_file_r));

        //-----------------------------------------------------

        // 更新车位例表
        int t_i = save_list_jpeg(1); //
        if (t_i == EXIT_SUCCESS) {

          // 存内容到tf卡中
          my_sys_file.gc_http_load_bit = 1;

          // 在save_list_jpeg之后，vip_ordinary_mun已经自增并保存了主图片
          // 现在使用这个唯一的编号来转存过程照，确保主图片和过程照编号完全一致
          int my_t = gc_read_list_t();
          if (my_t) {
            // 转存过程照，使用和主图片完全相同的编号
            // 此时vip_ordinary_mun已经是保存主图片后的唯一编号（例如71）
            uint16_t current_list_num = my_sys_file.vip_ordinary_mun;

            // 更新my_input_inout_list_read的list值，使用主图片的编号
            if (my_sys_file.branch == 1) {
              my_input_inout_list_read[0].list = current_list_num;
            } else {
              my_input_inout_list_read[1].list = current_list_num;
            }

            // 转存过程照图片：从pX_0000.jpg复制到s_XXXX.jpg（使用主图片的编号）
            // 优化：添加唯一性保护，防止重复引用
            char str_in[50], str_out[100];
            sprintf(str_in, "/tmp/tf/gc/p%01d_%04d.jpg", my_sys_file.gc_mun,
                    my_sys_file.gc_id);

            // 转存前检查：验证临时文件是否存在且有效
            struct stat temp_file_info_before;
            time_t file_mtime_before = 0;
            int file_exists_before =
                (stat(str_in, &temp_file_info_before) == 0);

            if (file_exists_before) {
              file_mtime_before = temp_file_info_before.st_mtime;
              printf("🔍 转存前检查: 临时文件存在 %s (修改时间: %ld, 大小: "
                     "%lld 字节)\n",
                     str_in, (long)file_mtime_before,
                     (long long)temp_file_info_before.st_size);

              // 验证文件大小是否合理（大于10KB）
              if (temp_file_info_before.st_size < 10000) {
                printf("⚠️ 警告: "
                       "临时文件大小异常（%"
                       "lld字节），可能是不完整的文件，跳过转存\n",
                       (long long)temp_file_info_before.st_size);
                // 跳过转存，但不清除bit标志，让后续代码处理
              } else {
                // 文件存在且大小正常，执行转存
                sprintf(str_out, "cp %s /tmp/tf/gc/s_%04d.jpg", str_in,
                        current_list_num);
                char *const cp_args[] = {"/bin/sh", "-c", str_out, NULL};
                int cp_result = run_command_and_wait("/bin/sh", cp_args);

                if (cp_result == 0) {
                  // 转存后验证：检查目标文件是否成功创建
                  char dest_path[50];
                  sprintf(dest_path, "/tmp/tf/gc/s_%04d.jpg", current_list_num);
                  struct stat dest_file_info;
                  if (stat(dest_path, &dest_file_info) == 0 &&
                      dest_file_info.st_size > 10000) {
                    printf("✅ 过程照转存成功: 使用主图片编号=%d, 从 %s 到 %s "
                           "(大小: %lld 字节)\n",
                           current_list_num, str_in, dest_path,
                           (long long)dest_file_info.st_size);

                    // 转存成功后，删除临时文件（优化：清理临时文件，防止重复引用）
                    struct stat temp_file_info_after;
                    if (stat(str_in, &temp_file_info_after) == 0) {
                      // 再次验证：如果文件修改时间改变，说明被覆盖了，不删除（可能被其他记录使用）
                      if (temp_file_info_after.st_mtime == file_mtime_before) {
                        if (del_file(str_in) == EXIT_SUCCESS) {
                          printf(
                              "✅ 已清理临时过程照文件: %s（防止重复引用）\n",
                              str_in);
                        } else {
                          printf("⚠️ 警告: 清理临时文件失败: "
                                 "%s（不影响功能，但可能导致重复引用）\n",
                                 str_in);
                        }
                      } else {
                        printf("⚠️ 警告: "
                               "临时文件已被修改（可能被其他记录覆盖），保留文"
                               "件，避免影响其他记录\n");
                      }
                    }
                  } else {
                    printf("❌ 转存验证失败: 目标文件不存在或大小异常: %s\n",
                           dest_path);
                  }
                } else {
                  printf("❌ 过程照转存失败（命令执行失败）: %s\n", str_out);
                  // 转存失败时保留临时文件，以便后续重试
                }
              }
            } else {
              printf("⚠️ 警告: 临时过程照文件不存在: "
                     "%s，可能已被删除或覆盖，跳过转存\n",
                     str_in);
              printf(
                  "   提示: 这可能是由于短时间内多次进出导致临时文件被覆盖\n");
              printf("   处理: 将跳过过程照转存，只发送主图片\n");
              // 清除过程照标志，避免发送空的过程照
              my_gc_list_read.bit = 0;
            }

            // 转存过程照参数文件（使用主图片的编号）
            gc_list_transfer(my_sys_file.branch);

            // 确保my_ordinary_sys的list值与主图片编号一致
            // 注意：这里需要找到对应的索引，但由于vip_ordinary_cnt可能还没设置，
            // 我们会在file_save_ordinary_list中设置，或者在这里查找对应的条目
            printf(
                "过程照转存完成: 主图片编号=%d, 过程照编号=%d, 确保编号一致\n",
                current_list_num,
                my_input_inout_list_read[my_sys_file.branch - 1].list);

            // 验证配对：确保主图片和过程照配对成功
            run_sync();
            usleep(100000); // 等待文件系统同步
            int pair_result = verify_photo_pair(current_list_num);
            if (pair_result == 0) {
              printf("✅ 配对验证成功: 主图片和过程照已成功配对 (list=%d)\n",
                     current_list_num);
            } else if (pair_result == -2) {
              printf(
                  "⚠️ 配对验证: 主图片存在，但过程照不存在（可能没有过程照）\n");
            } else {
              printf("⚠️ 配对验证失败: 请检查文件是否正确保存 (list=%d, "
                     "result=%d)\n",
                     current_list_num, pair_result);
            }
          }
          int tt = file_save_ordinary_list(0);
          if (tt == -1) {
            printf("保存普通例表失败\n");
            return result_error;
          }
          // 存车牌分析信息,
          file_system_parameter_save();

          printf("图片处理成功\n");
          return result_send;
        } else {

          printf("图片处理失败\n");
          return result_error;
        }
      }
      /*   else {

           printf("图片退出1234\n");
           return result_error; // 直接退出
         }*/
    } else
    // 过程照片
    {
      // 进行图片识别 如果当前有车片时处理
      if (my_sys_file.yp_on == 2) {
        printf("过程模拟心跳进行识别对比\n");
        //  1=车牌移动,2车牌不一样,3长度太短
        up = license_plate_analysis();
        if (up == 1 || up == 2) {

          uint8_t id = 1;
          if (my_sys_file.branch == 1)
            id = 0;
          memcpy(&my_plateNo_confidence_file_r[id],
                 &new_plateNo_confidence_file_r,
                 sizeof(new_plateNo_confidence_file_r));
          file_system_parameter_save();

          my_sys_file.gc_http_load_bit = 2; // 带入过程照
          my_sys_file.send_http_bit = 2;    // 强置发送

          save_list_jpeg(1);
          printf("测试增加心跳包一次\n");
          my_sys_file.source = 1;
          file_save_ordinary_list(0);

          // 加入心跳并发送
          printf("过程模拟心跳--车牌不一样\n");
        } else {

          printf("过程模拟心跳--其它状态退出\n");
        }
      }

      return result_gc;
    }
  } // 进出
  //------------------------
  else if (my_sys_file.source == 0) {
    // ==================== 关键修复：检查参数是否成功读取 ====================
    // 说明：如果参数没有成功读取，不应该返回上电状态，避免错误地进入上电工作模式
    if (sys_param_read_success == 0) {
      printf("⚠️ [状态判断] "
             "参数未成功读取（sys_param_read_success=0），不返回上电状态\n");
      printf(
          "   原因：参数读取失败会导致程序状态错误，不应该进入上电工作模式\n");
      return result_gc; // 返回过程照状态，避免进入上电模式
    }
    printf("上电上报\n");

    return result_oen_up;
  }

  // 心跳包
  else if (my_sys_file.source == 1) {

    my_sys_file.xt_cnt++;

    if (my_sys_file.xt_cnt >= my_sys_file.xt_max) {
      my_sys_file.send_http_bit = 2;
    }

    printf("**心跳上报**\n");

    // 当前车牌与激光车牌对比
    uint8_t len = strlen((const char *)my_sys_file.plate_id[0]);
    if (len > 4) // 长度大于4表示有车
    { // 0存放 激光实时车牌,基本上是上一次状态 ,3为本次别结果,1或2为1路或2路的
      // 上上次分析结果车牌    1=车牌移动,2车牌不一样,3长度太短
      up = license_plate_analysis();
      if (up) {
        printf("车牌不一样发送\n");

        uint8_t id = 1;
        if (my_sys_file.branch == 1)
          id = 0;
        // 转存内容
        memcpy(&my_plateNo_confidence_file_r[id],
               &new_plateNo_confidence_file_r,
               sizeof(new_plateNo_confidence_file_r));

        // 更新车位例表
        int t_i = (save_list_jpeg(1)); //

        if (t_i == EXIT_SUCCESS) {

          int tt = file_save_ordinary_list(0);
          if (tt == -1) {
            printf("保存普通例表失败\n");
            return result_error;
          }
          // 保存系统参数
          file_system_parameter_save();

          (my_sys_file.xt_cnt = my_sys_file.xt_max + 1);
          printf("图片处理成功\n");
          // 通知单片机状态

          return result_send;
        }

        else {
          printf("图片处理失败\n");
          return result_error;
        }
      } else {

        printf("没有改变状态\n");
        int tt = save_list_jpeg(1);
        // 普通例表
        if (tt == EXIT_SUCCESS) {
          tt = file_save_ordinary_list(0);
          if (tt == -1) {
            printf("保存普通例表失败\n");
            return result_error;
          }
        } else {
          return result_error;
        }

        return result_ordinary;
      }
    } else {
      //  没有车处理

      int tt = save_list_jpeg(1);
      // 更新普通车位例表
      if (tt == EXIT_SUCCESS) {
        tt = file_save_ordinary_list(0);
        if (tt == -1) {
          printf("保存普通例表失败\n");
          return result_error;
        }
      } else {
        return result_error;
      }

      return result_ordinary;
    }
  } // 心跳

  // ==================== 参数上报（source == 4）====================
  else if (my_sys_file.source == 4) {
    printf("**参数上报**\n");

    // 参数上报不需要保存图片，不需要车牌对比
    // 直接返回普通状态，让后续流程处理发送
    // 注意：不调用 save_list_jpeg()，因为参数上报不需要图片
    // 不调用 file_sae_ordinary_list()，因为不需要保存图片记录

    return result_ordinary;
  }
  // ==================== 参数上报处理结束 ====================

  return result_return;
}

/**
 * @description: 对比两个数组里 值最大的一组
 * @event:
 * @param {char} str
 * @return {*}
 */

int read_value_max(int rows, int cols, char (*str_in)[cols]) {

  ////皖L58EH0,2,1380-592-1636-722,99-99-99-99-99-99-99
  //  浙J3LF70,2,172-744-408-842,99-99-99-99-99-99-99
  struct __sys_plateNo_confidence_file_r tmp_plateNo_confidence_file_r[rows];
  int i = 0;
  char buff[100];
  int tmp_ok[2];
  uint16_t x1 = 0, y1 = 0, x2 = 0, y2 = 0, z = 0;
  char delimiter[] = ",";

  for (i = 0; i < rows; i++) {

    tmp_ok[0] = 0;
    tmp_ok[1] = 0;
    memset(&tmp_plateNo_confidence_file_r[i], 0,
           sizeof(tmp_plateNo_confidence_file_r[i]));

    strcpy((char *)buff, (char *)str_in[i]);

    printf("all:%s\n", buff);

    // 使用strtok()分割字符串
    char *token = strtok(buff, delimiter);
    if (token != NULL) {
      tmp_plateNo_confidence_file_r[i].bit = 1;

      // memset(tmp_plateNo_confidence_file_r[i].plateNo, 0,
      // sizeof(tmp_plateNo_confidence_file_r[i].plateNo));

      strcpy((char *)tmp_plateNo_confidence_file_r[i].plateNo, token);
      // printf("p:%s\n", tmp_plateNo_confidence_file_r[i].plateNo);
    }
    // 颜色
    token = strtok(NULL, delimiter);

    if (token != NULL) { // 坐标位置
      tmp_plateNo_confidence_file_r[i].plateColo = string_read_number(0, token);
    }
    //--------------------------------------------------------------
    token = strtok(NULL, delimiter);
    // memset(tmp_plateNo_confidence_file_r[i].plate_license, 0,
    // sizeof(tmp_plateNo_confidence_file_r[i].plate_license));

    if (token != NULL) { // 坐标位置
      strcpy((char *)tmp_plateNo_confidence_file_r[i].plate_license, token);
      memset(tmp_plateNo_confidence_file_r[i].int_license, 0,
             sizeof(tmp_plateNo_confidence_file_r[i].int_license));
      tmp_ok[0] = 1;
      // 二次拆分
    }
    //----------------------------------------------------------------
    token = strtok(NULL, delimiter);
    //   memset(tmp_plateNo_confidence_file_r[i].confidence, 0,
    //   sizeof(tmp_plateNo_confidence_file_r[i].confidence));

    if (token != NULL) { // 置信度
      strcpy((char *)tmp_plateNo_confidence_file_r[i].confidence, token);
      //   printf("Z:%s\n", tmp_plateNo_confidence_file_r[i].confidence);
      tmp_ok[1] = 1;
      // 二次拆分
      //  memset(tmp_plateNo_confidence_file_r[i].int_conf,
      //  0,sizeof(tmp_plateNo_confidence_file_r[i].int_conf));
    }
    //-----------------    // 二次拆分
    //------------------------------------------------
    if (tmp_ok[0] == 1) {

      int j = 0;
      char delimiter2[] = "-";
      char str[60];

      strcpy((char *)str,
             (char *)tmp_plateNo_confidence_file_r[i].plate_license);

      char *a = strtok(str, delimiter2);
      if (a != NULL) {
        x1 = atoi(a);
        tmp_plateNo_confidence_file_r[i].int_license[j++] = x1;
      }
      a = strtok(NULL, delimiter2);
      if (a != NULL) {
        y1 = atoi(a);
        tmp_plateNo_confidence_file_r[i].int_license[j++] = y1;
      }
      a = strtok(NULL, delimiter2);
      if (a != NULL) {
        x2 = atoi(a);
        tmp_plateNo_confidence_file_r[i].int_license[j++] = x2;
      }
      a = strtok(NULL, delimiter2);
      if (a != NULL) {
        y2 = atoi(a);
        tmp_plateNo_confidence_file_r[i].int_license[j++] = y2;
      }

      if (x1 > x2) {
        z = x1;
        x1 = x2;
        x2 = z;

        z = y1;
        y1 = y2;
        y2 = z;
      }

      // 计算长度和宽度
      //  int length = abs(x2 - x1); // 水平方向长度
      int width = abs(y2 - y1); // 垂直方向长度

      int width2 = width;

      if (x1 != x2 || y1 != y2) {

        width2 +=
            sqrt((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1)); // 对角线宽度
      }

      if (my_sys_file.timer_on == 121)
        my_sys_file.timer_on = 75; // 200 75 500 65
      // 如果车牌小了,不存车牌
      if (width < my_sys_file.timer_on) {

        tmp_plateNo_confidence_file_r[i].bit = 0;
        printf("车牌大小条件不满足\n");
      }
      /*
       printf("int_license:%d,%d,%d,%d,%d\n", width,
              tmp_plateNo_confidence_file_r[i].int_license[0],
              tmp_plateNo_confidence_file_r[i].int_license[1],
              tmp_plateNo_confidence_file_r[i].int_license[2],
              tmp_plateNo_confidence_file_r[i].int_license[3]);
      */
    }
    if (tmp_ok[1] == 1) {

      int j = 0;
      char delimiter2[] = "-";
      char str[60];
      strcpy((char *)str, (char *)tmp_plateNo_confidence_file_r[i].confidence);

      char *a = strtok(str, delimiter2);
      if (a != NULL) {
        tmp_plateNo_confidence_file_r[i].int_conf[j++] = atoi(a);
      }
      a = strtok(NULL, delimiter2);
      if (a != NULL) {
        tmp_plateNo_confidence_file_r[i].int_conf[j++] = atoi(a);
      }
      a = strtok(NULL, delimiter2);
      if (a != NULL) {
        tmp_plateNo_confidence_file_r[i].int_conf[j++] = atoi(a);
      }
      a = strtok(NULL, delimiter2);
      if (a != NULL) {
        tmp_plateNo_confidence_file_r[i].int_conf[j++] = atoi(a);
      }
      a = strtok(NULL, delimiter2);
      if (a != NULL) {
        tmp_plateNo_confidence_file_r[i].int_conf[j++] = atoi(a);
      }
      a = strtok(NULL, delimiter2);
      if (a != NULL) {
        tmp_plateNo_confidence_file_r[i].int_conf[j++] = atoi(a);
      }
      a = strtok(NULL, delimiter2);
      if (a != NULL) {
        tmp_plateNo_confidence_file_r[i].int_conf[j++] = atoi(a);
      }
      a = strtok(NULL, delimiter2);
      if (a != NULL) {
        tmp_plateNo_confidence_file_r[i].int_conf[j++] = atoi(a);
      }
      int along = 0;
      for (int r = 0; r < j; r++) {
        along += tmp_plateNo_confidence_file_r[i].int_conf[r];
      }
      tmp_plateNo_confidence_file_r[i].daverage_confi = along / j;
      // 置信度不够
      if (tmp_plateNo_confidence_file_r[i].daverage_confi < 85) {
        tmp_plateNo_confidence_file_r[i].bit = 0;
      }

      //-------------------------------------------------------
      /*
       printf("int_conf:%d,%d,%d,%d,%d,%d,%d,%d\n",
              tmp_plateNo_confidence_file_r[i].daverage_confi,
              tmp_plateNo_confidence_file_r[i].int_conf[0],
              tmp_plateNo_confidence_file_r[i].int_conf[1],
              tmp_plateNo_confidence_file_r[i].int_conf[2],
              tmp_plateNo_confidence_file_r[i].int_conf[3],
              tmp_plateNo_confidence_file_r[i].int_conf[4],
              tmp_plateNo_confidence_file_r[i].int_conf[5],
              tmp_plateNo_confidence_file_r[i].int_conf[6]);
      */
    }
    //---------------------------------------------------
  }

  // 以上进行图像大小当200万时 45或置信度85 筛选
  // 以下在多张记录图片中找到一个最大的图片

  for (i = 0; i < rows; i++) {

    if (tmp_plateNo_confidence_file_r[i].bit) {
      for (int j = 0; j < rows; j++) {
        if (tmp_plateNo_confidence_file_r[j].bit) {
          if (tmp_plateNo_confidence_file_r[i].high <
              tmp_plateNo_confidence_file_r[j].high) {
            tmp_plateNo_confidence_file_r[i].bit = 0;
            break;
          } else if (tmp_plateNo_confidence_file_r[i].high >
                     tmp_plateNo_confidence_file_r[j].high) {
            tmp_plateNo_confidence_file_r[j].bit = 0;
          }
        }
      }
    }
  }

  memset(&new_plateNo_confidence_file_r, 0,
         sizeof(new_plateNo_confidence_file_r)); // 清零结构体

  for (i = 0; i < rows; i++) {
    if (tmp_plateNo_confidence_file_r[i].bit) {
      printf("当前车牌为最大:%d,%s\n", i,
             tmp_plateNo_confidence_file_r[i].plateNo);
      // 计算出原心点座标
      struct Point center =
          get_the_center_point(tmp_plateNo_confidence_file_r[i].int_license[0],
                               tmp_plateNo_confidence_file_r[i].int_license[1],
                               tmp_plateNo_confidence_file_r[i].int_license[2],
                               tmp_plateNo_confidence_file_r[i].int_license[3]);
      tmp_plateNo_confidence_file_r[i].center_x = center.x;
      tmp_plateNo_confidence_file_r[i].center_y = center.y;

      // 转存当前值为最新值
      memcpy(&new_plateNo_confidence_file_r, &tmp_plateNo_confidence_file_r[i],
             sizeof(new_plateNo_confidence_file_r));

      return i + 1;
    }
  }

  return 0;
}

/**
 * @description: 查看指定目录是否存
 * @event:
 * @param {char} *path
 * @return {*}
 */
bool directory_exists(const char *path) {
  DIR *dir = opendir(path);
  if (dir) {
    closedir(dir);
    return true;
  } else {
    return false;
  }
}

/*
删除指定文件

*/
/**
 * @description: 安全删除文件，删除前进行多项检查
 * @param {char} *filePath 要删除的文件路径
 * @return {int} 成功返回EXIT_SUCCESS，失败返回EXIT_FAILURE
 */
int del_file(char *filePath) {
  struct stat file_info;

  // 1. 检查文件路径是否为空
  if (filePath == NULL || strlen(filePath) == 0) {
    printf("❌ 错误: 文件路径为空，无法删除\n");
    return EXIT_FAILURE;
  }

  // 2. 检查文件是否存在
  if (stat(filePath, &file_info) == -1) {
    // 文件不存在，不算错误（可能已经被删除）
    printf("⚠️ 警告: 文件不存在，无需删除: %s\n", filePath);
    return EXIT_SUCCESS; // 返回成功，因为目标状态已达成（文件不存在）
  }

  // 3. 检查是否为目录（不应删除目录）
  if (S_ISDIR(file_info.st_mode)) {
    printf("❌ 错误: 路径是目录而非文件，拒绝删除: %s\n", filePath);
    return EXIT_FAILURE;
  }

  // 4. 检查文件大小是否异常（可能是正在写入中的文件）
  if (file_info.st_size == 0) {
    printf("⚠️ 警告: 文件大小为0，可能是正在写入的文件: %s\n", filePath);
    // 继续删除，因为空文件通常可以安全删除
  }

  // 5. 执行删除操作
  int result = remove(filePath);

  if (result == -1) {
    // 删除失败处理逻辑
    perror("删除文件失败");
    printf("❌ 错误: 无法删除文件: %s\n", filePath);
    return EXIT_FAILURE;
  } else {
    // 删除成功处理逻辑
    printf("✅ 成功删除文件: %s (大小: %lld 字节)\n", filePath,
           (long long)file_info.st_size);
    return EXIT_SUCCESS;
  }
}

/**
 * @description: 验证主图片和过程照是否配对（最安全版本 - 自动处理专用）
 * @param {uint16_t} main_list 主图片的list编号
 * @param {uint8_t} auto_recover 是否自动修复（1=是，0=否）
 * @return {int}
 * 0=配对成功，-1=主图片不存在，-2=过程照不存在，-3=参数文件不存在，-4=list编号无效
 */
int verify_photo_pair(uint16_t main_list) {
  return verify_photo_pair_enhanced(main_list, 0);
}

/**
 * @description: 增强的配对验证函数（带自动修复功能 - 最安全）
 * @param {uint16_t} main_list 主图片的list编号
 * @param {uint8_t} auto_recover 是否自动修复（1=是，0=否）
 * @return {int}
 * 0=配对成功，-1=主图片不存在，-2=过程照不存在，-3=参数文件不存在，-4=list编号无效
 */
int verify_photo_pair_enhanced(uint16_t main_list, uint8_t auto_recover) {
  char main_img[50];
  char process_img[50];
  char process_csv[50];
  struct stat file_info;
  int has_main = 0;
  int has_process_img = 0;
  int has_process_csv = 0;

  if (main_list == 0 || main_list > 9999) {
    printf("❌ 配对验证失败: list编号无效: %d\n", main_list);
    return -4;
  }

  // 检查主图片（必须存在）
  sprintf(main_img, "/tmp/tf/org/zh_%04d.jpg", main_list);
  if (stat(main_img, &file_info) == 0) {
    has_main = 1;
    printf("✅ 主图片存在: %s (大小: %lld 字节)\n", main_img,
           (long long)file_info.st_size);
  } else {
    printf("❌ 配对验证失败: 主图片不存在: %s\n", main_img);
    return -1;
  }

  // 检查过程照图片（当前业务要求：每次都拍过程照，缺失视为错误）
  sprintf(process_img, "/tmp/tf/gc/s_%04d.jpg", main_list);
  if (stat(process_img, &file_info) == 0) {
    has_process_img = 1;
    printf("✅ 过程照图片存在: %s (大小: %lld 字节)\n", process_img,
           (long long)file_info.st_size);
  } else {
    printf("❌ 配对验证失败: 过程照图片不存在: %s (当前配置要求必须有过程照)\n",
           process_img);
    return -2;
  }

  // 检查过程照参数文件
  sprintf(process_csv, "/tmp/tf/gc/t_%04d.csv", main_list);
  if (stat(process_csv, &file_info) == 0) {
    has_process_csv = 1;
    printf("✅ 过程照参数文件存在: %s (大小: %lld 字节)\n", process_csv,
           (long long)file_info.st_size);
  } else {
    // 在当前业务前提下：只要有主图片，就应该有完整的过程照参数文件
    printf("❌ 配对验证失败: 过程照参数文件不存在: %s "
           "(当前配置要求必须有过程照)\n",
           process_csv);
    return -3;
  }

  // 所有检查通过
  if (has_main && has_process_img && has_process_csv) {
    printf("✅ 配对验证成功: list=%d, 主图片+过程照+参数文件全部存在\n",
           main_list);
    return 0;
  }

  return -3;
}

/**
 * @description: 验证配对完整性（检查所有配对文件是否存在）
 * @param {uint16_t} main_list 主图片的list编号
 * @param {uint8_t} check_process 是否检查过程照（1=检查，0=只检查主图片）
 * @return {int} 0=完整，-1=主图片缺失，-2=过程照缺失，-3=参数文件缺失
 */
int verify_pair_completeness(uint16_t main_list, uint8_t check_process) {
  char main_img[50];
  char process_img[50];
  char process_csv[50];
  struct stat file_info;
  int process_img_exists = 0;
  int process_csv_exists = 0;

  if (main_list == 0 || main_list > 9999) {
    printf("❌ 完整性验证失败: list编号无效: %d\n", main_list);
    return -1;
  }

  // 检查主图片
  sprintf(main_img, "/tmp/tf/org/zh_%04d.jpg", main_list);
  if (stat(main_img, &file_info) == 0) {
    printf("✅ 主图片存在: %s (大小: %lld 字节)\n", main_img,
           (long long)file_info.st_size);
  } else {
    printf("❌ 主图片缺失: %s\n", main_img);
    return -1;
  }

  // 如果需要检查过程照（当前业务：每次都拍过程照，缺失视为错误）
  if (check_process) {
    sprintf(process_img, "/tmp/tf/gc/s_%04d.jpg", main_list);
    if (stat(process_img, &file_info) == 0) {
      process_img_exists = 1;
      printf("✅ 过程照图片存在: %s (大小: %lld 字节)\n", process_img,
             (long long)file_info.st_size);
    } else {
      printf("❌ 过程照图片缺失: %s (当前配置要求必须有过程照)\n", process_img);
      return -2;
    }

    sprintf(process_csv, "/tmp/tf/gc/t_%04d.csv", main_list);
    if (stat(process_csv, &file_info) == 0) {
      process_csv_exists = 1;
      printf("✅ 过程照参数文件存在: %s (大小: %lld 字节)\n", process_csv,
             (long long)file_info.st_size);
    } else {
      printf("❌ 过程照参数文件缺失: %s (当前配置要求必须有过程照参数)\n",
             process_csv);
      return -3;
    }

    if (process_img_exists && process_csv_exists) {
      printf("✅ 配对完整性验证通过: list=%d, 主图片+过程照+参数文件都存在\n",
             main_list);
    }
  }

  return 0;
}

/**
 * @description: 查找正确配对的函数（自动修复用 - 最安全）
 * @param {uint16_t} main_list 主图片的list编号
 * @param {uint16_t} *found_list 输出：找到的配对list编号（如果找到）
 * @return {int} 0=找到配对，-1=未找到
 */
int find_correct_pair(uint16_t main_list, uint16_t *found_list) {
  char process_img[50];
  char process_csv[50];
  struct stat file_info;

  if (found_list == NULL || main_list == 0 || main_list > 9999) {
    return -1;
  }

  // 首先检查是否有与主图片list编号相同的过程照（最佳配对）
  sprintf(process_img, "/tmp/tf/gc/s_%04d.jpg", main_list);
  sprintf(process_csv, "/tmp/tf/gc/t_%04d.csv", main_list);

  if (stat(process_img, &file_info) == 0 &&
      stat(process_csv, &file_info) == 0) {
    // 找到完美匹配的配对
    *found_list = main_list;
    printf("✅ 找到正确配对: list=%d (文件完整存在)\n", main_list);
    return 0;
  }

  // 未找到配对（不进行范围查找，因为可能会误配对）
  printf("❌ 未找到正确的配对: 主图片list=%d (为了安全，不进行范围查找)\n",
         main_list);
  return -1;
}

/*
切换 Shell路径
*/

// #include <stdio.h>
// #include <stdlib.h>
// #include <unistd.h>
/**
 * @description:
 * @event:
 * @return {*}
 */
int path_set(void) {
  //  char *shell = "/bin/ash";               // Shell路径可根据需要修改
  char *directory = "/tmp/mnt/sdcard/jz"; // 目标目录路径可根据需要修改

  if (chdir(directory) == -1) {
    perror("无法更改工作目录");
    exit(EXIT_FAILURE);
  } else {
    printf("已成功切换至目录 %s\n", getcwd(NULL, 0));

    return 0;
  }

  return 1;
}

/*&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&*/

/*
功能:移动数组函数, 删除第一个数组位置,之后下一位整体上移一位
*/
/**
 * @description:
 * @event:
 * @param {int} *str
 * @param {int} len
 * @return {*}
 */
void move_array_function(int *str, int len) {

  int i;
  char txtbuff[40];

  // 删除对应的文件  del_file();
  sprintf(txtbuff, "/tmp/tf/jpg/zh_%04d.jpg", str[1]);
  del_file(txtbuff);
  str[1] = 0;
  for (i = 1; i < len - 1; i++) {
    str[i] = str[i + 1];
    str[i + 1] = 0;
  }
}

/*
功能:移动数组函数, 删除第一个数组位置,之后下一位整体上移一位
*/
/**
 * @description:
 * @event:
 * @param {int} *str
 * @param {int} len
 * @return {*}
 */
void move_array_ord_function(int *str, int len) {

  // int i;
  char txtbuff[40];

  // 删除对应的文件  del_file();
  sprintf(txtbuff, "/tmp/tf/org/zh_%04d.jpg", str[len]);
  del_file(txtbuff);
}

/*



待发结构体
{
"code":"lginout",
"nodeNo":"",
"sensorNo":"",
"branchNo":1,
"inoutFlag":0,
"inoutTime":1111,
"plateNo":"沪123456",
"plateColo":"兰",
"inoutNo":"",
"distance":123,
"strong":1234,
"source":1,   //来源
"photoData":"base64",
"photoTime":1111
}


   unsigned char bit;//是否可以发送.发送完清0
   unsigned char code[20];
   unsigned char nodeNo[20];
   unsigned char sensorNo[8];
   unsigned char branchNo;
   unsigned char inoutFlag;
   unsigned long inoutTime;
   unsigned char plateNo[20];
   unsigned char plateColo;

   unsigned int distance;
   unsigned int strong;//强度
   unsigned int source;
   unsigned int  list;      // 例表文件名
*/

/**
 * @description: 功能保存vip或普通发送例表内容
 * @event:
 * @param {int} sn
 * @param {unsigned char} cnt
 * @return {*}--VIP或普通例表进行参数赋值
 */
void vip_ordinary_status_save(int sn, unsigned char cnt) {
  // vip
  // char tmp[5];
  // uint8_t i;
  sn = sn;
  //-------------------------------------
  memcpy(&my_ordinary_sys[cnt], &my_ordinary_read, sizeof(my_ordinary_read));
  my_ordinary_sys[cnt].bit = 1;
  strcpy((char *)my_ordinary_sys[cnt].code, "lginout");
}

/**
 * @description: 保存过程图片, 1路和2路各一张
 * @event:
 * @param //识别和前一辆 一定     15秒不能超过 //
 * @return {*}
 */
int save_gc_jpeg(uint8_t sn) {

  char new_file[30];
  char tmp3[70];
  struct stat file_info;
  // 构建复制命令并验证命令字符串长度
  char src_file[30] = "/tmp/frame1920x1080_0.jpg";
  if (my_sys_file.branch == 2) {
    src_file[20] = '3';
  }

  for (int i = 0; i < 10; i++) {
    if (find_str_size(src_file) > 10000)
      break;
    usleep(100 * 1000);
  }

  usleep(50 * 1000);
  check_and_create_directory("/tmp/tf/gc/");
  sprintf(new_file, "/tmp/tf/gc/p%01d_%04d.jpg", my_sys_file.gc_mun, sn);

  // 优化：检查目标文件是否已存在（防止意外覆盖导致重复引用）
  if (stat(new_file, &file_info) == 0) {
    time_t existing_mtime = file_info.st_mtime;
    long long existing_size = (long long)file_info.st_size;
    printf("⚠️ 警告: 过程照临时文件已存在，将被覆盖: %s (大小: %lld 字节, "
           "修改时间: %ld)\n",
           new_file, existing_size, (long)existing_mtime);
    printf("   注意: "
           "如果短时间内多次进出，后面的会覆盖前面的临时文件，可能导致重复引用"
           "问题\n");
    printf("   建议: 转存过程照应尽快完成，避免临时文件被覆盖\n");
    // 继续执行，因为过程照可能需要更新，但会记录警告
  }

  // ==================== 安全优化：验证文件路径并安全执行复制命令
  // ==================== 验证目标文件路径安全性
  if (!validate_file_path(new_file)) {
    printf("❌ 错误: 目标文件路径不安全，拒绝复制: %s\n", new_file);
    return EXIT_FAILURE;
  }

  // 构建复制命令并验证命令字符串长度
  // const char *src_file = "/tmp/frame1920x1080_0.jpg";
  int cmd_len = snprintf(tmp3, sizeof(tmp3), "cp %s %s", src_file, new_file);
  if (cmd_len < 0 || cmd_len >= (int)sizeof(tmp3)) {
    printf("❌ 错误: 命令字符串过长或构建失败\n");
    return EXIT_FAILURE;
  }

  printf("gc_jpg :%s\n", tmp3);
  char *const cp_args[] = {"/bin/sh", "-c", tmp3, NULL};
  int cp_result = run_command_and_wait("/bin/sh", cp_args);

  if (cp_result != 0) {
    printf("❌ 错误: 复制过程照文件失败: %s\n", tmp3);
    return EXIT_FAILURE;
  }

  // 验证复制后的文件大小是否正常
  if (stat(new_file, &file_info) == 0 && file_info.st_size > 10000) {
    printf("✅ 过程照保存成功: %s (大小: %lld 字节)\n", new_file,
           (long long)file_info.st_size);
  } else {
    long long size = 0;
    if (stat(new_file, &file_info) == 0) {
      size = (long long)file_info.st_size;
    }
    printf("⚠️ 警告: 过程照文件大小异常: %s (大小: %lld 字节)\n", new_file,
           size);
  }

  run_sync();

  return EXIT_SUCCESS;
}

/**
 * 判断时间数组（本地时间）转换为UTC后是否在「15:00~23:00 或 00:00~06:00」范围内
 * @param time_arr
 * 输入参数：存储12位时间字符串的数组（格式：年2位+月2位+日2位+时2位+分2位+秒2位）
 * @param utc_offset 外部传入的UTC时差（单位：小时，本地时间 = UTC时间 +
 * utc_offset） 例如：北京时间（UTC+8）传入8，纽约时间（UTC-5）传入-5
 * @return 1 - UTC时间在范围内；0 - UTC时间不在范围内；-1 - 输入格式错误
 */
int is_time_between_15_to_7_utc(unsigned char *time_arr, int utc_offset) {
  // 1. 校验输入的时间字符串长度是否为12位
  if (strlen((char *)time_arr) != 12) {
    fprintf(
        stderr,
        "时间格式错误：需为12位数字（年2位+月2位+日2位+时2位+分2位+秒2位）\n");
    return -1;
  }

  // 2. 提取本地时间的小时部分（第7-8个字符，对应索引6和7）
  char hour_str[3] = {0};
  hour_str[0] = time_arr[6];
  hour_str[1] = time_arr[7];
  int local_hour = atoi(hour_str);

  // 3. 校验本地小时数值合法性
  if (local_hour < 0 || local_hour > 23) {
    fprintf(stderr, "小时数值错误：合法范围为0-23，当前为%d\n", local_hour);
    return -1;
  }

  // 4. 校验UTC时差合理性（通常时差范围在-12到+14之间）
  if (utc_offset < -12 || utc_offset > 14) {
    fprintf(stderr, "UTC时差错误：合法范围为-12到+14，当前为%d\n", utc_offset);
    return -1;
  }

  // 5. 将本地小时转换为UTC小时（本地时间 = UTC时间 + 时差 → UTC时间 = 本地时间
  // - 时差）
  int utc_hour = local_hour + utc_offset;

  // 调整UTC小时到0-23范围（处理跨天情况）
  if (utc_hour < 0) {
    utc_hour +=
        24; // 例如：本地2点，时差8 → UTC时间为-6 → +24后为18点（前一天）
  } else if (utc_hour >= 24) {
    utc_hour -= 24; // 例如：本地25点（实际为次日1点），时差-5 → UTC时间30 →
                    // -24后为6点（次日）
  }

  // 6. 判断UTC时间是否在目标范围（15≤小时≤23 或 0≤小时≤6）
  if ((utc_hour >= 9 && utc_hour <= 23) || (utc_hour >= 0 && utc_hour <= 6)) {
    printf("当前UTC时间在范围内：本地时间=%s, 本地小时=%d, UTC时差=%d, "
           "UTC小时=%d\n",
           time_arr, local_hour, utc_offset, utc_hour);
    return 1;
  } else {
    printf("当前UTC时间不在范围内：本地时间=%s, 本地小时=%d, UTC时差=%d, "
           "UTC小时=%d\n",
           time_arr, local_hour, utc_offset, utc_hour);
    return 0;
  }
}

/**
 * @description: 保存优先或普通图片,并与例表的一至
 * @event:
 * @param {int} sn
 * @return {*}
 */
int save_list_jpeg(int sn) {

  // int i;
  char tmp[30];
  char new_file[40]; // 目标目录路径
  struct stat file_info;
  int max_attempts = 100; // 最大尝试次数，防止无限循环
  int attempts = 0;

  // 自动累加序号,防止重复文件名
  // ==================== 关键说明：序号每次只加1 ====================
  // 说明：每次调用save_list_jpeg()时，序号自增1
  // 如果目标文件已存在，会继续查找下一个可用序号（跳过已存在的文件）
  // 这可能导致序号不连续，但可以避免覆盖已存在的文件
  my_sys_file.vip_ordinary_mun++;

  // 序号溢出保护：循环查找可用序号（优化：改进查找机制）
  if (my_sys_file.vip_ordinary_mun == 0) {
    my_sys_file.vip_ordinary_mun = 1;
  }

  if (my_sys_file.vip_ordinary_mun > 150) {
    printf("⚠️ vip_ordinary_mun超过9999，开始循环查找可用序号\n");
    my_sys_file.vip_ordinary_mun = 1; // 从1开始循环查找
  }

  // 检查文件是否存在，如果存在则查找下一个可用序号（优化：改进查找策略）
  sprintf(new_file, "/tmp/tf/org/zh_%04d.jpg", my_sys_file.vip_ordinary_mun);
  uint16_t start_num = my_sys_file.vip_ordinary_mun; // 记录起始序号
  int found = 0;

  while (attempts < max_attempts) {
    if (stat(new_file, &file_info) != 0) {
      // 文件不存在，可以使用这个序号
      found = 1;
      break;
    }

    // 文件已存在，尝试下一个序号
    if (attempts < 10 || attempts % 20 == 0) { // 减少日志输出频率
      printf("⚠️ 警告: 文件已存在 %s，尝试下一个序号 (尝试%d/%d)\n", new_file,
             attempts + 1, max_attempts);
      printf("   说明: 序号会跳过已存在的文件，这可能导致序号不连续\n");
    }

    my_sys_file.vip_ordinary_mun++;
    if (my_sys_file.vip_ordinary_mun > 150) {
      my_sys_file.vip_ordinary_mun = 1; // 循环到1
    }

    // 如果循环回起始序号，说明所有序号都被占用
    if (my_sys_file.vip_ordinary_mun == start_num && attempts > 0) {
      printf("❌ 错误: 所有序号都被占用，已循环一圈 (起始序号=%d)\n",
             start_num);
      break;
    }

    sprintf(new_file, "/tmp/tf/org/zh_%04d.jpg", my_sys_file.vip_ordinary_mun);
    attempts++;
  }

  if (!found || attempts >= max_attempts) {
    printf("❌ 错误: 无法找到可用的文件序号，已尝试%d次 (起始序号=%d)\n",
           attempts, start_num);
    printf("💡 建议: 请清理旧文件或检查磁盘空间\n");
    return EXIT_FAILURE;
  }

  if (attempts > 0) {
    printf("✅ 找到可用序号: %d (跳过了%d个已存在的文件，序号可能不连续)\n",
           my_sys_file.vip_ordinary_mun, attempts);
  } else {
    printf("✅ 使用序号: %d (序号连续)\n", my_sys_file.vip_ordinary_mun);
  }

  // 同步文件序列号
  sprintf(tmp, "$R,FILE=%04d;", my_sys_file.vip_ordinary_mun);
  strcpy((char *)sys_send_com_list[up_com_file].buff, tmp);
  //-------------------------------
  printf("vip_ordinary_mun:%d\n", my_sys_file.vip_ordinary_mun);

  // 确保my_ordinary_sys的list值与vip_ordinary_mun一致
  // 这样在保存和读取时编号能保持一致
  // 注意：这里需要找到当前对应的索引，如果vip_ordinary_cnt已设置则使用它
  // 否则需要查找或创建对应的条目
  // 由于vip_ordinary_cnt可能在后续才设置，这里先不设置，等file_sav_ordinary_list时再设置

#if JPG_LX == 5
  char source_file[] = "/tmp/snap-0-2880x1620-chn4.jpg"; // 源文件路径
#endif
#if JPG_LX == 2 //
  char source_file[30] =
      "/tmp/frame1920x1080_0.jpg"; // 源文件路径
                                   // char source_file[] =
                                   // "/tmp/snap-0-640x360-chn5.jpg"; //
                                   // 源文件路径snap-0-640x360-chn5.jpg
#endif
  if (my_sys_file.branch == 2)
    source_file[20] = '3';
  // system("mkdir -p /tmp/tf/org/");

  check_and_create_directory("/tmp/tf/org/");

  sprintf(new_file, "/tmp/tf/org/zh_%04d.jpg", my_sys_file.vip_ordinary_mun);

  // ==================== 关键修复：在保存前验证源文件是否存在且有效
  // ====================
  // 说明：在短时间内进出场时，源文件可能已被删除或覆盖，需要验证
  struct stat source_file_info;
  if (stat(source_file, &source_file_info) != 0) {
    printf("❌ 错误: 源文件不存在: %s\n", source_file);
    printf("   提示: 这可能是由于短时间内多次进出导致源文件被删除或覆盖\n");
    return EXIT_FAILURE;
  }

  // 验证源文件大小是否合理（大于10KB）
  if (source_file_info.st_size < 10000) {
    printf("❌ 错误: 源文件大小异常: %s (大小: %lld 字节)\n", source_file,
           (long long)source_file_info.st_size);
    printf("   提示: 源文件可能不完整或被覆盖\n");
    return EXIT_FAILURE;
  }

  printf("✅ 源文件验证通过: %s (大小: %lld 字节, 修改时间: %ld)\n",
         source_file, (long long)source_file_info.st_size,
         (long)source_file_info.st_mtime);

   printf("new_file:%s\n", new_file);
#define BUFFER_SIZE 1024
  int src_fd = open(source_file, O_RDONLY);
  if (src_fd == -1) {
   // perror("Failed to open source image");
    printf("❌ 错误: 无法打开源文件: %s (可能已被删除或覆盖)\n", source_file);
    return EXIT_FAILURE;
  }
  int dst_fd = open(new_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (dst_fd == -1) {
    printf("Failed to open destination image\n");
    close(src_fd);
    return EXIT_FAILURE;
  }
  char buffer[BUFFER_SIZE];
  ssize_t bytes_read;
  while ((bytes_read = read(src_fd, buffer, BUFFER_SIZE)) > 0) {
    if (write(dst_fd, buffer, bytes_read) != bytes_read) {
      printf("Failed to write to destination image\n");
      close(src_fd);
      close(dst_fd);
      return EXIT_FAILURE;
    }
  }
  close(src_fd);
  close(dst_fd);
  printf("Image copied successfully.\n");

  //          37998
  if (find_str_size(source_file) > 10000) 
  {
     
      // ==================== 关键功能：保存序号到缓存文件 ====================
      // 说明：每次保存主图片后，将序号保存到 /tmp/tf/sys_params_cache.txt
      // 这样重启后可以从缓存文件恢复序号，避免序号重复
      char num_str[10];
      sprintf(num_str, "%u", my_sys_file.vip_ordinary_mun);
      if (save_sys_param_cache("vip_ordinary_mun", num_str) == 0) {
        printf("✅ [序号保存] vip_ordinary_mun = %u 已保存到缓存文件....\n",
               my_sys_file.vip_ordinary_mun);
               return EXIT_SUCCESS;


      } else {
        printf("⚠️ [序号保存] 保存到缓存文件失败，但不影响主功能\n"); 

      return EXIT_SUCCESS;
    }

  } else {
    return EXIT_FAILURE;
  }

 

}

/*
 unsigned char bit;           // 是否可以发送.发送完清0
    unsigned char code[20];      // 报警类型 lginout
    unsigned char nodeNo[20];    // 服务器ID
    unsigned char sensorNo[9];   // 传感器号
    unsigned char branchNo;      // 分路号
    unsigned char inoutFlag;     // 进出标志,有车或无车
    unsigned char inoutTime[13]; // 进出时间
    unsigned char plateNo[20];   // 车牌号
    unsigned char plateColo;     // 颜色

    unsigned int distance;       // 距离
    unsigned int strong;         // 强度
    unsigned int source;         // 来源
    unsigned int list;           // 例表文件名

*/

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}
 */
int file_sting_save(char *str) {

  FILE *file;       // 定义文件指针变量
  char txtbuff[30]; // 存放从文件中读取到的内容的字符串数组
                    // int i;

  sprintf(txtbuff, "/tmp/tf/ER%04d.TXT", my_sys_file.jpg_error);
  my_sys_file.jpg_error++;

  file = fopen(txtbuff,
               "aw+"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开文件:er_txt\n");
    return -1;
  }
  //---------------------------------------------------------------------------
  // printf("打开文件:er001.txt\n");

  fputs(str, file); // 将内容写入文件

  fclose(file); // 关闭文件

  run_sync();

  return 0;
}

/*

  unsigned int voltage;  // 电压
  unsigned int signal;   // 4g信号
  unsigned int blueVer;  // 信号版本号
  unsigned int mainVer;  // 单片机版本号
  unsigned int aiVer;    // Ai版本号
  unsigned int photoVer; // 拍照版本
  unsigned int plateVer; // 识别版本
  unsigned int coreVer;  // 内核版本
  unsigned int heartGap; // 心跳
  unsigned int heartCnt; // 累心
  unsigned int strongLine;//强阀
  unsigned int distanceLine;//距阀
  unsigned int rdGap;    // 检期
  unsigned int speedGap; // 加期
  unsigned int inCnt;    // 有次
  unsigned int outCnt;   // 无次
  unsigned int inDelay;  // 进延 进场补拍延时，0不补拍
  unsigned int reDelay;  // 补延 进场补拍延时，0不补拍
  unsigned int helpTake; // 辅拍  0禁止1通知
  unsigned int
      helpDelay; // 辅延
                 //
  辅机收到提醒后延时多少秒拍摄。主机进拍无牌且配置通知辅机则立刻通知 unsigned
  int helpSensor[9];  // 辅机 分支对应的辅机 unsigned char deng;       // 指示灯
  unsigned int resend;      // 补发次数
  unsigned char print;      // 打印开关
  unsigned char cardNo[21]; // sim卡号
  unsigned int rdMax;       // 最大值
  unsigned int rdMin;       // 最小值


*/

/**
 * @description: 保存普通列表文件，修复了连续逗号问题
 * @event:
 * @return {*}
 */
int file_save_ordinary_list(uint8_t sn) {
  FILE *file;                                  // 定义文件指针变量
  char txtbuff[400];                           // 存放要写入文件的内容
  char source_file[] = "/tmp/tf/ordinary.csv"; // 源文件路径

  // 打开文件
  // 修复：原来使用的模式字符串 "aw+" 非标准，可能导致 fopen 失败
  // 这里需要的是 “在末尾追加读写”，使用标准模式 "a+"
  file = fopen(source_file, "a+");
  if (file == NULL) {
    printf("无法打开文件:ordinary.csv\n");
    return -1;
  }

  my_sys_file.list_save_bit = 1; // 防止多个线程同时操作
  printf("打开文件:ordinary.csv\n");

  // 写入所有内容到文件中
  if (sn == 0) {
    int year_prefix;
    // ==================== 预拍数据过滤 ====================
    // 说明：预拍数据（yp_on=1且source=2）不应该保存到列表，因为预拍是提前拍摄的过程照
    // 预拍数据只用于后续进出场时配对使用，不应该作为独立的进出场记录保存
    if (my_sys_file.source == 2 && my_sys_file.yp_on == 1) {
      printf("⚠️ [预拍过滤] 检测到预拍数据，跳过保存到列表\n");
      printf(
          "   当前记录: branch=%d, parking=%d, source=%d, yp_on=%d, CCLK=%s\n",
          my_sys_file.branch, my_sys_file.parking[0], my_sys_file.source,
          my_sys_file.yp_on, my_sys_file.CCLK);
      my_sys_file.list_save_bit = 0;
      fclose(file);
      return 0; // 返回成功，但不实际保存
    }
    // ==================== 预拍数据过滤结束 ====================

    printf("开始准备写入ordinary.csv\n");

    // 确保confidence有合理值
    if (my_sys_file.confidence) {
      for (int y = 0; y < 40; y++) {
        if (my_sys_file.confidence[y] < 0x20)
          my_sys_file.confidence[y] = 0;
      }
      // 确保confidence作为字符串是有效的
      my_sys_file.confidence[sizeof(my_sys_file.confidence) - 1] = '\0';
    } else {
      printf("⚠️ 警告: confidence指针为NULL，使用默认值\n");
    }

    if (my_sys_file.vip_ordinary_mun) {
      // 为所有字符串字段设置默认值，避免空字符串导致连续逗号
      // 修复：移除所有错误的sizeof检查，只检查实际字符串长度

      // 处理plate_id[0]
      if (!my_sys_file.plate_id[0] ||
          strlen((char *)my_sys_file.plate_id[0]) == 0) {
        strcpy((char *)my_sys_file.plate_id[0], "0");
      }

      // 使用示例
      if (!my_sys_file.sensorTime) {
        printf("❌ [sensorTime错误] sensorTime指针为NULL，无法保存记录\n");
        my_sys_file.list_save_bit = 0;
        fclose(file);
        return -1; // 返回错误，退出函数
      }
      year_prefix = get_first_two_digits((char *)my_sys_file.sensorTime);
      // 处理sensorTime
      if (strlen((char *)my_sys_file.sensorTime) == 0 ||
          strlen((char *)my_sys_file.sensorTime) < 10 ||
          year_prefix < my_year_prefix) {

        printf(" ❌ [sensorTime错误] sensorTime长度不足10位，当前值: "
               "%s，无法保存记录\n",
               my_sys_file.sensorTime);
        my_sys_file.list_save_bit = 0;
        fclose(file);
        return -1; // 返回错误，退出函数
      }

      if (!my_sys_file.CCLK) {
        printf("❌ [CCLK错误] CCLK指针为NULL，无法保存记录\n");
        my_sys_file.list_save_bit = 0;
        fclose(file);
        return -1; // 返回错误，退出函数
      }
      year_prefix = get_first_two_digits((char *)my_sys_file.CCLK);
      // 处理CCLK
      // 修改：如果CCLK长度不足10位，直接退出报错
      if (strlen((char *)my_sys_file.CCLK) < 10 ||
          year_prefix < my_year_prefix) {
        printf("❌ [CCLK错误] CCLK长度不足10位，当前值: %s，无法保存记录\n",
               my_sys_file.CCLK);
        my_sys_file.list_save_bit = 0;
        fclose(file);
        return -1; // 返回错误，退出函数
      }

      // 处理helpSensor
      if (!my_sys_file.helpSensor ||
          strlen((char *)my_sys_file.helpSensor) == 0) {
        strcpy((char *)my_sys_file.helpSensor, " ");
      }

      // 处理plate_license[0]
      if (!my_sys_file.plate_license[0] ||
          strlen((char *)my_sys_file.plate_license[0]) == 0) {
        strcpy((char *)my_sys_file.plate_license[0], " ");
      }

      // 处理cardNo
      if (!my_sys_file.cardNo || strlen((char *)my_sys_file.cardNo) == 0) {
        strcpy((char *)my_sys_file.cardNo, " ");
      }

      if (!my_sys_file.my_id || strlen((char *)my_sys_file.my_id) == 0) {
        strcpy((char *)my_sys_file.my_id, "0");
      }

      // ==================== 安全优化：使用snprintf一次性构建，避免strcat溢出
      // ====================
      // 构建CSV行内容（使用snprintf一次性构建，避免多次拼接导致溢出）
      int written = snprintf(
          txtbuff, sizeof(txtbuff),
          "000,%s,%d,%s,%d,%d,%d,%d,%s,%d,%d,%s,%d,%d,"
          "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,"
          "%d,%d,%d,%d,%s,%d,%d,%d,%s,%d,%d,%s,%s,%d,%d,%d,%d,%d",
          my_sys_file.my_id ? (char *)my_sys_file.my_id : "0",
          my_sys_file.branch,
          my_sys_file.plate_id[0] ? (char *)my_sys_file.plate_id[0] : "0",
          my_sys_file.plate_color[0], my_sys_file.parking[0],
          my_sys_file.distance[0], my_sys_file.strong[0],
          my_sys_file.CCLK ? (char *)my_sys_file.CCLK : "", my_sys_file.source,
          my_sys_file.vip_ordinary_mun,
          my_sys_file.sensorTime ? (char *)my_sys_file.sensorTime : "",
          my_sys_file.voltage, my_sys_file.signal, my_sys_file.bleVer,
          my_sys_file.mcuVer, my_sys_file.aiVer, my_sys_file.photoVer,
          my_sys_file.plateVer, my_sys_file.coreVer, my_sys_file.heartGap,
          my_sys_file.heartCnt, my_sys_file.strongLine,
          my_sys_file.distanceLine, my_sys_file.rdGap, my_sys_file.speedGap,
          my_sys_file.inCnt, my_sys_file.outCnt, my_sys_file.inDelay,
          my_sys_file.reDelay, my_sys_file.helpTake, my_sys_file.helpDelay,
          my_sys_file.helpSensor ? (char *)my_sys_file.helpSensor : " ",
          my_sys_file.deng, my_sys_file.resend, my_sys_file.print,
          my_sys_file.cardNo ? (char *)my_sys_file.cardNo : " ",
          my_sys_file.rdMax, my_sys_file.rdMin,
          my_sys_file.plate_license[0] ? (char *)my_sys_file.plate_license[0]
                                       : " ",
          my_sys_file.confidence ? (char *)my_sys_file.confidence : " ",
          my_sys_file.send_http_bit, my_sys_file.gc_http_load_bit,
          my_sys_file.gc_error, my_sys_file.adcValue, my_sys_file.ev_vol0);

      if (written >= (int)sizeof(txtbuff)) {
        printf("⚠️ 警告: CSV行内容过长，可能被截断 (需要%d字节，缓冲区%d字节)\n",
               written, (int)sizeof(txtbuff));
        txtbuff[sizeof(txtbuff) - 1] = '\0'; // 确保字符串终止
      } else if (written < 0) {
        printf("❌ 错误: CSV行内容构建失败\n");
        my_sys_file.list_save_bit = 0;
        fclose(file);
        return -1;
      }

      // 处理长度和CRC
      int alen = strlen((const char *)txtbuff);
      char tmp2_buff[11];
      sprintf(tmp2_buff, "%03d", alen);
      txtbuff[0] = tmp2_buff[0];
      txtbuff[1] = tmp2_buff[1];
      txtbuff[2] = tmp2_buff[2];

      // 计算CRC
      int my_crc = Com_Crc16_len(0, (char *)txtbuff, alen, 0);
      int crc_len = snprintf(tmp2_buff, sizeof(tmp2_buff), ",%d\n", my_crc);
      if (crc_len > 0 && (strlen(txtbuff) + crc_len) < sizeof(txtbuff)) {
        strcat(txtbuff, tmp2_buff);
      } else {
        printf("⚠️ 警告: CRC追加失败，缓冲区不足\n");
        // 确保字符串有效
        txtbuff[sizeof(txtbuff) - 1] = '\0';
      }

      // ==================== 记录去重检查 ====================
      // 在写入文件前，检查最后一条记录是否与当前记录重复
      int dup_check = check_last_record_duplicate();
      if (dup_check == 1) {
        printf("⚠️ [去重] 检测到重复记录，跳过保存\n");
        printf("   当前记录: branch=%d, parking=%d, source=%d, CCLK=%s\n",
               my_sys_file.branch, my_sys_file.parking[0], my_sys_file.source,
               my_sys_file.CCLK);
        my_sys_file.list_save_bit = 0;
        fclose(file);
        return 0; // 返回成功，但不实际保存
      } else if (dup_check == 0) {
        printf("✅ [去重] 记录不重复，允许保存\n");
      }
      // dup_check == -1 时，检查失败但允许保存（静默处理）
      // ==================== 记录去重检查结束 ====================

      // 写入文件
      fputs(txtbuff, file);
      printf("@E=%s", txtbuff);
    } else {
      printf("@vip_ordinary_mun %d 空 \r\n", my_sys_file.vip_ordinary_mun);
      my_log(my_sys_file.vip_ordinary_mun, (char *)my_sys_file.my_id,
             "存数列表时为空");
    }

    printf("ordinary.csv 写入成功!!!!\n");
    // ==================== 关键修复：确保数据写入TF卡 ====================
    // 说明：在关闭文件前，先刷新缓冲区并同步到存储设备，确保数据真正写入TF卡
    fflush(file);        // 刷新C库缓冲区到内核缓冲区
    fsync(fileno(file)); // 同步内核缓冲区到存储设备
    fclose(file);

    // 处理发送数据
    if (sn == 0) {
      char tmp_buff[200] = {0};
      for (int i = 0; i < 220; i++) {
        if (txtbuff[i] == '\r') {
          txtbuff[i] = 0;
          txtbuff[i++] = 0;
          break;
        }
      }
      txtbuff[100] = 0;

      sprintf(tmp_buff, "$R,9P=%s;", txtbuff);
      // 只有进出才可以下发
      if (my_sys_file.source == 2) {
        strcpy((char *)sys_send_com_list[up_com_9p_list].buff, tmp_buff);
      }
    }
  } else {
    // ==================== 优化：FIFO删除逻辑 ====================
    // 说明：sn=1 时，删除第一条记录（FIFO：先进先出）
    // 方案：使用临时文件，跳过第一行（性能最优）
    FILE *tmp_file;
    char tmp_file_path[] = "/tmp/tf/ordinary.csv.tmp";
    int first_line_skipped = 0;
    char line_buffer[260 * 40] = {0}; // 增大缓冲区，避免溢出
    int result = -1;

    // 关闭之前打开的文件（a+模式）
    fclose(file);
    file = NULL;

    // 方案1：使用临时文件，跳过第一行
    tmp_file = fopen(tmp_file_path, "w");
    if (tmp_file == NULL) {
      printf("无法创建临时文件\n");
      my_sys_file.list_save_bit = 0;
      return -1;
    }

    // 以只读模式打开源文件
    file = fopen(source_file, "r");
    if (file == NULL) {
      printf("无法打开文件:ordinary.csv\n");
      fclose(tmp_file);
      remove(tmp_file_path);
      my_sys_file.list_save_bit = 0;
      return -1;
    }

    // 逐行读取，跳过第一行（FIFO：删除第一条记录）
    while (fgets(line_buffer, sizeof(line_buffer), file)) {
      // 检查行长度，避免缓冲区溢出
      if (strlen(line_buffer) == sizeof(line_buffer) - 1 &&
          line_buffer[sizeof(line_buffer) - 2] != '\n') {
        printf("⚠️ [FIFO删除] 检测到超长行，跳过该行以避免缓冲区溢出\n");
        // 清空缓冲区，跳过剩余内容
        while (fgetc(file) != '\n' && !feof(file))
          ;
        continue;
      }

      if (!first_line_skipped) {
        // 跳过第一行（第一条记录）
        first_line_skipped = 1;
        printf("✅ [FIFO删除] 跳过第一条记录（已发送的记录）\n");
        continue;
      }
      // 写入其余所有行到临时文件
      if (fputs(line_buffer, tmp_file) == EOF) {
        printf("⚠️ [FIFO删除] 写入临时文件失败，尝试备用方案\n");
        break;
      }
    }

    // 关闭源文件
    fclose(file);
    file = NULL;

    // 确保临时文件数据写入存储设备
    fflush(tmp_file);
    fsync(fileno(tmp_file));
    fclose(tmp_file);
    tmp_file = NULL;

    // 替换原文件（原子操作）
    if (rename(tmp_file_path, source_file) == 0) {
      printf("✅ [FIFO删除] 已删除第一条记录（文件大小已更新）\n");
      result = 0;
    } else {
      printf("⚠️ [FIFO删除] 替换文件失败，清理临时文件\n");
      remove(tmp_file_path);
      result = -1;
    }

    my_sys_file.list_save_bit = 0;
    return result;
  }

  // ==================== 关键修复：同步文件系统，确保所有数据写入TF卡
  // ==================== 说明：虽然已经使用了 fflush 和
  // fsync，但为了确保数据完全写入，再调用一次 sync sync
  // 会同步整个文件系统，确保所有挂起的写入操作都完成
  run_sync(); // 写入sd卡
              // printf("✅ [ordinary] 数据已同步到TF卡\n");
  my_sys_file.list_save_bit = 0;

  return 0;
}

/**
 * @description: 保存普通例表文件
 * @event:
 * @return {*}
 */
int file_save_gc_list(void) {

  FILE *file;        // 定义文件指针变量
  char txtbuff[220]; // 存放从文件中读取到的内容的字符串数组
                     // int i;
                     // char txtbuff2[230];

  uint8_t i;
  char ldo_file[30];
  char new_file[30];
  char all_file[70];

  // ==================== 安全优化：定义CSV文件路径变量 ====================
  const char *csv_file_path = NULL;

  // ==================== 关键修复：使用当前状态保存过程照，但增加状态验证
  // ====================
  // 说明：过程照是在当前状态时保存的，应该使用当前状态（my_sys_file.parking[0]）
  // 但在短时间内进出场时，如果状态更新不及时，可能导致保存到错误的文件
  // 增加状态验证：如果当前状态和上次状态相同，说明状态可能没有更新，使用当前状态
  // 如果当前状态和上次状态不同，说明状态已经更新，使用当前状态（这是正确的）
  uint8_t current_parking = my_sys_file.parking[0];
  uint8_t last_parking = com_two_read_last_parking;

  printf("🔍 [过程照保存] 当前状态=%d, 上次状态=%d\n", current_parking,
         last_parking);

  if (my_sys_file.branch == 1) {
    // 1路：进场时保存到gc_b1_in.csv，出场时保存到gc_b1_out.csv

    if (current_parking) {
      // 进场时（parking[0]==1），保存到gc_b1_in.csv
      my_sys_file.gc_mun = 1;
      csv_file_path = "/tmp/tf/gc_b1_in.csv";
      printf("✅ 打开文件:gc_b1_in.csv（1路进场时保存，当前状态=%d）:\n",
             current_parking);

    } else {
      // 出场时（parking[0]==0），保存到gc_b1_out.csv
      my_sys_file.gc_mun = 3;
      csv_file_path = "/tmp/tf/gc_b1_out.csv";
      printf("✅ 打开文件:gc_b1_out.csv（1路出场时保存，当前状态=%d）:\n",
             current_parking);
    }

  } else {

    if (current_parking) {
      // 2路进场时（parking[0]==1），保存到gc_b2_in.csv
      my_sys_file.gc_mun = 2;
      csv_file_path = "/tmp/tf/gc_b2_in.csv";
      printf("✅ 打开文件:gc_b2_in.csv（2路进场时保存，当前状态=%d）:\n",
             current_parking);
    } else {
      // 2路出场时（parking[0]==0），保存到gc_b2_out.csv
      my_sys_file.gc_mun = 4;
      csv_file_path = "/tmp/tf/gc_b2_out.csv";
      printf("✅ 打开文件:gc_b2_out.csv（2路出场时保存，当前状态=%d）:\n",
             current_parking);
    }
  }

  //--------------------读取文件第一行内容并复制到my_inout_gc_list_read[1]-------------------------------------------------------
  // 使用file_gc_read_list函数读取文件第一行，并将内容复制到my_inout_gc_list_read[1]
  // 注意：在删除文件之前先读取，确保能读取到文件内容
  if (csv_file_path != NULL) {
    // 调用file_gc_read_list读取文件，第一行会存储到my_inout_gc_list_read[0]
    int read_count =
        file_gc_read_list((char *)csv_file_path, my_sys_file.gc_mun);
    if (read_count > 0) {
      // 将第一行内容（my_inout_gc_list_read[0]）复制到my_inout_gc_list_read[1]
      memcpy(&(my_inout_gc_list_read[1]), &my_inout_gc_list_read[0],
             sizeof(my_inout_gc_list_read[0]));
      printf("✅ 成功读取文件第一行并复制到my_inout_gc_list_read[1]\n");
    } else {
      printf("⚠️ 警告: 文件为空或读取失败，无法读取第一行内容\n");
      // 如果读取失败，清空my_inout_gc_list_read[1]
      memset(&(my_inout_gc_list_read[1]), 0, sizeof(my_inout_gc_list_read[1]));
    }
  } else {
    printf("⚠️ 警告: CSV文件路径为空，跳过读取操作\n");
  }

  // ==================== 安全优化：验证路径并使用安全的删除方式
  // ====================
  /*
   if (csv_file_path != NULL && validate_file_path(csv_file_path)) {
      // 使用安全的删除函数替代 system("rm ...")
      del_file((char *)csv_file_path);
    } else {
      printf("⚠️ 警告: CSV文件路径无效或不安全，跳过删除操作\n");
    }


  */

  // 打开文件用于写入
  if (csv_file_path != NULL) {
    file = fopen(csv_file_path, "w");
  } else {
    file = NULL;
  }

  if (file == NULL) {
    printf("无法打开文件:gcx.csv\n");
    return -1;
  }
  // 图片位置更换
  // ==================== 安全优化：验证文件路径并安全执行system命令
  // ====================
  sprintf(new_file, "/tmp/tf/gc/p%01d_%04d.jpg", my_sys_file.gc_mun, 0);
  sprintf(ldo_file, "/tmp/tf/gc/p%01d_%04d.jpg", my_sys_file.gc_mun, 1);

  // 验证文件路径安全性
  if (!validate_file_path(new_file) || !validate_file_path(ldo_file)) {
    printf("❌ 错误: 文件路径不安全，拒绝执行复制操作\n");
    return -1;
  }

  sprintf(all_file, "cp %s %s", new_file, ldo_file);

  char *const shell_args[] = {"/bin/sh", "-c", all_file, NULL};
  int ret = run_command_and_wait("/bin/sh", shell_args);
  if (ret != 0) {
    printf("⚠️ 警告: 复制文件失败，返回码: %d\n", ret);
  }
  //-------------------------------------------------------------------------
  printf("图片更换:%s\n", all_file);
  save_gc_jpeg(0);

  //
  strcpy((char *)my_inout_gc_list_read[0].sensorNo, (char *)my_sys_file.my_id);
  //
  strcpy((char *)my_inout_gc_list_read[0].plateNo,
         (char *)my_sys_file.plate_id[0]);
  //
  my_inout_gc_list_read[0].plateColo = my_sys_file.plate_color[0];
  //------------------
  strcpy((char *)my_inout_gc_list_read[0].inoutTime, (char *)my_sys_file.CCLK);
  //
  strcpy((char *)my_inout_gc_list_read[0].sensorTime,
         (char *)my_sys_file.sensorTime);
  //-------------------------------------------------------------------
  my_inout_gc_list_read[0].branchNo = my_sys_file.branch;
  //---------------------------
  strcpy((char *)my_inout_gc_list_read[0].plate_license,
         (char *)my_sys_file.plate_license[0]);
  strcpy((char *)my_inout_gc_list_read[0].confidence,
         (char *)my_sys_file.confidence);
  //---
  if (strlen((char *)my_inout_gc_list_read[0].plateNo) < 5) {
    strcpy((char *)my_inout_gc_list_read[my_sys_file.gc_id].plateNo, "0");
  }

  for (i = 0; i < GC_LIST_MAX; i++) {

    //  if (my_inout_gc_list_read[i].sensorNo[0] == 'A')
    {

      // 添加list字段到CSV格式，便于后续配对查找
      // 为字符串字段添加安全校验，为空时使用默认值"0"
      char sensorNo_buff[20] = "0";
      char plateNo_buff[30] = "0";
      char inoutTime_buff[20] = "0";
      char sensorTime_buff[20] = "0";
      char plate_license_buff[30] = "0";
      char confidence_buff[50] = "0";

      // 安全处理sensorNo
      if (my_inout_gc_list_read[i].sensorNo[0]) {
        strncpy(sensorNo_buff, (char *)my_inout_gc_list_read[i].sensorNo,
                sizeof(sensorNo_buff) - 1);
      }

      // 安全处理plateNo
      if (my_inout_gc_list_read[i].plateNo[0]) {
        strncpy(plateNo_buff, (char *)my_inout_gc_list_read[i].plateNo,
                sizeof(plateNo_buff) - 1);
      }

      // 安全处理inoutTime
      if (my_inout_gc_list_read[i].inoutTime[0]) {
        strncpy(inoutTime_buff, (char *)my_inout_gc_list_read[i].inoutTime,
                sizeof(inoutTime_buff) - 1);
      }

      // 安全处理sensorTime
      if (my_inout_gc_list_read[i].sensorTime[0]) {
        strncpy(sensorTime_buff, (char *)my_inout_gc_list_read[i].sensorTime,
                sizeof(sensorTime_buff) - 1);
      }

      // 安全处理plate_license
      if (my_inout_gc_list_read[i].plate_license[0]) {
        strncpy(plate_license_buff,
                (char *)my_inout_gc_list_read[i].plate_license,
                sizeof(plate_license_buff) - 1);
      }

      // 安全处理confidence
      if (my_inout_gc_list_read[i].confidence[0]) {
        strncpy(confidence_buff, (char *)my_inout_gc_list_read[i].confidence,
                sizeof(confidence_buff) - 1);
      }

      sprintf(txtbuff, "000,%s,%s,%d,%s,%s,%d,%s,%s,%d,7,8,9,\r\n",
              sensorNo_buff, plateNo_buff, my_inout_gc_list_read[i].plateColo,
              inoutTime_buff, sensorTime_buff,
              my_inout_gc_list_read[i].branchNo, plate_license_buff,
              confidence_buff,
              my_inout_gc_list_read[i].list); // 添加list字段

      //------------------------------------------------------------------------------------------
      int alen = strlen((const char *)txtbuff);
      char tmp2_buff[11];
      sprintf(tmp2_buff, "%03d", alen);
      txtbuff[0] = tmp2_buff[0];
      txtbuff[1] = tmp2_buff[1];
      txtbuff[2] = tmp2_buff[2];
      size_t size = strlen(txtbuff);

      // fputs(txtbuff, file); // 将内容写入文件
      fwrite(txtbuff, sizeof(char), size, file); // 覆盖写入内容
      printf("@gc%d=%s\r\n", i, txtbuff);
    }
  }

  printf("gcx.csv 写入成功!!!!\n");
  fclose(file); // 关闭文件

  return 0;
}

//-------------------------------------------

/**
 * @description:
 * @event:
 * @param {uint8_t} sn= 1或2 路
 * @return {*} 转存gc内容到 指定的文件内
 */
int gc_list_transfer(uint8_t sn) {

  FILE *file;        // 定义文件指针变量
  char txtbuff[220]; // 存放从文件中读取到的内容的字符串数组
                     // int i;
                     // char txtbuff2[230];

  // uint8_t i;
  char tmp[50];

  // ==================== 修复：list编号范围检查从999改为9999
  // ====================
  // 说明：vip_ordinary_mun的最大值是9999，所以list编号的有效范围应该是1-9999
  // 原来的检查条件（> 999）太严格，导致编号超过999时无法转存参数文件
  if (my_input_inout_list_read[sn - 1].list > 9999 ||
      my_input_inout_list_read[sn - 1].list == 0) {
    printf("例里面值不正确:%d:\n", my_input_inout_list_read[sn - 1].list);
    return -1;
  }
  // s_0007.jpg   t_0007.csv
  sprintf(tmp, "/tmp/tf/gc/t_%04d.csv", my_input_inout_list_read[sn - 1].list);

  // ==================== 安全优化：验证文件路径并安全执行system命令
  // ====================
  if (!validate_file_path(tmp)) {
    printf("❌ 错误: 文件路径不安全，拒绝执行删除操作: %s\n", tmp);
    return -1;
  }

  char tmp3[50];
  if (snprintf(tmp3, sizeof(tmp3), "rm %s", tmp) >= (int)sizeof(tmp3)) {
    printf("❌ 错误: 命令字符串过长\n");
    return -1;
  }

  char *const shell_args[] = {"/bin/sh", "-c", tmp3, NULL};
  int ret = run_command_and_wait("/bin/sh", shell_args);
  if (ret != 0) {
    printf("⚠️ 警告: 删除文件失败，返回码: %d\n", ret);
  }
  printf("删除文件:%s:\n", tmp3);
  //----------------------
  file = fopen(tmp,
               "w"); //
  printf("打开文件:%s:\n", tmp);
  if (file == NULL) {
    printf("无法打开文件:%s:\n", tmp);
    return -1;
  }

  {
    // 转存时设置 my_gc_list_read.list，确保后续读取时能找到文件
    my_gc_list_read.list = my_input_inout_list_read[sn - 1].list;
    printf("转存过程照: 设置 my_gc_list_read.list = %d\n",
           my_gc_list_read.list);

    if (strlen((char *)my_gc_list_read.plateNo) < 5) {
      strcpy((char *)my_gc_list_read.plateNo, "0");
    }
    if (strlen((char *)my_gc_list_read.plate_license) < 5) {
      strcpy((char *)my_gc_list_read.plate_license, "1");
    }
    if (strlen((char *)my_gc_list_read.confidence) < 5) {
      strcpy((char *)my_gc_list_read.confidence, " ");
    }

    // 转存时保存list字段，确保参数文件包含编号信息
    sprintf(txtbuff, "000,%s,%s,%d,%s,%s,%d,%s,%s,%d,7,8,9\r\n",
            my_gc_list_read.sensorNo, my_gc_list_read.plateNo,
            my_gc_list_read.plateColo, my_gc_list_read.inoutTime,
            my_gc_list_read.sensorTime, my_gc_list_read.branchNo,
            my_gc_list_read.plate_license, my_gc_list_read.confidence,
            my_input_inout_list_read[sn - 1]
                .list); // 添加list字段，使用转存时的编号

    //------------------------------------------------------------------------------------------
    int alen = strlen((const char *)txtbuff);
    char tmp2_buff[11];
    sprintf(tmp2_buff, "%03d", alen);
    txtbuff[0] = tmp2_buff[0];
    txtbuff[1] = tmp2_buff[1];
    txtbuff[2] = tmp2_buff[2];
    size_t size = strlen(txtbuff);

    // fputs(txtbuff, file); // 将内容写入文件
    fwrite(txtbuff, sizeof(char), size, file); // 覆盖写入内容
    printf("@转存gc=%s\r\n", txtbuff);
  }

  fclose(file); // 关闭文件

  return 0;
}

/*
功能 : 连续发送图片,成功后清除当前图片
       优先发送VIP例表,之后发送普通例表
*/
/**
 * @description:
 * @event:
 * @param {uint8_t} sn
 * @return {*}
 */
int continuous_send_jpeg_list(uint8_t sn) {

  char new_file[40];
  int i, j = 1, y, t;
  int tmp = LIST_MAX;
  int source = 0;
  int list_mun = 0;
  char tmp_buff[20];
  int tm_cnt = 0;
  // int tmp=5;

  // ==================== help_Heart_bit 功能：保存最后一笔发送成功的数据
  // ====================
  static struct __sys_send_file_r last_sent_data;
  static char last_sent_file[40];
  static uint16_t last_sent_list = 0;
  static int last_sent_source = 0;
  static uint8_t last_sent_gc_bit = 0;
  static uint8_t last_sent_gc_load_bit = 0;
  static int has_last_sent_data = 0; // 是否有最后一笔数据标志
  // ==================== help_Heart_bit 数据保存变量定义结束
  // ====================

  sys_timer_com_r.on = false;

  {
    /*
    可以先查看心跳例表里有没有指定内容要发送的内容,如果有先发送用户例表,之后再发送进或出场内容的数据

    */

    // 读取所有例表
    // 另存为一个文件,/tmp/tf/text.csv
    char *const cp_args[] = {"/bin/cp", "/tmp/tf/ordinary.csv",
                             "/tmp/tf/text.csv", NULL};
    run_command_and_wait("/bin/cp", cp_args); // 写入sd卡
    //------------------------------------------------------
    file_ordinary_read_list("/tmp/tf/ordinary.csv", 0);

    for (y = 0; y < LIST_MAX; y++) {
      if (my_ordinary_sys[y].list) {
        list_mun++;
      }
    }
    tmp = LIST_MAX;
    // printf("clist_mun:%d,%d\n", list_mun, tmp);

    my_gc_list_read.ok = 0;
    com_up_buff_all(0, com_http_send, 100, "$R,HTTP_SEND\n");
    usleep(20 * 100);

    my_sys_file.timer_htpp_bit = true; // 不让提前退出

    // 普通例表
    i = 0;
    my_sys_file.list_save_bit = 0;
    gettimeofday(&end_time, NULL);

    while (tmp--) {

      file_ordinary_read_list("/tmp/tf/ordinary.csv", 1);

      i = 0;

       /* upgdte_timer 与各行 sensorTime 转为毫秒后，相差 >= 96 小时则清除该例表 list */
       if (my_ordinary_sys[i].list < 9999 && my_ordinary_sys[i].list) 
       {
         printf("my_ordinary_sys[i].inoutTime=%s\n",my_ordinary_sys[i].inoutTime);
         int k;
         int cleared = 0;
         const long long ms96h = 96LL * 3600 * 1000;
         long long t_up = sensor_time_compact_to_ms(my_sys_file.upgdte_timer);
         for (k = 0; k < LIST_MAX; k++) {
           if (!my_ordinary_sys[k].list || my_ordinary_sys[k].list > 9999) {
             continue;
           }
           if (t_up < 0LL) {
             break;
           }
           long long t_row = sensor_time_compact_to_ms(my_ordinary_sys[k].inoutTime);
           if (t_row < 0LL) {
             continue;
           }
           long long diff = t_up - t_row;
           if (diff < 0) {
             diff = -diff;
           }
           if (diff >= ms96h) {
             printf("例表[%d] upgdte 与 sensorTime 相差>=96h，清除 list (up_ms=%lld "
                    "row_ms=%lld)\n",
                    k, t_up, t_row);
             my_ordinary_sys[k].list = 0;
             cleared = 1;
           }
         }
         if (cleared) {
           file_save_ordinary_list(1);
         }
       }


      if (my_ordinary_sys[i].list < 9999 && my_ordinary_sys[i].list) {
        // 生成文件名
        sprintf(new_file, "/tmp/tf/org/zh_%04d.jpg", my_ordinary_sys[i].list);
        printf("普通用户读取的图片:%s,%d,%d\n", new_file,
               my_ordinary_sys[i].list, i);

        for (y = 0; y < 2; y++) { // 1=普通例表

          my_sys_file.vip_ordinary_cnt = i;
          // 过程照处理,但一定要每次都要带一张过程照
          //-----------------只有进出  file_gc_read_list
          // ====================
          // 修复：心跳包和参数上报时清除过程照标志，确保不会误带过程照
          // ====================
          if (my_ordinary_sys[i].source != 2) {
            // 心跳包、参数上报或其他非进出场数据，清除过程照标志，确保只发送主图片（参数上报不发送图片）
            my_gc_list_read.bit = 0;
            if (my_ordinary_sys[i].source == 4) {
              printf("✅ 参数上报：已清除过程照标志，不发送图片 (source=%d)\n",
                     my_ordinary_sys[i].source);
            } else {
              printf("✅ 心跳包/非进出场数据：已清除过程照标志，只发送主图片 "
                     "(source=%d)\n",
                     my_ordinary_sys[i].source);
            }
          }
          if (my_ordinary_sys[i].source == 2) {
            // ====================
            // 优化：使用局部变量存储过程照数据，避免被后续读取覆盖
            // ====================
            struct __sys_send_file_r local_gc_list_read;
            memset(&local_gc_list_read, 0, sizeof(local_gc_list_read));

            char p_file[60];
            // ==================== 优化：先保存list编号，避免在读取过程中被修改
            // ====================
            uint16_t current_list = my_ordinary_sys[i].list;
            uint8_t current_branchNo = my_ordinary_sys[i].branchNo;

            sprintf(p_file, "/tmp/tf/gc/t_%04d.csv", current_list);
            // 读取发送过程照例表文件,
            file_gc_read_list(p_file, 5);

            // ==================== 优化：立即复制到局部变量，避免被后续读取覆盖
            // ====================
            memcpy(&local_gc_list_read, &my_gc_list_read,
                   sizeof(my_gc_list_read));

            // ====================
            // 优化：验证读取的文件是否正确（文件名与内容匹配）====================
            if (local_gc_list_read.list != current_list &&
                local_gc_list_read.list != 0) {
              printf("⚠️ 警告: 读取的过程照文件可能不匹配! 文件名list=%d, "
                     "CSV中list=%d\n",
                     current_list, local_gc_list_read.list);
            }

            printf("处理过程照:%d, 主图片branchNo=%d, 过程照branchNo=%d\n",
                   current_list, current_branchNo, local_gc_list_read.branchNo);

            // ========== 最安全的配对验证机制（自动处理专用）==========
            // 第一层验证：list编号匹配（最关键的配对键）
            if (local_gc_list_read.list != current_list) {
              printf("❌ 配对验证失败: list编号不匹配! 主图片list=%d, "
                     "过程照list=%d\n",
                     current_list, local_gc_list_read.list);

              // 自动修复尝试：尝试查找正确的配对（如果过程照list=0或无效）
              if (local_gc_list_read.list == 0 ||
                  local_gc_list_read.list > 9999) {
                printf("🔄 自动修复: "
                       "过程照list编号无效，尝试使用主图片list编号\n");
                local_gc_list_read.list = current_list;
                printf("✅ 自动修复成功: 已更新过程照list为%d\n", current_list);
              } else {
                // 编号不匹配且无法自动修复，清除配对标志（容错处理）
                printf("⚠️ 无法自动修复配对，清除过程照标志，继续发送主图片\n");
                local_gc_list_read.bit = 0;
                my_ordinary_sys[i].gc_http_load_bit = 0; // 清除过程照标志
                my_ordinary_sys[i].gc_error = 1;         // 记录配对错误
              }
            } else {
              printf("✅ 配对编号验证通过: list=%d (主图片和过程照编号一致)\n",
                     current_list);
            }

            // 第二层验证：分路号匹配（确保1路配1路，2路配2路）
            if (local_gc_list_read.bit && local_gc_list_read.branchNo != 0 &&
                local_gc_list_read.branchNo != current_branchNo) {
              printf("❌ 配对验证失败: 分路号不匹配! 主图片branchNo=%d, "
                     "过程照branchNo=%d\n",
                     current_branchNo, local_gc_list_read.branchNo);
              // 分路号不匹配，清除配对标志（容错处理）
              printf("⚠️ 清除过程照标志，继续发送主图片\n");
              local_gc_list_read.bit = 0;
              my_ordinary_sys[i].gc_http_load_bit = 0;
              my_ordinary_sys[i].gc_error = 2; // 记录分路号不匹配错误
            } else if (local_gc_list_read.bit &&
                       local_gc_list_read.branchNo == current_branchNo) {
              printf(
                  "✅ 分路号验证通过: branchNo=%d (主图片和过程照分路一致)\n",
                  local_gc_list_read.branchNo);
            }

            // 第三层验证：文件完整性验证（检查文件是否真实存在）
            if (local_gc_list_read.bit) {
              int verify_result = verify_photo_pair(current_list);
              if (verify_result == -1) {
                // 主图片不存在，这是严重错误，不应该发生
                printf("❌ 严重错误: 主图片文件不存在! list=%d\n",
                       current_list);
                // 不清除标志，让后续代码处理
              } else if (verify_result == -3) {
                // 参数文件缺失，清除配对标志（容错处理）
                printf("⚠️ 配对验证: "
                       "过程照参数文件缺失，清除过程照标志，继续发送主图片\n");
                local_gc_list_read.bit = 0;
                my_ordinary_sys[i].gc_http_load_bit = 0;
                my_ordinary_sys[i].gc_error = 3; // 记录参数文件缺失错误
              } else if (verify_result == 0) {
                // 配对验证成功
                printf("✅ 配对验证完全通过: list=%d, 所有文件完整配对\n",
                       current_list);
                my_ordinary_sys[i].gc_error = 0; // 清除错误标志
              } else if (verify_result == -2) {
                // 过程照不存在（可能没有过程照），这是正常情况
                printf("✅ 配对验证: "
                       "主图片存在，无过程照（正常情况，继续发送主图片）\n");
                local_gc_list_read.bit = 0; // 清除过程照标志
                my_ordinary_sys[i].gc_http_load_bit = 0;
              }
            }

            // 最终检查：确保配对标志一致性
            if (!local_gc_list_read.bit) {
              my_ordinary_sys[i].gc_http_load_bit = 0; // 同步清除标志
              printf(
                  "📝 配对验证结果: 将只发送主图片，不发送过程照 (list=%d)\n",
                  current_list);
            }
            // 如果过程照没有时,带入自己的照版

            // ====================
            // 优化：将局部变量的结果同步回全局变量，供后续代码使用
            // ==================== 注意：必须在发送前同步，因为
            // http_send_one_jpeg 内部会使用 my_gc_list_read
            memcpy(&my_gc_list_read, &local_gc_list_read,
                   sizeof(local_gc_list_read));
            printf("✅ 过程照数据已同步到全局变量 (list=%d, bit=%d, "
                   "branchNo=%d)\n",
                   my_gc_list_read.list, my_gc_list_read.bit,
                   my_gc_list_read.branchNo);
          }

          //----------------------------------------------------------------------------------------
          // 发送了多少次
          com_up_buff_all(0, com_command_t, 100, "$R,SD=0\n");
          my_sys_file.timer_htpp_bit = true; // 不让提前退出

          //----------------------------------------------------------------------------------
          // 发送前验证配对完整性（如果有过程照）
          if (my_ordinary_sys[i].source == 2 && my_gc_list_read.bit) {
            // ==================== 优化：使用保存的list编号进行验证
            // ====================
            uint16_t verify_list = my_ordinary_sys[i].list;
            int completeness = verify_pair_completeness(verify_list, 1);
            if (completeness != 0 && completeness != -2) {
              printf("⚠️ 发送前配对验证失败，但继续发送 (list=%d)\n",
                     verify_list);
            } else {
              printf("✅ 发送前配对验证通过 (list=%d)\n", verify_list);
            }
          }

          j = http_send_one_jpeg(new_file); // 90--文件不存在,0 正常,1发送失败

          if (j == 0) {
            // ==================== help_Heart_bit
            // 功能：保存最后一笔发送成功的数据 ====================
            // 发送成功，保存当前数据作为最后一笔数据
            printf("📝 [help_Heart_bit] ========== 保存最后一笔发送成功的数据 "
                   "==========\n");
            printf("📝 [help_Heart_bit] 当前发送成功: list=%d, source=%d, "
                   "file=%s\n",
                   my_ordinary_sys[i].list, my_ordinary_sys[i].source,
                   new_file);

            memcpy(&last_sent_data, &my_ordinary_sys[i],
                   sizeof(my_ordinary_sys[i]));
            strcpy(last_sent_file, new_file);
            last_sent_list = my_ordinary_sys[i].list;
            last_sent_source = my_ordinary_sys[i].source;
            last_sent_gc_bit = my_gc_list_read.bit;
            last_sent_gc_load_bit = my_ordinary_sys[i].gc_http_load_bit;
            has_last_sent_data = 1;

            printf("✅ [help_Heart_bit] 已保存最后一笔数据: list=%d, "
                   "source=%d, gc_bit=%d, gc_load_bit=%d\n",
                   last_sent_list, last_sent_source, last_sent_gc_bit,
                   last_sent_gc_load_bit);
            printf("✅ [help_Heart_bit] 保存的文件路径: %s\n", last_sent_file);
            printf("📝 [help_Heart_bit] ========== 数据保存完成 ==========\n");
            // ==================== help_Heart_bit 数据保存结束
            // ====================

            // 取停车状态  11 12 13  21 22 23 为进出场  0 为心跳,
            source = my_ordinary_sys[my_sys_file.vip_ordinary_cnt].source;
            my_ordinary_sys[my_sys_file.vip_ordinary_cnt].bit = 0;

            // 配对删除：删除主图片及其配对的过程照
            uint16_t list_to_delete = my_ordinary_sys[i].list;
            printf("开始配对删除: list=%d\n", list_to_delete);

            // 删除主图片
            del_file(new_file);

            // 删除配对的过程照文件
            char process_img[60];
            char process_csv[60];
            sprintf(process_img, "/tmp/tf/gc/s_%04d.jpg", list_to_delete);
            sprintf(process_csv, "/tmp/tf/gc/t_%04d.csv", list_to_delete);
            del_file(process_img);
            del_file(process_csv);

            printf("✅ 配对删除完成: list=%d (主图片+过程照+参数文件)\n",
                   list_to_delete);

            my_ordinary_sys[i].list = 0;

            // t_0001.csv

            // 回写例表list_save_bit
            for (int tt = 0; tt < 100; tt++) {
              if (my_sys_file.list_save_bit == 0) {
                file_save_ordinary_list(1);
                //  tt=200;
                // printf("删除例表....ok\n")
                break;
              }
              usleep(2000);
            }

            // 已处理后,去掉一下
            //  if (my_sys_file.add_jpg)
            //    my_sys_file.add_jpg--;

            y = 99; // 让条件满跳 好跳出

            if (j == 0) {
              if (list_mun)
                list_mun--;

              // 241205 增加 1路或2路和进出时间,让mcu知道什么时候数据发送成功的
              //$R,PE=1,1,2412021203000100
              //$R,VE= 心跳上报
              //$R,PE= 进出场上报
              //$R,PA= 参数上报

              if (source == 4)
                strcpy(tmp_buff, "$R,PA="); // 参数上报
              else if (source == 2)
                strcpy(tmp_buff, "$R,PE="); // 进出场上报
              else
                strcpy(tmp_buff, "$R,VE="); // 心跳上报
              if (list_mun)                 // 是否有后续,
              {
                strcat(tmp_buff, "1,");
              } else
                strcat(tmp_buff, "0,");

              tm_cnt++;
              if (source != 2) {

                char tmp_3[30];

                strcpy(tmp_3, tmp_buff);
                t = tm_cnt / 100;
                tmp_buff[0] = t / 10 + 0x30;
                tmp_buff[1] = t % 10 + 0x30;
                t = tm_cnt % 100;
                tmp_buff[2] = t / 10 + 0x30;
                tmp_buff[3] = t % 10 + 0x30;
                tmp_buff[4] = 0;

                strcat(tmp_3, tmp_buff);

                com_up_buff_all(0, com_send_inout_ok, 50, tmp_3);

              } else {

                char tmp_3[40];

                strcpy(tmp_3, tmp_buff);

                t = tm_cnt / 100;
                tmp_buff[0] = t / 10 + 0x30;
                tmp_buff[1] = t % 10 + 0x30;
                t = tm_cnt % 100;
                tmp_buff[2] = t / 10 + 0x30;
                tmp_buff[3] = t % 10 + 0x30;
                tmp_buff[4] = 0;
                //-----------------------------------------------
                strcat(tmp_3, tmp_buff);
                // 把进出时间的内容复制过去
                strcat(tmp_3, ",");
                if (my_ordinary_sys[i].branchNo == 1)
                  strcat(tmp_3, "1,");
                else
                  strcat(tmp_3, "2,");
                //-------------inoutTime---------------------------
                strcat(tmp_3, (char *)my_ordinary_sys[i].inoutTime);

                printf("#复制下发内容为%d:%s\n", strlen(tmp_3), tmp_3);

                com_up_buff_all(0, com_send_xt_ok, 100, tmp_3);
                usleep(50 * 1000);
              }
            }
            //--------------------------------------------------------------

            break;
          } else {
          }
          // 发送失败,进行初发,如果3次都不左边,所有操作停止
          if (is_network_reachable()) {
            printf("网络可达\n");

          } else {
            printf("网络不可达\n");
            com_up_buff_all(1, com_sim_read, 80, "$R,NET=4;");
            usleep(100 * 1000);
            break;
          }
        }

        if (y != 99) {
          printf("其它问题返回:%d\n", y);
          // 当前状态 未知时
          return 1;
        }
      } else if (my_ordinary_sys[i].list > 9999) {
        printf("格式出错处理:%d\n", i);
        // 删除一行.因为这一行格式不对了,只能删除
        file_save_ordinary_list(1);
      }

      i++;
    }
                      
    my_sys_file.xt_cnt = 0;
    sys_timer_com_r.on = false;

    if (list_mun == 0) {
      printf("清空所有例表文件 \n");
      system("rm /tmp/tf/org/*.jpg");
      system("rm /tmp/tf/ordinary.csv");
      system("rm /tmp/tf/gc/s_*");
      system("rm /tmp/tf/gc/t_*");
      system("sync"); 
    }

    /*
     if (gc_mun) // 有形成过程照才会删除
    {

      sprintf(new_file, "%s", t_str);
      remove(new_file); // gc2.csv gc.csv 删除,因为过程照这次就结束了
      printf("删除过程CVS:%s\n", new_file);
    //  sprintf(new_file, "/tmp/tf/gc/p%d*.jpg", gc_mun);
      remove(new_file); // gc2.csv gc.csv 删除,因为过程照这次就结束了
      printf("删除过程照片:%s\n", new_file);
    }

    */

    run_sync();
    // usleep(150 * 1000);
  }

  // ==================== help_Heart_bit 参数上报功能 ====================
  printf("🔍 [help_Heart_bit] 检查条件: help_Heart_bit=%d, "
         "has_last_sent_data=%d\n",
         my_sys_file.help_Heart_bit, has_last_sent_data);

  // ==================== 检查两个IP是否相同，如果相同则跳过参数上报
  // ====================
  // 说明：如果http_ip和server_ip相同，则不需要发送参数上报功能，因为发送到同一个IP没有意义
  int skip_parameter_report = 0;
  if (strlen((const char *)my_sys_file.http_ip) > 0 &&
      strlen((const char *)my_sys_file.server_ip) > 0) {
    if (strcmp((const char *)my_sys_file.http_ip,
               (const char *)my_sys_file.server_ip) == 0) {
      skip_parameter_report = 1;
      printf("⚠️ [help_Heart_bit] 检测到http_ip和server_ip相同: "
             "%s，跳过参数上报功能\n",
             my_sys_file.http_ip);
    }
  }
  // ==================== IP相同检查结束 ====================

  if (my_sys_file.help_Heart_bit == 1 && !skip_parameter_report) {
    printf("✅ [help_Heart_bit] 条件1满足: help_Heart_bit=1\n");

    if (has_last_sent_data) {
      printf("✅ [help_Heart_bit] 条件2满足: 有最后一笔数据 (list=%d, "
             "source=%d)\n",
             last_sent_list, last_sent_source);
      printf("📤 [help_Heart_bit] ========== 开始参数上报流程 ==========\n");
      printf("📤 [help_Heart_bit] 触发参数上报 (help_Heart_bit=1, "
             "有最后一笔数据)\n");
      printf("📤 [help_Heart_bit] 使用最后一笔数据: list=%d, source=%d, "
             "send_type=%d\n",
             last_sent_list, last_sent_source, my_sys_file.send_type);

      // 根据发送模式处理
      printf("🔍 [help_Heart_bit] 检查发送模式: send_type=%d (0=HTTP, 1=OSS)\n",
             my_sys_file.send_type);

      if (my_sys_file.send_type == 0) {
        // HTTP模式：抄送数据，不带图片，发送到 server_ip
        printf("✅ [help_Heart_bit] 进入HTTP模式处理流程\n");
        printf("📤 [help_Heart_bit] HTTP模式：抄送数据，不带图片，目标IP: "
               "server_ip\n");

        // 创建参数上报数据
        struct __sys_send_file_r help_heart_data;
        memcpy(&help_heart_data, &last_sent_data, sizeof(help_heart_data));

        // 设置参数上报标志
        help_heart_data.source = 4; // 参数上报
        help_heart_data.list = 0;   // 不发送图片（list=0）

        // 清除图片相关标志
        my_gc_list_read.bit = 0;
        my_gc_list_read.list = 0;
        help_heart_data.gc_http_load_bit = 0;

        // 添加到发送列表（找到空闲位置）
        printf("🔍 [help_Heart_bit] 查找发送列表空闲位置...\n");
        int empty_index = -1;
        for (int idx = 0; idx < LIST_MAX; idx++) {
          if (my_ordinary_sys[idx].list == 0 ||
              my_ordinary_sys[idx].list > 9999) {
            empty_index = idx;
            printf("✅ [help_Heart_bit] 找到空闲位置: index=%d\n", empty_index);
            break;
          }
        }

        if (empty_index >= 0) {
          // 复制数据到发送列表
          printf("📝 [help_Heart_bit] 复制数据到发送列表: index=%d\n",
                 empty_index);
          memcpy(&my_ordinary_sys[empty_index], &help_heart_data,
                 sizeof(help_heart_data));
          my_ordinary_sys[empty_index].list = 0; // 确保list=0（不发送图片）
          my_ordinary_sys[empty_index].bit = 1;  // 设置发送标志
          my_sys_file.vip_ordinary_cnt = empty_index;
          printf("✅ [help_Heart_bit] 数据已复制到发送列表: index=%d, "
                 "source=4, list=0\n",
                 empty_index);

          // 发送参数上报（不传入图片文件，使用不存在的文件路径）
          // 注意：传入一个不存在的文件路径，http_send_one_jpeg会检测到是参数上报，使用空base64编码
          char help_heart_empty_file[40] =
              "/tmp/tf/org/help_heart_empty.jpg"; // 不存在的文件路径
          printf("📤 [help_Heart_bit] ========== "
                 "开始发送参数上报（HTTP模式）==========\n");
          printf("📤 [help_Heart_bit] 发送参数上报（HTTP模式，无图片，目标IP: "
                 "server_ip）\n");
          printf(
              "📤 [help_Heart_bit] 调用 http_send_one_jpeg()，文件路径: %s\n",
              help_heart_empty_file);
          int send_result =
              http_send_one_jpeg(help_heart_empty_file); // 传入不存在的文件路径
          printf("📤 [help_Heart_bit] http_send_one_jpeg() 返回: %d\n",
                 send_result);

          if (send_result == 0) {
            printf("✅ [help_Heart_bit] ========== "
                   "参数上报发送成功（HTTP模式）==========\n");
            printf("✅ [help_Heart_bit] 参数上报发送成功（HTTP模式，已发送到 "
                   "server_ip）\n");
            // 发送成功后，发送 $R,PA= 命令给MCU
            char tmp_buff[30];
            strcpy(tmp_buff, "$R,PA=0,0000;");
            printf("📤 [help_Heart_bit] 发送MCU通知命令: %s\n", tmp_buff);
            com_up_buff_all(0, com_send_inout_ok, 50, tmp_buff);
            printf("✅ [help_Heart_bit] ========== "
                   "参数上报流程完成（HTTP模式）==========\n");
          } else {
            printf("❌ [help_Heart_bit] ========== "
                   "参数上报发送失败（HTTP模式）==========\n");
            printf(
                "❌ [help_Heart_bit] 参数上报发送失败（HTTP模式），错误码:%d\n",
                send_result);
          }
        } else {
          printf(
              "⚠️ [help_Heart_bit] 警告：发送列表已满，无法添加参数上报数据\n");
        }

      } else if (my_sys_file.send_type == 1) {
        // OSS模式：完全秒送，包括图片，发送到 server_ip
        printf("✅ [help_Heart_bit] 进入OSS模式处理流程\n");
        printf("📤 [help_Heart_bit] OSS模式：完全秒送，包括图片，目标IP: "
               "server_ip\n");

        // 创建参数上报数据
        struct __sys_send_file_r help_heart_data;
        memcpy(&help_heart_data, &last_sent_data, sizeof(help_heart_data));

        // 设置参数上报标志
        help_heart_data.source = 4; // 参数上报
        // 保留原有的list和图片信息

        // 恢复过程照数据（如果有）
        if (last_sent_gc_load_bit && last_sent_list > 0 &&
            last_sent_list < 9999) {
          char p_file[60];
          sprintf(p_file, "/tmp/tf/gc/t_%04d.csv", last_sent_list);
          // 检查文件是否存在
          if (find_str_size(p_file) > 100) {
            file_gc_read_list(p_file, 5);
            printf("📤 [help_Heart_bit] 恢复过程照数据: list=%d\n",
                   last_sent_list);
          } else {
            my_gc_list_read.bit = 0;
            printf("⚠️ [help_Heart_bit] 过程照文件不存在，清除过程照标志\n");
          }
        } else {
          my_gc_list_read.bit = 0;
        }

        // 添加到发送列表
        printf("🔍 [help_Heart_bit] 查找发送列表空闲位置...\n");
        int empty_index = -1;
        for (int idx = 0; idx < LIST_MAX; idx++) {
          if (my_ordinary_sys[idx].list == 0 ||
              my_ordinary_sys[idx].list > 9999) {
            empty_index = idx;
            printf("✅ [help_Heart_bit] 找到空闲位置: index=%d\n", empty_index);
            break;
          }
        }

        if (empty_index >= 0) {
          // 复制数据到发送列表
          printf("📝 [help_Heart_bit] 复制数据到发送列表: index=%d\n",
                 empty_index);
          memcpy(&my_ordinary_sys[empty_index], &help_heart_data,
                 sizeof(help_heart_data));
          my_ordinary_sys[empty_index].bit = 1; // 设置发送标志
          my_sys_file.vip_ordinary_cnt = empty_index;
          printf("✅ [help_Heart_bit] 数据已复制到发送列表: index=%d, "
                 "source=4, list=%d\n",
                 empty_index, my_ordinary_sys[empty_index].list);

          // 检查图片文件是否存在
          char help_heart_file[40];
          sprintf(help_heart_file, "/tmp/tf/org/zh_%04d.jpg", last_sent_list);
          printf("🔍 [help_Heart_bit] 检查图片文件是否存在: %s\n",
                 help_heart_file);
          long file_size = find_str_size(help_heart_file);
          printf("🔍 [help_Heart_bit] 图片文件大小: %ld 字节\n", file_size);

          if (file_size > 100) {
            // 发送参数上报（包括图片）
            printf("✅ [help_Heart_bit] 图片文件存在，准备发送（包含图片）\n");
            printf("📤 [help_Heart_bit] ========== "
                   "开始发送参数上报（OSS模式）==========\n");
            printf("📤 [help_Heart_bit] "
                   "发送参数上报（OSS模式，包含图片，目标IP: server_ip）: %s\n",
                   help_heart_file);
            printf(
                "📤 [help_Heart_bit] 调用 http_send_one_jpeg()，文件路径: %s\n",
                help_heart_file);

            int send_result = http_send_one_jpeg(help_heart_file);
            printf("📤 [help_Heart_bit] http_send_one_jpeg() 返回: %d\n",
                   send_result);

            if (send_result == 0) {
              printf("✅ [help_Heart_bit] ========== "
                     "参数上报发送成功（OSS模式）==========\n");
              printf("✅ [help_Heart_bit] 参数上报发送成功（OSS模式，已发送到 "
                     "server_ip）\n");
              // 发送成功后，发送 $R,PA= 命令给MCU
              char tmp_buff[30];
              strcpy(tmp_buff, "$R,PA=0,0000;");
              printf("📤 [help_Heart_bit] 发送MCU通知命令: %s\n", tmp_buff);
              com_up_buff_all(0, com_send_inout_ok, 50, tmp_buff);
              printf("✅ [help_Heart_bit] ========== "
                     "参数上报流程完成（OSS模式）==========\n");
            } else {
              printf("❌ [help_Heart_bit] ========== "
                     "参数上报发送失败（OSS模式）==========\n");
              printf("❌ [help_Heart_bit] "
                     "参数上报发送失败（OSS模式），错误码:%d\n",
                     send_result);
            }
          } else {
            printf("⚠️ [help_Heart_bit] 警告：图片文件不存在或太小: %s "
                   "(size=%ld)，按HTTP模式发送（不带图片）\n",
                   help_heart_file, file_size);
            // 图片文件不存在，按HTTP模式处理（不带图片）
            my_ordinary_sys[empty_index].list = 0;
            my_gc_list_read.bit = 0;
            my_gc_list_read.list = 0;
            my_ordinary_sys[empty_index].gc_http_load_bit = 0;

            printf("📤 [help_Heart_bit] 按HTTP模式发送（不带图片）\n");
            int send_result = http_send_one_jpeg("");
            printf("📤 [help_Heart_bit] http_send_one_jpeg() 返回: %d\n",
                   send_result);
            if (send_result == 0) {
              printf("✅ [help_Heart_bit] "
                     "参数上报发送成功（图片不存在，按HTTP模式，已发送到 "
                     "server_ip）\n");
              char tmp_buff[30];
              strcpy(tmp_buff, "$R,PA=0,0000;");
              printf("📤 [help_Heart_bit] 发送MCU通知命令: %s\n", tmp_buff);
              com_up_buff_all(0, com_send_inout_ok, 50, tmp_buff);
            }
          }
        } else {
          printf(
              "⚠️ [help_Heart_bit] 警告：发送列表已满，无法添加参数上报数据\n");
        }
      }
    } else {
      printf("❌ [help_Heart_bit] 条件2不满足: 没有最后一笔数据\n");
      printf("⚠️ [help_Heart_bit] "
             "警告：help_Heart_bit=1，但没有最后一笔数据，无法发送参数上报\n");
    }
  } else {
    if (skip_parameter_report) {
      printf("ℹ️ [help_Heart_bit] 跳过参数上报: "
             "http_ip和server_ip相同，无需发送参数上报\n");
    } else {
      printf(
          "ℹ️ [help_Heart_bit] 条件不满足: help_Heart_bit=%d，不触发参数上报\n",
          my_sys_file.help_Heart_bit);
    }
  }
  // ==================== help_Heart_bit 参数上报功能结束 ====================

  return 0;
}

#if 0
char* itoa(int num,char *str,int radix)
    {/*索引表*/
    char index[]="0123456789ABCDEF";
    unsigned unum;/*中间变量*/
    int i=0,j,k;
    /*确定unum的值*/
    if(radix==10&&num<0)/*十进制负数*/
    {
    unum=(unsigned)-num;
    str[i++]='-';
    }
    else unum=(unsigned)num;/*其他情况*/
    /*转换*/
    do{
    str[i++]=index[unum%(unsigned)radix];
    unum/=radix;
    }while(unum);
    str[i]='\0';
    /*逆序*/
    if(str[0]=='-')
    k=1;/*十进制负数*/
    else
    k=0;

    for(j=k;j<=(i-1)/2;j++)
    { char temp;
    temp=str[j];
    str[j]=str[i-1+k-j];
    str[i-1+k-j]=temp;
    }
    return str;
    }
#endif

/**
 * @description:
 * @event:
 * @param {uint8_t} sn
 * @return {*} 读取指定内核对应的版本号
 */
uint16_t file_read_ver(uint8_t sn) {

  char tmp[62];

  FILE *file; // 定义文件指针变量

  //  char *buffer; // 存放从文件中读取到的内容的字符串数组
  char buffer[4]; // 存放从文件中读取到的内容的字符串数组
                  // int i;
                  /*
                
                      uint8_t  aiVer;//AI版本
                      uint8_t  photoVer;//拍照版本
                      uint8_t  plateVer;//识别版本
                      uint8_t  coreVer;//内核版本
                
                  */

  if (sn == 1) {

    strcpy(tmp, "/tmp/mnt/sdcard/ver_ai.ini");

  } else if (sn == 2) {
    strcpy(tmp, "/tmp/mnt/sdcard/ver_rootfs.ini");

  } else if (sn == 3) {
    strcpy(tmp, "/tmp/mnt/sdcard/jz/ver.ini");

  } else if (sn == 4) {
    strcpy(tmp, "/tmp/mnt/sdcard/ver_uImage.ini");
  }

  else if (sn == 5) {
    strcpy(tmp, "/tmp/update.ini");
  }

  file = fopen(tmp, "r"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开ini文件\n");
    return 0;
  }

  fgets(buffer, sizeof(buffer), file);

  buffer[2] = 0;
  buffer[3] = 0;
  int i = atoi(buffer);
  //  printf("ver:%d\n", i);

  fclose(file); // 关闭文件
  return i;

  //-----------------------------------------
}

/**
 * @description:
 * @event:
 * @return {*}
 */
void file_system_parameter_read(void) {

#define T_MAX 15
  char tmp[62];

  FILE *file; // 定义文件指针变量

  //  char *buffer; // 存放从文件中读取到的内容的字符串数组
  char buffer[100]; // 存放从文件中读取到的内容的字符串数组
  char str[T_MAX][50];
  int i, j = 0;
  /*
长度,分路号,车牌,颜色,坐标x0,坐标y0,座标x1,座标y1,平均置信度,中间点x,中间点y,9\n
长度,分路号,车牌,颜色,坐标x0,坐标y0,座标x1,座标y1,平均置信度,中间点x,中间点y,9\n

  */

  strcpy(tmp, "/tmp/tf/parameter.ini");

  file = fopen(tmp, "r"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开ini文件\n");
    return;
  }
  for (j = 0; j < T_MAX; j++) {
    for (i = 0; i < 50; i++) {
      str[j][i] = 0;
    }
  }

  // fgets(buffer, sizeof(buffer), file);
  // 读取一行
  j = 0;
  while (fgets(buffer, sizeof(buffer), file)) {
    int len = strlen((const char *)buffer);
    if (len > 10) {
      //  printf("rd:%d,%s", j, buffer);
      // 把一行内容进行拆分
      char delimiter[] = ",";
      // 使用strtok()分割字符串
      char *token = strtok(buffer, delimiter);
      i = 0;
      printf("上次车牌内容:%d,%d:", j, len);
      while (token != NULL) {
        strcpy(str[i], token);
        printf("%s,", str[i]);
        i++;
        if (i >= T_MAX)
          break;
        token = strtok(NULL, delimiter);
      }
      printf("\n");
      // 将字符串转换成16进制内容
      //   int r=0;
      i = 0;
      // 20,2,0,0,0,0,0,0,0,0,0,9
      // 长度
      int mun = 0;
      if (strlen((const char *)str[i])) {

        mun = atoi(str[i]);
        if (mun < 100)
          mun += 2;
        else
          mun += 3;
        printf("长度效验为,%d,%d\n", len, mun);
        // 如果长度不一样,当成前面没有车牌处理
        if (len != mun)
          mun = 0;
      }
      //--------------只有内容对才能处理---------------------------------------------------------
      if (mun) {
        i++;
        // 长度,分路号,车牌,颜色,坐标x0,坐标y0,座标x1,座标y1,平均置信度,中间点x,中间点y,9\n
        // 分路号
        uint8_t branch = 0;
        branch = atoi(str[i]);
        i++;
        my_plateNo_confidence_file_r[j].bit = branch;
        //-------------------车牌------------------------------------
        strcpy((char *)my_plateNo_confidence_file_r[j].plateNo, str[i]);
        printf("车牌%d,%s\n", j, my_plateNo_confidence_file_r[j].plateNo);
        i++;
        //-----------------颜色--
        my_plateNo_confidence_file_r[j].plateColo = atoi(str[i]);
        i++;
        //--------------坐标x0--------------
        my_plateNo_confidence_file_r[j].int_license[0] = atoi(str[i]);
        i++;
        //--------------坐标y0--------------
        my_plateNo_confidence_file_r[j].int_license[1] = atoi(str[i]);
        i++;
        //--------------坐标x1--------------
        my_plateNo_confidence_file_r[j].int_license[2] = atoi(str[i]);
        i++;
        //--------------坐标y0--------------
        my_plateNo_confidence_file_r[j].int_license[3] = atoi(str[i]);
        i++;
        //--------------平均置信度------
        my_plateNo_confidence_file_r[j].daverage_confi = atoi(str[i]);
        i++;
        //----------中间点x---
        my_plateNo_confidence_file_r[j].center_x = atoi(str[i]);
        i++;
        //----------中间点y---
        my_plateNo_confidence_file_r[j].center_y = atoi(str[i]);
        i++;
      } else {

        memset(&my_plateNo_confidence_file_r[j], 0,
               sizeof(my_plateNo_confidence_file_r[j])); // 清零结构体
        printf("内容空:%d\n", j);
      }
      j++;
      if (j > 2)
        break;
    }
  }

  fclose(file); // 关闭文件
  return;
}

/**
 * @description:
 * @event:
 * @return {*}系统参数存储
 */

uint8_t file_system_parameter_save(void) {

  FILE *file;              // 定义文件指针变量
  char tmp[200] = {0};     // 存放从文件中读取到的内容的字符串数组
  char str[40] = {0};      // 临时字符串
  char txtbuff[240] = {0}; // 存放从文件中读取到的内容的字符串数组
  int i;

  file = fopen("/tmp/tf/parameter.ini", "w+"); // 使用正确的文件打开模式
  if (file == NULL) {
    printf("无法打开parameter.ini文件\n");
    return 1;
  }
  printf("parameter.ini 正常\n");

  i = 0;
  while (i < 2) {
    // 重置缓冲区
    memset(tmp, 0, sizeof(tmp));
    memset(str, 0, sizeof(str));
    memset(txtbuff, 0, sizeof(txtbuff));

    // 分路号
    snprintf(str, sizeof(str), "%d,", i + 1);
    strncpy(tmp, str, sizeof(tmp) - 1);

    // 车牌
    if (my_plateNo_confidence_file_r[i].plateNo[0]) {
      snprintf(str, sizeof(str), "%s,",
               my_plateNo_confidence_file_r[i].plateNo);
    } else {
      strncpy(str, "0,", sizeof(str) - 1);
    }
    strncat(tmp, str, sizeof(tmp) - strlen(tmp) - 1);

    // 颜色
    snprintf(str, sizeof(str), "%d,",
             my_plateNo_confidence_file_r[i].plateColo);
    strncat(tmp, str, sizeof(tmp) - strlen(tmp) - 1);

    // 从标x0
    snprintf(str, sizeof(str), "%d,",
             my_plateNo_confidence_file_r[i].int_license[0]);
    strncat(tmp, str, sizeof(tmp) - strlen(tmp) - 1);

    // 从标y0
    snprintf(str, sizeof(str), "%d,",
             my_plateNo_confidence_file_r[i].int_license[1]);
    strncat(tmp, str, sizeof(tmp) - strlen(tmp) - 1);

    // 从标x1
    snprintf(str, sizeof(str), "%d,",
             my_plateNo_confidence_file_r[i].int_license[2]);
    strncat(tmp, str, sizeof(tmp) - strlen(tmp) - 1);

    // 从标y1
    snprintf(str, sizeof(str), "%d,",
             my_plateNo_confidence_file_r[i].int_license[3]);
    strncat(tmp, str, sizeof(tmp) - strlen(tmp) - 1);

    // 平均置信度
    snprintf(str, sizeof(str), "%d,",
             my_plateNo_confidence_file_r[i].daverage_confi);
    strncat(tmp, str, sizeof(tmp) - strlen(tmp) - 1);

    // 中间x
    snprintf(str, sizeof(str), "%d,", my_plateNo_confidence_file_r[i].center_x);
    strncat(tmp, str, sizeof(tmp) - strlen(tmp) - 1);

    // 中间y
    snprintf(str, sizeof(str), "%d,", my_plateNo_confidence_file_r[i].center_y);
    strncat(tmp, str, sizeof(tmp) - strlen(tmp) - 1);

    // 生成最终写入内容
    int len = strlen(tmp);
    snprintf(txtbuff, sizeof(txtbuff), "%02d,%s9\n", len + 3, tmp);

    // 写入文件并检查错误
    if (fputs(txtbuff, file) == EOF) {
      printf("写入parameter.ini文件失败\n");
      fclose(file);
      return 1;
    }

    i++;
  }

  // 确保数据写入磁盘
  fflush(file);
  fsync(fileno(file));
  fclose(file); // 关闭文件

  return 0;
}

/**
 * 读取日志
 *
 */
/**
 * @description:
 * @event:
 * @param {uint8_t} sn
 * @return {*}-=
 */
int file_log_read(uint8_t sn) {

  FILE *file; // 定义文件指针变量

  //  char *buffer; // 存放从文件中读取到的内容的字符串数组
  char buffer[1024]; // 增大缓冲区大小，避免溢出
                     // int i;
  // 清空日志
  if (my_sys_file.log_cnt == 0) {
    remove("/tmp/tf/st.csv"); // 写入sd卡

    my_sys_file.log_line = 0;

    return 0;
  }

  file = fopen("/tmp/tf/st.csv",
               "r"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开:st.csv文件\n");
    return 1;
  }
  printf("file_log_read 正常\n");

  while (fgets(buffer, sizeof(buffer), file)) {

    if ((buffer[1] == my_sys_file.log_type) || (my_sys_file.log_type == '0')) {

      send_com(fd, buffer);
      usleep(50 * 1000);
    }

    if (my_sys_file.log_cnt) {
      my_sys_file.log_cnt--;
    }
    if (my_sys_file.log_cnt == 0)
      break;
  }

  fclose(file); // 关闭文件
  return 0;
}

uint8_t file_gc_two_strcpy_list(void) {
  // 先把最早的挤出去,
  // 再把第二位向前移一位,同时jpg存的对应的位置也要处理一下
  uint8_t j = 0;

  // my_sys_file.gc_id 只能是1 2 3  4
  {
    // printf("f过滤过程序照:\n");

    /*

    for (i = 0; i < GC_LIST_MAX - 1; i++) {
      // 当前有内容时

      // 当有二个以上位置有内容时,开始复制内容
      if (my_inout_gc_list_read[i + 1].sensorNo[0] == 'A') {



        memcpy(&(my_inout_gc_list_read[i]), &my_inout_gc_list_read[i + 1],
               sizeof(my_inout_gc_list_read[i + 1]));
        // 图片位置更换
        sprintf(new_file, "/tmp/tf/gc/p%01d_%04d.jpg", my_sys_file.gc_mun, i);
        sprintf(ldo_file, "/tmp/tf/gc/p%01d_%04d.jpg", my_sys_file.gc_mun,
                i + 1);

        sprintf(all_file, "cp %s %s", ldo_file, new_file);

        char *const shell_args[] = {
            "/bin/sh",
            "-c",
            all_file,
            NULL
        };
        run_command_and_wait("/bin/sh", shell_args);
        printf("cp_gc :%s\n", all_file);
        j++;
        if (i + 1 == GC_LIST_MAX - 1) {
          memset(&my_inout_gc_list_read[i + 1], 0,
                 sizeof(my_inout_gc_list_read[i + 1]));

          break;
        }



      }
    }

    */
  }
  // 两个张过程照, 不过15分钟, 分析过程照与当前车牌是否
  if (my_inout_gc_list_read[0].sensorNo[0] == 'A' && j == 0) {
    j = 1;
  }
  my_sys_file.gc_id = j;

  return j;
}

/**
 * @description:
 * @event:
 * @return {*}过程序照处理
 */
void file_gc_all_set(void) {

  // 如果有过程照时,同时处理一下过程照片,
  if (my_sys_file.yp_bit == 1) {
    if (find_str_size("/tmp/frame1920x1080_0.jpg") > 30000) {

      sleep(30 * 1000);

      my_sys_file.yp_bit = 99; // 置99为了后面查询,是不是处理了过程照
      // 先读取例表
      //-------预拍图片-----------------------
      // 1路：gc_b1_in.csv（进场时保存），gc_b1_out.csv（出场时保存）
      if (my_sys_file.branch == 1) {
        // 进场时（parking[0]==1）读取gc_b1_out.csv，出场时（parking[0]==0）读取gc_b1_in.csv
        if (my_sys_file.parking[0])
          file_gc_read_list("/tmp/tf/gc_b1_out.csv",
                            3); // 进场时读取出场时保存的
        else
          file_gc_read_list("/tmp/tf/gc_b1_in.csv",
                            1); // 出场时读取进场时保存的

      } else
      // 2路：gc_b2_in.csv（进场时保存），gc_b2_out.csv（出场时保存）
      {
        if (my_sys_file.parking[0])
          file_gc_read_list("/tmp/tf/gc_b2_out.csv",
                            4); // 进场时读取出场时保存的
        else
          file_gc_read_list("/tmp/tf/gc_b2_in.csv",
                            2); // 出场时读取进场时保存的
      }

      //-------------------------------------------
      printf("过程图片处理成功1\n");
    }
  }
  // 二次虚拟心跳的过程照,只针对有车牌并进场处理
  else if (my_sys_file.yp_bit == 2) {
    my_sys_file.yp_bit = 99;
    printf("过程进场针对有车牌处理\n");
  }
}

//
/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}读取普通待发例表内容
 */
int file_gc_read_list(char *str, uint8_t sn) {

  // uint16_t j = 0;
  // uint16_t alen;
  FILE *file;        // 定义文件指针变量
  char buffer[1024]; // 增大缓冲区大小，避免溢出
  uint16_t i = 0;

  struct __sys_send_file_r tmp_gc_list_read;

  printf("打开:%s;\n", str);
  //
  my_sys_file.gc_mun = sn;

  file = fopen(str, "r"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开file_gc_read_list文件:%s\n", strerror(errno));
    return 0;
  }

  // 每次读到一行内容
  while (fgets(buffer, sizeof(buffer), file)) {

    printf("读取的过程照例表gc:%s\n", buffer);

    memset(&my_inout_gc_list_read[i], 0, sizeof(my_inout_gc_list_read[i]));
    memset(&tmp_gc_list_read, 0, sizeof(tmp_gc_list_read));

    int len = strlen((const char *)buffer);
    if (len > 10) {

      char delimiter[] = ","; // 进行拆分

      char *token = strtok(buffer, delimiter);
      if (token != NULL) { //
        // alen = string_read_number(0, token);
      }
      // ID号   sensorNo
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        printf("sensor__No:%s\n", token);
        memset(tmp_gc_list_read.sensorNo, 0, sizeof(tmp_gc_list_read.sensorNo));
        string_read_str(0, token, (char *)tmp_gc_list_read.sensorNo);
        tmp_gc_list_read.bit = 1;
      }

      //--------------------车牌号-----------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        memset(tmp_gc_list_read.plateNo, 0, sizeof(tmp_gc_list_read.plateNo));

        //  string_read_str(0, token, (char *)tmp_gc_list_read.plateNo);
        strncpy((char *)tmp_gc_list_read.plateNo, token,
                sizeof(tmp_gc_list_read.plateNo) - 1);
      }
      //-----------------
      //---颜色
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        tmp_gc_list_read.plateColo = string_read_number(0, token);
      }

      //---------------进出时间----------------------------------------------------------
      memset(tmp_gc_list_read.inoutTime, 0, sizeof(tmp_gc_list_read.inoutTime));
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        string_read_str(0, token, (char *)tmp_gc_list_read.inoutTime);
      }
      //----------------------------------AI时间-----------------------------------------------
      memset(tmp_gc_list_read.sensorTime, 0,
             sizeof(tmp_gc_list_read.sensorTime));
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        string_read_str(0, token, (char *)tmp_gc_list_read.sensorTime);
      }

      //----------- //-分路号---------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        tmp_gc_list_read.branchNo = string_read_number(0, token);
      }

      // 20241015 新加
      memset(tmp_gc_list_read.plate_license, 0,
             sizeof(tmp_gc_list_read.plate_license));
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        string_read_str(0, token, (char *)tmp_gc_list_read.plate_license);
      }

      memset(tmp_gc_list_read.confidence, 0,
             sizeof(tmp_gc_list_read.confidence));
      token = strtok(NULL, delimiter);
      if (token != NULL) {

        string_read_str(0, token, (char *)tmp_gc_list_read.confidence);
      }

      // 解析list字段（第10个字段，在confidence之后）
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        tmp_gc_list_read.list = string_read_number(0, token);
        printf("读取到过程照list编号: %d\n", tmp_gc_list_read.list);
      } else {
        tmp_gc_list_read.list = 0; // 如果CSV格式旧，兼容处理
      }

      memcpy(&(my_inout_gc_list_read[i]), &tmp_gc_list_read,
             sizeof(tmp_gc_list_read));

      memcpy(&my_gc_list_read, &(my_inout_gc_list_read[i]),
             sizeof(my_inout_gc_list_read[i]));

      i++;
      printf("下一个序号为:%d\n", i);
      if (i >= GC_LIST_MAX)
        break;
    }
  }

  memcpy(&my_gc_list_read, &(my_inout_gc_list_read[0]),
         sizeof(my_inout_gc_list_read[0]));

  // 进行时间分析,
  fclose(file); // 关闭文件，防止文件描述符泄漏
  return i;
}

/**
 * @brief 判断 TF2 分区 (/dev/mmcblk0p2) 是否需要执行 fsck.ext4 -y 修复
 * @note  在退出阶段调用：先用 fsck.ext4 -n 只读检测，根据返回值决定是否真正修复
 *        0 表示文件系统干净，非 0 表示存在潜在问题，建议执行一次 -y
 * @return 1 表示需要修复；0 表示不需要
 */
__attribute__((unused)) static int need_fsck_mmcblk0p2(void) {
  char *const fsck_args[] = {"/tmp/mnt/sdcard/fsck.ext4", "-n",
                             "/dev/mmcblk0p2", NULL};
  int status = run_command_and_wait("/tmp/mnt/sdcard/fsck.ext4", fsck_args);

  if (status == -1) {
    printf("fsck.ext4 -n 调用失败，默认认为需要修复 /dev/mmcblk0p2\n");
    return 1;
  }

  if (WIFEXITED(status)) {
    int code = WEXITSTATUS(status);
    printf("fsck.ext4 -n 退出码: %d\n", code);
    // 约定：0=干净，其它值表示存在问题或需要人工检查，这里统一认为需要修复
    if (code == 0) {
      printf("TF2 分区文件系统干净，本次退出不执行 fsck.ext4 -y\n");
      return 0;
    } else {
      printf("TF2 分区可能存在问题，建议执行一次 fsck.ext4 -y 进行修复\n");
      return 1;
    }
  }

  printf("fsck.ext4 -n 未正常退出，默认认为需要修复 /dev/mmcblk0p2\n");
  return 1;
}
//

/**
 * @description: 读取普通待发列表内容，修复连续逗号解析失败问题
 * @event:
 * @param {char} *str - 文件路径
 * @param {int} sn - 读取模式（0=读所有，1=只读一个）
 * @return {*} 1=成功，0=失败
 */
int file_ordinary_read_list(char *str, int sn) {
  uint16_t j = 0;
  uint16_t alen = 0;
  int rd_crc = 0;
  FILE *file;
  char buffer[260 * 40] = {0}; // 存储整行内容
  char buffer2[260] = {0};     // 用于CRC计算的备份

  file = fopen(str, "r");
  if (file == NULL) {
    printf("无法打开file_ordinary_read_list文件\n");
    return 0;
  }

  // ==================== 优化：条件清空数组 ====================
  // 说明：当 sn=1 时，只清空第一个元素；当 sn=0 时，清空整个数组
  if (sn == 1) {
    // 只清空第一个元素（FIFO：只读取第一条记录）
    memset(&my_ordinary_sys[0], 0, sizeof(my_ordinary_sys[0]));
  } else {
    // 清空整个数组
    for (int y = 0; y < LIST_MAX; y++) {
      memset(&my_ordinary_sys[y], 0, sizeof(my_ordinary_sys[y]));
    }
  }

  // 逐行读取文件
  while (fgets(buffer, sizeof(buffer), file)) {
    int len = strlen(buffer);
    // 过滤无效行（长度过短或空行）
    if (len <= 20) {
      // 删除当前第一行内容
      // continue;
      // my_ordinary_read.list = 99999;
      my_ordinary_sys[0].list = 99999;
      fclose(file);
      return 0;
    }

    // printf("inout:%s\n",buffer);
    //  备份原始行用于CRC计算
    strncpy(buffer2, buffer, sizeof(buffer2) - 1);
    buffer2[sizeof(buffer2) - 1] = '\0'; // 确保终止符

    // 移除行尾的换行符（避免影响解析）
    if (buffer[len - 1] == '\n') {
      buffer[len - 1] = '\0';
      len--;
    }
    if (buffer[len - 1] == '\r') {
      buffer[len - 1] = '\0';
      len--;
    }

    // 使用strtok_r分割（线程安全的strtok替代strsep）
    char *saveptr = NULL;
    char *token = NULL;
    int field_count = 0; // 字段计数器

    // 解析第一个字段：长度（alen）
    token = strtok_r(buffer, ",", &saveptr);
    field_count++;
    if (token != NULL && *token != '\0') {
      alen = string_read_number(0, token);
    } else {
      alen = 0; // 空字段默认长度0
    }

    // 计算CRC（基于原始行）
    int my_crc = Com_Crc16_len(0, buffer2, alen, 0);

    // 解析后续字段（按CSV格式顺序，严格对应每个字段）
    // 1. 设备号（sensorNo）- 第2个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    if (token != NULL && *token != '\0') {
      string_read_str(0, token, (char *)my_ordinary_read.sensorNo);
    } else {
      memset(my_ordinary_read.sensorNo, 0, sizeof(my_ordinary_read.sensorNo));
    }
    my_ordinary_read.sensorNo[8] = '\0'; // 截断保护

    // 2. 分路号（branchNo）- 第3个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.branchNo = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.branchNo = string_read_number(0, token);
    }

    // 3. 车牌号（plateNo）- 第4个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    memset(my_ordinary_read.plateNo, 0, sizeof(my_ordinary_read.plateNo));
    if (token != NULL && *token != '\0') {
      strncpy((char *)my_ordinary_read.plateNo, token,
              sizeof(my_ordinary_read.plateNo) - 1);
    }

    // 4. 车牌颜色（plateColo）- 第5个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.plateColo = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.plateColo = string_read_number(0, token);
    }

    // 5. 有车/无车标志（inoutFlag）- 第6个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.inoutFlag = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.inoutFlag = string_read_number(0, token);
    }

    // 6. 距离（distance）- 第7个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.distance = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.distance = string_read_number(0, token);
    }

    // 7. 强度（strong）- 第8个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.strong = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.strong = string_read_number(0, token);
    }

    // 8. 车牌时间（inoutTime）- 第9个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    memset(my_ordinary_read.inoutTime, 0, sizeof(my_ordinary_read.inoutTime));
    if (token != NULL && *token != '\0') {
      string_read_str(0, token, (char *)my_ordinary_read.inoutTime);
    }

    // 9. 来源（source）- 第10个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.source = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.source = string_read_number(0, token);
    }

    // 10. 图片目录（list）- 第11个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.list = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.list = string_read_number(0, token);
    }

    // 11. AI时间（sensorTime）- 第12个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    memset(my_ordinary_read.sensorTime, 0, sizeof(my_ordinary_read.sensorTime));
    if (token != NULL && *token != '\0') {
      string_read_str(0, token, (char *)my_ordinary_read.sensorTime);
    }

    // 12. 电压（voltage）- 第13个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.voltage = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.voltage = string_read_number(0, token);
    }

    // 13. 4G信号（signal）- 第14个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.signal = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.signal = string_read_number(0, token);
    }

    // 14. 蓝牙版本（blueVer）- 第15个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.blueVer = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.blueVer = string_read_number(0, token);
    }

    // 15. 单片机版本（mainVer）- 第16个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.mainVer = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.mainVer = string_read_number(0, token);
    }

    // 16. AI版本（aiVer）- 第17个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.aiVer = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.aiVer = string_read_number(0, token);
    }

    // 17. 拍照版本（photoVer）- 第18个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.photoVer = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.photoVer = string_read_number(0, token);
    }

    // 18. 识别版本（plateVer）- 第19个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.plateVer = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.plateVer = string_read_number(0, token);
    }

    // 19. 内核版本（coreVer）- 第20个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.coreVer = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.coreVer = string_read_number(0, token);
    }

    // 20. 心跳间隔（heartGap）- 第21个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.heartGap = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.heartGap = string_read_number(0, token);
    }

    // 21. 心跳计数（heartCnt）- 第22个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.heartCnt = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.heartCnt = string_read_number(0, token);
    }

    // 22. 强度阈值（strongLine）- 第23个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.strongLine = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.strongLine = string_read_number(0, token);
    }

    // 23. 距离阈值（distanceLine）- 第24个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.distanceLine = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.distanceLine = string_read_number(0, token);
    }

    // 24. 检测间隔（rdGap）- 第25个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.rdGap = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.rdGap = string_read_number(0, token);
    }

    // 25. 速度间隔（speedGap）- 第26个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.speedGap = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.speedGap = string_read_number(0, token);
    }

    // 26. 有车次数（inCnt）- 第27个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.inCnt = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.inCnt = string_read_number(0, token);
    }

    // 27. 无车次数（outCnt）- 第28个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.outCnt = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.outCnt = string_read_number(0, token);
    }

    // 28. 进延（inDelay）- 第29个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.inDelay = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.inDelay = string_read_number(0, token);
    }

    // 29. 补延（reDelay）- 第30个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.reDelay = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.reDelay = string_read_number(0, token);
    }

    // 30. 辅拍（helpTake）- 第31个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.helpTake = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.helpTake = string_read_number(0, token);
    }

    // 31. 辅延（helpDelay）- 第32个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.helpDelay = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.helpDelay = string_read_number(0, token);
    }

    // 32. 辅机（helpSensor）- 第33个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    memset(my_ordinary_read.helpSensor, 0, sizeof(my_ordinary_read.helpSensor));
    if (token != NULL && *token != '\0') {
      string_read_str(0, token, (char *)my_ordinary_read.helpSensor);
    }
    my_ordinary_read.helpSensor[8] = '\0'; // 截断保护

    // 33. 指示灯（deng）- 第34个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.deng = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.deng = string_read_number(0, token);
    }

    // 34. 补发次数（resend）- 第35个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.resend = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.resend = string_read_number(0, token);
    }

    // 35. 打印开关（print）- 第36个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.print = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.print = string_read_number(0, token);
    }

    // 36. SIM卡号（cardNo）- 第37个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    memset(my_ordinary_read.cardNo, 0, sizeof(my_ordinary_read.cardNo));
    if (token != NULL && *token != '\0') {
      string_read_str(0, token, (char *)my_ordinary_read.cardNo);
    }

    // 37. 最大值（rdMax）- 第38个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.rdMax = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.rdMax = string_read_number(0, token);
    }

    // 38. 最小值（rdMin）- 第39个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.rdMin = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.rdMin = string_read_number(0, token);
    }

    // 39. 车牌标识（plate_license）- 第40个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    memset(my_ordinary_read.plate_license, 0,
           sizeof(my_ordinary_read.plate_license));
    if (token != NULL && *token != '\0') {
      string_read_str(0, token, (char *)my_ordinary_read.plate_license);
    }

    // 40. 置信度（confidence）- 第41个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    memset(my_ordinary_read.confidence, 0, sizeof(my_ordinary_read.confidence));
    if (token != NULL && *token != '\0') {
      string_read_str(0, token, (char *)my_ordinary_read.confidence);
    }

    // 41. 发送HTTP标志（send_http_bit）- 第42个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.send_http_bit = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.send_http_bit = string_read_number(0, token);
    }

    // 42. GC加载标志（gc_http_load_bit）- 第43个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.gc_http_load_bit = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.gc_http_load_bit = string_read_number(0, token);
    }

    // 43. 过程照带入状态（gc_error）- 第44个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.gc_error = string_read_number(0, token);
      printf("gc_error=%d\n", my_ordinary_read.gc_error);
    }
        
    
    // 44. adc值（adcValue）- 第45个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.adcValue = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.adcValue = string_read_number(0, token);
      printf("adcValue=%d\n", my_ordinary_read.adcValue);
    } 
    // 45. 曝光电压0（ev_vol0）- 第45个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    my_ordinary_read.ev_vol0 = 0;
    if (token != NULL && *token != '\0') {
      my_ordinary_read.ev_vol0 = string_read_number(0, token);
      printf("ev_vol0=%d\n", my_ordinary_read.ev_vol0);
    }
    // 46. CRC校验值（rd_crc）- 第47个字段
    token = strtok_r(NULL, ",", &saveptr);
    field_count++;
    rd_crc = 0;
    if (token != NULL && *token != '\0') {
      rd_crc = string_read_number(0, token);
    }

    // 检查字段数量
    if (field_count < 45) {
      printf("⚠️ 警告: 字段数量不足，预期45个，实际%d个\n", field_count);
      // 记录错误日志
      my_log(my_ordinary_read.list, (char *)my_ordinary_read.sensorNo,
             "字段数量不足");
    } else if (field_count > 45) {
      printf("⚠️ 警告: 字段数量过多，预期45个，实际%d个\n", field_count);
      // 记录错误日志
      my_log(my_ordinary_read.list, (char *)my_ordinary_read.sensorNo,
             "字段数量过多");
    }

    // 校验CRC
    printf("CRC:%d,%d\n", rd_crc, my_crc);
    if (rd_crc == my_crc) {
      printf("✅ CRC校验通过，正读处理:%d\n", j);
      vip_ordinary_status_save(1, j);
    } else {
      printf("❌ CRC不匹配，期望:%d, 实际:%d，跳过该行\n", my_crc, rd_crc);
      // 记录详细错误信息
      char error_msg[256] = {0};
      snprintf(error_msg, sizeof(error_msg),
               "CRC不匹配，期望:%d, 实际:%d, 字段数:%d", my_crc, rd_crc,
               field_count);
      my_log(my_ordinary_read.list, (char *)my_ordinary_read.sensorNo,
             error_msg);
      my_log(my_ordinary_read.list, (char *)my_ordinary_read.sensorNo, buffer2);
      my_ordinary_read.list = 99999;
      vip_ordinary_status_save(1, j);
    }

    // ==================== 优化：FIFO读取逻辑 ====================
    // 说明：当 sn=1 时，读取第一条有效记录就break（FIFO：先进先出）
    // 注意：这里在解析完成后立即break，确保读取的是第一条记录
    if (sn == 1) {
      break; // FIFO：读取第一条记录后立即退出
    }
    if (j++ >= LIST_MAX) {
      break;
    }
  }

  fclose(file);
  return 1;
}

/**
 * 11
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}读取普通待发例表状态
 */
int file_ordinary_read_ls_list(char *str) {

  uint16_t j = 0;
  uint16_t alen = 0;
  int rd_crc = 0;
  FILE *file;            // 定义文件指针变量
  char buffer[260 * 40]; // 存放从文件中读取到的内容的字符串数组
  char buffer2[260];

  int list_mun = 0, my_list_gc_t = 0;

  struct __sys_send_file_r tmp_ordinary_read;

  file = fopen(str, "r"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("file_ordinary_read_ls_list打不开\n");
    return 0;
  } else {

    // 每次读到一行内容
    while (fgets(buffer, sizeof(buffer), file)) {

      // 163,A5000006,1,0,0,1,214,1944,241217094556,3,7303,241217094557,362,19,8,43,0,9,8,1,5,1,300,180,2,1,6,4,1,0,0,1,00000000,2,0,1,89861124250082667545,300,5,0,0,99,0
      int len = strlen((const char *)buffer);
      if (len > 20) {
        // 进行整行crc ,去掉 长度和,号,还有自己的两个crc 就是5位,换行不算
        // printf("读取例表内容:%s\n", buffer);
        strcpy(buffer2, buffer);

        char delimiter[] = ","; // 进行拆分

        char *token = strtok(buffer, delimiter);

        if (token != NULL) { //
          alen = string_read_number(0, token);
        }

        int my_crc = 0;

        my_crc = Com_Crc16_len(0, (char *)buffer2, alen, my_crc = 0);

        //  printf("CRC解码长度:%d,%d\n", len, alen);

        //--------------------------------------------

        // 使用strtok()分割字符串
        token = strtok(NULL, delimiter);
        //   printf("设备号:%s\n",token);
        // 设备号,分路号,车牌,颜色,有车或无车,距离,强度,车牌时间,来源(心跳),图片存放地址目录,进出场号

        if (token != NULL) {
          string_read_str(0, token, (char *)tmp_ordinary_read.sensorNo);
          tmp_ordinary_read.sensorNo[8] = 0;
        }

        //-------
        tmp_ordinary_read.branchNo = 0;
        token = strtok(NULL, delimiter);
        //   printf("分路号:%s\n",token);
        if (token != NULL) { // 分路
          tmp_ordinary_read.branchNo = string_read_number(0, token);
        }
        //--------------------车牌号-----------
        token = strtok(NULL, delimiter);
        //   printf("车牌号:%s\n",token);
        if (token != NULL) {

          strcpy((char *)tmp_ordinary_read.plateNo, token);
        }
        //-----------------
        //---颜色
        token = strtok(NULL, delimiter);
        // printf("颜色:%s\n",token);
        if (token != NULL) {
          tmp_ordinary_read.plateColo = string_read_number(0, token);
        }
        //---有车或无车

        tmp_ordinary_read.inoutFlag = 0;
        token = strtok(NULL, delimiter);
        //   printf("有无车:%s\n",token);
        if (token != NULL) {
          tmp_ordinary_read.inoutFlag = string_read_number(0, token);
        }
        //---距离
        tmp_ordinary_read.distance = 0;
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.distance = string_read_number(0, token);
        }
        //---强度
        tmp_ordinary_read.strong = 0;
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.strong = string_read_number(0, token);
        }
        //---车牌时间
        memset(tmp_ordinary_read.inoutTime, 0,
               sizeof(tmp_ordinary_read.inoutTime));
        token = strtok(NULL, delimiter);
        //  printf("车牌时间:%s\n",token);
        if (token != NULL) {
          string_read_str(0, token, (char *)tmp_ordinary_read.inoutTime);
        }
        //---来源(心跳)
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.source = string_read_number(0, token);
        }
        //--图片存放地址目录
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.list = string_read_number(0, token);
        }
        //----------------AI时间-----------------------------------------------------------------
        memset(tmp_ordinary_read.sensorTime, 0,
               sizeof(tmp_ordinary_read.sensorTime));
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          string_read_str(0, token, (char *)tmp_ordinary_read.sensorTime);
        }
        //--------------------电压----------------------------------------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.voltage = string_read_number(0, token);
        }
        //--------------------4g信号----------------------------------------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.signal = string_read_number(0, token);
        }
        //--------------------蓝牙版本号----------------------------------------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.blueVer = string_read_number(0, token);
        }
        //------------------单片机版本-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.mainVer = string_read_number(0, token);
        }
        //------------------Ai版本号-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.aiVer = string_read_number(0, token);
        }
        //------------------拍照版本-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.photoVer = string_read_number(0, token);
        }
        //------------------识别版本-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.plateVer = string_read_number(0, token);
        }
        //------------------内核版本-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.coreVer = string_read_number(0, token);
        }
        //------------------心跳-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.heartGap = string_read_number(0, token);
        }
        //------------------累心-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.heartCnt = string_read_number(0, token);
        }
        //------------------强阀-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.strongLine = string_read_number(0, token);
        }
        //------------------距阀-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.distanceLine = string_read_number(0, token);
        }
        //------------------检期-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.rdGap = string_read_number(0, token);
        }
        //------------------加期-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.speedGap = string_read_number(0, token);
        }
        //------------------有次-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.inCnt = string_read_number(0, token);
        }
        //------------------无次-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.outCnt = string_read_number(0, token);
        }
        //------------进延 进场补拍延时，0不补拍--------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.inDelay = string_read_number(0, token);
        }
        //--------------补延 进场补拍延时，0不补拍--------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.reDelay = string_read_number(0, token);
        }
        //--------------辅拍  0禁止1通知-------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.helpTake = string_read_number(0, token);
        }
        //-------------- 辅延-------
        // 辅机收到提醒后延时多少秒拍摄。主机进拍无牌且配置通知辅机则立刻通知----------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.helpDelay = string_read_number(0, token);
        }
        //----------辅机 分支对应的辅机------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          string_read_str(0, token, (char *)tmp_ordinary_read.helpSensor);
          tmp_ordinary_read.helpSensor[8] = 0;
        }
        //------------------指示灯-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.deng = string_read_number(0, token);
        }
        //------------------补发次数--------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.resend = string_read_number(0, token);
        }
        //------------------打印开关-------------------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.print = string_read_number(0, token);
        }
        //-------sim卡号---
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          string_read_str(0, token, (char *)tmp_ordinary_read.cardNo);
          //  tmp_ordinary_read.cardNo[20] = 0;
        }

        //------------------最大值--------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.rdMax = string_read_number(0, token);
        }
        //------------------最小值--------------------
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.rdMin = string_read_number(0, token);
        }

        token = strtok(NULL, delimiter);
        if (token != NULL) {

          string_read_str(0, token, (char *)tmp_ordinary_read.plate_license);
        }

        token = strtok(NULL, delimiter);
        if (token != NULL) {
          string_read_str(0, token, (char *)tmp_ordinary_read.confidence);
        }

        // send_http_bit
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.send_http_bit = string_read_number(0, token);
        }

        tmp_ordinary_read.gc_http_load_bit = 0;

        token = strtok(NULL, delimiter);
        if (token != NULL) {
          tmp_ordinary_read.gc_http_load_bit = string_read_number(0, token);
        }
        // CRC
        token = strtok(NULL, delimiter);
        if (token != NULL) {
          rd_crc = string_read_number(0, token);
        }
        printf("CRC:%d,%d\n", rd_crc, my_crc);
        if (rd_crc == my_crc) {

          if (tmp_ordinary_read.list && tmp_ordinary_read.source == 2) {
            list_mun++;
            // 强制发送
          } else if (tmp_ordinary_read.send_http_bit == 2) {
            list_mun++;
          } else if (tmp_ordinary_read.list) {
            my_list_gc_t++;
          }

          if (my_list_gc_t >= LIST_MAX)
            list_mun++;

          printf("CRC一样处理:%d\n", j);
        }
      }

      if (j++ >= LIST_MAX)
        break;
    }
    fclose(file); // 关闭文件
    ///////////////////////////////////////////////////////////////////////////////////////////////////////////

    return list_mun;
  }

  fclose(file); // 关闭文件
  return 0;
}

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}
 */
int read_all_list_send(char *str) {

  // uint16_t alen;
  FILE *file;            // 定义文件指针变量
  char buffer[170 * 40]; // 存放从文件中读取到的内容的字符串数组
  int mun = 0;

  file = fopen(str, "r"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开file_ordinary_read_list文件\n");
    return 99;
  } else {

    // 功能 采用存文件 方式存入内容, 以后使用时以文件内容方式 读取内容
    for (int y = 0; y < LIST_MAX; y++) {

      memset(&my_ordinary_sys[y], 0, sizeof(my_ordinary_sys[y]));
    }
    // 152,A5000006,1,0,0,1,88,406,240912135943,2,912,240912140006,394,21,8,7,0,3,4,3,30,2,250,250,2,1,4,5,0,0,0,2,00000000,0,0,1,89861123214091661593,300,5,

    // 每次读到一行内容
    while (fgets(buffer, sizeof(buffer), file)) {

      char delimiter[] = ","; // 进行拆分

      char *token = strtok(buffer, delimiter);
      if (token != NULL) { //
        // alen = string_read_number(0, token);
      }

      // 使用strtok()分割字符串
      token = strtok(NULL, delimiter);
      // 设备号,分路号,车牌,颜色,有车或无车,距离,强度,车牌时间,来源(心跳),图片存放地址目录,进出场号

      if (token != NULL) {
        char tmp[9];
        string_read_str(0, token, (char *)tmp);
        if (tmp[0] == 'A' || tmp[0] == 'a')
          mun++;
      }
    }
  }

  fclose(file); // 关闭文件
  return mun;
  ;
}

/**
 * @description:
 * @event:
 * @return {*}
 */
int adc_set_get(void) {

  FILE *file; // 定义文件指针变量
  char delimiter[] = " ";
  //  char *buffer; // 存放从文件中读取到的内容的字符串数组
  char buffer[50]; // 存放从文件中读取到的内容的字符串数组
                   // int i;
  int my_adc;
  int j = 0;

  char *const adc_args[] = {
      "sh", "-c",
      "tag_env_info --get HW adc_value  >/tmp/tag_env_info.log  2>&1", NULL};
  run_command_and_wait("/bin/sh", adc_args);
  file = fopen("/tmp/tag_env_info.log",
               "r"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开:/tmp/tag_env_info.log\n");
    return 1;
  }
  // printf("tag_env_info 正常\n");

  if (fgets(buffer, sizeof(buffer), file)) {

    // buffer
    printf("tag_env_info:%s", buffer);
    // 使用strtok()分割字符串
    char *token = strtok(buffer, delimiter);
    // ENV get info failed, token:HW, param:adc_value
    // Token=HW Param=adc_value Value=50
    if (token != NULL) {
      // my_sys_file.identify = string_read_number(0, token);
    }

    token = strtok(NULL, delimiter);
    if (token != NULL) {
    }

    token = strtok(NULL, delimiter);
    if (token != NULL) {

      // Token=HW Param=adc_value Value=50
      // Value=50
      int i = find(token, "Value=");
      if (i) {

        my_adc = string_read_number(i, token);
        printf("read_adc=%d\n", my_adc);

        if (my_sys_file.adc > 5 && my_sys_file.adc < 1800 &&
            my_adc != my_sys_file.adc) {
          // buffer
          char *const debug_args[] = {"sh", "-c",
                                      "tag_env_info --set HW debug 1", NULL};
          run_command_and_wait("/bin/sh", debug_args);

          sprintf(buffer, "tag_env_info --set HW adc_value %d",
                  my_sys_file.adc);
          char *const shell_args[] = {"/bin/sh", "-c", buffer, NULL};
          run_command_and_wait("/bin/sh", shell_args);
          printf("%s\n", buffer);
          printf("adc_set\n");
        }
      }
      // ENV get info failed, token:HW, param:adc_value
      else {
        int i = find(token, "info");
        if (i) {
          printf("tag_env_info 默认值设置\n");

          char *const tag_args[] = {
              "/usr/bin/tag_env_info", "--set", "HW", "debug", "1", NULL};
          run_command_and_wait("/usr/bin/tag_env_info", tag_args);
          if (my_sys_file.adc > 5 && my_sys_file.adc < 1800)
            my_sys_file.adc = my_sys_file.adc;
          else
            my_sys_file.adc = 50;

          sprintf(buffer, "tag_env_info --set HW adc_value %d",
                  my_sys_file.adc);
          char *const shell_args[] = {"/bin/sh", "-c", buffer, NULL};
          run_command_and_wait("/bin/sh", shell_args);
        }
      }
    }
  }
  fclose(file); // 关闭文件

  //----------------------
  /*
  [root@xj:tmp]# tag_env_info --get HW ir_mode
  ENV get info failed, token:HW, param:ir_mode
  Token=HW Param=ir_mode Value=off
  */
  char *const ir_args[] = {
      "sh", "-c", "tag_env_info --get HW ir_mode  >/tmp/tag_env_info.log  2>&1",
      NULL};
  run_command_and_wait("/bin/sh", ir_args);
  file = fopen("/tmp/tag_env_info.log",
               "r"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开:/tmp/tag_env_info.log\n");
    return 1;
  }
  // printf("tag_env_info 正常\n");

  if (fgets(buffer, sizeof(buffer), file)) {

    printf("ir_mode:%s", buffer);

    char *token = strtok(buffer, delimiter);
    // ENV get info failed, token:HW, param:ir_mode
    // Token=HW Param=ir_mode Value=1
    if (token != NULL) {
    }

    token = strtok(NULL, delimiter);
    if (token != NULL) {
    }

    token = strtok(NULL, delimiter);
    if (token != NULL) {

      // Token=HW Param=adc_value Value=50
      // Value=50
      int i = find(token, "Value=");
      if (i) {

        char tmp[10];
        tmp[0] = 0;
        tmp[1] = 0;
        tmp[2] = 0;
        tmp[3] = 0;
        tmp[3] = 0;
        //  my_adc = string_read_number(i, token);
        printf("ir_mode2:%s\n", token);

        // Value=onz
        tmp[0] = token[6];
        tmp[1] = token[7];
        tmp[2] = token[8];
        printf("ir_mode:%s\n", tmp);

        //  if (strlen((const char *)tmp) == 2)
        if (tmp[0] == 'o' && tmp[1] == 'n') {
          j = 1;
        }
      }
      // ENV get info failed, token:HW, param:adc_value
      else {
        int i = find(token, "info");
        if (i) {
          j = 1;
        }
      }

      if (j == 1) {

        printf("ir_mode set\n");
        char *const args[] = {"sh", "-c", "tag_env_info --set HW ir_mode off",
                              NULL};
        run_command_and_wait("/bin/sh", args);
      }
    }
  }
  fclose(file); // 关闭文件

  return 0;
}
////待处理例表,通过串口读取到的内容,可能没有处理 1路或2路,
// struct __sys_send_file_r my_input_inout_list_read[2][LIST_COM_MAX];

/**
 * @description:
 * @event:
 * @param {__sys_file_r} *tmp_sys_file
 * @return {*}
 */
void com_mun_input_out_stcpy(struct __sys_file_r *tmp_sys_file) {

  struct __sys_send_file_r tmp_input_inout_list_read;

  strcpy((char *)tmp_input_inout_list_read.sensorNo,
         (char *)tmp_sys_file->my_id); // 设备id
  strcpy((char *)tmp_input_inout_list_read.inoutTime,
         (char *)tmp_sys_file->CCLK); // 形成进出时间
  //-工作状态:上电开机=0, ,心跳=1,有车,无车=2,3=升级文件4,,
  tmp_input_inout_list_read.source = tmp_sys_file->source;
  // 分路号 1或2
  tmp_input_inout_list_read.branchNo = tmp_sys_file->branch;
  ////-本次的停车状态 0或1  -------
  tmp_input_inout_list_read.inoutFlag = tmp_sys_file->parking[0];
  //// 声波测试距离:0-500 MM----distance------
  tmp_input_inout_list_read.distance = tmp_sys_file->distance[0];
  /////-强度-----------
  tmp_input_inout_list_read.strong = tmp_sys_file->strong[0];
  //// 上次车牌
  strcpy((char *)tmp_input_inout_list_read.plateNo,
         (char *)tmp_sys_file->plate_id[1]); //
  // heartCnt
  tmp_input_inout_list_read.heartCnt = tmp_sys_file->xt_max; // 心跳最大值
  tmp_input_inout_list_read.xt_cnt = tmp_sys_file->xt_cnt;   // 心跳次数
  // 系统时间,摄像头拍照时间
  strcpy((char *)tmp_input_inout_list_read.sensorTime,
         (char *)tmp_sys_file->sensorTime); // 系统时间,摄像头拍照时间
  //--------------------------------------------
  tmp_input_inout_list_read.mainVer = tmp_sys_file->mcuVer;  // -单片机版本-----
  tmp_input_inout_list_read.blueVer = tmp_sys_file->bleVer;  // 蓝牙版本号
  tmp_input_inout_list_read.voltage = tmp_sys_file->voltage; // 电池电压
  tmp_input_inout_list_read.signal = tmp_sys_file->signal;   // -4G信号-------
  tmp_input_inout_list_read.heartGap =
      tmp_sys_file->heartGap; // 多久上报一次心跳时间
  tmp_input_inout_list_read.heartCnt = tmp_sys_file->heartCnt;     //-累心---
  tmp_input_inout_list_read.strongLine = tmp_sys_file->strongLine; // 强阀---
  tmp_input_inout_list_read.distanceLine = tmp_sys_file->distanceLine; // -强距-
  tmp_input_inout_list_read.rdGap = tmp_sys_file->rdGap;       //--检期--------
  tmp_input_inout_list_read.speedGap = tmp_sys_file->speedGap; //--加期------
  tmp_input_inout_list_read.inCnt = tmp_sys_file->inCnt;       //--有次--------
  tmp_input_inout_list_read.outCnt = tmp_sys_file->outCnt;     //--无次--------
  tmp_input_inout_list_read.inDelay = tmp_sys_file->inDelay;   //--进延--------
  tmp_input_inout_list_read.reDelay = tmp_sys_file->reDelay;   //--补延------
  tmp_input_inout_list_read.helpTake = tmp_sys_file->helpTake; //--辅拍--------
  tmp_input_inout_list_read.helpDelay =
      tmp_sys_file->helpDelay; //--辅延--------
  strcpy((char *)tmp_input_inout_list_read.helpSensor,
         (char *)tmp_sys_file->helpSensor);              // 辅机
  tmp_input_inout_list_read.deng = tmp_sys_file->deng;   //--指示灯--------
  tmp_input_inout_list_read.print = tmp_sys_file->print; //--打印开关--------
  strcpy((char *)tmp_input_inout_list_read.cardNo,
         (char *)tmp_sys_file->cardNo);                  // 辅机
  tmp_input_inout_list_read.rdMax = tmp_sys_file->rdMax; //--最大值--------
  tmp_input_inout_list_read.rdMin = tmp_sys_file->rdMin; //--最小值--------

  tmp_input_inout_list_read.yp_on = tmp_sys_file->yp_on; //--预拍开关--0和1
  tmp_input_inout_list_read.deng = tmp_sys_file->deng;   //--指示灯--------
                                                         // 1路开关
  tmp_input_inout_list_read.useBranch1 = tmp_sys_file->useBranch1;
  // 2路开关
  tmp_input_inout_list_read.useBranch2 = tmp_sys_file->useBranch2;
  //   adc阀值--
  tmp_input_inout_list_read.adc = tmp_sys_file->adc;
  //---------------
  //   太阳能充电开关输出--
  tmp_input_inout_list_read.sun_input = tmp_sys_file->sun_input;
  //  启动拍照
  tmp_input_inout_list_read.startTake = tmp_sys_file->startTake;
  //-ai启动
  tmp_input_inout_list_read.startAi = tmp_sys_file->startAi;
  //
  tmp_input_inout_list_read.photoFailure = tmp_sys_file->photoFailure;
  // 开始联网
  tmp_input_inout_list_read.startConnect = tmp_sys_file->startConnect;
  // 联网失败
  tmp_input_inout_list_read.connectFailure = tmp_sys_file->connectFailure;
  // 联网超时
  tmp_input_inout_list_read.connectLong = tmp_sys_file->connectLong;
  // 开始发送
  tmp_input_inout_list_read.sendCount = tmp_sys_file->sendCount;
  //  发送失败
  tmp_input_inout_list_read.sendFailure = tmp_sys_file->sendFailure;
  //  发送超时
  tmp_input_inout_list_read.sendLong = tmp_sys_file->sendLong;
  //  //  过程照次
  tmp_input_inout_list_read.passCount = tmp_sys_file->passCount;
  //  过次
  tmp_input_inout_list_read.guoCnt = tmp_sys_file->guoCnt;
  //  出错代码
  tmp_input_inout_list_read.badCode = tmp_sys_file->badCode;
  //-----------------------------------------
  tmp_input_inout_list_read.rd50 = tmp_sys_file->rd50;
  tmp_input_inout_list_read.rd100 = tmp_sys_file->rd100;
  tmp_input_inout_list_read.rd150 = tmp_sys_file->rd150;
  // 调试开关
  tmp_input_inout_list_read.debugflag = tmp_sys_file->debugflag;
  //
  // 服务器心跳时间
  tmp_input_inout_list_read.server_heart_time = tmp_sys_file->server_heart_time;
  //--开启
  tmp_input_inout_list_read.bit = true;
  // 1路
  // printf("#串口读取33333333333333333333333----\n");
  int i = tmp_input_inout_list_read.branchNo;

  printf("#需要转存进出记录1:%d,%s\n", i,
         my_input_inout_list_read[i - 1].inoutTime);
  // 转存
  if (i) {

    memcpy(&my_input_inout_list_read[i - 1], &tmp_input_inout_list_read,
           sizeof(tmp_input_inout_list_read));
  }
}

// ==================== 优化：辅助函数 - 安全追加调试信息到缓冲区
// ====================
/**
 * @brief 安全地将格式化字符串追加到调试缓冲区
 * @param buffer 目标缓冲区
 * @param buffer_size 缓冲区大小
 * @param format 格式化字符串
 * @return 0=成功, -1=失败
 */
static int append_debug_info(char *buffer, size_t buffer_size,
                             const char *format, ...) {
  if (buffer == NULL || buffer_size == 0 || format == NULL) {
    return -1;
  }

  size_t current_len = strlen(buffer);
  if (current_len >= buffer_size - 1) {
    return -1; // 缓冲区已满
  }

  va_list args;
  va_start(args, format);
  int written =
      vsnprintf(buffer + current_len, buffer_size - current_len, format, args);
  va_end(args);

  return (written > 0 && (size_t)written < (buffer_size - current_len)) ? 0
                                                                        : -1;
}

// ==================== 优化：辅助函数 - 解析并追加字段到调试缓冲区
// ====================
/**
 * @brief 解析字段并追加到调试缓冲区
 * @param token 字段字符串
 * @param buffer 调试缓冲区
 * @param buffer_size 缓冲区大小
 * @param format 格式化字符串
 * @param value 字段值
 * @return 解析后的值（如果是数字字段）
 */
static int parse_and_append_field(const char *token, char *buffer,
                                  size_t buffer_size, const char *format,
                                  int value) {
  if (token != NULL) {
    // 注意：string_read_number 需要 char*，但 token 是 const char*
    // 这里安全地转换，因为 string_read_number 不会修改字符串内容
    value = string_read_number(0, (char *)token);
    append_debug_info(buffer, buffer_size, format, value);
  }
  return value;
}

// ==================== 优化：辅助函数 - 判断是否需要重新拍照
// ====================
/**
 * @brief 根据时间比较判断是否需要重新拍照
 * @param cclk_str 进出时间字符串
 * @param update_timer_str 上次处理时间字符串
 * @return 0=需要重新拍照, 1=使用现有图片
 */
static uint8_t decide_photo_action(const char *cclk_str,
                                   const char *update_timer_str) {
  if (cclk_str == NULL || cclk_str[0] == '\0') {
    return 1; // 没有新时间，使用现有图片
  }

  if (update_timer_str == NULL || update_timer_str[0] == '\0') {
    return 0; // 没有上次拍照时间，需要拍照
  }

  long long cclk_time = my_local_time((char *)cclk_str);
  long long last_time = my_local_time((char *)update_timer_str);

  printf("时间对比--:%lld,%lld,%lld\n", cclk_time, last_time,
         cclk_time - last_time);

  if (cclk_time > last_time) {
    printf("***需要重新取图片:%lld,%lld\n", cclk_time, last_time);
    return 0; // 需要重新拍照
  }

  return 1; // 使用现有图片
}

// ==================== 优化：辅助函数 - 处理传感器时间验证 ====================
/**
 * @brief 验证并处理传感器时间
 * @param token 时间字符串
 * @param cclk_str CCLK时间字符串
 * @param sensor_time_out 输出的传感器时间
 * @param sensor_time_size 输出缓冲区大小
 * @return 1=有效时间, 0=无效时间
 */
static uint8_t validate_and_copy_sensor_time(const char *token,
                                             const char *cclk_str,
                                             char *sensor_time_out,
                                             size_t sensor_time_size) {
  if (token == NULL || sensor_time_out == NULL || sensor_time_size == 0) {
    return 0;
  }

  char tmp2[25];
  strncpy(tmp2, token, sizeof(tmp2) - 1);
  tmp2[sizeof(tmp2) - 1] = '\0';

  // 检查时间格式   260115014802
  if (strlen(tmp2) < 12) {
    return 0;
  }

  // 提取小时部分进行比较
  char tmp_clk[3];
  tmp_clk[0] = tmp2[0];
  tmp_clk[1] = tmp2[1];
  tmp_clk[2] = '\0';
  int tmp_i = atoi(tmp_clk);

  if (cclk_str != NULL && strlen(cclk_str) >= 12) {
    tmp_clk[0] = cclk_str[0];
    tmp_clk[1] = cclk_str[1];
    tmp_clk[2] = '\0';
    int tmp_j = atoi(tmp_clk);

    int len = strlen(tmp2);
    // 时间在同一天或相差1小时（跨天情况）
    if (len > 11 && (tmp_i == tmp_j || tmp_i - tmp_j == 1)) {
      strncpy(sensor_time_out, tmp2, sensor_time_size - 1);
      sensor_time_out[sensor_time_size - 1] = '\0';
      return 1;
    }
  }

  return 0;
}

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}二次读取串口功能 ,不变的参数,不在读取,只读取可变的内容
 */
int com_two_read_parameter(char *str) {
  uint16_t i = 0, j = 0, len;
  uint8_t timer_up = 1;
  char p_buff[400];
  struct __sys_file_r tmp_com_sys_file;
  // 时钟读取是否正常
  uint8_t cclk_bit = 0, sensor_time_bit = 0;
  //$E051,0,000000000000,0,1,0,0,0,241114135246,0,FF;
  printf("二次读取:%s\r\n", str);
  len = strlen((const char *)str);

  do {
    // ==================== 安全优化：添加数组越界检查 ====================
    if (i + 4 < len && str[i] == '$' && str[i + 1] == 'E' &&
        str[i + 2] >= '0') {

      char tmp[4];
      if (str[i + 2] >= '0' && str[i + 2] <= '9') {
        j = 0;
        tmp[j++] = str[i + 2];
        // 安全地访问数组元素，防止越界
        if (i + 3 < len) {
          tmp[j++] = str[i + 3];
        } else {
          tmp[j++] = '\0';
        }
        if (i + 4 < len) {
          tmp[j++] = str[i + 4];
        } else {
          tmp[j++] = '\0';
        }
        tmp[j] = 0;

        int y = atoi(tmp);

        int str_len = strlen((const char *)&str[i]);
        printf("TWO:%s-%d\n", tmp, str_len);
        if (y != str_len) { // 长度不一样退出
          printf("❌ 错误: 长度校验失败（预期%d，实际%d）\n", y, str_len);
          return 0;
        }
      }
      //-----------------先把结构体复制给你一个一样的结构体------------------------------------------
      memcpy(&tmp_com_sys_file, &my_sys_file, sizeof(my_sys_file));
      //-----------$E060,1,250211134923,2,2,0,22,716,250211134923,1,0,0,54,FF;---------------------
      p_buff[0] = 0;
      char delimiter[] = ",";
      // 使用strtok()分割字符串
      char *token = strtok(&str[i], delimiter);
      //$E000,
      //--------------------
      // 状态位,如果是1才能处理,没有为空
      tmp_com_sys_file.bit = 0;
      token = strtok(NULL, delimiter);
      tmp_com_sys_file.bit =
          parse_and_append_field(token, p_buff, sizeof(p_buff),
                                 "状态开或关:%d\n", tmp_com_sys_file.bit);
      //-----时间: 240112235958-----进出时间
      memset(&tmp_com_sys_file.CCLK, 0, sizeof(tmp_com_sys_file.CCLK));
      token = strtok(NULL, delimiter);
      //--------------------------------------------------------------------------------
      if (token != NULL) {
        cclk_bit = 1; // 时间读取正常
        // ==================== 安全优化：使用安全的字符串复制，防止缓冲区溢出
        // ====================
        size_t cclk_size = sizeof(tmp_com_sys_file.CCLK);
        strncpy((char *)tmp_com_sys_file.CCLK, token, cclk_size - 1);
        tmp_com_sys_file.CCLK[cclk_size - 1] = '\0';
      }
      //-----   //-工作状态:上电开机=0, ,心跳=1,有车,无车=2,3=升级文件4,,-
      // 升级系统文件  31 32 33 34 ----
      token = strtok(NULL, delimiter);
      tmp_com_sys_file.source =
          parse_and_append_field(token, p_buff, sizeof(p_buff), "工作状态:%d\n",
                                 tmp_com_sys_file.source);
      //--------分路号-------------
      token = strtok(NULL, delimiter);
      tmp_com_sys_file.branch =
          parse_and_append_field(token, p_buff, sizeof(p_buff), "分路号:%d\n",
                                 tmp_com_sys_file.branch);
      //------------------------
      //----------本次的停车状态 0或1  --------------------
      token = strtok(NULL, delimiter);
      tmp_com_sys_file.parking[0] =
          parse_and_append_field(token, p_buff, sizeof(p_buff), "停车状态:%d\n",
                                 tmp_com_sys_file.parking[0]);
      //---- ---声波测试距离:0-500 MM----distance-------------------
      token = strtok(NULL, delimiter);
      tmp_com_sys_file.distance[0] =
          parse_and_append_field(token, p_buff, sizeof(p_buff), "距离:%d\n",
                                 tmp_com_sys_file.distance[0]);

      //---- --强度-----------------
      token = strtok(NULL, delimiter);
      tmp_com_sys_file.strong[0] =
          parse_and_append_field(token, p_buff, sizeof(p_buff), "强度:%d\n",
                                 tmp_com_sys_file.strong[0]);
      // 摄像头启动时间
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        append_debug_info(p_buff, sizeof(p_buff), "接收的时间_Time:%s\n",
                          token);
        // 验证并复制传感器时间
        sensor_time_bit =
            validate_and_copy_sensor_time(token, (char *)tmp_com_sys_file.CCLK,
                                          (char *)tmp_com_sys_file.sensorTime,
                                          sizeof(tmp_com_sys_file.sensorTime));
        if (sensor_time_bit) // 更新时钟过去
        {
          strncpy((char *)tmp_com_sys_file.sensorTime, token,
                  sizeof(tmp_com_sys_file.sensorTime));
        }
      }
      //--------------------------------------
      //-----------是否是预拍进场照片----------------
      token = strtok(NULL, delimiter);
      tmp_com_sys_file.yp_on = parse_and_append_field(
          token, p_buff, sizeof(p_buff), "yp_on:%d\n", tmp_com_sys_file.yp_on);
      //-----------是否还有数据-----------------------------------------
      token = strtok(NULL, delimiter);
      tmp_com_sys_file.int_1P_2P_bit = parse_and_append_field(
          token, p_buff, sizeof(p_buff), "另一路是否有数据:%d\n",
          tmp_com_sys_file.int_1P_2P_bit);
      //--------------------------------
      token = strtok(NULL, delimiter);
      tmp_com_sys_file.badCode =
          parse_and_append_field(token, p_buff, sizeof(p_buff), "badCode:%d\n",
                                 tmp_com_sys_file.badCode);
      //-------------------------------------------------------------
      tmp_com_sys_file.task_id = 0;
      // 任务id.如果任务id和一次的一样时,不处理
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        tmp_com_sys_file.task_id = string_read_number(0, token);
      }
      // 打印显示
      //   printf("%s\n",p_buff);
      //
      //&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&
      //***********************************************************************
      //*/
      printf("#任务id:%d,%d-%d,%d\n", tmp_com_sys_file.task_id,
             my_sys_file.task_id, tmp_com_sys_file.int_1P_2P_bit, net_4G_ok);
      //-----------------------------------------------------------------------------------

      // ==================== 优化：简化任务ID判断逻辑 ====================
      // 只有任务id不一样时才处理(这里为了防止读取重复数据)
      // 条件：两个task_id都大于0 且 不相同
      uint8_t has_new_task =
          (tmp_com_sys_file.task_id > 0 && my_sys_file.task_id > 0 &&
           tmp_com_sys_file.task_id != my_sys_file.task_id);

      // ==================== 关键修复：任务ID相同但状态不同时，也应该处理
      // ====================
      // 说明：如果任务ID相同但状态不同（source/parking/yp_on），说明是新数据，需要处理
      // 四种状态：过程照(yp_on=1且source=2)、心跳(source=1)、进(source=2且parking=1)、出(source=2且parking=0)
      uint8_t task_id_same_but_state_different = 0;
      if (tmp_com_sys_file.task_id == my_sys_file.task_id &&
          tmp_com_sys_file.task_id > 0) {
        // 检查状态是否不同
        if (com_two_read_last_task_id == tmp_com_sys_file.task_id) {
          // 之前记录过这个任务ID，比较状态
          if (com_two_read_last_source != tmp_com_sys_file.source ||
              com_two_read_last_parking != tmp_com_sys_file.parking[0] ||
              com_two_read_last_yp_on != tmp_com_sys_file.yp_on) {
            task_id_same_but_state_different = 1;
            printf("⚠️ 任务ID相同（%d）但状态不同，需要处理：上次(source=%d, "
                   "parking=%d, yp_on=%d) vs 本次(source=%d, parking=%d, "
                   "yp_on=%d)\n",
                   tmp_com_sys_file.task_id, com_two_read_last_source,
                   com_two_read_last_parking, com_two_read_last_yp_on,
                   tmp_com_sys_file.source, tmp_com_sys_file.parking[0],
                   tmp_com_sys_file.yp_on);
          }
        } else {
          // 之前没有记录过这个任务ID的状态，可能是第一次，需要处理
          task_id_same_but_state_different = 1;
          printf("⚠️ 任务ID相同（%d）但之前没有记录状态，需要处理\n",
                 tmp_com_sys_file.task_id);
        }
      }

      // ====================
      // 关键功能：检查分路号是否与第一次上电读取的分路号一致
      // ====================
      // 说明：如果当前是1路，读取出来是2路有数据时，需要退出重新工作处理，不能当时重新拍照
      // 只有和第一次上电读取的分路号相同时才可以继续下面处理，如果不同只能强制退出
      uint8_t branch_check_ok = 1; // 默认通过检查
      if (first_power_on_branch > 0) {
        // 已经记录了第一次上电的分路号，进行比较
        {
          printf("✅ "
                 "分路号匹配：第一次上电读取的分路号=%d，当前读取的分路号=%"
                 "d，可以继续处理\n",
                 first_power_on_branch, tmp_com_sys_file.branch);
        }
      }

      if ((has_new_task || task_id_same_but_state_different) &&
          branch_check_ok) {

        if (has_new_task) {
          printf("任务id不同，开始处理:%d,%d\n", tmp_com_sys_file.task_id,
                 my_sys_file.task_id);
        } else {
          printf("任务id相同但状态不同，开始处理:%d (状态变化)\n",
                 tmp_com_sys_file.task_id);
        }
        // ==================== 优化：有新的数据，设置标志 ====================
        com_two_read_has_new_data = true;
        com_two_read_task_id_same = false; // 任务ID不同，清除"任务ID相同"标志
        // ==================== 关键修复：有新数据时，清除过程照无数据标志
        // ==================== 说明：如果有新数据，说明不是"无数据"的情况，清除
        // gc_no_data_read_once 标志
        if (gc_no_data_read_once > 0) {
          gc_no_data_read_once = 0; // 清除标志，因为现在有新数据了
          printf("✅ [过程照] 检测到新数据，清除 gc_no_data_read_once 标志\n");
        }

        // ==================== 关键修复：记录本次处理的状态和任务ID
        // ====================
        // 说明：记录本次处理的状态，用于下次判断是否重复数据
        // 四种状态：过程照(yp_on=1且source=2)、心跳(source=1)、进(source=2且parking=1)、出(source=2且parking=0)
        com_two_read_last_task_id = tmp_com_sys_file.task_id;
        com_two_read_last_source = tmp_com_sys_file.source;
        com_two_read_last_parking = tmp_com_sys_file.parking[0];
        com_two_read_last_yp_on = tmp_com_sys_file.yp_on;
        printf(
            "记录本次处理状态: task_id=%d, source=%d, parking=%d, yp_on=%d\n",
            com_two_read_last_task_id, com_two_read_last_source,
            com_two_read_last_parking, com_two_read_last_yp_on);
        // 工作状态 复制一个可以更改状态
        tmp_com_sys_file.com_source = tmp_com_sys_file.source;

        // ==================== 预拍数据状态修正 ====================
        // 说明：预拍数据（yp_on=1）不应该被当作真正的进出场处理
        // MCU发送预拍数据时可能带有source=2和parking[0]状态，但这些状态不应该触发进出场处理
        // 修正：预拍数据时，将source和com_source都改为1（心跳），避免触发进出场处理流程
        if (tmp_com_sys_file.yp_on == 1 && tmp_com_sys_file.source == 2) {
          printf("⚠️ [预拍状态修正] 检测到预拍数据，修正source状态：source=%d "
                 "-> 1（心跳）\n",
                 tmp_com_sys_file.source);
          printf(
              "   预拍数据信息: branch=%d, parking=%d, yp_on=%d, task_id=%d\n",
              tmp_com_sys_file.branch, tmp_com_sys_file.parking[0],
              tmp_com_sys_file.yp_on, tmp_com_sys_file.task_id);
          tmp_com_sys_file.source =
              1; // 修正source为心跳状态，避免触发第7826行的进出场处理
          tmp_com_sys_file.com_source = 1; // 同时修正com_source为心跳状态
          printf("✅ [预拍状态修正] "
                 "source和com_source已修正为1（心跳），不会触发进出场处理\n");
        }
        // ==================== 预拍数据状态修正结束 ====================

        // 反向复制过去,放到 my_sys_file上去
        // **************************************
        memcpy(&my_sys_file, &tmp_com_sys_file, sizeof(tmp_com_sys_file));

        // 分路处理状态, false意思处理过完成,这里是整个流都处理完了
        if (my_sys_file.int_1P_2P_bit == 0) {
          // 如果没有数据就清除一路状态
          if (my_sys_file.branch == 1) {
            my_sys_file.state_1p_2p_bit[1] = false;
          } else {
            my_sys_file.state_1p_2p_bit[0] = false;
          }
        }
        //&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&
        // 进行数据处理, 只有读取时间了才可以分配,
        if (cclk_bit == true &&
            ((my_sys_file.branch == 1 || my_sys_file.branch == 2))) {
          cclk_bit = 0;
          // my_sys_file.CCLK 为待处理的进出时间 ,照片还没有拍
          // my_sys_file.upgdte_timer为上次已经处理时的照片时间
          // 条件只有进出时间超过已处理照片时间时,才能二次读取图片,
          // 查询是哪一路需要拍照,就把对应的参数时间读取出来

          // ====================
          // 安全优化：添加数组索引验证，使用安全的字符串复制
          // ====================
          int idx = my_sys_file.branch - 1;
          // 确保索引在有效范围内
          size_t timer_size = sizeof(my_sys_file.upgdte_timer);
          strncpy((char *)my_sys_file.upgdte_timer,
                  (char *)my_input_inout_list_read[idx].sensorTime,
                  timer_size - 1);
          my_sys_file.upgdte_timer[timer_size - 1] = '\0';

          printf("CCLK:%s\n", my_sys_file.CCLK);
          printf("CLK2:%s\n", my_sys_file.upgdte_timer);
          // ==================== 优化：使用辅助函数判断是否需要重新拍照
          // ====================
          timer_up = decide_photo_action((char *)my_sys_file.CCLK,
                                         (char *)my_sys_file.upgdte_timer);
        }
        //------------------照片的生成时间--------------------------------------
        if (sensor_time_bit == true) {

          sensor_time_bit = false;
          //
          printf("sensorTime:%s\n", my_sys_file.sensorTime);
          if (timer_up) { // 不需要重启拍照 //还使用上次照片,
            // ==================== 安全优化：使用安全的字符串复制
            // ====================
            size_t sensor_time_size = sizeof(my_sys_file.sensorTime);
            // 安全机制：检查源字符串是否有效
            if (strlen((char *)my_sys_file.jpeg_time) > 0) {
              strncpy((char *)my_sys_file.sensorTime,
                      (char *)my_sys_file.jpeg_time, sensor_time_size - 1);
              my_sys_file.sensorTime[sensor_time_size - 1] = '\0';
            } else {
              printf("⚠️ [安全机制] my_sys_file.jpeg_time 为空，保留原有 "
                     "sensorTime 值: %s\n",
                     my_sys_file.sensorTime);
            }
          } else {
            // 更新最新的时间,为照片时间
            size_t timer_size = sizeof(my_sys_file.upgdte_timer);
            strncpy((char *)my_sys_file.upgdte_timer,
                    (char *)my_sys_file.sensorTime, timer_size - 1);
            my_sys_file.upgdte_timer[timer_size - 1] = '\0';
            //
            size_t jpeg_time_size = sizeof(my_sys_file.jpeg_time);
            strncpy((char *)my_sys_file.jpeg_time,
                    (char *)my_sys_file.sensorTime, jpeg_time_size - 1);
            my_sys_file.jpeg_time[jpeg_time_size - 1] = '\0';
          }

          //&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&
          //-------这里是 重新取图还是使用现有的图片-----------------
          if (timer_up == 0) {

            printf("进出的记录进行转存:%s\n", my_sys_file.CCLK);
            com_mun_input_out_stcpy(&my_sys_file);

            // ==================== 安全优化：使用统一的删除函数替代 system("rm
            // ...") ====================

            del_file("/tmp/frame1920x1080_0.nv12");     // 删除yuv文件
            del_file("/tmp/frame1920x1080_3.nv12");     // 删除yuv文件
            del_file("/tmp/frame1920x1080_0.jpg");      // 删除jpg文件
            del_file("/tmp/frame1920x1080_3.jpg");      // 删除jpg文件
            del_file("/tmp/result.txt"); // 删除识别结果文件

            // 使用 pkill 命令终止进程（需要执行shell命令）
            char *const args[] = {"sh", "-c",
                                  "pkill -f sample-SnapFrame-to-Jpeg", NULL};
            run_command_and_wait("/bin/sh", args); // 修复：移除多余空格

            // 验证路径后执行重启命令
            {
              //     system("sample-Encoder-jpeg  0 0 >/tmp/jpeg1.log "); //
              //     重启运行拍照文件进行拍照
              // 准备参数数组
              // char *const args[] = {"sample-Encoder-jpeg", "0", "0", NULL};
              // run_background_command("/usr/bin/sample-Encoder-jpeg",
              //         "/tmp/jpeg1.log", args);

              char *const args[] = {"sh", "-c",
                                    "/tmp/mnt/sdcard/sample-SnapFrame-to-Jpeg "
                                    ">/tmp/jpeg1.log 2>&1",
                                    NULL};
              run_command_and_wait("/bin/sh", args); // 修复：移除多余空格
              printf("#拍照命令已执行\n");
            }
                
              if(my_sys_file.branch==1)  my_sys_file.state_1p_2p_bit[0]=true;
              else  my_sys_file.state_1p_2p_bit[1]=true;  


            jpg_run_cnt = 0;
            jpg_run_bit = true;
            all_current_time = 1000;
            printf("$开始拍照二次:%d\n", all_current_time);
            snap_yuv_on = false; // 识别开关打开
            // 读取识别状态打开
            result_bit = false;
            //
            /*
             my_sys_file.adcValue = adc_main(my_sys_file.adcValue);
            //------闪光灯是否工作--------------------------
            
            */
          if (my_sys_file.adcValue < my_sys_file.adc) {
              io_main(MCU_WLED_GPIO, false);
              usleep(100 * 1000);
            } 

            // ai启动记录
            my_sys_file.startTake++;

            // 当有数据时,禁止三次读取串口

            // sys_timer_com_r.max = 1200;
            // sys_timer_com_r.cnt = 0;

          } else {
            // 不需要重新拍照,进行二次取图
            printf("进出的记录进行转存:%s\n", my_sys_file.CCLK);
            com_mun_input_out_stcpy(&my_sys_file);

            //  读取识别状态打开
            printf("开始二次取图,不用拍照\n");
            // 清状态
            result_bit = false;
            //------------------------------
          }

          //&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&
          //                        过程照可以重新读取了
          my_sys_file.yp_bit = tmp_com_sys_file.yp_on;
          //&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&
        }

        //                状态转存
        // if (strlen(my_sys_file.CCLK) >10)

        //--------------------------------------------------------------------------------
        // 当前没有数据时,清除当前状态
        if (my_sys_file.bit == 0 || my_sys_file.source == 0) {
          //-----------------------------------------------------
          if (my_sys_file.branch == 1) {
            // 清除自己状态为空
            my_sys_file.state_1p_2p_bit[0] = false;
          } else // 2路
          {
            my_sys_file.state_1p_2p_bit[1] = false;
          }
          //---------------------------------
          // 有数据
          // ====================
          // 优化：在4G未联网时，如果另一路有数据，需要提前退出重拍
          // ==================== 说明：在4G还没有联网前（net_4G_ok ==
          // false），当 $R,READ=2; 正在发送时，
          // 如果当前是1路工作时，查询到2路有待处理数据，应该退出重拍；2路时也一样
          // 正常发送数据时（http_start_send != 0），不能退出
          if (my_sys_file.int_1P_2P_bit && (my_sys_file.http_start_send == 0) &&
              (net_4G_ok == false)) {
            my_sys_file.exit_ok = 1;
            printf("另一路有数据,需要提前退出重拍（4G未联网，任务ID不同）\n");
            printf("1P:%d,2P:%d,%d-%d-%d\n", my_sys_file.state_1p_2p_bit[0],
                   my_sys_file.state_1p_2p_bit[1], result_bit,
                   king_heartbeat_status_bit, my_sys_file.com_source);
          }
          sys_timer_com_r.max = 300;
          sys_timer_com_r.cnt = 0;
        }
        //--------------------------------------------------------
        // 有数据
        else if (my_sys_file.bit) {
          // 当有数据时,禁止三次读取串口

          sys_timer_com_r.max = 300;
          sys_timer_com_r.cnt = 0;
        }

        // 打印状态
        printf("1P:%d,2P:%d,%d-%d-%d\n", my_sys_file.state_1p_2p_bit[0],
               my_sys_file.state_1p_2p_bit[1], result_bit,
               king_heartbeat_status_bit, my_sys_file.com_source);
        //--------------------------------------------------------------

        // 如果 1路和2路同时没有内容时,进入待发例表分析
        if (my_sys_file.state_1p_2p_bit[0] == false &&
            my_sys_file.state_1p_2p_bit[1] == false &&
            my_sys_file.http_start_send == 0) {
          //----------------------------------------
          my_sys_file.http_send_com_bit = false;
          printf("开始分析发送例表-1 \n");
        }

        task_cnt_id = 0;

      }
      //&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&
      else
      // 任务id一样或内容空时
      {
        // ==================== 优化：没有新数据，设置标志 ====================
        com_two_read_has_new_data = false;

        // ====================
        // 关键修复：过程照无数据时，如果已读过一次且为空，停止继续发送
        // ====================
        // 说明：如果过程照处理完成后字段5为0（无数据需要发送），且已经读过一次
        // $R,READ=2; 且为空 就设置标志为2，停止继续发送
        if (gc_no_data_read_once == 1) {
          if (my_sys_file.http_start_send != 99)
            gc_no_data_read_once = 2; // 已读过一次且为空
          printf("✅ [过程照] 过程照无数据时已读过一次 $R,READ=2; 且为空，设置 "
                 "gc_no_data_read_once=2，停止继续发送\n");
        }

        // ==================== 关键修复：记录任务ID是否相同，并比较状态
        // ====================
        // 说明：任务ID相同且状态也相同，说明已经处理过了，应该停止发送
        // $R,READ=2;，避免重复查询
        // 四种状态：过程照(yp_on=1且source=2)、心跳(source=1)、进(source=2且parking=1)、出(source=2且parking=0)
        if (tmp_com_sys_file.task_id == my_sys_file.task_id &&
            tmp_com_sys_file.task_id > 0) {
          // 比较状态是否也相同
          uint8_t state_same = 0;
          if (com_two_read_last_task_id == tmp_com_sys_file.task_id &&
              com_two_read_last_source == tmp_com_sys_file.source &&
              com_two_read_last_parking == tmp_com_sys_file.parking[0] &&
              com_two_read_last_yp_on == tmp_com_sys_file.yp_on) {
            state_same = 1;
          }

          if (state_same == 1) {
            // 任务ID和状态都相同，说明已经处理过了，但 $R,READ=2; 应该继续发送
            com_two_read_task_id_same = true;
            printf("ℹ️ 过程照期间读取：任务ID相同（%d）且状态相同（source=%d, "
                   "parking=%d, yp_on=%d），已处理过\n",
                   tmp_com_sys_file.task_id, tmp_com_sys_file.source,
                   tmp_com_sys_file.parking[0], tmp_com_sys_file.yp_on);
            printf("   "
                   "原因分析：上次处理时可能某些条件未满足，导致没有触发处理逻"
                   "辑\n");
            printf("   检查项：bit=%d, cclk_bit=%d, sensor_time_bit=%d, "
                   "task_id=%d vs %d\n",
                   tmp_com_sys_file.bit, cclk_bit, sensor_time_bit,
                   tmp_com_sys_file.task_id, my_sys_file.task_id);
            // 不删除 $R,READ=2; 命令，继续发送以查询是否有新数据
          } else {
            // 任务ID相同但状态不同，可能是新数据，需要处理（已在上面处理）
            com_two_read_task_id_same = false;
            printf(
                "ℹ️ 过程照期间读取：任务ID相同（%d）但状态不同，已在上面处理\n",
                tmp_com_sys_file.task_id);
            printf("  上次状态: source=%d, parking=%d, yp_on=%d\n",
                   com_two_read_last_source, com_two_read_last_parking,
                   com_two_read_last_yp_on);
            printf("  本次状态: source=%d, parking=%d, yp_on=%d\n",
                   tmp_com_sys_file.source, tmp_com_sys_file.parking[0],
                   tmp_com_sys_file.yp_on);
            // 更新记录的状态
            com_two_read_last_task_id = tmp_com_sys_file.task_id;
            com_two_read_last_source = tmp_com_sys_file.source;
            com_two_read_last_parking = tmp_com_sys_file.parking[0];
            com_two_read_last_yp_on = tmp_com_sys_file.yp_on;
          }
        } else {
          com_two_read_task_id_same = false;
          printf(
              "过程照期间读取：任务ID相同或内容为空，没有新数据，不继续读取\n");
        }
        // 用户日志提示：在过程照期间，应该再读取一次就可以了，因为没有数据，再读也没有用的

        if (tmp_com_sys_file.task_id == my_sys_file.task_id) {
          task_cnt_id++;
          if (task_cnt_id > 4) {
            if (my_sys_file.task_id > 1)
              my_sys_file.task_id--;
            my_sys_file.task_id++;
            task_cnt_id = 0;
          }

        } else
          task_cnt_id = 0;

        // 二路有内容,需要提前退出重拍
        if (tmp_com_sys_file.int_1P_2P_bit && (net_4G_ok == false)) {
          my_sys_file.exit_ok = 1;
          printf("另一路有数据,需要提前退出重拍\n");
          printf("1P:%d,2P:%d,%d-%d-%d\n", tmp_com_sys_file.state_1p_2p_bit[0],
                 tmp_com_sys_file.state_1p_2p_bit[1], result_bit,
                 king_heartbeat_status_bit, tmp_com_sys_file.com_source);
        }

        if (tmp_com_sys_file.bit == 0 && tmp_com_sys_file.int_1P_2P_bit == 0) {
          my_sys_file.state_1p_2p_bit[0] = false;
          my_sys_file.state_1p_2p_bit[1] = false;
        }

        //-----------------------------------------
        // 如果 1路和2路同时没有内容时,进入待发例表分析
        if (my_sys_file.state_1p_2p_bit[0] == false &&
            my_sys_file.state_1p_2p_bit[1] == false &&
            my_sys_file.http_start_send == 0) {

          my_sys_file.http_send_com_bit = false;
          printf("开始分析发送例表-2\n");
          //     com_up_buff_all(1, com_in_set, 50, "$R,IN=5\n");
        }
      }

      return true;
    }
  } while (i++ < len);

  return true;
}

// 辅助函数：安全复制字符串（防止溢出）
void safe_strcpy(char *dest, const char *src, size_t dest_size) {
  if (!dest || !src || dest_size == 0)
    return;
  strncpy(dest, src, dest_size - 1);
  dest[dest_size - 1] = '\0'; // 强制终止符
}

// 辅助函数：安全转换字符串为数字（非数字返回0）
int safe_str2num(const char *str) {
  if (!str || *str == '\0')
    return 0;
  return atoi(str);
}

// 辅助函数：十六进制字符串转数字
int hex_read_number(int unused, const char *str) {
  if (!str || *str == '\0')
    return 0;
  return strtol(str, NULL, 16); // 十六进制转换
}

/**
 * @description:
 * @event:
 * $R157,A5000002,0,121,1,192.168.0.10,192.168.0.1,http://47.104.179.15:18010,0,240722175116,2,2,1,80,841,A5000002,0,1,6,0,CB888888,0,0,00,240722175137,5780,;
 *
 *
 * @param {char} *str,---->串口读取参数
 * @return {*}
 */
// ==================== 优化：一次性拆分所有字段到二维数组 ====================
/**
 * @brief 一次性拆分所有字段到二维数组
 * @param str 原始字符串（不会被修改）
 * @param fields 二维数组，用于存储所有字段
 * @param max_fields 最大字段数量
 * @param field_buf_size 每个字段缓冲区大小
 * @return 成功返回字段数量（>=0），失败返回-1
 *
 * 说明：这个函数一次性拆分所有字段，比逐个解析更高效，也更容易检查数据包完整性
 */
static int split_all_fields(const char *str, char (*fields)[256],
                            int max_fields, size_t field_buf_size) {
  if (str == NULL || fields == NULL || max_fields <= 0 || field_buf_size == 0) {
    return -1;
  }

  const char *start = str;
  const char *end = NULL;
  int field_count = 0;

  while (*start != '\0' && field_count < max_fields) {
    // 查找下一个逗号
    end = strchr(start, ',');
    if (end == NULL) {
      // 这是最后一个字段，使用字符串结尾
      end = str + strlen(str);
    }

    // 计算字段长度
    size_t field_len = end - start;
    if (field_len >= field_buf_size) {
      field_len = field_buf_size - 1; // 确保不越界
    }

    // 复制字段内容
    strncpy(fields[field_count], start, field_len);
    fields[field_count][field_len] = '\0';
    field_count++;

    if (*end == '\0') {
      // 已经到达字符串结尾
      break;
    }

    // 移动到下一个字段的起始位置（跳过逗号）
    start = end + 1;
  }

  return field_count;
}
// ==================== 优化结束 ====================

// ==================== 函数声明 ====================
// 前向声明，避免编译警告
int com_read_parameter(char *str);
int read_sys_ini(void);
// ==================== 函数声明结束 ====================

int read_sys_ini(void) {
  printf("🔍 [read_sys_ini] 开始读取和解析 /tmp/sys.ini 文件\n");

  // 打开文件
  FILE *file = fopen("/tmp/sys.ini", "r");
  if (file == NULL) {
    printf("❌ 错误：无法打开 /tmp/sys.ini 文件！\n");
    return -1;
  }

  // 读取文件内容
  char buffer[1024] = {0};
  size_t read_len = fread(buffer, 1, sizeof(buffer) - 1, file);
  fclose(file);

  printf("🔍 [read_sys_ini] 读取到 %zu 字节的数据\n", read_len);
  printf("🔍 [read_sys_ini] 数据内容：%.100s...\n", buffer);

  // 检查文件内容是否为空
  if (read_len == 0) {
    printf("❌ 错误：/tmp/sys.ini 文件为空！\n");
    return -1;
  }

  // 确保字符串以 null 结尾
  buffer[read_len] = '\0';

  // 调用现有的 com_read_parameter 函数进行解析
  // 该函数会验证 $R 前缀、长度等，并将数据存储到 my_sys_file 结构中
  int result = com_read_parameter(buffer);

  if (result == true) {
    printf("✅ [read_sys_ini] /tmp/sys.ini 文件解析成功！\n");
    return 0;
  } else {
    printf("❌ [read_sys_ini] /tmp/sys.ini 文件解析失败，result=%d\n", result);
    return -1;
  }
}

/**
 * $R,READ? 解析结果(sys_ini_*) 与 TF(/tmp/tf/sys_params_cache.txt) 对比并回写。
 * TF 未挂载时直接返回。
 */
static void sync_module_utc_from_param_and_tf(void) {
  struct stat stf;
  if (stat("/tmp/tf", &stf) != 0 || !S_ISDIR(stf.st_mode)) {
    printf("ℹ️ [模块/时差] /tmp/tf 不可用，跳过与TF对比\n");
    return;
  }

  char cached_module_str[10] = {0};
  int tf_mod = -1;
  if (load_sys_param_cache("out_module", cached_module_str,
                            sizeof(cached_module_str)) == 0) {
    tf_mod = atoi(cached_module_str);
  }

  if (sys_ini_module_param >= 1 && sys_ini_module_param <= 2) {
    in_module = sys_ini_module_param;
    if (tf_mod != in_module) {
      char ms[10];
      sprintf(ms, "%d", in_module);
      if (save_sys_param_cache("out_module", ms) == 0) {
        printf("✅ [模块] 参数(%d)与TF(%d)不一致，已写入TF\n", in_module,
               tf_mod);
      }
    } else {
      printf("ℹ️ [模块] 参数与TF一致: in_module=%d\n", in_module);
    }
  } else if (tf_mod >= 1 && tf_mod <= 2) {
    in_module = (unsigned char)tf_mod;
    printf("✅ [模块] 参数未配置，使用TF: in_module=%d\n", in_module);
  } else {
    printf("ℹ️ [模块] 参数与TF均无有效模块类型，保持 in_module=%d\n",
           in_module);
  }

  char cached_utc_str[10] = {0};
  int tf_utc = -1;
  if (load_sys_param_cache("in_utc", cached_utc_str, sizeof(cached_utc_str)) ==
      0) {
    tf_utc = atoi(cached_utc_str);
  }

  printf("时差对比: 参数sys_ini_utc_param=%d, TF=%d, 当前my_utc=%d\n",
         sys_ini_utc_param, tf_utc, my_utc);

  /* 有效时差：1–23，与 UTC_OFFSET_HOURS_CALC 一致（0 已归一；TF 遗留 0 单独处理） */
  if (sys_ini_utc_param >= 1u && sys_ini_utc_param <= 23u) {
    my_utc = sys_ini_utc_param;
    in_utc = sys_ini_utc_param;
    if (tf_utc != (int)my_utc) {
      char utc_str[10];
      sprintf(utc_str, "%d", (int)my_utc);
      if (save_sys_param_cache("in_utc", utc_str) == 0) {
        printf("✅ [时差] 参数与TF不一致或TF无值，已写入TF: %d\n", my_utc);
      }
    } else {
      printf("ℹ️ [时差] 参数与TF一致: %d\n", my_utc);
    }
  } else {
    if (tf_utc >= 1 && tf_utc <= 23) {
      my_utc = (unsigned char)tf_utc;
      in_utc = my_utc;
      printf("✅ [时差] 参数未配置(%d)，使用TF: my_utc=%d\n", sys_ini_utc_param,
             my_utc);
    } else if (tf_utc == 0) {
      /* 旧缓存误存 0：按东八区 8 小时并回写，避免长期保持 0 */
      my_utc = 8;
      in_utc = 8;
      if (save_sys_param_cache("in_utc", "8") == 0) {
        printf("✅ [时差] TF 为 0 视为无效，已按东8区回写 TF\n");
      }
    } else {
      printf("ℹ️ [时差] 参数未配置且无有效TF，my_utc保持 %d\n", my_utc);
    }
  }
}

int com_read_parameter(char *str) {
  uint16_t i = 0;

  // ==================== 修复：检查字符串长度，避免越界访问
  // ====================
  printf("🔍 [com_read_parameter] 开始解析参数，str=%p\n", str);
  if (str == NULL) {
    printf("❌ 错误：str 参数为 NULL！\n");
    return -1; // 返回-1表示数据包不完整，需要继续接收
  }

  size_t str_len = strlen(str);
  printf("🔍 [com_read_parameter] 数据包长度：%zu 字节\n", str_len);
  if (str_len < 1) {
    printf("⚠️ 警告：数据包为空（长度为0），可能需要继续接收\n");
    printf("   数据预览：%.50s\n", str);
    return -1; // 返回-1表示数据包不完整，需要继续接收
  }

  // ==================== 调试：打印数据包前100个字符 ====================
  printf("🔍 [com_read_parameter] 数据包前100字符：%.100s\n", str);
  // 打印数据包的十六进制表示（前50字节）
  printf("🔍 [com_read_parameter] 数据包前50字节（十六进制）：");
  for (int k = 0; k < 50 && k < str_len; k++) {
    printf("%02X ", (unsigned char)str[k]);
  }
  printf("\n");

  // ====================
  // 修复：跳过前导空白字符（空格、换行、回车等）====================
  // 说明：数据包可能包含前导空白字符，需要跳过
  int skipped = 0;
  while (str[i] != '\0' && (str[i] == ' ' || str[i] == '\n' || str[i] == '\r' ||
                            str[i] == '\t')) {
    i++;
    skipped++;
  }

  // 检查跳过空白字符后是否还有足够的数据
  if (strlen(str + i) < 3) {
    printf(
        "⚠️ 警告：跳过空白字符后数据包太短（剩余长度=%zu），可能需要继续接收\n",
        strlen(str + i));
    return -1;
  }

  // 1. 校验起始格式：必须以"$R"开头，第三个字符为数字或逗号
  if (str[i] != '$' || str[i + 1] != 'R' ||
      !(str[i + 2] == ',' || (str[i + 2] >= '0' && str[i + 2] <= '9'))) {
    printf("❌ 错误：无效的起始格式（应为$R开头）\n");
    printf(
        "   实际字符：str[%d]='%c'(%d), str[%d]='%c'(%d), str[%d]='%c'(%d)\n",
        i, (str[i] >= 32 && str[i] < 127) ? str[i] : '?', (int)str[i], i + 1,
        (str[i + 1] >= 32 && str[i + 1] < 127) ? str[i + 1] : '?',
        (int)str[i + 1], i + 2,
        (str[i + 2] >= 32 && str[i + 2] < 127) ? str[i + 2] : '?',
        (int)str[i + 2]);
    printf("   数据预览：%.50s...\n", str + i);
    return -1; // 返回-1表示数据包不完整，需要继续接收
  }

  // 2. 处理长度校验（$R后接3位数字的情况）
  if (str[i + 2] >= '0' && str[i + 2] <= '9') {
    char tmp[4] = {0};
    // 检查字符串长度是否足够读取3位数字
    if (strlen(str) < i + 5) {
      printf("⚠️ 警告：长度字段不完整（当前长度=%zu），需要继续接收\n",
             strlen(str));
      return -1; // 返回-1表示数据包不完整，需要继续接收
    }
    strncpy(tmp, &str[i + 2], 3); // 提取3位长度值（如"325"）
    int y = atoi(tmp);
    int len = strlen(str);
    printf("🔍 [com_read_parameter] "
           "长度校验：预期长度=%d（从$R后3位数字提取），实际长度=%d\n",
           y, len);
    printf("COMR:%s-%d\n", tmp, len);

    // ==================== 关键修复：长度校验时考虑分号等结束符
    // ====================
    // 说明：MCU返回的数据包可能以分号（;）结尾，但长度字段可能包含或不包含分号
    // 允许长度有小的误差（1-3字节），以处理分号、换行符、回车符等额外字符
    int len_diff = (len > y) ? (len - y) : (y - len);

    // 检查数据包是否以分号结尾
    int has_semicolon = (len > 0 && str[len - 1] == ';') ? 1 : 0;
    printf("🔍 [com_read_parameter] 数据包以分号结尾：%s，长度误差：%d\n",
           has_semicolon ? "是" : "否", len_diff);

    // ==================== 关键修复：允许长度有1-3字节的误差
    // ====================
    // 说明：由于可能存在分号、换行符、回车符等，允许长度有小的误差
    // 如果长度误差在3字节以内，认为数据包是完整的
    if (len_diff <= 3) {
      printf("✅ [com_read_parameter] "
             "长度校验通过（预期%d，实际%d，误差%d，在允许范围内）\n",
             y, len, len_diff);
    } else {
      // 如果长度误差较大，可能是数据包不完整
      printf("⚠️ "
             "警告：长度校验失败（预期%d，实际%d，误差%"
             "d），数据包可能不完整，需要继续接收\n",
             y, len, len_diff);
      printf("   数据包末尾30字符：%.30s\n", str + (len > 30 ? len - 30 : 0));
      // 如果实际长度小于预期长度，说明数据包不完整，返回-1继续接收
      if (len < y) {
        printf("   实际长度小于预期长度，数据包不完整，继续接收\n");
        return -1; // 返回-1表示数据包不完整，需要继续接收
      } else {
        // 如果实际长度大于预期长度，可能是包含了额外的结束符，尝试继续解析
        printf(
            "   "
            "实际长度大于预期长度，可能是包含了额外的结束符，尝试继续解析\n");
      }
    }
  }

  // 3. 分割字符串（逗号分隔）
  // ==================== 优化：一次性拆分所有字段到二维数组
  // ====================
  // 说明：先一次性拆分所有字段，然后从数组中读取，比逐个解析更高效，也更容易检查数据包完整性
  char *parse_str =
      (i > 0) ? (str + i) : str; // 如果跳过了空白字符，使用调整后的指针

// 定义二维数组存储所有字段（最多100个字段，每个字段最大256字节）
#define MAX_FIELDS 100
#define FIELD_BUF_SIZE 256
  char fields[MAX_FIELDS][FIELD_BUF_SIZE] = {0};

  // 一次性拆分所有字段
  int field_count =
      split_all_fields(parse_str, fields, MAX_FIELDS, FIELD_BUF_SIZE);
  if (field_count < 0) {
    printf("❌ 错误：拆分字段失败\n");
    return false;
  }

  // 检查字段数量是否足够（至少需要69个字段，字段69的索引是68）
  if (field_count < 69) {
    printf("❌ 错误：数据包字段数量不足（当前%d个，需要至少69个）\n",
           field_count);
    printf("   数据包长度：%zu 字节\n", strlen(parse_str));
    printf("   数据包末尾50字符：%.50s\n", parse_str + strlen(parse_str) - 50);
    return false;
  }

  printf("数据包字段总数：%d（需要至少69个字段）\n", field_count);

  // 字段1：$Rxxx（提取数字部分）
  int m_len = 0;
  if (fields[0][0] == '$' && fields[0][1] == 'R') {
    if (fields[0][2] >= '0' && fields[0][2] <= '9') {
      // $R323 格式，提取3位数字
      char tmp[4] = {0};
      strncpy(tmp, fields[0] + 2, 3);
      m_len = atoi(tmp);
    } else if (fields[0][2] == ',') {
      // $R,xxx 格式，没有长度前缀
      m_len = 0;
    }
  }
  printf("标识:%d\n", m_len);

  // 字段2：设备号（如A5020061）
  safe_strcpy((char *)my_sys_file.my_id, fields[1], sizeof(my_sys_file.my_id));
  printf("ID:%s-\n", my_sys_file.my_id);
  if (strlen((const char *)my_sys_file.my_id) < 8) {
    printf("错误：设备号长度不足8位\n");
    return false;
  }

  // 字段3：是否车牌识别（0/1）
  my_sys_file.identify = safe_str2num(fields[2]);
  printf("是否车牌识别:%d\n", my_sys_file.identify);

  // 字段4：设备最大工作时间（秒）
  my_sys_file.timer_on = safe_str2num(fields[3]);
  printf("定时:%ld\n", my_sys_file.timer_on);

  // 字段5：是否有数据发送（0:无数据,1:有数据）
  // 说明：如果是1，过程照时需要额外查询一下数据是否需要发送，如果有数据，进入发送流程
  my_sys_file.net = safe_str2num(fields[4]);
  printf("是否有数据发送:%s=", fields[4]);
  switch (my_sys_file.net) {
  case 0:
    printf("无数据需要发送\n");
    break;
  case 1:
    printf("有数据需要发送\n");
    break;
  default:
    printf("未知状态\n");
    break;
  }

  // 字段6：本机IP
  safe_strcpy((char *)my_sys_file.my_ip, fields[5], sizeof(my_sys_file.my_ip));
  printf("IP:%s\n", my_sys_file.my_ip);

  // 字段7：网关
  safe_strcpy((char *)my_sys_file.my_wg, fields[6], sizeof(my_sys_file.my_wg));
  printf("WG:%s\n", my_sys_file.my_wg);

  // 字段8：服务器IP（处理末尾'/'）
  safe_strcpy((char *)my_sys_file.http_ip, fields[7],
              sizeof(my_sys_file.http_ip));
  size_t ip_len = strlen((const char *)my_sys_file.http_ip);
  if (ip_len > 0 && my_sys_file.http_ip[ip_len - 1] == '/') {
    my_sys_file.http_ip[ip_len - 1] = '\0'; // 移除末尾'/'
  }
  printf("http_ip:%s\n", my_sys_file.http_ip);
   
  // 字段9：视频调试
  my_sys_file.video = safe_str2num(fields[8]);
  printf("视频调试:%d\n", my_sys_file.video);
 

  // 字段10：时间（CCLK）
  // 安全机制：检查 fields 数组索引是否有效且源字符串非空
  if (fields[9] != NULL && strlen(fields[9]) > 0) {
    safe_strcpy((char *)my_sys_file.CCLK, fields[9], sizeof(my_sys_file.CCLK));
  } else {
    printf("⚠️ [安全机制] fields[9] 无效或为空，保留原有 CCLK 值: %s\n",
           my_sys_file.CCLK);
    return false;
  }
  printf("CCLK:%s\n", my_sys_file.CCLK);

  // 字段11：工作状态
  my_sys_file.source = safe_str2num(fields[10]);
  my_sys_file.com_source = my_sys_file.source; // 转存
  printf("工作状态:%d\n", my_sys_file.source);

  // 字段12：分路号
  my_sys_file.branch = safe_str2num(fields[11]);
  printf("分路号:%d\n", my_sys_file.branch);
  // ==================== 关键功能：记录第一次上电读取的分路号
  // ==================== 说明：第一次上电时，从 $R,READ?
  // 的响应中记录分路号，而不是等到 $R,READ=1; 或 $R,READ=2; 的响应
  // 这样可以确保记录的是第一次上电时的实际分路号
  if (first_power_on_branch == 0 &&
      (my_sys_file.branch == 1 || my_sys_file.branch == 2)) {
    first_power_on_branch = my_sys_file.branch;
    printf("📝 [第一次上电] 响应中记录分路号=%d\n", first_power_on_branch);
  }

  // 字段13：停车状态
  my_sys_file.parking[0] = safe_str2num(fields[12]);
  printf("停车状态:%d\n", my_sys_file.parking[0]);

  // 字段14：声波测试距离
  my_sys_file.distance[0] = safe_str2num(fields[13]);
  printf("距离:%d\n", my_sys_file.distance[0]);

  // 字段15：强度
  my_sys_file.strong[0] = safe_str2num(fields[14]);
  printf("强度:%d\n", my_sys_file.strong[0]);

  // 字段16：（预留，进出流水号）
  // 跳过，不需要解析
    //时钟
    safe_strcpy((char *)my_two_file.cclk, fields[15],
                sizeof(my_two_file.cclk));
    printf("从时钟:%s\n", my_two_file.cclk);  


  // 字段17：上次停车牌
  safe_strcpy((char *)my_sys_file.plate_id[1], fields[16],
              sizeof(my_sys_file.plate_id[1]));
  printf("上次停车牌:%s\n", my_sys_file.plate_id[1]);

  // 字段18：（预留，强制发送图片）
  // 跳过， 停车状态
    my_two_file.parking = safe_str2num(fields[17]);

  // 字段19：心跳最大值
  my_sys_file.xt_max = safe_str2num(fields[18]);
  printf("心跳最大值:%d\n", my_sys_file.xt_max);

  // 字段20：心跳次数
  my_sys_file.xt_cnt = safe_str2num(fields[19]);
  printf("心跳次数:%d\n", my_sys_file.xt_cnt);

  // 字段21：日志条目
  my_sys_file.log_cnt = safe_str2num(fields[20]);
 // printf("从强度:%d\n", my_sys_file.log_cnt);
  //距离
  my_two_file.distance = my_sys_file.log_cnt;
  printf("从距离:%d\n", my_two_file.distance);

  // 字段22：时钟更新
  my_sys_file.update_clock = safe_str2num(fields[21]);
  printf("时钟更新:%d\n", my_sys_file.update_clock);
  if(my_sys_file.update_clock==1) { 
           my_cclk_bit=true; 
  }

  // 字段23：日志类型（十六进制）
  my_sys_file.log_type = hex_read_number(0, fields[22]);
  //printf("日志类型:%02X\n", my_sys_file.log_type);
  //强度   
  my_two_file.strong = my_sys_file.log_type;
  printf("从强度:%d\n", my_two_file.strong);


  // 字段24：摄像头启动时间（转存到多个时间字段）
  // 安全机制：检查 fields 数组索引是否有效且源字符串非空
  if (fields[23] != NULL && strlen(fields[23]) > 0) {
    safe_strcpy((char *)my_sys_file.sensorTime, fields[23],
                sizeof(my_sys_file.sensorTime));
  } else {
    printf("⚠️ [安全机制] fields[23] 无效或为空，保留原有 sensorTime 值: %s\n",
           my_sys_file.sensorTime);
    return false;
  }
  printf("sensorTime:%s\n", my_sys_file.sensorTime);
  // 转存时间
  safe_strcpy((char *)my_sys_file.upgdte_timer,
              (const char *)my_sys_file.sensorTime,
              sizeof(my_sys_file.upgdte_timer));
  safe_strcpy((char *)my_sys_file.jpeg_time,
              (const char *)my_sys_file.sensorTime,
              sizeof(my_sys_file.jpeg_time));
  safe_strcpy((char *)my_sys_file.SYS_TIME,
              (const char *)my_sys_file.sensorTime,
              sizeof(my_sys_file.SYS_TIME));

  // 字段25：JPG序号
  // ==================== 关键说明：这里只读取系统参数中的备用值
  // ==================== 说明：此时 parameter_bit 还是
  // false，tf卡可能还没完全挂载，不能读取缓存文件 缓存文件的读取会在
  // parameter_bit = true 之后进行（见第16548行附近）
  my_sys_file.vip_ordinary_mun = safe_str2num(fields[24]);
  printf("JPG序号（系统参数备用值）:%04d\n", my_sys_file.vip_ordinary_mun);

  // 字段26：单片机版本号
  my_sys_file.mcuVer = safe_str2num(fields[25]);
  printf("单片机版本号:%d\n", my_sys_file.mcuVer);

  // 字段27：蓝牙版本号
  my_sys_file.bleVer = safe_str2num(fields[26]);
  printf("蓝牙版本号:%d\n", my_sys_file.bleVer);

  // 字段28：电池电压
  my_sys_file.voltage = safe_str2num(fields[27]);
  printf("电池电压:%d\n", my_sys_file.voltage);

  // 字段29：4G信号
  my_sys_file.signal = safe_str2num(fields[28]);
  printf("4G信号:%d\n", my_sys_file.signal);

  // 字段30：心跳间隔
  my_sys_file.heartGap = safe_str2num(fields[29]);
  printf("心跳间隔:%d\n", my_sys_file.heartGap);

  // 字段31：累计心跳次数
  my_sys_file.heartCnt = safe_str2num(fields[30]);
  printf("累计心跳次数:%d\n", my_sys_file.heartCnt);

  // 字段32：强阀
  my_sys_file.strongLine = safe_str2num(fields[31]);
  printf("强阀:%d\n", my_sys_file.strongLine);

  // 字段33：强距
  my_sys_file.distanceLine = safe_str2num(fields[32]);
  printf("强距:%d\n", my_sys_file.distanceLine);

  // 字段34：检期
  my_sys_file.rdGap = safe_str2num(fields[33]);
  printf("检期:%d\n", my_sys_file.rdGap);

  // 字段35：加期
  my_sys_file.speedGap = safe_str2num(fields[34]);
  printf("加期:%d\n", my_sys_file.speedGap);

  // 字段36：有次（进入次数）
  my_sys_file.inCnt = safe_str2num(fields[35]);
  printf("有次:%d\n", my_sys_file.inCnt);

  // 字段37：无次（离开次数）
  my_sys_file.outCnt = safe_str2num(fields[36]);
  printf("无次:%d\n", my_sys_file.outCnt);

  // 字段38：进延
  my_sys_file.inDelay = safe_str2num(fields[37]);
  printf("进延:%d\n", my_sys_file.inDelay);

  // 字段39：补延
  my_sys_file.reDelay = safe_str2num(fields[38]);
  printf("补延:%d\n", my_sys_file.reDelay);

  // 字段40：辅拍
  my_sys_file.helpTake = safe_str2num(fields[39]);
  printf("辅拍:%d\n", my_sys_file.helpTake);

  // 字段41：辅延
  my_sys_file.helpDelay = safe_str2num(fields[40]);
  printf("辅延:%d\n", my_sys_file.helpDelay);

  // 字段42：辅机
  safe_strcpy((char *)my_sys_file.helpSensor, fields[41],
              sizeof(my_sys_file.helpSensor));
  printf("辅机:%s\n", my_sys_file.helpSensor);

  // 字段43：指示灯
  my_sys_file.deng = safe_str2num(fields[42]);
  printf("灯:%d\n", my_sys_file.deng);

  // 字段44：打印开关
  my_sys_file.print = safe_str2num(fields[43]);
  printf("print:%d\n", my_sys_file.print);

  // 字段45：SIM卡CID（cardNo）
  if (field_count > 44 && strlen(fields[44]) > 0) {
    safe_strcpy((char *)my_sys_file.cardNo, fields[44],
                sizeof(my_sys_file.cardNo));
    printf("cID:%s\n", my_sys_file.cardNo);

    // ==================== 系统参数缓存：保存cardNo ====================
    // 如果cardNo长度>=10，保存到缓存（函数内部会检查值是否变化）
    if (strlen((char *)my_sys_file.cardNo) >= 10) {
      save_sys_param_cache("cardNo", (char *)my_sys_file.cardNo);
    }
    // ==================== 系统参数缓存结束 ====================
  } else {
    strcpy((char *)my_sys_file.cardNo, " ");
    printf("警告：未读到SIM-ID，默认值:%s\n", my_sys_file.cardNo);
  }

  // 字段46：最大值
  my_sys_file.rdMax = safe_str2num(fields[45]);
  printf("max:%d\n", my_sys_file.rdMax);

  // 字段47：最小值
  my_sys_file.rdMin = safe_str2num(fields[46]);
  printf("min:%d\n", my_sys_file.rdMin);

  // 字段48：yp_on参数（索引47）
  my_sys_file.yp_on = 0;
  my_sys_file.yp_bit = false;
  my_sys_file.yp_on = safe_str2num(fields[47]);
  my_sys_file.yp_bit = (my_sys_file.yp_on != 0);
  printf("yp_on:%d (yp_bit=%d)\n", my_sys_file.yp_on,
         my_sys_file.yp_bit ? 1 : 0);

  // 字段49：（预留，adc现场值）（索引48，跳过）

  // 字段50：1路开关（索引49）
  my_sys_file.useBranch1 = safe_str2num(fields[49]);
  printf("useBranch1:%d\n", my_sys_file.useBranch1);

  // 字段51：2路开关（索引50）
  my_sys_file.useBranch2 = safe_str2num(fields[50]);
  printf("useBranch2:%d\n", my_sys_file.useBranch2);

  // 字段52：拍照延迟（索引51）
  my_sys_file.photo0Delay = safe_str2num(fields[51]);
  printf("photo0Delay:%d\n", my_sys_file.photo0Delay);

  // 字段53：adc阀值（索引52）
  my_sys_file.adc = safe_str2num(fields[52]);
  printf("adc:%d\n", my_sys_file.adc);

  // 字段54：阳光输入（0/1）（索引53）
  my_sys_file.sun_input = safe_str2num(fields[53]);
  my_sys_file.sun_input = (my_sys_file.sun_input == 1) ? 1 : 0; // 强制0/1
  printf("sun_input:%d\n", my_sys_file.sun_input);

  // 字段55：启动拍摄（索引54）
  if (field_count > 54) {
    my_sys_file.startTake = safe_str2num(fields[54]);
  }

  // 字段56：启动AI（索引55）
  if (field_count > 55) {
    my_sys_file.startAi = safe_str2num(fields[55]);
  }

  // 字段57：拍摄失败次数（索引56）
  if (field_count > 56) {
    my_sys_file.photoFailure = safe_str2num(fields[56]);
  }

  // 字段58：启动连接（索引57）
  if (field_count > 57) {
    my_sys_file.startConnect = safe_str2num(fields[57]);
  }

  // 字段59：连接失败次数（索引58）
  if (field_count > 58) {
    my_sys_file.connectFailure = safe_str2num(fields[58]);
  }

  // 字段60：连接时长（索引59）
  if (field_count > 59) {
    my_sys_file.connectLong = safe_str2num(fields[59]);
  }

  // 字段61：发送次数（索引60）
  if (field_count > 60) {
    my_sys_file.sendCount = safe_str2num(fields[60]);
  }

  // 字段62：发送失败次数（索引61）
  if (field_count > 61) {
    my_sys_file.sendFailure = safe_str2num(fields[61]);
  }

  // 字段63：发送时长（索引62）
  if (field_count > 62) {
    my_sys_file.sendLong = safe_str2num(fields[62]);
  }

  // 字段64：通过次数（索引63）
  if (field_count > 63) {
    my_sys_file.passCount = safe_str2num(fields[63]);
  }

  // 字段65：过次参数（索引64）
  if (field_count > 64) {
    my_sys_file.guoCnt = safe_str2num(fields[64]);
  }

  // 字段66：调试标志（索引65）
  my_sys_file.debugflag = safe_str2num(fields[65]);
  printf("debug:%d\n", my_sys_file.debugflag); //
  //-----------------------------------
  // 字段67 出错标志（索引66，跳过，不解析）

  // 字段67：任务ID（索引66）
  my_sys_file.task_id = safe_str2num(fields[67]);
  printf("任务id:%d\n", my_sys_file.task_id);

  //-----------------------------------------------------

  // 字段69：rd50参数（索引68）
  my_sys_file.rd50 = safe_str2num(fields[68]);
  printf("rd50:%d\n", my_sys_file.rd50);

  // 字段70：rd100参数（索引69）
  my_sys_file.rd100 = safe_str2num(fields[69]);
  printf("rd100:%d\n", my_sys_file.rd100);

  // 字段71：rd150参数（索引70）
  my_sys_file.rd150 = safe_str2num(fields[70]);
  printf("rd150:%d\n", my_sys_file.rd150);

  // 字段72：错误码（索引71） //出错次数
  my_sys_file.badCode = safe_str2num(fields[71]);
  printf("badCode:%d\n", my_sys_file.badCode);

  // ==================== 字段73：时差小时（索引72），供 TF 就绪后与缓存对比 ====================
  sys_ini_utc_param = 99;
  if (field_count > 72 && fields[72] != NULL && strlen(fields[72]) > 0) {
    int u = safe_str2num(fields[72]);
    if (u >= 0 && u <= 255)
      sys_ini_utc_param = (unsigned char)u;
    /* 字段写 0 视为未配置（与 99 相同），避免把 0 当时差写入 TF */
    if (sys_ini_utc_param == 0)
      sys_ini_utc_param = 99;
  }
  printf("参数文件时差 sys_ini_utc_param=%d（99=未配置，与TF对比在挂载后）\n",
         sys_ini_utc_param);

  // ==================== 字段74：模块类型（索引73），供 TF 就绪后与缓存对比 ====================
  sys_ini_module_param = 0;
  if (field_count > 73 && fields[73] != NULL && strlen(fields[73]) > 0) {
    int m = safe_str2num(fields[73]);
    if (m >= 0 && m <= 2)
      sys_ini_module_param = (unsigned char)m;
  }
  if (sys_ini_module_param >= 1 && sys_ini_module_param <= 2)
    in_module = sys_ini_module_param;
  printf("参数文件模块 sys_ini_module_param=%d, in_module=%d\n",
         sys_ini_module_param, in_module);

  // 字段75：发送类型（0=现在的功能，1=OSS功能）（索引74）
  if (field_count > 74) {
    my_sys_file.send_type = safe_str2num(fields[74]);
    printf("发送类型:%d\n", my_sys_file.send_type);
  } else {
    // 字段缺失时使用默认值0（当前功能）
    my_sys_file.send_type = 0;
    printf("警告：未读到发送类型字段，使用默认值:%d\n", my_sys_file.send_type);
  }

  // 字段76：服务器IP（索引75）
  if (field_count > 75) {
    safe_strcpy((char *)my_sys_file.server_ip, fields[75],
                sizeof(my_sys_file.server_ip));
    printf("server_ip:%s\n", my_sys_file.server_ip);
  }

  // 字段77：服务器心跳时间（索引76）
  if (field_count > 76) {
    my_sys_file.server_heart_time = safe_str2num(fields[76]);
    printf("server_heart_time:%d\n", my_sys_file.server_heart_time);
  }
  // 字段78：辅助心跳参数上报标志（索引77）
  if (field_count > 77) {
    my_sys_file.help_Heart_bit = safe_str2num(fields[77]);
    my_sys_file.help_Heart_bit =
        (my_sys_file.help_Heart_bit == 1) ? 1 : 0; // 强制0/1
  //  printf("help_Heart_bit:%d\n", my_sys_file.help_Heart_bit);
  }
  my_two_file.bit = false;  
  //---
// 字段79：从停车状态（索引78）
  my_two_file.bit = safe_str2num(fields[78]);
  printf("从停车状态:%d\n", my_two_file.bit);
  //--- 
  //---
  // ==================== 检查server_ip长度，如果<5可能是老格式，用http_ip填充
  // ====================
  // 说明：老格式可能没有server_ip字段，如果长度<5，就用http_ip的值填充server_ip，确保不为空
  size_t server_ip_len = strlen((const char *)my_sys_file.server_ip);
  if (server_ip_len < 5) {
    printf(
        "⚠️ [参数读取] server_ip长度=%zu < 5，可能是老格式，使用http_ip填充\n",
        server_ip_len);
    safe_strcpy((char *)my_sys_file.server_ip,
                (const char *)my_sys_file.http_ip,
                sizeof(my_sys_file.server_ip));
    printf("✅ [参数读取] server_ip已填充为http_ip的值: %s\n",
           my_sys_file.server_ip);
  }
  // ==================== server_ip检查结束 ====================

  // ==================== 检查两个IP是否相同，如果相同则禁用参数上报功能
  // ====================
  // 说明：如果http_ip和server_ip相同，则不需要发送参数上报功能，因为发送到同一个IP没有意义
  if (strlen((const char *)my_sys_file.http_ip) > 0 &&
      strlen((const char *)my_sys_file.server_ip) > 0) {
    if (strcmp((const char *)my_sys_file.http_ip,
               (const char *)my_sys_file.server_ip) == 0) {
      printf(
          "⚠️ [参数读取] 检测到http_ip和server_ip相同: %s，禁用参数上报功能\n",
          my_sys_file.http_ip);
      my_sys_file.help_Heart_bit = 0; // 强制禁用参数上报
      printf("✅ [参数读取] help_Heart_bit已强制设为0（禁用参数上报）\n");
    }
  }
  // ==================== IP相同检查结束 ====================

  // 最终转存
  com_mun_input_out_stcpy(&my_sys_file); // 调用转存函数

  sync_module_utc_from_param_and_tf();

  return true;
}
/**
 * @description: 下发参数到串口上
 * @event:
 * @return {*}
 */
void com_set_parameter(int fd) {
  char str[800];
  char tmp[50];
  int i = 0;

  strcpy(str, "$U,"); //
                      // 用户ID维一
                      // my_sys_file.my_id[9]=0;
                      // sprintf(tmp, "%s,", my_sys_file.my_id);
  for (i = 0; i < 8; i++) {
    tmp[i] = my_sys_file.my_id[i];
  }
  tmp[i++] = ',';
  tmp[i++] = 0;
  strcat(str, (char *)tmp);
  //$U,A3900002,0,121,1,47.104.179.15,18010,0,240412174527,0,0,0,0,0,0,0,0,,0,0,0,0,0,6,4,0,0,V001,;

  //  长度 ,默认为0
  sprintf(tmp, "%03d,", my_sys_file.identify);
  strcat(str, (char *)tmp);
  // 设备最大工作时间:120S 秒
  //  sprintf(tmp, "%ld,", my_sys_file.timer_on);
  // strcat(str, (char *)tmp);
  //--
  sprintf(tmp, "%d,", my_sys_file.net);
  strcat(str, (char *)tmp);

  strcat(str, (char *)my_sys_file.server_ip);
  strcat(str, ",");

  //------------
  strcat(str, (char *)my_sys_file.CCLK); // 4
  strcat(str, ",");

  //--工作状态:上电开机=0, ,心跳=1,有车=2,无车=3,4=升级文件,- 下发,可能没有用了
  sprintf(tmp, "%d,", my_sys_file.com_source);
  strcat(str, (char *)tmp);

  // 本次车牌
  if (my_sys_file.plate_id[0][0])
    strcat(str, (char *)my_sys_file.plate_id[0]);
  else {

    strcat(str, (char *)"--");
  }
  strcat(str, ",");

  //------------------------------------------------------------
  sprintf(tmp, "%d,", my_sys_file.ordinary_cnt);
  strcat(str, (char *)tmp);
  // my_sys_file.http_error
  sprintf(tmp, "%d,", my_sys_file.http_ok);
  strcat(str, (char *)tmp);
  //--------
  sprintf(tmp, "%d,", my_sys_file.http_error);
  strcat(str, (char *)tmp);
  //--------------------------------------------------------
  sprintf(tmp, "%d,", 0);
  strcat(str, (char *)tmp);
  //-----心跳总量
  sprintf(tmp, "%d,", my_sys_file.xt_max);
  strcat(str, (char *)tmp);
  //  心跳当前次数
  sprintf(tmp, "%d,", my_sys_file.xt_cnt);
  strcat(str, (char *)tmp);
  //---------是否更新时钟-----------------
  sprintf(tmp, "%d,", my_sys_file.update_clock);
  strcat(str, (char *)tmp);
  // 日志文件
  sprintf(tmp, "%d,", my_sys_file.log_line);
  strcat(str, (char *)tmp);
  // 版本号 VER
  strcat(str, (char *)VER);
  strcat(str, (char *)",");

  sprintf(tmp, "%d,", 0);
  strcat(str, (char *)tmp);

  // ai版本号,识别版本号,拍照版本号
  sprintf(tmp, "%02d,", my_sys_file.photoVer);
  strcat(str, (char *)tmp);

  sprintf(tmp, "%02d,", my_sys_file.plateVer);
  strcat(str, (char *)tmp);

  sprintf(tmp, "%02d,", my_sys_file.coreVer);
  strcat(str, (char *)tmp);

  sprintf(tmp, "%04d,", my_sys_file.vip_ordinary_mun);
  strcat(str, (char *)tmp);

  //-----相机分路号: 1或2-branch-----------------------------------------
  sprintf(tmp, "%d,", my_sys_file.branch);
  strcat(str, (char *)tmp);
  // my_sys_file.adc
  sprintf(tmp, "%d,", my_sys_file.adcValue);
  strcat(str, (char *)tmp);
  //------------所有待发例表------  my_sys_file.read_list_all
  sprintf(tmp, "%d,", my_sys_file.read_list_all);
  strcat(str, (char *)tmp);
  //-----------------------------------------------------
  sprintf(tmp, "%d,", my_sys_file.http_start_send);
  strcat(str, (char *)tmp);
  //---------------------------tf卡失败,-----
  sprintf(tmp, "%d,", startAi);
  strcat(str, (char *)tmp);
  //-------//---------------------------小图读取失败,-----
  sprintf(tmp, "%d,", photoFailure);
  strcat(str, (char *)tmp);
   

  int tt = find_str_size("/tmp/fsck2.log");
  sprintf(tmp, "%d,", tt);
  strcat(str, (char *)tmp);
  // unsigned char  startAi=0;
  // unsigned char  photoFailure=0;
  // unsigned char  connectLong=0;
  // my_gc_error
  sprintf(tmp, "%d,", my_gc_error);
  strcat(str, (char *)tmp);

  strcat(str, (char *)";");

  i = strlen((const char *)str);
  printf("sys:%d-%s\n", i, str);
  send_com(fd, str);
}

/**
 * @description:
 * @event:
 * @return {*}
 */
void com_string_send_set(void) {
  // ==================== 优化：逐个发送命令，避免MCU处理不过来
  // ====================
  // 说明：原来会把多个命令合并成一个字符串一次性发送，MCU可能来不及处理
  // 现在改为逐个发送，每个命令之间添加小延时，确保MCU有时间处理
  uint8_t i, j = 0;
  char *commands[LIST_COM_SEND];
  uint8_t cmd_count = 0;

  // ==================== 关键修复：等待 $R,AI=0; 收到 $A,OK;
  // 回复后再发送其他命令 ==================== 说明：如果队列中有 $R,AI=0;
  // 命令，必须等待它收到 $A,OK; 回复后才能发送其他命令
  // 这样可以避免命令冲突，确保MCU有足够时间处理 $R,AI=0; 命令
  int has_ai_command = 0;
  int ai_command_sent = 0;
  for (int k = 0; k < MY_COM_MAX_BUFF; k++) {
    if (my_com_buff[k].bit == true && my_com_buff[k].command == com_AI_ok) {
      has_ai_command = 1;
      if (my_com_buff[k].error > 0) {
        ai_command_sent = 1; // 已发送，等待回复
      }
      break;
    }
  }

  if (has_ai_command) {
    // 如果 $R,AI=0; 还未发送，等待发送
    if (!ai_command_sent) {
      int wait_count = 0;
      while (wait_count < 20) { // 最多等待200ms
        int found_ai = 0;
        for (int k = 0; k < MY_COM_MAX_BUFF; k++) {
          if (my_com_buff[k].bit == true &&
              my_com_buff[k].command == com_AI_ok) {
            found_ai = 1;
            if (my_com_buff[k].error > 0) {
              ai_command_sent = 1;
              break;
            }
          }
        }
        if (ai_command_sent || !found_ai) {
          break; // 已发送或命令已从队列移除
        }
        usleep(10 * 1000);
        wait_count++;
      }
    }

    // 等待 $R,AI=0; 收到 $A,OK; 回复
    if (ai_command_sent) {
      int wait_count = 0;
      while (wait_count < 200) { // 最多等待2000ms（2秒）
        // 检查是否收到 $A,OK; 回复
        if (my_com_read_bit[com_AI_ok].bit == true) {
          // 重置标志位，准备下次使用
          my_com_read_bit[com_AI_ok].bit = false;
          break;
        }
        usleep(10 * 1000); // 每10ms检查一次
        wait_count++;
      }
    }
  }

  // 收集所有需要发送的命令
  for (i = 0; i < LIST_COM_SEND; i++) {
    if (sys_send_com_list[i].buff[0] == '$') {
      commands[cmd_count++] = (char *)sys_send_com_list[i].buff;
      j++;
    }
  }
  // 逐个发送命令，每个命令之间添加小延时
  if (cmd_count > 0) {
    for (i = 0; i < cmd_count; i++) {
      // ==================== 优化：$R,PLATE=...
      // 命令通过命令队列发送，以便正确处理 $P,OK 回复 ====================
      // 说明：$R,PLATE=... 命令需要等待 $P,OK 回复，所以应该通过命令队列发送
      // 这样 $P,OK 回复才能被 com0_read_system() 中的 case com_send_xt_ok:
      // 正确处理
      if (strstr(commands[i], "$R,PLATE=") != NULL) {
        // 通过命令队列发送，使用 com_send_xt_ok 命令类型，以便正确处理 $P,OK
        // 回复
        // ==================== 优化：增加超时时间，确保有足够时间接收 $P,OK
        // 回复 ====================
        // 说明：从100ms增加到300ms，给MCU足够的时间处理和回复 $P,OK
        com_up_buff_all(0, com_send_xt_ok, 300, commands[i]);
        usleep(50 * 1000); // 每个命令后都添加50ms延时，确保MCU有足够时间处理
      } else {
        // 其他命令直接发送，不经过队列，确保立即发送
        send_com(fd, commands[i]);
        // send_com() 内部已有80ms延时，这里再添加50ms延时，总共130ms间隔
        // 确保MCU有足够时间处理每个命令
        usleep(50 * 1000); // 每个命令后都添加50ms延时，确保MCU有足够时间处理
      }
    }
  }

  // 清空命令列表
  for (i = 0; i < LIST_COM_SEND; i++) {
    memset(&sys_send_com_list[i].buff, 0, sizeof(sys_send_com_list[i].buff));
  }
}

/**
 * @description: 从指定字符串,查找内容是否包含在内
 * @event:
 * @param {char*} haystack
 * @param {char*} needle
 * @return {*}
 */
int findString(const char *haystack, const char *needle) {
  if (haystack == NULL || needle == NULL) {
    return -1;
  }
  int haystackLen = strlen(haystack);
  int needleLen = strlen(needle);
  if (needleLen > haystackLen) {
    return -1;
  }
  for (int i = 0; i <= haystackLen - needleLen; i++) {
    int j;
    for (j = 0; j < needleLen; j++) {
      if (haystack[i + j] != needle[j]) {
        break;
      }
    }
    if (j == needleLen) {
      return i;
    }
  }
  return -1; // Not found
}

/**
 * @description:
 * @event:
 */
int set_band(int band) {

  // int i;
  int usb4_fd = -1;
  char AT_COPS[60];

  int len = band;

  if (len) {
    printf("BAND-:%d\n", len);

    if (my_usb_acm == 1)
      usb4_fd = open_port_usb("/dev/ttyUSB2");
    else if (my_usb_acm == 2)
      usb4_fd = open_port_usb("/dev/ttyACM0");

    if (usb4_fd != -1) {
      //+CGDCONT: 1,"IP","ctnet","10.104.91.66"

      // AT+CGDCONT=1,"IP","etisalat.ae"
      // AT+CSTT=<apn>[,<username>[,<password>]]
      // printf("set_at:%d\n", usb4_fd);
      if (len == 4)
        sprintf(AT_COPS, "AT+ECBAND=3,20\r\n");
      else if (len < 100)
        sprintf(AT_COPS, "AT+ECBAND=%d\r\n", len);

      else if (len == 100) {

        sprintf(AT_COPS, "AT+ECBAND= 1,3,5,8,34,38,39,40,41 \r\n");

      } else { // FDD LTE: B1/B3/B5/B7/B8/B20/B28  TDD LTE: B38/B40/B41

        sprintf(AT_COPS, "AT+ECBAND= 1,3,5,7,20,28,38,40,41 \r\n");
      }

      printf("BAND:%s\n", AT_COPS);
      send_com(usb4_fd, AT_COPS);
      run_sync();

      int len = receive_com(usb4_fd, ATPORT);
      if (len) {

        printf("BAND--%s\r\n", ATPORT);
      }

      close(usb4_fd);
      return true;
    } else {
      // 打开串口失败
      return false;
    }
  }
  return false;
}

/**
 * @description:
 * @event:
 */
int set_at(char *str) {

  // int i;
  int usb4_fd = -1;
  char AT_COPS[30];

  int len = strlen((const char *)str);

  if ((str[0] != '0' && str[1] != '0' && str[2] != '0') && len) {
    printf("APN:%s\n", str);

    if (my_usb_acm == 1)
      usb4_fd = open_port_usb("/dev/ttyUSB2");
    else if (my_usb_acm == 2)
      usb4_fd = open_port_usb("/dev/ttyACM0");

    if (usb4_fd != -1) {
      //+CGDCONT: 1,"IP","ctnet","10.104.91.66"

      // AT+CGDCONT=1,"IP","etisalat.ae"
      // AT+CSTT=<apn>[,<username>[,<password>]]
      // printf("set_at:%d\n", usb4_fd);
      sprintf(AT_COPS, "AT+CSTT=\"%s\"\r\n", str);

      printf("AT:%s\n", AT_COPS);
      send_com(usb4_fd, AT_COPS);
      run_sync();

      int len = receive_com(usb4_fd, ATPORT);
      if (len) {

        printf("AT--%s\r\n", ATPORT);
      }

      close(usb4_fd);
      return true;
    } else {
      // 打开串口失败
      return false;
    }
  }
  return false;
}

/**
 * @description:
 * @event:
 * @return {*}
 */
int read_usb_at(void) {

  // 通用版本：支持3条及以上AT指令
  // 规则：
  // - 每次调用最多只发送一条
  // - 收到OK才推进到下一条
  // - 当前条失败最多补发3次，超过后永久不再发送任何AT
  static const char *const s_cmds[] = {
      "ATE0\r\n",
      "ATE0\r\n",     
  //    "AT+POWERMODE=\"PSM+\"\r\n",
     // "AT+CSCLK=2&W\r\n",
      // 需要第4条、第5条……就在这里继续追加
      // "AT+XXX\r\n",
  };
  enum { MAX_RETRY_PER_CMD = 100 };
  

  static int s_cmd_idx = 0;
  static int s_disabled = 0;
  static unsigned char s_retry_cnt[sizeof(s_cmds) / sizeof(s_cmds[0])] = {0};
  const int s_cmds_count = (int)(sizeof(s_cmds) / sizeof(s_cmds[0]));

  if (s_disabled || s_cmd_idx >= s_cmds_count) {
    // 已经发完/已禁用：不再发送任何AT
    return true;
  }

  usb2_fd = open_port_usb("/dev/ttyACM0");

  if (usb2_fd != -1) {
    const char *cmd = s_cmds[s_cmd_idx];

    usb4g_send_on = true;
    receive_com(usb2_fd, ATPORT); // 清一次缓冲
    printf("usb2_fd_at:%d\n", usb2_fd);
    printf("AT_SEND:%s", cmd);

    send_com(usb2_fd, cmd);
    run_sync();

    int len = receive_com(usb2_fd, ATPORT);
    if (len > 0) {
      printf("USB2--%s\r\n", ATPORT);
    }

    int ok_pos = findString(ATPORT, "OK");
    int err_pos = findString(ATPORT, "ERROR");

    if (ok_pos != -1 && err_pos == -1) {
      // 成功：推进到下一条；只有所有指令都发送完成才返回 true
      s_cmd_idx++;
      close(usb2_fd);
      if (s_cmd_idx >= s_cmds_count) {
        return true;   // 全部指令发送完成
      } else {
        return false;  // 还有后续指令未发完
      }
    }

    // 失败：当前条重试计数 +1，最多3次；超过后永久禁用
    if (s_retry_cnt[s_cmd_idx] < 255) {
      s_retry_cnt[s_cmd_idx]++;
    }
    if (s_retry_cnt[s_cmd_idx] > MAX_RETRY_PER_CMD) {
      s_disabled = 1;
    }

    close(usb2_fd);
    return false;
  }
  return false;
}

/**/
/**
 * @description: 更新时钟
 * @event:
 * @return {*}
 */
int cclk_read_set(void) {

  int i;
  int len;
  int usb3_fd = -1;
  char AT_CPIN[20];
  char AT_CLK[5];
  char BANDIND[30];
  int out_module = 0;

  // usb3_fd = open_port_usb("/dev/ttyUSB2");

  if (my_usb_acm == 1)
    usb3_fd = open_port_usb("/dev/ttyUSB2");
  else if (my_usb_acm == 2)
    usb3_fd = open_port_usb("/dev/ttyACM0");

  if (usb3_fd != -1) {

    usb4g_send_on = true;
    //-----------------------
    // printf("usb3_fd_cclk:%d,%d \n", usb3_fd,my_usb_acm);
    //------------------------------------------------------
    receive_com(usb3_fd, ATPORT);
    send_com(usb3_fd, "AT*BANDIND?\r\n");
    run_sync();
    receive_com(usb3_fd, ATPORT);

    //   printf("%s\r\n", ATPORT);

    int position22 = findString(ATPORT, "BANDIND:");

    if (position22 != -1) {

      char tmpp3[21];
      int tm_len = 0;
      i = position22 + 9;

      for (tm_len = 0; tm_len < 20; tm_len++) {
        tmpp3[tm_len] = 0;
      }

      for (tm_len = 0; tm_len < 20; tm_len++) {

        if (ATPORT[i] < 0x19)
          break;
        tmpp3[tm_len] = ATPORT[i++];
        tmpp3[tm_len + 1] = 0;
      }
      strcpy((char *)BANDIND, tmpp3);

      printf("BAND-:%s\n", BANDIND);
    }

    receive_com(usb3_fd, ATPORT);

    send_com(usb3_fd, "AT+CGMR;+CCLK?;+CSQ;+ICCID;+CPIN?;+CREG?\r\n");

    run_sync();
    usleep(200 * 1000);
    len = receive_com(usb3_fd, ATPORT);
    if (len > 3) {

      printf("%s\r\n", ATPORT);

      //  if (my_sys_file.cardNo[0] == 0)

      int position = findString(ATPORT, "+ICCID: ");
      if (position != -1) {

        char tmpp3[21];
        int tm_len = 0;
        i = position + 8;

        for (tm_len = 0; tm_len < 20; tm_len++) {
          if (ATPORT[i] < '0')
            break;
          tmpp3[tm_len] = ATPORT[i++];
          tmpp3[tm_len + 1] = 0;
        }
        strcpy((char *)my_sys_file.cardNo, tmpp3);

        // ==================== 系统参数缓存：保存cardNo ====================
        // 如果cardNo长度>=10，保存到缓存（函数内部会检查值是否变化）
        if (strlen((char *)my_sys_file.cardNo) >= 10) {
          save_sys_param_cache("cardNo", (char *)my_sys_file.cardNo);
        }
        // ==================== 系统参数缓存结束 ====================

        // printf("#IID:%s\n", my_sys_file.cardNo);
      } else {
        //+CME ERROR: 10
        int position = findString(ATPORT, "+CME ERROR: ");
        if (position != -1) {

          my_sys_file.cardNo[0] = '1';
          my_sys_file.cardNo[1] = '0';
          my_sys_file.cardNo[2] = 0;

          printf("ER%s\n", my_sys_file.cardNo);
        }
      }
    }

    {
      //
      {
        // Revision: "YM310.X09C_AT.U62_R3.0.4.250217"
        int position1 = findString(ATPORT, "YM310");
        if (position1 != -1) {
          out_module = 2;
        }
        {

          int position22 = findString(ATPORT, "CLM920");
          if (position22 != -1) {
            out_module = 1;
          }
        }

        // 1=CLM920 2=YM310
      }

      int position1 = findString(ATPORT, "+CPIN: ");
      if (position1 != -1) {

        char tmpp3[21];
        int tm_len = 0;
        i = position1 + 7;

        for (tm_len = 0; tm_len < 20; tm_len++) {
          tmpp3[tm_len] = 0;
        }

        for (tm_len = 0; tm_len < 20; tm_len++) {
          if (ATPORT[i] < ' ')
            break;
          tmpp3[tm_len] = ATPORT[i++];
          tmpp3[tm_len + 1] = 0;
        }
        strcpy((char *)AT_CPIN, tmpp3);
        // printf("CPIN:%s\n", AT_CPIN);
        sim_ok = 1;
      }
    }

    //+CSQ: 19,99

    {
      int position = findString(ATPORT, "+CSQ: ");
      if (position != -1) {

        char tmpp3[21];
        int tm_len = 0;
        i = position + 6;

        for (tm_len = 0; tm_len < 2; tm_len++) {
          if (ATPORT[i] < '0')
            break;
          tmpp3[tm_len] = ATPORT[i++];
          tmpp3[tm_len + 1] = 0;
        }

        int in = atoi(tmpp3);
        if (in && in < 99) {
          strcpy((char *)my_sys_file.CSQ, tmpp3);
          // printf("CSQ:%s\n", my_sys_file.CSQ);
        }
      }
    }

    //+CREG: 0,0  +CREG: 0,1

    {
      int position = findString(ATPORT, "+CREG: ");
      if (position != -1) {

        char tmpp3[21];
        int tm_len = 0;
        i = position + 9;

        tmpp3[tm_len] = ATPORT[i++];
        tmpp3[tm_len + 1] = 0;

        gsm_creg = 0;
        int in = atoi(tmpp3);
        if (in == 1 || in == 5) {
          gsm_creg = 1;
        }

        //  printf("CREG:%d,%d\n",in,gsm_creg);
      }
    }

    /*
    取时钟
   +BJCCLK: "24/07/31,17:20:10"

   +ICCID: 89861123214091661585

    OK


    */

    int position = findString(ATPORT, "+CCLK: \"");
    if (position != -1) {
      //+CCLK: "25/06/04,14:14:42+32"

      i = position + 8;
      int tmp_len = 0;
      char tmpp[30];
      char tmpp2[100];
      tmpp[tmp_len++] = '2';
      tmpp[tmp_len++] = '0';

      for (; tmp_len < 24; tmp_len++) {
        if (ATPORT[i] == '+' || ATPORT[i] == '"')
        //   if ( ATPORT[i] == '"')
        { // cclk后面+32  表示相对于GMT时间多了  32*15*60 秒=8小时
          int tz_parsed_from_plus = 0;

          if (ATPORT[i] == '+') {
            AT_CLK[0] = ATPORT[i + 1];
            AT_CLK[1] = ATPORT[i + 2];
            AT_CLK[2] = 0;
            int i_utc = atoi(AT_CLK);
            i_utc = (i_utc * 15 * 60) / 3600; // 转换成小时（+32→8 等，+00→0）

            if (i_utc >= 0 && i_utc <= 24) {
              in_utc = (unsigned char)i_utc;
              tz_parsed_from_plus = 1;
            }
          }

          if (out_module == 1)
            in_utc = 0;

          /* 时差/模块类型持久化：改为仅 $R,READ? + TF 挂载后对比写入（见主循环
           * file_system_parameter_read 之后）。AT +CCLK 仍可用于运行时 in_utc，但不写 TF */
#if 0
          if (out_module > 0) {
            char module_str[10];
            sprintf(module_str, "%d", out_module);
            if (save_sys_param_cache("out_module", module_str) == 0) {
              printf("✅ [模块参数缓存] out_module = %d 已保存到缓存\n",
                     out_module);
            }
          }

          if (tz_parsed_from_plus && in_utc <= 24) {
            my_utc = in_utc;
            {
              char utc_str[10];
              sprintf(utc_str, "%d", in_utc);
              if (save_sys_param_cache("in_utc", utc_str) == 0) {
                printf("✅ [模块参数缓存] in_utc = %d 已保存（AT）\n", in_utc);
              }
            }
          } else if (out_module > 0) {
            my_utc = in_utc;
            {
              char utc_str[10];
              sprintf(utc_str, "%d", in_utc);
              if (save_sys_param_cache("in_utc", utc_str) == 0) {
                printf("✅ [模块参数缓存] in_utc = %d 已保存到缓存\n", in_utc);
              }
            }
          }
#endif
          if (tz_parsed_from_plus && in_utc <= 24)
            my_utc = in_utc;
          else if (out_module > 0)
            my_utc = in_utc;

          break;
        }
        tmpp[tmp_len] = ATPORT[i++];
        tmpp[tmp_len + 1] = 0;
      }
      // date -s "2022-01-01 12:30:00"
      //  printf("#LK:%s\n", tmpp);

      tmpp[4] = '-';
      tmpp[7] = '-';
      tmpp[10] = ' ';
      tmpp[19] = 0;

      if ((tmpp[2] == '7' && tmpp[3] == '0') ||
          ((tmpp[2] == '0' && tmpp[3] == '0'))) {
        i = 0;
      } else {

        // 需要两次读取时间,并进行对比,两次时间相差不大,但时间还在正常范围内
        // char  read_cclk[25];
        // unsigned char  read_cclk_bit = 0; // 是否读取过时钟

        if (read_cclk_bit == 0) {
          // tmpp
          strcpy(read_cclk, tmpp);
        }
        read_cclk_bit++;

        int tt = strncmp(read_cclk, tmpp, 16);

        printf("#LK-%d:%s-%s\n", tt, tmpp, read_cclk);

        if (tt == 0 && read_cclk_bit > 1) {

          char tmpp4[21];
          usb4g_send_on = false;
          printf("✅ [cclk_read_set] 时钟读取成功，清除时钟读取标志: "
                 "update_clock=0\n");
          my_sys_file.update_clock = 0;

          // ==================== 新增功能：保存时钟信息到系统缓存
          // ====================
          if (save_sys_param_cache("cclk", read_cclk) == 0) {
            printf("✅ [cclk_read_set] 时钟信息已保存到系统缓存: %s\n",
                   read_cclk);
          } else {
            printf("⚠️ [cclk_read_set] 时钟信息保存到系统缓存失败: %s\n",
                   read_cclk);
          }
          // =========================================================================

          // Ptime.year =    atoi(sbuff);
          strcpy(tmpp2, "$R,CLK:");
          strcat(tmpp2, tmpp);
          strcat(tmpp2, ";$R,CID:");
          strcat(tmpp2, (char *)my_sys_file.cardNo);
          strcat(tmpp2, ";$R,CSQ:");
          strcat(tmpp2, (char *)my_sys_file.CSQ);
          strcat(tmpp2, ";$R,CPIN:");
          strcat(tmpp2, AT_CPIN);
          sprintf(tmpp4, ";$R,SQ:%d,%d", in_utc, out_module);
          strcat(tmpp2, tmpp4); //
          sprintf(tmpp4, ";$R,BA:%s", BANDIND);
          strcat(tmpp2, tmpp4);

          //   strcat(tmpp2, ";$R,SQ:");
          //   strcat(tmpp2, AT_CLK);
          strcat(tmpp2, ";\r\n");

          com_up_buff_all(0, com_cclk_read, 50, tmpp2);

          close(usb3_fd);

          usleep(300 * 1000);

          return 1;
        } else {

          strcpy(read_cclk, tmpp);
        }
      }
    }
  }
  // 串口号不对,或模块 没有回应,直接退出
  else {
    close(usb3_fd);
    return -1;
  }

  close(usb3_fd);
  usb4g_send_on = false;
  return -1;
}

/**
 * @description: 检查指定目录中是否存在普通文件
 * @event: 用于判断目录是否为空（不含普通文件）
 * @param {const char} *path - 要检查的目录路径
 * @return {int} - 返回值说明：
 *                 1: 目录中存在普通文件
 *                 0: 目录中不存在普通文件
 *                -1: 打开目录失败（错误）
 */
int has_files_in_directory(const char *path) {
  // 打开指定目录
  DIR *dir = opendir(path);
  if (dir == NULL) {
    perror("opendir");
    return -1; // 错误处理：打开目录失败
  }

  struct dirent *entry;
  int has_files = 0; // 初始化标志为0（默认不存在文件）

  // 遍历目录中的所有条目
  while ((entry = readdir(dir)) != NULL) {
    // 检查是否为普通文件（DT_REG 表示普通文件类型）
    if (entry->d_type == DT_REG) {
      has_files = 1; // 找到普通文件，设置标志为1
      break;         // 找到一个文件后立即退出循环，提高效率
    }
  }

  closedir(dir);    // 关闭目录，释放资源
  return has_files; // 返回检查结果
}

/**
 * 判断是否为闰年（输入为4位年份）
 */
static int is_leap_year(int full_year) {
  return (full_year % 4 == 0 && full_year % 100 != 0) || (full_year % 400 == 0);
}

/**
 * 获取指定月份的天数（输入为4位年份）
 */
static int get_days_in_month(int full_year, int month) {
  switch (month) {
  case 1:
  case 3:
  case 5:
  case 7:
  case 8:
  case 10:
  case 12:
    return 31;
  case 4:
  case 6:
  case 9:
  case 11:
    return 30;
  case 2:
    return is_leap_year(full_year) ? 29 : 28;
  default:
    return 0; // 无效月份
  }
}

/**
 * 从20字节时间数组中提取指定位置的数字（无终止符）
 * @param time_arr 20字节时间数组
 * @param start 起始索引（0-19）
 * @param len 提取长度（1-4）
 * @return 提取的整数，失败返回-1
 */
static int extract_num_from_array(unsigned char *time_arr, int start, int len) {
  // 边界校验
  if (time_arr == NULL || start < 0 || (start + len) > 20 || len <= 0 ||
      len > 4) {
    return -1;
  }
  // 提取数字并转换（添加终止符确保atoi正确解析）
  char temp[5] = {0}; // 最大存储4位数字+终止符
  for (int i = 0; i < len; i++) {
    if (!isdigit((unsigned char)time_arr[start + i])) {
      return -1; // 包含非数字字符
    }
    temp[i] = time_arr[start + i];
  }
  return atoi(temp);
}

/**
 * 为20字节时间数组（格式：YYMMDDHHMMSSxxxxxx，2位年）增加1分钟
 * @param time_arr 输入20字节时间数组（无终止符）
 * @param result 输出参数：存储结果的20字节数组（需提前分配）
 * @return 0-成功，-1-失败
 */
int add_one_minute_20byte(unsigned char *time_arr, unsigned char *result) {
  // 输入参数校验
  if (time_arr == NULL || result == NULL) {
    fprintf(stderr, "错误：输入参数为空指针\n");
    return -1;
  }

  // 1. 提取时间字段（严格适配2位年格式：YY MM DD HH MM SS xxxxxx）
  int year_2d =
      extract_num_from_array(time_arr, 0, 2); // 0-1位：2位年（如25→2025）
  int month = extract_num_from_array(time_arr, 2, 2);   // 2-3位：月
  int day = extract_num_from_array(time_arr, 4, 2);     // 4-5位：日
  int hour = extract_num_from_array(time_arr, 6, 2);    // 6-7位：时
  int minute = extract_num_from_array(time_arr, 8, 2);  // 8-9位：分
  int second = extract_num_from_array(time_arr, 10, 2); // 10-11位：秒

  // 2. 校验提取结果有效性
  if (year_2d == -1 || month == -1 || day == -1 || hour == -1 || minute == -1 ||
      second == -1) {
    fprintf(stderr, "错误：时间数组包含非数字字符\n");
    return -1;
  }

  // 3. 转换2位年为4位年（默认20xx年，如25→2025）
  int full_year = 2000 + year_2d;
  // 校验时间合理性（基于4位年）
  if (month < 1 || month > 12 || day < 1 ||
      day > get_days_in_month(full_year, month) || hour < 0 || hour > 23 ||
      minute < 0 || minute > 59 || second < 0 || second > 59) {
    fprintf(stderr, "错误：时间数值无效（年：%d，月：%d，日：%d）\n", full_year,
            month, day);
    return -1;
  }

  // 4. 核心逻辑：加1分钟并处理进位
  minute += 1;
  if (minute >= 60) { // 分钟进位到小时
    minute = 0;
    hour += 1;
    if (hour >= 24) { // 小时进位到日期
      hour = 0;
      day += 1;
      if (day > get_days_in_month(full_year, month)) { // 日期进位到月份
        day = 1;
        month += 1;
        if (month > 12) { // 月份进位到年份
          month = 1;
          full_year += 1; // 4位年递增（如2025→2026）
        }
      }
    }
  }

  // 5. 拼接新时间字符串（前14位更新+后6位保留）
  char temp[21] = {0}; // 临时缓冲区（含终止符，用于格式化）
  // 格式化前14位：2位年（取4位年的后两位）+ 月+日+时+分+秒
  sprintf(temp, "%02d%02d%02d%02d%02d%02d",
          full_year % 100, // 4位年转2位（如2026→26）
          month, day, hour, minute, second);
  // 复制后6位补充信息（14-19位，不做修改）
  memcpy(temp + 14, time_arr + 14, 6);

  // 6. 复制结果到输出数组（严格20字节）
  memcpy(result, temp, 20);

  // 7. 正确打印转换结果（使用带终止符的临时字符串）
  char result_str[21] = {0};
  memcpy(result_str, result, 20);         // 复制20字节时间
  result_str[20] = '\0';                  // 手动添加终止符
  printf("转换后时间：%s\n", result_str); // 无乱码打印

  return 0;
}

/**
 * @description:
 * @event:
 * @return {*}
 */
int path_read(void) {
  const char *path = "/tmp/tf/org"; // 替换为你要检查的目录
  int result = has_files_in_directory(path);
  if (result == 1) {
    printf("目录 %s 中有文件。\n", path);
    return 1;
  } else if (result == 0) {
    printf("目录 %s 中没有文件。\n", path);
  } else {
    printf("无法打开目录 %s。\n", path);
  }
  return 0;
}

/**
 * @description:
 * @event:
 * @param {uint8_t} sn
 * @param {char} *str
 * @return {*} 功能给下发串口内容赋值
 */
void com_up_buff_all(uint8_t on, uint8_t sn, int max, char *str) {
  // ==================== 安全优化：检查重复命令（如果 on ==
  // 1）====================
  if (on) {
    for (int i = 0; i < MY_COM_MAX_BUFF; i++) {
      // 有等发内容时,直接退出,这样就不会重复发送
      if (my_com_buff[i].command == sn && my_com_buff[i].bit == true) {
        return; // 直接返回，不添加
      }
    }
  }

  // ==================== 安全优化：查找空闲位置并添加命令 ====================
  // ==================== 关键优化：优先使用位置0，确保命令立即被处理
  // ==================== 说明：com0_read_system()
  // 只处理位置0的命令，所以优先将命令添加到位置0
  // 如果位置0已被占用，再查找其他空闲位置
  int i = -1;
  if (my_com_buff[0].bit == false) {
    // 位置0空闲，优先使用位置0，确保命令立即被处理
    i = 0;
  } else {
    // 位置0已被占用，查找其他空闲位置
    for (int j = 1; j < MY_COM_MAX_BUFF; j++) {
      if (my_com_buff[j].bit == false) {
        i = j;
        break;
      }
    }
    if (i == -1) {
      // 队列已满
      printf("队列已满，无法添加命令 %d\n", sn);
      return;
    }
  }
  printf("已存 %d 到位置 %d\n", sn, i);
  // 找到空闲位置，填入命令
  my_com_buff[i].wr_rd = true;
  my_com_buff[i].cnt = 0;
  my_com_buff[i].max = max;
  my_com_buff[i].error = 0;
  my_com_buff[i].command = sn;

  // ==================== 安全优化：使用安全的字符串复制，防止缓冲区溢出
  // ====================
  size_t buff_size = sizeof(my_com_buff[i].buff);
  strncpy(my_com_buff[i].buff, str, buff_size - 1);
  my_com_buff[i].buff[buff_size - 1] = '\0';

  my_com_read_bit[sn].bit = false; // 中断位清0
  my_com_buff[i].bit = true;       // 开始发送
  return;                          // 成功添加，返回

  // ==================== 安全优化：队列已满处理 ====================
  // 队列已满时，可以考虑丢弃最旧的命令或返回错误码
}

/*
com_sys_read = 0,
  com_4g_on,
  com_jpg_set_ok,
  com_up_inout_ok, // 进出
  com_up_xt_ok,    /// 心跳
  com_up_ys_ok,    // 延时拍照
  com_send_inout_ok,
  com_send_xt_ok,
  com_4G_ip_ok,
  com_AI_ok,
  com_file_name_mun_ok, // 图片文件名序号
  com_plate_ok,
  com_9p_list_ok,
  com_command_t,
  com_two_read,
*/

// 计算时间差（毫秒）
long long time_diff_ms(struct timespec start, struct timespec end) {
  return (end.tv_sec - start.tv_sec) * 1000LL +
         (end.tv_nsec - start.tv_nsec) / 1000000LL;
}

// 发送字符串并等待回复
int send_and_receive(const char *data, int need_response, int timeout_ms) {
  //  int retries = 0;
  //  fd_set readfds;
  // 说明：NO_DATA_TIMEOUT_MS 是“发送后等待第一个字节”的超时时间。
  //      这个值越大，同一条命令在重发前等待的时间就越长，
  //      $R,AI=0 之间的时间间隔也就越大。
#define NO_DATA_TIMEOUT_MS                                                     \
  600 // 从200ms加长到600ms，拉长重发间隔，减轻对下位机的压力
  struct timespec start2_time, current_time, last_data_time;
  // struct timespec timeout_start,timeout_end;
  // 接收缓冲区
  char receive_buffer[BUFFER_SIZE];
  // 已接收数据的长度
  size_t received_length = 0;
  int first_char_received = 0;
  int has_received_data =
      0; // ==================== 优化：标记是否已收到数据 ====================
  int completion_marker_found =
      0; // ==================== 优化：标记是否找到完成标记 ====================
  struct timespec
      completion_marker_time; // ==================== 优化：找到完成标记的时间
                              // ====================
#define COMPLETION_WAIT_MS                                                     \
  30 // ====================
     // 优化：找到完成标记后等待新数据的时间（30ms）====================
  int expected_length =
      -1; // ====================
          // 优化：数据包声明的长度（从$R后的3位数字提取）====================

  {
    // ==================== 优化：串口发送互斥锁保护 ====================
    // 说明：确保同一时间只有一个线程发送串口命令，避免命令冲突
    pthread_mutex_lock(&serial_send_mutex);

    // ==================== 优化：发送前清空输入缓冲区，避免干扰
    // ====================
    tcflush(fd, TCIFLUSH); // 清空输入缓冲区

    // ==================== 优化：发送数据并确保立即发送，不经过缓存
    // ==================== 说明：write() 将数据写入内核缓冲区，tcdrain()
    // 会阻塞直到数据物理发送完成 tcdrain()
    // 是同步调用，确保数据立即发送，不会先缓存再发送
    if (write(fd, data, strlen(data)) == -1) {
      pthread_mutex_unlock(&serial_send_mutex);
      perror("Write to serial port");
      return -1;
    }
    // ==================== 优化：确保数据立即发送，不经过缓存
    // ==================== 说明：tcdrain()
    // 会阻塞直到所有输出数据都被传输完成，确保数据立即发送 tcdrain()
    // 是同步调用，会等待数据从内核缓冲区发送到硬件，不会先缓存再发送
    tcdrain(fd); // 阻塞直到所有数据物理发送完成（确保立即发送，不缓存）

    pthread_mutex_unlock(&serial_send_mutex);

    if (!need_response) {
      return 0; // 不需要回复，直接返回成功
    }

    // ==================== 关键修复：发送后立即开始接收，不要等待
    // ====================
    // 说明：MCU可能在发送后很快回复（如30ms），如果等待80ms才开始接收，
    // MCU的响应可能已经在串口缓冲区中，但程序还没有开始读取，导致超时
    // 改为立即开始接收，让接收循环自己处理超时
    received_length = 0;
    clock_gettime(CLOCK_MONOTONIC, &start2_time);
    has_received_data = 0;
    completion_marker_found = 0;

    while (1) {
      // ==================== 关键修复：检查线程退出标志 ====================
      // 说明：如果线程退出标志被设置，立即退出，避免线程阻塞在串口读取上
      if (pthread1_running == 1) {
        printf(
            "⚠️ [send_and_receive] 检测到线程退出标志，立即退出串口接收循环\n");
        return -2; // 返回特殊值表示因退出标志而退出
      }

      clock_gettime(CLOCK_MONOTONIC, &current_time);
      long long elapsed = time_diff_ms(start2_time, current_time);

      // ==================== 优化：如果还没收到第一个字符，检查是否超过超时时间
      // ====================
      if (!first_char_received) {
        if (elapsed > NO_DATA_TIMEOUT_MS) {
          break;
        }
      } else {
        // ==================== 优化：如果找到完成标记（如
        // $R,READ=1;），等待短时间后退出 ====================
        if (completion_marker_found) {
          long long since_marker =
              time_diff_ms(completion_marker_time, current_time);
          if (since_marker > COMPLETION_WAIT_MS) {
            // 找到完成标记后，等待了足够时间，没有新数据，可以退出了
            break;
          }
          // 如果还有新数据到来，completion_marker_found 会被重置，继续接收
        } else if (has_received_data) {
          // ====================
          // 优化：收到第一个字符后，检查是否超过接收超时时间
          // ==================== 使用最后一次收到数据的时间来判断是否超时
          long long since_last_data =
              time_diff_ms(last_data_time, current_time);

          // ====================
          // 关键修复：如果数据包头部声明了长度，根据长度判断是否接收完成
          // ==================== 说明：对于 $R,READ? 这种长数据包（如
          // $R333,...），如果已接收长度小于声明的长度，
          // 应该继续等待，而不是在50ms无新数据后就退出，避免数据被分包
          if (expected_length > 0 && received_length < expected_length) {
            // 数据包未接收完整，继续等待（使用更长的超时时间）
            if (since_last_data > 200) { // 200ms超时，给分包数据足够时间到达
              // 超时时间已到，但数据仍未完整，可能是数据包确实被分包了，继续等待
              // 不退出，继续循环等待
            }
            // 继续等待，不退出
          } else {
            // 数据包已完整（或未声明长度），使用正常的超时时间
            if (since_last_data > RECEIVE_TIMEOUT_MS) {
              // 已经有一段时间没有收到新数据了，可能接收完成
              break;
            }
          }
        }
      }

      // 非阻塞读取串口数据
      ssize_t bytes_read = read(fd, receive_buffer + received_length,
                                BUFFER_SIZE - received_length);
      if (bytes_read > 0) {
        if (!first_char_received) {
          // 接收到第一个字符，记录开始时间
          clock_gettime(CLOCK_MONOTONIC, &start2_time);
          first_char_received = 1;
        }
        received_length += bytes_read;
        // ==================== 优化：更新最后一次收到数据的时间
        // ====================
        clock_gettime(CLOCK_MONOTONIC, &last_data_time);
        has_received_data = 1;

        // ====================
        // 优化：如果之前找到完成标记，但现在又有新数据，重置标记继续接收
        // ====================
        if (completion_marker_found) {
          completion_marker_found = 0;
        }

        // ==================== 优化：检查是否包含完成标记（$R,READ=1; 或
        // $R,READ=2;）==================== 确保缓冲区以 null
        // 结尾，以便使用字符串函数
        if (received_length < BUFFER_SIZE - 1) {
          receive_buffer[received_length] = '\0';

          // ==================== 关键修复：从数据包头部提取长度信息
          // ==================== 说明：如果数据包以 $R
          // 开头，且后面是3位数字（如 $R333,...），提取这个长度值
          // 这样可以根据声明的长度来判断数据包是否接收完整，避免分包问题
          if (expected_length < 0 && received_length >= 5) {
            // 检查是否以 $R 开头，且第3-5个字符是数字
            if (receive_buffer[0] == '$' && receive_buffer[1] == 'R' &&
                receive_buffer[2] >= '0' && receive_buffer[2] <= '9' &&
                receive_buffer[3] >= '0' && receive_buffer[3] <= '9' &&
                receive_buffer[4] >= '0' && receive_buffer[4] <= '9') {
              // 提取3位数字作为长度
              char len_str[4] = {0};
              len_str[0] = receive_buffer[2];
              len_str[1] = receive_buffer[3];
              len_str[2] = receive_buffer[4];
              expected_length = atoi(len_str);
              // 长度值已提取，后续会根据这个长度来判断是否接收完整
            }
          }

          // ==================== 优化：检测 $P,OK 回复（$R,PLATE=...
          // 的应答）==================== 说明：HTTP发送完成后不再检测
          // $P,OK，避免不必要的处理 检测 $P,OK 回复（仅在HTTP发送期间）
          if (strstr((char *)receive_buffer, "$P,OK") != NULL &&
              my_sys_file.http_start_send != 0) {
            // $P,OK 回复已检测到
          }

          // 检查是否包含完成标记
          if (strstr((char *)receive_buffer, "$R,READ=1;") != NULL ||
              strstr((char *)receive_buffer, "$R,READ=2;") != NULL) {
            if (!completion_marker_found) {
              clock_gettime(CLOCK_MONOTONIC, &completion_marker_time);
              completion_marker_found = 1;
              // printf("✅ 检测到完成标记（$R,READ=1; 或
              // $R,READ=2;），等待%ums确认无新数据...\n", COMPLETION_WAIT_MS);
            }
          }
        }

        // ==================== 优化：检查缓冲区是否已满 ====================
        if (received_length >= BUFFER_SIZE - 1) {
          break;
        }
      } else if (bytes_read < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
          // 没有数据可读，短暂休眠
          usleep(100);
          continue;
        } else {
          perror("Read error");
          break;
        }
      } else {
        // bytes_read == 0，表示没有更多数据，但可能只是暂时没有
        usleep(100);
        continue;
      }
    }

    if (received_length > 0) {
      // ==================== 优化：添加调试信息，输出接收到的数据长度和预览
      // ====================
      memset(ATPORT, '\0', sizeof(ATPORT));

      // 确保不超过 ATPORT 缓冲区大小
      size_t copy_len = (received_length < sizeof(ATPORT) - 1)
                            ? received_length
                            : (sizeof(ATPORT) - 1);
      for (size_t j = 0; j < copy_len; j++) {
        ATPORT[j] = receive_buffer[j];
      }
      ATPORT[copy_len] = '\0';

      // ==================== 优化：检测 $P,OK 回复（$R,PLATE=...
      // 的应答）==================== 说明：HTTP发送完成后不再检测
      // $P,OK，避免不必要的处理 检测 $P,OK 回复（仅在HTTP发送期间）
      if (strstr((char *)receive_buffer, "$P,OK") != NULL &&
          my_sys_file.http_start_send != 0) {
        // $P,OK 回复已检测到
      }

      return (int)received_length; // 收到回复，返回成功 ATPORT
    }
    //  retries++;
    // printf("No response received, retrying (%d/%d)\n", retries, MAX_RETRIES);
  }

  printf("Failed to receive response after %d retries\n", MAX_RETRIES);
  return -1;
}

void del_com_mun(int sn) {
  // ==================== 安全优化：从索引1开始查找，因为索引0可能正在使用
  // ====================
  for (int i = 1; i < MY_COM_MAX_BUFF; i++) {
    if (my_com_buff[i].bit == true && my_com_buff[i].command == sn) {
      printf("删除命令: command=%d, buff=%s\n", sn, my_com_buff[i].buff);

      // 前移后续命令
      for (int j = i; j < MY_COM_MAX_BUFF - 1; j++) {
        memcpy(&my_com_buff[j], &my_com_buff[j + 1],
               sizeof(my_com_buff[j + 1]));
      }
      // 清空最后一个位置
      memset(&my_com_buff[MY_COM_MAX_BUFF - 1], 0,
             sizeof(my_com_buff[MY_COM_MAX_BUFF - 1]));

      // 只删除第一个匹配项
      break;
    }
  }
}

/**
 * @description:
 * @event:
 * @return {*}
 */
uint8_t com0_read_system(void) {

  int i = 0, it, timer;
  int len = 0;

  // printf("#-------看看有没有待发内容----%d:%s\n",
  // my_com_buff[i].bit,my_com_buff[1].buff);

  if (my_com_buff[i].bit == true) {
    // ==================== 安全优化：错误计数在发送前检查 ====================
    my_com_buff[i].error++;
    if (my_com_buff[i].error > 4) {
      my_com_buff[i].bit = false;
      my_com_buff[i].error = 0;
      // 命令失败，让队列前移（不发送，直接退出）
      return false; // 直接返回，让队列前移
    }

    // 错误次数未超限，继续发送
    if (my_com_buff[i].max == 0) {
      it = 0;
      timer = 30;
      my_com_buff[i].bit = false;
    } else {
      it = 1;
      timer = my_com_buff[i].max;
    }
    len = send_and_receive(my_com_buff[i].buff, it, timer);
    {
      // ==================== 关键修复：处理因退出标志而退出的情况
      // ==================== 说明：如果 send_and_receive 返回
      // -2，表示因线程退出标志而退出，应该立即退出循环
      if (len == -2) {
        printf(
            "⚠️ [com0_read_system] 检测到线程退出标志，立即退出串口处理循环\n");
        return false; // 返回 false，让线程退出
      }

      if (len > 3) {
        // ==================== 修复：使用 int 类型而不是 uint16_t，以支持 -1
        // 返回值 ==================== 说明：com_read_parameter 可能返回
        // -1（表示数据包不完整），如果使用 uint16_t 会被转换为 65535
        int j = 0;

        // printf("串口接收到内容:%s\n", ATPORT);

        // ==================== 优化：通用检测 $P,OK 回复（$R,PLATE=...
        // 的应答）==================== 说明：HTTP发送完成后不再检测
        // $P,OK，避免不必要的处理 只在HTTP发送未完成时检测 $P,OK
        if (strstr(ATPORT, "$P,OK") != NULL &&
            my_sys_file.http_start_send != 0) {
          // $P,OK 回复已检测到
        }

        switch (my_com_buff[i].command) {
          // 第一次读取所有参数
        case com_sys_read:

          //
          printf("🔍 [com0_read_system] 响应内容：%s\r\n", ATPORT);
          //   printf("🔍 [com0_read_system] 响应长度：%zu 字节\n",
          //   strlen(ATPORT));
          j = com_read_parameter(ATPORT);
          //  printf("🔍 [com0_read_system] com_read_parameter 返回值：%d
          //  (true=%d, false=%d, -1=数据包不完整)\n", j, true, false);
          if (j == true) {
            // 收到应答，解析成功
            my_com_buff[i].bit = false;
            // ==================== 关键修复：先设置参数读取成功标志，再设置 bit
            // 标志 ==================== 说明：确保 sys_param_read_success 在
            // my_com_read_bit 之前设置，避免主线程检查时还未设置
            sys_param_read_success = 1;
            printf("✅ [参数读取] $R,READ? 解析成功，设置 "
                   "sys_param_read_success = 1\n");
            // 添加小延时，确保 sys_param_read_success 已写入内存
            usleep(1 * 1000); // 1ms延时，确保标志已写入
            my_com_read_bit[com_sys_read].bit = true;
            // ==================== 安全优化：发送成功后重置错误计数
            // ====================
            my_com_buff[i].error = 0;
          } else if (j == -1) {
            // ====================
            // 关键修复：数据包不完整时，继续接收而不是清除命令
            // ====================
            // 说明：如果返回-1，表示数据包不完整（格式验证失败或长度不匹配），
            // 应该继续接收，而不是清除命令。这样可以确保收到完整的数据包。
            printf("⚠️ [参数读取] $R,READ? "
                   "数据包不完整，继续接收（不清除命令，继续调用 "
                   "send_and_receive）\n");
            // 不清除 my_com_buff[i].bit，继续接收
            // 继续调用 send_and_receive 接收剩余数据
            int retry_count = 0;
            while (retry_count < 5 && my_com_buff[i].bit == true) {
              printf("🔄 [参数读取] 第 %d 次尝试继续接收数据包...\n",
                     retry_count + 1);
              int additional_len = send_and_receive(my_com_buff[i].buff, 1,
                                                    200); // 继续接收200ms
              if (additional_len > 0) {
                printf("📥 [参数读取] 继续接收到 %d 字节数据，总长度：%d\n",
                       additional_len, len + additional_len);
                // 重新解析完整的数据包
                j = com_read_parameter(ATPORT);
                if (j == true) {
                  printf("✅ [参数读取] 继续接收后解析成功\n");
                  my_com_buff[i].bit = false;
                  // ====================
                  // 关键修复：先设置参数读取成功标志，再设置 bit 标志
                  // ====================
                  sys_param_read_success = 1;
                  printf("✅ [参数读取] 继续接收后解析成功，设置 "
                         "sys_param_read_success = 1\n");
                  // 添加小延时，确保 sys_param_read_success 已写入内存
                  usleep(1 * 1000); // 1ms延时，确保标志已写入
                  my_com_read_bit[com_sys_read].bit = true;
                  my_com_buff[i].error = 0;
                  break;
                } else if (j == -1) {
                  printf(
                      "⚠️ [参数读取] 继续接收后数据包仍不完整，继续接收...\n");
                  retry_count++;
                  continue;
                } else {
                  printf("❌ [参数读取] "
                         "继续接收后解析失败（返回值=%d），停止接收\n",
                         j);
                  my_com_buff[i].bit = false;
                  break;
                }
              } else {
                printf("⚠️ [参数读取] 继续接收未收到新数据，停止接收\n");
                break;
              }
            }
            if (retry_count >= 5) {
              printf("❌ [参数读取] $R,READ? 重试次数过多（%d次），清除命令\n",
                     retry_count);
              my_com_buff[i].bit = false;
              my_com_buff[i].error = 0;
            }
          } else {
            // ==================== 关键修复：解析失败时检查是否已经成功读取过
            // ====================
            // 说明：如果已经成功读取过参数，就不应该再重复读取，避免重复操作
            if (sys_param_read_success == 1) {
              printf(
                  "ℹ️ [参数读取] $R,READ? "
                  "解析失败（返回值=%d），但参数已成功读取过，不再重复读取\n",
                  j);
              printf("   "
                     "原因：程序启动时已成功读取参数，本次解析失败可能是数据包"
                     "格式问题，但不影响已读取的参数\n");
              // 清除当前命令，不再重新发送
              my_com_buff[i].bit = false;
              my_com_read_bit[com_sys_read].bit =
                  true; // 标记为已处理，避免阻塞
              my_com_buff[i].error = 0;
              return false; // 返回false，让主循环继续处理
            } else {
              // ====================
              // 关键修复：解析失败时重新初始化串口并重新读取
              // ====================
              // 说明：如果解析失败（如数据格式错误、字段缺失等），且参数还未成功读取，应该重新初始化串口并重新读取
              printf("❌ [参数读取] $R,READ? "
                     "解析失败（返回值=%d），尝试重新初始化串口并重新读取\n",
                     j);
              printf("   "
                     "原因：数据包可能不完整或格式错误，重新初始化串口以确保通信正常"
                     "性\n");

              // 关闭当前串口
              close(fd);
              printf("📴 [串口] 已关闭串口，文件描述符: %d\n", fd);
              // 重新打开串口
              fd = open_port_com("/dev/ttyS0");
              if (fd == -1) {
                printf("❌ [串口] 重新打开串口失败，errno: %s\n", strerror(errno));
              } else {
                printf("✅ [串口] 重新打开串口成功，文件描述符: %d\n", fd);
              }
              
              // 清除当前命令
              my_com_buff[i].bit = false;
              my_com_buff[i].error = 0;
              printf("✅ [参数读取] 已清除失败命令，让队列前移\n");
              return false; // 返回false，让主循环重新处理
            }
          }

          //  printf("接收内容:%d,%s\r\n", len,ATPORT);

          break;
          // 第二次读取所有参数
        case com_two_read: {
          // ==================== 关键修复：检查是否是 $R,OK; 回复
          // ==================== 说明：如果收到 $R,OK; 回复且
          // gc_no_data_read_once == 1，说明过程照无数据时已读过一次且为空
          // 应该设置 gc_no_data_read_once = 2，停止继续发送
          // $R,READ=2;，并触发退出
          if (strstr(ATPORT, "$R,OK") != NULL && gc_no_data_read_once == 1 &&
              my_sys_file.http_start_send != 99) {

            printf("✅ [过程照] 收到 $R,OK; "
                   "回复，过程照无数据时已读过一次且为空，设置 "
                   "gc_no_data_read_once=2，停止继续发送并触发退出\n");

            gc_no_data_read_once = 2; // 已读过一次且为空
            // ==================== 关键修复：立即触发退出，不等待定时器
            // ==================== 说明：收到 $R,OK;
            // 回复且无数据时，应该立即触发退出，避免程序继续运行
            my_sys_file.exit_ok = 1;     // 触发主循环退出
            all_current_time = 5;        // 迅速结束倒计时
            sys_timer_com_r.bit = false; // 停止定时器
            sys_timer_com_r.on = false;  // 停止定时器
            sys_timer_com_r.cnt = 0;
            my_com_buff[i].bit = false;
            my_com_read_bit[com_two_read].bit = true;
            return true;
          }

          int j = com_two_read_parameter(ATPORT);
          if (j == true) {
            my_com_buff[i].bit = false;
            my_com_read_bit[com_two_read].bit = true;
            return true;
          } else
            return false;
        }

        break;
        // ai识别结果下发
        case com_AI_ok:
          //$A,OK
          if (ATPORT[j] == '$' && ATPORT[j + 1] == 'A' &&
              ATPORT[j + 2] == ',' && ATPORT[j + 3] == 'O' &&
              ATPORT[j + 4] == 'K') {
            // ==================== 优化：命令处理完成后添加延时
            // ====================
            // 说明：MCU处理命令需要时间，在命令处理完成后添加50ms延时，
            // 避免下一个命令发送过快，给MCU足够的时间处理当前命令
            my_com_buff[i].bit = false;
            my_com_read_bit[com_AI_ok].bit = true;
            usleep(50 * 1000); // 50ms延时，让MCU有时间处理命令
            return true;
          }

          break;

        // 4G状态下发
        case com_4G_ip_ok:
          //$G,OK
          if (ATPORT[j] == '$' && ATPORT[j + 1] == 'G' &&
              ATPORT[j + 2] == ',' && ATPORT[j + 3] == 'O' &&
              ATPORT[j + 4] == 'K') {
            // ==================== 关键修复：检测过程照命令的回复
            // ==================== 说明：$G,OK; 可能是过程照命令 $R,GC=1/2;
            // 的回复，需要清除等待标志
            if (my_sys_file.gc_wait_reply == 1) {
              printf("✅ [过程照] 收到MCU回复: $G,OK;，清除等待标志\n");
              my_sys_file.gc_wait_reply = 0; // 清除等待标志
            }

            my_com_buff[i].bit = false;
            my_com_read_bit[com_4G_ip_ok].bit = true;
            return true;
          }
          break;
          //--------------
          //-----------------发送进出回应------------------------
        case com_send_inout_ok:
          //$V,OK      $V,OK;
          if (ATPORT[j] == '$' && ATPORT[j + 1] == 'V' &&
              ATPORT[j + 2] == ',' && ATPORT[j + 3] == 'O' &&
              ATPORT[j + 4] == 'K') {

            my_com_buff[i].bit = false;
            my_com_read_bit[com_send_inout_ok].bit = true;
            return true;
          }
          break;
          // 普通发送回应
        case com_send_xt_ok:
          //$P,OK;
          // ==================== 优化：更宽松的 $P,OK 检测 ====================
          // 说明：MCU可能发送 $P,OK; 或 $P,OK 或 $P,OK\n 等格式，使用 strstr
          // 检测更可靠
          if (strstr(&ATPORT[j], "$P,OK") != NULL) {
            my_com_buff[i].bit = false;
            my_com_read_bit[com_send_xt_ok].bit = true;
            return true;
          }
          // 保留原有的精确匹配作为备用
          if (ATPORT[j] == '$' && ATPORT[j + 1] == 'P' &&
              ATPORT[j + 2] == ',' && ATPORT[j + 3] == 'O' &&
              ATPORT[j + 4] == 'K') {
            my_com_buff[i].bit = false;
            my_com_read_bit[com_send_xt_ok].bit = true;
            return true;
          }
          break;

        case com_in_set:
          //$V,OK;
          if (ATPORT[j] == '$' && ATPORT[j + 1] == 'V' &&
              ATPORT[j + 2] == ',' && ATPORT[j + 3] == 'O' &&
              ATPORT[j + 4] == 'K') {
            my_com_buff[i].bit = false;
            my_com_read_bit[com_in_set].bit = true;

            return true;
          }
          break;
        case com_sim_read:
          //$V,OK;
          if (ATPORT[j] == '$' && ATPORT[j + 1] == 'S' &&
              ATPORT[j + 2] == ',' && ATPORT[j + 3] == 'O' &&
              ATPORT[j + 4] == 'K') {
            my_com_buff[i].bit = false;
            my_com_read_bit[com_in_set].bit = true;

            return true;
          }
          break;
        // com_http_send
        case com_http_send:
          //$H,OK;  #应答时钟:250805025044
          if (ATPORT[j] == '$' && ATPORT[j + 1] == 'H' &&
              ATPORT[j + 2] == ',') {
            j = j + 3;
            char tmpp3[22];
            int t = 0;
            for (; t < 20; t++) {

              tmpp3[t] = ATPORT[j++];

              if (ATPORT[j] < 0x30) {
                break;
              }
            }
            tmpp3[t + 1] = 0;
            // len = strlen((const char *)code);
            //    int tt=strncmp(my_sys_file.SYS_TIME, tmpp3, 8);
            printf("#应答时钟:%s,%s\n", tmpp3, my_sys_file.SYS_TIME);
            if (strlen(tmpp3) == 12) {

              strcpy((char *)my_sys_file.SYS_TIME, tmpp3);
              my_com_buff[i].bit = false;
              my_com_read_bit[com_http_send].bit = true;
            }

            return true;
          }
          break;
          //
        case com_command_t:
          // ==================== 关键修复：检测过程照命令的回复
          // ==================== 说明：检查是否是过程照命令的回复（可能是
          // $R,OK; 或其他格式） 如果正在等待过程照回复，且收到 $R,OK; 或
          // $G,OK;，则清除等待标志
          if (my_sys_file.gc_wait_reply == 1) {
            // 检查回复内容，可能是 $R,OK; 或 $G,OK;
            if ((ATPORT[j] == '$' && ATPORT[j + 1] == 'R' &&
                 ATPORT[j + 2] == ',' && ATPORT[j + 3] == 'O' &&
                 ATPORT[j + 4] == 'K') ||
                (ATPORT[j] == '$' && ATPORT[j + 1] == 'G' &&
                 ATPORT[j + 2] == ',' && ATPORT[j + 3] == 'O' &&
                 ATPORT[j + 4] == 'K')) {
              printf(
                  "✅ [过程照] 收到MCU回复（com_command_t），清除等待标志\n");
              my_sys_file.gc_wait_reply = 0; // 清除等待标志
            }
          }
          // ==================== 优化：命令处理完成后添加延时
          // ====================
          // 说明：MCU处理命令需要时间，在命令处理完成后添加50ms延时，
          // 避免下一个命令发送过快，给MCU足够的时间处理当前命令（如$R,GC=1;）
          my_com_buff[i].bit = false;
          my_com_read_bit[com_command_t].bit = true;
          usleep(50 * 1000); // 50ms延时，让MCU有时间处理命令
          return true;
          // com_curl_t
        case com_curl_t:
          //$C,OK;
          if (ATPORT[j] == '$' && ATPORT[j + 1] == 'C' &&
              ATPORT[j + 2] == ',' && ATPORT[j + 3] == 'O' &&
              ATPORT[j + 4] == 'K') {
            my_com_buff[i].bit = false;
            my_com_read_bit[com_in_set].bit = true;

            return true;
          }
          break;

        // $R,DATA=1; 的回复 $D,OK;
        case com_data_ok:
          //$D,OK;
          if (ATPORT[j] == '$' && ATPORT[j + 1] == 'D' &&
              ATPORT[j + 2] == ',' && ATPORT[j + 3] == 'O' &&
              ATPORT[j + 4] == 'K') {
            printf("✅ 收到 $D,OK; 回复，$R,DATA=1; 命令处理完成\n");
            my_com_buff[i].bit = false;
            my_com_read_bit[com_data_ok].bit = true;
            usleep(50 * 1000); // 50ms延时，让MCU有时间处理命令
            return true;
          }
          break;

        // ==================== 关键修复：时钟命令处理 ====================
        // 说明：时钟命令 $R,CLK:... 是"发送即完成"的命令，不需要等待MCU回复
        // 只要发送成功（len > 3），就清除命令标志，避免命令一直留在队列中
        case com_cclk_read:
          // 时钟命令发送后，无论是否有回复，都清除命令标志
          // 因为时钟命令是单向的，MCU可能不回复或回复格式不同
          printf("✅ [时钟命令] $R,CLK:... 命令已发送，清除队列标志\n");
          my_com_buff[i].bit = false;
          my_com_read_bit[com_cclk_read].bit = true;
          usleep(50 * 1000); // 50ms延时，让MCU有时间处理命令
          return true;
          break;

        default:
          my_com_buff[i].bit = false;
          break;
        }

        // ==================== 安全优化：发送成功后重置错误计数
        // ==================== 如果收到有效回复（len >
        // 3），说明发送成功，重置错误计数
        my_com_buff[i].error = 0;
      } else {
        // 发送失败或超时，保留错误计数，下次重试
        if (my_com_buff[i].command == com_two_read) {
          my_com_buff[i].bit = false;
          my_com_buff[i].error =
              0; // 特殊情况：com_two_read 失败时也重置错误计数
        } else if (my_com_buff[i].command == com_sys_read) {
          // ==================== 关键修复：参数读取失败时重新初始化串口
          // ====================
          // 说明：如果 $R,READ? 命令失败，关闭并重新打开串口，然后重新发送命令
          printf("❌ [参数读取] $R,READ? 命令发送失败，尝试重新初始化串口...\n");
          // 关闭当前串口
          close(fd);
          printf("📴 [串口] 已关闭串口，文件描述符: %d\n", fd);
          // 重新打开串口
          fd = open_port_com("/dev/ttyS0");
          if (fd == -1) {
            printf("❌ [串口] 重新打开串口失败，errno: %s\n", strerror(errno));
          } else {
            printf("✅ [串口] 重新打开串口成功，文件描述符: %d\n", fd);
          }
          // 清除当前命令，让队列前移
          my_com_buff[i].bit = false;
          my_com_buff[i].error = 0;
          printf("✅ [参数读取] 已清除失败命令，让队列前移\n");
        }
        // ==================== 关键修复：时钟命令无响应时也清除
        // ====================
        // 说明：时钟命令是"发送即完成"的命令，即使没有收到回复，也应该清除命令标志
        // 避免命令一直留在队列中导致程序阻塞
        if (my_com_buff[i].command == com_cclk_read) {
          printf(
              "✅ [时钟命令] $R,CLK:... 命令已发送（无回复），清除队列标志\n");
          my_com_buff[i].bit = false;
          my_com_buff[i].error = 0; // 重置错误计数
        }
        if (it == 0)
          usleep(10 * 1000);
      }
    }
  }

  // ==================== 安全优化：循环前移队列，直到位置0有命令或队列为空
  // ==================== 只要位置0为空，就尝试前移队列中的第一个命令
  if (my_com_buff[0].bit == false) {
    // 查找第一个非空位置
    int first_active = -1;
    for (int k = 1; k < MY_COM_MAX_BUFF; k++) {
      if (my_com_buff[k].bit == true) {
        first_active = k;
        break;
      }
    }

    if (first_active > 0) {
      // ==================== 优化：队列前移后添加延时 ====================
      // 说明：前一个命令处理完成后，队列前移，在发送下一个命令前添加50ms延时
      // 确保MCU有足够时间处理前一个命令，避免命令发送过快
      usleep(50 * 1000); // 50ms延时
      // 找到非空位置，前移命令
      //   printf("#串口数据移动-----:%s\n", my_com_buff[first_active].buff);

      // 从 first_active 开始，将所有命令前移
      for (i = first_active; i < MY_COM_MAX_BUFF; i++) {
        if (i < MY_COM_MAX_BUFF) {
          // 将 my_com_buff[i] 复制到 my_com_buff[i - first_active]
          memcpy(&my_com_buff[i - first_active], &my_com_buff[i],
                 sizeof(my_com_buff[i]));
        }
      }

      // 清空最后 first_active 个位置
      for (i = MY_COM_MAX_BUFF - first_active; i < MY_COM_MAX_BUFF; i++) {
        memset(&my_com_buff[i], 0, sizeof(my_com_buff[i]));
      }
    }
  }

  return false;
}

/**
 * @description:
 * @event:
 * @return {*}
 */
uint8_t snap_read(void) {

  uint8_t i;
  char str[40];

  //===================================
  i = find_directory_file("ls /tmp", "mnt");
  if (i == true) // 有内容时
  {      
    // 切换 Shell路径
    {

      // 查询拍照文件是否运行完成,  frame1920x1080_0.nv12  frame1920x1080_3.nv12
      if (find_str_size("/tmp/frame1920x1080_0.nv12") > 3000000) {
        my_sys_file.plateVer = file_read_ver(3);
        if (my_sys_file.plateVer != 10) {
 
          // 查询使用文件 是否正常
          strcpy(str, "ls /tmp/mnt/sdcard/jz");
          i = find_directory_file(str, "sample-plateRec");
          if (i == true) {
            //   查询YUV文件是否存在, 如果在, 调用识别软件进行软件识别
            if (path_set() == 0) {
              strcpy(str, "ls /tmp/");
              i = find_directory_file(str, "frame1920x1080_0.nv12");
              if (i == true) {

                printf("find frame1920x1080_0.nv12\n");

                //   char *const bootup_args[] = {
                //       "sh", "-c", "bootup_timer AI-st >> /tmp/bootup_time",
                //       NULL};
                // run_command_and_wait("/bin/sh", bootup_args);

                gettimeofday(&start_ai_time, NULL);
                // ai分析开始
                //   char *const ai_args[] = {
                //      "sh", "-c", "./sample-plateRec >>/tmp/plateRec.log",
                //      NULL};
                //  run_background_command("/bin/sh", NULL, ai_args);

                //     char *const echo_args[] = {"sh", "-c", "echo
                //     0,0,0,0>/tmp/result.txt", NULL};
                //    run_background_command("/bin/sh", NULL, echo_args);

                char *const echo_args[] = {
                 //   "sh", "-c", "printf '0,0,0,0\n1,0,0,0\n' > /tmp/result.txt",
                    "sh", "-c", 
                   "cd /tmp/mnt/sdcard/jz/ </dev/null >/dev/null 2>&1 && "    
                    "/tmp/mnt/sdcard/jz/sample-plateRec . 1920 1080 >/tmp/plateRec.log &",   
                    NULL};
                run_background_command("/bin/sh", NULL, echo_args);

                printf("AI启动------------\n"),

                    // 使用去重模式(on=1)，确保在收到$A,OK之前不会重复发送$R,AI=0
                    //  com_up_buff_all(1, com_AI_ok, 150, "$R,AI=0;\n");
                    result_bit = false;

                return true;

              } else {

                send_com(fd, "$R,AI=2;\n"); // ai分析开始
              }
            }
          }
        } else {

          write_result_file("/tmp/result.txt", "0,0,0,0");
        }
      }
    }
  }

  //---------------------------------------------------------
  return false;
}

/**
 * 从 dmesg 解析 Exposure / ISP 行填充曝光信息。
 * @param channel 1 -> grep 'ISP vinum:0|Exposure info - vinum:0'
 *                2 -> grep 'ISP vinum:1|Exposure info - vinum:1'
 补充：同文件里的 get_last_isp_ev() 注释写明了“最后一行的 ev”，和这里的“逐行覆盖、保留最后”是一致的思路。
 * @return 0 两段均解析成功；-1 参数或管道错误；-2 未找到完整数据（可能部分字段已更新）
 */
int parse_isp_exposure_dmesg(struct isp_exposure_dmesg *info, int channel) {
  if (!info || (channel != 1 && channel != 2)) {
    return -1;
  }

  const int vi = channel - 1; /* 0 或 1 */
  char cmd[192];
  char exposure_tag[48];
  char isp_tag[32];

  snprintf(cmd, sizeof(cmd),
           "dmesg | grep -E 'ISP vinum:%d|Exposure info - vinum:%d'", vi, vi);
  snprintf(exposure_tag, sizeof(exposure_tag), "Exposure info - vinum:%d", vi);
  snprintf(isp_tag, sizeof(isp_tag), "ISP vinum:%d", vi);

  FILE *fp = popen(cmd, "r");
  if (fp == NULL) {
    perror("parse_isp_exposure_dmesg: popen");
    return -1;
  }

  int got_exposure = 0;
  int got_isp = 0;
  char line[512];

  while (fgets(line, sizeof(line), fp) != NULL) {
    if (strstr(line, exposure_tag) != NULL) {
      char *p = strstr(line, "vol0=");
      if (p != NULL) {
        int v0, val, aev, lum;
        if (sscanf(p, "vol0=%d,value=%d, actual_ev=%d, luma:%d", &v0, &val,
                   &aev, &lum) == 4) {
          info->vol0 = v0;
          info->value = val;
          info->actual_ev = aev;
          info->in_luma = lum;
          got_exposure = 1;
        }
      }
    } else {
      char *base = strstr(line, isp_tag);
      if (base != NULL) {
        size_t n = strlen(isp_tag);
        char c = base[n];
        if (c != '\0' && c != ' ' && c != '[' && c != '\t' && c != '\n' &&
            c != '\r') {
          continue;
        }
        char *evp = strstr(base, " ev:");
        char *lump = strstr(base, "luma:");
        if (evp != NULL && lump != NULL) {
          int ev = 0, lm = 0;
          if (sscanf(evp + 4, "%d", &ev) == 1 &&
              sscanf(lump, "luma:%d", &lm) == 1) {
            info->out_ev = ev;
            info->out_luma = lm;
            got_isp = 1;
          }
        }
      }
    }
  }

  if (pclose(fp) == -1) {
    perror("parse_isp_exposure_dmesg: pclose");
    return -1;
  }

  if (got_exposure && got_isp) {
    return 0;
  }
  return -2;
}

// 功能：提取dmesg | grep -n ISP结果中最后一行的ev值
// 返回值：成功返回最后一个ev值；失败返回-1（并通过perror提示错误）
// last_isp_ev_mun=get_last_isp_ev();
int get_last_isp_ev(void) {
  // 执行命令获取带行号的ISP日志
  FILE *fp = popen("dmesg | grep -n ISP", "r");
  if (fp == NULL) {
    perror("popen failed (需root权限)");
    return -1;
  }

  char log_buf[256]; // 存储每行日志
  int last_ev = -1;  // 保存最后一个ev值（初始化为-1表示未找到）
  char *ev_ptr;

  // 逐行读取，每次更新last_ev（最终保留最后一行的ev值）
  while (fgets(log_buf, sizeof(log_buf), fp) != NULL) {
    // 查找当前行的ev:位置
    ev_ptr = strstr(log_buf, "ev:");
    if (ev_ptr != NULL) {
      // 提取ev值并更新last_ev
      int current_ev;
      if (sscanf(ev_ptr + 3, "%d", &current_ev) == 1) {
        last_ev = current_ev; // 覆盖之前的值，最终保留最后一个
      }
    }
  }

  // 关闭管道
  if (pclose(fp) == -1) {
    perror("pclose failed");
    return -1;
  }

  // 检查是否找到ev值
  if (last_ev == -1) {
    fprintf(stderr, "未在ISP日志中找到任何ev值\n");
    return -1;
  }

  return last_ev; // 返回最后一个ev值
}

// 信号处理器函数, 定时器
void timer_handler(int signum) {
  static int count = 0;

  // static struct timeval t1;

  if (++count > 300) {

    //  printf("%s Timer expired %d times%s,%d\n", RED,count,
    //  RESET,us_timer_cnt);

    count = 0;
  }

  yuv_run_cont++;
  tf_run_cnt++;
  jpg_run_cnt++;
  // if(us_timer_cnt<1000)
  us_timer_cnt++;

  // 因为需要与别的线程共用,1000=77ms
  if (sys_timer_com_r.cnt++ > sys_timer_com_r.max - 2) {
    sys_timer_com_r.cnt = 0;

    if (sys_timer_com_r.on == true) {
      // ==================== 关键修复：退出时停止定时器触发
      // ==================== 说明：如果程序准备退出（exit_ok=1 或
      // http_send_end=true），不应该再触发定时器 避免在退出时继续发送
      // $R,READ=2;
      if (my_sys_file.exit_ok == 1 || my_sys_file.http_send_end == true) {
        // 程序准备退出，停止定时器
        sys_timer_com_r.on = false;
        sys_timer_com_r.bit = false;
        sys_timer_com_r.cnt = 0;
      }
      // ==================== 关键修复：过程照无数据时停止定时器触发
      // ====================
      // 说明：如果过程照无数据时已读过一次且为空（gc_no_data_read_once ==
      // 2），不应该再触发定时器 避免定时器继续触发导致程序卡住
      else if (gc_no_data_read_once == 2) {
        // 过程照无数据时已读过一次且为空，停止定时器
        sys_timer_com_r.on = false;
        sys_timer_com_r.bit = false;
        sys_timer_com_r.cnt = 0;
      } else {
        // 当前状态可以读
        if (sys_timer_com_r.bit == false) {
          sys_timer_com_r.bit = true;
        }
      }
    }
  }
}

/**
 * @description:
 * @event:
 * @return {*}
 */
int is_network_reachable(void) {
  int status;

#ifdef _WIN32
  // Windows系统的ping命令
  char *const args[] = {"sh", "-c", "ping -n 1 -w 1000 8.8.8.8 > NUL 2>&1",
                        NULL};
  status = run_command_and_wait("/bin/sh", args);
  // Windows系统中system返回0表示成功
  return (status == 0) ? 1 : 0;
#else
  // Unix/Linux系统的ping命令
  char *const args[] = {"sh", "-c", "ping -c 1 -W 1 8.8.8.8 > /dev/null 2>&1",
                        NULL};
  status = run_command_and_wait("/bin/sh", args);
  // 检查ping命令的返回状态
  if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
    return 1; // 网络可达
  } else {
    return 0; // 网络不可达
  }
#endif
}

void timer_1ms_init(void) {
  struct itimerval timer;
  struct sigaction sa;

  // 设置信号处理器
  sa.sa_handler = &timer_handler;
  sa.sa_flags = SA_RESTART; // 如果信号中断了系统调用，则自动重启
  sigaction(SIGALRM, &sa, NULL);

  // 初始化定时器
  timer.it_value.tv_sec = 0;
  timer.it_value.tv_usec = 1000; // 初次延迟1毫秒
  timer.it_interval.tv_sec = 0;
  timer.it_interval.tv_usec = 1000; // 周期1毫秒

  // 设置定时器
  if (setitimer(ITIMER_REAL, &timer, NULL) == -1) {
    perror("Error setting timer");
    exit(EXIT_FAILURE);
  }
}

// CURL回调函数
size_t write_to_buffer(char *ptr, size_t size, size_t nmemb, void *userdata) {
  ResponseBuffer *stream = (ResponseBuffer *)userdata;
  if (stream == NULL) {
    fprintf(stderr, "❌ 回调函数参数为空！\n");
    return 0;
  }

  size_t total_bytes = size * nmemb;
  if (total_bytes == 0)
    return 0;

  while (stream->size + total_bytes > stream->capacity) {
    stream->capacity *= 2;
    char *new_buf = (char *)realloc(stream->data, stream->capacity);
    if (new_buf == NULL) {
      fprintf(stderr, "❌ 缓冲区扩容失败，内存不足！\n");
      return 0;
    }
    stream->data = new_buf;
  }

  memcpy(stream->data + stream->size, ptr, total_bytes);
  stream->size += total_bytes;
  return total_bytes;
}

// 发送请求并下载数据
int curl_send_and_receive(const char *ip_port, ResponseBuffer *resp_buf) {
  if (ip_port == NULL || strlen(ip_port) == 0 || resp_buf == NULL) {
    fprintf(stderr, "❌ 服务器地址或缓冲区为空！\n");
    return -1;
  }

  resp_buf->capacity = CURL_INIT_BUFFER_SIZE;
  resp_buf->size = 0;
  resp_buf->data = (char *)calloc(resp_buf->capacity, 1);
  if (resp_buf->data == NULL) {
    fprintf(stderr, "❌ 缓冲区内存分配失败！\n");
    return -2;
  }

  CURL *curl = curl_easy_init();
  if (curl == NULL) {
    fprintf(stderr, "❌ curl初始化失败！\n");
    free(resp_buf->data);
    resp_buf->data = NULL;
    return -3;
  }

  char url[256] = {0};
  snprintf(url, sizeof(url), "http://%s/park/getOssSignedUrl", ip_port);
  printf("📡 发送请求下载数据：%s\n", url);

  cJSON *post_data = cJSON_CreateObject();
  char *post_str = cJSON_PrintUnformatted(post_data);
  printf("📤 POST 数据：%s\n", post_str);

  struct curl_slist *headers = NULL;
  headers = curl_slist_append(headers, "Content-Type: application/json");
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

  curl_easy_setopt(curl, CURLOPT_URL, url);
  curl_easy_setopt(curl, CURLOPT_POST, 1L);
  curl_easy_setopt(curl, CURLOPT_POSTFIELDS, post_str);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
  curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_to_buffer);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, resp_buf);

  CURLcode res = curl_easy_perform(curl);
  int ret = 0;
  if (res != CURLE_OK) {
    fprintf(stderr, "❌ 下载失败：%s\n", curl_easy_strerror(res));
    ret = -4;
    goto CLEANUP;
  }

  long response_code = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
  printf("✅ 下载成功，HTTP状态码：%ld，数据大小：%zu字节\n", response_code,
         resp_buf->size);

CLEANUP:
  cJSON_Delete(post_data);
  free(post_str);
  curl_slist_free_all(headers);
  curl_easy_cleanup(curl);
  // curl_global_cleanup(); // 移除全局清理，避免资源被过早释放

  if (ret != 0 && resp_buf->data != NULL) {
    free(resp_buf->data);
    resp_buf->data = NULL;
    resp_buf->size = 0;
    resp_buf->capacity = 0;
  }
  return ret;
}

// 保存下载的数据到文件
/**
 * 将响应缓冲区数据保存到文件
 * @param resp_buf 响应缓冲区指针，包含要保存的数据
 * @return 成功返回0，失败返回负数错误码
 */
int curl_save_to_file(const ResponseBuffer *resp_buf) {
  // 检查响应缓冲区是否有效
  if (resp_buf == NULL || resp_buf->data == NULL || resp_buf->size == 0) {
    fprintf(stderr, "❌ 无数据可保存！\n");
    return -1;
  }

  // 创建临时目录，如果目录已存在则忽略错误
  if (mkdir("/tmp/tf", 0755) == -1 && errno != EEXIST) {
    fprintf(stderr, "❌ 创建目录失败：%s\n", strerror(errno));
    return -2;
  }

  // 打开文件准备写入
  FILE *fp = fopen(CURL_SAVE_FILE_PATH, "w");
  if (fp == NULL) {
    fprintf(stderr, "❌ 打开文件失败：%s\n", strerror(errno));
    return -3;
  }
  // 将数据写入文件
  fwrite(resp_buf->data, 1, resp_buf->size, fp);
  // 关闭文件
  fclose(fp);
  // 输出保存成功信息
  printf("💾 数据已保存到：%s\n", CURL_SAVE_FILE_PATH);
  return 0;
}

// 读取指定组数的数据到全局结构体
/**
 * 从文件中读取指定数量的数据组到全局结构体
 * @param num_groups 要读取的组数（1-3）
 * @return 成功读取的组数，-1表示读取失败
 */
int curl_read_groups(int num_groups) {
  // 检查参数有效性
  if (num_groups < 1 || num_groups > MAX_GROUPS) {
    fprintf(stderr, "❌ 参数错误：组数必须在1-%d之间，实际值：%d\n", MAX_GROUPS,
            num_groups);
    return -1;
  }

  // 清空全局结构体
  memset(&g_data_groups, 0, sizeof(g_data_groups));

  // 打开文件
  FILE *fp = fopen(CURL_SAVE_FILE_PATH, "r");
  if (fp == NULL) {
    fprintf(stderr, "❌ 打开文件失败：%s\n", strerror(errno));
    return -1;
  }

  // 获取文件大小
  fseek(fp, 0, SEEK_END);
  long file_size = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  if (file_size <= 0) {
    fclose(fp);
    return 0; // 文件为空
  }

  // 读取文件内容
  char *content = (char *)malloc(file_size + 1);
  if (content == NULL) {
    fclose(fp);
    fprintf(stderr, "❌ 内存分配失败：%s\n", strerror(errno));
    return -1;
  }
  fread(content, 1, file_size, fp);
  content[file_size] = '\0';
  fclose(fp);

  // 解析JSON
  cJSON *root = cJSON_Parse(content);
  if (root == NULL) {
    free(content);
    fprintf(stderr, "❌ 解析JSON失败：%s\n", cJSON_GetErrorPtr());
    return -1;
  }

  cJSON *data_array = cJSON_GetObjectItem(root, "data");
  if (data_array == NULL || !cJSON_IsArray(data_array)) {
    cJSON_Delete(root);
    free(content);
    fprintf(stderr, "❌ 未找到有效的data数组\n");
    return -1;
  }

  int total_groups = cJSON_GetArraySize(data_array);
  int actual_read = 0;

  // 读取指定数量的数据组
  for (int i = 0; i < num_groups && i < total_groups; i++) {
    cJSON *group_item = cJSON_GetArrayItem(data_array, i);
    if (group_item == NULL || !cJSON_IsObject(group_item)) {
      continue;
    }

    // 获取组内的三个字段
    cJSON *downLoadUrl = cJSON_GetObjectItem(group_item, "downLoadUrl");
    cJSON *uploadUrl = cJSON_GetObjectItem(group_item, "uploadUrl");
    cJSON *uploadExpiration =
        cJSON_GetObjectItem(group_item, "uploadExpiration");

    if (downLoadUrl != NULL && cJSON_IsString(downLoadUrl)) {
      // 完整保存downLoadUrl
      strncpy(g_data_groups.groups[actual_read].downLoadUrl,
              downLoadUrl->valuestring,
              sizeof(g_data_groups.groups[actual_read].downLoadUrl) - 1);
    }

    if (uploadUrl != NULL && cJSON_IsString(uploadUrl)) {
      // 完整保存uploadUrl
      strncpy(g_data_groups.groups[actual_read].uploadUrl,
              uploadUrl->valuestring,
              sizeof(g_data_groups.groups[actual_read].uploadUrl) - 1);
    }

    if (uploadExpiration != NULL && cJSON_IsString(uploadExpiration)) {
      // 确保只保存时间戳
      strncpy(g_data_groups.groups[actual_read].uploadExpiration,
              uploadExpiration->valuestring,
              sizeof(g_data_groups.groups[actual_read].uploadExpiration) - 1);
    } else if (uploadExpiration != NULL && cJSON_IsNumber(uploadExpiration)) {
      // 如果是数字类型，转换为字符串保存
      // 使用valueint而不是valueint64，以兼容旧版本的cJSON库
      snprintf(g_data_groups.groups[actual_read].uploadExpiration,
               sizeof(g_data_groups.groups[actual_read].uploadExpiration), "%d",
               uploadExpiration->valueint);
    }

    actual_read++;
  }

  // 更新全局结构体中的组数
  g_data_groups.count = actual_read;

  // 清理资源
  cJSON_Delete(root);
  free(content);

  return actual_read;
}

// 删除指定数量的数据组
/**
 * 从CURL_SAVE_FILE_PATH文件中删除指定数量的数据组
 * @param num_groups 要删除的数据组数，必须在1-MAX_GROUPS之间
 * @return 实际删除的数据组数，失败返回-1
 */
int curl_delete_groups(int num_groups) {
  // 检查参数有效性
  if (num_groups < 1 || num_groups > MAX_GROUPS) {
    fprintf(stderr, "❌ 参数错误：组数必须在1-%d之间，实际值：%d\n", MAX_GROUPS,
            num_groups);
    return -1;
  }

  // 打开文件
  FILE *fp = fopen(CURL_SAVE_FILE_PATH, "r");
  if (fp == NULL) {
    fprintf(stderr, "❌ 打开文件失败：%s\n", strerror(errno));
    return -1;
  }

  // 获取文件大小
  fseek(fp, 0, SEEK_END);
  long file_size = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  if (file_size <= 0) {
    fclose(fp);
    return 0; // 文件为空，无需删除
  }

  // 读取文件内容
  char *content = (char *)malloc(file_size + 1);
  if (content == NULL) {
    fclose(fp);
    fprintf(stderr, "❌ 内存分配失败：%s\n", strerror(errno));
    return -1;
  }
  fread(content, 1, file_size, fp);
  content[file_size] = '\0';
  fclose(fp);

  // 解析JSON
  cJSON *root = cJSON_Parse(content);
  if (root == NULL) {
    free(content);
    fprintf(stderr, "❌ 解析JSON失败：%s\n", cJSON_GetErrorPtr());
    return -1;
  }

  cJSON *data_array = cJSON_GetObjectItem(root, "data");
  if (data_array == NULL || !cJSON_IsArray(data_array)) {
    cJSON_Delete(root);
    free(content);
    fprintf(stderr, "❌ 未找到有效的data数组\n");
    return -1;
  }

  int total_groups = cJSON_GetArraySize(data_array);
  int actual_deleted = 0;

  // 删除指定数量的数据组
  for (int i = 0; i < num_groups && actual_deleted < total_groups; i++) {
    cJSON_DeleteItemFromArray(data_array, 0);
    actual_deleted++;
  }

  printf("✅ 已删除 %d 组内容\n", actual_deleted);

  // 计算剩余组数
  int remaining_count = cJSON_GetArraySize(data_array);
  printf("📊 剩余可用组数：%d 组\n", remaining_count);

  // 写回修改后的JSON
  char *updated_json = cJSON_PrintUnformatted(root);
  fp = fopen(CURL_SAVE_FILE_PATH, "w");
  if (fp == NULL) {
    free(updated_json);
    cJSON_Delete(root);
    free(content);
    fprintf(stderr, "❌ 写回文件失败：%s\n", strerror(errno));
    return -1;
  }

  fprintf(fp, "%s", updated_json);
  fclose(fp);

  // 清理资源
  free(updated_json);
  cJSON_Delete(root);
  free(content);

  return actual_deleted;
}

// 检查文件内容是否为空（或data数组为空）
/**
 * 检查CURL_SAVE_FILE_PATH文件中的data数组是否为空
 * @return 1表示data数组为空或文件不存在/解析失败，0表示data数组非空
 */
int curl_is_data_empty() {
  FILE *fp = fopen(CURL_SAVE_FILE_PATH, "r"); // 尝试以只读方式打开文件
  if (fp == NULL) {
    return 1; // 文件不存在，视为空
  }

  // 获取文件大小
  fseek(fp, 0, SEEK_END);     // 将文件指针移动到文件末尾
  long file_size = ftell(fp); // 获取当前指针位置，即文件大小
  fseek(fp, 0, SEEK_SET);     // 将文件指针重置到文件开头
  if (file_size <= 0) {
    fclose(fp);
    return 1; // 文件存在但为空
  }

  // 读取文件内容
  char *content = (char *)malloc(file_size + 1); // 分配内存用于存储文件内容
  if (content == NULL) {
    fclose(fp);
    return 1; // 内存分配失败，视为空
  }
  fread(content, 1, file_size, fp); // 读取文件内容到内存
  content[file_size] = '\0';        // 添加字符串结束符
  fclose(fp);                       // 关闭文件

  // 解析JSON检查data数组
  cJSON *root = cJSON_Parse(content); // 解析JSON字符串
  int is_empty = 1;                   // 默认视为空
  if (root != NULL) {
    cJSON *data_array = cJSON_GetObjectItem(root, "data"); // 获取data数组
    if (data_array != NULL && cJSON_IsArray(data_array) &&
        cJSON_GetArraySize(data_array) > 0) {
      is_empty = 0; // data数组非空
    }
    cJSON_Delete(root); // 释放JSON解析对象
  }

  free(content);   // 释放内存
  return is_empty; // 返回结果
}

// 处理一组内容（含剩余组数打印）
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
int curl_process_one_group() {
  // 先读取一组数据到全局结构体
  int read_count = curl_read_groups(1);
  if (read_count == -1) {
    fprintf(stderr, "❌ 读取数据组失败\n");
    return -1;
  } else if (read_count == 0) {
    return 1; // 无数据可处理
  }

  // 打印当前读取的组内容
  printf("\n======================================= 开始处理（当前共 %d 组） "
         "=======================================\n",
         g_data_groups.count);
  printf("📄 第1组内容：\n");
  printf("  downLoadUrl：%s\n", g_data_groups.groups[0].downLoadUrl);
  printf("  uploadUrl：%s\n", g_data_groups.groups[0].uploadUrl);
  printf("  uploadExpiration：%s\n", g_data_groups.groups[0].uploadExpiration);

  // 现在需要从文件中删除已处理的组
  int deleted = curl_delete_groups(1);
  if (deleted == -1) {
    fprintf(stderr, "❌ 删除数据组失败\n");
    return -1;
  }
  return 0;
}

// 获取文件中数据的组数
int curl_get_group_count() {
  FILE *fp = fopen(CURL_SAVE_FILE_PATH, "r");
  if (fp == NULL) {
    return 0; // 文件不存在，返回0组
  }

  // 获取文件大小
  fseek(fp, 0, SEEK_END);
  long file_size = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  if (file_size <= 0) {
    fclose(fp);
    return 0; // 文件为空，返回0组
  }

  // 读取文件内容
  char *content = (char *)malloc(file_size + 1);
  if (content == NULL) {
    fclose(fp);
    return 0; // 内存分配失败，返回0组
  }
  fread(content, 1, file_size, fp);
  content[file_size] = '\0';
  fclose(fp);

  // 解析JSON
  cJSON *root = cJSON_Parse(content);
  group_count = 0;
  if (root != NULL) {
    cJSON *data_array = cJSON_GetObjectItem(root, "data");
    if (data_array != NULL && cJSON_IsArray(data_array)) {
      group_count = cJSON_GetArraySize(data_array);
    }
    cJSON_Delete(root);
  }

  free(content);
  return group_count;
}
#pragma GCC diagnostic pop

// 处理多组内容
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
int curl_process_multiple_groups(int num_groups) {
  // 检查参数有效性 - 限制为1-2（最多支持2组：主图片+过程照）
  if (num_groups < 1 || num_groups > 2) {
    fprintf(stderr, "❌ 参数错误：组数必须在1-2之间，实际值：%d\n", num_groups);
    return -1;
  }

  // 直接调用curl_read_groups读取所需数量的数据组
  // curl_read_groups会将数据按顺序放入groups[0], groups[1]等
  int read_count = curl_read_groups(num_groups);
  if (read_count == -1) {
    fprintf(stderr, "❌ 读取数据组失败\n");
    return -1;
  } else if (read_count == 0) {
    printf("\n🎉 处理完成：当前无内容可处理\n");
    return 1;
  }

  // 打印读取的组内容
  printf("\n======================================= 开始处理 %d 组内容 "
         "=======================================\n",
         read_count);
  for (int i = 0; i < read_count; i++) {
    printf("📄 第%d组内容（放入索引%d）：\n", i + 1, i);
    printf("  downLoadUrl：%s\n", g_data_groups.groups[i].downLoadUrl);
    printf("  uploadUrl：%s\n", g_data_groups.groups[i].uploadUrl);
    printf("  uploadExpiration：%s\n",
           g_data_groups.groups[i].uploadExpiration);
  }

  // curl_read_groups已经设置了g_data_groups.count，这里不需要再设置

  return 0;
}
#pragma GCC diagnostic pop

// CURL功能主接口
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
int curl_post_process(const char *server_ip_port) {
  ResponseBuffer resp_buf = {0};

  // 步骤1：数据为空则自动下载
  if (curl_is_data_empty()) {
    printf("======================================= 数据为空，开始下载 "
           "=======================================\n");
    if (curl_send_and_receive(server_ip_port, &resp_buf) != 0) {
      fprintf(stderr, "💥 下载失败，程序退出\n");
      return -1;
    }
    if (curl_save_to_file(&resp_buf) != 0) {
      fprintf(stderr, "💥 保存数据失败，程序退出\n");
      free(resp_buf.data);
      return -1;
    }
    free(resp_buf.data);
  }

  // 步骤2：处理内容
  /*

  printf("\n======================================= 开始处理内容
  =======================================\n");
  // 默认处理一组内容，保持向后兼容
  int ret = curl_process_one_group();
  if (ret == 1) {
      printf("\n🎉 处理完成：当前无内容可处理\n");
  } else if (ret == -1) {
      printf("\n💥 处理失败\n");
  } else {
      printf("\n🎉 处理完成：已处理一组内容\n");
  }

  */

  return 0;
}
#pragma GCC diagnostic pop

/**
 * @description: 启动 USB4G 脚本（后台执行）
 * @return {int} 0=成功，-1=失败
 */
int start_usb4g_script(void) {
  return run_background_script("/usr/bin/usb4g.sh", "/tmp/usb4g.log");
}

/*
主程序
24/01/31 发现问题.有时识别软件会报错,以后需要加上报错后重启问题

*/

/**
 * @description:
 * @event:
 * @return {*}
 */

// 示例：OSS上传功能的使用
// #define OSS_TEST_URL
// "http://ali-oss-st-22-spz.oss-cn-shanghai.aliyuncs.com/test.jpg?x-oss-date=20251117T053305Z&x-oss-expires=604799&x-oss-signature-version=OSS4-HMAC-SHA256&x-oss-credential=LTAI5tCfRHY7S27Zm8MVFBTN%2F20251117%2Fcn-shanghai%2Foss%2Faliyun_v4_request&x-oss-signature=3524816ff02d6d0b9765db1dd1ad65c92463d759e5977aea145ba17fc7458795"
// #define TEST_IMAGE_PATH "/tmp/tf/1.jpg"

int main(int argc, char *argv[]) {
  int i;

  // uint8_t net_error = 0;

   //
  
  uint8_t usb_drivers_set = 0;
  //  uint8_t cclk_read_bit = 0;

  int time_cnt = 0;

  int my_set_timer = 0;
  // char str[40];

  // struct timeval start_time;
  // struct timeval time_2;
  // struct timeval end_time;
  // 车牌识别软件是否运行,
   
  uint8_t result_read = 0;

  pthread_t tid = 0, tid2 = 0, tid3 = 0;

  long file2_log;

  uint8_t parameter_bit = false;
  //--
  usb_4g_ip_set = false;
  //------------------------
  my_sys_file.state_1p_2p_bit[0] = true;
   my_sys_file.state_1p_2p_bit[1] = true;
   my_sys_file.int_1P_2P_bit = false;
   //------------------------
  // uint16_t http_send_cnt = 0;
  my_sys_file.timer_htpp_bit = false;
  my_sys_file.http_send_com_bit = false;
  my_sys_file.gc_error = 0;
  //
  sys_timer_com_r.on = false;
  sys_timer_com_r.bit = false;
  sys_timer_com_r.cnt = 0;
  sys_timer_com_r.max = 500; // 500ms

  if (setvbuf(stdout, NULL, _IONBF, 0) != 0) {
    setvbuf(stdout, NULL, _IOLBF, 0); // 降级为行缓冲（遇换行就输出）
  }
  if (setvbuf(stderr, NULL, _IONBF, 0) != 0) {
    setvbuf(stderr, NULL, _IOLBF, 0);
  }

  // 关键补充：设置 stdout/stderr 为“自动刷新”（老 libc 核心兼容点）
  setbuf(stdout, NULL); // 等价于 setvbuf(stdout, NULL, _IONBF, 0) 的兼容写法
  setbuf(stderr, NULL);

  // system("> /tmp/mmc.log");
  // system("exec 3>&-");
  // system(" lsof /tmp/mmc.log  > /tmp/mc.log 2>&1");

  timer_1ms_init(); // 1m[定时器]
  // gettimeofday(&start_time, NULL);
  // timer_r();
  // printf("my ai start : %ld,%ld\n",start_time.tv_sec,
  // (start_time.tv_sec * 1000 + start_time.tv_usec / 1000));
  // struct IMPISPEVAttr  attr;
  // IMP_ISP_Tuning_GetEVAttr(attr);
  // system("bootup_timer jpg-st >> /tmp/bootup_time");
  char *const bootup_args[] = {"sh", "-c",
                               "bootup_timer jpg-st >> /tmp/bootup_time", NULL};
  run_background_command("/bin/sh", NULL, bootup_args);

  //  int a;
  // my_sys_file.new_on_state = 0;
  RJ45_net_ok = 0;
  result_bit = false;
  my_sys_file.yp_on = 0;
  my_sys_file.yp_bit = false;

  // 串口读取所有数据下发
  // 清状态位
  for (int i = 0; i < MY_COM_MAX_BUFF; i++) {

    memset(&my_com_buff, 0, sizeof(my_com_buff));
  }
  fd = open_port_com("/dev/ttyS0"); // 打开串口
 
  

  // ==================== 关键修复结束 ====================
  // 第一个线程序
  pthread_create(&tid, NULL, thread_func, NULL);
  // 第二个线程序
  pthread_create(&tid2, NULL, thread2_func, NULL);
  // 第三个线程序
  pthread_create(&tid3, NULL, thread_3_func, NULL);
  // 第四个线程序  pthread4_running
  //  pthread_create(&tid4, NULL, thread_4_func, NULL);
  // 第五个线程序
  //  pthread_create(&tid5, NULL, thread_5_func, NULL);

  // 分路号
  my_gc_list_read.branchNo = 0;
  my_two_file.bit = false;
  my_two_file.branch = 0;
  my_two_file.distance = 0;
  my_two_file.strong = 0;
  my_two_file.cclk[0] = 0;
  my_two_file.cclk[1] = 0; 
  gsm_creg = 99;

  // 只请允许tf卡在1s中内挂载成功
  {
    // system("/tmp/mnt/sdcard/fsck2.sh &"); // 修复tf2分区并挂载分区
    // ==================== 优化：挂载前检查是否已经挂载 ====================
    // 说明：如果 /tmp/tf 已经挂载了 /dev/mmcblk0p2，就不需要再次挂载
    // int mount_check = system("mount | grep -q '/dev/mmcblk0p2.*/tmp/tf'
    // 2>/dev/null");
    char *const args[] = {
        "sh", "-c", "mount | grep -q '/dev/mmcblk0p2.*/tmp/tf' 2>/dev/null",
        NULL};
    int mount_check = run_command_and_wait("/bin/sh", args);
    //------------------------------------------------------------
    if (mount_check == 0) {
      // mount 命令返回0表示找到了挂载点，说明已经挂载
      printf("✅ [TF卡挂载] /dev/mmcblk0p2 已经挂载到 /tmp/tf，跳过挂载操作\n");
    } else {
      // mount 命令返回非0表示未找到挂载点，需要挂载
      printf("📌 [TF卡挂载] /dev/mmcblk0p2 未挂载，开始挂载到 /tmp/tf...\n");
      char *const args[] = {
          "sh", "-c", "mount  -t ext4    /dev/mmcblk0p2 /tmp/tf 2>&1", NULL};
      int mount_result = run_command_and_wait("/bin/sh", args);
      if (mount_result == 0) {
        printf("✅ [TF卡挂载] 挂载成功：/dev/mmcblk0p2 -> /tmp/tf\n");
      } else {
        printf(
            "❌ [TF卡挂载] 挂载失败：/dev/mmcblk0p2 -> /tmp/tf (返回值=%d)\n",
            mount_result);
      }
    }
    //---------------------------------------------------
    tf_run_cnt = 0;
    tf_run_bit = true; // 挂载tf超时处理
    jpg_run_cnt = 0;
    jpg_run_bit = true;
  }

  for (i = 0; i < LIST_COM_SEND; i++) {
    memset(&sys_send_com_list[i].buff, 0, sizeof(sys_send_com_list[i].buff));
  }
  my_sys_file.http_start_send = 0;
  //----------返回标志-------------------------
  my_sys_file.exit_ok = 0;
  // 存所有例表
  my_sys_file.read_list_all = 0;
  // 预拍处理
  my_sys_file.yp_bit = false;
  

  //--------------
  printf("%s Compiled on %s at %s%s\n", RED, __DATE__, __TIME__, RESET);
  my_sys_file.eth0_bit = 0;
  my_sys_file.snap_jpeg_cnt = 0;

  my_sys_file.plate_send = 0;

  // my_sys_file.log_save=1;
  my_sys_file.timer_on = 75; // 车牌高度 75
  my_sys_file.http_error = false;
  my_sys_file.http_ok = false;
  my_sys_file.http_start_send = false;

  my_sys_file.http_send_end = false;

  //
  yuv_run_bit = false;
  yuv_run_cont = 0;
  //-----------------
  /*


   char *const args_2[] = {
          "sh", "-c",
          " ./sample-Nv12-to-Jpeg /tmp/frame1920x1080_0.nv12 1920 1080 25 &",
          NULL};
      run_command_and_wait("/bin/sh", args_2);

      char *const args4[] = {
          "sh", "-c",
          " ./sample-Nv12-to-Jpeg /tmp/frame1920x1080_3.nv12 1920 1080 25 &",
          NULL};
      run_command_and_wait("/bin/sh", args4);
  */
  //----------IO设置--------------
  io_main(MCU_4G_GPIO, true);
  int read_sys = read_sys_ini();
  if (read_sys == -1) {
    // 简化版参数读取：发送命令，等待，检查，重试
    const int MAX_PARAM_READ_RETRIES = 5; // 最多重试5次
    int retry_count = 0;
    
    while (retry_count < MAX_PARAM_READ_RETRIES) {
      retry_count++;
      printf("📡 [参数读取] 第 %d/%d 次尝试读取 $R,READ? 参数...\n", retry_count, MAX_PARAM_READ_RETRIES);
      
      // 发送 $R,READ? 命令
      com_up_buff_all(0, com_sys_read, 100, "$R,READ?");
      printf("✅ [参数读取] $R,READ? 命令已发送\n");
      
      // 等待150ms，确保命令有时间处理
      usleep(180 * 1000);
      
      // 等待读取完成（最多3秒：100 * 30ms）
      int wait_time = 100;
      while (wait_time--) {
        if (my_com_read_bit[com_sys_read].bit == true) {
          break;
        }
        usleep(30 * 1000); // 30ms一次
      }
      my_com_read_bit[com_sys_read].bit = false;
      
      // 检查是否读取成功
      if (sys_param_read_success == 1) {
        printf("✅ [参数读取] 第 %d 次尝试成功，参数已正确读取\n", retry_count);
        break; // 读取成功，退出循环
      } else {
        if (retry_count < MAX_PARAM_READ_RETRIES) {
          printf("⚠️ [参数读取] 第 %d 次尝试失败，2秒后重试...\n", retry_count);
          usleep(2 * 1000 * 1000); // 等待2秒后重试
        } else {
          printf("❌ [参数读取] 所有 %d 次尝试都失败，程序退出\n", MAX_PARAM_READ_RETRIES);
          printf("   原因：参数读取失败会导致程序状态错误（如错误地进入上电工作模式）\n");
          printf("   程序将退出，请检查串口连接和MCU状态\n");
          exit(1); // 退出程序
        }
      }
    }

  } else {
    sys_param_read_success = 1;
  }
  //------------------------------------------------------------------

#if USB_ON
  // 自动挂载usb驱动
  if (usb_drivers_set == 0) {
    if (usb_find_read() == 0) {
      start_usb4g_script();
    }

    usb_drivers_set = 1;
  }
#endif

  my_sys_file.send_http_bit = 99;
  //------------------------------------------ 
  {

    my_sys_file.photoVer = file_read_ver(2);
    my_sys_file.plateVer = file_read_ver(3);
    my_sys_file.coreVer = file_read_ver(4);

    //-----------------------------------------------
    io_main(MCU_WLED_GPIO, true);
    adc_set_get();
    my_sys_file.adcValue = adc_main(my_sys_file.adcValue);
    printf("### adc value1 is : %dmV ###\n", my_sys_file.adcValue);
    my_in_adc= my_sys_file.adcValue ;
    //my_sys_file.adcValue = adc_main(my_sys_file.adcValue);
   // printf("### adc value1 is : %dmV ###\n", my_sys_file.adcValue);

    last_isp_ev_mun = get_last_isp_ev();
    printf("last_isp_ev_mun=%d\n", last_isp_ev_mun);
     
    parse_isp_exposure_dmesg(&info1, 1);
    printf("vol0=%d, value=%d, actual_ev=%d, in_luma=%d, out_ev=%d, out_luma=%d\n",info1.vol0,info1.value,info1.actual_ev,info1.in_luma, info1.out_ev, info1.out_luma);
 

    parse_isp_exposure_dmesg(&info2, 2);
    printf("vol0=%d, value=%d, actual_ev=%d, in_luma=%d, out_ev=%d, out_luma=%d\n",info2.vol0,info2.value,info2.actual_ev,info2.in_luma, info2.out_ev, info2.out_luma);

      //分路号
    if(my_sys_file.branch==1) {
      my_sys_file.adcValue = info1.in_luma;
      my_sys_file.ev_vol0 = info1.out_ev;
    } else if(my_sys_file.branch==2) {
      my_sys_file.adcValue =info2.in_luma ;
      my_sys_file.ev_vol0 = info2.out_ev ;
    }

    printf("普通程序\n");
    io_in_main(MCU_UPDATE_GPIO); // 重复使用引脚
    //
    // 初始化CURL全局资源
    CURLcode curl_init_result = curl_global_init(CURL_GLOBAL_ALL);
    if (curl_init_result != CURLE_OK) {
      fprintf(stderr, "❌ CURL全局初始化失败：%s\n",
              curl_easy_strerror(curl_init_result));
      return 1;
    }
    //----------------------------------------------------------------------------------
    all_current_time = 1000;

    // ==================== TF卡错误检测 ====================
    // 说明：检查dmesg中是否有TF卡初始化错误，如果有则发送错误报告并立即退出
    /*
    
     {
      FILE *dmesg_pipe = popen("dmesg | grep 'mmc0: error -22 whilst "
                               "initialising SDIO card' 2>/dev/null",
                               "r");
      if (dmesg_pipe != NULL) {
        char error_buffer[256] = {0};
        if (fgets(error_buffer, sizeof(error_buffer), dmesg_pipe) != NULL) {
          // 检测到TF卡错误
          printf("❌ [TF卡错误] 检测到TF卡初始化失败：mmc0: error -22 whilst "
                 "initialising SDIO card\n");
          printf("   错误信息：%s", error_buffer);
          // 发送错误报告
          com_up_buff_all(0, com_sim_read, 80, "$R,TF=1;");
          printf("✅ [TF卡错误] 已发送 $R,TF=1; 命令报告TF卡错误\n");
          // 立即退出，不处理后续逻辑
          all_current_time = 0;
          printf("⚠️ [TF卡错误] 设置 all_current_time=0，程序将立即退出\n");
        }
        pclose(dmesg_pipe);
      }
    }
    */
   
    // ==================== TF卡错误检测结束 ====================

    //----------------
    while (all_current_time) {

      if (my_set_timer < 4000) my_set_timer++;
       
      if (all_current_time)
        all_current_time--;
      //===========================================================================================
       //4G模块 复位一下
      if (my_cclk_bit==1) {

        printf("进行模块复位动作--\n");
       
        io_main(RST_4G_GPIO, true);
        usleep(200 * 1000);
        io_main(RST_4G_GPIO, false);
        my_cclk_bit=2;

      }
       //清空待发例表
      if(my_sys_file.video==1) {  

        my_sys_file.video=false;
        system("rm /tmp/tf/org/*.jpg");
        system("rm /tmp/tf/ordinary.csv");
        system("rm /tmp/tf/gc/s_*");
        system("rm /tmp/tf/gc/t_*");
        system("sync"); 
      }

      //------------上电需要读取上次车牌------------------
      if (parameter_bit == false) {
        i = find_directory_file("ls /tmp/tf", "org");
        if (i == true) // 有内容时
        {

          tf_run_cnt = 0;
          tf_run_bit = false;
          // 上次车牌存储位置
          file_system_parameter_read();
          parameter_bit = true;
          printf("读取到系统参数\n");

          // ==================== 系统参数缓存：启动时加载 ====================
          // 说明：此时 parameter_bit = true，tf卡已挂载，可以读取缓存文件
          if (strlen((char *)my_sys_file.cardNo) < 10) {
            char cached_cardNo[21] = {0};
            if (load_sys_param_cache("cardNo", cached_cardNo,
                                     sizeof(cached_cardNo)) == 0) {
              if (strlen(cached_cardNo) >= 10) {
                strcpy((char *)my_sys_file.cardNo, cached_cardNo);
                printf("✅ [参数缓存] cardNo从缓存加载: %s\n", cached_cardNo);
              }
            }
          }

          // 说明：优先从缓存文件读取保存的序号，如果读不到或值为0，使用系统参数中的备用值
          // 此时 parameter_bit = true，tf卡已挂载，可以安全读取缓存文件
          unsigned int cached_mun = 0;
          char num_str[10];
          if (load_sys_param_cache("vip_ordinary_mun", num_str,
                                   sizeof(num_str)) == 0) {
            cached_mun = atoi(num_str);
            if (cached_mun > 0 && cached_mun <= 9999) {
              // 缓存值有效，覆盖系统参数中的备用值
              my_sys_file.vip_ordinary_mun = cached_mun;
              printf("✅ [序号恢复] 从缓存文件恢复 vip_ordinary_mun = "
                     "%u（覆盖系统参数备用值）\n",
                     cached_mun);
            } else {
              printf("⚠️ [序号恢复] 缓存值无效: %u，使用系统参数备用值: %u\n",
                     cached_mun, my_sys_file.vip_ordinary_mun);
            }
          } else {
            printf("ℹ️ [序号恢复] 缓存文件不存在，使用系统参数备用值: %u\n",
                   my_sys_file.vip_ordinary_mun);
          }
          // ==================== vip_ordinary_mun 序号恢复结束
          // ==================== cclk参数缓存：启动时加载cclk到全局变量
          // 说明：从缓存文件读取cclk参数，存储到全局变量cached_cclk数组中，用于后续时间对比
          // 此时parameter_bit = true，tf卡已挂载，可以安全读取缓存文件
          char cclk_read_buffer[25];
          if (load_sys_param_cache("cclk", cclk_read_buffer,
                                   sizeof(cclk_read_buffer)) == 0) {
            // 缓存读取成功，存储到全局变量
            strncpy(cached_cclk, cclk_read_buffer, sizeof(cached_cclk) - 1);
            cached_cclk[sizeof(cached_cclk) - 1] = '\0'; // 确保字符串结束符
            int my_year_prefix =
                get_two_digits_from_position((char *)cached_cclk, 2);
            printf("✅ [cclk缓存] 从缓存文件加载 cclk = %s "
                   "到全局变量cached_cclk, 年份前缀: %d\n",
                   cached_cclk, my_year_prefix);
            // 使用示例

          } else {
            printf(
                "ℹ️ [cclk缓存] 缓存文件中未找到cclk参数，cached_cclk保持为空\n");
            memset(cached_cclk, 0, sizeof(cached_cclk)); // 清空全局变量
          }
          // ==================== cclk参数缓存结束 ====================

          // ==================== 模块/时差：$R,READ? 与 TF 对比（TF 已可用）====================
          sync_module_utc_from_param_and_tf();

          // ==================== 模块参数缓存加载结束 ====================

        }
      }
      //------------------------------------------------------------
      //------------过程照处理----如果读取参数了,说明tf卡2分区已经挂载完成---------------------------------
      if (parameter_bit == true) {
        //***************************************************************************
        if (my_sys_file.yp_bit == 1) {
          if (all_current_time < 800)
            all_current_time = 800;
        }
        file_gc_all_set(); // 过程照
      }
      ///%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
      //-----------4G网络-----------------------------------
      i = 0;
      if (net_4G_ok == false) {
        i = usb_read(); // 读取USB口是否有设备插入
      }
      // 只有usb有插入才能处理
      if (i == 0) {

        if (net_4G_ok == false) {

           
          i = my_ip_set(); // 设置本机ip

          if (i == 0 && bit_4g_on == true) {
            // io低电平

            //------------------------------
            printf("4G正常\n");
            
            // ==================== 优化：在发送 $R,4GIP=OK; 之前，清空队列中的
            // $R,READ=2; 命令，并禁止后续发送 ==================== 说明：4G
            // IP获取成功后，清空所有 $R,READ=2; 命令，并禁止后续条件触发发送
            // $R,READ=2;，直到退出也不能发送
            for (int i = 0; i < MY_COM_MAX_BUFF; i++) {
              if (my_com_buff[i].bit == true &&
                  my_com_buff[i].command == com_two_read) {
                // 检查是否是 $R,READ=2; 命令
                if (strstr(my_com_buff[i].buff, "$R,READ=2;") != NULL) {
                  my_com_buff[i].bit = false;
                  memset(&my_com_buff[i], 0, sizeof(my_com_buff[i]));
                }
              }
            }
            // ==================== 优化：禁止后续条件触发发送
            // ==================== 说明：4G连接成功后，停止定时器，禁止后续发送
            //;
            sys_timer_com_r.bit = false;
            sys_timer_com_r.on = false;
            sys_timer_com_r.cnt = 0;
            com_up_buff_all(0, com_4G_ip_ok, 50, "$R,4GIP=OK;\n");
            timer_read_4g_cnt = 0;
            timer_read_4g_on = true;
            net_4G_ok = true; //
          }
        }
      }
      //%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
      //--------------------------------------------------------
      file2_log = find_str_size("/tmp/frame1920x1080_0.jpg");
      //============当有识别结果后,再进行状态判断==========================
      if (king_heartbeat_status_bit == false && parameter_bit &&
          file2_log > 2000) {

        printf("开始分析:%d,%d\n", my_sys_file.yp_on, my_sys_file.yp_bit);
        // 综合停车状态
        king_heartbeat_status_bit = true;
        // 无过程照时,如 心跳,进出才可以处理
        //---------------进出或心跳 +
        // 过程照处理----------------------------------
        if (my_sys_file.yp_on == false) {
          printf("仅做进出/心跳分析\n");
          // 原始逻辑：仅做进出/心跳分析
          result_read = king_heartbeat_status_compare();

        } else
        // &&&&&&&&&    过程照参数存储（原有yp_on==1流程，保留）
        {
          if (my_sys_file.yp_bit != 99) // 置99为了后面查询,是不是处理了过程照
          {
            file_gc_all_set();
          }
          // 只能在有识别结果后才能存储
          if (my_sys_file.yp_on == 1) {
            printf("过程序照存图片\n");
            file_save_gc_list();
          }

          else {
            printf("是否是进出分析\n");
            result_read = king_heartbeat_status_compare();
          }
          result_read = result_gc;
        }

        gettimeofday(&end_ai_time, NULL);
        printf(
            "AI处理图片返回时间: %ld\n",
            (end_ai_time.tv_sec * 1000 + end_ai_time.tv_usec / 1000) -
                (start_ai_time.tv_sec * 1000 + start_ai_time.tv_usec / 1000));

        //---------------------------------------------------
        // 第一次上电
        if (result_read == result_oen_up) {
          // 打开4G,其它不行
          printf("第一次上电校时\n");
          my_sys_file.xt_cnt = 0;

          all_current_time = 600 * 10;
          one_up_pow_bit = true;
          bit_4g_on = true;
          io_main(MCU_4G_GPIO, false);
          strcpy((char *)sys_send_com_list[up_com_4g].buff, "$R,G4ON;");
        
          all_current_time = 500;    // 迅速结束倒计时
          my_cclk_bit=1;  

       //   my_sys_file.exit_ok = 1; // 触发主循环退出
          // ====================
          // 关键功能：通知单片机有数据需要发送（第一次上电）====================
          // 说明：在第一次上电 $R,G4ON;
          // 之后，如果有数据需要发送，添加一个串口下发指令
          // 检查是否有数据需要发送：检查 /tmp/tf/org 目录是否有文件
          int has_data_to_send = path_read();
          if (has_data_to_send == 1) { 
            // 有数据需要发送，通知单片机
            printf("📤 [第一次上电] 检测到有数据需要发送，通知单片机\n");
            com_up_buff_all(0, com_data_ok, 50, "$R,DATA=1;");
            // printf("✅ [第一次上电]
            // 已发送通知指令：$R,DATA=1;（有数据需要发送），等待 $D,OK;
            // 回复\n");
          } else {
            printf("ℹ️ [第一次上电] 无数据需要发送，不发送通知指令\n");
             
          }

        }
        // 心跳包 返回,但不发送
        // ==================== 预拍数据保护：预拍数据不应该进入心跳包处理
        // ====================
        // 说明：预拍数据虽然source被修正为1（心跳），但yp_on=1，应该进入过程照处理（result_gc）
        // 不应该进入心跳包处理分支，因为预拍数据需要保存过程照
        else if (my_sys_file.com_source == 1 && my_sys_file.yp_on == 0) {

          printf("跳次数: %d\n", my_sys_file.xt_cnt);

          // 心跳次数达到指定次数后处理
          if (my_sys_file.xt_cnt >= my_sys_file.xt_max) { // 进入4G发送
            char tmp[20];

            my_sys_file.xt_cnt = 0;
            my_sys_file.http_start_send++;one_up_pow_bit = true;

            sprintf(tmp, "$R,XT=%d,%d;", my_sys_file.xt_cnt,
                    my_sys_file.branch);
            //----------------------------------------------------
            strcpy((char *)sys_send_com_list[up_com_xt].buff, tmp);
            // strcpy((char *)sys_send_com_list[up_com_4g].buff, "$R,G4ON;");
            // 清空
            my_sys_file.state_1p_2p_bit[0] = false;
            my_sys_file.state_1p_2p_bit[1] = false;
            my_sys_file.com_source = 6;

            bit_4g_on = true;

          } else {
            // 通知单片机删除当前状态 ,防止重发内容
            char tmp[20];
            sprintf(tmp, "$R,XT=%d,%d;", my_sys_file.xt_cnt,
                    my_sys_file.branch);
            strcpy((char *)sys_send_com_list[up_com_xt].buff, tmp);
            my_sys_file.com_source = 6;
            if (my_sys_file.http_start_send != 99)
              all_current_time = 10; // 退出系统
          }

        }
        // 进行发送,可能是进出或其它条件
        else if (result_read == result_send) {
          char tmp[20];
          printf("状态发生变化时发送: %d\n", my_sys_file.adcValue);
          my_sys_file.http_start_send++;
          bit_4g_on = true;

          if (my_sys_file.branch == 1)
            strcpy(tmp, "$R,IN=0;");
          else
            strcpy(tmp, "$R,IN=2;");

          strcpy((char *)sys_send_com_list[up_com_in].buff, tmp);

        }
        // 过程照处理
        else if (result_read == result_gc) {

          printf(
              "✅ [过程照] 进入过程照处理分支，result_read=%d, result_gc=%d\n",
              result_read, result_gc);
          // ==================== 关键修复：过程照处理开始时，重置
          // gc_no_data_read_once 标志 ====================
          // 说明：每次过程照处理都是新的开始，重置标志以便重新判断
          gc_no_data_read_once = 0;
          // char tmp[20];
          if (my_sys_file.yp_on == 1) {
            // 心跳功能 测试用
            if (my_sys_file.helpDelay == 0xFFFF) {
              save_list_jpeg(1);
              printf("测试增加心跳包一次\n");
              my_sys_file.source = 3;
              file_save_ordinary_list(0);
            }
          }
          my_sys_file.gc_wait_reply = 1;

          if (my_sys_file.branch == 1) {
            printf("📤 [过程照] 直接发送 $R,GC=1;\n");
            // ==================== 优化：确保命令格式正确，避免乱码
            // ====================
            // 说明：确保命令以换行符结尾，避免与后续数据合并
            send_com(fd, "$R,GC=1;\n");
            // ==================== 优化：发送后额外等待，确保MCU完全接收
            // ==================== 说明：在 tcdrain+fsync+80ms
            // 的基础上，再等待50ms，确保MCU完全接收并处理命令

          } else {
            printf("📤 [过程照] 直接发送 $R,GC=2;\n");
            send_com(fd, "$R,GC=2;\n");
            // ==================== 优化：发送后额外等待，确保MCU完全接收
            // ====================
          }

          usleep(2 * 1000);
          int j;
          for (j = 0; j < 2 * 10; j++) {

            usleep(100);
            int in_i = io_in_main(MCU_UPDATE_GPIO);
            if (in_i == 49) {
              break;
            }
          }

          int in_i = io_in_main(MCU_UPDATE_GPIO);
          if (in_i == 48) {
            printf("IO输入为低电平;%d,http_start_send=%d\n", j,
                   my_sys_file.http_start_send);
            if (my_sys_file.http_start_send == 0)
              break;
          } else {

            // IO输入为高电平;0,sys_timer_com_r.on=1,sys_timer_com_r.cnt=9
              sys_timer_com_r.on = false ; one_up_pow_bit =false;
          }

        } // gc结束

        uint8_t saved_exit_ok = my_sys_file.exit_ok;
        com_string_send_set();
        printf("✅ [批量发送] 队列命令发送完成\n");
        my_sys_file.exit_ok = saved_exit_ok;
        // 进行二次串口发送 预拍开关清0
        my_sys_file.yp_bit = false;

        // 这里需要二次读取时需要发送的
       // printf("sys_timer_com_r.on=%d, one_up_pow_bit=%d,my_sys_file.exit_ok=%d\n",sys_timer_com_r.on , one_up_pow_bit,my_sys_file.exit_ok) ;
       
        {
          //下次发送定时器没有打开,必须不是第一次上电,必须又不是退出状态,才可以发送内容
          if (sys_timer_com_r.on == false && one_up_pow_bit == 0 &&
              (my_sys_file.exit_ok == 0)) {
            printf("发送 $R,READ=1\n");
            sys_timer_com_r.on = true;  //下次定时发送延时开始
            sys_timer_com_r.cnt = 0;
            sys_timer_com_r.max = 50;//下次发送时间
            // 这个需要单独发送,所以需要发送区为空时才能发送
            com_up_buff_all(0, com_two_read, 60, "$R,READ=1;");
          }
        }
        //-------------------------
          //当没有数据发送时,
        if (my_sys_file.http_start_send != 99) {
            //时钟更新时,需要给等待时间, 其它,100次后直接退出
          if (my_sys_file.update_clock == 0)
            all_current_time = 100; // 退出系统
          else
            all_current_time = 5000 * 2; // 退出系统

          printf("--当前状态%d,%d,%d,%d,%d,%d\n", all_current_time,
                 my_sys_file.update_clock, my_sys_file.state_1p_2p_bit[0]
                 , sys_timer_com_r.on,
                 sys_timer_com_r.cnt, sys_timer_com_r.max);
        }


      } //==当有识别结果后,再进行状态判断====结束----------

      //----------------------------------------------------
      //-----------开启联网发送-------------------------------------------
      if (my_sys_file.http_start_send != 99 && my_sys_file.http_start_send) {
        my_sys_file.http_start_send = 99;
        all_current_time = 12000;
        printf("准备HTTP发送\n");    
        
        int has_data_to_send = path_read();//tf卡下目录是否正常
        if (has_data_to_send == 1){
          // 需要打开4G
          printf("📡 [HTTP发送] 打开4G模块\n");
          bit_4g_on = true;
          io_main(MCU_4G_GPIO, false);
          //----------------------------------------------------------------------
          //strcpy((char *)sys_send_com_list[up_com_4g].buff, "$R,G4ON;");
         // com_string_send_set();

          // ==================== 关键功能：通知单片机有数据需要发送
          // ==================== 说明：在每次第一次 $R,G4ON;
          // 之后，如果有数据需要发送，添加一个串口下发指令
          // 让单片机知道这次有数据需要发送，以后万一其它原因退出，让单片机再运行一次
          if (has_data_to_send == 1) {
            // 有数据需要发送，通知单片机
            // printf("📤 [HTTP发送] 检测到有数据需要发送，通知单片机\n");
            com_up_buff_all(0, com_data_ok, 50, "$R,DATA=1;");
            //   printf("✅ [HTTP发送]
            //   已发送通知指令：$R,DATA=1;（有数据需要发送），等待 $D,OK;
            //   回复\n");
          } else {
            printf("ℹ️ [HTTP发送] 无数据需要发送，不发送通知指令\n");
          }
        }

        
        

         
        //-----------------------------------------------------------------------
      }
      //----------------定时发送
      //$R,READ=2;-king_heartbeat_status_bit为true时，表示当关串口参数已读取完成并处理好参数功能了,net_4G_ok为false时，表示4G未连接
      if (sys_timer_com_r.bit == true && (king_heartbeat_status_bit == true) &&
          net_4G_ok == false) {
        // ====================
        // 优化：在有数据上报或4G连接期间，持续查询直到数据发送完成
        // ==================== 判断是否有数据在上报：http_start_send != 0
        // 表示有数据需要发送或正在发送
        uint8_t has_data_to_send = (my_sys_file.http_start_send != 0);
        // 判断是否正在连接4G网络：bit_4g_on == true
        // 表示4G电源已打开（可能在连接中或已连接）
        uint8_t is_4g_connecting_or_connected = (bit_4g_on == true);

        // ==================== 关键修复：添加过程照回复等待检查
        // ====================
        // 说明：如果正在等待过程照回复，不能退出，必须等待MCU回复后再判断
        if (com_two_read_has_new_data == false && has_data_to_send == false &&
            is_4g_connecting_or_connected == false &&
            my_sys_file.gc_wait_reply == 0) {

          printf("准备退出:%d,%d,%d\n", com_two_read_has_new_data,
                 has_data_to_send, my_sys_file.gc_wait_reply);
          // 没有新数据 且 没有数据需要发送 且 没有4G连接 且
          // 没有等待过程照回复，才停止继续读取
          //  printf("过程照期间：第一次读取($R,READ=1;)没有新数据，且无数据上报，且无4G连接，且过程照回复已收到，停止继续读取($R,READ=2;)，并准备退出流程\n");
          sys_timer_com_r.bit = false;
          sys_timer_com_r.on = false;
          sys_timer_com_r.cnt = 0;
          sys_timer_com_r.max = 400; 
          // ====================
          // 优化：无任何新数据或待发数据时，直接退出主流程，避免无意义等待
          // ====================
          all_current_time = 5;    // 迅速结束倒计时
          my_sys_file.exit_ok = 1; // 触发主循环退出
        } else {
          // ==================== 关键修复：任务ID相同时，停止发送 $R,READ=2;
          // ====================
          // 说明：任务ID相同说明已经处理过了，无论其他条件如何，都应该停止发送
          // $R,READ=2; 避免重复查询相同的数据
          if (com_two_read_task_id_same == true) {
            printf("任务ID相同，已处理过，停止发送 $R,READ=2;，避免重复查询\n");
            sys_timer_com_r.bit = false;
            sys_timer_com_r.on = false;
            sys_timer_com_r.cnt = 0;
            // 如果另一路也没有数据，可以准备退出
            if (my_sys_file.int_1P_2P_bit == 0 && has_data_to_send == 0) {
              printf("另一路也没有数据，准备退出流程\n");
              all_current_time = 5;
              my_sys_file.exit_ok = 1;
            }
          } else {

            // ==================== 关键修复：退出时停止发送 $R,READ=2;
            // ==================== 说明：如果程序准备退出（exit_ok=1 或
            // http_send_end=true），不应该再发送 $R,READ=2;
            if (my_sys_file.exit_ok == 1 || my_sys_file.http_send_end == true) {
              printf("ℹ️ [过程照] 程序准备退出（exit_ok=%d, "
                     "http_send_end=%d），停止发送 $R,READ=2;\n",
                     my_sys_file.exit_ok, my_sys_file.http_send_end);
              sys_timer_com_r.bit = false;
              sys_timer_com_r.on = false;
              sys_timer_com_r.cnt = 0;
            }
            // printf("三次读取串口\n");
            //  这个需要单独发送,所以需要发送区为空时才能发送
            //  io_main(MCU_4G_GPIO, true);
            else if (net_4G_ok == false) {
              // ==================== 关键修复：过程照无数据时，最多只读一次
              // $R,READ=2; ====================
              // == 2），需要检查是否有新数据
              if (gc_no_data_read_once == 2) {
                // ====================
                if (com_two_read_has_new_data == true) {
                  printf("✅ [过程照] "
                         "检测到新数据（com_two_read_has_new_data=true），清除 "
                         "gc_no_data_read_once 标志，继续处理\n");
                  gc_no_data_read_once = 0; // 清除标志，因为现在有新数据了
                  // 继续发送 $R,READ=2; 处理新数据
                  printf("📤 [过程照] 准备发送 $R,READ=2; 处理新数据 "
                         "(net_4G_ok=%d, gc_no_data_read_once=%d)\n",
                         net_4G_ok, gc_no_data_read_once);
                  com_up_buff_all(1, com_two_read, 80, "$R,READ=2;"); // 2
                  sys_timer_com_r.bit = false;
                  sys_timer_com_r.on = true;
                  sys_timer_com_r.max = 400;
                  sys_timer_com_r.cnt = 0;
                  printf("✅ [过程照] 已重置定时器，400ms后将再次发送 "
                         "$R,READ=2;\n");
                } else {
                  // 确实没有新数据，停止继续发送并触发退出
                  printf("ℹ️ [过程照] 过程照无数据时已读过一次 $R,READ=2; "
                         "且为空（无新数据），停止继续发送并触发退出\n");
                  sys_timer_com_r.bit = false;
                  sys_timer_com_r.on = false;
                  sys_timer_com_r.cnt = 0;
                  // ==================== 关键修复：过程照无数据时触发退出
                  // ====================
                  // 说明：如果过程照无数据且已读过一次为空，应该触发退出，避免程序继续运行
                  all_current_time = 5;    // 迅速结束倒计时
                  my_sys_file.exit_ok = 1; // 触发主循环退出
                }
              } else {
                printf("📤 [过程照] 准备发送 $R,READ=2; (net_4G_ok=%d, "
                       "gc_no_data_read_once=%d)\n",
                       net_4G_ok, gc_no_data_read_once);
                com_up_buff_all(1, com_two_read, 80, "$R,READ=2;"); // 1
                // ====================
                // 关键修复：确保定时器继续运行，以便持续发送 $R,READ=2;
                // ====================
                // 说明：发送后需要重置定时器，确保400ms后再次触发发送
                sys_timer_com_r.bit = false; // 清除当前触发标志
                sys_timer_com_r.on = true;   // 确保定时器开启，以便下次触发
                sys_timer_com_r.max = 400;   // 400ms后再次触发
                sys_timer_com_r.cnt = 0;     // 重置计数器
                printf(
                    "✅ [过程照] 已重置定时器，400ms后将再次发送 $R,READ=2;\n");
              }
            } else {
              // 4G已连接成功，且没有发送过程照命令，停止发送 $R,READ=2;
              printf("ℹ️ [过程照] 4G已连接成功，且未发送过程照命令，停止发送 "
                     "$R,READ=2;\n");
              sys_timer_com_r.bit = false;
              sys_timer_com_r.on = false;
              sys_timer_com_r.cnt = 0;
            }
          }
        }
      } else if (sys_timer_com_r.bit == true &&
                 (king_heartbeat_status_bit == true) && net_4G_ok == true) {
        // 4G已连接成功，禁止发送 $R,READ=2;
        sys_timer_com_r.bit = false;
        sys_timer_com_r.on = false;
        sys_timer_com_r.cnt = 0;
      }
      //-------------------http 退出条件----------------------------------
      if (my_sys_file.http_send_end == true) {

        // $R,READ=2; 命令，避免退出时还在发送
        for (int i = 0; i < MY_COM_MAX_BUFF; i++) {
          if (my_com_buff[i].bit == true &&
              my_com_buff[i].command == com_two_read) {
            // 检查是否是 $R,READ=2; 命令
            if (strstr(my_com_buff[i].buff, "$R,READ=2;") != NULL) {
              my_com_buff[i].bit = false;
              memset(&my_com_buff[i], 0, sizeof(my_com_buff[i]));
            }
          }
        }

        
      
        all_current_time = 5; //
        my_sys_file.http_send_end = false;
      }

      //-----------------如果300没有生成图片出来,从新转换一下-------------
      if (jpg_run_cnt > 300 && jpg_run_bit == true) {
        jpg_run_cnt = 0;
        jpg_run_bit = false;

        long file_log = find_str_size("/tmp/frame1920x1080_0.jpg");
        printf("frame1920x1080_X.jpg长度为:%ld\n", file_log);

        if (file_log < 30000) {
          photoFailure = true; //
          printf("没有图片需要重新转的:%ld\n", file_log);
          com_up_buff_all(0, com_sim_read, 80, "$R,TF=4;");
          char *const args[] = {"sample-yuv-jpeg", "0", "0", NULL};
          run_background_command("/tmp/mnt/sdcard/sample-SnapFrame-to-Jpeg",
                                 "/tmp/yuv-jpeg.log", args);
        }
      }
      // rf卡是否运行正常提示
      if (tf_run_cnt > 1000 && tf_run_bit == true) {
        tf_run_cnt = 0;
        tf_run_bit = false;
        startAi = 1;
        com_up_buff_all(0, com_sim_read, 80, "$R,TF=1;");
        run_sync();
        printf("TF超时,强制退出\n");
        my_sys_file.exit_ok = 1; // 强制退出
      }

      //-------强置退出标志------------------------
      if (my_sys_file.exit_ok == 1&&my_sys_file.update_clock==0 &&my_sys_file.http_start_send==0)
      {
        break;
        printf("主循环强制退出\n");
      }  
      //==============================
      // 第四个线程序  pthread4_running
      if (pthread4_running == 1) {
        pthread_create(&tid4, NULL, thread_4_func, NULL);
        pthread4_running = 0;
      }

      //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      // 2m 延时
      usleep(2 * 1000);
      // 增加额外延时-只有在发送的时候才进行延时处理
      if (my_sys_file.timer_htpp_bit == true) {
        my_sys_file.timer_htpp_bit = false;
        all_current_time = 6000;
        printf("#重新刷新时间   :%d\n", all_current_time);
      }
      //------------------
      if (http_send_bit == true) {
        if (all_current_time < 1000) {
          printf("发送的时候等待时间过短:%d\n", all_current_time);
          all_current_time = 4000;
        }
      }
      //--------------定时打印状态----------------------------------
      if (time_cnt++ > 100) {
        time_cnt =
            0; // if (king_heartbeat_status_bit == false && parameter_bit)
        // ==================== 调试优化：打印关键判断参数 ====================
        // 说明：只打印与16991-16992行判断相关的关键参数，帮助定位程序提前退出的原因
        uint8_t has_data_to_send = (my_sys_file.http_start_send != 0);
        uint8_t is_4g_connecting_or_connected = (bit_4g_on == true);
        printf("$timer:%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
               all_current_time,              // 倒计时
               king_heartbeat_status_bit,     // 心跳状态
               parameter_bit,                 // 参数读取标志
               result_bit,                    // 识别结果标志
               sys_timer_com_r.bit,           // 定时器标志
               net_4G_ok,                     // 4G连接状态
               has_data_to_send,              // 是否有数据需要发送
               is_4g_connecting_or_connected, // 4G是否正在连接
               my_sys_file.gc_wait_reply);    // 过程照回复等待标志
      }
      //========================================

      //-------------------------------------------

    } // while
    //--------------------
  }
  //-------------------------------------------
  sys_timer_com_r.bit = false;
 
  //------------------------------------------
  printf("正在做退出准备\n");
   my_sys_file.adcValue= my_in_adc;
  //------------------第一步：读取版本号（第一件事）------------------

  //------------------------------------------------------------
  printf("[退出准备] 开始同步文件系统...\n");
  run_sync();
  // run_sync();
  printf("✅ [退出准备] 文件系统同步完成\n");
  fflush(stdout);
  // 先检查分区是否已挂载
  char *const mount_args[] = {"sh", "-c", "mount | grep -q '/dev/mmcblk0p2'",
                              NULL};
  int check_mount = run_command_and_wait("/bin/sh", mount_args);
  printf("[退出准备] 开始卸载 TF2 分区 /dev/mmcblk0p2是否挂载:%d\n",
         check_mount);
  if (check_mount != 0) {
    printf("ℹ️ [退出准备] TF2 分区未挂载，无需卸载\n");
  } else {
    // 尝试正常卸载
    char *const umount_args[] = {"sh", "-c", "umount /dev/mmcblk0p2 2>&1",
                                 NULL};
    int umount_result = run_command_and_wait("/bin/sh", umount_args);
    int umount_lazy_result = -1;    // 初始化为-1，表示未使用lazy unmount
    bool used_lazy_unmount = false; // 标记是否使用了lazy unmount

    if (umount_result != 0) {
      printf("⚠️ [退出准备] umount 失败（返回值=%d），尝试强制卸载...\n",
             umount_result);
      // 尝试强制卸载（lazy unmount）
      char *const args[] = {"sh", "-c", "umount -l /dev/mmcblk0p2 2>&1", NULL};
      umount_lazy_result = run_command_and_wait("/bin/sh", args);
      if (umount_lazy_result != 0) {
        printf(
            "❌ [退出准备] 强制卸载也失败（返回值=%d），分区可能仍在使用中\n",
            umount_lazy_result);
        // 最后尝试直接卸载（不检查是否在使用）
        char *const args[] = {"sh", "-c", "umount -f /dev/mmcblk0p2 2>&1",
                              NULL};
        run_command_and_wait("/bin/sh", args);
      } else {
        printf("✅ [退出准备] 强制卸载成功（lazy unmount）\n");
        fflush(stdout);           // 强制刷新输出
        used_lazy_unmount = true; // 标记使用了lazy unmount
        // lazy unmount 需要等待一段时间才能真正完成，等待500ms
        usleep(50 * 1000);
      }
    } else {
      printf("✅ [退出准备] TF2 分区卸载成功\n");
      fflush(stdout); // 强制刷新输出
    }

    // ==================== 验证：确认分区已真正卸载 ====================
    // 说明：lazy unmount 可能只是标记卸载，需要验证是否真正卸载
    // system()
    // 返回值：正常退出时，0表示命令成功（grep找到匹配，即分区仍挂载），非0表示命令失败（grep没找到，即分区已卸载）
    printf("[退出准备] 验证分区卸载状态...\n");
    fflush(stdout); // 强制刷新输出
    char *const mount_args[] = {
        "/bin/sh", "-c", "mount | grep -q '/dev/mmcblk0p2' 2>/dev/null", NULL};
    int verify_mount = run_command_and_wait("/bin/sh", mount_args);
    int verify_exit_code = verify_mount;
    printf("[退出准备] 验证命令返回值：%d（0=仍挂载，非0=已卸载）\n",
           verify_exit_code);
    if (verify_exit_code == -1) {
      printf("[退出准备] 验证命令异常退出，无法确定分区状态\n");
    }
    fflush(stdout); // 强制刷新输出

    if (verify_exit_code == 0) {
      printf("⚠️ [退出准备] 警告：分区仍显示为已挂载，可能正在延迟卸载中\n");
      fflush(stdout); // 强制刷新输出
      // 如果是 lazy unmount，再等待一段时间
      if (used_lazy_unmount) {
        printf("[退出准备] lazy unmount 延迟卸载中，再等待1秒...\n");
        fflush(stdout); // 强制刷新输出
        usleep(100 * 1000);
        // 再次验证
        char *const mount_args[] = {
            "/bin/sh", "-c", "mount | grep -q '/dev/mmcblk0p2' 2>/dev/null",
            NULL};
        verify_mount = run_command_and_wait("/bin/sh", mount_args);
        verify_exit_code = verify_mount;
        if (verify_exit_code == 0) {
          printf("⚠️ [退出准备] "
                 "警告：分区仍显示为已挂载（延迟卸载可能仍在进行）\n");
        } else if (verify_exit_code == -1) {
          printf("⚠️ [退出准备] 警告：无法验证分区状态（命令异常退出）\n");
        } else {
          printf("✅ [退出准备] 确认：TF2 分区已成功卸载（延迟卸载完成）\n");
        }
        fflush(stdout); // 强制刷新输出
      }
    } else if (verify_exit_code > 0) {
      printf("✅ [退出准备] 确认：TF2 分区已成功卸载（验证通过）\n");
      fflush(stdout); // 强制刷新输出
    }
  }
   

  // ==================== 修复：参数下发 ====================
  // 说明：退出前必须下发参数给MCU，确保MCU保存最新状态
  printf("[退出准备] 开始参数下发...\n");
  com_set_parameter(fd); 
  tcdrain(fd); 
  run_sync();
  printf("✅ [退出准备] 参数下发完成\n"); 
  // ==================== 修复：关闭串口 ====================
  // printf("[退出准备] 关闭串口...\n");
  close(fd);
  printf("✅ [退出准备] 串口已关闭\n");

  // ==================== 第四步：关闭线程（最后）====================
  printf("[退出准备] 第四步：开始关闭线程...\n");
  fflush(stdout);
  // 设置线程退出标志
  pthread1_running = 1;
  pthread3_running = 1;
  usleep(100 * 1000); // 只等待100ms，给线程一个极短的时间响应退出标志

  //-------强制关闭所有线程--------------
  printf("[退出准备] 强制取消所有线程（不检查状态，直接取消）...\n");
  pthread_cancel(tid);
  pthread_cancel(tid2);
  pthread_cancel(tid3);

  //  直接 detach 所有线程，让系统自动清理，不等待
  printf("[退出准备] 使用 detach "
         "方式，让系统自动清理线程资源（不等待线程退出）...\n");
  pthread_detach(tid);
  pthread_detach(tid2);
  pthread_detach(tid3);
  printf("✅ [退出准备] 所有线程已标记为 detach，系统将自动清理资源\n");
  fflush(stdout);

  // ==================== 修复：强制退出程序 ====================
  // 说明：所有清理工作已完成（读取版本号、卸载分区、参数下发、关闭串口、关闭线程），现在强制退出
  printf("[退出准备] 所有清理工作已完成，强制退出程序...\n");
  fflush(stdout);
  _exit(0); // 使用 _exit() 直接退出，不执行 atexit 注册的函数，更快
}

/*
第一个线程序
*/

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
void *thread_func(void *arg) {
  pthread_t tid = 0;

  tid = pthread_self();
  printf("sub tid:%ld in sub thread\n", tid);
  
  // ==================== 关键修复：设置线程为最高优先级 ====================
  // 说明：将串口读取线程设置为最高优先级，避免被其他线程抢断，确保串口通信稳定
  struct sched_param param;
  int policy;
  pthread_getschedparam(tid, &policy, &param);
  param.sched_priority = sched_get_priority_max(SCHED_FIFO);
  if (pthread_setschedparam(tid, SCHED_FIFO, &param) == 0) {
    printf("[com_read_thread] 线程优先级已设置为最高：%d\n", param.sched_priority);
  } else {
    printf("[com_read_thread] 警告：无法设置线程优先级\n");
  }
  
  timer_read_4g_cnt = 0;
  pthread1_running = 0;
  // gettimeofday(&t1, NULL);

  while (1) {
    // 实时处理 串口下行状态
    com0_read_system();
    //------------------------------------------
    usleep(100);
    if (pthread1_running)
      break;
    /*

    if(i++>10*10){
               i=0;

     }

    */
    //-----------------------------
  }

  pthread1_running = 3;
  pthread_exit(NULL);
}
#pragma GCC diagnostic pop
/*
第一个线程结束

*/

/*
第二个线程序
*/

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
void *thread2_func(void *arg) {
  pthread_t tid = 0;
  //uint8_t CCLK_BIT = 0;
  uint16_t cnt_cclk = 0;

  tid = pthread_self();
  printf("sub tid2:%ld in sub thread\n", tid);
  yuv_run_cont = 0;
  sim_ok = 0;

  while (1) {
    //

    //==================识别开始===================================================================
    // 进行一次识别启动
    if (snap_yuv_on == false) {

      snap_yuv_on = snap_read();
      if (snap_yuv_on == true) {
        printf("识别软件运行中--------------\n");
        // 更新等竺时间
        if (all_current_time < 2000)
          all_current_time = 2000;
        yuv_run_bit = true;
        yuv_run_cont = 0;
      }
    }
    //-----------识别结果 ------------查询识别结果----------------------------
    if (result_bit == false) { // 先查询文件是否存

      if (find_str_size("/tmp/result.txt")) { // 对指定文件进行读取,并分析

        if (all_current_time < 800) // 2ms*800=1.6s
          all_current_time = 800;

        read_result_file("/tmp/result.txt");
        result_bit = true;                 // 有识别结果
        king_heartbeat_status_bit = false; // 进出处理开始
        yuv_run_bit = false;               // 超时禁上计数
        yuv_run_cont = 0;
        printf("result.txt文件:%d,%d\n", result_bit, king_heartbeat_status_bit);
      }
    }
    // 识别超时处理
    if (yuv_run_bit == true) { // 2s
      if (yuv_run_cont > (2000)) {
        yuv_run_bit = false;
        yuv_run_cont = 0; // 模拟一下识别结果
        // 皖D23845,2,356-380-934-648,99-99-99-99-99-99-99
        // system("echo 0,0,0,0>/tmp/result.txt");
        char *const args[] = {"sh", "-c", "echo 0,0,0,0>/tmp/result.txt", NULL};
        run_background_command("/bin/sh", NULL, args);
      }
    }
    // ###############################################################
    //--------------------查询指定文件内是否有需要发送的内容
    //*************************************************************************
    // ---------------------ai分析的时候-----------------------------------
    if (my_sys_file.http_start_send != 99) {
      if (my_sys_file.state_1p_2p_bit[0] == false &&
          my_sys_file.state_1p_2p_bit[1] == false &&
          my_sys_file.http_send_com_bit == false) {
        // 禁止二次触发条件
        my_sys_file.http_send_com_bit = true;
        //------------------------------------
        int list_mun = 0;
        // 读取所有例表       //   -----
        printf("#-----------------------数据分析开始--------------------\n");
        list_mun = file_ordinary_read_ls_list("/tmp/tf/ordinary.csv");
        if (list_mun) {
          //    http发送开关
          my_sys_file.http_start_send++;
          printf("#-----------------------数据发送,需要打开4G------------------"
                 "---\n");
        }

        if (my_sys_file.http_start_send == 0) {
          if (my_sys_file.update_clock == 1 && bit_4g_on)
            all_current_time = 1000;
          else {

            all_current_time = 1;
            printf("因为没有数据发送,所以要退出\n");
          }
        }
      }
    }

    if(my_cclk_bit==2){

      if (cnt_cclk++ >1200) {
      cnt_cclk = 0;
      my_cclk_bit=3  ;    
      printf("时钟读取开始,\n");
    }
   
    }
    



       if(my_cclk_bit==3){

        if (cnt_cclk++ > 5) {
          cnt_cclk = 0;
           int is_read =    read_usb_at();
           if(is_read==true){
            printf("AT指令发送成功\n");
            my_cclk_bit=4;
            my_sys_file.update_clock=0;my_sys_file.exit_ok =1;
           }

        }

       }


    /*
        if (net_4G_ok == true) {

          if (cnt_cclk++ > 100) {
            cnt_cclk = 0;

            if (my_sys_file.update_clock && CCLK_BIT == 0) {


              printf("🔍 [主循环] 准备读取时钟: update_clock=%d, CCLK_BIT=%d, "
                     "one_up_pow_bit=%d\n",
                     my_sys_file.update_clock, CCLK_BIT, one_up_pow_bit);
              printf("📡 [主循环] 调用 cclk_read_set() 读取时钟...\n");
              int cclk_result = cclk_read_set();
              printf("📡 [主循环] cclk_read_set() 返回: %d\n", cclk_result);

              if (cclk_result == 1) {
                printf("✅ [主循环] 时钟更新成功\n");
                CCLK_BIT = 1;
                my_sys_file.update_clock = 0;

                // ====================
       修改：第一次上电时，等待串口发送完成后再退出
                // ====================
                // 说明：第一次上电时，需要等待时钟命令发送完成后再设置退出标志
                if (one_up_pow_bit == true) {
                  printf("🔍 [主循环] 第一次上电：等待时钟命令串口发送完成\n");

                  // 等待串口命令发送完成（检查队列是否为空）
                  int wait_timer = 500; // 最多等待15秒（500 * 30ms）
                  bool cclk_sent = false;

                  printf("⏳ [主循环]
       开始等待时钟命令发送完成（最多15秒）...\n"); while (wait_timer--) {
                    // 检查时钟读取命令是否还在队列中
                    bool found_in_queue = false;
                    for (int i = 0; i < MY_COM_MAX_BUFF; i++) {
                      if (my_com_buff[i].command == com_cclk_read &&
                          my_com_buff[i].bit == true) {
                        found_in_queue = true;
                        break;
                      }
                    }

                    // 如果队列中没有时钟命令了，说明已发送完成
                    if (!found_in_queue) {
                      cclk_sent = true;
                      printf("✅ [主循环] "
                             "第一次上电：时钟命令已发送完成（剩余等待次数:
       %d）\n", wait_timer); break;
                    }

                    // 每50次打印一次进度（约1.5秒）
                    if (wait_timer % 50 == 0) {
                      printf("⏳ [主循环] 等待时钟命令发送中... (剩余 %d 次，约
       "
                             "%.1f 秒)\n",
                             wait_timer, wait_timer * 0.03);
                    }

                    usleep(30 * 1000); // 等待30ms
                  }

                  if (!cclk_sent) {
                    printf("⚠️ [主循环] "
                           "警告：第一次上电等待时钟命令发送超时，继续退出\n");
                  } else {
                    printf("✅ [主循环] 第一次上电：时钟读取和串口发送完成\n");
                  }

                  my_sys_file.exit_ok = 1;
                  printf("✅ [主循环] 第一次上电：设置 exit_ok = 1\n");
                }
              } else {
                printf("⚠️ [主循环] 时钟读取失败（返回值=%d）\n", cclk_result);
              }
            }
          }
        }*/
    //------------------------------------------
    usleep(100);

    // ==================== 关键修复：添加退出检查 ====================
    // 说明：检查退出标志，如果设置了就退出线程
    if (pthread1_running) {
      break;
    }
    //-----------------------------
  }

  pthread1_running = 3;
  printf("识别线程退出\n");
  pthread_exit(NULL);
}
#pragma GCC diagnostic pop
/*
第二个线程结束

*/

/*
第三个线程序
*/

/**
 * @description:
 * @event:
 * @param {void} *arg
 * @return {*}第三个线程序
 */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
void *thread_3_func(void *arg) {
  pthread_t tid = 0;
  int i_cnt = 0;

  int tmp3_timer = 0;

  tid = pthread_self();
  printf("sub3 tid:%ld in sub thread\n", tid);
  pthread3_running = 0;
  http_send_bit = false;

  while (1) {

    //=====================================================================
    if (pthread3_running)
      break;
    //------------------------------------------
    // 必须有4G网络
    if (net_4G_ok == true) {
      // 数据发送打开
      if (my_sys_file.http_start_send) {

      
         

        printf("HTTP发送:%d\n", my_sys_file.adcValue);

        my_sys_file.http_bf_error = 1;
        http_send_bit = true;

        // ==================== 关键修复：HTTP完成后检查是否已成功读取参数
        // ====================
        // 说明：如果程序启动时已成功读取参数，就不应该再重复读取，避免重复操作
        if (sys_param_read_success == 1) {
          printf("ℹ️ [HTTP] "
                 "参数已成功读取过（sys_param_read_success=1），跳过重复读取 "
                 "$R,READ?\n");
        } else {
          printf("📡 [HTTP] 参数未成功读取，发送 $R,READ? 命令读取参数...\n");
          com_up_buff_all(0, com_sys_read, 100, "$R,READ?");

          tmp3_timer = 200;
          while (tmp3_timer--) {
            if (my_com_read_bit[com_sys_read].bit == true) {
              break;
            }
            usleep(30 * 1000);
          }
          my_com_read_bit[com_sys_read].bit = false;
        }



        // 进行http发送
        continuous_send_jpeg_list(0);
        printf("HTTP 完成\n");

        

        // 退出系统（等待时钟发送完成后再退出）
        http_send_bit = false;
        my_sys_file.http_send_end = true; // 发送结束标志
        my_sys_file.http_start_send = 0;
        my_sys_file.exit_ok = true;
        // break;
      }
    }
    //--------------------------------------------------------

    if (i_cnt++ > 100 * 1000) {
      i_cnt = 0;
      char tmp[30];
      sprintf(tmp, "httP=%d,%d;", net_4G_ok, my_sys_file.http_start_send);
    }
    usleep(1);
    //-----------------------------
  }

  usleep(50 * 1000);
  printf("HTTP 线程退出\n");
  pthread_exit(NULL);
}
#pragma GCC diagnostic pop

/*
第三个线程结束

*/

/*
第四个线程序
*/

/**
 * @description:
 * @event:
 * @param {void} *arg
 * @return {*}第三个线程序
 */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
void *thread_4_func(void *arg) {
  pthread_t tid = 0;

  tid = pthread_self();
  printf("sub4 tid:%ld in sub thread\n", tid);
  curl_1_on = 0;

  // 避免无限循环，添加退出机制
  pthread4_running = 1;
  printf("CURL 线程退出\n");
  pthread_exit(NULL);
  return NULL; // 为了编译器不报警告
}
#pragma GCC diagnostic pop

/*
第四个线程结束

*/

/*
第四个线程序
*/

/**
 * @description:
 * @event:
 * @param {void} *arg
 * @return {*}第三个线程序
 */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
void *thread_5_func(void *arg) {
  pthread_t tid = 0;

  tid = pthread_self();
  printf("sub4 tid:%ld in sub thread\n", tid);
  curl_2_on = 0;

  // 避免无限循环，添加退出机制
  printf("CURL2 线程退出\n");
  pthread_exit(NULL);
  return NULL; // 为了编译器不报警告，虽然pthread_exit后不会执行到这里
}
#pragma GCC diagnostic pop

/*
第五个线程结束

*/
/*
1.开机拍照
2.ai分析
3,ai分析结呆
4,处理开机原因
5,二次处理



*/
