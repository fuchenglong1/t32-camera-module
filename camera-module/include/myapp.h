/*
 * @Date: 2024-03-06 16:58:59
 * @LastEditors: fu
 * @LastEditTime: 2025-03-18 09:47:10
 * @FilePath: \undefinedd:\Users\fu-st\AppData\Local\finalshell\temp\edit\197-st_myapp.h
 */

#ifndef  __MYAPP_H__
#define  __MYAPP_H__

#include <stdio.h>
#include <stdlib.h>
#include<stdint.h>

 
#ifdef __cplusplus
#if __cplusplus
extern "C"
{
#endif
#endif /* __cplusplus */


#include <stdio.h>
#include <stdlib.h>

#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

#include <unistd.h>

#include <string.h>
#include <stdbool.h>
#include <imp/imp_log.h>
#include <imp/imp_system.h>

#include <arpa/inet.h>
#include <net/if.h>  
#include <ifaddrs.h>

#include <sys/time.h>

#include <time.h>

#include <sys/socket.h>

#include <netdb.h>

#include <sys/select.h>

#include "sample-common.h"

 

#define GPIO_PA(n) (0 * 32 + (n))
#define GPIO_PB(n) (1 * 32 + (n))
#define GPIO_PC(n) (2 * 32 + (n))
#define GPIO_PD(n) (3 * 32 + (n))



//#define MCU_4G_GPIO                GPIO_PC(18)                     //    gpio
//#define MCU_WLED_GPIO              GPIO_PB(19)                     //    gpio

#define MCU_4G_GPIO              GPIO_PB(10)                     //  4G开关 
#define MCU_WLED_GPIO            GPIO_PB(8)                      //  
#define RST_4G_GPIO              GPIO_PB(16)                     //    gpio
#define MCU_MLED_GPIO            GPIO_PB(9)                     //   升级脚 
#define MCU_UPDATE_GPIO          GPIO_PB(9) //




// 定义颜色和样式的宏
#define RED "\033[31m"
#define GREEN "\033[32m"
#define YELLOW "\033[33m"
#define BLUE "\033[34m"
#define MAGENTA "\033[35m"
#define CYAN "\033[36m"
#define WHITE "\033[37m"
#define BOLD "\033[1m"
#define UNDERLINE "\033[4m"
#define RESET "\033[0m"

/**
 * 时差小时数用于时间戳换算。
 * 0 与 99 均视为未配置，按东八区 8 小时；1–23 为有效 UTC 偏移小时数；≥24 亦按 8。
 */
#define UTC_OFFSET_HOURS_CALC(mu)                                              \
  ((unsigned)(((mu) != 0u && (mu) < 24u) ? (mu) : 8u))

// 测试用的长度,
extern long all_len; 
//文件系统
extern int fd;
//typedef enum {FALSE = 0, TRUE = !FALSE, false = 0, true=!false } confirm_state;
typedef enum {FALSE = 0, TRUE = !FALSE } confirm_state;
//#define EXIT_FAILURE 1
//#define EXIT_SUCCESS 0





extern char ATPORT[1024];


//myapp.c

/**
 * @description: 
 * @event: 
 * @param {char} *str
 * @return {*}
 */ 
int file_mcu_update(char *str);
//


//其它





/**
 * @description:
 * @event:
 * @param {char} *filename
 * @return {*}
 */
extern   char *file_read(const char *filename);

/**
 * @description:
 * @event:
 * @param {int} fd
 * @param {char} *str
 * @return {*}
 */
extern int send_len_com(int fd, char *str,int len);
//


/**延时
 * @description:
 * @event:
 * @param {unsigned int} secs
 * @return {*}
 */
extern void sleep_ms(unsigned int secs);


 
/**
 * @description: 
 * @event: 
 * @return {*}
 */
int adc_main(unsigned int madc);

int  io_in_main(uint8_t num);





/*
功能 从数组的指令位置开始CRC
*/
uint16_t Com_Crc16_len(uint32_t start, const char *data, uint32_t len, uint16_t acc);












/******************************************************************************
 * 函数名称 ：Com_Crc16
 * 函数功能 ：CRC16计算一个数组
 * 创建人员 ：eLVANcHEN
 * 创建日期 ：Thu Jul 31 00:06:11 2014
 * 输入参数 ：NULL
 * 输出参数 ：NULL
 * 返回数值 ：NULL
 * 全局变量 ：NULL
 *------------------------------------------------------------------------------
 * 修改历史 ：
 * 修改人员 ：
 * 修改内容 ：
 * 修改日期 ：
 ******************************************************************************/
uint16_t Com_Crc16(const char *data, uint32_t len, uint16_t acc);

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
int find_directory_file(char *str, char *file);
/**
*查询文件大小
*/
/**
 * @description: 
 * @event: 
 * @param {char} *str
 * @return {*}
 */
int find_str_size(char *str);


/**延时
 * @description: 
 * @event: 
 * @param {unsigned int} secs
 * @return {*}
 */
void sleep_ms(unsigned int secs);
 
/**
 * 功能:批处理烧写文件 
 */
/**
 * @description: 
 * @event: 
 * @param {uint8_t} sn
 * @return {*}
 */
int files_batch_burning(uint8_t sn);

/**
 * @description: 
 * @event: 
 * @param {uint8_t} sn
 * @return {*}
 */
uint16_t file_read_ver(uint8_t sn);
//设置io电平
int  io_main(uint8_t num,uint8_t sn);

/**
 * @description: 只读取GPIO状态，不初始化IO口
 * @param num: GPIO引脚编号
 * @return: GPIO状态（'0'或'1'），失败返回EXIT_FAILURE
 */
int io_read_only(uint8_t num);






















/**
 * @description:
 * @event:
 * @param {int} fd
 * @return {*}
 */
int receive_com(int fd, char *str);





#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */

#endif