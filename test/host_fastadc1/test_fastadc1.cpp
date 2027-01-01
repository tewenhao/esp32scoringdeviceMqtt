// Host test for the C-03 bounded ADC read in src/FastADC1.h.
// Compiles the real inline read against a fake SENS register and a fake
// cycle counter. See README.md for how to run it.
#include <cstdint>
#include <cstdio>

#define FAST_ADC1_HOST_TEST 1
#define CONFIG_ESP32_DEFAULT_CPU_FREQ_MHZ 240

extern "C" {
#include "soc/sens_struct.h"
volatile sens_dev_t SENS;
volatile bool fast_adc1_timeout_flag = false;
}

// Fake clock: every poll of the cycle counter advances it by kStep cycles.
// The conversion finishes once kConversionCycles have passed after a start,
// or never when g_stalled is set.
static uint32_t g_now = 0;
static uint32_t g_start_at = 0;
static bool g_stalled = false;
static uint32_t g_polls = 0;
static const uint32_t kStep = 24; // about 0.1 us per poll at 240 MHz
static const uint32_t kConversionCycles = 240 * 8; // 8 us conversion
static const uint16_t kData = 1234;

static inline uint32_t fast_adc1_ccount(void) {
  ++g_polls;
  if (SENS.sar_meas_start1.meas1_start_sar && g_start_at == 0)
    g_start_at = g_now ? g_now : 1;
  g_now += kStep;
  if (!g_stalled && SENS.sar_meas_start1.meas1_start_sar &&
      g_now - g_start_at >= kConversionCycles) {
    SENS.sar_meas_start1.meas1_done_sar = 1;
    SENS.sar_meas_start1.meas1_data_sar = kData;
  }
  return g_now;
}

#include "FastADC1.h"

static int g_failures = 0;
#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);              \
      ++g_failures;                                                            \
    }                                                                          \
  } while (0)

static void reset_fake(bool stalled, uint32_t now = 1000) {
  SENS.sar_meas_start1.sar1_en_pad = 0;
  SENS.sar_meas_start1.meas1_start_sar = 0;
  SENS.sar_meas_start1.meas1_done_sar = 0;
  SENS.sar_meas_start1.meas1_data_sar = 0;
  g_now = now;
  g_start_at = 0;
  g_stalled = stalled;
  g_polls = 0;
  fast_adc1_clear_timeout();
}

int main() {
  // 1. A normal conversion returns its data and sets no fault.
  reset_fake(false);
  int v = fast_adc1_get_raw_inline(ADC1_CHANNEL_6);
  CHECK(v == kData);
  CHECK(!fast_adc1_timed_out());
  CHECK(SENS.sar_meas_start1.sar1_en_pad == (1u << 6));
  CHECK(SENS.sar_meas_start1.meas1_start_sar == 0);

  // 2. A stalled conversion gives up after the timeout, not forever.
  reset_fake(true);
  v = fast_adc1_get_raw_inline(ADC1_CHANNEL_0);
  CHECK(v == 0);
  CHECK(fast_adc1_timed_out());
  CHECK(SENS.sar_meas_start1.meas1_start_sar == 0); // conversion abandoned
  uint32_t waited = g_now - 1000;
  CHECK(waited > FAST_ADC1_TIMEOUT_CYCLES);
  CHECK(waited <= FAST_ADC1_TIMEOUT_CYCLES + 2 * kStep);

  // 3. After a timeout, later reads return at once (one timeout per tick).
  uint32_t polls_before = g_polls;
  g_stalled = false;
  v = fast_adc1_get_raw_inline(ADC1_CHANNEL_3);
  CHECK(v == 0);
  CHECK(g_polls == polls_before); // did not even start a conversion
  CHECK(fast_adc1_timed_out());

  // 4. Clearing the flag lets a working ADC read normally again.
  reset_fake(false);
  v = fast_adc1_get_raw_inline(ADC1_CHANNEL_7);
  CHECK(v == kData);
  CHECK(!fast_adc1_timed_out());

  // 5. The cycle counter wrapping around mid-wait does not cause a false
  //    timeout, and a real stall across the wrap still times out.
  reset_fake(false, 0xFFFFFFFFu - 100);
  v = fast_adc1_get_raw_inline(ADC1_CHANNEL_4);
  CHECK(v == kData);
  CHECK(!fast_adc1_timed_out());
  reset_fake(true, 0xFFFFFFFFu - 100);
  v = fast_adc1_get_raw_inline(ADC1_CHANNEL_4);
  CHECK(v == 0);
  CHECK(fast_adc1_timed_out());

  // 6. The timeout stays inside one 150 us scan tick at 240 MHz.
  CHECK(FAST_ADC1_TIMEOUT_CYCLES == 100u * 240u);
  CHECK(FAST_ADC1_TIMEOUT_CYCLES < 150u * 240u);

  if (g_failures == 0)
    std::printf("=== all FastADC1 timeout checks passed ===\n");
  return g_failures == 0 ? 0 : 1;
}
