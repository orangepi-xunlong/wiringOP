# Hardware-independent regression builds; production build defaults are unchanged.
CC ?= cc
BUILD_DIR ?= .build
TEST_CFLAGS ?= -O3 -flto=auto
BASE_FLAGS = -std=gnu11 -D_GNU_SOURCE -D_DEFAULT_SOURCE -Wall -Wextra -Wformat=2 -Werror -UNDEBUG -ffunction-sections -fdata-sections -I../wiringPi -I../devLib
TEST_LIBS = -Wl,--gc-sections -pthread -lm

ALL_TESTS = test_gpio_numbering test_legacy_api test_soft_signals test_peripheral_drivers test_adc_drivers test_ds18b20 test_spi test_uart_some
TESTS = $(foreach test,$(ALL_TESTS),$(if $(wildcard $(test).c),$(test)))

.PHONY: check clean
check: $(addprefix $(BUILD_DIR)/,$(TESTS))
	@set -e; for test in $^; do "$$test"; done

$(BUILD_DIR):
	mkdir -p "$@"

$(BUILD_DIR)/test_gpio_numbering: test_gpio_numbering.c | $(BUILD_DIR)
	$(CC) $(BASE_FLAGS) $(TEST_CFLAGS) $^ $(TEST_LIBS) -o "$@"

$(BUILD_DIR)/test_legacy_api: test_legacy_api.c | $(BUILD_DIR)
	$(CC) $(BASE_FLAGS) $(TEST_CFLAGS) $^ $(TEST_LIBS) -o "$@"

$(BUILD_DIR)/test_soft_signals: test_soft_signals.c ../wiringPi/softPwm.c ../wiringPi/softTone.c ../wiringPi/softServo.c | $(BUILD_DIR)
	$(CC) $(BASE_FLAGS) $(TEST_CFLAGS) $^ $(TEST_LIBS) -Wl,--wrap=pthread_create -o "$@"

$(BUILD_DIR)/test_peripheral_drivers: test_peripheral_drivers.c ../wiringPi/oled.c ../wiringPi/w25q64.c ../wiringPi/sr595.c ../devLib/lcd.c ../devLib/lcd128x64.c | $(BUILD_DIR)
	$(CC) $(BASE_FLAGS) $(TEST_CFLAGS) $^ $(TEST_LIBS) -Wl,--wrap=write -Wl,--wrap=close -o "$@"

$(BUILD_DIR)/test_adc_drivers: test_adc_drivers.c ../wiringPi/ads1115.c ../wiringPi/mcp3422.c | $(BUILD_DIR)
	$(CC) $(BASE_FLAGS) $(TEST_CFLAGS) $^ $(TEST_LIBS) -Wl,--wrap=read -Wl,--wrap=clock_gettime -o "$@"

$(BUILD_DIR)/test_ds18b20: test_ds18b20.c | $(BUILD_DIR)
	$(CC) $(BASE_FLAGS) $(TEST_CFLAGS) $^ $(TEST_LIBS) -o "$@"

$(BUILD_DIR)/test_spi: test_spi.c ../wiringPi/wiringPiSPI.c | $(BUILD_DIR)
	$(CC) $(BASE_FLAGS) $(TEST_CFLAGS) $^ $(TEST_LIBS) -Wl,--wrap=open -Wl,--wrap=ioctl -o "$@"
$(BUILD_DIR)/test_uart_some: test_uart_some.c ../wiringPi/wiringSerial.c | $(BUILD_DIR)
	$(CC) $(BASE_FLAGS) $(TEST_CFLAGS) $^ $(TEST_LIBS) -o "$@"

clean:
	rm -f $(addprefix $(BUILD_DIR)/,$(TESTS))
