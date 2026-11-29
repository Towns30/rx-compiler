#include <stdint.h>

int printf(const char *format, ...);
int scanf(const char *format, ...);

int32_t get_i32(void)
{
  int32_t value = 0;
  scanf("%d", &value);
  return value;
}

void print_i32(int32_t value) { printf("%d", value); }

void println_i32(int32_t value) { printf("%d\n", value); }