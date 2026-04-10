#include "memory.h"
#include <stdlib.h>
#include <stdio.h>

/**
 * @description: 创建内存池
 * @param {size_t} initial_size - 初始大小
 * @return {MemoryPool*} - 内存池指针
 */
MemoryPool *create_memory_pool(size_t initial_size) {
  MemoryPool *pool = (MemoryPool *)malloc(sizeof(MemoryPool));
  if (pool == NULL) {
    return NULL;
  }

  pool->buffer = (char *)malloc(initial_size);
  if (pool->buffer == NULL) {
    free(pool);
    return NULL;
  }

  pool->size = initial_size;
  pool->used = 0;

  return pool;
}

/**
 * @description: 从内存池分配内存
 * @param {MemoryPool*} pool - 内存池指针
 * @param {size_t} size - 分配大小
 * @return {void*} - 分配的内存指针
 */
void *pool_alloc(MemoryPool *pool, size_t size) {
  if (!pool || size == 0) {
    return NULL;
  }

  // 检查内存池是否有足够空间
  if (pool->used + size > pool->size) {
    // 扩展内存池
    size_t new_size = pool->size * 2;
    if (new_size < pool->used + size) {
      new_size = pool->used + size;
    }

    char *new_buffer = (char *)realloc(pool->buffer, new_size);
    if (new_buffer == NULL) {
      return NULL;
    }

    pool->buffer = new_buffer;
    pool->size = new_size;
  }

  void *ptr = pool->buffer + pool->used;
  pool->used += size;

  return ptr;
}

/**
 * @description: 重置内存池
 * @param {MemoryPool*} pool - 内存池指针
 */
void pool_reset(MemoryPool *pool) {
  if (pool) {
    pool->used = 0;
  }
}

/**
 * @description: 销毁内存池
 * @param {MemoryPool*} pool - 内存池指针
 */
void pool_destroy(MemoryPool *pool) {
  if (pool) {
    if (pool->buffer) {
      free(pool->buffer);
      pool->buffer = NULL;
    }
    free(pool);
    pool = NULL;
  }
}

/**
 * @description: 创建智能指针
 * @param {void*} ptr - 指针
 * @param {void (*)(void*)} free_func - 释放函数
 * @param {bool} is_owned - 是否拥有所有权
 * @return {SmartPtr} - 智能指针
 */
SmartPtr create_smart_ptr(void *ptr, void (*free_func)(void*), bool is_owned) {
  SmartPtr sp;
  sp.ptr = ptr;
  sp.free_func = free_func;
  sp.is_owned = is_owned;
  return sp;
}

/**
 * @description: 释放智能指针
 * @param {SmartPtr*} sp - 智能指针
 */
void smart_ptr_free(SmartPtr *sp) {
  if (sp && sp->is_owned && sp->ptr && sp->free_func) {
    sp->free_func(sp->ptr);
    sp->ptr = NULL;
    sp->is_owned = false;
  }
}

/**
 * @description: 获取智能指针指向的数据
 * @param {SmartPtr*} sp - 智能指针
 * @return {void*} - 指向的数据
 */
void *smart_ptr_get(SmartPtr *sp) {
  if (sp) {
    return sp->ptr;
  }
  return NULL;
}
