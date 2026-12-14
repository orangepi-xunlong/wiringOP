# Hardware-independent regression tests

Run `make -C tests check` on Linux. The test build enables warnings as errors,
assertions, optimization and LTO without changing the production build defaults.
The tests use modelled register banks, syscall wrappers, temporary files or PTYs;
they do not open physical GPIO, I2C or SPI devices.

For AddressSanitizer and UndefinedBehaviorSanitizer use a separate output directory:

```sh
make -C tests check BUILD_DIR=.build/sanitized TEST_CFLAGS='-O2 -g -fsanitize=address,undefined'
```

Passing these tests does not validate electrical levels, pin mux on a real board,
waveform timing or the capabilities of a particular kernel driver.
