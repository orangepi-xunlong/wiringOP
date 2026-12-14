# Hardware-independent regression builds; production build defaults are unchanged.
CC ?= cc
BUILD_DIR ?= .build
TEST_CFLAGS ?= -O3 -flto=auto
BASE_FLAGS = -std=gnu11 -D_GNU_SOURCE -D_DEFAULT_SOURCE -Wall -Wextra -Wformat=2 -Werror -UNDEBUG -ffunction-sections -fdata-sections -I../wiringPi -I../devLib
TEST_LIBS = -Wl,--gc-sections -pthread -lm

TESTS = test_uart_some

.PHONY: check clean
check: $(addprefix $(BUILD_DIR)/,$(TESTS))
	@set -e; for test in $^; do "$$test"; done

$(BUILD_DIR):
	mkdir -p "$@"

$(BUILD_DIR)/test_uart_some: test_uart_some.c ../wiringPi/wiringSerial.c | $(BUILD_DIR)
	$(CC) $(BASE_FLAGS) $(TEST_CFLAGS) $^ $(TEST_LIBS) -o "$@"

clean:
	rm -f $(addprefix $(BUILD_DIR)/,$(TESTS))
