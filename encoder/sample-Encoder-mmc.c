/*
 *k只做tf挂载和指定程序运行及驱动挂载,其它什么都不做
 *
 *
 * *******/

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

 
#include <sys/time.h>
 
#include <string.h>



#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <termios.h>
#include <unistd.h>

#include <errno.h>
#include <signal.h>
#include <sys/wait.h>

// 线程
#include <pthread.h>
//
#define CHN_NUM 3

#define TAG "Sample-Encoder-jpeg"
#define TAG1 "Sample-Snap-RAW"

#define CH_I 2

 int ttyS0_exist = 0; // 串口是否存在标志位

 int ttyS0_read_ok=0;


// 通用执行函数声明
int run_background_script(const char *script_path, const char *log_file);
int run_background_command(const char *cmd_path, const char *log_file,
                           char *const argv[]);
int run_command_and_wait(const char *cmd_path, char *const argv[], bool show_output);
static void sleep_ms(unsigned int secs);

/**
 * @description: 执行 sync 命令
 * @return {int} 0=成功，-1=失败
 */
int run_sync(void) {
  char *const args[] = {"sync", NULL};
  int result = run_command_and_wait("/bin/sync", args, false);
  // 添加短暂延迟，确保文件系统完全初始化
  sleep_ms(100);
  return result;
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
  // 不打印任何信息，保持静默执行
  // 不等待命令执行，直接返回，让命令在后台真正异步运行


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
  // 不打印任何信息，保持静默执行
  // 不等待命令执行，直接返回，让命令在后台真正异步运行


  return 0;
}

/**
 * @description: 执行命令并等待完成，返回退出状态
 * @param {const char*} cmd_path - 命令路径
 * @param {char* const} argv[] - 命令参数数组
 * @param {bool} show_output - 是否显示命令输出
 * @return {int} 命令的退出状态，-1 表示执行失败
 */
int run_command_and_wait(const char *cmd_path, char *const argv[], bool show_output) {
  if (!cmd_path) {
    printf("Error: cmd_path is NULL\n");
    return -1;
  }

  // 构建完整的命令字符串
  char cmd_str[1024] = {0};
  strcat(cmd_str, cmd_path);
  
  if (argv && argv[0]) {
    for (int i = 0; argv[i]; i++) {
      strcat(cmd_str, " ");
      strcat(cmd_str, argv[i]);
    }
  }

  pid_t pid = fork();
  if (pid < 0) {
    perror("fork");
    return -1;
  } else if (pid == 0) {
    // 子进程
    if (!show_output) {
      // 重定向标准输入、输出、错误到 /dev/null
      int null_fd = open("/dev/null", O_RDWR);
      if (null_fd >= 0) {
        dup2(null_fd, STDIN_FILENO);
        dup2(null_fd, STDOUT_FILENO);
        dup2(null_fd, STDERR_FILENO);
        close(null_fd);
      }
    }

    // 通过 shell 执行命令，与 system 函数类似
    execl("/bin/sh", "sh", "-c", cmd_str, NULL);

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




// 检查设备是否已经挂载到指定目录
int is_mounted(const char *device, const char *mount_point) {
    FILE *fp;
    char line[256];
    char dev[64], mnt[64], fs[64], opts[128];
    int ret;
    
    fp = fopen("/proc/mounts", "r");
    if (fp == NULL) {
        return 0; // 打开失败，假设未挂载
    }
    
    while (fgets(line, sizeof(line), fp) != NULL) {
        ret = sscanf(line, "%s %s %s %s", dev, mnt, fs, opts);
        if (ret == 4) {
            if (strcmp(dev, device) == 0 && strcmp(mnt, mount_point) == 0) {
                fclose(fp);
                return 1; // 设备已经挂载到指定目录
            }
        }
    }
    
    fclose(fp);
    return 0; // 设备未挂载到指定目录
}

#define GPIO_PA(n) (0 * 32 + (n))
#define GPIO_PB(n) (1 * 32 + (n))
#define GPIO_PC(n) (2 * 32 + (n))
#define GPIO_PD(n) (3 * 32 + (n))

#define MCU_UPDATE_GPIO GPIO_PB(9) //
// 波特率提升 B230400
#define V_LDO 1

#if V_LDO
// #define BAUDRATE B115200
#define BAUDRATE B230400
#define BUFFER_SIZE 1024

#define MAX_RETRIES 1

#define RECEIVE_TIMEOUT_MS 50

#else
#define BAUDRATE B9600 // B115200
#endif


uint8_t jpeg_start_bit = 0;

void tcp_main(void);

// int find_tf(viod);
/**
 * @description:
 * @event:
 * @return {*}读取指定文件里的状态 1=拍照,0或其它不拍照
 */
 
// 返回值：1-读取到参数，0-未读取到参数
int com_read(void);
// 线程
void *thread_func(void *arg);
/*
串口功能

*/
int io_main(uint8_t num);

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

      //  int   i = strlen(buffer);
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

/* 休眠 ms 毫秒 */
static void sleep_ms(unsigned int ms) {
  struct timeval tval;
  tval.tv_sec = ms / 1000;
  tval.tv_usec = (ms * 1000) % 1000000;
  select(0, NULL, NULL, NULL, &tval);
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
    // 设置最小读取字节数和超时时间
    options.c_cc[VMIN] = 1;  // 至少读取1字节才返回
    options.c_cc[VTIME] = 5;  // 超时时间为5*0.1秒=500ms

    tcsetattr(fd, TCSANOW, &options);
    
    // ==================== 优化：清空输入和输出缓冲区，确保没有残留数据 ====================
    // 说明：清空输入缓冲区（TCIFLUSH）可以清除串口打开前可能存在的残留数据，
    // 避免第一条命令的响应与残留数据混在一起（如 $R,READ?$R334,...）
    tcflush(fd, TCIFLUSH);  // 清空输入缓冲区
    tcflush(fd, TCOFLUSH);  // 清空输出缓冲区
 
  }

  return (fd);
} 
//

/**
 * @description:
 * @event:
 * @return {*}发送串口 READ?
 */

 // 线程函数：专用调用com_read，只尝试一次后退出
void *com_read_thread(void *arg)
{
    int ret=0;
    printf("[com_read_thread] 开始启动成功\n");
    
    // 设置线程优先级，确保串口操作不会被其他线程抢断
    struct sched_param param;
    int policy;
    pthread_getschedparam(pthread_self(), &policy, &param);
    param.sched_priority = 99; // 设置最高优先级
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &param);
    printf("[com_read_thread] 线程优先级已设置为最高\n");
    
    // 延迟50ms，确保串口设备完全初始化
    sleep_ms(50);
    
    char *const args_com_start[] = {"sh", "-c", "bootup_timer com_start >> /tmp/bootup_time", NULL};
    run_background_command("/bin/sh", NULL, args_com_start);
    
    // 只尝试一次读取参数
    printf("[com_read_thread] 开始尝试读取参数\n");
   // fflush(stdout);
    ret = com_read();
    if (ret == 1) {
        // 读取到参数
        printf("Read parameters successfully, exiting com_read_thread\n");
        fflush(stdout);
        ttyS0_read_ok=true;
    } else {
        // 尝试失败，退出
        printf("Attempt failed, exiting com_read_thread\n");
        fflush(stdout);
    }
    
    return NULL;
}

/* MCU 参数包多为 $RNNN,... 形式，NNN 为总长度；单次 read 常只有 64 字节，需拼包 */
static const char *find_mcu_len_packet_start(const char *buf, int nbytes)
{
    const char *end = buf + nbytes;
    for (const char *p = buf; p + 5 <= end; p++) {
        if (p[0] == '$' && p[1] == 'R' && p[2] >= '0' && p[2] <= '9' &&
            p[3] >= '0' && p[3] <= '9' && p[4] >= '0' && p[4] <= '9')
            return p;
    }
    return NULL;
}

static int mcu_read_response_is_complete(const char *buf, int nbytes,
                                         int max_packet)
{
    const char *start = find_mcu_len_packet_start(buf, nbytes);
    if (start) {
        int y = (start[2] - '0') * 100 + (start[3] - '0') * 10 + (start[4] - '0');
        if (y <= 0 || y > max_packet)
            return 0;
        return (int)(buf + nbytes - start) >= y;
    }
    char *sr = strstr(buf, "$R");
    if (sr != NULL && sr[2] == ',' && strchr(sr, ';') != NULL)
        return 1;
    return 0;
}

// 返回值：1-读取到参数，0-未读取到参数
int com_read(void)
 {
   int fd2 = -1;
   // const int timeout_ms = 200; // 超时时间200ms，实际响应延迟约163ms，足够使用
   #define MAX_RESPONSE_SIZE 2000 // 最大响应大小，使用宏定义避免VLA初始化问题
   // const int max_read_attempts = 100; // 最大读取尝试次数，增加到100次

   int serial_reopen_count = 0;
   
   // 尝试打开串口
   while (serial_reopen_count < 10) {
       fd2 = open_port_com("/dev/ttyS0");
       if (fd2 != -1) break;
       serial_reopen_count++;
       usleep(5000);
   }
      char *const args_com_open_ok[] = {"sh", "-c", "bootup_timer com_open_ok >> /tmp/bootup_time", NULL};
      run_background_command("/bin/sh", NULL, args_com_open_ok);
   if (fd2 == -1) {
       printf("[com_read] ❌ 无法打开串口，返回失败\n");
       fflush(stdout);
       return 0;
   }
   
   printf("[com_read] ✅ 成功打开串口，文件描述符: %d\n", fd2);
   fflush(stdout);
   
   // 设置串口为非阻塞模式
   int flags = fcntl(fd2, F_GETFL, 0);
   fcntl(fd2, F_SETFL, flags | O_NONBLOCK);
   
   // 等待串口设备完全初始化
   //printf("[com_read] 等待串口设备初始化...\n");
   //fflush(stdout);
   //usleep(50000); // 等待50ms
   
   // 检查缓存
   printf("[com_read] 开始检查串口缓存状态\n");
   fflush(stdout);
   
   char cache_buffer[512] = {0};
   int bytes_in_cache = 0;
   
   // 只检查一次缓存
   int read_result = read(fd2, cache_buffer, sizeof(cache_buffer) - 1);
   if (read_result > 0) {
       bytes_in_cache += read_result;
       cache_buffer[bytes_in_cache] = '\0';
       printf("[com_read] 缓存中有 %d 字节数据\n", bytes_in_cache);
       fflush(stdout);
   } else {
       printf("[com_read] 缓存为空\n");
       fflush(stdout);
   }
   
   // 再次等待，确保设备准备就绪
   printf("[com_read] 等待设备准备就绪...\n");
   fflush(stdout);
   //usleep(50000); // 等待50ms
   
   // 清空接收缓存
   printf("[com_read] 清空接收缓存\n");
   fflush(stdout);
   char dummy[1024] = {0};
   int bytes_available = 0;
   while (1) {
       ioctl(fd2, FIONREAD, &bytes_available);
       if (bytes_available > 0) {
           read(fd2, dummy, sizeof(dummy));
       } else {
           break;
       }
   }
   printf("[com_read] 接收缓存已清空\n");
   fflush(stdout);
   memset(dummy, 0, sizeof(dummy));
   
   // 发送 READ? 命令
   printf("[com_read] 发送 $R,READ? 命令\n");
   char *const args_read[] = {"sh", "-c", "bootup_timer $R,READ? >> /tmp/bootup_time", NULL};
   run_background_command("/bin/sh", NULL, args_read);
   fflush(stdout);
   if (write(fd2, "$R,READ?", 8) != 8) {
       printf("[com_read] ❌ 命令发送失败，返回\n");
       fflush(stdout);
       close(fd2);
       return 0;
   }
   printf("[com_read] ✅ 成功发送 8 字节命令\n");
   fflush(stdout);
   run_sync();
   
   /*
    * $R,READ? 应答为 $RNNN,... 长帧。115200 下 25ms 内线上可过 ~288 字节，而 UART
    * RX FIFO 常仅 64 深度：读一包后长睡会导致后续字节在 FIFO 内溢出丢失。
    * 策略：在已知未收齐前持续 drain（读到 FIONREAD==0），仅用极短 select 让步 CPU。
    */
   char response[MAX_RESPONSE_SIZE] = {0};
   int bytes_read = 0;
   const int recv_deadline_ms = 1500;
   struct timeval recv_start, recv_now;
   gettimeofday(&recv_start, NULL);

   printf("[com_read] 紧凑接收直至帧完整（最长约 %d ms，避免 RX FIFO 溢出）\n",
          recv_deadline_ms);
   fflush(stdout);

   for (;;) {
       gettimeofday(&recv_now, NULL);
       int elapsed_ms = (int)((recv_now.tv_sec - recv_start.tv_sec) * 1000 +
                              (recv_now.tv_usec - recv_start.tv_usec) / 1000);
       if (elapsed_ms >= recv_deadline_ms)
           break;
       if (bytes_read >= MAX_RESPONSE_SIZE - 1)
           break;

       int drained_any = 0;
       for (;;) {
           int bytes_available_read = 0;
           ioctl(fd2, FIONREAD, &bytes_available_read);
           if (bytes_available_read <= 0)
               break;
           int space = MAX_RESPONSE_SIZE - 1 - bytes_read;
           int read_size =
               bytes_available_read < space ? bytes_available_read : space;
           if (read_size <= 0)
               break;
           int n = read(fd2, response + bytes_read, read_size);
           if (n > 0) {
               bytes_read += n;
               response[bytes_read] = '\0';
               drained_any = 1;
               printf("[com_read] 读取 %d 字节，累计 %d 字节\n", n, bytes_read);
               fflush(stdout);
           } else {
               break;
           }
       }

       if (bytes_read > 0 &&
           mcu_read_response_is_complete(response, bytes_read, MAX_RESPONSE_SIZE))
           break;

       fd_set rfds;
       FD_ZERO(&rfds);
       FD_SET(fd2, &rfds);
       struct timeval tv;
       /* 已收到帧头但未收齐：极短等待，防止 FIFO 满丢字节 */
       if (bytes_read > 0) {
           tv.tv_sec = 0;
           tv.tv_usec = 500;
       } else {
           tv.tv_sec = 0;
           tv.tv_usec = 10000;
       }
       select(fd2 + 1, &rfds, NULL, NULL, &tv);
       (void)drained_any;
   }

   if (bytes_read > 0) {
       printf("[com_read] 读取结束，总长度：%d 字节\n", bytes_read);
       fflush(stdout);

       const char *start_len = find_mcu_len_packet_start(response, bytes_read);
       char *start_pos = NULL;
       int response_length = 0;

       if (start_len) {
           int y = (start_len[2] - '0') * 100 + (start_len[3] - '0') * 10 +
                   (start_len[4] - '0');
           int rem = bytes_read - (int)(start_len - response);
           if (y > 0 && y <= (int)sizeof(response) && rem >= y) {
               start_pos = (char *)start_len;
               response_length = y;
           }
       }
       if (start_pos == NULL) {
           start_pos = strstr(response, "$R");
           if (start_pos != NULL) {
               char *end_pos = strchr(start_pos, ';');
               if (end_pos != NULL)
                   response_length = (int)(end_pos - start_pos + 1);
           }
       }

       if (start_pos != NULL && response_length > 0) {
           printf("[com_read] ✅ 找到完整有效响应，长度：%d 字节\n", response_length);
           fflush(stdout);

           char complete_response[MAX_RESPONSE_SIZE];
           memset(complete_response, 0, sizeof(complete_response));
           if (response_length > 0 && response_length < (int)sizeof(complete_response)) {
               memcpy(complete_response, start_pos, (size_t)response_length);
               complete_response[response_length] = '\0';
               printf("[com_read] 完整响应：%s\n", complete_response);
               fflush(stdout);

               FILE *fp = fopen("/tmp/sys.ini", "w");
               if (fp != NULL) {
                   fprintf(fp, "%s", complete_response);
                   fclose(fp);
                   printf("[com_read] ✅ 响应已保存到 /tmp/sys.ini\n");
                   fflush(stdout);
               }
               close(fd2);
               return 1;
           }
           printf("[com_read] ❌ 响应长度过长\n");
           fflush(stdout);
       } else if (start_len != NULL) {
           int y = (start_len[2] - '0') * 100 + (start_len[3] - '0') * 10 +
                   (start_len[4] - '0');
           int rem = bytes_read - (int)(start_len - response);
           printf("[com_read] ❌ 长度头声明 %d 字节，当前仅收到 %d 字节（从帧头起）\n",
                  y, rem);
           fflush(stdout);
       } else if (strstr(response, "$R") != NULL) {
           printf("[com_read] ❌ 找到起始标志但未找到完整响应\n");
           fflush(stdout);
       } else {
           printf("[com_read] ❌ 未找到响应起始标志\n");
           fflush(stdout);
       }
   } else {
       printf("[com_read] ❌ 读取响应错误或无数据，errno：%d\n", errno);
       fflush(stdout);
   }
   printf("[com_read] 串口通信结束\n");
   fflush(stdout);
   close(fd2);
   return 0;
 }




/**
 * @description:
 * @event:
 * @return {*}读取tf卡里的内容
 */
char find_tf(void) {
  int i;

  // int directory_file_ok = 99;

  // int time_cnt = 0;
  int ret;
  char str[40];

  //---------------查询TF卡目录是否正常---------------------
  i = find_directory_file("ls /tmp", "mnt");
  if (i == true) // 有内容时
  { 
    // 查询使用文件 是否正常
    strcpy(str, "ls /tmp/mnt/sdcard");  
    i = find_directory_file(str, "sample-Encoder-yuv");
    if (i == true) {

      ret = io_main(MCU_UPDATE_GPIO);    
      if (ret == 49) {
        //下载程序专用
        printf("RGPIO: %d\n", ret);
        strcpy(str, "ls /usr/bin/");
        i = find_directory_file(str, "sample-Encoder-update");
        if (i == true) {
          // ("sample-Encoder-update >>/tmp/shengji.log &");
          char *const args_update[] = {"sh", "-c", "sample-Encoder-update </dev/null >>/tmp/shengji.log 2>&1 &", NULL};
          run_background_command("/bin/sh", NULL, args_update);
          char *const args_update_timer[] = {"sh", "-c", "bootup_timer Encoder-update >> /tmp/bootup_time", NULL};
          run_background_command("/bin/sh", NULL, args_update_timer);
          ret = 49;

        } else {
          printf("no    *ample-Encoder-update*   \n");
          ret = 48;
        }
      }
     else if (ret != 49) { 
        //标准程序入口
        printf("sample-Encoder-yuv start\n");       
       // char *const args_yuv[] = {"sh", "-c", "/tmp/mnt/sdcard/sample-Encoder-yuv </dev/null >>/tmp/zjj.log 2>&1 &", NULL};
       // run_background_command("/bin/sh", NULL, args_yuv);
        char *const args_yuv_timer[] = {"sh", "-c", "bootup_timer sample-yuv_start >> /tmp/bootup_time", NULL};
        run_background_command("/bin/sh", NULL, args_yuv_timer);


         char *const args_insmod_and_plate[] = {    
            "sh", "-c",   
            "insmod /tmp/mnt/sdcard/jz/tnpu.ko </dev/null >/dev/null 2>&1 &&  "  
            "cd /tmp/mnt/sdcard/jz/ </dev/null >/dev/null 2>&1 && "    
            "/tmp/mnt/sdcard/jz/sample-plateRec . 1920 1080 >/tmp/plateRec.log &", 
      //   ,
        NULL
        };
    
        run_background_command("/bin/sh", NULL, args_insmod_and_plate);  
//--------------------------------------------------------------

/* 
   char *const echo_args[] = {
        //  "sh", "-c", "printf '0,0,0,0\n1,0,0,0\n' > /tmp/result.txt",
        "sh", "-c",
        "cd /tmp/mnt/sdcard/jz/ </dev/null >/dev/null 2>&1 && "    
        "/tmp/mnt/sdcard/jz/sample-plateRec . 1920 1080 >/tmp/plateRec.log &",
          NULL};
        run_background_command("/bin/sh", NULL, echo_args);

*/
      

        //  printf("insmod /tmp/mnt/sdcard/jz/tnpu.ko \n");
     //     char *const args_mpsys_timer[] = {"sh", "-c", " /tmp/mnt/sdcard/sample-Nv12-to-Jpeg /tmp/frame1920x1080_0.nv12 1920 1080 25 </dev/null >/dev/null 2>&1 &", NULL};
        //   run_background_command("/bin/sh", NULL, args_mpsys_timer);
       //   char *const sample_nv12[] = {"sh", "-c", " /tmp/mnt/sdcard/sample-Nv12-to-Jpeg /tmp/frame1920x1080_3.nv12 1920 1080 25 </dev/null >/dev/null 2>&1 & ", NULL};
         //  run_background_command("/bin/sh", NULL, sample_nv12);  
     //  ("insmod /usr/bin/soc-nna.ko & ");
     //  ("insmod /usr/bin/mpsys.ko &");
    // 
     // run_background_command("/bin/sh", NULL, args_insmod_nna);
     // char *const args_insmod_mpsys[] = {"sh", "-c", "insmod /usr/bin/mpsys.ko </dev/null >/dev/null 2>&1 &", NULL};
    //  run_background_command("/bin/sh", NULL, args_insmod_mpsys);

    //  char *const args_mpsys_timer[] = {"sh", "-c", "bootup_timer mpsys.ko  >> /tmp/bootup_time", NULL};
    //  run_background_command("/bin/sh", NULL, args_mpsys_timer);

      // sleep_ms(10);
      //   查询YUV文件是否存在, 如果在, 调用识别软件进行软件识别
      //  ("/tmp/sample-Encoder-yuv >>/tmp/zjj.log &");
      //    ("/tmp/mnt/sdcard/sample-Encoder-yuv >>/tmp/zjj.log &");
      //   s   stem("bootup_timer Encoder-yuv >> /tmp/bootup_time");

      //  ("/tmp/mnt/sdcard/fsck.ext4 -y /dev/mmcblk0p2&");
      //  ("umount -l /tmp/mnt/sdcard&");
       char *const args_yuv[] = {"sh", "-c", "/tmp/mnt/sdcard/sample-Encoder-yuv >>/tmp/zjj.log ", NULL};
       run_background_command("/bin/sh", NULL, args_yuv);




      }


     


      return true;
    }
  }

  return false;
}

   

#if 0

/* define ioctl command. they are fixed. don't modify! */
#define ADC_ENABLE 0
#define ADC_DISABLE 1
#define ADC_SET_VREF 2
#define ADC_PATH_LEN 32

#define STD_VAL_VOLTAGE                                                        \
  1800 /* The unit is mv/1000. T10/T20 VREF=3300; T30/T21/T31/T40/T41          \
          VREF=1800 */
#define ENABLE2DISABLE_TIME_DEBUG
#define ADC_PATH "/dev/ingenic_adc_aux_" /* adc channal 0-3 */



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

		//printf get value
    	printf("### adc0 value is : %ldmV ###\n", value / 10);
      madc=value / 10;
		// disable adc
		ret = ioctl(fd, ADC_DISABLE);
		if(ret){
			printf("Failed to disable adc!\n");
			goto error_vol;
		}

 


    return value / 10;


error_vol:
	close(fd);
error_open:
	return ret;





   
}

#endif

// 芯片复位引脚: 请 PB(10) = 1 * 32 + 10 = 42     PC12= 2*32+12= 76

#define SYSFS_GPIO_EXPORT "/sys/class/gpio/export"

#define SYSFS_GPIO_RST_PIN_VAL "76"

#define SYSFS_GPIO_RST_DIR "/sys/class/gpio/gpio76/direction"

#define SYSFS_GPIO_RST_DIR_VAL "in"

#define SYSFS_GPIO_RST_VAL "/sys/class/gpio/gpio76/value"

#define SYSFS_GPIO_RST_VAL_H "1"



#define SYSFS_GPIO_RST_VAL_L "0"

/*
int num = 1234;
    char str[10];
    itoa(num, str, 10);
*/

int io_main(uint8_t num)

{

  int fd;
  uint8_t sn;
  char tmp[100];

  // 打开端口/sys/class/gpio# echo 48 > export

  fd = open(SYSFS_GPIO_EXPORT, O_WRONLY);

  if (fd == -1)

  {

    printf("ERR: Radio hard reset pin open error.\n");

    return EXIT_FAILURE;
  }

  // 转成字符串
  // itoa(num, tmp, 10);
  sprintf(tmp, "%02d", num);
  write(fd, tmp, sizeof(tmp));

  close(fd);

  //  "/sys/class/gpio/gpio82/direction"

  sprintf(tmp, "/sys/class/gpio/gpio%02d/direction", num);

  // 设置端口方向/sys/class/gpio/gpio48# echo out > direction

  fd = open(tmp, O_WRONLY);

  if (fd == -1)

  {

    printf("ERR: Radio hard reset pin direction open error.\n");

    return EXIT_FAILURE;
  }

  write(fd, SYSFS_GPIO_RST_DIR_VAL, sizeof(SYSFS_GPIO_RST_DIR_VAL));

  close(fd);

  // 输出复位信号: 拉高>100ns
  // #define SYSFS_GPIO_RST_VAL          "/sys/class/gpio/gpio82/value"
  sprintf(tmp, "/sys/class/gpio/gpio%02d/value", num);
  fd = open(tmp, O_RDWR);
  if (fd == -1) {

    printf("ERR: Radio hard reset pin value open error.\n");

    return EXIT_FAILURE;
  }

  // int ret = read(fd, &sn, 1);
  read(fd, &sn, 1);
  //  printf("read_gpio:%d,%d\n", ret,sn);

  close(fd);
  return sn;
}

/**
 * @description:
 * @event:
 * @param {int} argc
 * @param {char} *argv
 * @return {*}
 */
int main(int argc, char *argv[]) {
   int find_tf_bit = 2;
   int tmp_time = 999;
  //int pai_bit = 0;
 // int ttyS0_exist = 0; // 串口是否存在标志位
  //IMPFrameInfo *frame_bak;
 // IMPFSChnAttr fs_chn_attr[3];
  // int mun;
  int tf_read_bit = false;
  pthread_t tid = 0;
  int my_cnt = 0; // 用于计数循环次数

  //  hread_t main_tid = 0;
  //  pthread_attr_t attr;
  // int value;
  //  定义几个时间
  struct timeval start_time;
  // struct timeval time_2;
  // struct timeval end_time;

  gettimeofday(&start_time, NULL);
  // timer_r();
  printf("jpeg start : %ld\n",
         (start_time.tv_sec * 1000 + start_time.tv_usec / 1000));


  char *const args_mmc_s[] = {"sh", "-c", "bootup_timer mmc_s >> /tmp/bootup_time", NULL};
  run_background_command("/bin/sh", NULL, args_mmc_s);
  //char *const args_insmod_mmc[] = {"sh", "-c", "insmod_mmc </dev/null >/dev/null 2>&1 &", NULL};
  //run_background_command("/bin/sh", NULL, args_insmod_mmc);
  
  // 确保挂载点存在
  char *const args_mkdir[] = {"mkdir", "-p", "/tmp/tf", NULL};
  int mkdir_result = run_command_and_wait("/bin/mkdir", args_mkdir, false);
  if (mkdir_result != 0) {
      printf("Failed to create mount point /tmp/tf\n");
  }  

  char *const args_ls_tty[] = {"sh", "-c", "ls /dev/tty* >/tmp/tty.log", NULL};
  run_background_command("/bin/sh", NULL, args_ls_tty);
 

  // 打印从start_time到当前的运行时间
  struct timeval current_time;
  gettimeofday(&current_time, NULL);
  long long elapsed_ms = (current_time.tv_sec - start_time.tv_sec) * 1000LL + 
                         (current_time.tv_usec - start_time.tv_usec) / 1000LL;
  printf("Elapsed time from start: %lld ms\n", elapsed_ms);

  //// 添加挂载标记，确保只挂载一次
  int mmc_mounted = 0;  
 //int ls_print_count = 0; // 用于限制ls命令打印次数
  struct timeval loop_start_time; // 记录循环开始时间
  //int loop_first_iteration = 1; // 标记是否是第一次进入循环
 tmp_time = 5 * 1000;
 int serial_read_complete = 0; // 串口读取完成标志

 // 第一次进入循环时记录开始时间
    // if (loop_first_iteration) 
     {
         gettimeofday(&loop_start_time, NULL);
        // loop_first_iteration = 0;
     }

 // ttyS0_exist=1; //关闭

 while (tmp_time--)
 {
     
     
     my_cnt++;
    
   //检查ttyS0是否存在
   if(ttyS0_exist == 0 && serial_read_complete == 0){
        if(access("/dev/ttyS0", F_OK) == 0)
            {
              ttyS0_exist = 1; // 串口存在
              printf("ttyS0_exists:%d\n",my_cnt);
              // 打印从循环开始到检测到串口的时间
              struct timeval current_time;
              gettimeofday(&current_time, NULL);
              long long elapsed_ms = (current_time.tv_sec - loop_start_time.tv_sec) * 1000LL + 
                                     (current_time.tv_usec - loop_start_time.tv_usec) / 1000LL;
              printf("Time from loop start to serial detected: %lld ms\n", elapsed_ms);
              char *const args_ttyS0_exists[] = {"sh", "-c", "bootup_timer ttyS0_exists >> /tmp/bootup_time", NULL};
              run_background_command("/bin/sh", NULL, args_ttyS0_exists);
           //   system("mount  -t ext4    /dev/mmcblk0p2 /tmp/tf");
             //  sleep_ms(50);
              // 创建线程专门调用com_read
              // 添加延迟，确保串口设备完全初始化
          // sleep_ms(50);            
          if(pthread_create(&tid, NULL, com_read_thread, NULL) != 0) {
                  perror("Failed to create com_read_thread");
              } else {
                  // 不分离线程，等待它完成
                  printf("com_read_thread created successfully\n");
                  // 等待串口读取线程完成
                  pthread_join(tid, NULL);
                  printf("Main thread waiting for serial thread to complete...\n");
                  serial_read_complete = 1; // 标记串口读取完成
              }
            } 

   }
    

    // 检查并尝试挂载 mmcblk0p2
    //mmc_mounted=1;//功能不在使用了
    if (mmc_mounted == 99) {
        // 先检查设备是否已经挂载
        if (is_mounted("/dev/mmcblk0p2", "/tmp/tf")) {
            printf("/dev/mmcblk0p2 is already mounted on /tmp/tf, skipping mount operation\n");
            mmc_mounted = 1;
            char *const args_mmc2_mounted[] = {"sh", "-c", "bootup_timer mmc2_mounted >> /tmp/bootup_time", NULL};
            run_background_command("/bin/sh", NULL, args_mmc2_mounted);
            continue;
        }
        
        if (access("/dev/mmcblk0p2", F_OK) == 0) {
            // 设备存在，再次确认挂载点存在
            if (access("/tmp/tf", F_OK) != 0) {
                char *const args_mkdir_retry[] = {"mkdir", "-p", "/tmp/tf", NULL};
                mkdir_result = run_command_and_wait("/bin/mkdir", args_mkdir_retry, false);
                if (mkdir_result != 0) {
                    printf("Failed to create mount point /tmp/tf, retrying...\n");
                    sleep_ms(50);
                    continue;
                }
            }
            
            // 设备存在，尝试挂载make 
            printf("$Attempting to mount /dev/mmcblk0p2 to /tmp/tf \n");
            
            // 使用 system() 函数挂载，确保命令正确执行
            int mount_result = system("mount -t ext4 /dev/mmcblk0p2 /tmp/tf &>/dev/null");
            
            if (mount_result == 0) {
                mmc_mounted = 1;
                printf("mmcblk0p2 mounted successfully\n");
                char *const args_mmc2_mounted_success[] = {"sh", "-c", "bootup_timer mmc2_mounted >> /tmp/bootup_time", NULL};
                run_background_command("/bin/sh", NULL, args_mmc2_mounted_success);
                
                // 创建后台线程处理文件系统同步，避免阻塞主线程
                pthread_t sync_thread;
                if (pthread_create(&sync_thread, NULL, (void *(*)(void *))run_sync, NULL) == 0) {
                    pthread_detach(sync_thread); // 分离线程，自动回收资源
                }
            } else {
                // 挂载失败，检查是否已经挂载（可能是其他进程同时挂载成功）
                if (is_mounted("/dev/mmcblk0p2", "/tmp/tf")) {
                    printf("/dev/mmcblk0p2 is already mounted on /tmp/tf, skipping mount operation\n");
                    mmc_mounted = 1;
                    char *const args_mmc2_error[] = {"sh", "-c", "bootup_timer mmc2_error >> /tmp/bootup_time", NULL};
                    run_background_command("/bin/sh", NULL, args_mmc2_error);
                } else {
                    // 确实挂载失败，输出错误信息并等待重试
                    printf("Mount failed with error code %d, retrying in 50ms...\n", mount_result);
                    // 打印当前挂载状态
                    printf("Current mounts:\n");
                    fflush(stdout);
                    system("cat /proc/mounts");
                    sleep_ms(50);
                }
            }
        } else {
            // 设备不存在，输出等待信息，每100次循环输出一次
            if (tmp_time % 100 == 0) {
                printf("Waiting for /dev/mmcblk0p2 to become available...\n");
            }
        }
    }
   
    

   // ft卡正常后可以运行其它程序
    if (tf_read_bit == false) {


       find_tf_bit = find_tf();

      if (find_tf_bit == true) {

        tf_read_bit = true; // 不让处理
        // 不立即退出，给串口线程足够时间完成工作
        // break;
      }
    }
//-----------如果串口正常,并用启动了程序就退出----------------------------
    if(tf_read_bit==true&&ttyS0_read_ok==true)  break;
    // 延时
    sleep_ms(1);


  }


  char *const args_mmc_end[] = {"sh", "-c", "bootup_timer mmc_end >> /tmp/bootup_time", NULL};
  run_background_command("/bin/sh", NULL, args_mmc_end);
  
  // 给串口线程足够时间完成工作，再延迟5秒退出
  printf("Main thread waiting for mmc mount complete...\n");
  sleep_ms(5000);




  return 0;
}
