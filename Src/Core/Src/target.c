
#include "target.h"

#ifdef TARGET_BREAKOUTBOARD

const vpd_table_t vpd_table = {
    .calFreqs = {5600, 5650, 5700, 5750, 5800, 5850, 5900, 5950, 6000},
    .calDBm = {14, 20},
    .calVpd = {
        {1300,1330,1345,1400,1480,1590,1670,1710,1760},
        {1910,1970,1980,2120,2270,2430,2540,2620,2750}
    }
};

#define RACE_MODE                   2
uint8_t saPowerLevelsLut[SA_NUM_POWER_LEVELS] = {1, RACE_MODE, 14, 20};
uint8_t saPowerLevelsLabel[SA_NUM_POWER_LEVELS * POWER_LEVEL_LABEL_LENGTH] = {'0', ' ', ' ',
                                                                              'R', 'C', 'E',
                                                                              '2', '5', ' ',
                                                                              '1', '0', '0'};

#endif

#ifdef TARGET_GRF5857

/* VPD table for the GRF1201 log detector (3.3 V supply) behind the X4C60J1-20G coupler, seeded from the v0.2
 * GRF5857 board (R53 fitted) at 5800 MHz on 2026-12-02 through a verified 6 dB pad (VPD mV -> meter dBm:
 * 2250 -> 20.0 at zero drive, 2348 -> 22.1, 2448 -> 24.0, 2550 -> 25.8, 2680 -> 29.0, 2750 -> 33.0, 2780 -> 33.7)
 * and applied flat across the band.
 *   14 dBm: below the 20 dBm leakage floor of this build, the loop parks the drive at 0 (about 20 dBm out).
 *   30 dBm: the detector is compressed here (~15 mV/dB, +/-30 mV day to day), expect 29-33 dBm.
 *   34 dBm: above the detector's reach, the loop rails the drive and the PA saturates (~33.8 dBm).
 * Per-board values written to the adjustment table (adj_vpdtable) override this.
 */
const vpd_table_t vpd_table = {
    .calFreqs = {5600, 5650, 5700, 5750, 5800, 5850, 5900, 5950, 6000},
    .calDBm = {14, 20, 26, 30, 34},
    .calVpd = {
        {2140, 2140, 2140, 2140, 2140, 2140, 2140, 2140, 2140},
        {2260, 2260, 2260, 2260, 2260, 2260, 2260, 2260, 2260},
        {2560, 2560, 2560, 2560, 2560, 2560, 2560, 2560, 2560},
        {2700, 2700, 2700, 2700, 2700, 2700, 2700, 2700, 2700},
        {2850, 2850, 2850, 2850, 2850, 2850, 2850, 2850, 2850}
    }
};

#define RACE_MODE                   2
uint8_t saPowerLevelsLut[SA_NUM_POWER_LEVELS] = {1, RACE_MODE, 14, 20, 26, 30, 34};
uint8_t saPowerLevelsLabel[SA_NUM_POWER_LEVELS * POWER_LEVEL_LABEL_LENGTH] = {'0', ' ', ' ',
                                                                              'R', 'C', 'E',
                                                                              '2', '5', ' ',
                                                                              '1', '0', '0',
                                                                              '4', '0', '0',
                                                                              '1', 'W', ' ',
                                                                              '2', '.', '5'};

#endif

#ifdef TARGET_RTC76401

/* Default VPD table seeded from the RTC76401 datasheet power detector curve
 * (Vpd typ: 0.07V @ 0dBm, 0.08V @ 5dBm, 0.45V @ 26dBm, 0.62V @ 29dBm),
 * interpolated to the calibrated power levels and applied flat across the band.
 * These are uncalibrated defaults: per-board values measured on real hardware
 * should be written to the adjustment table (adj_vpdtable) which overrides this.
 */
const vpd_table_t vpd_table = {
    .calFreqs = {5600, 5650, 5700, 5750, 5800, 5850, 5900, 5950, 6000},
    .calDBm = {14, 20, 26, 30},
    .calVpd = {
        {240, 240, 240, 240, 240, 240, 240, 240, 240},
        {345, 345, 345, 345, 345, 345, 345, 345, 345},
        {450, 450, 450, 450, 450, 450, 450, 450, 450},
        {680, 680, 680, 680, 680, 680, 680, 680, 680}
    }
};

#define RACE_MODE                   2
uint8_t saPowerLevelsLut[SA_NUM_POWER_LEVELS] = {1, RACE_MODE, 14, 20, 26, 30};
uint8_t saPowerLevelsLabel[SA_NUM_POWER_LEVELS * POWER_LEVEL_LABEL_LENGTH] = {'0', ' ', ' ',
                                                                              'R', 'C', 'E',
                                                                              '2', '5', ' ',
                                                                              '1', '0', '0',
                                                                              '4', '0', '0',
                                                                              '1', 'W', ' '};

#endif

