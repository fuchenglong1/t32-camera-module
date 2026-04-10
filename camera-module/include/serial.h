#ifndef SERIAL_H
#define SERIAL_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <pthread.h>

#define BUFSIZE 1000
#define V_LDO 1

#if V_LDO
#define BAUDRATE B230400
#define BUFFER_SIZE 1024
#define MAX_RETRIES 1
#define RECEIVE_TIMEOUT_MS 50
#else
#define BAUDRATE B9600
#endif

#define MY_COM_MAX_BUFF 50
#define LIST_COM_SEND 10
#define SYS_SEND_BUFF_LEN 200

// 串口发送内存例表
typedef struct {
  unsigned char buff[SYS_SEND_BUFF_LEN];
} __sys_send_com_r;

typedef struct {
  unsigned char bit; // 开启
  unsigned char ok;  // 指令发送成功,

  unsigned char wr_rd; // 读或写
  unsigned char command;
  unsigned int cnt; // 累加器
  unsigned int max; // 最大出错次数
  unsigned int error;
  char buff[200];
} __sys_com_r;

typedef struct {
  unsigned char bit; //
} __sys_com_bit_r;

// 串口发送互斥锁
extern pthread_mutex_t serial_send_mutex;

/**
 * @description: 打开串口
 * @param {char*} port - 串口端口
 * @return {int} - 成功返回文件描述符，失败返回-1
 */
int open_port_com(char *port);

/**
 * @description: 打开USB串口
 * @param {char*} port - USB端口
 * @return {int} - 成功返回文件描述符，失败返回-1
 */
int open_port_usb(char *port);

/**
 * @description: 发送串口命令
 * @param {int} fd - 文件描述符
 * @param {char*} str - 命令字符串
 * @return {int} - 成功返回0，失败返回-1
 */
int send_com(int fd, char *str);

/**
 * @description: 发送指定长度的串口命令
 * @param {int} fd - 文件描述符
 * @param {char*} str - 命令字符串
 * @param {int} len - 命令长度
 * @return {int} - 成功返回0，失败返回-1
 */
int send_len_com(int fd, char *str, int len);

/**
 * @description: 接收串口数据
 * @param {int} fd - 文件描述符
 * @param {char*} str - 接收缓冲区
 * @return {int} - 成功返回接收的字节数，失败返回-1
 */
int receive_com(int fd, char *str);

/**
 * @description: 检查串口是否正在使用
 * @return {int} - 正在使用返回1，空闲返回0
 */
int is_serial_port_busy(void);

/**
 * @description: 给下发串口内容赋值
 * @param {uint8_t} on - 开启标志
 * @param {uint8_t} sn - 序号
 * @param {int} max - 最大值
 * @param {char*} str - 命令字符串
 */
void com_up_buff_all(uint8_t on, uint8_t sn, int max, char *str);

#endif // SERIAL_H
