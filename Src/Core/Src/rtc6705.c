#include <stdbool.h>
#include <stdio.h>
#include "main.h"
#include "char_canvas.h"
#include "rtc6705.h"
//#include "targets.h"
//#include "common.h"
//#include "gpio.h"

extern SPI_HandleTypeDef hspi2;


//static uint32_t powerUpAfterSettleTime = 0;


void rtc6705writeRegister(uint8_t addr, uint32_t data)
{
    uint8_t tx[5];

    tx[0] = addr | 0x10;
    tx[1] = data & 0x1f;
    tx[2] = ((data)>>5) & 0x1f;
    tx[3] = ((data)>>10) & 0x1f;
    tx[4] = ((data)>>15) & 0x1f;

    HAL_GPIO_WritePin(SPI_CS_GPIO_Port, SPI_CS_Pin, GPIO_PIN_RESET);
    HAL_SPI_Transmit(&hspi2, tx, 5, 100);
    HAL_GPIO_WritePin(SPI_CS_GPIO_Port, SPI_CS_Pin, GPIO_PIN_SET);
}

void rtc6705readRegister(uint8_t addr, uint32_t *data)
{
    addr &= 0xf;

    HAL_GPIO_WritePin(SPI_CS_GPIO_Port, SPI_CS_Pin, GPIO_PIN_RESET);
    HAL_SPI_Transmit(&hspi2, &addr, 1, 100);
    uint8_t rx[4];
    HAL_SPI_Receive(&hspi2, rx, 4, 100);
    HAL_GPIO_WritePin(SPI_CS_GPIO_Port, SPI_CS_Pin, GPIO_PIN_SET);

    *data = rx[0] | 
            ((rx[1] & 0x1f)<<5) |
            ((rx[2] & 0x1f)<<10) |
            ((rx[3] & 0x1f)<<15);
}

uint32_t initRtc6705(void)
{
    rtc6705writeRegister(StateRegister, 0);
    return 0;
}

uint32_t initRtc6705check(void)
{
    uint32_t rx;
    rtc6705readRegister(StateRegister, &rx);
    if ((rx & 0x7) == 0x2){
        return 1;
    }
    return 0;
}

void rtc6705PowerAmpOn(void)
{
    rtc6705writeRegister(PredriverandPAControlRegister, POWER_AMP_ON);
}

void rtc6705PowerAmpOff(void)
{
    rtc6705writeRegister(PredriverandPAControlRegister, 0);
}

uint32_t rtc6705FrequencyRegValue(uint16_t newFreq)
{
    uint32_t freq = newFreq * 1000U;
    freq /= 40;
    return (freq % 64) | ((freq / 64) << 7);
}

/* The RTC6705A ignores register writes while it is (re)calibrating after a reset,
 * so a frequency write issued right after entering standby can be silently lost and the
 * synthesizer stays at its 5865 MHz default. Read back Synthesizer Register B to check. */
bool rtc6705VerifyFrequency(uint16_t newFreq)
{
    uint32_t rx = 0;
    rtc6705readRegister(SynthesizerRegisterB, &rx);
    return (rx & 0xFFFFF) == rtc6705FrequencyRegValue(newFreq);
}

/* Register 3 (RF VCO / DFC control) holds the VCO fine-tune code the chip finds during calibration in its
 * low 6 bits (EX_CAP). Its reset default is 0x1f. On the RTC6705A some power-ups finish with that default
 * still in place: the PLL then does not hold the VCO and the carrier free-runs off channel (no picture on
 * any channel, meter readings wander by up to 9 dB with the code). A completed calibration in the 5.6-6.0
 * GHz band leaves codes around 6-22, so the default value means "not calibrated". */
bool rtc6705VcoCalibrated(void)
{
    uint32_t rx = 0;
    rtc6705readRegister(RFVCODFCControlRegister, &rx);
    return (rx & 0x3f) != 0x1f;
}

void rtc6705WriteFrequency(uint16_t newFreq)
{
    uint32_t freq = newFreq * 1000U;
    freq /= 40;
    uint32_t SYN_RF_N_REG = freq / 64;
    uint32_t SYN_RF_A_REG = freq % 64;

    // Do not rewrite Synthesizer Register A here: on the RTC6705A that write restarts the chip's
    // calibration (STATE=PWRON_CAL for seconds) and Register B reverts to the 5865 MHz default.
    // R=400 is already the power-on default, so only the N/A register needs programming.
    rtc6705writeRegister(SynthesizerRegisterB, SYN_RF_A_REG | (SYN_RF_N_REG << 7));
}

