/* Device driver boundaries and lifecycle without real GPIO, I2C or SPI. */
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "wiringPi.h"
#include "oled.h"
#include "w25q64.h"
#include "lcd.h"
#include "lcd128x64.h"
#include "sr595.h"

static int failed_io;
static int busy;
static unsigned int fake_ms;
static unsigned char touched[1024];
static struct wiringPiNodeStruct extension;
static int capture_shift, shifted[32], shift_count;

struct wiringPiNodeStruct *wiringPiNewNode(int base, int count)
{
  memset(&extension, 0, sizeof(extension));
  extension.pinBase = base;
  extension.pinMax = base + count - 1;
  return &extension;
}

ssize_t __wrap_write(int fd, const void *data, size_t count)
{
  (void)data;
  assert(fd == 77);
  if (failed_io) { errno = EIO; return -1; }
  return (ssize_t)count;
}

int __wrap_close(int fd)
{
  assert(fd == 77);
  return 0;
}

int wiringPiI2CSetupInterface(const char *path, int address)
{
  (void)path; (void)address;
  return 77;
}

void pinMode(int pin, int mode)
{
  assert(pin >= 0 && pin < 1024 && mode == OUTPUT);
  touched[pin] = 1;
}

void digitalWrite(int pin, int value)
{
  assert(pin >= 0 && pin < 1024);
  touched[pin] = 1;
  if (capture_shift && pin == 47) {
    assert(shift_count < 32);
    shifted[shift_count++] = value;
  }
}

void delay(unsigned int ms) { (void)ms; }
void delayMicroseconds(unsigned int us) { (void)us; }
unsigned int millis(void) { fake_ms += 100000; return fake_ms; }

int wiringPiSPIDataRW(int channel, unsigned char *data, int count)
{
  assert(channel == 4);
  if (failed_io) { errno = EIO; return -1; }
  if (data[0] == 5)
    data[1] = (unsigned char)busy;
  if (data[0] == 3 || data[0] == 11) {
    int prefix = data[0] == 3 ? 4 : 5;
    for (int i = prefix; i < count; ++i)
      data[i] = (unsigned char)(i - prefix);
  }
  return count;
}

int main(void)
{
  struct display_info display = {0};
  display.file = -1;
  assert(oled_open(&display, "unused") == 0);
  oled_putpixel(&display, 127, 63, 1);
  assert(display.buffer[7][127] == 128);
  oled_putpixel(&display, 0, 64, 1);
  assert(errno == EINVAL);
  assert(oled_init(&display) == 0);
  failed_io = 1;
  assert(oled_send_buffer(&display) == -1);
  assert(oled_init(&display) == -1);
  failed_io = 0;
  assert(oled_close(&display) == 0 && display.file == -1);
  assert(oled_close(&display) == 0);
  int handle = lcdInit(2, 16, 4, 47, 46, 131, 132, 138, 139, -1, -1, -1, -1);
  assert(handle >= 0);
  lcdPosition(handle, 0, 1);
  lcdPuts(handle, "GPIO");
  assert(lcdClose(handle) == 0);
  assert(lcdClose(handle) == -1);
  int again = lcdInit(2, 16, 4, 47, 46, 131, 132, 138, 139, -1, -1, -1, -1);
  assert(again == handle);
  assert(lcdClose(again) == 0);
  memset(touched, 0, sizeof(touched));
  int pins[12] = {47,46,54,131,132,138,29,139,28,59,58,49};
  assert(lcd128x64setupPins(47,46,54,131,132,138,29,139,28,59,58,49) == 0);
  lcd128x64point(127,63,1);
  lcd128x64update();
  for (int i = 0; i < 1024; ++i) {
    int allowed = 0;
    for (int j = 0; j < 12; ++j)
      allowed |= i == pins[j];
    assert(!touched[i] || allowed);
  }
  assert(lcd128x64setupPins(47,47,54,131,132,138,29,139,28,59,58,49) == -1);
  W25Q64_begin(4);
  unsigned char bytes[4];
  for (int i = 0; i < 64; ++i) {
    assert(W25Q64_read(0,bytes,4) == 4);
    assert(W25Q64_fastread(0,bytes,4) == 4);
  }
  assert(bytes[0] == 0 && bytes[3] == 3);
  assert(W25Q64_read(8388608,bytes,1) == 0);
  assert(W25Q64_pageWrite(0,255,bytes,2) == 0);
  assert(W25Q64_pageWrite(0,0,bytes,4) == 4);
  busy = 1;
  assert(!W25Q64_eraseSector(0,true) && errno == ETIMEDOUT);
  busy = 0;
  failed_io = 1;
  assert(W25Q64_read(0,bytes,4) == 0);
  assert(!W25Q64_eraseSector(0,false));
  assert(!W25Q64_erase64Block(0,false));
  failed_io = 0;
  assert(!W25Q64_eraseSector(2048,false));
  assert(sr595Setup(512, 33, 47, 46, 54) == -1);
  assert(sr595Setup(512, 32, 47, 46, 54) == 1);
  capture_shift = 1;
  extension.digitalWrite(&extension, 512 + 31, HIGH);
  assert(extension.data3 == (1U << 31) && shift_count == 32);
  assert(shifted[0] == 1);
  for (int bit = 1; bit < 32; ++bit) assert(shifted[bit] == 0);
  shift_count = 0;
  extension.digitalWrite(&extension, 512 + 31, LOW);
  assert(extension.data3 == 0 && shift_count == 32);
  for (int bit = 0; bit < 32; ++bit) assert(shifted[bit] == 0);
  puts("WIRINGOP_PERIPHERAL_DRIVERS_OK");
  return 0;
}
