#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include "target.h"
#include "main.h"
#include "char_canvas.h"
#include "rtc6705.h"
#include "log.h"
#include "setting.h"
#include "temp.h"
#include "vtx.h"

#ifndef TARGET_NOVTX

#define PLL_STABLE_TIME_MS      500
#define POWER_STABLE_TIME_MS    100
#define ADC_CONV_TIME_MS        10         // ms
typedef enum {
    VTX_STATE_INIT = 0,
    VTX_STATE_INIT_RTC6705,
    VTX_STATE_PLL_STABLE,
    VTX_STATE_POWER_STABLE,
    VTX_STATE_IDLE,
    VTX_STATE_CALIB_START,
    VTX_STATE_CALIB_DELAY,
    VTX_STATE_ADC_ENABLE,
    VTX_STATE_ADC_CONVERSION,
    VTX_STATE_DISABLE,

}VTX_STATE;

char * vtxstate_str[] =
{
    "VTX_STATE_INIT",
    "VTX_STATE_INIT_RTC6705",
    "VTX_STATE_PLL_STABLE",
    "VTX_STATE_POWER_STABLE",
    "VTX_STATE_IDLE",
    "VTX_STATE_CALIB_START",
    "VTX_STATE_CALIB_DELAY",
    "VTX_STATE_ADC_ENABLE",
    "VTX_STATE_ADC_CONVERSION",
    "VTX_STATE_DISABLE"
};

vpd_table_t *vpdt = (void*)&vpd_table;
uint16_t target_vpd = 0;
uint16_t target_vpd_normal = 0;
uint16_t vpd = 0;
uint16_t vpd_max = 0;
uint16_t vpd_min = UINT16_MAX;
int32_t vref = 0;
int32_t vref_forced = -1;   // >=0: hold the VREF DAC here and pause the VPD loop (dev/calibration)
#ifdef DEV_MODE
int32_t pa_forced = 0;      // dev build boots with the PA held off: 'pa_en -1' releases it to automatic
#else
int32_t pa_forced = -1;     // -1: automatic, 0/1: PA enable forced by CLI (dev/calibration)
#endif
bool pa_enabled = false;
int32_t vpd_error;
uint16_t vpd_save_count = 0;
uint16_t vtx_freq = 0;
uint32_t next_state_timer = 0;
uint8_t freq_write_retry = 0;
uint8_t vco_cal_retry = 0;    // RTC6705A resets issued because register 3 still held the uncalibrated default
uint32_t init_wait_timer = 0; // when INIT_RTC6705 started waiting for standby
#define RTC6705_CAL_TIMEOUT_MS 12000  // RTC6705A power-on calibration takes a few seconds; stuck in state 3 for longer = reset it
uint8_t stby_count = 0;
uint32_t temperature = 0;
VTX_STATE vtx_state = VTX_STATE_INIT;

__attribute__((section(".vpdtable")))
const volatile vpd_table_t adj_vpdtable;




static void paEnableWrite(bool on);

void initVtx(void)
{
    target_vpd = 0;
    target_vpd_normal = 0;
    vtx_freq = 0;

    // Check if there is an adjustment table.
    if ( adj_vpdtable.magic[0] == 'V' && 
        adj_vpdtable.magic[1] == 'P' && 
        adj_vpdtable.magic[2] == 'D' && 
        adj_vpdtable.magic[3] == 'T'){
            vpdt = (void*)&adj_vpdtable;
    }

    vtx_state = VTX_STATE_INIT;
    HAL_DAC_Start(&hdac1, DAC_CHANNEL_2);
    paEnableWrite(false);
    rtc6705PowerAmpOff();
    initRtc6705();
}


uint16_t bilinearInterpolation(uint16_t freq, uint8_t calDBmIndex)
{
    uint8_t calFreqsIndex = 0;

    freq = (freq < 5600) ? 5600 : freq;
    freq = (freq > 6000) ? 6000 : freq;

    for (calFreqsIndex = 0; calFreqsIndex < (CAL_FREQ_SIZE - 1); calFreqsIndex++){
        if (freq < vpdt->calFreqs[calFreqsIndex + 1]){
            break;
        }
    }

    float y = freq;
    float y1 = vpdt->calFreqs[calFreqsIndex];
    float y2 = vpdt->calFreqs[calFreqsIndex + 1];

    float fxy1 = vpdt->calVpd[calDBmIndex][calFreqsIndex];
    float fxy2 = vpdt->calVpd[calDBmIndex][calFreqsIndex + 1];

    uint16_t fxy = fxy1 * (y2 - y) / (y2 - y1) + fxy2 * (y - y1) / (y2 - y1);

    //DEBUG_PRINTF("freq:%d dB:%d vpd_target:%d", freq, dB, fxy);

    return fxy;
}


void update_vpd(void)
{
    uint16_t vpd_danger, vpd_warning, vpd_limit;

    temperature = getTemp();

    vpd_danger  = bilinearInterpolation(vtx_freq, TEMP_DANGER_POWERINDEX);
    vpd_warning = bilinearInterpolation(vtx_freq, TEMP_WARNING_POWERINDEX);
    if (temperature <= TEMP_WARNING_DEG){
        vpd_limit = UINT16_MAX;
    }else if (temperature >= TEMP_DANGER_DEG){
        vpd_limit = vpd_danger;
    }else{
        float ratio = (float)(temperature - TEMP_WARNING_DEG) / (TEMP_DANGER_DEG - TEMP_WARNING_DEG);
        vpd_limit = vpd_warning - (uint16_t)((vpd_warning - vpd_danger) * ratio);
    }

    target_vpd = (vpd_limit < target_vpd_normal) ? vpd_limit : target_vpd_normal;
}

void setVtx_vpd(uint16_t freq, uint16_t vpd)
{
    bool renew = false;

    if (vtx_freq != freq){
        vtx_freq = freq;
        rtc6705PowerAmpOff();
        if (vtx_state == VTX_STATE_INIT){
            initRtc6705();                       // first time only: reset + power-on calibration (several seconds on RTC6705A)
            vco_cal_retry = 0;
            init_wait_timer = HAL_GetTick();
            vtx_state = VTX_STATE_INIT_RTC6705;
        }else if (vtx_state == VTX_STATE_INIT_RTC6705){
            // Still waiting for the chip's power-on calibration: INIT_RTC6705 will program vtx_freq
            // once standby is confirmed. Writing now would be reverted when calibration ends.
        }else{
            // Already running: do not reset the chip (that restarts its long calibration and drops
            // register writes). Program the synthesizer directly and let PLL_STABLE verify/retry it.
            rtc6705WriteFrequency(vtx_freq);
            freq_write_retry = 0;
            vco_cal_retry = 0;
            stby_count = 0;
            next_state_timer = HAL_GetTick();
            vtx_state = VTX_STATE_PLL_STABLE;
        }
        renew = true;
    }
    if (target_vpd_normal != vpd){
        target_vpd_normal = vpd;
        update_vpd();
        renew = true;
    }
    if (renew){
        debuglogVtx("setVtx_vpd");
    }
}


uint8_t db2caldbmindex(uint8_t dB)
{
    uint8_t index;

    for (index = 0; index < CAL_DBM_SIZE; index++){
        if (dB == vpdt->calDBm[index]){
            break;
        }
    }
    if (index >= CAL_DBM_SIZE){
        index = 0;    // default
    }
    return index;
}

void setVtx(uint16_t freq, uint8_t dB)
{
    if (dB < 10){
        setVtx_vpd(freq, 0);
    }else{
        setVtx_vpd(freq, bilinearInterpolation(freq, db2caldbmindex(dB) ) );
    }
}

uint16_t getVtxFreq(void)
{
    return vtx_freq;
}

uint16_t getVpdTarget(void)
{
    return target_vpd_normal;
}

uint16_t getVpd(void)
{
    return vpd;
}

uint16_t getVref(void)
{
    return vref;
}

void setVrefForce(int32_t mv)
{
    vref_forced = mv;
}

static void paEnableWrite(bool on)
{
#ifdef PA_EN_Pin
    GPIO_PinState level = (on == (PA_EN_ACTIVE_HIGH != 0)) ? GPIO_PIN_SET : GPIO_PIN_RESET;
    HAL_GPIO_WritePin(PA_EN_GPIO_Port, PA_EN_Pin, level);
#endif
    pa_enabled = on;
}

void setPaForce(int32_t on)
{
    pa_forced = on;
}

bool getPaEnabled(void)
{
    return pa_enabled;
}

uint8_t getVcoCalRetry(void)
{
    return vco_cal_retry;
}

void vrefUpdate(void)
{
    LL_ADC_ClearFlag_EOC(ADC2);
    vpd = ( LL_ADC_REG_ReadConversionData12(ADC2) * 3300) / 65535;
    if (vpd_max < vpd){
        vpd_max = vpd;
    }
    if (vpd_min > vpd){
        vpd_min = vpd;
    }

    vpd_error = (int32_t)vpd - target_vpd;
#ifdef PA_EN_Pin
    /* PA enable is a GPIO on this board: on for any non-zero power request while the temperature is safe.
     * While the PA is off the detector reads nothing, so park the drive instead of integrating on it. */
    bool pa_on = (target_vpd_normal != 0 && temperature < TEMP_DANGER_DEG);
    if (pa_forced >= 0){
        pa_on = (pa_forced != 0);
    }
    paEnableWrite(pa_on);
    if (!pa_on){
        vref = setting()->vref_init;
        vpd_save_count = 0;
    }else
#endif
#ifdef PA_VREF_SWITCH
    /* VREF is a bias enable on this PA (off <= 0.4 V, on 2.8-3.3 V), not a power control: stepping it against the
     * detector parks the PA on its turn-on edge where it delivers almost nothing. Drive it as a switch instead:
     * any non-zero power request -> VREF_MAX_MV, a zero request (0 / RCE levels) or danger temperature -> 0.
     * The detector keeps running for telemetry. */
    vref = (target_vpd_normal == 0 || temperature >= TEMP_DANGER_DEG) ? 0 : VREF_MAX_MV;
    vpd_save_count = 0;
#else
    {
    if (vpd_error < -100){
        DEBUG_PRINTF("vpd_error %d", vpd_error);
        vpd_save_count = 100;
        vref += 10;
        //debuglogVtx();
    }else if (vpd_error < 0){
        vref += 1;
    }else if (vpd_error == 0){
        ;
    }else if (vpd_error < 100){
        vref -= 1;
    }else{
        DEBUG_PRINTF("vpd_error %d", vpd_error);
        vpd_save_count = 100;
        vref -= 10;
	    //debuglogVtx();
    }
    }
#endif
    if (vref_forced >= 0){
        vref = vref_forced;      // forced by CLI: hold DAC, never save as vref_init
        vpd_save_count = 0;
    }
    vref = (vref < 0) ? 0: vref;
    vref = (vref > VREF_MAX_MV) ? VREF_MAX_MV: vref;

    LL_DAC_ConvertData12RightAligned(DAC1, LL_DAC_CHANNEL_2, (uint32_t)(0xfff*vref)/3300);

	// save vref
    if (vpd_save_count != 0){
        if (--vpd_save_count == 0){
            if (temperature < TEMP_WARNING_DEG){
                setting()->vref_init = vref;
                DEBUG_PRINTF("save vref");
            }
        }
    }
}

void debuglogVtx(char* head)
{
#if USE_RTT
    DEBUG_PRINTF("%s %s vpd:%d(%d-%d) target:%d(%d) error:%d vref:%d temp:%d vtx_freq:%d %s", 
        head, 
        vtxstate_str[vtx_state], 
        vpd,  
        vpd_min,
        vpd_max,
        target_vpd, 
        target_vpd_normal, 
        vpd_error, 
        vref, 
        temperature, 
        vtx_freq,
        (vpdt == &adj_vpdtable) ? "adj_vpdtable" : ""
        );
    vpd_min = UINT16_MAX;
    vpd_max = 0;
#else
    UNUSED(head);
#endif
}

void procVtx(void)
{

    uint32_t now = HAL_GetTick();

    switch(vtx_state){
        case VTX_STATE_INIT:
            break;
        case VTX_STATE_INIT_RTC6705:
            if (initRtc6705check() && ++stby_count >= 5){   // require 5 consecutive standby reads
                rtc6705PowerAmpOff();
                rtc6705WriteFrequency(vtx_freq);
                freq_write_retry = 0;
                next_state_timer = now;
                vtx_state = VTX_STATE_PLL_STABLE;
                DEBUG_PRINTF("vtx_state:VTX_STATE_PLL_STABLE");
            }else if (!initRtc6705check()){
                stby_count = 0;
                if ((now - init_wait_timer) >= RTC6705_CAL_TIMEOUT_MS){
                    // Seen on the RTC6705A after a supply dip: STATE stays at 3 (VCO cal) indefinitely and the
                    // chip never reaches standby. A State-register reset gets it going again within ~2 s.
                    DEBUG_PRINTF("rtc6705 stuck in calibration, reset");
                    initRtc6705();
                    init_wait_timer = now;
                    if (vco_cal_retry < 3){ vco_cal_retry++; }
                }
            }
            break;
        case VTX_STATE_PLL_STABLE:
            if ( (now - next_state_timer) >= PLL_STABLE_TIME_MS ){
                if (!initRtc6705check()){
                    // chip is (re)calibrating: a register readback now is not final, wait another period
                    next_state_timer = now;
                    break;
                }
                if (!rtc6705VerifyFrequency(vtx_freq) && freq_write_retry < 40){
                    // write was lost (chip still calibrating): program again and wait another settle period
                    freq_write_retry++;
                    DEBUG_PRINTF("freq write lost, retry %d", freq_write_retry);
                    rtc6705WriteFrequency(vtx_freq);
                    next_state_timer = now;
                    break;
                }
                if (!rtc6705VcoCalibrated() && vco_cal_retry < 3){
                    // VCO fine-tune code is still the reset default: the chip never finished calibrating and
                    // would transmit off channel. Reset it and go through the power-on calibration again.
                    vco_cal_retry++;
                    DEBUG_PRINTF("vco not calibrated, reset %d", vco_cal_retry);
                    initRtc6705();
                    stby_count = 0;
                    init_wait_timer = now;
                    vtx_state = VTX_STATE_INIT_RTC6705;
                    break;
                }
                rtc6705PowerAmpOn();
                vref = setting()->vref_init;
                LL_DAC_ConvertData12RightAligned(DAC1, LL_DAC_CHANNEL_2, (uint32_t)(0xfff*vref)/3300);
                vtx_state = VTX_STATE_POWER_STABLE;
                DEBUG_PRINTF("vtx_state:VTX_STATE_POWER_STABLE");
                next_state_timer = now;
            }
            break;
        case VTX_STATE_POWER_STABLE:
            if ( (now - next_state_timer) >= POWER_STABLE_TIME_MS ){
                vtx_state = VTX_STATE_IDLE;
                DEBUG_PRINTF("vtx_state:VTX_STATE_IDLE");
                next_state_timer = now;
            }
            break;
        case VTX_STATE_IDLE:
            if ( (now - next_state_timer) >= ADC_CONV_TIME_MS ){
                //HAL_GPIO_WritePin(DEBUG_GPIO_Port, DEBUG_Pin, GPIO_PIN_SET);
                //DEBUG_PRINTF("adc_calibration");
                LL_ADC_StartCalibration(ADC2, LL_ADC_SINGLE_ENDED);
                vtx_state = VTX_STATE_CALIB_START;
                //DEBUG_PRINTF("vtx_state:VTX_STATE_CALIB_START");
            }
            break;
        case VTX_STATE_CALIB_START:
            if ( LL_ADC_IsCalibrationOnGoing(ADC2) == 0){
                vtx_state = VTX_STATE_CALIB_DELAY;
                next_state_timer = now;
            }
            break;
        case VTX_STATE_CALIB_DELAY:
            if ( (now - next_state_timer) > 2 ){
                LL_ADC_Enable(ADC2);
                vtx_state = VTX_STATE_ADC_ENABLE;
            }
            break;
        case VTX_STATE_ADC_ENABLE:
            if (LL_ADC_IsActiveFlag_ADRDY(ADC2) == 1){
                LL_ADC_ClearFlag_EOC(ADC2);
                LL_ADC_REG_StartConversion(ADC2);
                vtx_state = VTX_STATE_ADC_CONVERSION;
            }
            break;
        case VTX_STATE_ADC_CONVERSION:
            if (LL_ADC_IsActiveFlag_EOC(ADC2) == 1){
                update_vpd();
                vrefUpdate();
                vtx_state = VTX_STATE_DISABLE;
                LL_ADC_Disable(ADC2);
            }
            break;
        case VTX_STATE_DISABLE:
            if (!LL_ADC_IsEnabled(ADC2)){
                vtx_state = VTX_STATE_IDLE;
                //HAL_GPIO_WritePin(DEBUG_GPIO_Port, DEBUG_Pin, GPIO_PIN_RESET);
            }
            break;
    }

}

#endif

