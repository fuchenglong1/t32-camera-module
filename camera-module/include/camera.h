#ifndef CAMERA_H
#define CAMERA_H

#include "memory.h"
#include "base64.h"
#include "file.h"
#include "network.h"
#include "serial.h"

// 软件版本号
#define VER "134"

// 开启usb功能
#define USB_ON 1

#define JPG_LX 2 // 2-200万 5=500万

#define PLATE_MAX 2
#define LIST_MAX 40
#define LIST_COM_MAX 10

#define YP_MUN 1

// 系统状态结构体
typedef struct {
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

  int xt_cnt; // 最大次数

  int http_ok;    // 发送次数
  int http_error; // 失败次数
  int http_send;  //
  long timer_on;

  unsigned char plate_id[PLATE_MAX][20];      // 车牌内容
  unsigned char plate_color[PLATE_MAX];       // 车牌颜色
  unsigned char plate_license[PLATE_MAX][25]; // 车牌位置
  unsigned char plate_send; // 图片识别后是否发送,1发送,0-不发送
  unsigned char http_bf_error; // 发送出错后再次补发

  unsigned char ordinary_cnt; // 普通指针
  unsigned int vip_ordinary_mun;

  // 产品ID
  unsigned char my_id[9]; // A4000001
  unsigned char source; // 上电开机=0, 心跳=1, 有车=2, 无车=3, 4=参数上报, 5=读取日志.
  unsigned char parking[5]; // 停车状态 0及时值, 1为当前转存值,2为
  unsigned char branch; // 分路
  unsigned int distance[5]; // 距离0为及时送来的,1为当前1路值,2为上次1路值 ,
  unsigned int strong[5]; // 强度

  unsigned char CCLK[20]; // 时钟 年月日 时分秒

  unsigned char upgdte_timer[20]; // 专门更新时对比用的时间'
  unsigned char jpeg_time[20];    // 专门放取图片时的时间

  unsigned char sensorTime[20];

  unsigned char SYS_TIME[20]; // 时钟 年月日 时分秒

  unsigned char vip_ordinary_cnt;

  unsigned char xt_max; // 心跳最大次数

  unsigned char log_cnt; // 日志条目
  unsigned char log_type;
  unsigned int log_line;
  unsigned char log_save;

  unsigned char update_clock;

  unsigned char curl_timeout;

  unsigned char http_start_send; // http发送开启>0,0不开启发送
  unsigned char com_source; // 上电开机=0, 心跳=1, 有车=2, 无车=3, 4=参数上报, 5=读取日志.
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
  unsigned char send_type;    // 发送类型 0=现在的功能,1=OSS功能
  unsigned char oss_url_base64; // OSS URL是否base64编码 0=不编码直接使用URL,1=base64编码后使用
  unsigned int rdMax;        // 最大值
  unsigned char rdMin;       // 最大值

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
  unsigned int passCount;      // 过程次数
  unsigned int guoCnt;
  unsigned char badCode; // 故障代码

  unsigned int adcValue;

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
  unsigned char gc_id; // 哪一个照牌 p0_0000.jpg  p1_0001.jpg  p3_0000.jpg  p3_0002.jpg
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

  unsigned char list_save_bit; // list 写入开关

  unsigned char timer_htpp_bit;
  unsigned char task_id;
  unsigned char  gc_error;   

  //服务器IP和心跳时间
  unsigned char server_ip[61]; //服务器ip 
  unsigned char server_heart_time; //服务器心跳时间
  unsigned char help_Heart_bit; // 辅助心跳参数上报标志 0=不发送,1=发送
  unsigned char gc_wait_reply; // 是否正在等待过程照命令回复 (0=否, 1=是)

} __sys_file_r;

// 发送文件结构体
typedef struct {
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
  unsigned char helpTake;     // 辅拍  0禁止1通知
  unsigned int helpDelay; // 辅延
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
  
  unsigned char gc_error; //过程照出错代码
  
  unsigned char server_ip[61]; //服务器ip 
  unsigned char server_heart_time; //服务器心跳时间
} __sys_send_file_r;

// 全局变量声明
extern __sys_file_r my_sys_file;
extern __sys_send_file_r my_ordinary_sys[LIST_MAX];
extern __sys_send_file_r my_ordinary_read;
extern __sys_send_file_r my_gc_list_read;
extern __sys_send_file_r my_input_inout_list_read[2];
extern __sys_send_file_r my_inout_gc_list_read[LIST_MAX];

/**
 * @description: 初始化相机模块
 * @return {int} - 成功返回0，失败返回-1
 */
int camera_init(void);

/**
 * @description: 运行相机模块
 * @return {int} - 成功返回0，失败返回-1
 */
int camera_run(void);

/**
 * @description: 停止相机模块
 * @return {int} - 成功返回0，失败返回-1
 */
int camera_stop(void);

/**
 * @description: 转存gc内容到指定的文件内
 * @param {uint8_t} sn - 序号
 * @return {int} - 成功返回0，失败返回-1
 */
int gc_list_transfer(uint8_t sn);

/**
 * @description: 验证主图片和过程照是否配对
 * @param {uint16_t} main_list - 主图片的list编号
 * @return {int} - 0=配对成功，-1=主图片不存在，-2=过程照不存在，-3=参数文件不存在，-4=list编号不匹配
 */
int verify_photo_pair(uint16_t main_list);

/**
 * @description: 增强的配对验证函数（带自动修复功能）
 * @param {uint16_t} main_list - 主图片的list编号
 * @param {uint8_t} auto_recover - 是否自动修复（1=是，0=否）
 * @return {int} - 0=配对成功，-1=主图片不存在，-2=过程照不存在，-3=参数文件不存在，-4=list编号无效
 */
int verify_photo_pair_enhanced(uint16_t main_list, uint8_t auto_recover);

/**
 * @description: 验证配对完整性（检查所有配对文件是否存在）
 * @param {uint16_t} main_list - 主图片的list编号
 * @param {uint8_t} check_process - 是否检查过程照（1=检查，0=只检查主图片）
 * @return {int} - 0=完整，-1=主图片缺失，-2=过程照缺失，-3=参数文件缺失
 */
int verify_pair_completeness(uint16_t main_list, uint8_t check_process);

/**
 * @description: 查找正确配对的函数（自动修复用）
 * @param {uint16_t} main_list - 主图片的list编号
 * @param {uint16_t} *found_list - 输出：找到的配对list编号（如果找到）
 * @return {int} - 0=找到配对，-1=未找到
 */
int find_correct_pair(uint16_t main_list, uint16_t *found_list);

/**
 * @description: 保存普通例表文件
 * @param {uint8_t} sn - 序号
 * @return {int} - 成功返回0，失败返回-1
 */
int file_save_ordinary_list(uint8_t sn);

/**
 * @description: 读取普通待发例表内容
 * @param {char*} str - 字符串
 * @param {int} sn - 序号
 * @return {int} - 成功返回0，失败返回-1
 */
int file_ordinary_read_list(char *str, int sn);

/**
 * @description: 保存过程图片, 1路和2路各一张
 * @return {int} - 成功返回0，失败返回-1
 */
int save_gc_jpeg(uint8_t sn);

/**
 * @description: 保存过程照例表
 * @return {int} - 成功返回0，失败返回-1
 */
int file_save_gc_list(void);

/**
 * @description: 读取过程照例表内容
 * @param {char*} str - 字符串
 * @param {uint8_t} sn - 序号
 * @return {int} - 成功返回0，失败返回-1
 */
int file_gc_read_list(char *str, uint8_t sn);

/**
 * @description: 读取所有待发例表内容
 * @param {char*} str - 字符串
 * @return {int} - 成功返回0，失败返回-1
 */
int read_all_list_send(char *str);

/**
 * @description: 写入参数文件
 * @return {int} - 成功返回0，失败返回-1
 */
int write_parameter_file(void);

/**
 * @description: 系统参数存储
 * @return {uint8_t} - 成功返回1，失败返回0
 */
uint8_t file_system_parameter_save(void);

#endif // CAMERA_H
