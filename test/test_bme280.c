#include "bme280.h"

#include <stdio.h>

/*
 * Mock bus using the calibration example from the Bosch datasheet
 * (rev 1.6, section 4.2.3) plus the sample raw values in section 8.2.
 */
struct mock_bus {
    uint8_t regs[256];
    uint8_t last_reg_written;
    uint8_t last_value_written;
};

static int mock_read(void *ctx, uint8_t addr, uint8_t reg,
                     uint8_t *buf, size_t len)
{
    struct mock_bus *bus = (struct mock_bus *)ctx;
    size_t i;

    (void)addr;
    if ((size_t)reg + len > sizeof(bus->regs)) {
        return -1;
    }
    for (i = 0; i < len; i++) {
        buf[i] = bus->regs[(size_t)reg + i];
    }
    return 0;
}

static int mock_write(void *ctx, uint8_t addr, uint8_t reg,
                      const uint8_t *buf, size_t len)
{
    struct mock_bus *bus = (struct mock_bus *)ctx;

    (void)addr;
    if (len == 0u) {
        return -1;
    }
    bus->last_reg_written = reg;
    bus->last_value_written = buf[0];
    bus->regs[reg] = buf[0];
    return 0;
}

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void put_s16(uint8_t *p, int16_t v)
{
    put_u16(p, (uint16_t)v);
}

static void load_example(struct mock_bus *bus)
{
    uint8_t *c0 = &bus->regs[BME280_REG_CALIB_0];
    uint8_t *c1 = &bus->regs[BME280_REG_CALIB_1];

    bus->regs[BME280_REG_CHIP_ID] = BME280_CHIP_ID;

    put_u16(&c0[0], 27504u);
    put_s16(&c0[2], 26435);
    put_s16(&c0[4], -1000);
    put_u16(&c0[6], 36477u);
    put_s16(&c0[8], -10685);
    put_s16(&c0[10], 3024);
    put_s16(&c0[12], 2855);
    put_s16(&c0[14], 1408);
    put_s16(&c0[16], -7);
    put_s16(&c0[18], 15500);
    put_s16(&c0[20], -14600);
    put_s16(&c0[22], 6000);
    c0[25] = 75u;

    put_s16(&c1[0], 362);
    c1[2] = 0u;
    c1[3] = (uint8_t)(313 >> 4);
    c1[4] = (uint8_t)((313 & 0x0F) << 0 |
                      (50 & 0x0F) << 4);
    c1[5] = (uint8_t)(50 >> 4);
    c1[6] = 30u;

    bus->regs[0xF7] = 0x65u;
    bus->regs[0xF8] = 0x5Au;
    bus->regs[0xF9] = 0xC0u;
    bus->regs[0xFA] = 0x7Eu;
    bus->regs[0xFB] = 0xEDu;
    bus->regs[0xFC] = 0xD0u;
    bus->regs[0xFD] = 0x80u;
    bus->regs[0xFE] = 0x00u;
}

int main(void)
{
    struct mock_bus bus = {0};
    struct bme280_dev dev;
    struct bme280_reading r;

    load_example(&bus);
    if (bme280_init(&dev, BME280_I2C_ADDR_LOW,
                    mock_read, mock_write, &bus) != 0) {
        fprintf(stderr, "init failed\n");
        return 1;
    }
    if (bme280_probe(&dev) != 0) {
        fprintf(stderr, "probe failed\n");
        return 1;
    }
    if (dev.calib.dig_h4 != 313 || dev.calib.dig_h5 != 50 ||
        dev.calib.dig_h6 != 30) {
        fprintf(stderr, "humidity calibration mismatch: %d %d %d\n",
                dev.calib.dig_h4, dev.calib.dig_h5, dev.calib.dig_h6);
        return 1;
    }
    if (bme280_configure(&dev, BME280_OSRS_X1, BME280_OSRS_X1,
                         BME280_OSRS_X1, BME280_MODE_FORCED) != 0) {
        fprintf(stderr, "configure failed\n");
        return 1;
    }
    if (bme280_read(&dev, &r) != 0) {
        fprintf(stderr, "read failed\n");
        return 1;
    }
    if (r.temperature_centi_c != 2508 || r.pressure_pa != 100647u) {
        fprintf(stderr, "unexpected reading: T=%ld P=%lu H=%lu\n",
                (long)r.temperature_centi_c,
                (unsigned long)r.pressure_pa,
                (unsigned long)r.humidity_milli_pct);
        return 1;
    }
    printf("T=%ld.%02ld C P=%lu Pa H=%lu.%03lu %%RH\n",
           (long)(r.temperature_centi_c / 100),
           (long)(r.temperature_centi_c % 100),
           (unsigned long)r.pressure_pa,
           (unsigned long)(r.humidity_milli_pct / 1000u),
           (unsigned long)(r.humidity_milli_pct % 1000u));
    return 0;
}
