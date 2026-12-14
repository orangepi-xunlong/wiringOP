/* Real core + MCP23S17 implementation, with an in-memory SPI register device. */
#include <assert.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include "../wiringPi/wiringPi.c"
#include "../wiringPi/mcp23s17.c"

static unsigned char registers[256];
static int spi_calls;
static int fail_spi;

int wiringPiSPISetup(int channel, int speed)
{
  assert(channel == 0 && speed == MCP_SPEED);
  ++spi_calls;
  if (fail_spi) {
    errno = ENODEV;
    return -1;
  }
  return 42;
}

int wiringPiSPIDataRW(int channel, unsigned char *data, int count)
{
  assert(channel == 0 && count == 3);
  if (data[0] & 1)
    data[2] = registers[data[1]];
  else {
    registers[data[1]] = data[2];
    if (data[1] == MCP23x17_OLATA)
      registers[MCP23x17_GPIOA] = data[2];
    if (data[1] == MCP23x17_OLATB)
      registers[MCP23x17_GPIOB] = data[2];
    if (data[1] == MCP23x17_GPIOA)
      registers[MCP23x17_OLATA] = data[2];
    if (data[1] == MCP23x17_GPIOB)
      registers[MCP23x17_OLATB] = data[2];
  }
  return count;
}

int main(void)
{
  /* Pretend core setup is complete; all registered pins use fake SPI only. */
  wiringPiSetuped = TRUE;
  wiringPiMode = WPI_MODE_GPIO;
  fail_spi = 1;
  assert(wiringPiSetupPiFace() == -1);
  assert(wiringPiNodes == NULL);
  assert(wiringPiMode == WPI_MODE_GPIO);
  fail_spi = 0;
  registers[MCP23x17_IODIRA] = 0xff;
  registers[MCP23x17_IODIRB] = 0xff;
  assert(wiringPiSetupPiFaceForGpioProg() == 0);
  assert(wiringPiMode == WPI_MODE_GPIO);
  assert(registers[MCP23x17_IODIRA] == 0);
  assert(registers[MCP23x17_IODIRB] == 0xff);
  registers[MCP23x17_GPIOB] = 0xa5;
  assert(digitalRead8(200) == 0xa5);
  digitalWrite8(200, 0x15a);
  assert(registers[MCP23x17_OLATA] == 0x5a);
  assert(digitalRead8(208) == 0x5a);
  assert(wiringPiSetupPiFace() == 0);
  assert(wiringPiMode == WPI_MODE_PIFACE);
  assert(digitalRead8(0) == 0xa5);
  assert(digitalReadByte() == 0xa5);
  digitalWrite8(0, 0xc3);
  assert(digitalRead8(8) == 0xc3);
  digitalWriteByte(0x81);
  assert(registers[MCP23x17_OLATA] == 0x81);
  pullUpDnControl(0, PUD_UP);
  assert(registers[MCP23x17_GPPUB] & 1);
  assert(spi_calls == 2); /* failed attempt + one successful setup; repeat is idempotent */
  assert(_wiringPiPiFaceSetup(201) == -1 && errno == EEXIST);
  assert(_wiringPiPiFaceSetup(0) == -1 && errno == EINVAL);
  assert(digitalRead8(-1) == 0 && errno == EINVAL);
  assert(digitalRead8(INT_MAX) == 0 && errno == EINVAL);
  digitalWrite8(-1, 255);
  assert(registers[MCP23x17_OLATA] == 0x81);
  while (wiringPiNodes != NULL) {
    struct wiringPiNodeStruct *next = wiringPiNodes->next;
    free(wiringPiNodes);
    wiringPiNodes = next;
  }
  puts("WIRINGOP_LEGACY_API_OK");
  return 0;
}
