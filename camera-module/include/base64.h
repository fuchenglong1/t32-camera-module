#ifndef BASE64_H
#define BASE64_H

#include <stddef.h>

/**
 * @description: Base64编码
 * @param {unsigned char*} data - 原始数据
 * @param {size_t} input_length - 输入长度
 * @param {unsigned char**} encoded_data - 编码后的数据
 * @return {size_t} - 编码后的数据长度
 */
size_t base64_encode(const unsigned char* data, size_t input_length, unsigned char** encoded_data);

/**
 * @description: Base64解码
 * @param {unsigned char*} encoded_data - 编码后的数据
 * @param {size_t} input_length - 输入长度
 * @param {unsigned char**} decoded_data - 解码后的数据
 * @param {size_t*} output_length - 解码后的数据长度
 * @return {int} - 成功返回0，失败返回-1
 */
int base64_decode(const unsigned char* encoded_data, size_t input_length, unsigned char** decoded_data, size_t* output_length);

/**
 * @description: 带回调的Base64编码
 * @param {const char*} filename - 文件名
 * @param {void (*)(char*, size_t)} callback - 回调函数
 * @return {int} - 成功返回0，失败返回-1
 */
int base64_encode_with_callback(const char* filename, void (*callback)(char*, size_t));

#endif // BASE64_H
