#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "driver/adc.h"
#include "soc/sens_reg.h"
#include "soc/sens_struct.h"
// If you have different pins, change below defines
/*#define cl_analog 36
#define bl_analog 39
#define piste_analog 34
#define cr_analog 35
#define br_analog 32*/
// Below table uses AD channels and not pin numbers.
// ADC1 channel 0 = GPIO36, 3 = GPIO39, 4 = GPIO32, 6 = GPIO34, 7 = GPIO35
// (confirmed for our PCB, C-02).
#define cl_analog 0
#define bl_analog 3
#define piste_analog 6
#define cr_analog 7
#define br_analog 4

#ifdef FIRST_PROTO
#define al_driver 22
#define bl_driver 21
#define cl_driver 23
#define ar_driver 05
#define br_driver 04
#define cr_driver 18
#define piste_driver 19
#endif

#ifdef SECOND_PROTO
#define al_driver 33
#define bl_driver 21
#define cl_driver 23
#define ar_driver 25
#define br_driver 05
#define cr_driver 18
#define piste_driver 19
#endif

#ifdef __cplusplus
extern "C" {
#endif
void adc1_fast_begin(void);
int fast_adc1_get_raw(adc1_channel_t channel);
void adc1_fast_register_channel(adc1_channel_t channel);
void adc1_fast_begin_unsafe(void);

// C-03: a conversion that never finishes must not freeze the sensor task.
// The wait for "done" is bounded by the CPU cycle counter. On timeout the
// read returns 0 and sets fast_adc1_timeout_flag; every later read returns 0
// at once until the flag is cleared, so a stall costs one timeout per scan
// tick, not one per measurement. 0 is NOT a safe value (it fakes an open
// tip), so callers must check fast_adc1_timed_out() and discard the tick.
// A normal conversion takes a few microseconds; 100 us is a wide margin
// that still fits inside one 150 us scan tick.
#ifndef CONFIG_ESP32_DEFAULT_CPU_FREQ_MHZ
#define CONFIG_ESP32_DEFAULT_CPU_FREQ_MHZ 240
#endif
#define FAST_ADC1_TIMEOUT_US 100
#define FAST_ADC1_TIMEOUT_CYCLES                                               \
  ((uint32_t)FAST_ADC1_TIMEOUT_US * (uint32_t)CONFIG_ESP32_DEFAULT_CPU_FREQ_MHZ)

extern volatile bool fast_adc1_timeout_flag; // defined in FastADC1.c

#ifndef FAST_ADC1_HOST_TEST // test/host_fastadc1 supplies its own clock
static inline uint32_t fast_adc1_ccount(void) {
  uint32_t ccount;
  __asm__ __volatile__("rsr %0, ccount" : "=a"(ccount));
  return ccount;
}
#endif

static inline void fast_adc1_clear_timeout(void) {
  fast_adc1_timeout_flag = false;
}

static inline bool fast_adc1_timed_out(void) { return fast_adc1_timeout_flag; }

static inline int fast_adc1_get_raw_inline(adc1_channel_t channel) {
  if (fast_adc1_timeout_flag) {
    return 0; // a read already stalled; the caller discards this tick
  }
  SENS.sar_meas_start1.sar1_en_pad = 1 << channel;
  SENS.sar_meas_start1.meas1_start_sar = 1;
  const uint32_t start = fast_adc1_ccount();
  while (SENS.sar_meas_start1.meas1_done_sar == 0) {
    if ((uint32_t)(fast_adc1_ccount() - start) > FAST_ADC1_TIMEOUT_CYCLES) {
      SENS.sar_meas_start1.meas1_start_sar = 0; // abandon this conversion
      fast_adc1_timeout_flag = true;
      return 0;
    }
  }
  SENS.sar_meas_start1.meas1_start_sar = 0;
  return SENS.sar_meas_start1.meas1_data_sar;
}

#ifdef __cplusplus
}
#endif
