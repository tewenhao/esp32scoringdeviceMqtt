// Host stub: the SAR ADC1 measurement register that FastADC1.h polls.
#pragma once
#include <stdint.h>
typedef struct {
  struct {
    uint32_t sar1_en_pad;
    uint32_t meas1_start_sar;
    uint32_t meas1_done_sar;
    uint32_t meas1_data_sar;
  } sar_meas_start1;
} sens_dev_t;
#ifdef __cplusplus
extern "C" {
#endif
extern volatile sens_dev_t SENS;
#ifdef __cplusplus
}
#endif
