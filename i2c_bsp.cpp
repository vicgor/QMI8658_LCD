#include "i2c_bsp.h"
#include <Arduino.h>
#include <Wire.h>
#include <cstring>

static bool ready = false;
void I2C_master_Init(void) {
    if (ready) return;
    ready = Wire.begin(47, 48, 300000U);
    if (!ready) {
        Serial.println("Wire.begin failed");
        return;
    }
    Wire.setTimeOut(100);
    uint8_t id = 0;
    if (I2C_read_buff(0x6B, 0, &id, 1) == 0)
        Serial.printf("QMI8658 at 0x6B WHO_AM_I=0x%02X\n", (unsigned)id);
    else Serial.println("No I2C response at 0x6B");
}

uint8_t I2C_writr_buff(uint8_t addr,uint8_t reg,uint8_t *buf,uint8_t len) {
    if (!ready || addr>127 || (len && !buf) || len>127) return 1;
    Wire.beginTransmission(addr);
    bool ok = Wire.write(reg)==1;
    if (ok && len) ok = Wire.write(buf,len)==len;
    uint8_t rc = Wire.endTransmission(true);
    return ok ? rc : 1;
}

uint8_t I2C_master_write_read_device(uint8_t addr,uint8_t *w,uint8_t nw,uint8_t *r,uint8_t nr) {
    if (!r || !nr) return 1;
    memset(r,0,nr);
    if (!ready || addr>127 || !w || !nw || nw>128 || nr>128) return 1;
    Wire.beginTransmission(addr);
    if (Wire.write(w,nw)!=nw) {
        Wire.endTransmission(true);
        return 1;
    }
    uint8_t rc = Wire.endTransmission(false);
    if (rc) return rc;
    if (Wire.requestFrom(addr, (size_t)nr, true)!=nr) return 4;
    for (size_t i=0; i<nr; ++i) r[i]=(uint8_t)Wire.read();
    return 0;
}

uint8_t I2C_read_buff(uint8_t addr,uint8_t reg,uint8_t *buf,uint8_t len) {
    return I2C_master_write_read_device(addr,&reg,1,buf,len);
}
