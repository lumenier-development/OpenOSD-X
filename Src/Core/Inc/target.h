#ifndef __TARGET_H
#define __TARGET_H

#include <stdint.h>


#define CAL_FREQ_SIZE 9
#define POWER_LEVEL_LABEL_LENGTH    3


#ifdef TARGET_BREAKOUTBOARD

#define TEMP_WARNING_DEG        70  /* warning temperrature (degree) */
#define TEMP_WARNING_POWERINDEX 1   /* warning power (vpd_table.calVpd[TEMP_WARNING_POWERINDEX]) */
#define TEMP_DANGER_DEG         90  /* danger temparature (degree) */
#define TEMP_DANGER_POWERINDEX  0   /* danger power (vpd_table.calVpd[TEMP_DANGER_POWERINDEX]) */
#define VTX_DEFAULT_POWER_INDEX     3    /* Default power level index (25mW) */
#define VTX_TABLE_NEW_POWER_COUNT   4    /* vtx table power count */
#define SA_NUM_POWER_LEVELS         VTX_TABLE_NEW_POWER_COUNT
#define CAL_DBM_SIZE 2
#define VREF_MAX_MV  2850           /* max vref voltage */
#define VREF_INIT_MV 1800           /* initial vref voltage (first boot, before closed loop adapts) */

#endif

#ifdef TARGET_RTC76401

/* RichWave RTC76401 4.88-6.06GHz 2.5W power amplifier.
 * Analog control, same wiring concept as the reference design:
 *   DAC1_CH2 -> VREF (pin 1)  bias / power control, off <= 0.4V, on 2.8-3.3V
 *   ADC2     <- VPD  (pin 19) built-in power detector output
 */
#define TEMP_WARNING_DEG        70  /* warning temperrature (degree) */
#define TEMP_WARNING_POWERINDEX 1   /* warning power (vpd_table.calVpd[TEMP_WARNING_POWERINDEX]) */
#define TEMP_DANGER_DEG         90  /* danger temparature (degree) */
#define TEMP_DANGER_POWERINDEX  0   /* danger power (vpd_table.calVpd[TEMP_DANGER_POWERINDEX]) */
#define VTX_DEFAULT_POWER_INDEX     3    /* Default power level index (25mW) */
#define VTX_TABLE_NEW_POWER_COUNT   6    /* vtx table power count */
#define SA_NUM_POWER_LEVELS         VTX_TABLE_NEW_POWER_COUNT
#define CAL_DBM_SIZE 4
#define VREF_MAX_MV  3300           /* max vref voltage (datasheet VREF(H) max 3.3V) */
#define VREF_INIT_MV 1200           /* initial vref voltage, conservative for 2.5W PA; loop adapts and saves */

#endif

#ifndef TARGET_NOVTX
typedef struct vpd_table_def {
    char magic[4];
    uint16_t calFreqs[CAL_FREQ_SIZE];
    uint8_t calDBm[CAL_DBM_SIZE];
    uint16_t calVpd[CAL_DBM_SIZE][CAL_FREQ_SIZE];
} vpd_table_t;
extern const vpd_table_t vpd_table;
extern uint8_t saPowerLevelsLut[SA_NUM_POWER_LEVELS];
extern uint8_t saPowerLevelsLabel[SA_NUM_POWER_LEVELS * POWER_LEVEL_LABEL_LENGTH];
#endif


#endif

