#ifndef MEMORY_H
#define MEMORY_H

#include <stddef.h>
#include <stdbool.h>

/**
 * @description: 内存池管理结构体
 */
typedef struct {
  char *buffer;
  size_t size;
  size_t used;
} MemoryPool;

/**
 * @description: 智能指针结构体
 */
typedef struct {
  void *ptr;
  void (*free_func)(void*);
  bool is_owned;
} SmartPtr;

/**
 * @description: 创建内存池
 * @param {size_t} initial_size - 初始大小
 * @return {MemoryPool*} - 内存池指针
 */
MemoryPool *create_memory_pool(size_t initial_size);

/**
 * @description: 从内存池分配内存
 * @param {MemoryPool*} pool - 内存池指针
 * @param {size_t} size - 分配大小
 * @return {void*} - 分配的内存指针
 */
void *pool_alloc(MemoryPool *pool, size_t size);

/**
 * @description: 重置内存池
 * @param {MemoryPool*} pool - 内存池指针
 */
void pool_reset(MemoryPool *pool);

/**
 * @description: 销毁内存池
 * @param {MemoryPool*} pool - 内存池指针
 */
void pool_destroy(MemoryPool *pool);

/**
 * @description: 创建智能指针
 * @param {void*} ptr - 指针
 * @param {void (*)(void*)} free_func - 释放函数
 * @param {bool} is_owned - 是否拥有所有权
 * @return {SmartPtr} - 智能指针
 */
SmartPtr create_smart_ptr(void *ptr, void (*free_func)(void*), bool is_owned);

/**
 * @description: 释放智能指针
 * @param {SmartPtr*} sp - 智能指针
 */
void smart_ptr_free(SmartPtr *sp);

/**
 * @description: 获取智能指针指向的数据
 * @param {SmartPtr*} sp - 智能指针
 * @return {void*} - 指向的数据
 */
void *smart_ptr_get(SmartPtr *sp);

#endif // MEMORY_H
