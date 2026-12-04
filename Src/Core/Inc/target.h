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
 *   DAC1_CH2 -> Q1 base      modulator drive (v2) / VREF bias enable (v1)
 *   PA8      -> VREF (pin 1)  PA enable, off <= 0.4V, on 2.8-3.3V (v2)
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
/* Board v2 (Q1 drive control): DAC1_CH2 sets the RTC6705 output-stage supply through Q1, so the VPD
 * closed loop controls modulator drive, and the RTC76401 VREF pin is a plain on/off enable on PA8
 * (PA_EN, active high, 10k pull-down keeps the PA off through reset).
 * Board v1 (DAC wired straight to VREF) needs PA_VREF_SWITCH instead of PA_EN_Pin. */
#define PA_EN_Pin               GPIO_PIN_8
#define PA_EN_GPIO_Port         GPIOA
#define PA_EN_ACTIVE_HIGH       1
//#define PA_VREF_SWITCH 1         /* v1 board only: drive VREF as an on/off enable, no VPD closed loop */
#define VREF_INIT_MV 1200           /* initial vref voltage, conservative for 2.5W PA; loop adapts and saves */

#endif

#ifdef TARGET_GRF5857

/* Guerrilla RF GRF5857 2.5W power amplifier board (ANALOG_VTX_GRF5857, 2026-09-29).
 *   DAC1_CH2 -> drive setpoint RTC6705 output-stage supply (modulator drive). v0.1: Q1 emitter follower (NODE = DAC - Vbe).
 *                              v0.2 (2026-11-03): TLV9001 + PMOS regulator, NODE = DAC.
 *   PA8      -> VSHDN (pin 12) GRF5857 shutdown: >= 2 V disables, <= 0.8 V enables; R50 10k pull-up to 3.3 V
 *                              keeps the PA shut down through reset, so PA_EN is ACTIVE LOW here.
 *   PA0      <- PA_PD          GRF1201 log detector (3.3 V supply, ~0.05 V/dB) behind the X4C60J1-20G coupler
 */
#define TEMP_WARNING_DEG        70  /* warning temperrature (degree) */
#define TEMP_WARNING_POWERINDEX 1   /* warning power (vpd_table.calVpd[TEMP_WARNING_POWERINDEX]) */
#define TEMP_DANGER_DEG         90  /* danger temparature (degree) */
#define TEMP_DANGER_POWERINDEX  0   /* danger power (vpd_table.calVpd[TEMP_DANGER_POWERINDEX]) */
#define VTX_DEFAULT_POWER_INDEX     3    /* Default power level index (25mW) */
#define VTX_TABLE_NEW_POWER_COUNT   7    /* vtx table power count */
#define SA_NUM_POWER_LEVELS         VTX_TABLE_NEW_POWER_COUNT
#define CAL_DBM_SIZE 5
#define VREF_MAX_MV  3300           /* max drive DAC voltage (v0.2 board: the PA is saturated by ~900 mV at 5800) */
#define PA_EN_Pin               GPIO_PIN_8
#define PA_EN_GPIO_Port         GPIOA
#define PA_EN_ACTIVE_HIGH       0   /* VSHDN: low = PA enabled */
#define VREF_INIT_MV 0              /* initial drive DAC voltage: v0.2 regulator gives NODE = DAC, 600 mV is already ~33 dBm */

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

