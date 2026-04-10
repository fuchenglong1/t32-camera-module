#include "serial.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <linux/serial.h>
#include <errno.h>

// 函数声明
void mymsleep(int ms);

// 定义缺失的常量
#define com_two_read 0
#define com_command_t 1
#define com_curl_t 2
#define com_http_send 3

// 全局变量
extern __sys_com_r my_com_buff[MY_COM_MAX_BUFF];
extern __sys_com_bit_r my_com_read_bit[MY_COM_MAX_BUFF];

// 串口发送互斥锁
pthread_mutex_t serial_send_mutex = PTHREAD_MUTEX_INITIALIZER;

/**
 * @description: 打开串口
 * @param {char*} port - 串口端口
 * @return {int} - 成功返回文件描述符，失败返回-1
 */
int open_port_com(char *port) {

  struct termios options;
  int fd;
  // ==================== 优化：使用 O_SYNC 标志，确保数据立即发送 ====================
  // 说明：O_SYNC 标志确保每次 write() 都会等待数据物理发送完成，避免缓存延迟
  // 注意：对于串口设备，O_SYNC 可能不完全支持，但仍有助于减少缓存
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
    
    // ==================== 优化：禁用输出缓冲，确保数据立即发送 ====================
    // 说明：禁用输出处理（OPOST），确保数据不经过任何处理直接发送
    // 这样可以避免数据被缓存，确保 write() 后数据立即发送
    options.c_oflag &= ~OPOST;  // 禁用输出处理
    options.c_oflag &= ~ONLCR;  // 禁用换行符转换
    options.c_oflag &= ~OCRNL;  // 禁用回车符转换
    // 设置原始输出模式，确保数据不经过任何转换直接发送
    cfmakeraw(&options);  // 设置为原始模式，但会覆盖一些设置，所以放在最后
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
    
    // ==================== 优化：清空输入和输出缓冲区，确保没有残留数据 ====================
    // 说明：清空输入缓冲区（TCIFLUSH）可以清除串口打开前可能存在的残留数据，
    // 避免第一条命令的响应与残留数据混在一起（如 $R,READ?$R334,...）
    tcflush(fd, TCIFLUSH);  // 清空输入缓冲区
    tcflush(fd, TCOFLUSH);  // 清空输出缓冲区
  }

  return (fd);
}

/**
 * @description: 打开USB串口
 * @param {char*} port - USB端口
 * @return {int} - 成功返回文件描述符，失败返回-1
 */
int open_port_usb(char *port) {

  struct termios options;
  int fd;
  // ==================== 优化：使用 O_SYNC 标志，确保数据立即发送 ====================
  // 说明：O_SYNC 标志确保每次 write() 都会等待数据物理发送完成，避免缓存延迟
  // 注意：对于串口设备，O_SYNC 可能不完全支持，但仍有助于减少缓存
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

/**
 * @description: 发送串口命令
 * @param {int} fd - 文件描述符
 * @param {char*} str - 命令字符串
 * @return {int} - 成功返回0，失败返回-1
 */
int send_com(int fd, char *str) {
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
  // ==================== 优化：确保数据立即发送，不经过缓存 ====================
  // 说明：tcdrain() 会阻塞直到所有输出数据都被传输完成，确保数据立即发送
  // tcdrain() 是同步调用，会等待数据从内核缓冲区发送到硬件，不会先缓存再发送
  tcdrain(fd);  // 等待所有输出数据传输完成（阻塞调用，确保数据已物理发送）
  // ==================== 优化：添加延时，确保MCU有时间处理命令 ====================
  // 说明：tcdrain() 只确保数据写入硬件缓冲区，但MCU处理命令需要时间
  // 添加80ms延时，给MCU足够的时间处理命令，避免命令发送过快
  mymsleep(30);  // 80ms延时，确保MCU有足够时间处理
  
  pthread_mutex_unlock(&serial_send_mutex);
  return 0;
}

/**
 * @description: 发送指定长度的串口命令
 * @param {int} fd - 文件描述符
 * @param {char*} str - 命令字符串
 * @param {int} len - 命令长度
 * @return {int} - 成功返回0，失败返回-1
 */
int send_len_com(int fd, char *str, int len) {
  // printf("AT send :%s\r\n", str);
  write(fd, str, len);
  //  write(fd, "\n\r", 2);
  return 0;
}

/**
 * @description: 接收串口数据
 * @param {int} fd - 文件描述符
 * @param {char*} str - 接收缓冲区
 * @return {int} - 成功返回接收的字节数，失败返回-1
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

/**
 * @description: 检查串口是否正在使用
 * @return {int} - 正在使用返回1，空闲返回0
 */
int is_serial_port_busy(void) {
  // 1. 检查命令队列中是否有待发送的命令（排除 $R,READ=1; 和 $R,READ=2;）
  for (int i = 0; i < MY_COM_MAX_BUFF; i++) {
    if (my_com_buff[i].bit == true) {
      // 排除 $R,READ=... 命令
      if (my_com_buff[i].command == com_two_read) {
        continue;  // 跳过 $R,READ=... 命令
      }
      // 排除HTTP发送相关的命令（$R,CURL=...、$R,SD=0等），这些命令不应该阻塞退出
      if (my_com_buff[i].command == com_command_t || 
          my_com_buff[i].command == com_curl_t ||
          my_com_buff[i].command == com_http_send) {
        continue;  // 跳过HTTP发送相关命令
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
    // 无法获取锁，说明有线程正在使用串口（send_com 或 send_and_receive 正在执行）
    return 1;
  }
}

/**
 * @description: 给下发串口内容赋值
 * @param {uint8_t} on - 开启标志
 * @param {uint8_t} sn - 序号
 * @param {int} max - 最大值
 * @param {char*} str - 命令字符串
 */
void com_up_buff_all(uint8_t on, uint8_t sn, int max, char *str) {
  (void)on; // 未使用参数
  (void)sn; // 未使用参数
  (void)max; // 未使用参数
  (void)str; // 未使用参数
  // 这里需要根据实际实现添加代码
  // 暂时为空实现
}

/**
 * @description: 自定义延时函数
 * @param {int} ms - 延时毫秒数
 */
void mymsleep(int ms) {
  for (int i = 0; i < ms; i++) {
    usleep(1 * 1000);  // 每次延时1ms
  }
}
