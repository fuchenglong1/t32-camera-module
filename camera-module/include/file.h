#ifndef FILE_H
#define FILE_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define MAX_FILE_SIZE (10 * 1024 * 1024)  // 最大文件大小限制：10MB
#define MAX_PATH_LENGTH 200                // 最大路径长度

/**
 * @description: 读取文件内容
 * @param {const char*} filename - 文件名
 * @return {char*} - 读取的文件内容，需要手动释放
 */
char *file_read(const char *filename);

/**
 * @description: 读取文件内容并通过回调处理
 * @param {const char*} filename - 文件名
 * @param {void (*)(char*, size_t)} callback - 处理文件内容的回调函数
 * @return {int} - 成功返回0，失败返回-1
 */
int file_read_with_callback(const char *filename, void (*callback)(char*, size_t));

/**
 * @description: 通用文件写入函数
 * @param {const char*} path - 文件路径
 * @param {const char*} content - 要写入的内容
 * @return {int} - 成功返回0，失败返回-1
 */
int write_result_file(const char* path, const char* content);

/**
 * @description: 删除指定文件
 * @param {char*} filePath - 文件路径
 * @return {int} - 成功返回0，失败返回-1
 */
int del_file(char *filePath);

/**
 * @description: 验证文件路径是否安全
 * @param {const char*} path - 文件路径
 * @return {int} - 安全返回1，不安全返回0
 */
int validate_file_path(const char *path);

/**
 * @description: 检查目录是否存在，如果不存在则创建
 * @param {const char*} dir_path - 目录路径
 */
void check_and_create_directory(const char *dir_path);

/**
 * @description: 获取文件大小
 * @param {const char*} filename - 文件名
 * @return {long} - 文件大小，失败返回-1
 */
long find_str_size(const char *filename);

/**
 * @description: 保存普通例表文件
 * @param {uint8_t} sn - 序号
 * @return {int} - 成功返回0，失败返回-1
 */
int file_save_ordinary_list(uint8_t sn);

/**
 * @description: 检查最后一条记录是否与当前记录重复
 * @return {int} - 重复返回1，不重复返回0，检查失败返回-1
 */
int check_last_record_duplicate(void);

/**
 * @description: 系统参数存储
 * @return {uint8_t} - 成功返回1，失败返回0
 */
uint8_t file_system_parameter_save(void);

#endif // FILE_H
