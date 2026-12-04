#ifndef __VTX_H
#define __VTX_H
#include <stdbool.h>

void setVtx_vpd(uint16_t freq, uint16_t vpd);
void setVtx(uint16_t freq, uint8_t dB);
void initVtx(void);
void procVtx(void);
void debuglogVtx(char * head);
uint16_t getVtxFreq(void);
uint16_t getVpdTarget(void);
uint16_t getVpd(void);
uint16_t getVref(void);
void setVrefForce(int32_t mv);
void setPaForce(int32_t on);    // -1 auto, 0 force off, 1 force on (dev/calibration)
bool getPaEnabled(void);
uint8_t getVcoCalRetry(void);

#endif
