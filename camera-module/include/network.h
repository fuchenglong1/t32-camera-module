#ifndef NETWORK_H
#define NETWORK_H

#include <stddef.h>
#include <stdbool.h>

// CURL相关类型
typedef struct {
    char* data;
    size_t size;
    size_t capacity;
} ResponseBuffer;

// 单个数据组结构体
typedef struct {
    char downLoadUrl[1024];  // 下载URL（完整保存）
    char uploadUrl[1024];    // 上传URL（完整保存）
    char uploadExpiration[20];  // 上传过期时间戳（足够存储毫秒级时间戳）
} DataGroup;

// 全局数据组存储结构体
typedef struct {
    DataGroup groups[2];  // 最多2组数据
    int count;                     // 当前存储的组数
} GlobalDataGroups;

/**
 * @description: CURL回调函数
 * @param {void*} contents - 回调内容
 * @param {size_t} size - 大小
 * @param {size_t} nmemb - 成员数
 * @param {void*} userp - 用户指针
 * @return {size_t} - 实际大小
 */
size_t WriteCallback(void *contents, size_t size, size_t nmemb, void *userp);

/**
 * @description: 获取CURL组计数
 * @return {int} - 组计数
 */
int curl_get_group_count(void);

/**
 * @description: CURL发送和接收
 * @param {const char*} ip_port - IP和端口
 * @param {ResponseBuffer*} resp_buf - 响应缓冲区
 * @return {int} - 成功返回0，失败返回-1
 */
int curl_send_and_receive(const char* ip_port, ResponseBuffer* resp_buf);

/**
 * @description: CURL保存到文件
 * @param {const ResponseBuffer*} resp_buf - 响应缓冲区
 * @return {int} - 成功返回0，失败返回-1
 */
int curl_save_to_file(const ResponseBuffer* resp_buf);

/**
 * @description: CURL停车场POST请求
 * @param {char*} str - 请求字符串
 * @return {int} - 成功返回0，失败返回-1
 */
int curl_parking_post(char *str);

/**
 * @description: CURL发送前打包成文件并存起来
 * @param {char*} str - 请求字符串
 * @return {int} - 成功返回0，失败返回-1
 */
int curl_page_file(char *str);

/**
 * @description: 生成系统JSON数据
 * @param {char*} code - 代码
 * @return {char*} - 生成的JSON字符串
 */
char *generate_system_json(char *code);

/**
 * @description: 检查网络是否可达
 * @return {int} - 可达返回1，不可达返回0
 */
int is_network_reachable(void);

/**
 * @description: 保存OSS URL缓存
 * @param {const char*} main_url - 主URL
 * @param {const char*} process_url - 处理URL
 * @return {int} - 成功返回0，失败返回-1
 */
int save_oss_url_cache(const char *main_url, const char *process_url);

/**
 * @description: 加载OSS URL缓存
 * @param {char*} main_url - 主URL
 * @param {char*} process_url - 处理URL
 * @param {int*} has_main_url - 是否有主URL
 * @param {int*} has_process_url - 是否有处理URL
 * @return {int} - 成功返回0，失败返回-1
 */
int load_oss_url_cache(char *main_url, char *process_url, int *has_main_url, int *has_process_url);

/**
 * @description: 清除OSS URL缓存
 * @return {int} - 成功返回0，失败返回-1
 */
int clear_oss_url_cache(void);

/**
 * @description: 保存系统参数缓存
 * @param {const char*} param_name - 参数名
 * @param {const char*} param_value - 参数值
 * @return {int} - 成功返回0，失败返回-1
 */
int save_sys_param_cache(const char *param_name, const char *param_value);

/**
 * @description: 加载系统参数缓存
 * @param {const char*} param_name - 参数名
 * @param {char*} param_value - 参数值
 * @param {int} max_len - 最大长度
 * @return {int} - 成功返回0，失败返回-1
 */
int load_sys_param_cache(const char *param_name, char *param_value, int max_len);

/**
 * @description: 标准时间转时间戳
 * @param {char*} str_time - 标准时间字符串
 * @return {long long} - 时间戳
 */
long long standard_to_stamp(char *str_time);

/**
 * @description: 设置频段
 * @param {int} band - 频段
 * @return {int} - 成功返回0，失败返回-1
 */
int set_band(int band);

/**
 * @description: CURL删除组
 * @param {int} num_groups - 组数量
 * @return {int} - 成功返回0，失败返回-1
 */
int curl_delete_groups(int num_groups);

#endif // NETWORK_H
