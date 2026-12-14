/* SPI regression tests use link-time syscall wrappers, never physical SPI. */
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <linux/spi/spidev.h>
#include "wiringPiSPI.h"

static char lastDevice[64];
static int lastOpened = -1;
static int failIoctl;
static int opens;

extern int __real_open(const char *path, int flags, ...);

int __wrap_open(const char *path, int flags, ...)
{
  (void)flags;
  assert(strlen(path) < sizeof(lastDevice));
  strcpy(lastDevice, path);
  ++opens;
  lastOpened = __real_open("/dev/null", O_RDWR | O_CLOEXEC);
  return lastOpened;
}

int __wrap_ioctl(int fd, unsigned long operation, ...)
{
  void *argument;
  va_list arguments;
  assert(fcntl(fd, F_GETFD) >= 0);
  if (failIoctl) {
    failIoctl = 0;
    errno = ENOTTY;
    return -1;
  }
  va_start(arguments, operation);
  argument = va_arg(arguments, void *);
  va_end(arguments);
  if (operation == SPI_IOC_MESSAGE(1)) {
    struct spi_ioc_transfer *transfer = argument;
    unsigned char *buffer = (unsigned char *)(uintptr_t)transfer->rx_buf;
    uint32_t index;
    for (index = 0; index < transfer->len; ++index)
      buffer[index] ^= 0xff;
    return (int)transfer->len;
  }
  return 0;
}

int main(void)
{
  unsigned char data[] = {0x00, 0x55, 0xaa};
  int original, successfulOpens;
  assert(wiringPiSPIGetFd(0) == -1 && errno == EBADF);
  assert(wiringPiSPIGetFd(-1) == -1 && errno == EINVAL);
  assert(wiringPiSPIDataRW(16, data, 3) == -1 && errno == EINVAL);
  original = wiringPiSPISetupMode(4, 1, 1000000, 0);
  assert(original >= 0);
  assert(strcmp(lastDevice, "/dev/spidev4.1") == 0);
  assert(wiringPiSPIGetFd(4) == original);
  assert(wiringPiSPIDataRW(4, data, 3) == 3);
  assert(data[0] == 0xff && data[1] == 0xaa && data[2] == 0x55);
  assert(wiringPiSPIDataRW(4, NULL, 1) == -1 && errno == EINVAL);
  assert(wiringPiSPIDataRW(4, data, -1) == -1 && errno == EINVAL);

  failIoctl = 1;
  assert(wiringPiSPISetupMode(4, 0, 1000000, 0) == -1 && errno == ENOTTY);
  assert(fcntl(lastOpened, F_GETFD) == -1 && errno == EBADF);
  assert(wiringPiSPIGetFd(4) == original);
  assert(fcntl(original, F_GETFD) >= 0);
  successfulOpens = opens;
  assert(wiringPiSPISetupMode(4, -1, 1000000, 0) == -1 && errno == EINVAL);
  assert(wiringPiSPISetupMode(4, 0, 0, 0) == -1 && errno == EINVAL);
  assert(wiringPiSPISetupMode(4, 0, 1000000, 256) == -1 && errno == EINVAL);
  assert(opens == successfulOpens);
  assert(wiringPiSPISetupMode(15, 1234567890, 500000, SPI_CS_HIGH) >= 0);
  assert(strcmp(lastDevice, "/dev/spidev15.1234567890") == 0);
  assert(wiringPiSPIClose(15) == 0);
  assert(wiringPiSPIClose(4) == 0);
  assert(fcntl(original, F_GETFD) == -1 && errno == EBADF);
  assert(wiringPiSPIGetFd(4) == -1 && errno == EBADF);
  assert(wiringPiSPIDataRW(4, data, 3) == -1 && errno == EBADF);
  assert(wiringPiSPIClose(4) == 0);
  puts("WIRINGOP_SPI_REGRESSION_OK");
  return 0;
}
