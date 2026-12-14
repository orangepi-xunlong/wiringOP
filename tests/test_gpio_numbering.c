/* Exercise the actual dispatch and MMIO code using ordinary memory only. */
#include <assert.h>
#include <stdint.h>
#include <signal.h>
#include <string.h>
#include "../wiringPi/wiringPi.c"

static uint32_t bank1[BLOCK_SIZE / sizeof(uint32_t)];
static uint32_t clocks[BLOCK_SIZE / sizeof(uint32_t)];
static uint32_t bank4[BLOCK_SIZE / sizeof(uint32_t)];
static uint32_t ioc[BLOCK_SIZE / sizeof(uint32_t)];
static uint32_t bank0[BLOCK_SIZE / sizeof(uint32_t)];
static uint32_t pmu1_ioc[BLOCK_SIZE / sizeof(uint32_t)];
static uint32_t pmu2_ioc[BLOCK_SIZE / sizeof(uint32_t)];
static uint32_t pmu_clocks[BLOCK_SIZE / sizeof(uint32_t)];
static int extension_value;
static volatile sig_atomic_t changing_register;

static void update_register(int signum)
{
  (void)signum;
  if (changing_register != 0)
    _exit(99); /* An optimizer-hoisted read must fail instead of hanging. */
  changing_register = 1;
  alarm(1);
}

static void check_volatile_mmio(void)
{
  uint32_t *saved = rk3588_soc_info_t.gpio1_base;
  struct sigaction action = {0}, previous;
  action.sa_handler = update_register;
  assert(sigemptyset(&action.sa_mask) == 0);
  assert(sigaction(SIGALRM, &action, &previous) == 0);
  changing_register = 0;
  rk3588_soc_info_t.gpio1_base = (uint32_t *)&changing_register;
  alarm(1);
  while (readR(RK3588_GPIO1_BASE) == 0) { }
  alarm(0);
  assert(changing_register == 1);
  rk3588_soc_info_t.gpio1_base = saved;
  assert(sigaction(SIGALRM, &previous, NULL) == 0);
}

static void extension_write(struct wiringPiNodeStruct *node, int pin, int value)
{
  assert(node != NULL && pin == 131);
  extension_value = value;
}

static void check_write(int numbering, int pin)
{
  wiringPiMode = numbering;
  bank1[0] = 0x20;
  digitalWrite(pin, HIGH);
  assert((bank1[0] & 0xffffU) == 0x28U);
  digitalWrite(pin, LOW);
  assert((bank1[0] & 0xffffU) == 0x20U);
}

static void check_mux(int global)
{
  wiringPiMode = WPI_MODE_GPIO;
  for (int mode = 2; mode <= 16; ++mode) {
    pinModeAlt(global, mode);
    assert(orangepi_get_gpio_mode(global) == mode);
    assert(getAlt(global) == mode);
  }
  pinModeAlt(global, 0);
  assert(getAlt(global) == 0);
  pinModeAlt(global, 1);
  assert(getAlt(global) == 1);
  pinModeAlt(global, 11);
  assert(getAlt(global) == 11);
  pinModeAlt(global, -1);
  assert(getAlt(global) == 11);
  pinModeAlt(global, 17);
  assert(getAlt(global) == 11);
}

int main(void)
{
  int descriptors[2];
  char output[4];
  OrangePiModel = PI_MODEL_5B;
  ORANGEPI_PIN_MASK = ORANGEPI_PIN_MASK_5B;
  pinToGpio = pinToGpio_5B;
  physToGpio = physToGpio_5B;
  rk3588_soc_info_t.gpio1_base = bank1;
  rk3588_soc_info_t.cur_base = clocks;
  rk3588_soc_info_t.gpio4_base = bank4;
  rk3588_soc_info_t.bus_ioc_base = ioc;
  rk3588_soc_info_t.gpio0_base = bank0;
  rk3588_soc_info_t.pmu1_ioc_base = pmu1_ioc;
  rk3588_soc_info_t.pmu2_ioc_base = pmu2_ioc;
  rk3588_soc_info_t.pmu1cur_base = pmu_clocks;
  wiringPiSetuped = TRUE;

  check_write(WPI_MODE_PINS, 15);
  check_write(WPI_MODE_PHYS, 26);
  check_write(WPI_MODE_GPIO, 35);

  /* 5B omits the PowerKey contact: its wPi numbers differ from the 5. */
  assert(physToGpio_5B[22] == -1);
  OrangePiModel = PI_MODEL_5;
  ORANGEPI_PIN_MASK = ORANGEPI_PIN_MASK_5;
  pinToGpio = pinToGpio_5;
  physToGpio = physToGpio_5;
  check_write(WPI_MODE_PINS, 16);
  check_write(WPI_MODE_PHYS, 26);
  check_write(WPI_MODE_GPIO, 35);

  /* Bank 4 must not be mistaken for a numbered extension device. */
  wiringPiMode = WPI_MODE_GPIO;
  bank4[0] = 0x20;
  digitalWrite(131, HIGH);
  assert((bank4[0] & 0xffffU) == 0x28U);
  digitalWrite(131, LOW);
  assert((bank4[0] & 0xffffU) == 0x20U);
  bank4[RK3588_GPIO_EXT_PORT_OFFSET / 4] = 8;
  assert(digitalRead(131) == HIGH);
  bank4[RK3588_GPIO_EXT_PORT_OFFSET / 4] = 0;
  assert(digitalRead(131) == LOW);
  pinMode(131, OUTPUT);
  assert((bank4[RK3588_GPIO_SWPORT_DDR_L_OFFSET / 4] & 8U) == 8U);
  pinMode(131, INPUT);
  assert((bank4[RK3588_GPIO_SWPORT_DDR_L_OFFSET / 4] & 8U) == 0U);

  /* An explicitly registered extension retains priority on overlapping IDs. */
  struct wiringPiNodeStruct extension = {0};
  extension.pinBase = extension.pinMax = 131;
  extension.digitalWrite = extension_write;
  wiringPiNodes = &extension;
  digitalWrite(131, HIGH);
  assert(extension_value == HIGH);
  assert((bank4[0] & 0xffffU) == 0x20U);
  wiringPiNodes = NULL;

  check_mux(47); /* GPIO1_B7: I2C mux state 11 -> GPIO -> state 11. */
  assert(ioc[0x2c / 4] == (0xf0000000U | (10U << 12)));
  wiringPiMode = WPI_MODE_PINS;
  pinModeAlt(0, 0);
  assert(getAlt(0) == 0);
  wiringPiMode = WPI_MODE_PHYS;
  pinModeAlt(3, 11);
  assert(getAlt(3) == 11);
  check_mux(131); /* Global GPIO > 63 must not wrap in getAlt. */
  check_mux(28); /* GPIO0_D4: PMU2 and BUS_IOC for mux >= 8. */
  assert((pmu2_ioc[0x10 / 4] & 0xfU) == 8U);
  assert((ioc[0x1c / 4] & 0xfU) == 10U);
  assert(orangepi_set_gpio_alt(-1, 3) == -1);
  assert(orangepi_set_gpio_alt(160, 3) == -1);
  assert(orangepi_set_gpio_alt(47, 16) == -1);
  assert(getAlt(-1) == -1);
  assert(getAlt(160) == -1);
  check_volatile_mmio();

  wiringPiMode = WPI_MODE_UNINITIALISED;
  bank1[0] = 0x20;
  digitalWrite(35, HIGH);
  assert(bank1[0] == 0x20);

  assert(pipe(descriptors) == 0);
  sysFds[35] = descriptors[1];
  wiringPiMode = WPI_MODE_GPIO_SYS;
  digitalWrite(35, LOW);
  digitalWrite(35, HIGH);
  assert(read(descriptors[0], output, sizeof(output)) == 4);
  assert(memcmp(output, "0\n1\n", 4) == 0);
  close(descriptors[0]);
  close(descriptors[1]);
  puts("WIRINGOP_GPIO_NUMBERING_OK");
  return 0;
}
