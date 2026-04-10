/*
 * @Date: 2024-08-20 11:13:00
 * @LastEditors: fu
 * @LastEditTime: 2025-11-22 16:33:07
 * @FilePath: \undefinedd:\Users\fu-st\AppData\Local\finalshell\temp\edit\197-st_sample-Encoder-update.c
 * \undefinedd:\Users\fu-st\AppData\Local\finalshell\temp\edit\197-st_sample-Encoder-yuv.c
 * \undefinedd:\Users\fu-st\AppData\Local\finalshell\temp\edit\197-st_sample-Encoder-yuv.c
 */
/*
#include <stdio.h>
#include <stdlib.h>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>

#include <unistd.h>

#include <imp/imp_log.h>
#include <imp/imp_system.h>
#include <stdbool.h>
#include <string.h>

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>

#include <sys/time.h>

#include <time.h>

#include <sys/socket.h>

#include <netdb.h>

#include <sys/select.h>

#include "sample-common.h"
*/

#include <math.h> // 添加这行来解决警告

/*
   //240423 增加一个倒计时,如果 2秒内没有分析到图片,更改默认为空



*/

#include <dirent.h>
#include <stdio.h>
#include <sys/types.h>

// 查询文件
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h> 

// 以太网查询
#include <errno.h>

// http协议
#include <curl/curl.h>

#include <termios.h>

// 自己协议
#include "myapp.h"

// 线程
#include <pthread.h>

/*
第二个线程序
*/

void *thread_func(void *arg);

#define TAG "sample-Encoder-yuv"

// 软件版本号
#define VER "20"

// 11 更改串口发送方式 ,优化时间   240731-11
// 17  增加usb 4G 联网状态读取,sim卡状态读取,信号每次发送前处理
// 18   增加为四张图片,做预拍 进一张,出一张,每路两张
// 0926  1 更改了拍进场照片时需要过滤小车牌,主要是为了把相邻车位上的车牌识别到
// 2 更改了下载服务地址ip

#define USB_ON 1

#define V_LDO 1
/*



 #########发送时间多张图片优先,再识别车牌  车牌进行一一对比,有两个以上才算不一样
 发送张数,可以设置



*/

// #define SoftVersion  "SUTONG_SENSOR_LG_C_V001"
// const char* SoftVersion = "SUTONG_SENSOR_LG_C_V001"
// const char* compile_time = __DATE__ " " __TIME__;
//  char SoftVersion[] = {"SUTONG_STM32F4\x00"};
//************************************************
/*
NET=4G 或RJ
//identify  图片识别是否打开  0关闭 1打开
IDENTIIFY=1
//JPG图片拍照多少次开始发送
JPG_SEND=1
//-debug-----------------------
//视频流 video streaming
VIDEO=0


NET=0
IDENTIIFY=1
//拍多少张图片,发送一次
JPG_SEND=1
VIDEO=0
MY-IP=192.168.0.107
MY-WG=192.168.0.1
HTTP-IP=47.104.179.15
HTTP-PORT=18010
//累计图片次数
ADD_JPG=0
//上次发送的到计时,为0时,重新开始数
JPG_MUN=0
//http发送成功多少次
HTTP_OK=0
HTTP_ERROR=0
HTTP_SEND=0
PLATE_ID=沪A1234567
//定时打开时间
TIMER_ON=100
定时关闭时间
TIMER_OFF=30

//---------------------------------
plate_id[0] 刚才识别出来的车牌
plate_id[1]为1路上次形成状态的车牌
plate_id[2]为2路上次形成状态的车牌
plate_id[4]为激光同步过来的车牌
//---------------------------------


*/

#define JPG_LX 2 // 2-200万 5=500万

#define PLATE_MAX 6
#define LIST_MAX 30

#define YP_MUN 1

// 2号usb
int usb2_fd;
struct __sys_file_r {

  unsigned char net;      // 4G 或RJ  0和1
  unsigned char identify; // 图片识别是否打开 0关闭 1打开
  unsigned char jpg_send; // 图片发送是否打开
  unsigned char video;    // 视频调试是否打开,0和1

  unsigned char my_ip[25];   // 本本地ip
  unsigned char my_wg[25];   // 本地网关
  unsigned char http_ip[61]; //
  unsigned char http_port[8];
  // 以上需要设置, 以下为内部参数

  int add_jpg; // 等发送jpg图片例表,每发送成功一个,值减1
  int jpg_mum; // 最大次数
  int xt_cnt;  // 最大次数

  int http_ok;    // 发送次数
  int http_error; // 失败次数
  int http_send;  //
  long timer_on;
  long timer_off;

  unsigned char plate_id[PLATE_MAX][20];      // 车牌内容
  unsigned char plate_color[PLATE_MAX];       // 车牌颜色
  unsigned char plate_license[PLATE_MAX][20]; // 车牌位置
  unsigned char plate_send; // 图片识别后是否发送,1发送,0-不发送
  unsigned char http_bf_error; // 发送出错后再次补发

  unsigned int ordinary_list[LIST_MAX + 1]; // 普通例表
  unsigned char vip_cnt;                    // vip指针
  unsigned char ordinary_cnt;               // 普通指针
  unsigned int vip_ordinary_mun;

  unsigned char system_set_ok;
  // 产品ID
  unsigned char my_id[9]; // A4000001
  unsigned char
      source; // 上电开机=0, ,心跳=1,有车=2,无车=3,4=升级文件,5.读取日志.
              // 升级系统文件  31 32 33 34
  unsigned char parking[5]; // 停车状态 0及时值, 1为当前转存值,2为
  unsigned char branch
      [5]; // 分路
           // 0为1路或2路及时值,1为1路当前值,2为1路上次的值,3,为2路当前值,4为2路上次的值
  unsigned int distance[5]; // 距离0为及时送来的,1为当前1路值,2为上次1路值 ,
  unsigned int strong[5]; // 强度
  unsigned char CCLK[20]; // 时钟 年月日 时分秒
  unsigned char sensorTime[20];
  // unsigned char SYS_TIME[20];   // 时钟 年月日 时分秒
  unsigned char inoutNo[3][17]; // 进出流水号

  unsigned char plate_state;
  unsigned char vip_ordinary_type;
  unsigned char vip_ordinary_cnt;
  unsigned char Force_processing; // 1-强制发送 0-不一定发送

  // unsigned char xt_cnt; //心跳累计多少次了
  unsigned char xt_max;       // 心跳最大次数
  unsigned char new_on_state; // 当前状态

  unsigned char nodeNo[9]; // A4000001

  unsigned char log_cnt; // 日志条目
  unsigned char log_type;
  unsigned int log_line;
  //------------
  unsigned char update_clock;
  unsigned char parameter_save;

  unsigned char log_save;
  // CURLOPT_TIMEOUT curl 发送总超时
  unsigned char curl_timeout;

  unsigned char http_start_send; // http发送开启>0,0不开启发送
  unsigned char
      com_source; // 上电开机=0, ,心跳=1,有车=2,无车=3,4=升级文件,5.读取日志.
                  // 升级系统文件  31 32 33 34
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
  unsigned int rdMax;        // 最大值
  unsigned char rdMin;       // 最大值
                             //-----------------------------------
  unsigned int adc;          // 最大值
  unsigned char useBranch1;  // 1路开关
  unsigned char useBranch2;  // 2路开关
  unsigned char photo0Delay; // 预拍延时  0=不拍,1>=延时次数

  unsigned int adcValue;

  unsigned char read_list_all; // 所有待发例表

  unsigned char yp_on; // 预拍开关
  //-----------------------------------------
};

struct __sys_file_r my_sys_file;

struct __sys_com_r {

  unsigned char bit; // 开启
  unsigned char ok;  // 指令发送成功,

  unsigned char wr_rd; // 读或写
  unsigned char command;
  unsigned char one; // 一级菜单
  unsigned char two; // 二级菜单
  unsigned int cnt;  // 累加器
  unsigned char max; // 最大出错次数
  char buff[200];
};
struct __sys_com_r my_com_buff[16];

enum return_mun {
  result_return = 0,
  result_ok = 1,
  result_error = 4,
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
  com_up_ys_ok,    // 延时拍照
  com_send_inout_ok,
  com_send_xt_ok,
  com_4G_ip_ok,
  com_AI_ok,
  com_file_name_mun_ok, // 图片文件名序号
  com_plate_ok,
  com_9p_list_ok,
  com_command_t,

  up_com_plate = 1,
  up_com_9p_list = 2,
  up_com_4g,
  up_com_xt, // 心跳
  up_com_in, // 进出
  up_com_file,
  up_com_list_mun, // 待发例表

};

struct __sys_send_file_r {
  unsigned char bit; // 是否可以发送.发送完清0
  unsigned char ok;  //

  unsigned char code[20];       // 报警类型 lginout
  unsigned char nodeNo[20];     // 服务器ID
  unsigned char sensorNo[9];    // 传感器号
  unsigned char branchNo;       // 分路号
  unsigned char inoutFlag;      // 进出标志,有车或无车
  unsigned char inoutTime[20];  // 进出时间
  unsigned char sensorTime[20]; // 上电拍照时记的时间
  unsigned char plateNo[20];    // 车牌号
  unsigned char plateColo;      // 颜色
  // unsigned char inoutNo[20];    // 流水号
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
  unsigned char helpSensor[9]; // 辅机 分支对应的辅机
  unsigned char deng;          // 指示灯
  unsigned int resend;         // 补发次数
  unsigned char print;         // 打印开关
  unsigned char cardNo[21];    // sim卡号
  unsigned int rdMax;          // 最大值
  unsigned int rdMin;          // 最小值

  unsigned int adcValue;

  unsigned int list; // 例表文件名
};
// VIP例表
// struct __sys_send_file_r my_vip_sys[30];
// 普通例表.
struct __sys_send_file_r my_ordinary_sys[30];

struct __sys_send_file_r my_ordinary_read;

struct __sys_send_file_r my_gc_list_read;

uint8_t net_4G_ok = false;
uint8_t com_send_on = false;

uint32_t timer_read_4g_cnt = 0;
uint8_t timer_read_4g_on = false;
// 功能: 串口发送内存例表

#define LIST_COM_SEND 8

struct __sys_send_com_r {

  unsigned char buff[200];
};

struct __sys_send_com_r sys_send_com_list[LIST_COM_SEND];

// 测试用的长度,
long all_len;
// 网络状态
int RJ45_net_ok;
int bit_4g_on = false;
uint8_t usb4g_send_on = false;

uint8_t king_heartbeat_status_bit = false;

uint16_t curl_cnt;
FILE *file_curl; // 定义文件指针变量
// 接收缓存
unsigned char curl_read_buff[400];

// 第二张图片的地址位置
unsigned char *str2_encode;

/*


*/

#define BUFSIZE 1000
#if V_LDO
// #define BAUDRATE B115200
#define BAUDRATE B230400

#else
#define BAUDRATE B9600 // B115200
#endif
char ATPORT[1024];

int fd;

void timer_r(void);

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}
 */
int file_sting_save(char *str);

// curl协议
int C_CURL(char *str);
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

int write_parameter_file(void);

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}
 */
int file_ordinary_read_list(char *str);

/**
 * @description: 保存普通例表文件
 * @event:
 * @return {*}
 */
int file_save_ordinary_list(uint8_t sn);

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
int file_gc_read_list(char *str);

// static void sleep_ms(unsigned int secs);

/**
 * @description: 保存过程图片, 1路和2路各一张
 * @event:
 * @param
 * @return {*}
 */
int save_gc_jpeg(void);
/**
 * 保存所有日志文件,文件过大要知道自动删除
 *
 */
/**
 * @description:
 * @event:
 * @param {uint8_t} sn
 * @return {*}-=
 */
int file_log_save(uint8_t sn);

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
 * @param {char} *port
 * @return {*}
 */
int open_port_com(char *port) //
{
  struct termios options;
  int fd;
  fd = open(port, O_RDWR | O_NOCTTY | O_NDELAY);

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
      printf("Open port   succeed\r\n");
    }
  }

  return (fd);
}

/**
 * @description:
 * @event:
 * @param {int} fd
 * @param {char} *str
 * @return {*}
 */
int send_com(int fd, char *str) {
  // printf("AT send :%s\r\n", str);
  write(fd, str, strlen(str));
  write(fd, "\r\n", 2);
  sleep_ms(30);
  return 0;
}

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
  printf("gc文件名是 :%s\n", filename);

  all_len = 0;
  FILE *file = fopen(filename, "rb");
  if (file == NULL) {
    printf("Failed to open file.\n");
    return NULL;
  }

  fseek(file, 0, SEEK_END);
  //  fclose(file);
  long long fileSize = ftell(file);

  // printf("文件大小是 :%lld\n", fileSize);

  // fclose(file); // 关闭文件

  // FILE *file;
  // unsigned  char buffer[fileSize+1]; // 定义足够大的缓冲区存放文件内容
  unsigned char *buffer;

  buffer = (unsigned char *)malloc(sizeof(unsigned char) * fileSize + 1);
  if (buffer == NULL) {
    printf("内存分配失败\n");
    fclose(file);
    return NULL;
  }

  // file = fopen("1.jpg", "r"); // 打开要读取的文件（"filename"为文件名）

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
 * @description:
 * @event:
 * @param {char} *str0
 * @param {long} in_len
 * @return {*}
 */
unsigned char *base64_encode(const char *str0, long in_len) {
  unsigned char *str =
      (unsigned char *)str0; // 转为unsigned char无符号,移位操作时可以防止错误
  unsigned char base64_map[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstu"
                               "vwxyz0123456789+/"; // 数组形式,方便修改
  long len = 0;       // base64处理后的字符串长度
  long str_len;       // 源字符串长度
  long flag = 0;      // 用于标识模3后的余数
  unsigned char *res; // 返回的字符串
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
                // all_len =len;
  return res;
}
// 预计算的base64查找表
static const unsigned char base64_table[256] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x3E, 0xFF, 0xFF, 0xFF, 0x3F,
    0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0xFF,
    0xFF, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E,
    0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28,
    0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
};

/**
 * @description:
 * @event:
 * @param {char} *code0
 * @return {*} 解码 base64
 */
unsigned char *base64_decode(const char *code0, long in_len) {
  unsigned char *code = (unsigned char *)code0;
  long len, str_len, flag = 0;
  unsigned char *res;
  unsigned char a[4];

  len = in_len;
  if (code[len - 1] == '=') {
    if (code[len - 2] == '=') {
      flag = 1;
      str_len = len / 4 * 3 - 2;
    } else {
      flag = 2;
      str_len = len / 4 * 3 - 1;
    }
  } else {
    str_len = len / 4 * 3;
  }

  res = (unsigned char *)malloc(sizeof(unsigned char) * str_len + 1);
  if (!res) return NULL;

  for (long i = 0, j = 0; j < str_len - flag; j += 3, i += 4) {
    // 使用查找表直接获取base64值
    a[0] = base64_table[code[i]];
    a[1] = base64_table[code[i + 1]];
    a[2] = base64_table[code[i + 2]];
    a[3] = base64_table[code[i + 3]];

    res[j] = a[0] << 2 | a[1] >> 4;
    res[j + 1] = a[1] << 4 | a[2] >> 2;
    res[j + 2] = a[2] << 6 | a[3];
  }

  switch (flag) {
  case 0:
    break;
  case 1: {
    a[0] = base64_table[code[len - 4]];
    a[1] = base64_table[code[len - 3]];
    res[str_len - 1] = a[0] << 2 | a[1] >> 4;
    break;
  }
  case 2: {
    a[0] = base64_table[code[len - 4]];
    a[1] = base64_table[code[len - 3]];
    a[2] = base64_table[code[len - 2]];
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
/*
size_t WriteCallback3(void *contents, ssize_t size, size_t nmemb, void *userp) {
  // 将从服务器接收到的数据写入文件或处理其他逻辑
  // printf("CURL START:\n");
   char tmp[300];
  // printf("%.*s", (int)(size * nmemb), (char *)contents);
  // printf("", (int)(size * nmemb), (char *)contents);
    sprintf (   tmp, "$R,CURL=%s\n",(char *)contents);
  send_com(fd, tmp);  //

  my_sys_file.http_bf_error = 0;
  //  printf("\nCURL END:%d \n", my_sys_file.http_bf_error);

  // write_parameter_file();
  // system("sync"); // 写入sd卡

  return size * nmemb;
}
*/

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
  // printf("%s", *contents); // 打印返回的数据
  //"timestamp":"2024-07-23 16:14:19","status":400,"error":"Bad
  // Request","message":"JSON parse error: malformed input around byte 165;
  // nested exception is com.alibaba.fastjson.JSONException: malformed input
  // around byte 165","path":"/park/camera"}

  char *str = (char *)contents;

  int j = 0, t = 0;

  for (j = 0; j < 400; j++)
    curl_read_buff[j] = 0;
  j = 0;

  curl_read_buff[j++] = '$';
  curl_read_buff[j++] = 'R';
  curl_read_buff[j++] = ',';
  curl_read_buff[j++] = 'C';
  curl_read_buff[j++] = 'U';
  curl_read_buff[j++] = 'R';
  curl_read_buff[j++] = 'L';
  curl_read_buff[j++] = '=';

  for (; j < 397; j++) {
    if (str[t] == 0)
      break;
    curl_read_buff[j] = str[t++];
  }
  curl_read_buff[j++] = '\n';
  curl_read_buff[j++] = 0;

  send_com(fd, (char *)curl_read_buff);

  int i = find((char *)curl_read_buff, "true");

  /*
   char tmp[300];
  sprintf (   tmp, "$R,CURL=%s\n",(char *)contents);
  send_com(fd, tmp);  //
  //{"msg":"鎴愬姛","code":200,"err":0,"data":{"id":"172164191971797001"},"success":true}
    int     i = find(tmp, "true");

    */

  if (i) {
    my_sys_file.http_ok = 1;

  }

  else {
    my_sys_file.jpg_rd_error_on = 1;
    my_sys_file.http_error = 1;
  }

  return realsize;
}

long long standard_to_stamp(char *str_time) {
  struct tm stm;
  int iY, iM, iD, iH, iMin, iS;
  memset(&stm, 0, sizeof(stm));
  iY = atoi(str_time);     // 2024
  iM = atoi(str_time + 5); // 和实际输入的格式 有关系
  iD = atoi(str_time + 8);
  iH = atoi(str_time + 11);
  iMin = atoi(str_time + 14);
  iS = atoi(str_time + 17);
  stm.tm_year = iY - 1900;
  // stm.tm_year = iY ;
  stm.tm_mon = iM - 1;
  // stm.tm_mon = iM ;
  stm.tm_mday = iD;
  stm.tm_hour = iH;
  stm.tm_min = iMin;
  stm.tm_sec = iS;
  // printf("解析后的时间是%d-%d-%d %d:%d:%d\n", iY, iM, iD, iH, iMin, iS);

  // return (int)mktime(&stm);
  return (long long)mktime(&stm) * 1000;
}
//-----------------------------------------------------

/**
 * @description:
 * @event:
 * @param {unsigned char} *str
 * @param {unsigned char} *code
 * @return {*} ---进行发送前打包数据
 */
void page_system_t(unsigned char *str, unsigned char *code) {

  char tmp[50];
  // char _send_buff[100];
  int i, j = 0, yy = 0;
  struct __sys_send_file_r *tmp_send_file_r;
  long long num, j_mun;

  tmp_send_file_r = &my_ordinary_sys[my_sys_file.vip_ordinary_cnt];
  printf("4普通方式发送\n");

  printf("时间:%s\n", tmp_send_file_r->inoutTime);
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

  // sprintf(_send_buff, "@E,CL1:%s\n", tmp);
  // send_com(fd, _send_buff);

  num = standard_to_stamp(tmp);
  num = num - (8 * 3600 * 1000);
  j_mun = num;
  strcpy((char *)str, "{\r\n");
  // num = 3600;
  //"code":"lginout",
  sprintf(tmp, "\"code\": \"%s\",\r\n", "lginout");
  strcat((char *)str, (char *)tmp);
  //----------------"sensorNo":"",-----------------------
  tmp_send_file_r->sensorNo[8] = 0;
  sprintf(tmp, "\"sensorNo\": \"%s\",\r\n", tmp_send_file_r->sensorNo);
  strcat((char *)str, (char *)tmp);
  //---------------------------------
  //---------------- branchNo-----------------------
  // sprintf(tmp, "\"branchNo\": %d,\r\n", my_sys_file.branch[0]);
  sprintf(tmp, "\"branchNo\": %d,\r\n", tmp_send_file_r->branchNo);
  // sprintf(tmp, "\"branchNo\": %d,\r\n", 1);
  strcat((char *)str, (char *)tmp);
  //---------------------------------
  //----------------"inoutFlag":"",-----------------------
  sprintf(tmp, "\"inoutFlag\": %d,\r\n", tmp_send_file_r->inoutFlag);
  strcat((char *)str, (char *)tmp);
  //----------------inoutTime-----------------
  sprintf(tmp, "\"inoutTime\": %lld,\r\n", num);
  strcat((char *)str, (char *)tmp);

  //------------- --------------------------
  if (strlen((const char *)tmp_send_file_r->plateNo) > 1) {
    unsigned char *tmp_base64;
    tmp_base64 = base64_encode((char *)tmp_send_file_r->plateNo,
                               strlen((const char *)tmp_send_file_r->plateNo));
    sprintf(tmp, "\"plateNo\": \"%s\",\r\n", (char *)tmp_base64);
    free(tmp_base64);
  }

  else {

    strcpy(tmp, "\"plateNo\": \"\",\r\n");
  }
  // sprintf(tmp, "\"plateNo\": \"%s\",\r\n",(char *) tmp_base64);

  // sprintf(tmp, "\"plateNo\": \"%s\",\r\n", "沪V12345");
  strcat((char *)str, (char *)tmp);
  //-------------------plateColo----0:black 1:white 2:blue 3:green 4:yellow
  // 5:orange 6:red 7:brown 8:gray 9:pink 10:purple----------------
  if (tmp_send_file_r->plateColo == 0)
    sprintf(tmp, "\"plateColor\": \"%s\",\r\n", "黑");
  else if (tmp_send_file_r->plateColo == 1)
    sprintf(tmp, "\"plateColor\": \"%s\",\r\n", "白");
  else if (tmp_send_file_r->plateColo == 2)
    sprintf(tmp, "\"plateColor\": \"%s\",\r\n", "蓝");
  else if (tmp_send_file_r->plateColo == 3)
    sprintf(tmp, "\"plateColor\": \"%s\",\r\n", "绿");
  else if (tmp_send_file_r->plateColo == 4)
    sprintf(tmp, "\"plateColor\": \"%s\",\r\n", "黄");
  else if (tmp_send_file_r->plateColo == 5)
    sprintf(tmp, "\"plateColor\": \"%s\",\r\n", "橙");
  else if (tmp_send_file_r->plateColo == 6)
    sprintf(tmp, "\"plateColor\": \"%s\",\r\n", "红");
  else if (tmp_send_file_r->plateColo == 7)
    sprintf(tmp, "\"plateColor\": \"%s\",\r\n", "棕");
  else if (tmp_send_file_r->plateColo == 8)
    sprintf(tmp, "\"plateColor\": \"%s\",\r\n", "灰");
  else if (tmp_send_file_r->plateColo == 9)
    sprintf(tmp, "\"plateColor\": \"%s\",\r\n", "粉");
  else if (tmp_send_file_r->plateColo == 10)
    sprintf(tmp, "\"plateColor\": \"%s\",\r\n", "紫");
  strcat((char *)str, (char *)tmp);

  sprintf(tmp, "\"distance\": %d,\r\n", tmp_send_file_r->distance);
  strcat((char *)str, (char *)tmp);
  //------------"strong":1234,----------------------
  sprintf(tmp, "\"strong\": %d,\r\n", tmp_send_file_r->strong);
  strcat((char *)str, (char *)tmp);

  //------------"source":1,----------------------
  sprintf(tmp, "\"source\": %d,\r\n", tmp_send_file_r->source);
  strcat((char *)str, (char *)tmp);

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
  // send_com(fd, "@E,HTTP_END\n");  //_send_buff
  // sprintf(_send_buff, "@E,CL2:%s\n", tmp);
  // send_com(fd, _send_buff);

  num = standard_to_stamp(tmp);
  num = num - (8 * 3600 * 1000);

  //-------------"photoTime":1111----------------------------------
  sprintf(tmp, "\"photoTime\": %lld,\r\n", num);
  strcat((char *)str, (char *)tmp);
  // send_com(fd, tmp);

  // long long num = atol((char *)tmp_send_file_r->inoutTime);
  // long long num = strtoll((char *)tmp_send_file_r->inoutTime,NULL,10);

  // sensorTime
  sprintf(tmp, "\"sensorTime\": %lld,\r\n", num);
  strcat((char *)str, (char *)tmp);
  //------------------------------------------

  // 电池电压
  sprintf(tmp, "\"voltage\": %d,\r\n", tmp_send_file_r->voltage);
  strcat((char *)str, (char *)tmp);
  // 信号
  sprintf(tmp, "\"signal\": %d,\r\n", tmp_send_file_r->signal);
  strcat((char *)str, (char *)tmp);
  // 蓝牙版本
  sprintf(tmp, "\"blueVer\": %d,\r\n", tmp_send_file_r->blueVer);
  strcat((char *)str, (char *)tmp);
  // 单片机版本
  sprintf(tmp, "\"mainVer\": %d,\r\n", tmp_send_file_r->mainVer);
  strcat((char *)str, (char *)tmp);
  // AI版
  sprintf(tmp, "\"aiVer\": %s,\r\n", VER);
  strcat((char *)str, (char *)tmp);
  // 拍版
  sprintf(tmp, "\"photoVer\": %d,\r\n", tmp_send_file_r->photoVer);
  strcat((char *)str, (char *)tmp);
  // 识版
  sprintf(tmp, "\"plateVer\": %d,\r\n", tmp_send_file_r->plateVer);
  strcat((char *)str, (char *)tmp);
  // 核版
  sprintf(tmp, "\"coreVer\": %d,\r\n", tmp_send_file_r->coreVer);
  strcat((char *)str, (char *)tmp);
  // 心跳
  sprintf(tmp, "\"heartGap\": %d,\r\n", tmp_send_file_r->heartGap);
  strcat((char *)str, (char *)tmp);
  // 累心
  sprintf(tmp, "\"heartCnt\": %d,\r\n", tmp_send_file_r->heartCnt);
  strcat((char *)str, (char *)tmp);
  // 强阀
  sprintf(tmp, "\"strongLine\": %d,\r\n", tmp_send_file_r->strongLine);
  strcat((char *)str, (char *)tmp);
  // 距阀
  sprintf(tmp, "\"distanceLine\": %d,\r\n", tmp_send_file_r->distanceLine);
  strcat((char *)str, (char *)tmp);
  // 检期
  sprintf(tmp, "\"rdGap\": %d,\r\n", tmp_send_file_r->rdGap);
  strcat((char *)str, (char *)tmp);
  // 加期
  sprintf(tmp, "\"speedGap\": %d,\r\n", tmp_send_file_r->speedGap);
  strcat((char *)str, (char *)tmp);
  // 有次
  sprintf(tmp, "\"inCnt\": %d,\r\n", tmp_send_file_r->inCnt);
  strcat((char *)str, (char *)tmp);
  // 无次
  sprintf(tmp, "\"outCnt\": %d,\r\n", tmp_send_file_r->outCnt);
  strcat((char *)str, (char *)tmp);
  // 进延
  sprintf(tmp, "\"inDelay\": %d,\r\n", tmp_send_file_r->inDelay);
  strcat((char *)str, (char *)tmp);
  // 补延	进场补拍延时，0不补拍
  sprintf(tmp, "\"reDelay\": %d,\r\n", tmp_send_file_r->reDelay);
  strcat((char *)str, (char *)tmp);
  // 辅拍	0禁止1通知
  sprintf(tmp, "\"helpTake\": %d,\r\n", tmp_send_file_r->helpTake);
  strcat((char *)str, (char *)tmp);
  // 辅延
  // 辅机收到提醒后延时多少秒拍摄。主机进拍无牌且配置通知辅机则立刻通知
  sprintf(tmp, "\"helpDelay\": %d,\r\n", tmp_send_file_r->helpDelay);
  strcat((char *)str, (char *)tmp);
  //	辅机	分支对应的辅机
  sprintf(tmp, "\"helpSensor\": \"%s\",\r\n", tmp_send_file_r->helpSensor);
  strcat((char *)str, (char *)tmp);
  // 指示灯
  sprintf(tmp, "\"deng\": %d,\r\n", tmp_send_file_r->deng);
  strcat((char *)str, (char *)tmp);
  // 补发	补发次数
  sprintf(tmp, "\"resend\": %d,\r\n", tmp_send_file_r->resend);
  strcat((char *)str, (char *)tmp);
  // 打印开关
  sprintf(tmp, "\"print\": %d,\r\n", tmp_send_file_r->print);
  strcat((char *)str, (char *)tmp);

  // 卡号
  sprintf(tmp, "\"cardNo\": \"%s\",\r\n", tmp_send_file_r->cardNo);
  strcat((char *)str, (char *)tmp);
  // 最大值
  sprintf(tmp, "\"rdMax\": %d,\r\n", tmp_send_file_r->rdMax);
  strcat((char *)str, (char *)tmp);
  // 最小值
  sprintf(tmp, "\"rdMin\": %d,\r\n", tmp_send_file_r->rdMin);
  strcat((char *)str, (char *)tmp);
  //--------------------------
  sprintf(tmp, "\"adc\": %d,\r\n", my_sys_file.adc);
  strcat((char *)str, (char *)tmp);
  //
  sprintf(tmp, "\"adcValue\": %d,\r\n", my_sys_file.adcValue);
  strcat((char *)str, (char *)tmp);
  //----------------
  sprintf(tmp, "\"useBranch1\": %d,\r\n", my_sys_file.useBranch1);
  strcat((char *)str, (char *)tmp);
  sprintf(tmp, "\"useBranch2\": %d,\r\n", my_sys_file.useBranch2);
  strcat((char *)str, (char *)tmp);
  // 预拍延时
  //  sprintf(tmp, "\"photo0Delay\": %d,\r\n", my_sys_file.photo0Delay);
  //  strcat((char *)str, (char *)tmp);
  //----------------------------------------------------------
  yy = 0;
  //-----------plateNo1  plateNo1-------------------------------
  if (my_gc_list_read.bit == 1 && (tmp_send_file_r->source)) {

    // j_mun
    //  photoData0    photoTime0   plateNo0  plateColor0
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
    // send_com(fd, "@E,HTTP_END\n");  //_send_buff
    // sprintf(_send_buff, "@E,CL2:%s\n", tmp);
    // send_com(fd, _send_buff);

    num = standard_to_stamp(tmp);
    num = num - (8 * 3600 * 1000);

    printf("mun:%lld:%lld,%lld\n", num, j_mun, j_mun - num);
    //
    if (j_mun > num && (j_mun - num < 120 * 1000)) {
      yy = 1;
      //-------------"photoTime":1111----------------------------------
      sprintf(tmp, "\"photoTime0\": %lld,\r\n", num);
      strcat((char *)str, (char *)tmp);

      if (strlen((const char *)my_gc_list_read.plateNo) > 1) {
        unsigned char *tmp_base64;
        tmp_base64 =
            base64_encode((char *)my_gc_list_read.plateNo,
                          strlen((const char *)my_gc_list_read.plateNo));
        sprintf(tmp, "\"plateNo0\": \"%s\",\r\n", (char *)tmp_base64);
        free(tmp_base64);
      }

      else {

        strcpy(tmp, "\"plateNo0\": \"\",\r\n");
      }
      strcat((char *)str, (char *)tmp);

      if (my_gc_list_read.plateColo == 0)
        sprintf(tmp, "\"plateColor0\": \"%s\",\r\n", "黑");
      else if (my_gc_list_read.plateColo == 1)
        sprintf(tmp, "\"plateColor0\": \"%s\",\r\n", "白");
      else if (my_gc_list_read.plateColo == 2)
        sprintf(tmp, "\"plateColor0\": \"%s\",\r\n", "蓝");
      else if (my_gc_list_read.plateColo == 3)
        sprintf(tmp, "\"plateColor0\": \"%s\",\r\n", "绿");
      else if (my_gc_list_read.plateColo == 4)
        sprintf(tmp, "\"plateColor0\": \"%s\",\r\n", "黄");
      else if (my_gc_list_read.plateColo == 5)
        sprintf(tmp, "\"plateColor0\": \"%s\",\r\n", "橙");
      else if (my_gc_list_read.plateColo == 6)
        sprintf(tmp, "\"plateColor0\": \"%s\",\r\n", "红");
      else if (my_gc_list_read.plateColo == 7)
        sprintf(tmp, "\"plateColor0\": \"%s\",\r\n", "棕");
      else if (my_gc_list_read.plateColo == 8)
        sprintf(tmp, "\"plateColor0\": \"%s\",\r\n", "灰");
      else if (my_gc_list_read.plateColo == 9)
        sprintf(tmp, "\"plateColor0\": \"%s\",\r\n", "粉");
      else
        sprintf(tmp, "\"plateColor0\": \"%s\",\r\n", "紫");
      strcat((char *)str, (char *)tmp);
    }
    /*else {   //清空当前状态
             my_gc_list_read.bit = 0;
    }*/

  } //

  printf("surl内容:%d:%s,\n", strlen((const char *)str), str);
  // sleep_ms(200);
  // printf("surl内容:%d:%s\n", strlen((const char *)str), str);

  strcat((char *)str, (char *)"\"photoData\": \"");
  strcat((char *)str, (char *)code);
  strcat((char *)str, (char *)"\"");
  //-------

  strcat((char *)str, (char *)"\r\n,");
  //----------图片-----------------------------
  if (yy) {

    //  my_gc_list_read.bit = 0;
    // my_gc_list_read.ok=1;

    strcat((char *)str, (char *)"\"photoData0\": \"");

    strcat((char *)str, (char *)str2_encode);
    // strcat((char *)str, (char *)"123");

    strcat((char *)str, (char *)"\"");
    //-------
    //\r\n}

    // sprintf(tmp,"photoData0内容:%d:\n", strlen((const char *)str2_encode));
    //  send_com(fd, (char *)tmp);  //
    //  printf(tmp);
  }

  strcat((char *)str, (char *)"\r\n}");

  // printf("surl内容:%d:\n%s\n", strlen((const char *)str), str);
  // send_com(fd, (char *)str);  //
  // sprintf(tmp, "all_len:%d\r\n", strlen((const char *)str));
  // printf(tmp);
  // send_com(fd, (char *)tmp);  //
}

/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}
 */
int C_CURL(char *str) {

  CURL *curl;
  CURLcode res;
  char tmp[100];
  unsigned char *data;

  int i = 1, t_long;
  /*
      strcpy(tmp, "http://");
      strcat(tmp, (char *)my_sys_file.http_ip);
      strcat(tmp, ":");
      strcat(tmp, (char *)my_sys_file.http_port);
      strcat(tmp, "/system/uploadPhotoBase64");
  */
  /*
   strcpy(tmp, "http://");
      strcat(tmp, (char *)my_sys_file.http_ip);
      strcat(tmp, ":");
      strcat(tmp, (char *)my_sys_file.http_port);
  http://test.sutongiot.com:18010
  http://test.sutongiot.com:18010/park/camera
  http://47.104.179.15:18010/park/camera
  */
  strcpy(tmp, (char *)my_sys_file.http_ip);
  strcat(tmp, "/park/camera");

  printf("surl网址:%s\n", tmp);

  curl = curl_easy_init();
  if (curl) {

    long len = strlen((const char *)str);
    // char tmp2[30];

    // sprintf(tmp2, "jpg_len:%ld\r\n",len);
    // send_com(fd, (char *)tmp2);  //

    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "POST");
    // curl_easy_setopt(curl, CURLOPT_URL,
    // "http://47.104.179.15:18010/park/camera");
    curl_easy_setopt(curl, CURLOPT_URL, tmp);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);

    // curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 3L); // 连接超时10秒
    // curl_easy_setopt(curl, CURLOPT_TIMEOUT, 6L);        // 总超时30秒

    // curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 6L); // 连接超时10秒
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 20L); // 连接超时10秒

    // curl_easy_setopt(curl, CURLOPT_TIMEOUT, 12L);       // 总超时30秒
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 22L); // 总超时30秒
    curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "http");
    struct curl_slist *headers = NULL;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

    t_long = http_read_two_jpeg();
    printf("gc长度: %d\n", t_long);
    if (t_long == 0)
      my_gc_list_read.bit = 0;
    data =
        (unsigned char *)malloc(sizeof(unsigned char) * (len + t_long + 1200));

    printf("原始长度: %ld\n", len);

    page_system_t(data, (unsigned char *)str);
    //
    //  send_com(fd, "@E,HTTP_START\n");
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, (char *)data);

    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION,
                     WriteCallback); // 设置回调函数处理返回数据

    //
    my_sys_file.http_ok = 0;
    my_sys_file.jpg_rd_error_on = 0;
    res = curl_easy_perform(curl);
    // 如果地址没有 清一下
    if (str2_encode != NULL) {
      free(str2_encode);
    }

    if (res != CURLE_OK) {
      char stderr[200];
      //  fprintf(   stderr, "curl_easy_perform__failed:
      //  %s\n",curl_easy_strerror(res));
      sprintf(stderr, "$R,curl_failed: %s\n", curl_easy_strerror(res));
      send_com(fd, (char *)stderr);
      printf("curl 失败\n");
      // my_sys_file.http_error = 1;
      i = 1;
    } else {
      printf("curl 成功\n");
      // my_sys_file.http_ok = 1;
      printf("\nCURL_END:%d \n\n", my_sys_file.http_bf_error);

      // my_sys_file.http_ok=0; my_sys_file.jpg_rd_error_on=1;

      if (my_sys_file.http_ok) {
        i = 0;

      } else {

        /* if(my_sys_file.jpg_rd_error_on)
         {

          //保存出错文件
          file_sting_save((char *)data);
             my_sys_file.jpg_rd_error_on=0;


         }
*/
        i = 90;
      }
    }
    curl_slist_free_all(headers);
    free(data);
  }
  curl_easy_cleanup(curl);
  // sleep_ms(10);
  return i;
}
uint16_t tmp_up_cnt;
// 这是回调函数，用于存储下载的数据
size_t WriteCallback2(void *contents, size_t size, size_t nmemb, void *userp) {
  size_t realsize = size * nmemb;
  // 这里可以根据需要处理数据，例如保存到文件或者其他操作

  fseek(file_curl, 0L, SEEK_END); // 将文件指针移动到文件末尾
  // 使用fwrite而不是fputs，因为HTTP响应可能包含二进制数据，fputs期望\0结尾的字符串
  size_t written = fwrite(contents, 1, realsize, file_curl);
  if (written != realsize) {
    printf("警告：写入文件的数据量(%zu)小于期望(%zu)\n", written, realsize);
  }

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
//http://test.sutongiot.com:17105/api/park/shaoxie?code=ai&ver=23&sensorNo=A5000001
  // uint8_t i = 0;

  CURL *curl;
  //   CURLcode res;

  char tmp_buff[100];
  printf("http开始下载\n");
  curl = curl_easy_init();
  if (curl) {

    /*
      strpy(tmp_buff,"/tmp/mnt/sdcard/");
      strat(tmp_buff,code);
      strat(tmp_buff,"_");
      strat(tmp_buff,ver);
      strat(tmp_buff,"");
*/
    strcpy(tmp_buff, url_t);
    strcat(tmp_buff, "code=");
    strcat(tmp_buff, code);
    strcat(tmp_buff, "&ver=");
    strcat(tmp_buff, ver);
    strcat(tmp_buff, "&sensorNo=");
    //my_sys_file.my_id
    strcat(tmp_buff, my_sys_file.my_id);

    printf("http:%s\n", tmp_buff);
    send_com(fd, tmp_buff);

    del_file("/tmp/tf/update.txt");
    file_curl = fopen("/tmp/tf/update.txt",
                      "arw+"); // 打开文件（"filename"为要打开的文件名）

    if (file_curl == NULL) {
      printf("无法打开update.txt文件\n");
      return 1;
    }

    curl_cnt = 0;
    tmp_up_cnt = 0;
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "GET");
    // curl_easy_setopt(curl, CURLOPT_URL,
    // "http://test.sutongiot.com:17102/api/park/shaoxie?code=main&ver=01");
    curl_easy_setopt(curl, CURLOPT_URL, tmp_buff);
    //------------------------------------------------------
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "http");
    // struct curl_slist *headers = NULL;
    //   curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback2);
    curl_easy_perform(curl);
  }
  curl_easy_cleanup(curl);

  printf("http下载成功:%d\n", curl_cnt);

  fclose(file_curl); // 关闭文件

  return curl_cnt;
}
#endif

/**
 * @description:
 * @event:
 * @return {*}
 */
int read_file_txt_base64(void) {

  FILE *file; // 定义文件指针变量
  char *buffer;
  uint32_t len_start = 0, len_end = 0;
  uint32_t length = 0, i = 0, j = 0;
  uint8_t file_ok = 0;
  char buff[101];
  char a[10];
  long long fileSize = 0;
  
  // 打开文件
  file = fopen("/tmp/tf/update.txt",
               "rb"); // 使用二进制模式打开文件
  if (file == NULL) {
    printf("无法打开:update.txt文件\n");
    return 1;
  }
  
  // 获取文件大小
  fseek(file, 0, SEEK_END);
  fileSize = ftell(file);
  fseek(file, 0, SEEK_SET);
  
  if (fileSize <= 0) {
    printf("错误：文件大小为0或获取失败，fileSize=%lld\n", fileSize);
    fclose(file);
    return 1;
  }
  
  // 限制最大文件大小为50MB，防止内存溢出
  if (fileSize > 50 * 1024 * 1024) {
    printf("错误：文件太大（%lld字节），超过50MB限制\n", fileSize);
    fclose(file);
    return 1;
  }
  
  length = (uint32_t)fileSize;
  printf("文件大小：%lld 字节（%.2f MB）\n", fileSize, fileSize / (1024.0 * 1024.0));
  
  // 分配内存用于存储文件内容（根据实际文件大小）
  buffer = malloc(length + 1);  // +1 用于安全
  if (buffer == NULL) {
    fclose(file);
    perror("Error allocating memory");
    return EXIT_FAILURE;
  }

  size_t bytesRead = fread(buffer, 1, length, file);
  if (bytesRead != length) {
    printf("警告：文件读取不完整，预期%u字节，实际读取%zu字节\n", length, bytesRead);
  }
  buffer[bytesRead] = '\0';  // 添加字符串结束符，确保安全
  //{"msg":"成功","code":200,"err":0,"data":{"file64":"

  for (i = 0; i < 100; i++) {
    buff[i] = buffer[i];
  }
  buff[i] = 0;
  printf("st:%s\n", buff);

  for (i = 0; i < 100 - 5; i++) {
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

  // 检查是否找到了起始位置
  if (file_ok != 2 || len_start == 0) {
    printf("错误：未找到base64字符串起始位置，file_ok=%d, len_start=%u\n", file_ok, len_start);
    free(buffer);
    fclose(file);
    return 1;
  }
  //-------------------------------------------------
  // 从len_start之后开始查找结束引号，确保找到base64字符串的正确结束位置
  // 注意：使用bytesRead而不是length，因为实际读取的字节数可能小于文件大小
  // 改进的查找逻辑：验证找到的引号后面是否是"size"字段
  // JSON格式: "file64": "XXX..." "size": 2260539
  // 这样可以避免找到错误的引号（因为base64字符串后面紧跟着"size"字段）
  for (i = len_start; i < bytesRead; i++) {
    if (buffer[i] == '"' && file_ok == 2) {
      // 验证这个引号后面是否是"size"字段
      uint32_t check_pos = i + 1;
      
      // 跳过空白字符、换行符、制表符、逗号等
      while (check_pos < bytesRead && check_pos < i + 100 && 
             (buffer[check_pos] == ' ' || buffer[check_pos] == '\t' || 
              buffer[check_pos] == '\n' || buffer[check_pos] == '\r' || 
              buffer[check_pos] == ',' || buffer[check_pos] == '\0')) {
        check_pos++;
      }
      
      // 检查是否是"size"字段（格式：\"size\" 或 "size"）
      if (check_pos + 5 < bytesRead) {
        if ((buffer[check_pos] == '"' || buffer[check_pos] == '\'') &&
            (buffer[check_pos+1] == 's' || buffer[check_pos+1] == 'S') &&
            buffer[check_pos+2] == 'i' && buffer[check_pos+3] == 'z' && 
            buffer[check_pos+4] == 'e' && buffer[check_pos+5] == '"') {
          // 找到了正确的结束引号（后面跟着"size"字段）
          len_end = i - 1;
          i = check_pos;  // 更新i到size字段位置，便于后续读取size值
          file_ok = 3;
          printf("找到正确的base64结束引号位置: %u (验证：后面是size字段在%u)\n", 
                 len_end + 1, check_pos);
          break;
        }
      }
      
      // 如果没找到size字段，继续查找下一个引号
      // 注意：这会跳过base64字符串中可能包含的引号字符（虽然base64不应该包含引号）
    }
  }

  // 检查是否找到了结束位置
  if (file_ok != 3 || len_end == 0 || len_end <= len_start) {
    printf("错误：未找到base64字符串结束位置，file_ok=%d, len_start=%u, len_end=%u\n", 
           file_ok, len_start, len_end);
    free(buffer);
    fclose(file);
    return 1;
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

  // 先找到size字段的位置，打印原始内容
  uint32_t size_field_pos = i;
  for (; i < bytesRead; i++) {
    if (buffer[i] == 's' && buffer[i + 1] == 'i' && buffer[i + 2] == 'z' &&
        buffer[i + 3] == 'e' && buffer[i + 4] == '"') {
      size_field_pos = i;
      
      // 打印size字段周围的原始内容（前后各50个字符）
      printf("\n========== size字段原始内容（位置%d） ==========\n", size_field_pos);
      
      // 打印前50个字符（从size字段往前）
      uint32_t print_start = (size_field_pos > 50) ? size_field_pos - 50 : 0;
      uint32_t print_end = (size_field_pos + 100 < bytesRead) ? size_field_pos + 100 : bytesRead;
      
      printf("前50个字符到后100个字符的原始内容（十六进制）:\n");
      for (uint32_t k = print_start; k < print_end && k < bytesRead; k++) {
        if (buffer[k] >= 32 && buffer[k] <= 126) {
          printf("%c", buffer[k]);
        } else if (buffer[k] == '\n') {
          printf("\\n");
        } else if (buffer[k] == '\r') {
          printf("\\r");
        } else if (buffer[k] == '\t') {
          printf("\\t");
        } else {
          printf("\\x%02x", (unsigned char)buffer[k]);
        }
      }
      printf("\n");
      
      // 打印原始字节（十六进制格式）- 限制打印数量，避免缓冲区溢出
      printf("原始字节（十六进制，位置%d-%d）: [前100字节]\n", print_start, print_end - 1);
      uint32_t print_limit = 100; // 限制只打印前100字节
      for (uint32_t k = print_start; k < print_start + print_limit && k < print_end && k < bytesRead; k++) {
        printf("%02x ", (unsigned char)buffer[k]);
        if ((k - print_start + 1) % 32 == 0) {
          printf("\n");
        }
      }
      printf("\n");
      
      // 打印size字段的完整内容（从"size"到数字结束）
      printf("size字段完整片段:\n");
      for (uint32_t k = size_field_pos; k < size_field_pos + 50 && k < bytesRead; k++) {
        if (buffer[k] >= 32 && buffer[k] <= 126) {
          printf("%c", buffer[k]);
        } else if (buffer[k] == '\n') {
          printf("\\n");
        } else if (buffer[k] == '\r') {
          printf("\\r");
        } else if (buffer[k] == '\t') {
          printf("\\t");
        } else {
          printf("\\x%02x", (unsigned char)buffer[k]);
        }
        // 如果遇到}或换行，停止打印
        if (buffer[k] == '}' || buffer[k] == '\n') {
          break;
        }
      }
      printf("\n");
      printf("===============================================\n\n");
      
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
  for (; i < bytesRead; i++) {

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
  
  // 打印读取到的size值
  printf("读取到的size值: %u (原始字符串: \"%s\")\n", t_len, a);

  // 先使用size字段来估算base64字符串的长度
  // base64编码后的长度 = 原始长度 * 4 / 3（向上取整）
  // 如果t_len有效，可以用来验证和修正len_end
  uint32_t estimated_base64_len = 0;
  if (t_len > 0) {
    // 计算预期base64长度（原始长度 * 4 / 3，向上取整）
    estimated_base64_len = ((uint64_t)t_len * 4 + 2) / 3;
    printf("根据size字段估算的base64长度: %u (原始长度=%u)\n", estimated_base64_len, t_len);
  }

  uint32_t base64_len = len_end - len_start + 1;
  printf("总:%s,%d,%d,%d,%d,%d\n", a, t_len, bytesRead, len_start, len_end,
         base64_len);
  
  // 如果计算出的base64_len远大于估算值（超过1.5倍），说明可能找到了错误的结束位置
  // 在这种情况下，使用估算值来重新查找结束位置
  // Postman显示实际数据只有2.87MB，如果计算的base64长度过大，说明查找逻辑有问题
  if (estimated_base64_len > 0 && (base64_len > estimated_base64_len * 1.5 || base64_len < estimated_base64_len * 0.5)) {
    printf("警告：计算的base64长度(%u)远大于估算值(%u)，可能找到了错误的结束位置\n", 
           base64_len, estimated_base64_len);
    printf("使用估算值重新查找结束位置...\n");
    
    // 使用估算长度重新计算结束位置
    len_end = len_start + estimated_base64_len - 1;
    // 确保不超过文件大小
    if (len_end >= bytesRead) {
      len_end = bytesRead - 1;
    }
    base64_len = len_end - len_start + 1;
    printf("修正后的base64长度: %u (len_start=%u, len_end=%u)\n", base64_len, len_start, len_end);
    
    // 验证修正后的位置：从估算的结束位置前后各查找100个字符，找到最接近的引号
    uint32_t best_quote_pos = 0;
    uint32_t best_diff = UINT32_MAX;
    
    // 在估算位置前后各查找100个字符，找到最接近的引号
    for (i = len_end - 100; i <= len_end + 100 && i < bytesRead; i++) {
      if (i >= len_start && buffer[i] == '"') {
        uint32_t diff = (i > len_end) ? (i - len_end) : (len_end - i);
        if (diff < best_diff) {
          best_diff = diff;
          best_quote_pos = i;
        }
      }
    }
    
    if (best_quote_pos > 0) {
      printf("在位置%u找到最接近的结束引号（与估算位置相差%d）\n", best_quote_pos, best_diff);
      len_end = best_quote_pos - 1;
      base64_len = len_end - len_start + 1;
      printf("最终修正的base64长度: %u\n", base64_len);
    } else {
      printf("警告：在估算位置附近未找到引号，使用估算长度\n");
      // 直接使用估算长度（这是最可靠的方法）
      // len_end已经在上面设置过了，使用估算值
      printf("使用估算的base64长度: %u (基于size字段=%u)\n", estimated_base64_len, t_len);
      // len_end 和 base64_len 已经在上面设置过了，这里不需要再修改
      
      // 验证：向后查找引号，看看是否在合理范围内
      uint32_t found_quote_after = 0;
      for (i = len_end + 1; i < len_end + 1000 && i < bytesRead; i++) {
        if (buffer[i] == '"') {
          found_quote_after = i;
          printf("在位置%u找到引号（估算位置之后%u字节）\n", i, i - len_end);
          // 如果引号距离估算位置太远（>100字节），可能估算不准确
          if (i - len_end > 100) {
            printf("警告：引号距离估算位置较远，可能估算不准确，但继续使用估算长度\n");
          }
          break;
        }
      }
      
      if (found_quote_after == 0) {
        printf("警告：在估算位置之后1000字节内未找到引号，但继续使用估算长度\n");
      }
    }
  }

  // 验证参数有效性，防止Bus error
  if (base64_len == 0 || base64_len > bytesRead) {
    printf("错误：base64长度无效，len_start=%u, len_end=%u, base64_len=%u, bytesRead=%zu\n", 
           len_start, len_end, base64_len, bytesRead);
    free(buffer);
    fclose(file);
    return 1;
  }

  if (len_start >= bytesRead || len_end >= bytesRead || len_start > len_end) {
    printf("错误：索引超出文件范围，len_start=%u, len_end=%u, bytesRead=%zu\n", 
           len_start, len_end, bytesRead);
    free(buffer);
    fclose(file);
    return 1;
  }

  fclose(file);

  // 清理base64字符串：移除换行符、空格等无效字符
  // 这很重要，因为JSON中的base64字符串可能包含格式化字符
  // 优化：在原buffer上直接清理，避免分配额外内存
  uint32_t clean_len = 0;
  for (uint32_t k = 0; k < base64_len; k++) {
    char c = buffer[len_start + k];
    // 只保留有效的base64字符：A-Z, a-z, 0-9, +, /, =
    if ((c >= 'A' && c <= 'Z') || 
        (c >= 'a' && c <= 'z') || 
        (c >= '0' && c <= '9') || 
        c == '+' || c == '/' || c == '=') {
      // 直接在原buffer上移动，覆盖无效字符
      buffer[len_start + clean_len++] = c;
    }
    // 跳过换行符、空格、制表符等
  }
  buffer[len_start + clean_len] = '\0';
  
  printf("清理base64字符串: 原始长度=%u, 清理后长度=%u\n", base64_len, clean_len);
  
  // 在原buffer上直接清理，避免分配额外内存
  // 清理后的base64字符串现在在 buffer[len_start] 到 buffer[len_start + clean_len]


  // 33 34 35 
          
  // 记录解码开始时间
  struct timeval start, end;
  double elapsed_time;
  gettimeofday(&start, NULL);
  
  char *buffer2;
  buffer2 = (char *)base64_decode(&buffer[len_start], clean_len);
  
  // 记录解码结束时间并计算耗时
  gettimeofday(&end, NULL);
  elapsed_time = (end.tv_sec - start.tv_sec) * 1000.0; // 秒转毫秒
  elapsed_time += (end.tv_usec - start.tv_usec) / 1000.0; // 微秒转毫秒
  printf("解码耗时: %.2f 毫秒\n", elapsed_time);
  
 // char time_msg[100];
  //sprintf(time_msg, "$time=%.2f\n", elapsed_time);
  //send_com(fd, time_msg);
   
  // 立即释放原始buffer（约20MB），释放内存，避免OOM
  // 此时buffer2已经包含了解码后的数据，不再需要原始buffer
  free(buffer);
  buffer = NULL;
  
  if (buffer2 == NULL) {
    printf("Base64解码失败\n");
    return 1;
  }
  printf("Base64解码成功\n");
  // 保存解码后的实际长度（base64_decode会设置全局变量all_len）
  uint32_t decoded_len = all_len;
  
  // 验证解码后的长度是否合理
  // base64编码后的长度应该是原始长度的约4/3倍
  // 所以解码后的长度应该小于base64_len
  // 如果解码长度与预期长度差异超过20%，可能有问题
  uint32_t len_diff = (decoded_len > t_len) ? (decoded_len - t_len) : (t_len - decoded_len);
  double diff_percent = (t_len > 0) ? (100.0 * len_diff / t_len) : 0;
  
  printf("长度检查: base64_len=%u, decoded_len=%u, t_len=%u, 差异=%.2f%%\n", 
         base64_len, decoded_len, t_len, diff_percent);
  
  if (decoded_len == 0) {
    printf("错误：解码后的长度为0\n");
    free(buffer2);
    return 1;
  }
  
  // 清理base64字符串后，解码长度应该更接近预期长度
  // 如果解码长度与预期长度差异仍然很大（超过50%），说明可能还有其他问题
  // 但如果解码长度比预期大很多，可能是预期长度不准确，优先使用解码长度
  if (t_len > 0) {
    if (diff_percent > 50.0 && decoded_len > t_len) {
      // 解码长度比预期大很多，可能是预期长度不准确或base64字符串被重复了
      // 在这种情况下，如果解码长度合理（小于base64_len），使用解码长度
      printf("警告：解码长度(%u)远大于预期长度(%u)，差异%.2f%%\n", 
             decoded_len, t_len, diff_percent);
      printf("使用实际解码长度：%u（如果ZIP文件损坏，可能是base64字符串有问题）\n", decoded_len);
      // 保持使用 decoded_len = all_len
    } else if (diff_percent > 10.0 && decoded_len < t_len) {
      // 解码长度比预期小，使用预期长度可能导致截断
      printf("警告：解码长度(%u)小于预期长度(%u)，差异%.2f%%\n", 
             decoded_len, t_len, diff_percent);
      // 使用实际解码长度，不要截断
      printf("使用实际解码长度：%u\n", decoded_len);
    } else if (diff_percent > 10.0) {
      // 差异在合理范围内（解码长度略大），使用预期长度
      printf("警告：解码长度(%u)与预期长度(%u)差异%.2f%%，使用预期长度\n", 
             decoded_len, t_len, diff_percent);
      if (t_len <= all_len) {
        decoded_len = t_len;
        printf("使用JSON中的预期长度：%u\n", decoded_len);
      } else {
        printf("警告：预期长度超过实际解码长度，使用实际长度\n");
      }
    }
  }

  del_file("/tmp/tf/update.zip");

  file = fopen("/tmp/tf/update.zip",
               "wb"); // 使用二进制模式写入
  if (file == NULL) {
    printf("无法打开:update.zip文件\n");
    free(buffer2);
    return 1;
  }
  printf("逐字节地复制内容，长度：%u\n", decoded_len);
  
  // 使用fwrite一次性写入，比逐字节写入更高效
  size_t written = fwrite(buffer2, 1, decoded_len, file);
  if (written != decoded_len) {
    printf("警告：写入不完整，预期%u字节，实际写入%zu字节\n", decoded_len, written);
  }

  fclose(file);
  printf("解码后的长度: JSON预期=%u, 实际解码=%ld, 写入=%zu\n", t_len, all_len, written);

  free(buffer2);

  return 0;
}

/*
发送一张图片
   #########发送时间多张图片优先,再识别车牌  车牌进行 一
一对比,有两个以上才算不一样
*/

int http_send_one_jpeg(char *str) {

  unsigned char *str_encode;

  unsigned char *str_decode;
  int i = 99;

  str_encode = file_read(str);
  if (str_encode == NULL || all_len == 0) {
    if (str_encode != NULL) {
      free(str_encode);
    }
    i = 90;
    // Failed to open file
    printf("文件不存在或为空:%d\n", i);
    return i;
  }

  printf("准备的图片:%s\n", str);

  str_decode = base64_encode((char *)str_encode, all_len);
  free(str_encode);
  if (str_decode == NULL) {
    printf("Base64编码失败\n");
    return 1;
  }
  
  i = C_CURL((char *)str_decode);
  free(str_decode);

  return i;
}

//
/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}
 */
int http_read_two_jpeg(void) {
  char str[20];
  unsigned char *str_encode;

  if (my_gc_list_read.branchNo == 1) {

#if YP_MUN == 1

    if (my_sys_file.parking[0] == 0)
      strcpy(str, "/tmp/tf/gc1.jpg");
    else
      strcpy(str, "/tmp/tf/gc3.jpg");
#else
    strcpy(str, "/tmp/tf/gc1.jpg");
#endif

  } else if (my_gc_list_read.branchNo == 2) {

#if YP_MUN == 1

    if (my_sys_file.parking[0] == 0)

      strcpy(str, "/tmp/tf/gc2.jpg");
    else
      strcpy(str, "/tmp/tf/gc4.jpg");

#else
    strcpy(str, "/tmp/tf/gc2.jpg");
#endif
  }
  if (my_gc_list_read.branchNo && my_gc_list_read.bit == 1) {
    str_encode = (unsigned char *)file_read(str);
    if (all_len) {

      printf("准备gc:%s\n", str);
      // unsigned char *str2_encode;

      str2_encode = base64_encode((char *)str_encode, all_len);

      free(str_encode);
      // i = C_CURL((char *)str_decode);
      return strlen((const char *)str2_encode);
    }
  }
  return 0;
}

// cp 1.jpg /tmp/snap-0-2880x1620-chn4.jpg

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

/*
int http_test(void)
{
    int sockfd;
    struct sockaddr_in server_addr;
    struct hostent *server;

    // 创建套接字
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("Error opening socket");
        return 1;
    }

    // 设置服务器地址 getnameinfo
    server = gethostbyname("101.91.215.16");
    if (server == NULL)
    {
        perror("Error resolving hostname");
        return 2;
    }

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(17001);
    server_addr.sin_addr = *((struct in_addr *)server->h_addr);

    // 连接服务器
    if (connect(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) <
0)
    {
        perror("Error connecting to server");
        return 3;
    }

    timer_r();
    printf("网络正常\n");

    // 关闭套接字
    close(sockfd);

    return 0;
}
*/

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
    printf("%s: %s\n", addr->ifa_name, ip_str);

    if (strlen(addr->ifa_name) > 3) {
      timer_r();

      printf("%02x  %02x  %02x  %02x \n", addr->ifa_name[0], addr->ifa_name[1],
             addr->ifa_name[2], addr->ifa_name[3]);

      /*

                  if (addr->ifa_name[3] == 0x30 && sn == 0)
                  {
                      printf("%s: %s\n", addr->ifa_name, ip_str);
                      i = 1;
                      break;
                  }

                  else if (addr->ifa_name[3] == 0x31 && sn == 1)
                  {
                      printf("%s: %s\n", addr->ifa_name, ip_str);
                      i = 2;
                      break;
                  }
              }
      */
      if (addr->ifa_name[3] == 0x30 && sn == 0) {
        printf("%s: %s\n", addr->ifa_name, ip_str);
        i = 1;
        break;
      }

      else if (addr->ifa_name[3] == 0x30 && sn == 1) {
        printf("%s: %s\n", addr->ifa_name, ip_str);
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
      timer_r();
      printf("USB ip set \n");
      // 为USB 4G设置本机IP
      // system("ifconfig eth1 192.168.88.98");
      // system("route add default gw 192.168.88.1");
      // system("ifconfig eth1 192.168.55.98");
      // system("route add default gw 192.168.55.1");
      // udhcpc -i eth1
      system("udhcpc -i eth0");
      // sleep(1); // 延迟1秒
      // send_com(fd, "@4G_ip\n");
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

  //  char *filename = "/tmp/jp.log"; // 要查询的文件名
  //   char *filename = "/tmp/snap.yuv"; // 要查询的文件名
  char *filename = str; // 要查询的文件名
  if (stat(filename, &file_info) ==
      -1) { // 调用stat函数获取文件信息
            // perror("snap.yuv 没有找到-Error"); //
            // 如果发生错误则输出错误消息并退出程序
    return false;
  }
  // 有内容处理 3,112,960 3110400
  // if (file_info.st_size>3000000)
  if (file_info.st_size) {
    // timer_r();
    printf("%s 的大小为 %ld bytes\n", filename, file_info.st_size); //
    // 打印文件大小（字节）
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

system("ifconfig eth1 192.168.88.98");
            system("route add default gw 192.168.88.1");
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
        system(buffer);
        // system("ifconfig eth0 192.168.0.170");

        // system("route add default gw 192.168.0.1");
        strcpy(buffer, "route add default gw ");
        strcat(buffer, (char *)my_sys_file.my_wg);
        system(buffer);

        printf("设置网口");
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

          printf("%s", buffer);

          char *result = strstr(buffer, "1");
          if (result != NULL) {

            pclose(fp);
            return 77;
          }
        }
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
               system(buffer);
               // system("ifconfig eth0 192.168.0.170");

               // system("route add default gw 192.168.0.1");
               strcpy(buffer, "route add default gw ");
               strcat(buffer, (char *)my_sys_file.my_wg);
               system(buffer);
            */
            sprintf(buffer, "ifconfig eth0 %s && route add default gw  %s",
                    (char *)my_sys_file.my_ip, (char *)my_sys_file.my_wg);
            system(buffer);
            //  system("ifconfig eth1");

            // printf("发送:%s\n",buffer);
            printf("设置USB网口:%s", buffer);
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

        //   i = strlen((char *)buffer);

        char *result = strstr(buffer, "ttyUSB");
        
        if (result != NULL) {
          //  my_usb_acm=1;
            pclose(fp); 
            return 0;
        }
        else {
   
          char   *result = strstr(buffer, "ttyACM");
          if (result != NULL) 
          {
         //   my_usb_acm=2;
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
  int j = sn, i, len;
  // int num = 0;

  len = strlen(str);
  //  printf("指针长度:%d", i);
  for (i = 0; i < strlen(out); i++)
    out[i] = 0;

  for (i = 0; i < len; i++) {
    if (str[j] != 0x0a) {
      out[i] = str[j];

    } else // if (str[j] ==0x0a)
      break;
    j++;
  }
  // out[i + 1] = 0;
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
  strcpy(p, buf); // 将buf复制到P中
  strcat(
      p,
      buf); // 把buf所指字符串添加到p结尾处(覆盖p结尾处的'\0')并添加'\0'。返回指向p的指针。

  if (strstr(p, sub) ==
      NULL) { // 在字符串p中查找第一次出现字符串sub的位置，不包含终止符 '\0'。
    return 0;
  } else {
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

  printf("333 write_parameter_file:\n");

  //// LIST_VIP LIST_ORDINARY"
  /* sprintf(txtbuff,
   "PLATE_ID1=%s\nPLATE_ID2=%s\nPLATE_ID3=%s\nPLATE_COLOR1=%d\nPLATE_COLOR2=%d\nPLATE_COLOR3=%d\nADD_JPG=%d\nJPG_MUN=%d\nHTTP_OK=%d\nHTTP_ERROR=%d\nHTTP_SEND=%d\nHTTP_BF=%d\nVI_OR_MUN=%d\nLIST_VIP=%d\nLIST_ORDINARY=%d\n",
           my_sys_file.plate_id[0], my_sys_file.plate_id[1],
   my_sys_file.plate_id[2], my_sys_file.plate_color[0],
   my_sys_file.plate_color[1], my_sys_file.plate_color[2], my_sys_file.add_jpg,
   my_sys_file.xt_cnt, my_sys_file.http_ok, my_sys_file.http_error,
   my_sys_file.http_send, my_sys_file.http_bf_error,
   my_sys_file.vip_ordinary_mun, my_sys_file.vip_cnt, my_sys_file.ordinary_cnt

   );*/

  sprintf(txtbuff, "ADD_JPG=%d\n", my_sys_file.jpg_error

  );

  fwrite(txtbuff, 1, strlen(txtbuff), file);

  fclose(file); // 关闭文件
  return 0;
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
HTTP-PORT=18010



4e 45 54 3d 34 47 a
49 44 45 4e 54 49 49 46 59 3d 31 a
4a 50 47 5f 53 45 4e 44 3d 31 a
56 49 44 45 4f 3d 30 a



*/

/**
 * @description:
 * @event:
 * @param {__sys_file_r} *tmp_sys_tile
 * @param {char} *str
 * @return {*}
 */
int read_sys_file(struct __sys_file_r *tmp_sys_tile, char *str)

{
  FILE *file;       // 定义文件指针变量
  char buffer[350]; // 存放从文件中读取到的内容的字符串数组
  int i;

  file = fopen(str, "r"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开read_sys_file文件\n");
    return -1;
  } else {
    while (fgets(buffer, sizeof(buffer), file)) {

      // printStringInHex(buffer);
      //   printf("%02x ", buffer); // 输出每行内容
      char delimiter[] = "\r";

      // 使用strtok()分割字符串
      char *token = strtok(buffer, delimiter);

      while (token != NULL) {
        // continue

        i = find(token, "NET=");
        if (i) {
          tmp_sys_tile->net = string_read_number(i, token);
          token = strtok(NULL, delimiter);
          continue;
        }
        i = find(token, "IDENTIIFY=");
        if (i) {
          tmp_sys_tile->identify = string_read_number(i, token);

          //  printf("%s,%d,%d\n", token, i, my_sys_file.identify);
          token = strtok(NULL, delimiter);
          continue;
        }

#if 1

        i = find(token, "JPG_SEND=");
        if (i) {
          tmp_sys_tile->jpg_send = string_read_number(i, token);

          //  printf("%s,%d,%d\n", token, i, my_sys_file.jpg_send);
          token = strtok(NULL, delimiter);
          continue;
        }

        i = find(token, "VIDEO=");
        if (i) {
          tmp_sys_tile->video = string_read_number(i, token);

          // printf("%s,%d,%d\n", token, i, my_sys_file.video);
          token = strtok(NULL, delimiter);
          continue;
        } // string_read_str

        i = find(token, "MY-IP=");
        if (i) {
          string_read_str(i, token, (char *)tmp_sys_tile->my_ip);

          // printf("my_ip:%s\n", tmp_sys_tile->my_ip);
          token = strtok(NULL, delimiter);
          continue;
        }

        i = find(token, "MY-WG=");
        if (i) {
          string_read_str(i, token, (char *)tmp_sys_tile->my_wg);

          //  printf("my_wg:%s\n", tmp_sys_tile->my_wg);
          token = strtok(NULL, delimiter);
          continue;
        }

        i = find(token, "HTTP-IP=");
        if (i) {
          string_read_str(i, token, (char *)tmp_sys_tile->http_ip);
          // printf("http_ip:%s\n", tmp_sys_tile->http_ip);
          token = strtok(NULL, delimiter);
          continue;
        }

        i = find(token, "HTTP-PORT=");
        if (i) {
          string_read_str(i, token, (char *)tmp_sys_tile->http_port);
          //  printf("http_port:%s\n", tmp_sys_tile->http_port);
          token = strtok(NULL, delimiter);
          continue;
        }

        i = find(token, "ID=");
        if (i) {

          string_read_str(i, token, (char *)tmp_sys_tile->my_id);
          printf("ID:%s\n", tmp_sys_tile->my_id);
          token = strtok(NULL, delimiter);
          continue;
        }

        //

        i = find(token, "PLATE_ID1=");
        if (i) {
          string_read_str(i, token, (char *)tmp_sys_tile->plate_id[0]);
          /*  printf("plate_id1:");
            for (j = 0; j < strlen(tmp_sys_tile->plate_id1); j++)
            {
                printf("%02X ", tmp_sys_tile->plate_id1[j]);
            }
            printf("\n");
           */
          // printf("plate_id1:%s\n", tmp_sys_tile->plate_id[0]);
          token = strtok(NULL, delimiter);
          continue;
        }

        i = find(token, "PLATE_ID2=");
        if (i) {
          string_read_str(i, token, (char *)tmp_sys_tile->plate_id[1]);
          /* printf("plate_id2:");
           for (j = 0; j < strlen(tmp_sys_tile->plate_id2); j++)
           {
               printf("%02X ", tmp_sys_tile->plate_id2[j]);
           }
           printf("\n"); */
          // printf("plate_id2:%s\n", tmp_sys_tile->plate_id[1]);
          token = strtok(NULL, delimiter);
          continue;
        } //

        i = find(token, "PLATE_ID3=");
        if (i) {
          string_read_str(i, token, (char *)tmp_sys_tile->plate_id[2]);

          //  printf("PLATE_ID3:%s\n", tmp_sys_tile->plate_id[2]);
          token = strtok(NULL, delimiter);
          continue;
        } //

        i = find(token, "PLATE_COLOR1=");
        if (i) {
          tmp_sys_tile->plate_color[0] = string_read_number(i, token);

          //  printf("%s\n", token);
          token = strtok(NULL, delimiter);
          continue;
        }

        i = find(token, "PLATE_COLOR2=");
        if (i) {
          tmp_sys_tile->plate_color[1] = string_read_number(i, token);

          // printf("%d\n", my_sys_file.plate_color[1] );
          token = strtok(NULL, delimiter);
          continue;
        }

        i = find(token, "ADD_JPG=");
        if (i) {
          tmp_sys_tile->jpg_error = string_read_number(i, token);
          token = strtok(NULL, delimiter);
          continue;
        }

        i = find(token, "JPG_MUN=");
        if (i) {
          tmp_sys_tile->xt_cnt = string_read_number(i, token);
          token = strtok(NULL, delimiter);
          continue;
        }

        i = find(token, "HTTP_OK=");
        if (i) {
          tmp_sys_tile->http_ok = string_read_number(i, token);
          token = strtok(NULL, delimiter);
          continue;
        }

        i = find(token, "HTTP_ERROR=");
        if (i) {
          tmp_sys_tile->http_error = string_read_number(i, token);
          token = strtok(NULL, delimiter);
          continue;
        }

        i = find(token, "HTTP_SEND=");
        if (i) {
          tmp_sys_tile->http_send = string_read_number(i, token);
          token = strtok(NULL, delimiter);
          continue;
        }
        // 定时开机时间
        i = find(token, "TIMER_ON=");
        if (i) {
          tmp_sys_tile->timer_on = string_read_number(i, token);

          printf("%s\n", token);
          token = strtok(NULL, delimiter);
          continue;
        }

        // 关机时间
        i = find(token, "TIMER_OFF=");
        if (i) {
          tmp_sys_tile->timer_off = string_read_number(i, token);

          printf("%s\n", token);
          token = strtok(NULL, delimiter);
          continue;
        }

        i = find(token, "HTTP_BF=");
        if (i) {
          tmp_sys_tile->http_bf_error = string_read_number(i, token);

          //  printf("%s\n", token);
          // printf("HTTP_BF=%d\n", tmp_sys_tile->http_bf_error);
          token = strtok(NULL, delimiter);
          continue;
        }

        ////////////////////
        i = find(token, "LIST_ORDINARY=");
        if (i) {
          tmp_sys_tile->ordinary_cnt = string_read_number(i, token);
          token = strtok(NULL, delimiter);
          continue;
        }
        //-----------------------------------

        i = find(token, "ordinary");
        if (i) {
          int j;
          j = token[i++] - 0x30;
          j *= 10;
          j += token[i++] - 0x30;
          i++;
          if (j < LIST_MAX)
            tmp_sys_tile->ordinary_list[j] = string_read_number(i, token);

          // printf("ordinary%02d=%04d\n",j,  tmp_sys_tile->ordinary_list[j] );

          token = strtok(NULL, delimiter);
          continue;
        }

        //
        i = find(token, "LOG_LINE=");
        if (i) {
          printf("LOG_LINE=%s\n", token);

          tmp_sys_tile->log_line = string_read_number(i, token);

          token = strtok(NULL, delimiter);
          continue;
        }
        //----------------------------------

#endif

        token = strtok(NULL, delimiter);
      }
    }

    fclose(file); // 关闭文件
  }

  return 0;
}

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

  if (len2 < 4) {
    if (len1 == len2)
      return 0;

    printf("车牌长度不对1\n");
    return 1;
  } else if (len1 < 4 && len2 > 4) {
    printf("车牌长度不对2:%s,%s,%d,%d\n", str1, str2, len1, len2);
    return 1;
  }

  for (i = 0; i < len1; i++) {
    if (str2[i] == 0)
      break;

    if (str2[i] == str1[i]) {
      j++;
    }
  }

  printf("对比长度,%d,%d\n", i, j);

  if (i - j > 2) {
    printf("车牌长度不对\n");
    return 1;
  }

  return 0;
}

/*
 unsigned char parking[5];     // 停车状态 0及时值, 1为当前转存值,2为
    unsigned char branch[5];      //
0为1路或2路及时值,1为1路当前值,2为1路上次的值,3,为2路当前值,4为2路上次的值
    unsigned int distance[5];     // 距离0为及时送来的,1为当前1路值,2为上次1路值
,
//---------------------------------
plate_id[0] 刚才识别出来的车牌
plate_id[1]为1路上次形成状态的车牌
plate_id[2]为2路上次形成状态的车牌
plate_id[3]为激光同步过来的车牌
//---------------------------------
  1 2 3 4 5 6 7 8
  1
  1 2
  1 2 3
  1 2 3 4
 */

/**
 * @description: 更新停车列表状态
 * @event:
 * @return {*更新停车列表状态}
 */
void list_ting_renew(void) {
  // uint8_t i = 0;
  //  1路
  if (my_sys_file.branch[0] == 1) {

    strcpy((char *)my_sys_file.plate_id[1], (char *)my_sys_file.plate_id[0]);
  }
  // 2路
  else {
    strcpy((char *)my_sys_file.plate_id[2], (char *)my_sys_file.plate_id[0]);
  }
}

/**
 * @description:  读取指定文件内容,并分析车牌
 * @event:  3
 * @param {char} *str
 * @return {*}
 */
int read_boot_file(char *str) {
  FILE *file;      // 定义文件指针变量
  char buffer[50]; // 存放从文件中读取到的内容的字符串数组
                   // int i, j;
                   //  int up = 0;

  file = fopen(str, "r"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开read_boot_file文件\n");
    return result_return;
  } else {
    //

    while (fgets(buffer, sizeof(buffer), file)) {

      send_com(fd, buffer);
    }

    fclose(file); // 关闭文件
  }

  return result_return;
}

/**
 * @description:
 * @event:
 * @return {*}  停车状态进行
 */
int king_heartbeat_status_compare(void) {
  int i, j;
  int up = 0;
  /*
  已经结果后进行分析
   工作状态:上电开机=0, ,心跳=1,有车,无车=2, 3的有gm, 4=升级文件,5-日志,6-状态空
  */

  // 有车或无车上报,最为优先,直接复制是文件 到优先发送例表
  if (my_sys_file.source == 2 || my_sys_file.source == 3) {
    // 预拍不做对比
    if (my_sys_file.yp_on == 0) {
      //------------------
      my_sys_file.plate_state = 1;
      //-----------------
      printf("有无车上报\n");
      // 如果状态是有车时,进行车牌对比
      uint8_t len = strlen((const char *)my_sys_file.plate_id[0]);
      if (len > 4) // 长度大于4表示有车
      {
        printf("ai分析车牌:%s\n", my_sys_file.plate_id[0]);
        printf("上次车牌:%s\n", my_sys_file.plate_id[3]);

        //  AI车牌激光车牌 不一样
        i = my_str_cmp((char *)my_sys_file.plate_id[3],
                       (char *)my_sys_file.plate_id[0]);
        // 1号分路

        printf("有车状态直接发送\n");

        up = 1;
      }
      // 没有分析到车牌,暂时不处理
      else {
        //--------------------------------------------------------------
        if (my_sys_file.Force_processing == 1 ||
            (my_sys_file.parking[0] == 0)) {

          my_sys_file.Force_processing = 0;
          up = 1;
          if (my_sys_file.parking[0] == 0)
            printf("无车直接发送\n");
          else
            printf("无车发送\n");

        } else {
          my_sys_file.Force_processing = 1; //
          up = 0;
          printf("分析不到车牌,不发送\n");
          file_log_save(2); //
        }
        //------------------------------------------
      }

      if (up) {

        // 更新车牌状态
        list_ting_renew();
        printf("图片处理12\n");
        // 更新车位例表
        int t_i = save_list_jpeg(1); //
        if (t_i == EXIT_SUCCESS) {
          printf("图片处理34\n");
          // 普通例表
          // 存内容到tf卡中
          file_save_ordinary_list(0);
          // 下发图片及参数都打包成功,

          printf("图片处理成功\n");
          // send_com(fd, "$R,test=8;\r\n");
          return result_send;
        } else {

          printf("图片处理失败\n");
          return result_error;
        }
      } else {
        printf("图片退出1234\n");
        return result_error; // 直接退出
      }
    } else
    // 过程照片
    {

   
      file_save_gc_list();
      // 下发图片及参数都打包成功,
      save_gc_jpeg();
     // send_com(fd, "$R,save_gc=1\n");

      printf("过程图片处理成功\n");

      return result_gc;
    }
  } // 进出

  //------------------------
  else if (my_sys_file.source == 0) {
    printf("上电上报\n");
    my_sys_file.Force_processing = 0;
    return result_oen_up;
  }

  // 心跳包
  else if (my_sys_file.source == 1) {

    my_sys_file.xt_cnt++;
    my_sys_file.Force_processing = 0;
    printf("**心跳上报**\n");
    // 激光有车时定时抓图(无车成有车(忽略)，跟车)-->启动AI抓图和识别-->识别有车牌&&AI车牌与激光车牌不相似&&与前AI车牌不相似-->优先队列，否则，图片队列
    // 激光无车时定时抓图(有车未识别)-->启动AI抓图和识别-->识别有车牌&&AI车牌与激光车牌不相似&&与前AI车牌不相似-->优先队列，否则，图片队列
    i = 0;
    j = 1;
    // 当前车牌与激光车牌对比
    uint8_t len = strlen((const char *)my_sys_file.plate_id[0]);
    if (len > 4) // 长度大于4表示有车
    { // 0存放 激光实时车牌,基本上是上一次状态 ,3为本次别结果,1或2为1路或2路的
      // 上上次分析结果车牌

      //  AI车牌激光车牌 不一样
      i = my_str_cmp((char *)my_sys_file.plate_id[3],
                     (char *)my_sys_file.plate_id[0]);
      printf("激光停车牌+本次:%s,%s,%d\n", my_sys_file.plate_id[3],
             my_sys_file.plate_id[0], i);
      /*
  // 1号分路
  if (my_sys_file.branch[0] == 1) // 取前一次ai分析结果
  {
    j = my_str_cmp((char *)my_sys_file.plate_id[1],
                   (char *)my_sys_file.plate_id[0]);
  }

  else // 2号分路
  {
    j = my_str_cmp((char *)my_sys_file.plate_id[2],
                   (char *)my_sys_file.plate_id[0]);
  }*/

      //----------------
      // 进入优先列表 当前车牌与上次车牌对比不一样,并与上上次ai结果不一样
      if (i && j) {

        // 更新车牌状态
        list_ting_renew();
        file_log_save(1);
        // 更新车位例表
        int t_i = (save_list_jpeg(1)); //
        file_save_ordinary_list(0);

        if (t_i == EXIT_SUCCESS) {

          printf("图片处理成功\n");
          // 通知单片机状态

          return result_send;
        }

        else {
          printf("图片处理失败\n");
          return result_error;
        }
      } else {

        save_list_jpeg(1);
        // 普通例表
        file_save_ordinary_list(0);
        file_log_save(0);
        my_sys_file.plate_state = 1;
        return result_ordinary;
      }
    } else {
      save_list_jpeg(1);
      // 更新普通车位例表
      file_save_ordinary_list(0);
      file_log_save(0);
      my_sys_file.plate_state = 1;
      return result_ordinary;
    }
  } // 心跳

  return result_return;
}

/**
 * @description:  读取指定文件内容,并分析车牌
 * @event:  3
 * @param {char} *str
 * @return {*}
 */
int read_result_file(char *str) {
  FILE *file;       // 定义文件指针变量
  char buffer[100]; // 存放从文件中读取到的内容的字符串数组
  int i;
  // int up = 0;
  uint16_t x1, y1, x2, y2, z;

  {

    file = fopen(str, "r"); // 打开文件（"filename"为要打开的文件名）
    if (file == NULL) {
      printf("无法打开文件-read_result_file\n");
      return result_return; // 0
    } else {
      send_com(fd, "$R,AI=1\n");

      while (fgets(buffer, sizeof(buffer), file)) {

        printf("读取内容:%s\n", buffer);

        char tmp[70];

        // 鑻廐NX021,2,382-498-606-672,0
        // sprintf(tmp, "$R,PLATE=%s\n", buffer);
        // strcpy(my_com_buff[com_plate_ok].buff, tmp);

        /*
          up_com_plate=1,
      up_com_9p_list=2,
      up_com_4g,
      up_com_xt,//心跳
      up_com_in, //进出
        */
        if (my_sys_file.yp_on == 0) {
          sprintf(tmp, "$R,PLATE=%s;", buffer);
          strcpy((char *)sys_send_com_list[up_com_plate].buff, tmp);
          for (i = 0; i < 198; i++) {
            if (sys_send_com_list[up_com_plate].buff[i] == 0x0a ||
                sys_send_com_list[up_com_plate].buff[i] == 0x0d) {

              sys_send_com_list[up_com_plate].buff[i] = ';';
              sys_send_com_list[up_com_plate].buff[i + 1] = 0;
            }
          }
        }

        char delimiter[] = ",";
        // 使用strtok()分割字符串
        char *token = strtok(buffer, delimiter);

        memset(my_sys_file.plate_id[0], 0, sizeof(my_sys_file.plate_id[0]));

        strcpy((char *)my_sys_file.plate_id[0], token);

        // 车牌号,颜色,坐标,与上次对比状态 是

        token = strtok(NULL, delimiter);
        my_sys_file.plate_color[0] = string_read_number(0, token);

        token = strtok(NULL, delimiter);
        // 车牌座标  plate_license
        strcpy((char *)my_sys_file.plate_license[0], token);

        token = strtok(NULL, delimiter);
        my_sys_file.plate_send = string_read_number(0, token);
        // sprintf(tmp, "$R,plate_license=%s\n", (char
        // *)my_sys_file.plate_license[0]); send_com(fd, tmp);
        //////拆分坐标  $R,plate_license=1010-636-1176-780
        int log = strlen((char *)my_sys_file.plate_license[0]);

        if (log > 5) {

          char str_buff[20];
          strcpy(str_buff, (char *)my_sys_file.plate_license[0]);
          //    printf("%d,%s,read_result_file:555555555555555555\n",log,my_sys_file.plate_license[0]);

          char delimiter2[] = "-";
          // 使用strtok()分割字符串
          char *token = strtok((char *)str_buff, delimiter2);
          x1 = atoi((char *)token);
          token = strtok(NULL, delimiter2);
          y1 = atoi((char *)token);

          token = strtok(NULL, delimiter2);
          x2 = atoi((char *)token);
          token = strtok(NULL, delimiter2);
          y2 = atoi((char *)token);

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

            width2 += sqrt((x2 - x1) * (x2 - x1) +
                           (y2 - y1) * (y2 - y1)); // 对角线宽度
          }

          if (my_sys_file.timer_on == 121)
            my_sys_file.timer_on = 90;
          // 如果车牌小了,不存车牌
          if (width < my_sys_file.timer_on) {
            // if (my_sys_file.yp_on == 0)
            {
              //$R,PLATE=娴橝376BQ,2,610-588-772-738,0
              // 浙AD30937,3,328-562-436-612,0

              strcpy((char *)my_sys_file.plate_id[0], "0");

              sprintf(tmp, "$R,PLATE=0,%d,%s,0;", (my_sys_file.plate_color[0]),
                      (char *)my_sys_file.plate_license[0]);
              strcpy((char *)sys_send_com_list[up_com_plate].buff, tmp);
            }
          }

          // sprintf(tmp, "$R,license=%d,%d,%d,%d\n", x1,y1,x2,y2);
          //  send_com(fd, tmp);
        }
        /*     else {

                   sprintf(tmp, "$R,PLATE=A1234567,%d,%s,0;",
           (my_sys_file.plate_color[0]), (char *)my_sys_file.plate_license[0]);
                   strcpy((char *)sys_send_com_list[up_com_plate].buff, tmp);


             }*/
        //-------------------------------------------------------------------

        // send_com(fd, "$R,test=1;\r\n");

        // 下发状态
        /*
         my_com_buff[com_plate_ok].bit = true;
                 my_com_buff[com_plate_ok].wr_rd = true;
                 my_com_buff[com_plate_ok].ok = false;
     */
        //-------------------------------------------------------------------
        printf("read_result_file退出\n");
      }

    } // 读不到文件

    fclose(file); // 关闭文件
  }

  return result_return;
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
int del_file(char *filePath) {
  // const char *filePath = "/tmp/snap.yuv"; // 要删除的文件路径
  // const char *filePath = "/tmp/snap.yuv"; // 要删除的文件路径
  int result = remove(filePath);

  if (result == -1) {
    // 删除失败处理逻辑
    return EXIT_FAILURE;
  } else {
    // 删除成功处理逻辑
    return EXIT_SUCCESS;
  }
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
功能: 对比例表状态,
如果总长度超过30条时,先删除普通值例表,如果
普通例表和优先值表都满时,先册普通例表,再删优先例表
当优先例表和普通例表都是优先图片时,删除最早进入的图片
*/
/**
 * @description:对比例表状态,
 * @event:
 * @param {int} sn
 * @return {*}
 */
int list_content_comparison(int sn) {

  // 普通
  {
    // 超总数了,需要去掉1位
    if (my_sys_file.ordinary_cnt > LIST_MAX) {

      if (my_sys_file.ordinary_cnt) // 普通的去掉一下
      {
        // 调用移动函数
        move_array_function((int *)my_sys_file.ordinary_list,
                            my_sys_file.ordinary_cnt);
        my_sys_file.ordinary_cnt--;
      } else // 例表已经没有位置了,都会VIP占用时,普通例表不做处理
        return 1;
    }
  }

  return 0;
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
   unsigned char inoutNo [20];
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

  //-------------------------------------
  memcpy(&my_ordinary_sys[cnt], &my_ordinary_read, sizeof(my_ordinary_read));

  my_ordinary_sys[cnt].bit = 1;

  strcpy((char *)my_ordinary_sys[cnt].code, "lginout");

  if (my_ordinary_sys[cnt].source == 2 || my_ordinary_sys[cnt].source == 3) {
            /*
                if (my_ordinary_sys[cnt].branchNo == 1)
                  my_ordinary_sys[cnt].source = 1;
                else
                  my_ordinary_sys[cnt].source = 2;
            */
            my_ordinary_sys[cnt].source = 1;

  } else {

           my_ordinary_sys[cnt].source = 0;
  }

  /*
      printf("code       :%s\n", my_ordinary_sys[cnt].code);
      printf("sensorNo   :%s\n", my_ordinary_sys[cnt].sensorNo);
      printf("branch     :%d\n", my_ordinary_sys[cnt].branchNo);
      printf("inoutFlag  :%d\n", my_ordinary_sys[cnt].inoutFlag);
      printf("inoutTime  :%s\n", my_ordinary_sys[cnt].inoutTime);
      printf("plate_id   :%s\n", my_ordinary_sys[cnt].plateNo);
      printf("plate_color:%d\n", my_ordinary_sys[cnt].plateColo);
      printf("distance   :%d\n", my_ordinary_sys[cnt].distance);
      printf("strong     :%d\n", my_ordinary_sys[cnt].strong);
      printf("source     :%d\n", my_ordinary_sys[cnt].source);
      printf("list       :%04d\n", my_ordinary_sys[cnt].list);
  */
  /*
  my_ordinary_sys[cnt].bit = 1;

  strcpy((char *)my_ordinary_sys[cnt].code, "lginout");

  strcpy((char *)my_ordinary_sys[cnt].nodeNo, "");

  strcpy((char *)my_ordinary_sys[cnt].sensorNo, (char
  *)my_ordinary_read.sensorNo);

  my_ordinary_sys[cnt].branchNo = my_ordinary_read.branchNo;

  my_ordinary_sys[cnt].inoutFlag = my_sys_file.parking[0];

  //  int num = atoi(str); // 调用atoi()函数进行转换
  // my_ordinary_sys[cnt].inoutTime = atoi((char *)my_sys_file.CCLK); //
  // 调用atoi()函数进行转换
  strcpy((char *)my_ordinary_sys[cnt].inoutTime, (char *)my_sys_file.CCLK);
  my_ordinary_sys[cnt].inoutTime[12] = 0;
  //-------------------------------------
  // printf("plateNo-1234:%s\n",my_sys_file.plate_id[0]);
  //-------------------------------------
  // strcpy((char *)my_ordinary_sys[cnt].plateNo,
  //     (char *)my_sys_file.plate_id[0]);
  for (i = 0; i < 20; i++) {
    my_ordinary_sys[cnt].plateNo[i] = my_sys_file.plate_id[0][i];
  }

  // printf("plateNo-1:%s\n", my_ordinary_sys[cnt].plateNo);
  //-----------------------------------------------------------------------
  strcpy((char *)my_ordinary_sys[cnt].sensorTime,
         (char *)my_sys_file.sensorTime);

  //       printf("plateNo-2:%s\n", my_ordinary_sys[cnt].plateNo);
  //---------------------------------------------------
  my_ordinary_sys[cnt].plateColo = my_sys_file.plate_color[0];

  // 进出流水号

  //------------------------------------------------
  my_ordinary_sys[cnt].distance = my_sys_file.distance[0];
  //--------强度-----------------------------
  my_ordinary_sys[cnt].strong = my_sys_file.strong[0];
  //--来源
  if (my_sys_file.source == 2 || my_sys_file.source == 3) {

    my_ordinary_sys[cnt].source = 1;


  }

  else if (my_sys_file.source == 1)
    my_ordinary_sys[cnt].source = 0;

  //----------------------
  my_ordinary_sys[cnt].list = my_sys_file.ordinary_list[cnt];
  // printf("plateNo-88:%s\n", my_ordinary_sys[cnt].plateNo);
  printf("in_out -source:%d\n", my_ordinary_sys[cnt].source);

  if (my_ordinary_sys[cnt].sensorTime[0] > '7') {
    my_ordinary_sys[cnt].list = 0;
    my_sys_file.ordinary_list[cnt] = 0;
    my_ordinary_sys[cnt].bit = 0;

  */

  // printf("plateNo-99:%s\n", my_ordinary_sys[cnt].plateNo);
  /*
  状态打印一下
  */
  /*
    printf("ordinary_list       \n");
    printf("code       :%s\n", my_ordinary_sys[cnt].code);
    printf("sensorNo   :%s\n", my_ordinary_sys[cnt].sensorNo);
    printf("branch     :%d\n", my_ordinary_sys[cnt].branchNo);
    printf("inoutFlag  :%d\n", my_ordinary_sys[cnt].inoutFlag);
    printf("inoutTime  :%s\n", my_ordinary_sys[cnt].inoutTime);
    printf("plate_id   :%s\n", my_ordinary_sys[cnt].plateNo);
    printf("plate_color:%d\n", my_ordinary_sys[cnt].plateColo);
    printf("distance   :%d\n", my_ordinary_sys[cnt].distance);
    printf("strong     :%d\n", my_ordinary_sys[cnt].strong);
    printf("source     :%d\n", my_ordinary_sys[cnt].source);
    printf("list       :%04d\n", my_ordinary_sys[cnt].list);
*/
}

/**
 * @description: 保存过程图片, 1路和2路各一张
 * @event:
 * @param
 * @return {*}
 */
int save_gc_jpeg(void) {
  if (my_sys_file.branch[0] == 1) {

#if YP_MUN == 1
    if (my_sys_file.parking[0]) // 无车进场 照当前应该是有车状态 ,
    {
      printf("save /tmp/tf/gc1.jpg\n");
      system("cp /tmp/snap-0-1920x1080-chn4.jpg  /tmp/tf/gc1.jpg");
    }

    else {
      printf("save /tmp/tf/gc3.jpg\n");
      system("cp /tmp/snap-0-1920x1080-chn4.jpg  /tmp/tf/gc3.jpg");
    }

#else
    system("cp /tmp/snap-0-1920x1080-chn4.jpg  /tmp/tf/gc1.jpg");
#endif

  } else {
#if YP_MUN == 1
    if (my_sys_file.parking[0])
      system("cp /tmp/snap-0-1920x1080-chn4.jpg  /tmp/tf/gc2.jpg");
    else
      system("cp /tmp/snap-0-1920x1080-chn4.jpg  /tmp/tf/gc4.jpg");

#else
    system("cp /tmp/snap-0-1920x1080-chn4.jpg  /tmp/tf/gc2.jpg");
#endif
  }
 // system("sync");
  return 0;
}

/**
 * @description: 保存优先或普通图片,并与例表的一至
 * @event:
 * @param {int} sn
 * @return {*}
 */
int save_list_jpeg(int sn) {

  int i;
  char tmp[30];
  // 自动累加序号,防止重复文件名
  my_sys_file.vip_ordinary_mun++;

  if (my_sys_file.vip_ordinary_mun == 0) {
    my_sys_file.vip_ordinary_mun = 1;
  }
  /*
    my_com_buff[com_file_name_mun_ok].bit = true;
    my_com_buff[com_file_name_mun_ok].wr_rd = true;
    my_com_buff[com_file_name_mun_ok].ok = false;
    */

  // send_com(fd, "$R,test=6;\r\n");

  sprintf(tmp, "$R,FILE=%04d;", my_sys_file.vip_ordinary_mun);
  // strcpy(my_com_buff[com_file_name_mun_ok].buff, tmp);
  strcpy((char *)sys_send_com_list[up_com_file].buff, tmp);

  //-------------------------------
  printf("vip_ordinary_mun:%d\n", my_sys_file.vip_ordinary_mun);
  //
  //---先进行例表处理,防止例表起出范围--------------------------------------------
  i = list_content_comparison(sn);
  if (i)
    return EXIT_FAILURE;
  //-------------------------------------------------------

  char new_file[40]; // 目标目录路径

#if JPG_LX == 5
  char source_file[] = "/tmp/snap-0-2880x1620-chn4.jpg"; // 源文件路径
#endif
#if JPG_LX == 2 // snap-2-1920x1080-chn4.jpg
  char source_file[] =
      "/tmp/snap-0-1920x1080-chn4.jpg"; // 源文件路径
                                        // char source_file[] =
                                        // "/tmp/snap-0-640x360-chn5.jpg"; //
                                        // 源文件路径snap-0-640x360-chn5.jpg
#endif

  sprintf(new_file, "/tmp/tf/org/zh_%04d.jpg", my_sys_file.vip_ordinary_mun);

  // 打开原始文件
  FILE *src_fp;
  src_fp = fopen(source_file, "r");
  if (!src_fp) {
    perror("Error opening 1920x1080-chn4.jpg for reading");
    // exit(EXIT_FAILURE);
    return EXIT_FAILURE;
  }

  printf("JPG:%s\n", new_file);
  // 创建或者打开目标文件
  FILE *dest_fp;
  dest_fp = fopen(new_file, "w+");
  if (!dest_fp) {
    perror("Error creating or opening target file for writing");
    exit(EXIT_FAILURE);
  }

  // 逐字节地复制内容
  int ch;
  while ((ch = getc(src_fp)) != EOF) {
    putc(ch, dest_fp);
  }

  // 关闭文件
  fclose(src_fp);
  fclose(dest_fp);

  // write_parameter_file();

  system("sync");
  // 如果是普通文件,进行参数存储功能
  /*
  for(i=0;i<100;i++){

      sleep_ms(20);
      if(my_com_buff[com_file_name_mun_ok].ok == true) break;
  }
  */

  //  send_com(fd, "$R,test=7;\r\n");

  return EXIT_SUCCESS;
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
    unsigned char inoutNo[20];   // 流水号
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

  system("sync");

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
 * @description: 保存普通例表文件
 * @event:
 * @return {*}
 */
int file_save_ordinary_list(uint8_t sn) {

  FILE *file;        // 定义文件指针变量
  char txtbuff[220]; // 存放从文件中读取到的内容的字符串数组
                     // int i;
                     // char txtbuff2[230];
  file = fopen("/tmp/tf/ordinary.csv",
               "aw+"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开文件:ordinary.csv\n");
    return -1;
  }
  //---------------------------------------------------------------------------
  printf("打开文件:ordinary.csv\n");
  my_sys_file.parameter_save = 1;
  if (sn == 0) {

    if (my_sys_file.vip_ordinary_mun) {

      if (my_sys_file.plate_id[0] == 0) {
        my_sys_file.plate_id[0][0] = '1';
        my_sys_file.plate_id[0][1] = 0;
      } else if (my_sys_file.plate_id[0][0] == '0') {
        memset(my_sys_file.plate_id[0], 0, sizeof(my_sys_file.plate_id[0]));
        my_sys_file.plate_id[0][0] = '0';
      }

      sprintf(txtbuff, "000,%s,%d,%s,%d,%d,%d,%d,%s,%d,%d,%s,%d,%d,",
              my_sys_file.my_id, my_sys_file.branch[0], my_sys_file.plate_id[0],
              my_sys_file.plate_color[0], my_sys_file.parking[0],
              my_sys_file.distance[0], my_sys_file.strong[0], my_sys_file.CCLK,
              my_sys_file.source, my_sys_file.vip_ordinary_mun,
              my_sys_file.sensorTime, my_sys_file.voltage, my_sys_file.signal);
      //--------------------------------
      char txt2_buff[100]; //

      sprintf(txt2_buff, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,",
              my_sys_file.bleVer, my_sys_file.mcuVer, my_sys_file.aiVer,
              my_sys_file.photoVer, my_sys_file.plateVer, my_sys_file.coreVer,
              my_sys_file.heartGap, my_sys_file.heartCnt,
              my_sys_file.strongLine, my_sys_file.distanceLine,
              my_sys_file.rdGap, my_sys_file.speedGap, my_sys_file.inCnt,
              my_sys_file.outCnt);
      strcat(txtbuff, txt2_buff);
      memset(txt2_buff, 0, sizeof(txt2_buff));
      sprintf(txt2_buff, "%d,%d,%d,%d,%s,%d,%d,%d,%s,%d,%d,\r\n",
              my_sys_file.inDelay, my_sys_file.reDelay, my_sys_file.helpTake,
              my_sys_file.helpDelay, my_sys_file.helpSensor, my_sys_file.deng,
              my_sys_file.resend, my_sys_file.print, my_sys_file.cardNo,
              my_sys_file.rdMax, my_sys_file.rdMin

      );
      strcat(txtbuff, txt2_buff);

      int alen = strlen((const char *)txtbuff);
      char tmp2_buff[11];
      sprintf(tmp2_buff, "%03d", alen);
      txtbuff[0] = tmp2_buff[0];
      txtbuff[1] = tmp2_buff[1];
      txtbuff[2] = tmp2_buff[2];
      fputs(txtbuff, file); // 将内容写入文件

      printf("@E=%s", txtbuff);

      // sprintf(txtbuff2, "$inou2=%s",txtbuff);
      //  send_com(fd, txtbuff2);
    } else {

      printf("@vip_ordinary_mun %d 空 \r\n", my_sys_file.vip_ordinary_mun);
    }

    printf("ordinary.csv 写入成功!!!!\n");
    fclose(file); // 关闭文件
    //system("sync");

    if (sn == 0) {

      char tmp_buff[200];
      for (int i = 0; i < 220; i++) {
        if (txtbuff[i] == '\r') {
          txtbuff[i] = 0;
          txtbuff[i++] = 0;
          break;
        }
      }

      txtbuff[100] = 0;
      txtbuff[6] = '1';
      txtbuff[7] = '0';
      txtbuff[8] = '0';

      for (int i = 0; i < 200; i++)
        tmp_buff[i] = 0;

      sprintf(tmp_buff, "$R,9P=%s;", txtbuff);

      strcpy((char *)sys_send_com_list[up_com_9p_list].buff, tmp_buff);
    }

  } else {

    // 存所有内容
    {
      //         反写入内容
      ftruncate(fileno(file), 0); // 清空文件内容

      for (int y = sn; y < LIST_MAX; y++) {
        if (my_ordinary_sys[y].bit) {
          //   strcpy(my_ordinary_sys[y].plateNo,"沪B123456");//my_ordinary_sys[y].plateColo
          //  strcpy(my_ordinary_sys[y].plateNo,"蓝");
          if (my_sys_file.plate_id[0] == 0) {
            my_sys_file.plate_id[0][0] = '1';
            my_sys_file.plate_id[0][1] = 0;
          } else if (my_sys_file.plate_id[0][0] == '0') {
            memset(my_sys_file.plate_id[0], 0, sizeof(my_sys_file.plate_id[0]));
            my_sys_file.plate_id[0][0] = '0';
          }
          // A5000002,1,0,0,0,0,0,240801141614,2,242,240801141719
          sprintf(txtbuff, "%s,%d,%s,%d,%d,%d,%d,%s,%d,%d,%s\r\n",
                  my_ordinary_sys[y].sensorNo, my_ordinary_sys[y].branchNo,
                  my_ordinary_sys[y].plateNo, my_ordinary_sys[y].plateColo,
                  my_ordinary_sys[y].inoutFlag, my_ordinary_sys[y].distance,
                  my_ordinary_sys[y].strong, my_ordinary_sys[y].inoutTime,
                  my_ordinary_sys[y].source, my_ordinary_sys[y].list,
                  my_ordinary_sys[y].sensorTime);
          fputs(txtbuff, file); // 将内容写入文件

          //  sprintf(txtbuff2, "$inou2=%s\r\n",txtbuff);
          // send_com(fd, txtbuff2);
        }
      }
    }
  }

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

  {

//send_com(fd, "$R,gc1.csv=0\n");


    if (my_sys_file.branch[0] == 1) {
      // 预拍 当前无车,图片要放到 gc3.csv , 有车放 gc1.csv
#if YP_MUN == 1
      if (my_sys_file.parking[0]) {
        system("rm /tmp/tf/gc1.csv");
        file = fopen("/tmp/tf/gc1.csv",
                     "aw+"); //
      } else {
        system("rm /tmp/tf/gc3.csv");
        file = fopen("/tmp/tf/gc3.csv",
                     "aw+"); //
      }
#else
      system("rm /tmp/tf/gc1.csv");
      file = fopen("/tmp/tf/gc1.csv",
                   "aw+"); //
#endif

    } else {

#if YP_MUN == 1
      if (my_sys_file.parking[0]) {
        system("rm /tmp/tf/gc2.csv");
        file = fopen("/tmp/tf/gc2.csv",
                     "aw+"); //
      } else {
        system("rm /tmp/tf/gc4.csv");
        file = fopen("/tmp/tf/gc4.csv",
                     "aw+"); //
      }
#else
      system("rm /tmp/tf/gc1.csv");
      file = fopen("/tmp/tf/gc1.csv",
                   "aw+"); //
#endif
    }

    if (file == NULL) {
      printf("无法打开文件:gcx.csv\n");
      return -1;
    }

    //---------------------------------------------------------------------------
    printf("打开文件:gcx.csv\n");
    my_sys_file.parameter_save = 1;

    fseek(file, 0, SEEK_SET);

    if (my_sys_file.plate_id[0] == 0) {
      my_sys_file.plate_id[0][0] = '1';
      my_sys_file.plate_id[0][1] = 0;
    } else if (my_sys_file.plate_id[0][0] == '0') {
      memset(my_sys_file.plate_id[0], 0, sizeof(my_sys_file.plate_id[0]));
      my_sys_file.plate_id[0][0] = ' ';
    }

    sprintf(txtbuff, "000,%s,%s,%d,%s,%s,%d,,,\r\n", my_sys_file.my_id,
            my_sys_file.plate_id[0], my_sys_file.plate_color[0],
            my_sys_file.CCLK, my_sys_file.sensorTime, my_sys_file.branch[0]);
    //--------------------------------
    int alen = strlen((const char *)txtbuff);
    char tmp2_buff[11];
    sprintf(tmp2_buff, "%03d", alen);
    txtbuff[0] = tmp2_buff[0];
    txtbuff[1] = tmp2_buff[1];
    txtbuff[2] = tmp2_buff[2];
    size_t size = strlen(txtbuff);
    // fputs(txtbuff, file); // 将内容写入文件
    fwrite(txtbuff, sizeof(char), size, file); // 覆盖写入内容

    printf("@gc=%s", txtbuff);

    printf("gcx.csv 写入成功!!!!\n");
    fclose(file); // 关闭文件

    //system("sync");

    if (my_sys_file.branch[0] == 1) {

#if YP_MUN == 1
      if (my_sys_file.parking[0])
        file_gc_read_list("/tmp/tf/gc1.csv");
      else
        file_gc_read_list("/tmp/tf/gc3.csv");

#else
      file_gc_read_list("/tmp/tf/gc1.csv");
#endif

    } else {

#if YP_MUN == 1
      if (my_sys_file.parking[0])
        file_gc_read_list("/tmp/tf/gc2.csv");
      else
        file_gc_read_list("/tmp/tf/gc4.csv");

#else
      file_gc_read_list("/tmp/tf/gc2.csv");
#endif
    }
  }


  //send_com(fd, "$R,gc1.csv=1\n");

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

  //  printf("例表状态:%d,%d,%d\n", my_sys_file.vip_ordinary_mun,
  //  my_sys_file.vip_cnt, my_sys_file.ordinary_cnt);

  {
    /*
    可以先查看心跳例表里有没有指定内容要发送的内容,如果有先发送用户例表,之后再发送进或出场内容的数据

    */

    // 读取所有例表
    file_ordinary_read_list("/tmp/tf/ordinary.csv");

    for (y = 0; y < LIST_MAX; y++) {
      if (my_ordinary_sys[y].list) {
        list_mun++;
      }
    }

    tmp = LIST_MAX;

    printf("clist_mun:%d,%d\n", list_mun, tmp);

    //-------预拍图片-----------------------
    if (my_sys_file.branch[0] == 1) {
      // 预拍 当前无车,图片要放到 gc3.csv , 有车放 gc1.csv  所在生成有车时
      // 应该读gc3.csv
#if YP_MUN == 1
      if (my_sys_file.parking[0] == 0)
        file_gc_read_list("/tmp/tf/gc1.csv");
      else
        file_gc_read_list("/tmp/tf/gc3.csv");

#else
      file_gc_read_list("/tmp/tf/gc1.csv");
#endif

    } else {

#if YP_MUN == 1
      if (my_sys_file.parking[0] == 0)
        file_gc_read_list("/tmp/tf/gc2.csv");
      else
        file_gc_read_list("/tmp/tf/gc4.csv");

#else
      file_gc_read_list("/tmp/tf/gc2.csv");
#endif
    }
    my_gc_list_read.ok = 0;
    //--------------------------------------------
    sleep_ms(100);

    send_com(fd, "$R,HTTP_SEND\n");

    // 普通例表
    i = 0;

    while (tmp--) {
      if (my_ordinary_sys[i].list) {
        // 生成文件名
        sprintf(new_file, "/tmp/tf/org/zh_%04d.jpg", my_ordinary_sys[i].list);
        printf("普通用户读取的图片:%s,%d,%d,%d\n", new_file,
               my_ordinary_sys[i].list, i, my_sys_file.add_jpg);
        // my_sys_file.ordinary_list[i] = 0;
        for (y = 0; y < 2; y++) { // 1=普通例表

          my_sys_file.vip_ordinary_type = 1;
          my_sys_file.vip_ordinary_cnt = i;

          j = http_send_one_jpeg(new_file); // 90--文件不存在,0 正常,1发送失败
          if (j == 0 || j == 90) {

            // 取停车状态  11 12 13  21 22 23 为进出场  0 为心跳,
            source = my_ordinary_sys[my_sys_file.vip_ordinary_cnt].source;
            my_ordinary_sys[my_sys_file.vip_ordinary_cnt].bit = 0;
            printf("删除当前JPG文件1111\n");
            // 删除当前JPG文件
            del_file(new_file);

            printf("删除当前JPG文件2222\n");
            // 回写例表
            file_save_ordinary_list(i + 1);
            // 已处理后,去掉一下
            if (my_sys_file.add_jpg)
              my_sys_file.add_jpg--;

            // write_parameter_file();
            // system("sync"); // 写入sd卡

            my_ordinary_sys[i].list = 0;

            /*  if(my_gc_list_read.ok==1){

                       my_gc_list_read.ok=0;

                        if (my_sys_file.branch[0] == 1) {
                             system("rm  /tmp/tf/gc1.csv"); // 写入sd卡
                          } else {
                             system("rm  /tmp/tf/gc2.csv"); // 写入sd卡
                          }

              }*/

            y = 99; // 让条件满跳 好跳出

            if (j == 0) {
              if (list_mun)
                list_mun--;

              if (source > 10)
                strcpy(tmp_buff, "$R,VE=");
              else
                strcpy(tmp_buff, "$R,PE=");

              if (list_mun) // 是否有后续,
              {
                strcat(tmp_buff, "1,");
              } else
                strcat(tmp_buff, "0,");

              tm_cnt++;
              if (source > 10) {

                strcpy(my_com_buff[com_send_inout_ok].buff, tmp_buff);
                t = tm_cnt / 100;
                tmp_buff[0] = t / 10 + 0x30;
                tmp_buff[1] = t % 10 + 0x30;
                t = tm_cnt % 100;
                tmp_buff[2] = t / 10 + 0x30;
                tmp_buff[3] = t % 10 + 0x30;
                tmp_buff[4] = 0;

                //  sprintf(tmp_buff, ",%02d\n\r", tm_cnt);
                strcat(my_com_buff[com_send_inout_ok].buff, tmp_buff);

                my_com_buff[com_send_inout_ok].bit = true;
                my_com_buff[com_send_inout_ok].wr_rd = true;
                my_com_buff[com_send_inout_ok].ok = false;
              } else {

                strcpy(my_com_buff[com_send_xt_ok].buff, tmp_buff);

                t = tm_cnt / 100;
                tmp_buff[0] = t / 10 + 0x30;
                tmp_buff[1] = t % 10 + 0x30;
                t = tm_cnt % 100;
                tmp_buff[2] = t / 10 + 0x30;
                tmp_buff[3] = t % 10 + 0x30;
                tmp_buff[4] = 0;
                // sprintf(tmp_buff, ",%02d\n\r", tm_cnt);

                strcat(my_com_buff[com_send_xt_ok].buff, tmp_buff);
                my_com_buff[com_send_xt_ok].bit = true;
                my_com_buff[com_send_xt_ok].wr_rd = true;
                my_com_buff[com_send_xt_ok].ok = false;
              }
            }
            //--------------------------------------------------------------

            break;
          } else {
          }
          // 发送失败,进行初发,如果3次都不左边,所有操作停止
        }
        my_sys_file.new_on_state = 1; // 日志-发送
        // file_log_save(3);             // 日志存储
        if (y != 99) {
          // 当前状态 未知时
          return 1;
        }
      }

      i++;
    }

    //
    //  printf("continuous_send_jpeg_list 退出\n");
    // 清空所有例表文件
    // if (tmp == 0)
    {

      printf("清空所有例表文件 \n");
      my_sys_file.xt_cnt = 0;
      my_sys_file.add_jpg = 0;
      system("rm -rf /tmp/tf/org/*.jpg"); // 写入sd卡
      system("rm  /tmp/tf/ordinary.csv"); // 写入sd卡
      system("sync");
      sleep_ms(100);
    }
  }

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
  printf("ver:%d\n", i);

  fclose(file); // 关闭文件
  return i;

  //-----------------------------------------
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
  char buffer[200]; // 存放从文件中读取到的内容的字符串数组
                    // int i;
  // 清空日志
  if (my_sys_file.log_cnt == 0) {
    system("rm   /tmp/tf/st.csv"); // 写入sd卡

    my_sys_file.log_line = 0;
    my_sys_file.parameter_save = 1;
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
      // printf("file_log_read:%s\n", buffer);
      send_com(fd, buffer);
      sleep_ms(50);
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

/**
 * 保存所有日志文件,文件过大要知道自动删除
 *
 */
/**
 * @description:
 * @event:
 * @param {uint8_t} sn
 * @return {*}-=
 */
int file_log_save(uint8_t sn) {

  if (my_sys_file.log_save) {
    FILE *file; // 定义文件指针变量
                //  char txtbuff[200]; // 存放从文件中读取到的内容的字符串数组
    char tmp[25];  // 存放从文件中读取到的内容的字符串数组
    char *txtbuff; // 存放从文件中读取到的内容的字符串数组
    int i;

    txtbuff = malloc(500);
    if (txtbuff == NULL) {

      printf("file_log_save:txtbuff 分配不到空间\n");
      return 1;
    }

    file = fopen("/tmp/tf/st.csv",
                 "arw+"); // 打开文件（"filename"为要打开的文件名）
    if (file == NULL) {
      printf("无法打开st.csv文件\n");
      return 1;
    }
    printf("file_log_save 正常\n");
    for (int i = 0; i < 200; i++)
      txtbuff[i] = 0;

    my_sys_file.log_line++;
    my_sys_file.parameter_save = 1;
    //  send_com(fd, "$R,test=4;\r\n");
    /*

    车牌时间,设备号,来源(心跳),分路号,有车或无线,距离,强度,车牌,颜色,图片存放地址目录,进出场号,当前状态(0不做发送1-进行发送),发送成功,发送失败

    表头,车牌时间,来源(心跳),分路号,有车或无线,距离,强度,车牌,颜色,图片存放地址目录,进出场号,当前状态(0不做发送1-进行发送),发送成功,发送失败
    Y --心跳 0 是普通心跳记录 ,Y1是1路上报心跳,Y2=2路上报服务器心跳


    X 进出上报, X1 =1路上报,X2 2路上报
    X0 分析不到车牌记录

    Z 1和2 是1路或2路发送服务器时记录


    */
    // 心跳或其它上报
    if (sn == 0) {

      strcpy(txtbuff, "$Y0,");
    }
    // 有无车 上报记录
    else if (sn == 1) {

      if (my_sys_file.branch[0] == 1)
        strcpy(txtbuff, "$X1,");
      else
        strcpy(txtbuff, "$X2,");
    }
    // 分析不到车牌时记录
    else if (sn == 2) {

      strcpy(txtbuff, "$X0,");
    }

    // 发送时候 的上报
    else if (sn == 3) {

      if (my_sys_file.branch[0] == 1)
        strcpy(txtbuff, "$Y1,");
      else
        strcpy(txtbuff, "$Y2,");
    }
    // 发送时候 的上报
    else if (sn == 4) {

      if (my_sys_file.branch[0] == 1)
        strcpy(txtbuff, "$Z1,");
      else
        strcpy(txtbuff, "$Z2,");
    }

    // my_sys_file.log_line++;
    sprintf(tmp, "%d,", my_sys_file.log_line);
    strcat(txtbuff, tmp);
    //--------------------------------
    sprintf(tmp, "%s,", my_sys_file.CCLK);
    // printf("CCLK:%s\n",tmp);
    strcat(txtbuff, tmp);
    // sprintf(tmp, "%s,", my_sys_file.my_id );
    // strcat(txtbuff,tmp);
    //  printf("my_id:%s\n",tmp);
    //-------------来源
    sprintf(tmp, "%d,", my_sys_file.source);
    strcat(txtbuff, tmp);
    printf("source:%s\n", tmp);
    //--------------------分路号---
    sprintf(tmp, "%d,", my_sys_file.branch[0]);
    strcat(txtbuff, tmp);
    //  printf("branch:%s\n",tmp);
    //----------------有车或无线-----------
    sprintf(tmp, "%d,", my_sys_file.parking[0]);
    strcat(txtbuff, tmp);
    // printf("parking:%s\n",tmp);
    //-------------------距离-------------
    sprintf(tmp, "%d,", my_sys_file.distance[0]);
    strcat(txtbuff, tmp);
    // printf("distance:%s\n",tmp);
    //--------------------------------
    sprintf(tmp, "%d,", my_sys_file.strong[0]);
    strcat(txtbuff, tmp);
    // printf("strong:%s\n",tmp);
    //------------------车牌--------------
    sprintf(tmp, "%s,", my_sys_file.plate_id[0]);
    strcat(txtbuff, tmp);
    // printf("plate_id:%s\n",tmp);
    //---------------------颜色-----------
    sprintf(tmp, "%d,", my_sys_file.plate_color[0]);
    strcat(txtbuff, tmp);
    // printf("plate_color:%s\n",tmp);
    //--------------------图片存放地址目录------------

    sprintf(tmp, "%04d,", my_sys_file.vip_ordinary_mun);
    // itoa(my_sys_file.vip_ordinary_mun,tmp,  10);
    strcat(txtbuff, tmp);

    //-- -----进出场号-------
    // sprintf(tmp, "%s,",  my_sys_file.inoutNo[0] );
    for (i = 0; i < 16; i++) {

      tmp[i] = my_sys_file.inoutNo[0][i];
    }
    tmp[i++] = ',';
    tmp[i++] = 0;
    // printf("inoutNo:%s\n",tmp);
    strcat(txtbuff, tmp);
    /*
    strcat(txtbuff,(char *)my_sys_file.inoutNo[0]);
     printf("inoutNo:%s\n",my_sys_file.inoutNo[0]);
     */
    //-- ---当前状态(0不做发送,1-进行发送)
    sprintf(tmp, "%d,", my_sys_file.new_on_state);
    strcat(txtbuff, tmp);
    // printf("new_on_state:%s\n",tmp);
    //-- --发送成功
    sprintf(tmp, "%d,", my_sys_file.http_ok);
    strcat(txtbuff, tmp);
    // printf("http_ok:%s\n",tmp);
    //-- 发送失败
    sprintf(tmp, "%d,", my_sys_file.http_error);
    strcat(txtbuff, tmp);
    // printf("http_error:%s\n",tmp);
    strcat(txtbuff, "\r\n");

    printf("*file_log_save:%s\n", txtbuff);

    //    send_com(fd, "$R,test=5;\r\n");
    //------------------------------------------------------------------------------------------------------------
    fseek(file, 0L, SEEK_END); // 将文件指针移动到文件末尾

    fputs(txtbuff, file); // 将内容写入文件

    fclose(file); // 关闭文件
    free(txtbuff);
  }
  return 0;
}

//
/**
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}读取普通待发例表内容
 */
int file_gc_read_list(char *str) {

  // uint16_t j = 0;
  // uint16_t alen;
  FILE *file;       // 定义文件指针变量
  char buffer[200]; // 存放从文件中读取到的内容的字符串数组

  file = fopen(str, "r"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开file_gc_read_list文件\n");
    return 0;
  } else {

    printf("打开成功:%s \n", str);

    // 每次读到一行内容
    while (fgets(buffer, sizeof(buffer), file)) {
      printf("gc:%s,\n", buffer);

      char delimiter[] = ","; // 进行拆分

      char *token = strtok(buffer, delimiter);
      if (token != NULL) { //
        // alen = string_read_number(0, token);
      }
      // ID号
      token = strtok(NULL, delimiter);

      // my_sys_file.my_id,my_sys_file.plate_id[0],my_sys_file.plate_color[0],
      // my_sys_file.CCLK, my_sys_file.sensorTime);
      //--------------------车牌号-----------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        string_read_str(0, token, (char *)my_gc_list_read.plateNo);
        if (my_gc_list_read.plateNo[0] == '0') {
          memset(my_gc_list_read.plateNo, 0, sizeof(my_gc_list_read.plateNo));
          my_gc_list_read.plateNo[0] = '0';
        }
        my_gc_list_read.bit = 1;
      }
      //-----------------
      //---颜色
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_gc_list_read.plateColo = string_read_number(0, token);
      }
      //----------------AI时间-----------------------------------------------------------------
      memset(my_ordinary_read.sensorTime, 0,
             sizeof(my_gc_list_read.sensorTime));
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        string_read_str(0, token, (char *)my_gc_list_read.sensorTime);
      }
      //---------------进出时间----------------------------------------------------------
      memset(my_ordinary_read.sensorTime, 0, sizeof(my_gc_list_read.inoutTime));
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        string_read_str(0, token, (char *)my_gc_list_read.inoutTime);
      }
      //--------------------------
      //-分路号
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_gc_list_read.branchNo = string_read_number(0, token);
      }
    }

    printf("file_gc_read_list\n");
    printf("plateNo:%s\n", my_gc_list_read.plateNo);
    printf("plateColo:%d\n", my_gc_list_read.plateColo);
    printf("plateNo:%s\n", my_gc_list_read.sensorTime);
    printf("branchNo:%d\n", my_gc_list_read.branchNo);
  }
  return 1;
}
//
/**
 * 11
 * @description:
 * @event:
 * @param {char} *str
 * @return {*}读取普通待发例表内容
 */
int file_ordinary_read_list(char *str) {

  uint16_t j = 0;
  // uint16_t alen;
  FILE *file;            // 定义文件指针变量
  char buffer[160 * 30]; // 存放从文件中读取到的内容的字符串数组

  file = fopen(str, "r"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开file_ordinary_read_list文件\n");
    return 0;
  } else {

    // 功能 采用存文件 方式存入内容, 以后使用时以文件内容方式 读取内容
    for (int y = 0; y < LIST_MAX; y++) {
      my_ordinary_sys[y].list = 0;
    }

    my_sys_file.add_jpg = 0;

    // 每次读到一行内容
    while (fgets(buffer, sizeof(buffer), file)) {

      // printf("org:%s\n", buffer);

      char delimiter[] = ","; // 进行拆分

      char *token = strtok(buffer, delimiter);
      if (token != NULL) { //
        // alen = string_read_number(0, token);
      }

      // 使用strtok()分割字符串
      token = strtok(NULL, delimiter);
      // 设备号,分路号,车牌,颜色,有车或无车,距离,强度,车牌时间,来源(心跳),图片存放地址目录,进出场号

      if (token != NULL) {
        string_read_str(0, token, (char *)my_ordinary_read.sensorNo);
        my_ordinary_read.sensorNo[8] = 0;
      }
      //-------
      my_ordinary_read.branchNo = 0;
      token = strtok(NULL, delimiter);
      if (token != NULL) { // 分路
        my_ordinary_read.branchNo = string_read_number(0, token);
      }
      //--------------------车牌号-----------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        string_read_str(0, token, (char *)my_ordinary_read.plateNo);
        if (my_ordinary_read.plateNo[0] == '0') {
          memset(my_ordinary_read.plateNo, 0, sizeof(my_ordinary_read.plateNo));
          my_ordinary_read.plateNo[0] = '0';
        }
      }
      //-----------------
      //---颜色
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.plateColo = string_read_number(0, token);
      }
      //---有车或无车
      my_ordinary_read.inoutFlag = 0;
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.inoutFlag = string_read_number(0, token);
      }
      //---距离
      my_ordinary_read.distance = 0;
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.distance = string_read_number(0, token);
      }
      //---强度
      my_ordinary_read.strong = 0;
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.strong = string_read_number(0, token);
      }
      //---车牌时间
      memset(my_ordinary_read.inoutTime, 0, sizeof(my_ordinary_read.inoutTime));
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        string_read_str(0, token, (char *)my_ordinary_read.inoutTime);
      }
      //---来源(心跳)
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.source = string_read_number(0, token);
      }
      //--图片存放地址目录
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.list = string_read_number(0, token);
        printf("ordinary_list:%d,\n", my_ordinary_read.list);
      }
      //----------------AI时间-----------------------------------------------------------------
      memset(my_ordinary_read.sensorTime, 0,
             sizeof(my_ordinary_read.sensorTime));
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        string_read_str(0, token, (char *)my_ordinary_read.sensorTime);
      }
      //--------------------电压----------------------------------------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.voltage = string_read_number(0, token);
      }
      //--------------------4g信号----------------------------------------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.signal = string_read_number(0, token);
      }
      //--------------------蓝牙版本号----------------------------------------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.blueVer = string_read_number(0, token);
      }
      //------------------单片机版本-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.mainVer = string_read_number(0, token);
      }
      //------------------Ai版本号-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.aiVer = string_read_number(0, token);
      }
      //------------------拍照版本-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.photoVer = string_read_number(0, token);
      }
      //------------------识别版本-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.plateVer = string_read_number(0, token);
      }
      //------------------内核版本-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.coreVer = string_read_number(0, token);
      }
      //------------------心跳-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.heartGap = string_read_number(0, token);
      }
      //------------------累心-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.heartCnt = string_read_number(0, token);
      }
      //------------------强阀-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.strongLine = string_read_number(0, token);
      }
      //------------------距阀-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.distanceLine = string_read_number(0, token);
      }
      //------------------检期-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.rdGap = string_read_number(0, token);
      }
      //------------------加期-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.speedGap = string_read_number(0, token);
      }
      //------------------有次-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.inCnt = string_read_number(0, token);
      }
      //------------------无次-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.outCnt = string_read_number(0, token);
      }
      //------------进延 进场补拍延时，0不补拍--------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.inDelay = string_read_number(0, token);
      }
      //--------------补延 进场补拍延时，0不补拍--------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.reDelay = string_read_number(0, token);
      }
      //--------------辅拍  0禁止1通知-------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.helpTake = string_read_number(0, token);
      }
      //-------------- 辅延-------
      // 辅机收到提醒后延时多少秒拍摄。主机进拍无牌且配置通知辅机则立刻通知----------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.helpDelay = string_read_number(0, token);
      }
      //----------辅机 分支对应的辅机------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        string_read_str(0, token, (char *)my_ordinary_read.helpSensor);
        my_ordinary_read.helpSensor[8] = 0;
      }
      //------------------指示灯-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.deng = string_read_number(0, token);
      }
      //------------------补发次数--------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.resend = string_read_number(0, token);
      }
      //------------------打印开关-------------------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.print = string_read_number(0, token);
      }
      //-------sim卡号---
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        string_read_str(0, token, (char *)my_ordinary_read.cardNo);
        my_ordinary_read.cardNo[19] = 0;
      }

      //------------------最大值--------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.rdMax = string_read_number(0, token);
      }
      //------------------最小值--------------------
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_ordinary_read.rdMin = string_read_number(0, token);
      }

      my_sys_file.add_jpg++;

      vip_ordinary_status_save(1, j++);

      if (j >= 30)
        break;
    }
    fclose(file); // 关闭文件
    ///////////////////////////////////////////////////////////////////////////////////////////////////////////
    return 1;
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
  char buffer[160 * 30]; // 存放从文件中读取到的内容的字符串数组
  int mun = 0;

  file = fopen(str, "r"); // 打开文件（"filename"为要打开的文件名）
  if (file == NULL) {
    printf("无法打开file_ordinary_read_list文件\n");
    return 0;
  } else {

    // 功能 采用存文件 方式存入内容, 以后使用时以文件内容方式 读取内容
    for (int y = 0; y < LIST_MAX; y++) {
      my_ordinary_sys[y].list = 0;
    }
    // 152,A5000006,1,0,0,1,88,406,240912135943,2,912,240912140006,394,21,8,7,0,3,4,3,30,2,250,250,2,1,4,5,0,0,0,2,00000000,0,0,1,89861123214091661593,300,5,
    my_sys_file.add_jpg = 0;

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

  system("tag_env_info --get HW adc_value  >/tmp/tag_env_info.log  2>&1");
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
          system("tag_env_info --set HW debug 1");

          sprintf(buffer, "tag_env_info --set HW adc_value %d",
                  my_sys_file.adc);
          system(buffer);
          printf("%s\n", buffer);
          printf("adc_set\n");
        }
      }
      // ENV get info failed, token:HW, param:adc_value
      else {
        int i = find(token, "info");
        if (i) {
          printf("tag_env_info 默认值设置\n");

          system("tag_env_info --set HW debug 1");
          if (my_sys_file.adc > 5 && my_sys_file.adc < 1800)
            my_sys_file.adc = my_sys_file.adc;
          else
            my_sys_file.adc = 50;

          sprintf(buffer, "tag_env_info --set HW adc_value %d",
                  my_sys_file.adc);
          system(buffer);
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
  system("tag_env_info --get HW ir_mode  >/tmp/tag_env_info.log  2>&1");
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
        system("tag_env_info --set HW ir_mode off");
      }
    }
  }
  fclose(file); // 关闭文件

  return 0;
}

/*

激光车辆进出判断：定时测量(10秒)，如果状态变化，间隔(3秒)追加测量一次，两次一样则确认变化

两个队列(优先(进出或告警)队列，图片队列)，合计上限(30行)，优先放弃最早的图片，然后放弃最早的进出
激光变化-->启动AI抓图和识别-->优先队列
激光有车时定时抓图(无车成有车(忽略)，跟车)-->启动AI抓图和识别-->识别有车牌&&AI车牌与激光车牌不相似&&与前AI车牌不相似-->优先队列，否则，图片队列
激光无车时定时抓图(有车未识别)-->启动AI抓图和识别-->识别有车牌&&AI车牌与激光车牌不相似&&与前AI车牌不相似-->优先队列，否则，图片队列
单片机和AI有结构化数据镜像
电的问题：太阳能好，栏杆拉电，降低激光检测频次

各做30块优先例表内存表,和30个普通例表内存表



先把图片根据不同类型放到对应的列表上去,并存在指令的位置
当发送成功或例表满时, 删除最先进入的图片和例表
正常发送成功后,会把原来没有发送完的也发送



*/

/*&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&*/
/*


         设备号码: A4000001
         是否进行车牌识别:0或1  0不做车牌识别
         设备最大工作时间:120S 秒
         联网方式: 0,1,2    网口,4G,USB网口
         本机IP:
         网关:
         服务器IP:
         服务器端口,
         视频调试:
         时间: 240112235958
         工作状态:上电开机=0, ,心跳=1,有车,无车=2,3=升级文件,
         相机分路号: 1或2
         超声波测试距离:0-500 MM
         本次车版状态:
         //最后一次ai发回的数据
         上次停车状态:
         上次停车距离:
         上次车牌号码:
        文件VIP个数:
        文件普通个数:
         文件VIP例表 30组:
         文件普通例表 30组:


*/

/**
 * @description:
 * @event:
 * $R157,A5000002,0,121,1,192.168.0.10,192.168.0.1,http://47.104.179.15:18010,0,240722175116,2,2,1,80,841,A5000002,0,1,6,0,CB888888,0,0,00,240722175137,5780,;
 *
 *
 * @param {char} *str,---->串口读取参数
 * @return {*}
 */
int com_read_parameter(char *str) {
  uint16_t i = 0, j = 0;

  if (str[i] == '$' && str[i + 1] == 'R' &&
      (str[i + 2] == ',' || str[i + 2] >= '0')) {
    char delimiter[] = ",";
    char tmp[4];
    if (str[i + 2] >= '0' && str[i + 2] <= '9') {
      j = 0;
      tmp[j++] = str[i + 2];
      tmp[j++] = str[i + 3];
      tmp[j++] = str[i + 4];
      tmp[j] = 0;

      int y = atoi(tmp);

      int len = strlen((const char *)str);
      printf("COMR:%s-%d\n", tmp, len);
      if (y != len)
        return false;
      /*
      $R216,A5000004,0,121,1,http://47.104.179.15:18010,0,240805093806,1,1,1,91,543,A5000004,0,0,4,3,0,0,00,240805093808,0369,004,0006,366,24,12,4,300,250,3,1,3,3,0,30,255,255,A5000002,1,31,89861123214091661619,300,5,FF;
      $R154,A5000003,0,121,1,192.168.0.10,192.168.0.1,http://47.104.179.15:18010,0,000000000000,0,0,0,0,0,A5000003,0,0,4,0,CB888888,0,1,00,240805095546,0393,;
      */
    }

    // 使用strtok()分割字符串
    char *token = strtok(str, delimiter);
    //$R,

    if (token != NULL) {
      my_sys_file.identify = string_read_number(0, token);
    }

    token = strtok(NULL, delimiter);
    if (token != NULL) {
      // strcpy(my_sys_file.my_id,
      // my_sys_file.my_id=string_read_number(0, token);
      string_read_str(i, token, (char *)my_sys_file.my_id);
      my_sys_file.my_id[8] = 0;
      printf("ID:%s-\n", my_sys_file.my_id);
    }
    //-------   // 是否进行车牌识别:0或1  0不做车牌识别
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.identify = string_read_number(0, token);
      //  printf("%s\n",token);
    }
    //--// 设备最大工作时间:120S 秒
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.timer_on = string_read_number(0, token);
      printf("定时:%s\n", token);
    }
    //---------- 网口 4G USB网口 ----------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.net = string_read_number(0, token);

      printf("网络选择:%s=", token);
      if (my_sys_file.net == 0) {
        printf("有线网格\n");
      } else if (my_sys_file.net == 1)
        printf("4G网络\n");
      else if (my_sys_file.net == 2)
        printf("USB有线网络\n");
    }

    //-------本机IP: ------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      string_read_str(i, token, (char *)my_sys_file.my_ip);
      printf("IP:%s\n", my_sys_file.my_ip);
    }

    //----------------------------
    //------网关-----------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      string_read_str(i, token, (char *)my_sys_file.my_wg);
      printf("WG:%s\n", my_sys_file.my_wg);
    }
    //--------  服务器IP:--------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      string_read_str(i, token, (char *)my_sys_file.http_ip);
      printf("SERVER:%s\n", my_sys_file.http_ip);
      int t;
      for (t = 0; t < 60; t++) {
        if (my_sys_file.http_ip[t] == 0)
          break;
      }
      if (my_sys_file.http_ip[t - 1] == '/')
        my_sys_file.http_ip[t - 1] = 0;
    }
    //--------------------------
    //--------    服务器port:-------------------
    /* token = strtok(NULL, delimiter);
      if (token != NULL)
      {
          string_read_str(i, token, (char *)my_sys_file.http_port);
          printf("PORT:%s\n", my_sys_file.http_port);
      }*/
    //------------ // 视频调试:----------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.video = string_read_number(0, token);
      printf("视频调试:%d\n", my_sys_file.video);
    }
    //-----时间: 240112235958-----
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      string_read_str(i, token, (char *)my_sys_file.CCLK);
      printf("CCLK:%s\n", my_sys_file.CCLK);
    }
    //-----   //-工作状态:上电开机=0, ,心跳=1,有车,无车=2,3=升级文件4,,-
    // 升级系统文件  31 32 33 34 ----
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.source = string_read_number(0, token);
      my_sys_file.com_source = my_sys_file.source;
      printf("工作状态:%d\n", my_sys_file.source);
    }
    //--------分路号-------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.branch[0] = string_read_number(0, token);
      printf("分路号:%d\n", my_sys_file.branch[0]);
    }
    //------------------------
    //----------本次的停车状态 0或1  --------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.parking[0] = string_read_number(0, token);
      printf("停车状态:%d\n", my_sys_file.parking[0]);
    }

    //---- ---声波测试距离:0-500 MM----distance-------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.distance[0] = string_read_number(0, token);
      printf("距离:%d\n", my_sys_file.distance[0]);
    }
    //---- --强度-----------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.strong[0] = string_read_number(0, token);
      printf("强度:%d\n", my_sys_file.strong[0]);
    }
    //------------进出流水号--------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      string_read_str(i, token, (char *)my_sys_file.inoutNo[0]);
      printf("进出流水号:*%s*\n", my_sys_file.inoutNo[0]);
    }

    token = strtok(NULL, delimiter);
    if (token != NULL) // 上次车牌
    {
      string_read_str(i, token, (char *)my_sys_file.plate_id[3]);
      printf("上次停车牌:%s\n", my_sys_file.plate_id[3]);
    }

    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.Force_processing = string_read_number(0, token);
      printf("是否强制发送图片:%d\n", my_sys_file.Force_processing);
    }

    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.jpg_mum = string_read_number(0, token);
      printf("心跳最大值:%d\n", my_sys_file.jpg_mum);
    }
    // 已发心跳次数
    token = strtok(NULL, delimiter);
    // xt_cnt
    if (my_sys_file.system_set_ok == 0) {

      if (token != NULL) {
        my_sys_file.xt_cnt = string_read_number(0, token);
        printf("心跳次数:%d\n", my_sys_file.xt_cnt);
      }
    }

    //-------------网关号码  nodeNo
    /*
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      // strcpy(my_sys_file.my_id,
      // my_sys_file.my_id=string_read_number(0, token);
      string_read_str(i, token, (char *)my_sys_file.nodeNo);
      my_sys_file.nodeNo[8] = 0;
      printf("ID:%s-\n", my_sys_file.nodeNo);
    }
*/

    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.log_cnt = string_read_number(0, token);
      printf("日志条目:%d\n", my_sys_file.log_cnt);
    }
    //---------------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.update_clock = string_read_number(0, token);
      printf("时钟更新:%d\n", my_sys_file.update_clock);
    }
    // log_type
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.log_type = hex_read_number(0, token);
      printf("日志类型:%02X\n", my_sys_file.log_type);
    }

    // 摄像头启动时间
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      string_read_str(i, token, (char *)my_sys_file.sensorTime);
      printf("sensorTime:%s\n", my_sys_file.sensorTime);
    }
    //-----------------------------------------------
    if (my_sys_file.system_set_ok == 0) {

      // log_type
      token = strtok(NULL, delimiter);
      if (token != NULL) {
        my_sys_file.vip_ordinary_mun = string_read_number(0, token);
        printf("JPG序号:%04d\n", my_sys_file.vip_ordinary_mun);
        my_sys_file.system_set_ok = 1;
      }
    }
    //------------------单片机版本-----------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.mcuVer = string_read_number(0, token);
      printf("单片机版本号:%d\n", my_sys_file.mcuVer);
    }
    //---------------蓝牙版本号---------------------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.bleVer = string_read_number(0, token);
      printf("蓝牙版本号:%d\n", my_sys_file.bleVer);
    }
    //---------------------------------------
    //-------------电池电压----------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.voltage = string_read_number(0, token);
      printf("电池电压:%d\n", my_sys_file.voltage);
    }
    //---------------------------------------
    //--------------4G信号-----------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.signal = string_read_number(0, token);
      printf("4G信号:%d\n", my_sys_file.signal);
    }
    //---------------------------------------

    //------------------心跳--------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.heartGap = string_read_number(0, token);
      printf("心跳:%d\n", my_sys_file.heartGap);
    }
    //---------------------------------------
    //------------------累心--------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.heartCnt = string_read_number(0, token);
      printf("累心:%d\n", my_sys_file.heartCnt);
    }
    //----------强阀--------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.strongLine = string_read_number(0, token);
      printf("强阀:%d\n", my_sys_file.strongLine);
    }
    //----------强距--------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.distanceLine = string_read_number(0, token);
      printf("强距:%d\n", my_sys_file.distanceLine);
    }

    //-----------检期----------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.rdGap = string_read_number(0, token);
      printf("检期:%d\n", my_sys_file.rdGap);
    }
    //-----------加期----------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.speedGap = string_read_number(0, token);
      printf("加期:%d\n", my_sys_file.speedGap);
    }
    //---------------------------------------
    //-----------有次----------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.inCnt = string_read_number(0, token);
      printf("有次:%d\n", my_sys_file.inCnt);
    }
    //---------------------------------------
    //-----------无次----------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.outCnt = string_read_number(0, token);
      printf("无次:%d\n", my_sys_file.outCnt);
    }
    //---------------------------------------
    //-----------进延----------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.inDelay = string_read_number(0, token);
      printf("进延:%d\n", my_sys_file.inDelay);
    }
    //---------------------------------------
    //-----------补延----------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.reDelay = string_read_number(0, token);
      printf("补延:%d\n", my_sys_file.reDelay);
    }
    //---------------------------------------
    //-----------辅拍----------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.helpTake = string_read_number(0, token);
      printf("辅拍:%d\n", my_sys_file.helpTake);
    }
    //---------------------------------------
    //-----------辅延----------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.helpDelay = string_read_number(0, token);
      printf("辅延:%d\n", my_sys_file.helpDelay);
    }
    //---------------------------------------
    //-----------辅机----------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      string_read_str(i, token, (char *)my_sys_file.helpSensor);
      my_sys_file.helpSensor[8] = 0;
      printf("辅机:%s\n", my_sys_file.helpSensor);
    }
    //---------------------------------------
    //----------指示灯-------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.helpDelay = string_read_number(0, token);
      printf("辅延:%d\n", my_sys_file.helpDelay);
    }
    //---------------------------------------
    //-------打印开关---------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.print = string_read_number(0, token);
      printf("print:%d\n", my_sys_file.print);
    }
    //---------------------------------------
    //------------sim卡的CID-------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      string_read_str(i, token, (char *)my_sys_file.cardNo);
      // my_sys_file.cardNo[19] = 0;
      printf("cID:%s\n", my_sys_file.cardNo);
    }
    //---------------------------------------
    //-------最大值---------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.rdMax = string_read_number(0, token);
      printf("max:%d\n", my_sys_file.rdMax);
    }
    //---------------------------------------
    //-------最小值---------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.rdMin = string_read_number(0, token);
      printf("min:%d\n", my_sys_file.rdMin);
    }
    //-------my_sys_file.yp_on=--------------------------------
    my_sys_file.yp_on = 0;
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.yp_on = string_read_number(0, token);
      printf("yp_on:%d\n", my_sys_file.yp_on);
    }
    //-------------adc------------------------------------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      //  my_sys_file.adc = string_read_number(0, token);
      //  printf("adc:%d\n", my_sys_file.adc);
    }
    //-------------------------------
    //------------useBranch1
    // 1路开关------------------------------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.useBranch1 = string_read_number(0, token);
      printf("useBranch1:%d\n", my_sys_file.useBranch1);
    }
    //-------------------------------
    //------------useBranch1
    // 2路开关------------------------------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.useBranch2 = string_read_number(0, token);
      printf("useBranch2:%d\n", my_sys_file.useBranch2);
    }
    //-------------------------------
    //------------useBranch1
    // 2路开关------------------------------------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.photo0Delay = string_read_number(0, token);
      printf("photo0Delay:%d\n", my_sys_file.photo0Delay);
    }
    //--------------------adc阀值-------------------
    token = strtok(NULL, delimiter);
    if (token != NULL) {
      my_sys_file.adc = string_read_number(0, token);
      printf("adc:%d\n", my_sys_file.adc);
    }
    //-------------------------------

    /*


      unsigned char  heartGap;//心跳
      unsigned char  heartCnt;//累跳
      unsigned int  strongLine;// 强阀
      unsigned int  distanceLine;//距阀
      unsigned char  rdGap;// 检期
      unsigned char  speedGap;// 加期
      unsigned char  inCnt;//有次
      unsigned char  outCnt;//无次
      unsigned int  inDelay;// 进延
      unsigned int  reDelay;// 补延
      unsigned char  helpTake;//辅拍
      unsigned char  helpDelay;//辅延
      unsigned char  helpSensor[9];//
      unsigned char  deng;//指示灯
      unsigned char  resend;// 补发
      unsigned char  print;//打印开关
      unsigned char cardNo[21];
      unsigned int   rdMax;//最大值
      unsigned char  rdMin;//最小值

    */

    //------------------------------------
    /*
      my_sys_file.photoVer = file_read_ver(2);
      my_sys_file.plateVer = file_read_ver(3);
      my_sys_file.coreVer = file_read_ver(4);

    */

    //====================================================================
    king_heartbeat_status_bit = false;
  }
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

  printf("开始与串口下载数据\n");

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

  strcat(str, (char *)my_sys_file.http_ip);
  strcat(str, ",");

  //------------
  strcat(str, (char *)my_sys_file.CCLK); // 4
  strcat(str, ",");

  //--工作状态:上电开机=0, ,心跳=1,有车=2,无车=3,4=升级文件,-  source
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
  //-----------Force_processing---------------------------------------------
  sprintf(tmp, "%d,", my_sys_file.Force_processing);
  strcat(str, (char *)tmp);
  //-----心跳总量
  sprintf(tmp, "%d,", my_sys_file.jpg_mum);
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

  sprintf(tmp, "%d,", my_sys_file.add_jpg);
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
  sprintf(tmp, "%d,", my_sys_file.branch[0]);
  strcat(str, (char *)tmp);
  // my_sys_file.adc
  sprintf(tmp, "%d,", my_sys_file.adcValue);
  strcat(str, (char *)tmp);
  //------------所有待发例表------  my_sys_file.read_list_all
  sprintf(tmp, "%d,", my_sys_file.read_list_all);
  strcat(str, (char *)tmp);
  //-----------------------------------------------------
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
  char str[200];
  uint8_t i, j = 0;
  // sys_send_com_list
  // LIST_COM_SEND
  str[0] = 0;
  for (i = 0; i < LIST_COM_SEND; i++) {
    if (sys_send_com_list[i].buff[0] == '$') {
      strcat(str, (char *)sys_send_com_list[i].buff);
      j++;
    }
  }

  if (j)
    send_com(fd, str);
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
 * @return {*}
 */
int read_at(void) {

  int i;
  // int usb3_fd;
  char AT_CPIN[20];
  char AT_COPS[30];
  char AT_RNDISCALL[30];
  int position;

  usb2_fd = open_port_com("/dev/ttyUSB2");
  if (usb2_fd != -1) {
    usb4g_send_on = true;
    // AT+ RNDISCALL?  +RNDISCALL: 1
    printf("usb2_fd:%d\n", usb2_fd);
    send_com(usb2_fd, "AT+CSQ;+CPIN?;+COPS?;+RNDISCALL?");
    sleep_ms(80);
    int len = receive_com(usb2_fd, ATPORT);
    if (len) {

      printf("%s\r\n", ATPORT);
      /*
 +CPIN: READY

 +CSQ: 22,99

 460113865270951

 +COPS: 0,2,"46011",7

      */

      position = findString(ATPORT, "+CSQ: ");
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
        strcpy((char *)my_sys_file.CSQ, tmpp3);

        printf("CSQ:%s\n", my_sys_file.CSQ);
      }

      //+CPIN: READY
      position = findString(ATPORT, "+CPIN: ");
      if (position != -1) {

        char tmpp3[21];
        int tm_len = 0;
        i = position + 7;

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
        printf("CPIN:%s\n", AT_CPIN);
      }
      //+RNDISCALL: 1
      position = findString(ATPORT, "+RNDISCALL: ");
      if (position != -1) {

        char tmpp3[31];
        int tm_len = 0;
        i = position + 12;

        for (tm_len = 0; tm_len < 30; tm_len++) {
          tmpp3[tm_len] = 0;
        }

        for (tm_len = 0; tm_len < 30; tm_len++) {
          if (ATPORT[i] < ' ')
            break;
          tmpp3[tm_len] = ATPORT[i++];
          tmpp3[tm_len + 1] = 0;
        }
        strcpy((char *)AT_RNDISCALL, tmpp3);
        printf("RNDISCALL:%s\n", AT_RNDISCALL);
      }

      //-----------+COPS:
      // 0,2,"46011",7------------------------------------------
      position = findString(ATPORT, "+COPS: ");
      if (position != -1) {

        char tmpp3[31];
        int tm_len = 0;
        i = position + 7;

        for (tm_len = 0; tm_len < 31; tm_len++) {
          tmpp3[tm_len] = 0;
        }

        for (tm_len = 0; tm_len < 30; tm_len++) {
          if (ATPORT[i] < ' ')
            break;
          tmpp3[tm_len] = ATPORT[i++];
          tmpp3[tm_len + 1] = 0;
        }
        strcpy((char *)AT_COPS, tmpp3);
        // 0,2,"46011",7
        if (tm_len > 12) {
          printf("$COPS:%s\n", AT_COPS);

          char tmpp2[200];

          //------------------------------------------------
          strcpy(tmpp2, "$R,CPIN:");
          strcat(tmpp2, AT_CPIN);
          strcat(tmpp2, ";$R,COPS:");
          strcat(tmpp2, (char *)AT_COPS);
          strcat(tmpp2, ";$R,CSQ:");
          strcat(tmpp2, (char *)my_sys_file.CSQ);
          strcat(tmpp2, ";$RRNDISCALL:");
          strcat(tmpp2, (char *)AT_RNDISCALL);
          strcat(tmpp2, ";\r\n");

          if (com_send_on == false) {
            send_com(fd, tmpp2);
            //-------------------------------------------
            usb4g_send_on = false;
            return true;
          } else {

            usb4g_send_on = false;
            return false;
          }
        }
      }
    }

    //
  }
  usb4g_send_on = false;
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
  // int usb2_fd
  usb2_fd = open_port_com("/dev/ttyUSB2");
  if (usb2_fd != -1) {
    usb4g_send_on = true;
    //-----------------------
    printf("usb2_fd:%d\n", usb2_fd);
    //------------------------------------------------------
    send_com(usb2_fd, "AT+BJCCLK?;+CSQ;+ICCID");
    sleep_ms(30);
    len = receive_com(usb2_fd, ATPORT);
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

        printf("#ICCID:%s\n", my_sys_file.cardNo);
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

    //+CSQ: 19,99

    if (my_sys_file.CSQ[0] == 0) {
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
        strcpy((char *)my_sys_file.CSQ, tmpp3);

        printf("CSQ:%s\n", my_sys_file.CSQ);
      }
    }
    /*
    取时钟
   +BJCCLK: "24/07/31,17:20:10"

   +ICCID: 89861123214091661585

    OK


    */

    int position = findString(ATPORT, "+BJCCLK: \"");
    if (position != -1) {

      i = position + 10;
      int tmp_len = 0;
      char tmpp[30];
      char tmpp2[50];
      tmpp[tmp_len++] = '2';
      tmpp[tmp_len++] = '0';

      for (; tmp_len < 24; tmp_len++) {
        if (ATPORT[i] == '+')
          break;
        tmpp[tmp_len] = ATPORT[i++];
        tmpp[tmp_len + 1] = 0;
      }
      // date -s "2022-01-01 12:30:00"
      tmpp[4] = '-';
      tmpp[7] = '-';
      tmpp[10] = ' ';
      tmpp[19] = 0;

      printf("BLK:%s\r\n", tmpp);
      // send_com(fd, tmpp);
      if (tmpp[2] == '7' && tmpp[3] == '0') {
        i = 0;
      } else {
        strcpy(tmpp2, "$R,CLK:");
        strcat(tmpp2, tmpp);
        strcat(tmpp2, ";$R,CID:");
        strcat(tmpp2, (char *)my_sys_file.cardNo);
        strcat(tmpp2, ";$R,CSQ:");
        strcat(tmpp2, (char *)my_sys_file.CSQ);

        strcat(tmpp2, ";\r\n");
        send_com(fd, tmpp2);
        /*
            i = 0;
            my_sys_file.CCLK[i++] = tmpp[2];
            my_sys_file.CCLK[i++] = tmpp[3];

            my_sys_file.CCLK[i++] = tmpp[5];
            my_sys_file.CCLK[i++] = tmpp[6];

            my_sys_file.CCLK[i++] = tmpp[8];
            my_sys_file.CCLK[i++] = tmpp[9];
            //----------------------------------------------------
            my_sys_file.CCLK[i++] = tmpp[11];
            my_sys_file.CCLK[i++] = tmpp[12];

            my_sys_file.CCLK[i++] = tmpp[14];
            my_sys_file.CCLK[i++] = tmpp[15];

            my_sys_file.CCLK[i++] = tmpp[17];
            my_sys_file.CCLK[i++] = tmpp[18];
            my_sys_file.CCLK[i++] = 0;

            char tmpp2[40];
            strcpy(tmpp2, "date -s \"");
            strcat(tmpp2, tmpp);
            strcat(tmpp2, "\"\n");
            printf("stt cclk:%s\n", tmpp2);

            */
        // system(tmpp2);
        close(usb2_fd);
        usb4g_send_on = false;
        my_sys_file.update_clock = 0;
        sleep_ms(30);

        return 0;
      }
    }
  }
  // 串口号不对,或模块 没有回应,直接退出
  else {
    close(usb2_fd);
    return -1;
  }

  // sleep_ms(500);

  //   printf("@usb2_fd error\n");

  close(usb2_fd);
  usb4g_send_on = false;
  return -1;
}

/**
 * @description:
 * @event:
 * @return {*}
 */
uint8_t com_read_system(void) {

  // 每次只能发送一次,其它排队

  // 心跳处理成功
  if (my_com_buff[com_up_xt_ok].bit == true) //
  {

    // 发送
    if (my_com_buff[com_up_xt_ok].wr_rd == true) {

      send_com(fd, my_com_buff[com_up_xt_ok].buff);
      my_com_buff[com_up_xt_ok].wr_rd = false;
      my_com_buff[com_up_xt_ok].cnt = 0;
    }

    // 读取
    if (my_com_buff[com_up_xt_ok].wr_rd == false) {

      sleep_ms(1);
      my_com_buff[com_up_xt_ok].cnt++;
      if (my_com_buff[com_up_xt_ok].cnt > 90) {
        my_com_buff[com_up_xt_ok].cnt = 0;
        my_com_buff[com_up_xt_ok].wr_rd = true;

        int len = receive_com(fd, ATPORT);
        if (len > 3) {

          uint16_t i = 0; //$P,OK;\n\r
          if (ATPORT[i] == '$' && ATPORT[i + 1] == 'P' &&
              ATPORT[i + 2] == ',' && ATPORT[i + 3] == 'O' &&
              ATPORT[i + 4] == 'K') {

            my_com_buff[com_up_xt_ok].bit = false;
            my_com_buff[com_up_xt_ok].ok = true;
            return true;

            //  printf("接收内容:%d,%s\r\n", len,ATPORT);
          }
        } else {
          printf("xt-无应答\n");
        }
      }
    }
    return false;
  }

  // com_up_ys_ok
  // 补拍处理成功
  if (my_com_buff[com_up_ys_ok].bit == true) //
  {

    // 发送
    if (my_com_buff[com_up_ys_ok].wr_rd == true) {

      send_com(fd, my_com_buff[com_up_ys_ok].buff);
      my_com_buff[com_up_ys_ok].wr_rd = false;
      my_com_buff[com_up_ys_ok].cnt = 0;
    }

    // 读取
    if (my_com_buff[com_up_ys_ok].wr_rd == false) {

      sleep_ms(1);
      my_com_buff[com_up_ys_ok].cnt++;
      if (my_com_buff[com_up_ys_ok].cnt > 200) {
        my_com_buff[com_up_ys_ok].cnt = 0;
        my_com_buff[com_up_ys_ok].wr_rd = true;

        int len = receive_com(fd, ATPORT);
        if (len > 3) {

          uint16_t i = 0; //$P,OK;\n\r
          if (ATPORT[i] == '$' && ATPORT[i + 1] == 'P' &&
              ATPORT[i + 2] == ',' && ATPORT[i + 3] == 'O' &&
              ATPORT[i + 4] == 'K') {

            my_com_buff[com_up_ys_ok].bit = false;
            my_com_buff[com_up_ys_ok].ok = true;
            return true;
          }
        } else {
          //   printf("xt-无应答\n");
        }
      }
    }
    return false;
  }

  // 串口上电读取参数功能:
  if (my_com_buff[com_sys_read].bit == true) // 串口允许
  {

    // 发送
    if (my_com_buff[com_sys_read].wr_rd == true) {

      printf("串口读取参数\n");
      send_com(fd, "$R,READ?");
      my_com_buff[com_sys_read].wr_rd = false;
      my_com_buff[com_sys_read].cnt = 0;
    }

    // 读取
    if (my_com_buff[com_sys_read].wr_rd == false) {

      sleep_ms(1);
      my_com_buff[com_sys_read].cnt++;
      if (my_com_buff[com_sys_read].cnt > 200) {
        my_com_buff[com_sys_read].cnt = 0;
        my_com_buff[com_sys_read].wr_rd = true;

        my_com_buff[com_sys_read].max++;

        int len = receive_com(fd, ATPORT);
        if (len > 100) {

          printf("%s\r\n", ATPORT);
          int j = com_read_parameter(ATPORT);
          if (j == true) {
            my_com_buff[com_sys_read].bit = false;
            my_com_buff[com_sys_read].ok = true;

            //  my_com_buff[com_sys_read].wr_rd=false;

            return true;
          } else
            return false;
        } else {
          //  printf("单片机无应答\n");
        }
      }
    }

    return false;
  }

  //---------------打开4G网络-----------------------------------------------------------------------
  // 串口上电读取参数功能:
  if (my_com_buff[com_4g_on].bit == true) //
  {

    // 发送
    if (my_com_buff[com_4g_on].wr_rd == true) {

      printf("4G网络开启\n");
      send_com(fd, "$R,G4ON;\n");
      my_com_buff[com_4g_on].wr_rd = false;
      my_com_buff[com_4g_on].cnt = 0;
      io_main(MCU_4G_GPIO, false);
    }

    // 读取
    if (my_com_buff[com_4g_on].wr_rd == false) {

      sleep_ms(1);
      my_com_buff[com_4g_on].cnt++;
      if (my_com_buff[com_4g_on].cnt > 400) {
        my_com_buff[com_4g_on].cnt = 0;
        my_com_buff[com_4g_on].wr_rd = true;

        int len = receive_com(fd, ATPORT);
        if (len > 3) {

          //

          uint16_t i = 0;
          if (ATPORT[i] == '$' && ATPORT[i + 1] == 'Y' &&
              ATPORT[i + 2] == ',' && ATPORT[i + 3] == '4' &&
              ATPORT[i + 4] == 'G' && ATPORT[i + 5] == '=' &&
              ATPORT[i + 6] == 'O' && ATPORT[i + 7] == 'K') {

            my_com_buff[com_4g_on].bit = false;
            my_com_buff[com_4g_on].ok = true;
            return true;

            printf("接收内容:%d,%s\r\n", len, ATPORT);
            //   printf("接收开始:%d\n", len);
          }
        } else {
          printf("4G无应答\n");
        }
      }
    }
    return false;
  }
  //---------------------------------

  //------------------当前指令完成-------------------------------
  if (my_com_buff[com_jpg_set_ok].bit == true) // 串口允许
  {

    // 发送
    if (my_com_buff[com_jpg_set_ok].wr_rd == true) {

      printf("JPG存储完成 \n");
      send_com(fd, my_com_buff[com_jpg_set_ok].buff);
      my_com_buff[com_jpg_set_ok].wr_rd = false;
      my_com_buff[com_jpg_set_ok].cnt = 0;
    }

    // 读取
    if (my_com_buff[com_jpg_set_ok].wr_rd == false) {

      sleep_ms(1);
      my_com_buff[com_jpg_set_ok].cnt++;
      if (my_com_buff[com_jpg_set_ok].cnt > 400) {
        my_com_buff[com_jpg_set_ok].cnt = 0;
        my_com_buff[com_jpg_set_ok].wr_rd = true;

        int len = receive_com(fd, ATPORT);
        if (len > 3) {

          uint16_t i = 0; //$J,OK;\n\r
          if (ATPORT[i] == '$' && ATPORT[i + 1] == 'J' &&
              ATPORT[i + 2] == ',' && ATPORT[i + 3] == 'O' &&
              ATPORT[i + 4] == 'K') {

            my_com_buff[com_jpg_set_ok].bit = false;
            my_com_buff[com_jpg_set_ok].ok = true;
            //   printf("收到应答 \n");
            return true;
          }
        } else {
          printf("jpg无应答\n");
        }
      }
    }
    return false;
  }

  //-------------- 4G ip  正常，可以进行网络发送- ---------------------
  if (my_com_buff[com_4G_ip_ok].bit == true) // 串口允许
  {

    // 发送
    if (my_com_buff[com_4G_ip_ok].wr_rd == true) {

      printf("4G IP 状态下发 \n");
      send_com(fd, my_com_buff[com_4G_ip_ok].buff);
      my_com_buff[com_4G_ip_ok].wr_rd = false;
      my_com_buff[com_4G_ip_ok].cnt = 0;
    }

    // 读取
    if (my_com_buff[com_4G_ip_ok].wr_rd == false) {

      sleep_ms(1);
      my_com_buff[com_4G_ip_ok].cnt++;
      if (my_com_buff[com_4G_ip_ok].cnt > 400) {
        my_com_buff[com_4G_ip_ok].cnt = 0;
        my_com_buff[com_4G_ip_ok].wr_rd = true;

        int len = receive_com(fd, ATPORT);
        if (len > 3) {

          uint16_t i = 0; //$,OK;\n\r
          if (ATPORT[i] == '$' && ATPORT[i + 1] == 'G' &&
              ATPORT[i + 2] == ',' && ATPORT[i + 3] == 'O' &&
              ATPORT[i + 4] == 'K') {

            my_com_buff[com_4G_ip_ok].bit = false;
            my_com_buff[com_4G_ip_ok].ok = true;
            printf("收到应答 \n");
            return true;
          }
        } else {
          //  printf("G IP无应答\n");
        }
      }
    }
    return false;
  }

  //------------发送http后应答处理----

  //  -------------------------------------
  if (my_com_buff[com_up_inout_ok].bit == true) //
  {

    // 发送
    if (my_com_buff[com_up_inout_ok].wr_rd == true) {

      send_com(fd, my_com_buff[com_up_inout_ok].buff);
      my_com_buff[com_up_inout_ok].wr_rd = false;
      my_com_buff[com_up_inout_ok].cnt = 0;
    }

    // 读取
    if (my_com_buff[com_up_inout_ok].wr_rd == false) {

      sleep_ms(1);
      my_com_buff[com_up_inout_ok].cnt++;
      if (my_com_buff[com_up_inout_ok].cnt > 400) {
        my_com_buff[com_up_inout_ok].cnt = 0;
        my_com_buff[com_up_inout_ok].wr_rd = true;

        int len = receive_com(fd, ATPORT);
        if (len > 3) {

          uint16_t i = 0; //$V,OK;\n\r
          if (ATPORT[i] == '$' && ATPORT[i + 1] == 'V' &&
              ATPORT[i + 2] == ',' && ATPORT[i + 3] == 'O' &&
              ATPORT[i + 4] == 'K') {

            my_com_buff[com_up_inout_ok].bit = false;
            my_com_buff[com_up_inout_ok].ok = true;

            return true;

            //   printf("接收内容:%d,%s\r\n", len,ATPORT);
          }
        } else {
          printf("in_out无应答\n");
        }
      }
    }
    return false;
  }

  //  -------------------------------------
  if (my_com_buff[com_send_inout_ok].bit == true) //
  {

    // 发送
    if (my_com_buff[com_send_inout_ok].wr_rd == true) {

      send_com(fd, my_com_buff[com_send_inout_ok].buff);
      my_com_buff[com_send_inout_ok].wr_rd = false;
      my_com_buff[com_send_inout_ok].cnt = 0;
    }

    // 读取
    if (my_com_buff[com_send_inout_ok].wr_rd == false) {

      sleep_ms(1);
      my_com_buff[com_send_inout_ok].cnt++;
      if (my_com_buff[com_send_inout_ok].cnt > 400) {
        my_com_buff[com_send_inout_ok].cnt = 0;
        my_com_buff[com_send_inout_ok].wr_rd = true;

        int len = receive_com(fd, ATPORT);
        if (len > 3) {

          uint16_t i = 0; //$V,OK;\n\r
          if (ATPORT[i] == '$' && ATPORT[i + 1] == 'V' &&
              ATPORT[i + 2] == ',' && ATPORT[i + 3] == 'O' &&
              ATPORT[i + 4] == 'K') {

            my_com_buff[com_send_inout_ok].bit = false;
            my_com_buff[com_send_inout_ok].ok = true;
            return true;

            //   printf("接收内容:%d,%s\r\n", len,ATPORT);
          }
        } else {
          printf("inout无应答\n");
        }
      }
    }
    return false;
  }

  //-------------- 心跳数据发送成功-------------------------------------
  if (my_com_buff[com_send_xt_ok].bit == true) //
  {

    // 发送
    if (my_com_buff[com_send_xt_ok].wr_rd == true) {

      send_com(fd, my_com_buff[com_send_xt_ok].buff);
      my_com_buff[com_send_xt_ok].wr_rd = false;
      my_com_buff[com_send_xt_ok].cnt = 0;
    }

    // 读取
    if (my_com_buff[com_send_xt_ok].wr_rd == false) {

      sleep_ms(1);
      my_com_buff[com_send_xt_ok].cnt++;
      if (my_com_buff[com_send_xt_ok].cnt > 400) {
        my_com_buff[com_send_xt_ok].cnt = 0;
        my_com_buff[com_send_xt_ok].wr_rd = true;

        int len = receive_com(fd, ATPORT);
        if (len > 3) {

          uint16_t i = 0; //$P,OK;\n\r
          if (ATPORT[i] == '$' && ATPORT[i + 1] == 'P' &&
              ATPORT[i + 2] == ',' && ATPORT[i + 3] == 'O' &&
              ATPORT[i + 4] == 'K') {

            my_com_buff[com_send_xt_ok].bit = false;
            my_com_buff[com_send_xt_ok].ok = true;

            return true;

            //  printf("接收内容:%d,%s\r\n", len,ATPORT);
          }
        } else {
          printf("xt无应答\n");
        }
      }
    }
    return false;
  }
  //------------------------------------------------------------------------------------

  //-------------- jpg文件名序号-------------------------------------
  if (my_com_buff[com_file_name_mun_ok].bit == true) //
  {

    // 发送
    if (my_com_buff[com_file_name_mun_ok].wr_rd == true) {

      send_com(fd, my_com_buff[com_file_name_mun_ok].buff);
      my_com_buff[com_file_name_mun_ok].wr_rd = false;
      my_com_buff[com_file_name_mun_ok].cnt = 0;
    }

    // 读取
    if (my_com_buff[com_file_name_mun_ok].wr_rd == false) {

      sleep_ms(1);
      my_com_buff[com_file_name_mun_ok].cnt++;
      if (my_com_buff[com_file_name_mun_ok].cnt > 400) {
        my_com_buff[com_file_name_mun_ok].cnt = 0;
        my_com_buff[com_file_name_mun_ok].wr_rd = true;

        int len = receive_com(fd, ATPORT);
        if (len > 3) {

          uint16_t i = 0; //$F,OK;\n\r
          if (ATPORT[i] == '$' && ATPORT[i + 1] == 'F' &&
              ATPORT[i + 2] == ',' && ATPORT[i + 3] == 'O' &&
              ATPORT[i + 4] == 'K') {

            my_com_buff[com_file_name_mun_ok].bit = false;
            my_com_buff[com_file_name_mun_ok].ok = true;
            return true;

            //  printf("接收内容:%d,%s\r\n", len,ATPORT);
          }
        } else {
          printf("jpg无应答\n");
        }
      }
    }
    return false;
  }
  //------------------------------------------------------------------------------------

  //--------------车牌分析结果发送---------------------------
  if (my_com_buff[com_plate_ok].bit == true) //
  {

    // 发送
    if (my_com_buff[com_plate_ok].wr_rd == true) {

      send_com(fd, my_com_buff[com_plate_ok].buff);
      my_com_buff[com_plate_ok].wr_rd = false;
      my_com_buff[com_plate_ok].cnt = 0;
    }

    // 读取
    if (my_com_buff[com_plate_ok].wr_rd == false) {

      sleep_ms(1);
      my_com_buff[com_plate_ok].cnt++;
      if (my_com_buff[com_plate_ok].cnt > 400) {
        my_com_buff[com_plate_ok].cnt = 0;
        my_com_buff[com_plate_ok].wr_rd = true;

        int len = receive_com(fd, ATPORT);
        if (len > 3) {

          uint16_t i = 0; //$P,OK;\n\r
          if (ATPORT[i] == '$' && ATPORT[i + 1] == 'P' &&
              ATPORT[i + 2] == ',' && ATPORT[i + 3] == 'O' &&
              ATPORT[i + 4] == 'K') {

            my_com_buff[com_plate_ok].bit = false;
            my_com_buff[com_plate_ok].ok = true;
            return true;

            //  printf("接收内容:%d,%s\r\n", len,ATPORT);
          }
        } else {
          printf("pl无应答\n");
        }
      }
    }
    return false;
  }

  //----------- -9条记录表-------------------
  if (my_com_buff[com_9p_list_ok].bit == true) //
  {

    // 发送
    if (my_com_buff[com_9p_list_ok].wr_rd == true) {

      send_com(fd, my_com_buff[com_9p_list_ok].buff);
      my_com_buff[com_9p_list_ok].wr_rd = false;
      my_com_buff[com_9p_list_ok].cnt = 0;
    }

    // 读取
    if (my_com_buff[com_9p_list_ok].wr_rd == false) {

      sleep_ms(1);
      my_com_buff[com_9p_list_ok].cnt++;
      if (my_com_buff[com_9p_list_ok].cnt > 400) {
        my_com_buff[com_9p_list_ok].cnt = 0;
        my_com_buff[com_9p_list_ok].wr_rd = true;

        int len = receive_com(fd, ATPORT);
        if (len > 3) {

          uint16_t i = 0; //$L,OK;\n\r
          if (ATPORT[i] == '$' && ATPORT[i + 1] == 'L' &&
              ATPORT[i + 2] == ',' && ATPORT[i + 3] == 'O' &&
              ATPORT[i + 4] == 'K') {

            my_com_buff[com_9p_list_ok].bit = false;
            my_com_buff[com_9p_list_ok].ok = true;
            return true;

            //  printf("接收内容:%d,%s\r\n", len,ATPORT);
          }
        } else {
          printf("9p无应答\n");
        }
      }
    }
    return false;
  }
  //------------------------------------------------------------------------------------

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

      // 查询拍照文件是否运行完成,
      if (find_str_size("/tmp/snap.yuv") > 3000000) {
        // 查询使用文件 是否正常
        strcpy(str, "ls /tmp/mnt/sdcard/jz");
        timer_r();
        printf("%s\n ", str);

        i = find_directory_file(str, "sample-plateRec");
        if (i == true) {

          timer_r();
          printf("find sample-plateRec\n");

          //   查询YUV文件是否存在, 如果在, 调用识别软件进行软件识别
          if (path_set() == 0) {
            strcpy(str, "ls /tmp/");
            i = find_directory_file(str, "snap.yuv");
            if (i == true) {

              timer_r();
              printf("find snap.yuv\n");

              // sleep_ms(50);
              system("bootup_timer AI-st >> /tmp/bootup_time");

              system("./sample-plateRec >>/tmp/plateRec.log &");
              //    send_com(fd, "$R,AI=0;\n"); // ai分析开始
              //  timer_r();
              // gettimeofday(&end_time, NULL);

              my_sys_file.photoVer = file_read_ver(2);
              my_sys_file.plateVer = file_read_ver(3);
              my_sys_file.coreVer = file_read_ver(4);
              //   my_sys_file.mainVer=   atoi(VER);
              //      sleep_ms(1);
              printf("VER:%d,%d,%d\n", my_sys_file.photoVer,
                     my_sys_file.plateVer, my_sys_file.coreVer);
              return true;

            } else {

              send_com(fd, "$R,AI=2\n"); // ai分析开始
            }
          }
        }
      }
    }
  }

  //---------------------------------------------------------
  return false;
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

int main(int argc, char *argv[]) {
  int i, cmt = 90;

  uint8_t net_error = 0;

  uint8_t usb_drivers_set = 0;
  //  uint8_t cclk_read_bit = 0;

  int time_cnt = 0;
  int cclk_set_timer = 0;

  // char str[40];

  // struct timeval start_time;
  // struct timeval time_2;
  // struct timeval end_time;
  // 车牌识别软件是否运行,
  uint8_t snap_yuv_on = false;
  uint8_t result_read = 0;

  uint8_t G4_NET_ON = false;

  pthread_t tid = 0;
  // 倒计时器
  uint16_t timer_plate = 1000;

  uint8_t result_bit = false;
  //--

  //------------------------
  uint16_t http_send_cnt = 0;

  // struct IMPISPEVAttr  attr;

  // IMP_ISP_Tuning_GetEVAttr(attr);
  system("bootup_timer yuv-up >> /tmp/bootup_time");

  // int a;
  my_sys_file.new_on_state = 0;
  my_sys_file.parameter_save = 0;
  RJ45_net_ok = 0;
  // 第二个线程序
  pthread_create(&tid, NULL, thread_func, NULL);

  // 打印当前时间
  // gettimeofday(&start_time, NULL);  timer_r();

  // printf("s: %ld, ms: %ld\n", start_time.tv_sec,
  //       (start_time.tv_sec * 1000 + start_time.tv_usec / 1000));
  fd = open_port_com("/dev/ttyS0");
  // SoftVersion
  // printf("软件版本: %s,生成时间: %s %s\n", &SoftVersion,__DATE__,__TIME__);

  // 读取参数
  // io_main(MCU_4G_GPIO);
  //-----------------
  my_gc_list_read.branchNo = 0;
  my_sys_file.system_set_ok = 0;
  my_com_buff[com_sys_read].bit = true;
  my_com_buff[com_sys_read].wr_rd = true;
  my_com_buff[com_sys_read].ok = false;
  my_sys_file.http_start_send = 0;
  //-----------------4G网络关闭---------
  my_com_buff[com_4g_on].bit = false;
  my_com_buff[com_4g_on].wr_rd = true;
  my_com_buff[com_4g_on].ok = false;
  //-----------------------------------
  my_sys_file.exit_ok = 0;
  //-----------
  my_sys_file.read_list_all = 0;
  //
  printf("update on %s at %s\n", __DATE__, __TIME__);

  //  Upgrade_Curl();
  // Upgrade_Curl(1,"http://test.sutongiot.com:17102/api/park/shaoxie?","main","04");

  // read_file_txt_base64();

  // system("cp /tmp/mnt/sdcard/snap1.yuv /tmp/snap.yuv");
  // system("cd /tmp/mnt/sdcard/jz");
  snap_yuv_on = snap_read();
  // system("/tmp/mnt/sdcard/fsck2.sh > fsck2.log 2>&1 &");
  system("/tmp/mnt/sdcard/fsck2.sh   &");
  // system("./sample-plateRec >>/tmp/plateRec.log &");
  //-----------------------------------------------

  //-读取参数配置----------------------
  // my_ip_set=read_sys_file();
  // read_sys_file(&my_sys_file, "/tmp/mnt/sdcard/sys.ini");

  my_sys_file.plate_send = 0;
  my_sys_file.plate_state = 0;
  // my_sys_file.log_save=1;

  my_sys_file.http_error = 0;
  my_sys_file.http_ok = 0;
  my_sys_file.http_start_send = 0;
  http_send_cnt = 300; // 800ms
                       // send_com(fd, "$R,V=01\n\r");
                       // sleep_ms(50);
                       // 禁止启动识别程序
                       // file_mcu_update("/tmp/mnt/sdcard/sample-Encoder-123");
                       // usb_find_read();

  //-------------读取参数----------------------

  //io_main(MCU_4G_GPIO, true);
  cmt = 100;
  while (cmt--) {

    sleep_ms(100);

    if (my_com_buff[com_sys_read].ok == true) {
      break;
    }
    if (snap_yuv_on == false)
      snap_yuv_on = snap_read();
    // io_main(MCU_4G_GPIO,true);
  }

//------------------------------------------------------------------
#if USB_ON
  // 自动挂载usb驱动
  if (usb_drivers_set == 0) {
    if (usb_find_read() == 0) {
      system("usb4g.sh &");
    }

    usb_drivers_set = 1;
  }
#endif
  //-------------------------------------------------
  //--------------清除上次状态--------------------------------
  if (my_com_buff[com_sys_read].ok == true) {
    my_com_buff[com_sys_read].ok = false;
  }
  //------------------------------------------
  //  my_sys_file.source = 32;
  // my_sys_file.video = 2;

  // 31 32 33 34 35 36  烧写文件
  if (my_sys_file.source > 30 && my_sys_file.source < 45) {

    my_com_buff[com_sys_read].bit = false;

    printf("开始下载\n");

    char str_a[8];
    char str_b[8];

    // st:{"msg":"未知错误","code":500,"err":500,"success":false}
    if (my_sys_file.source == 31) {
      strcpy(str_a, "main");
    } else if (my_sys_file.source == 32) {
      strcpy(str_a, "ai");
    } else if (my_sys_file.source == 33) {
      strcpy(str_a, "take");
    } else if (my_sys_file.source == 34) {
      strcpy(str_a, "plate");
    } else if (my_sys_file.source == 35) {
      strcpy(str_a, "core");
    }
    if(my_sys_file.video<100){

        sprintf(str_b, "%02d", my_sys_file.video);
        str_b[2] = 0;
    }
      
    else   {
        sprintf(str_b, "%03d", my_sys_file.video);
        str_b[3] = 0;
    }

    

    // 开启4G网络并联网
    G4_NET_ON = true;
    cmt = 6000;
    while (cmt--) {

      sleep_ms(2);
      i = 0;
      if (net_4G_ok == false) {
        i = usb_read(); // 读取USB口是否有设备插入
      }
      //--------------------------------------------
      if (i == 0) {
        net_error = 0;
        if (net_4G_ok == false) {
          //     timer_r();
          // printf("ls /dev/tty*\n");
          i = my_ip_set(); // 设置本机ip
          if (i == 0 && bit_4g_on == true) {
            printf("4G正常\n");
            // io低电平
            io_main(MCU_4G_GPIO, false);

            //     my_com_buff[com_4G_ip_ok].bit = true;
            // my_com_buff[com_4G_ip_ok].wr_rd = true;
            //  my_com_buff[com_4G_ip_ok].ok = false;
            //    strcpy(my_com_buff[com_4G_ip_ok].buff, "$R,4GIP=OK;\n");
            send_com(fd, "$R,4GIP=OK;\n");
            timer_read_4g_cnt = 0;
            timer_read_4g_on = true;
            net_4G_ok = true;
            break;
          }
        }
      } else {
        net_error++;
        if (net_error >= 20) {
          net_4G_ok = false;
          net_error = 0;
        }
      } 
      //--------------------------------------
      // 如果4G没有打开 通知4G运行
      if (G4_NET_ON == true) {

        G4_NET_ON = false; // 防止连续发送

        if (bit_4g_on == false) // 如果4G已打开,不需要再次打开
        {
          my_com_buff[com_4g_on].bit = true;
          my_com_buff[com_4g_on].wr_rd = true;
          my_com_buff[com_4g_on].ok = false;
          bit_4g_on = true;
          printf("4G 电源打开\n");
        }
      }
    }
    my_com_buff[com_4g_on].bit = false;
    printf("开始下载\n");

    //加载配置
      char tmp[100];
      //
  strcpy(tmp, (char *)my_sys_file.http_ip);
  strcat(tmp, "/park/shaoxie?");
//  i = Upgrade_Curl(1, "http://test.sutongiot.com:17105/api/park/shaoxie?",
 i = Upgrade_Curl(1, tmp, 
                     str_a, str_b);
    if (i) {
      printf("下载成功\n");

      read_file_txt_base64();
    

      cmt = 8000;
      while (cmt--) {
        timer_read_4g_cnt = 0;

        // 查询 update.zip 文件是否存在,
        //  查询拍照文件是否运行完成,
        if (find_str_size("/tmp/tf/update.zip")) {
          printf("解压 update.zip\n");
          send_com(fd, "$R,UP=2\n"); // ai分析开始
          system("/tmp/mnt/sdcard/zip.sh");
          sleep_ms(500);
          system("rm  /tmp/tf/update.zip");
          sleep_ms(10);
        }
        // 查询升级文件 是否存在
        if (find_str_size("/tmp/tf/bin/update.log")) {
          //  up_sj=1;
          printf("找到 update.log文件 \n");
          system("rm /tmp/tf/bin/update.log");
// 33 34 35 
          if (my_sys_file.source == 32) {
            //AI版本
            printf("up.sh运行\n");
            send_com(fd, "$R,UP=3\n");
            sleep_ms(100);
            system("/tmp/tf/bin/up.sh&");
            sleep_ms(80);
            system("bootup_timer $R,UP_end>> /tmp/bootup_time");
            send_com(fd, "$R,UP=8\n");
           // return 1;

          } else if (my_sys_file.source == 33||my_sys_file.source == 34 || my_sys_file.source == 35) {
           //识别版本, 内核版本
            printf("up.sh运行\n");
            send_com(fd, "$R,UP=3\n");
            sleep_ms(100);
            system("/tmp/tf/bin/up.sh&");  
            send_com(fd, "$R,UP=7\n");
          //  return 1;
            sleep_ms(300);
          }
          else {

            printf("up.sh运行\n");
            send_com(fd, "$R,UP=3\n");
            system("/tmp/tf/bin/up.sh&");
            sleep_ms(200);
            send_com(fd, "$R,UP=4\n\n");
            sleep_ms(300);
            sleep_ms(300);
            
           
          }

          //
        }
        // 程序升级成功
        if (find_str_size("/tmp/up.log")) {

          printf("读取 up.log 文件 \n");
          if (my_sys_file.source != 31) // 不是单片机程序
          {                             //   下载完成
            send_com(fd, "$R,UP=9\n");  //
            sleep_ms(10);
            break;
          } else {
            // 进行mcu通信
            file_mcu_update("/tmp/tf/bin/SUTONG_SENSOR_LG_A_VXX.bin");
            break;
          }
        }

        sleep_ms(2);
        if (time_cnt++ > 300) {
          time_cnt = 0;
          timer_r();
          printf("@timer\n");
        }
      }
    }
     else

      send_com(fd, "$R,UP=8\n"); //

    system("rm -rf /tmp/tf/bin/*");

    
  }

  

 
  printf("退出\n");

  // 第一次上电更新时间源
  if (my_sys_file.update_clock && usb4g_send_on == false) {

    if (cclk_read_set() == 0) {
    }
  }
  // write_parameter_file();
  system("pkill -f udhcpc"); // 关闭udhcpc进程

  /*
      if (my_sys_file.parameter_save)
      {

          write_parameter_file();
          system("sync"); // 写入sd卡
      }
  */
  // write_parameter_file();
  // system("sync"); // 写入sd卡
  // sleep_ms(200);

  //   my_sys_file.aiVer=    file_read_ver(1);
  // 读取所有例表
  my_sys_file.read_list_all = read_all_list_send("/tmp/tf/ordinary.csv");
  my_sys_file.photoVer = file_read_ver(2);
  my_sys_file.plateVer = file_read_ver(3);
  my_sys_file.coreVer = file_read_ver(4);
  //------------------------------------------------------------

   system("sync"); // 写入sd卡
  com_set_parameter(fd);
  
  // sleep_ms(3000);

  pthread_cancel(tid);

  // gettimeofday(&end_time, NULL);
  /* printf("s: %ld, ms: %ld\n", start_time.tv_sec,
          (end_time.tv_sec * 1000 + end_time.tv_usec / 1000) -
              (start_time.tv_sec * 1000 + start_time.tv_usec / 1000));
 */
  close(fd);
  return 1;
}

/*
第二个线程序
*/

void *thread_func(void *arg) {
  pthread_t tid = 0;
  uint8_t usb4g_read = false;
  // uint32_t i=0;
  //  int tmp_time;
  //  int find_tf_bit;
  tid = pthread_self();
  printf("sub tid:%ld in sub thread\n", tid);
  timer_read_4g_cnt = 0;
  while (1) {
    // 实时处理 串口下行状态
    com_read_system();

    //------------------------------------------------------------

    // 心跳结束
    if (my_com_buff[com_up_xt_ok].ok == true) { // 进行再次查询
      my_com_buff[com_up_xt_ok].ok = false;
      if (my_sys_file.http_start_send == 0)
        my_sys_file.exit_ok = 1;
      /*
            my_com_buff[com_sys_read].bit = true;
            my_com_buff[com_sys_read].wr_rd = true;
            my_com_buff[com_sys_read].ok = false;
          */
    }

    //-------------------------------------// 进行再次查询----------------
    /*if (my_com_buff[com_up_inout_ok].ok == true) {
      my_com_buff[com_up_inout_ok].bit = false;
      my_com_buff[com_up_inout_ok].ok = false;
      //-----------------------------------------------
      my_com_buff[com_sys_read].bit = true;
      my_com_buff[com_sys_read].wr_rd = true;
      my_com_buff[com_sys_read].ok = false;
    }*/
    //---------------------------------------
    if (timer_read_4g_cnt++ > 8000000) {
      timer_read_4g_cnt = 0;
      // 只有usb 4g正常了才可以查询状态
      if (net_4G_ok == true && usb4g_read == false && usb4g_send_on == false &&
          timer_read_4g_on == true) {
        usb4g_send_on = true;
        //  printf("usb4g_read\n");

        int is = read_at();
        if (is == true)
          usb4g_read = true;
      }
    }
    //------------------------------------------

    //-----------------------------
  }

  pthread_exit(NULL);
}
/*
第二个线程结束

*/
