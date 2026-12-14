/* Native ADC regressions with modelled I2C, reads and monotonic time. */
#include <assert.h>
#include <byteswap.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "wiringPi.h"
#include "ads1115.h"
#include "mcp3422.h"

static struct wiringPiNodeStruct nodes[32];
static size_t used;
static int bus_error, busy, short_read, negative, last_config, last_reg, last_word;
static time_t ticks;

struct wiringPiNodeStruct *wiringPiNewNode(int base, int count) {
  assert(used < sizeof(nodes) / sizeof(nodes[0]));
  struct wiringPiNodeStruct *node = &nodes[used++];
  memset(node, 0, sizeof(*node));
  node->pinBase = base; node->pinMax = base + count - 1;
  return node;
}
int wiringPiI2CSetup(int address) { (void)address; return 42; }
int wiringPiI2CWrite(int fd, int value) {
  (void)fd; last_config = value;
  if (bus_error) { errno = EIO; return -1; }
  return 0;
}
int wiringPiI2CWriteReg16(int fd, int reg, int value) {
  (void)fd; last_reg = reg; last_word = value;
  if (bus_error) { errno = EIO; return -1; }
  return 0;
}
int wiringPiI2CReadReg16(int fd, int reg) {
  (void)fd;
  if (bus_error) { errno = EIO; return -1; }
  if (reg == 1) return busy ? 0 : 0x0080;
  return negative ? 0xffff : 0x3412;
}
ssize_t __wrap_read(int fd, void *data, size_t count) {
  assert(fd == 42 && (count == 3 || count == 4));
  if (bus_error) { errno = EIO; return -1; }
  if (short_read) return (ssize_t)count - 1;
  unsigned char *buffer = data;
  memset(buffer, negative ? 0xff : 0, count);
  if (!negative) { buffer[0] = 1; buffer[1] = 0x23; if (count == 4) buffer[2] = 0x45; }
  buffer[count - 1] = busy ? 0x80 : 0;
  return (ssize_t)count;
}
int __wrap_clock_gettime(clockid_t clock, struct timespec *value) {
  assert(clock == CLOCK_MONOTONIC);
  value->tv_sec = ticks++; value->tv_nsec = 0;
  return 0;
}
void delay(unsigned int ms) { (void)ms; }
void delayMicroseconds(unsigned int us) { (void)us; }

static void test_mcp3422(void) {
  assert(mcp3422Setup(515, 0x68, -1, 0) == 0);
  assert(mcp3422Setup(515, 0x68, 0, 4) == 0);
  assert(used == 0);
  for (int rate = 0; rate < 4; ++rate) {
    assert(mcp3422Setup(515, 0x68, rate, 2) == 1);
    struct wiringPiNodeStruct *node = &nodes[used - 1];
    for (int channel = 0; channel < 4; ++channel) {
      ticks = 0;
      int value = node->analogRead(node, 515 + channel);
      assert(value == (rate == 3 ? 0x12345 : 0x123));
      assert(last_config == (0x80 | (channel << 5) | (rate << 2) | 2));
      negative = 1; ticks = 0;
      assert(node->analogRead(node, 515 + channel) == -1);
      negative = 0;
    }
    short_read = 1; ticks = 0; errno = 0;
    assert(node->analogRead(node, 515) == -1 && errno == EIO);
    short_read = 0; busy = 1; ticks = 0; errno = 0;
    assert(node->analogRead(node, 515) == -1 && errno == ETIMEDOUT);
    busy = 0; bus_error = 1; ticks = 0; errno = 0;
    assert(node->analogRead(node, 515) == -1 && errno == EIO);
    bus_error = 0;
  }
}

static void test_ads1115(void) {
  assert(ads1115Setup(777, 0x48) == 1);
  struct wiringPiNodeStruct *node = &nodes[used - 1];
  node->analogWrite(node, 777, 0x1234);
  assert(last_reg == 2 && last_word == 0x3412);
  node->analogWrite(node, 778, -100);
  assert(last_reg == 3 && last_word == __bswap_16((uint16_t)-100));
  last_reg = -1; errno = 0;
  node->analogWrite(node, 779, 7);
  assert(last_reg == -1 && errno == EINVAL);
  ticks = 0;
  assert(node->analogRead(node, 777) == 0x1234);
  negative = 1; ticks = 0;
  assert(node->analogRead(node, 777) == 0);
  ticks = 0;
  assert(node->analogRead(node, 781) == -1);
  negative = 0; busy = 1; ticks = 0; errno = 0;
  assert(node->analogRead(node, 777) == -1 && errno == ETIMEDOUT);
  busy = 0; bus_error = 1; ticks = 0; errno = 0;
  assert(node->analogRead(node, 777) == -1 && errno == EIO);
  bus_error = 0;
}

int main(void) {
  test_mcp3422(); test_ads1115();
  puts("WIRINGOP_ADC_DRIVERS_OK");
  return 0;
}
