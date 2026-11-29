#include <stddef.h>
#include <stdint.h>

typedef struct
{
  unsigned char *data;
  uint32_t len;
  uint32_t capacity;
} RxVec;

void *malloc(size_t size);
void *memcpy(void *dest, const void *src, size_t count); // count 为字节数
void *memmove(void *dest, const void *src, size_t count); // count 为字节数

void *__rx_alloc(uint32_t size, uint32_t align)
{
  return malloc(size);
}

void rx_vec_push(RxVec *vec, const void *value, uint32_t stride, uint32_t align,
                 size_t new_capacity)
{
  if (vec->len == vec->capacity)
  {
    unsigned char *new_data = __rx_alloc(stride * new_capacity, align);
    if (vec->len != 0)
    {
      memcpy(new_data, vec->data, stride * vec->capacity);
    }
    vec->data = new_data;
    vec->capacity = new_capacity;
  }
  unsigned char *pos = vec->data + vec->len * stride;
  memcpy(pos, value, stride);
  vec->len++;
}

void rx_vec_remove(RxVec *vec, uint32_t index, void *removed_value, uint32_t stride) 
{
  unsigned char *pos = vec->data + index * stride;
  memcpy(removed_value, pos, stride);
  uint32_t remain = vec->len - index - 1;
  if (remain != 0)
  {
    memmove(pos, pos + stride, remain * stride);
  }
  vec->len--;
}