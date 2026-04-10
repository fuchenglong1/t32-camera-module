#include "file.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// 全局变量，用于存储文件长度
extern long all_len;

/**
 * @description: 读取文件内容
 * @param {const char*} filename - 文件名
 * @return {char*} - 读取的文件内容，需要手动释放
 */
char *file_read(const char *filename) {
  printf("文件名是 :%s\n", filename);

  all_len = 0;
  FILE *file = fopen(filename, "rb");
  if (file == NULL) {
    printf("Failed to open file.\n");
    return NULL;
  }

  fseek(file, 0, SEEK_END);
  size_t fileSize = ftell(file);

  if (fileSize == (size_t)-1) {
    printf("❌ 错误: 无法获取文件大小\n");
    fclose(file);
    return NULL;
  }
  
  if (fileSize > MAX_FILE_SIZE) {
    printf("❌ 错误: 文件太大 (%zu字节)，超过限制 (%d字节)\n", 
           fileSize, MAX_FILE_SIZE);
    fclose(file);
    return NULL;
  }
  
  if (fileSize == 0) {
    printf("⚠️ 警告: 文件大小为0\n");
    fclose(file);
    return NULL;
  }

  char *buffer = (char *)malloc(sizeof(unsigned char) * fileSize + 1);
  if (buffer == NULL) {
    printf("内存分配失败\n");
    fclose(file);
    return NULL;
  }

  memset(buffer, 0, sizeof(unsigned char) * fileSize + 1);

  fseek(file, 0, SEEK_SET);
  size_t bytesRead = fread(buffer, sizeof(char), fileSize, file);
  
  if (bytesRead > 0) {

    printf(" 文件长度是 %ld:%zu\n", (long)bytesRead, fileSize);
  }

  fclose(file);

  all_len = bytesRead;

  return buffer;
}

/**
 * @description: 读取文件内容并通过回调处理
 * @param {const char*} filename - 文件名
 * @param {void (*)(char*, size_t)} callback - 处理文件内容的回调函数
 * @return {int} - 成功返回0，失败返回-1
 */
int file_read_with_callback(const char *filename, void (*callback)(char*, size_t)) {
  if (!filename || !callback) {
    return -1;
  }

  FILE *file = fopen(filename, "rb");
  if (file == NULL) {
    printf("Failed to open file: %s\n", filename);
    return -1;
  }

  fseek(file, 0, SEEK_END);
  size_t fileSize = ftell(file);

  if (fileSize == (size_t)-1) {
    printf("❌ 错误: 无法获取文件大小\n");
    fclose(file);
    return -1;
  }
  
  if (fileSize > MAX_FILE_SIZE) {
    printf("❌ 错误: 文件太大 (%zu字节)，超过限制 (%d字节)\n", 
           fileSize, MAX_FILE_SIZE);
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

  memset(buffer, 0, sizeof(unsigned char) * fileSize + 1);

  fseek(file, 0, SEEK_SET);
  size_t bytesRead = fread(buffer, sizeof(char), fileSize, file);
  
  if (bytesRead != fileSize) {
    printf("警告: 文件读取不完整，预期 %zu 字节，实际读取 %zu 字节\n", fileSize, bytesRead);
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
 * @description: 通用文件写入函数
 * @param {const char*} path - 文件路径
 * @param {const char*} content - 要写入的内容
 * @return {int} - 成功返回0，失败返回-1
 */
int write_result_file(const char* path, const char* content) {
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
 * @description: 删除指定文件
 * @param {char*} filePath - 文件路径
 * @return {int} - 成功返回0，失败返回-1
 */
int del_file(char *filePath) {
  if (!filePath) {
    return -1;
  }

  if (validate_file_path(filePath)) {
    if (remove(filePath) == 0) {
      printf("文件删除成功: %s\n", filePath);
      return 0;
    } else {
      printf("文件删除失败: %s\n", filePath);
      return -1;
    }
  }
  return -1;
}

/**
 * @description: 验证文件路径是否安全
 * @param {const char*} path - 文件路径
 * @return {int} - 安全返回1，不安全返回0
 */
int validate_file_path(const char *path) {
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
  
  // 检查路径是否在允许的目录下
  if (strncmp(path, "/tmp/tf/", 8) != 0 && 
      strncmp(path, "/tmp/", 5) != 0 &&
      strncmp(path, "/sys/", 5) != 0 &&
      strncmp(path, "/proc/", 6) != 0) {
    // 允许系统路径，但记录警告
    printf("⚠️ 路径不在标准目录下: %s\n", path);
  }
  
  return 1;
}

/**
 * @description: 检查目录是否存在，如果不存在则创建
 * @param {const char*} dir_path - 目录路径
 */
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
 * @description: 获取文件大小
 * @param {const char*} filename - 文件名
 * @return {long} - 文件大小，失败返回-1
 */
long find_str_size(const char *filename) {
  FILE *fp = fopen(filename, "rb");
  if (fp == NULL) {
    return -1;
  }

  fseek(fp, 0, SEEK_END);
  long size = ftell(fp);
  fclose(fp);

  return size;
}

/**
 * @description: 保存普通例表文件
 * @param {uint8_t} sn - 序号
 * @return {int} - 成功返回0，失败返回-1
 */
int file_save_ordinary_list(uint8_t sn) {
  (void)sn; // 避免未使用参数警告
  // 这里需要根据实际实现添加代码
  // 暂时返回成功
  return 0;
}

/**
 * @description: 检查最后一条记录是否与当前记录重复
 * @return {int} - 重复返回1，不重复返回0，检查失败返回-1
 */
int check_last_record_duplicate(void) {
  // 这里需要根据实际实现添加代码
  // 暂时返回不重复
  return 0;
}

/**
 * @description: 系统参数存储
 * @return {uint8_t} - 成功返回1，失败返回0
 */
uint8_t file_system_parameter_save(void) {
  // 这里需要根据实际实现添加代码
  // 暂时返回成功
  return 1;
}
