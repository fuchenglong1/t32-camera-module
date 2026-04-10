/*
 * @Date: 2024-03-22 16:10:03
 * @LastEditors: fu
 * @LastEditTime: 2024-12-24 14:52:58
 * @FilePath: \undefinedd:\Users\fu-st\AppData\Local\finalshell\temp\edit\197-st_myapp.c
 */

#include "myapp.h"

//io
#include <sys/ioctl.h>

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>

/**
 * @description: 
 * @event: 
 * @param {char} *str
 * @return {*}
 */ 
int file_mcu_update(char *str);
//
//int io_main(void);











/******************************************************************************
 * 函数名称 ：Com_Crc16Add
 * 函数功能 ：crc16计算1个字节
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
uint16_t Com_Crc16Add(uint8_t b, uint16_t acc)
{
    acc ^= b;
    acc = (acc >> 8) | (acc << 8);
    acc ^= (acc & 0xff00) << 4;
    acc ^= (acc >> 8) >> 4;
    acc ^= (acc & 0xff00) >> 5;

    return acc;
}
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
uint16_t Com_Crc16(const char *data, uint32_t len, uint16_t acc)
{
    uint32_t i;

    for (i = 0; i < len; ++i)
    {
        acc = Com_Crc16Add(*data, acc);
        ++data;
    }

    return acc;
}

/*
功能 从数组的指令位置开始CRC
*/
uint16_t Com_Crc16_len(uint32_t start, const char *data, uint32_t len, uint16_t acc)
{
    uint32_t i;

    for (i = start; i < len + start; ++i)
    {
        acc = Com_Crc16Add(data[i], acc);
        //  ++data;
    }

    return acc;
}
//-----------------------------------xmo

/**
 * @description: 
 * @event: 
 * @param {char} *str
 * @param {uint16_t} len
 * @return {*}
 */
uint16_t pc_send_com(char *str,uint16_t len)
{
 uint16_t i,j=0,t;
 uint16_t  page=0;
//----------------
do
{

     send_len_com(fd, (char *)str,len);

    for(i=0;i<1500;i++){
       sleep_ms(1);
         int len = receive_com(fd, ATPORT);
                if (len > 3)
                {
                  sleep_ms(1);
                    i = 0; //$D,0021;
                    if (ATPORT[i] == '$' && ATPORT[i + 1] == 'D' && ATPORT[i + 2] == ',' )
                    {
                        i=i+3;
                        char tmp[8];
                         for(t=0;t<8;t++)   tmp[t]=0;
                          for(t=0;t<8;t++) 
                         {
                           if( ATPORT[i]<0x30){
                        
                                break;
                           }
                         }
                         if(t>0){
                                    page= atoi(tmp);

                         }
                        // printf("回复包号:%d,%s\n", page,ATPORT); 

                        return page+1;

                        //  printf("接收内容:%d,%s\r\n", len,ATPORT);
                    }


                }

    }


}while(j++<4);
//------------------------



  return false;

}
//-----------------------------------






/**
 * @description: MCU固件更新函数
 * @event: 
 * @param {char} *str - 固件文件路径
 * @return {int} - 成功返回0，失败返回错误码
 */ 
int file_mcu_update(char *str)
{
    // 定义常量
    #define PACKET_SIZE 512
    #define PACKET_HEADER_SIZE 14
    #define MAX_RETRY_COUNT 3

    unsigned char *str_encode = NULL;
    unsigned char *str_buff = NULL;
    int i = 99, j = 0, t = 0, y = 0;
    unsigned int page = 0;
    unsigned int p_alen = PACKET_SIZE;
    unsigned int send_alen = 0;
    unsigned int r = 0;
    unsigned int my_len = 0;
    int my_page = 0;
    int retry = 0;
    int ret = -1;

    // 读取固件文件
    str_encode = (unsigned char *)file_read(str);
    if (!str_encode) {
        printf("文件读取失败: %s\n", str);
        return -1;
    }

    if (all_len) {
        printf("准备的文件: %ld, %s\n", all_len, str); 

        // 分配数据包缓冲区
        str_buff = (unsigned char *)malloc(PACKET_SIZE + PACKET_HEADER_SIZE);
        if (!str_buff) {
            printf("内存分配失败: str_buff\n");
            free(str_encode);
            return -2;
        }

        // 第0包, 总包数据, 总的CRC
        y = 0;
        str_buff[y++] = '$';
        str_buff[y++] = 'D'; str_buff[y++] = ','; str_buff[y++] = 'A';
        str_buff[y++] = 0; str_buff[y++] = 0;                    // 长度
        str_buff[y++] = 0; str_buff[y++] = 0;                    // 包号
        str_buff[y++] = all_len >> 24; str_buff[y++] = all_len >> 16; str_buff[y++] = all_len >> 8; str_buff[y++] = all_len;
        
        // 计算总CRC
        r = Com_Crc16((char *)str_encode, all_len, 0);
        str_buff[y++] = r / 256; // 长度
        str_buff[y++] = r % 256;

        // 更新长度字段
        str_buff[4] = (y - 4) / 256; 
        str_buff[5] = ((y - 4)) % 256;  

        // 计算包CRC
        r = Com_Crc16_len(6, (char *)str_buff, y, 0);
        str_buff[y++] = r / 256; // 长度
        str_buff[y++] = r % 256;

        page++;
        str_buff[y] = 0;

        // 计算总页数
        my_page = all_len / p_alen;
        if (all_len % p_alen)
            my_page++;

        printf("当前内容1长度: %d, %d, %d\n", fd, y, my_page);
        
        // 发送第一包
        retry = 0;
        do {
            i = pc_send_com((char *)str_buff, y);
            if (i > 0) {
                break;
            }
            retry++;
            printf("发送第一包失败，重试 %d/%d\n", retry, MAX_RETRY_COUNT);
            sleep_ms(100);
        } while (retry < MAX_RETRY_COUNT);

        if (retry >= MAX_RETRY_COUNT) {
            printf("发送第一包失败，退出\n");
            free(str_buff);
            free(str_encode);
            return -3;
        }

        my_len = all_len;

        // 把文件分包发下去
        j = 0;
        retry = 0;
        do {
            // 清空缓冲区
            for (t = 0; t < p_alen + 12; t++) {
                str_buff[t] = 0;
            }

            // 构建数据包
            y = 0;
            str_buff[y++] = '$';
            str_buff[y++] = 'D'; str_buff[y++] = ','; str_buff[y++] = 'A';
            str_buff[y++] = 0; str_buff[y++] = 0;  // 长度
            str_buff[y++] = page / 256; str_buff[y++] = page % 256;  // 包号
            
            // 计算当前包长度
            if (my_len > p_alen) {
                my_len -= p_alen;
                send_alen = p_alen;
            } else {
                send_alen = my_len;
                my_len = 0;
            }
            
            // 填充数据
            if (send_alen) {
                for (t = 0; t < send_alen; t++) {
                    str_buff[y++] = str_encode[j++];
                    if (j > all_len) break;
                }
            }

            // 计算CRC
            r = Com_Crc16_len(8, (char *)str_buff, send_alen, 0);
            
            // 更新长度字段
            str_buff[4] = (send_alen + 4) / 256; 
            str_buff[5] = ((send_alen + 4)) % 256; 

            // 添加CRC
            str_buff[y++] = r / 256;
            str_buff[y++] = r % 256;

            printf("当前内容2长度: %04d, %04d, %04x\n", y, page, r);
            page++;

            // 发送数据包
            retry = 0;
            do {
                i = pc_send_com((char *)str_buff, y);
                if (i > 0) {
                    break;
                }
                retry++;
                printf("发送数据包失败，重试 %d/%d\n", retry, MAX_RETRY_COUNT);
                sleep_ms(100);
            } while (retry < MAX_RETRY_COUNT);

            if (retry >= MAX_RETRY_COUNT) {
                printf("发送数据包失败，退出\n");
                free(str_buff);
                free(str_encode);
                return -4;
            }

            if (my_len == 0)
                break;

        } while (j < all_len);
        
        printf("发送完了\n");
        ret = 0;

        // 释放内存
        free(str_buff);
        free(str_encode);
    } else {
        i = 90;
        printf("文件不存在或为空: %s\n", str);
        free(str_encode);
    }

    return ret;
}



//芯片复位引脚: P1_16
 
#define SYSFS_GPIO_EXPORT          "/sys/class/gpio/export" 
 
#define SYSFS_GPIO_RST_PIN_VAL      "82" 
 
#define SYSFS_GPIO_RST_DIR          "/sys/class/gpio/gpio82/direction"
 
#define SYSFS_GPIO_RST_DIR_VAL      "out" 

#define SYSFS_GPIO_IN_DIR_VAL      "in" 
 
#define SYSFS_GPIO_RST_VAL          "/sys/class/gpio/gpio82/value"
 
#define SYSFS_GPIO_RST_VAL_H        "1"
 
#define SYSFS_GPIO_RST_VAL_L        "0"



/*
int num = 1234;
    char str[10];
    itoa(num, str, 10);
*/
 
int  io_main(uint8_t num,uint8_t sn)
 
{
 
    int fd;
    char tmp[100];
       
 
        //打开端口/sys/class/gpio# echo 48 > export
 
        fd = open(SYSFS_GPIO_EXPORT, O_WRONLY);
 
        if(fd == -1)
 
        {
 
                  printf("ERR: Radio hard reset pin open error.\n");
 
                  return EXIT_FAILURE;
 
        }

       //转成字符串
      // itoa(num, tmp, 10);
   sprintf(tmp, "%02d", num);
        write(fd, tmp ,sizeof(tmp));
 
        close(fd);
 
 //  "/sys/class/gpio/gpio82/direction"

     sprintf(tmp, "/sys/class/gpio/gpio%02d/direction", num);
 
        //设置端口方向/sys/class/gpio/gpio48# echo out > direction
 
        fd = open(tmp, O_WRONLY);
 
        if(fd == -1)
 
        {
 
                  printf("ERR: Radio hard reset pin direction open error.\n");
 
                  return EXIT_FAILURE;
 
        }
 
        write(fd, SYSFS_GPIO_RST_DIR_VAL, sizeof(SYSFS_GPIO_RST_DIR_VAL));
 
        close(fd);
 
 
 
 
        //输出复位信号: 拉高>100ns
 //#define SYSFS_GPIO_RST_VAL          "/sys/class/gpio/gpio82/value"
  sprintf(tmp, "/sys/class/gpio/gpio%02d/value", num);
        fd = open(tmp, O_RDWR); 
        if(fd == -1) 
        {
 
                  printf("ERR: Radio hard reset pin value open error.\n");
 
                  return EXIT_FAILURE;
 
        }    

  if(sn==true)
   {

     write(fd, SYSFS_GPIO_RST_VAL_H, sizeof(SYSFS_GPIO_RST_VAL_H));

   }
 else   {
    write(fd, SYSFS_GPIO_RST_VAL_L, sizeof(SYSFS_GPIO_RST_VAL_L));
 }

    /*
    
  int cnt=500;

        while(cnt--) 

        {
 
                  write(fd, SYSFS_GPIO_RST_VAL_H, sizeof(SYSFS_GPIO_RST_VAL_H));
                 //  msleep(200);
                    usleep(1000000); //  usleep(1000000);   usleep(1000000);  
                     printf("INFO1:\n");
                   // usleep(1000000);   usleep(1000000);    usleep(1000000);
             //      usleep(1000000);   usleep(1000000);
 
                  write(fd, SYSFS_GPIO_RST_VAL_L, sizeof(SYSFS_GPIO_RST_VAL_L));
                  usleep(1000000);  // usleep(1000000);   usleep(1000000);  
                   // usleep(1000000);   usleep(1000000);    usleep(1000000);
                //  usleep(1000000);
                 printf("INFO2:\n");
        }
 
        close(fd);
 
 
 
        printf("INFO: Radio hard reset pin value open error.\n");
 
        return 0;
 */
close(fd);
    return 0;
 
}







int  io_in_main(uint8_t num)

{

    int fd;
    uint8_t sn;
    char tmp[100];
       
        //  printf("IO:read\n");
        

        fd = open(SYSFS_GPIO_EXPORT, O_WRONLY);

        if(fd == -1)

        {

                  printf("ERR: Radio hard reset pin open error.\n");

                  return EXIT_FAILURE;

        }

       
        sprintf(tmp, "%02d", num);
        write(fd, tmp ,sizeof(tmp)); 
        close(fd); 

     sprintf(tmp, "/sys/class/gpio/gpio%02d/direction", num);  

        fd = open(tmp, O_WRONLY); 
        if(fd == -1)

        {

                  printf("ERR: Radio hard reset pin direction open error.\n");

                  return EXIT_FAILURE;

        }

        write(fd, SYSFS_GPIO_IN_DIR_VAL, sizeof(SYSFS_GPIO_IN_DIR_VAL));

        close(fd);

      
        sprintf(tmp, "/sys/class/gpio/gpio%02d/value", num);
        fd = open(tmp, O_RDWR); 
        if(fd == -1) 
        {

                  printf("ERR: Radio hard reset pin value open error.\n");

                  return EXIT_FAILURE;

        }    

          read(fd, &sn, 1);
          //    printf("IO:%d\n",sn);

     close(fd);
    return sn;



}

/**
 * @description: 只读取GPIO状态，不初始化IO口
 * @param num: GPIO引脚编号
 * @return: GPIO状态（'0'或'1'），失败返回EXIT_FAILURE
 */
int io_read_only(uint8_t num)
{
    int fd;
    uint8_t sn;
    char tmp[100];
    
    // 直接打开GPIO值文件
    sprintf(tmp, "/sys/class/gpio/gpio%02d/value", num);
    fd = open(tmp, O_RDWR);
    if(fd == -1)
    {
        printf("ERR: Failed to open GPIO value file: %s\n", strerror(errno));
        return EXIT_FAILURE;
    }
    
    // 读取状态
    if (read(fd, &sn, 1) != 1)
    {
        printf("ERR: Failed to read GPIO value: %s\n", strerror(errno));
        close(fd);
        return EXIT_FAILURE;
    }
    
    close(fd);
    return sn;
}








/* define ioctl command. they are fixed. don't modify! */
#define ADC_ENABLE 		0
#define ADC_DISABLE 	1
#define ADC_SET_VREF 	2
#define ADC_PATH_LEN    32

#define STD_VAL_VOLTAGE 1800 /* The unit is mv/1000. T10/T20 VREF=3300; T30/T21/T31/T40/T41 VREF=1800 */
#define ENABLE2DISABLE_TIME_DEBUG
#define ADC_PATH    "/dev/ingenic_adc_aux_" /* adc channal 0-3 */



/**
 * @description: 
 * @event: 
 * @return {*}
 */
int adc_main(unsigned int madc){

int fd;
int vol_n;
  long int value = 0;
	int ret = 0;
 
	int ch_id = 0; /* change test channal */
	char path[ADC_PATH_LEN];

	sprintf(path, "%s%d", ADC_PATH, ch_id);

     printf("sample_adc:%s !\n",path);
	fd = open(path, O_RDONLY);
	if(fd < 0) {
		printf("sample_adc:open error !\n");
		ret = -1;
		goto error_open;
	}

	/* set reference voltage */
	vol_n = STD_VAL_VOLTAGE;
	ret = ioctl(fd, ADC_SET_VREF, &vol_n);
	if(ret){
		printf("Failed to set reference voltage!\n");
		goto error_vol;
	}


	// enable adc
		ret = ioctl(fd, ADC_ENABLE);
		if(ret){
			printf("Failed to enable adc!\n");
			goto error_vol;;
		}

		// get value
		ret = read(fd, &value, sizeof(int));
		if(!ret){
			printf("Failed to read adc value!\n");
			goto error_vol;;
		}

		 
      //madc=value / 10;
	 
	ret = ioctl(fd, ADC_DISABLE);
	if(ret){
		printf("Failed to disable adc!\n");
		goto error_vol;
	}

 

      close(fd); // 关闭文件，防止文件描述符泄漏
    return value / 10;


	error_vol:
	close(fd);
	error_open:
	return ret;







   
}








 
