#include "base64.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>

/**
 * @description: 查找字符在Base64映射表中的位置
 * @param {const unsigned char*} base64_map - Base64映射表
 * @param {unsigned char} c - 要查找的字符
 * @return {unsigned char} - 字符在映射表中的位置
 */
static unsigned char findPos(const unsigned char *base64_map, unsigned char c) {
  size_t len = strlen((const char *)base64_map);
  for (size_t i = 0; i < len; i++) {
    if (base64_map[i] == c) {
      return i;
    }
  }

  return 0;
}

/**
 * @description: Base64编码
 * @param {unsigned char*} data - 原始数据
 * @param {size_t} input_length - 输入长度
 * @param {unsigned char**} encoded_data - 编码后的数据
 * @return {size_t} - 编码后的数据长度
 */
size_t base64_encode(const unsigned char* data, size_t input_length, unsigned char** encoded_data) {
  unsigned char base64_map[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  size_t len = 0;
  size_t flag = 0;
  unsigned char *res;

  switch (input_length % 3) {
    case 0:
      flag = 0;
      len = input_length / 3 * 4;
      break;
    case 1:
      flag = 1;
      len = (input_length / 3 + 1) * 4;
      break;
    case 2:
      flag = 2;
      len = (input_length / 3 + 1) * 4;
      break;
  }

  res = (unsigned char *)malloc(sizeof(unsigned char) * len + 1);
  if (res == NULL) {
    printf("base64_encode: 内存分配失败，需要 %zu 字节\n", len + 1);
    return 0;
  }

  memset(res, 0, sizeof(unsigned char) * len + 1);

  for (size_t i = 0, j = 0; j < input_length - flag; j += 3, i += 4) {
    res[i] = base64_map[data[j] >> 2];
    res[i + 1] = base64_map[(data[j] & 0x3) << 4 | data[j + 1] >> 4];
    res[i + 2] = base64_map[(data[j + 1] & 0xf) << 2 | (data[j + 2] >> 6)];
    res[i + 3] = base64_map[data[j + 2] & 0x3f];
  }

  switch (flag) {
    case 0:
      break;
    case 1:
      res[len - 4] = base64_map[data[input_length - 1] >> 2];
      res[len - 3] = base64_map[(data[input_length - 1] & 0x3) << 4];
      res[len - 2] = res[len - 1] = '=';
      break;
    case 2:
      res[len - 4] = base64_map[data[input_length - 2] >> 2];
      res[len - 3] = base64_map[(data[input_length - 2] & 0x3) << 4 | data[input_length - 1] >> 4];
      res[len - 2] = base64_map[(data[input_length - 1] & 0xf) << 2];
      res[len - 1] = '=';
      break;
  }

  res[len] = 0;
  *encoded_data = res;
  return len;
}

/**
 * @description: Base64解码
 * @param {unsigned char*} encoded_data - 编码后的数据
 * @param {size_t} input_length - 输入长度
 * @param {unsigned char**} decoded_data - 解码后的数据
 * @param {size_t*} output_length - 解码后的数据长度
 * @return {int} - 成功返回0，失败返回-1
 */
int base64_decode(const unsigned char* encoded_data, size_t input_length, unsigned char** decoded_data, size_t* output_length) {
  unsigned char base64_map[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  size_t len = input_length;
  size_t str_len = 0;
  size_t flag = 0;
  unsigned char *res;
  unsigned char a[4];

  if (encoded_data[len - 1] == '=') {
    if (encoded_data[len - 2] == '=') {
      flag = 1;
      str_len = len / 4 * 3 - 2;
    } else {
      flag = 2;
      str_len = len / 4 * 3 - 1;
    }
  } else {
    str_len = len / 4 * 3;
  }

  res = (unsigned char *)malloc(sizeof(unsigned char) * str_len + 1);
  if (res == NULL) {
    printf("base64_decode: 内存分配失败，需要 %zu 字节\n", str_len + 1);
    return -1;
  }

  memset(res, 0, sizeof(unsigned char) * str_len + 1);

  for (size_t i = 0, j = 0; j < str_len - flag; j += 3, i += 4) {
    a[0] = findPos(base64_map, encoded_data[i]);
    a[1] = findPos(base64_map, encoded_data[i + 1]);
    a[2] = findPos(base64_map, encoded_data[i + 2]);
    a[3] = findPos(base64_map, encoded_data[i + 3]);
    res[j] = a[0] << 2 | a[1] >> 4;
    res[j + 1] = a[1] << 4 | a[2] >> 2;
    res[j + 2] = a[2] << 6 | a[3];
  }

  switch (flag) {
    case 0:
      break;
    case 1:
      a[0] = findPos(base64_map, encoded_data[len - 4]);
      a[1] = findPos(base64_map, encoded_data[len - 3]);
      res[str_len - 1] = a[0] << 2 | a[1] >> 4;
      break;
    case 2:
      a[0] = findPos(base64_map, encoded_data[len - 4]);
      a[1] = findPos(base64_map, encoded_data[len - 3]);
      a[2] = findPos(base64_map, encoded_data[len - 2]);
      res[str_len - 2] = a[0] << 2 | a[1] >> 4;
      res[str_len - 1] = a[1] << 4 | a[2] >> 2;
      break;
  }

  res[str_len] = 0;
  *decoded_data = res;
  *output_length = str_len;
  return 0;
}

/**
 * @description: 带回调的Base64编码
 * @param {const char*} filename - 文件名
 * @param {void (*)(char*, size_t)} callback - 回调函数
 * @return {int} - 成功返回0，失败返回-1
 */
int base64_encode_with_callback(const char* filename, void (*callback)(char*, size_t)) {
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
  fseek(file, 0, SEEK_SET);

  if (fileSize == (size_t)-1 || fileSize > 10 * 1024 * 1024) {
    printf("Invalid file size\n");
    fclose(file);
    return -1;
  }

  char *buffer = (char *)malloc(fileSize);
  if (buffer == NULL) {
    printf("Memory allocation failed\n");
    fclose(file);
    return -1;
  }

  size_t bytesRead = fread(buffer, 1, fileSize, file);
  fclose(file);

  if (bytesRead != fileSize) {
    printf("Failed to read file completely\n");
    free(buffer);
    return -1;
  }

  unsigned char *encoded_data = NULL;
  size_t encoded_len = base64_encode((unsigned char *)buffer, bytesRead, &encoded_data);

  free(buffer);

  if (encoded_data == NULL || encoded_len == 0) {
    printf("Base64 encoding failed\n");
    return -1;
  }

  callback((char *)encoded_data, encoded_len);
  free(encoded_data);

  return 0;
}
