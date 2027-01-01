# FastADC1 bounded read host test (C-03)

Standalone, no-device test for the timeout in `fast_adc1_get_raw_inline()`
(`src/FastADC1.h`). It compiles the real inline function against a fake SAR
ADC register (`soc/sens_struct.h` stub) and a fake CPU cycle counter, and
checks that:

- a normal conversion returns its data and sets no fault;
- a stalled conversion gives up after `FAST_ADC1_TIMEOUT_US` and sets the flag;
- after a timeout, later reads return at once until the flag is cleared;
- a wrap of the cycle counter neither causes nor hides a timeout.

What it cannot check: the real conversion time on the ESP32, and what
`DoFullScan()` does with a fault. Those need the board.

## Run it

```sh
g++ -std=c++14 -g -O0 -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I test/host_fastadc1 -I src \
  test/host_fastadc1/test_fastadc1.cpp -o /tmp/test_fastadc1
/tmp/test_fastadc1
```
