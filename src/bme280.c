#include "bme280.h"

/* Datasheet rev 1.6, section 4.2.3: calibration register addresses. */
#define CALIB_0_LEN 26u
#define CALIB_1_LEN 7u

static uint16_t u16_le(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static int16_t s16_le(const uint8_t *p)
{
    return (int16_t)u16_le(p);
}

static int read_regs(struct bme280_dev *dev, uint8_t reg, uint8_t *buf,
                     size_t len)
{
    if (dev->read == 0) {
        return -1;
    }
    return dev->read(dev->ctx, dev->addr, reg, buf, len);
}

static int write_reg(struct bme280_dev *dev, uint8_t reg, uint8_t value)
{
    if (dev->write == 0) {
        return -1;
    }
    return dev->write(dev->ctx, dev->addr, reg, &value, 1u);
}

int bme280_init(struct bme280_dev *dev, uint8_t addr,
                bme280_read_fn read, bme280_write_fn write, void *ctx)
{
    if (dev == 0 || read == 0 || write == 0) {
        return -1;
    }
    dev->addr = addr;
    dev->read = read;
    dev->write = write;
    dev->ctx = ctx;
    dev->t_fine = 0;
    dev->initialized = 0u;
    return 0;
}

static void load_calib(struct bme280_dev *dev, const uint8_t *c0,
                       const uint8_t *c1)
{
    struct bme280_calib *c = &dev->calib;

    c->dig_t1 = u16_le(&c0[0]);
    c->dig_t2 = s16_le(&c0[2]);
    c->dig_t3 = s16_le(&c0[4]);

    c->dig_p1 = u16_le(&c0[6]);
    c->dig_p2 = s16_le(&c0[8]);
    c->dig_p3 = s16_le(&c0[10]);
    c->dig_p4 = s16_le(&c0[12]);
    c->dig_p5 = s16_le(&c0[14]);
    c->dig_p6 = s16_le(&c0[16]);
    c->dig_p7 = s16_le(&c0[18]);
    c->dig_p8 = s16_le(&c0[20]);
    c->dig_p9 = s16_le(&c0[22]);

    /* Datasheet rev 1.6, section 4.2.3: dig_h1 sits at 0xA1. */
    c->dig_h1 = c0[25];

    c->dig_h2 = s16_le(&c1[0]);
    c->dig_h3 = c1[2];
    c->dig_h4 = (int16_t)(((int16_t)c1[3] << 4) | (c1[4] & 0x0Fu));
    c->dig_h5 = (int16_t)(((int16_t)c1[5] << 4) | (c1[4] >> 4));
    c->dig_h6 = (int8_t)c1[6];
}

int bme280_probe(struct bme280_dev *dev)
{
    uint8_t chip_id = 0u;
    uint8_t calib_0[CALIB_0_LEN];
    uint8_t calib_1[CALIB_1_LEN];

    if (dev == 0) {
        return -1;
    }
    if (read_regs(dev, BME280_REG_CHIP_ID, &chip_id, 1u) != 0) {
        return -1;
    }
    if (chip_id != BME280_CHIP_ID) {
        return -1;
    }
    if (read_regs(dev, BME280_REG_CALIB_0, calib_0, CALIB_0_LEN) != 0) {
        return -1;
    }
    if (read_regs(dev, BME280_REG_CALIB_1, calib_1, CALIB_1_LEN) != 0) {
        return -1;
    }
    load_calib(dev, calib_0, calib_1);
    dev->initialized = 1u;
    return 0;
}

int bme280_configure(struct bme280_dev *dev, enum bme280_osrs osrs_h,
                     enum bme280_osrs osrs_t, enum bme280_osrs osrs_p,
                     enum bme280_mode mode)
{
    uint8_t ctrl_hum;
    uint8_t ctrl_meas;

    if (dev == 0 || !dev->initialized) {
        return -1;
    }
    if (osrs_h > BME280_OSRS_X16 || osrs_t > BME280_OSRS_X16 ||
        osrs_p > BME280_OSRS_X16) {
        return -1;
    }

    ctrl_hum = (uint8_t)osrs_h;
    ctrl_meas = (uint8_t)(((uint8_t)osrs_t << 5) |
                          ((uint8_t)osrs_p << 2) |
                          (uint8_t)mode);

    /* Datasheet rev 1.6, section 3.5: ctrl_hum takes effect after ctrl_meas. */
    if (write_reg(dev, BME280_REG_CTRL_HUM, ctrl_hum) != 0) {
        return -1;
    }
    return write_reg(dev, BME280_REG_CTRL_MEAS, ctrl_meas);
}

static int32_t compensate_temperature(struct bme280_dev *dev, int32_t adc_t)
{
    const struct bme280_calib *c = &dev->calib;
    int32_t var1;
    int32_t var2;

    var1 = ((((adc_t >> 3) - ((int32_t)c->dig_t1 << 1))) *
            ((int32_t)c->dig_t2)) >> 11;
    var2 = (((((adc_t >> 4) - ((int32_t)c->dig_t1)) *
              ((adc_t >> 4) - ((int32_t)c->dig_t1))) >> 12) *
            ((int32_t)c->dig_t3)) >> 14;

    dev->t_fine = var1 + var2;
    return (dev->t_fine * 5 + 128) >> 8;
}

static uint32_t compensate_pressure(struct bme280_dev *dev, int32_t adc_p)
{
    const struct bme280_calib *c = &dev->calib;
    int64_t var1;
    int64_t var2;
    int64_t var3;
    int64_t p;

    var1 = ((int64_t)dev->t_fine) - 128000;
    var2 = var1 * var1 * (int64_t)c->dig_p6;
    var2 = var2 + ((var1 * (int64_t)c->dig_p5) << 17);
    var2 = var2 + (((int64_t)c->dig_p4) << 35);
    var1 = ((var1 * var1 * (int64_t)c->dig_p3) >> 8) +
           ((var1 * (int64_t)c->dig_p2) << 12);
    var1 = (((((int64_t)1) << 47) + var1) * ((int64_t)c->dig_p1)) >> 33;

    if (var1 == 0) {
        return 0u; /* Avoid division by zero when dig_p1 is unset. */
    }

    var3 = 1048576 - adc_p;
    var3 = (((var3 << 31) - var2) * 3125) / var1;
    var1 = (((int64_t)c->dig_p9) * (var3 >> 13) * (var3 >> 13)) >> 25;
    var2 = (((int64_t)c->dig_p8) * var3) >> 19;
    p = ((var3 + var1 + var2) >> 8) + (((int64_t)c->dig_p7) << 4);

    return (uint32_t)(p >> 8); /* Q24.8 fixed point to whole Pa. */
}

static uint32_t compensate_humidity(struct bme280_dev *dev, int32_t adc_h)
{
    const struct bme280_calib *c = &dev->calib;
    uint32_t v;
    uint32_t a;
    uint32_t b;
    uint32_t f;

    v = (uint32_t)(dev->t_fine - 76800);
    a = (uint32_t)((int32_t)adc_h << 14) -
        ((uint32_t)c->dig_h4 << 20) -
        ((uint32_t)(int32_t)c->dig_h5 * v) + 16384u;
    a >>= 15;

    b = ((v * (uint32_t)(int32_t)c->dig_h6) >> 10) *
        (((v * (uint32_t)c->dig_h3) >> 11) + 32768u);
    b >>= 10;
    b += 2097152u;

    f = ((b * (uint32_t)(int32_t)c->dig_h2) + 8192u) >> 14;
    v = a * f;
    v = v - (((((v >> 15) * (v >> 15)) >> 7) *
              (uint32_t)c->dig_h1) >> 4);
    if (v > 419430400u) {
        v = 419430400u;
    }

    /* Q10.22 fixed point to 0.001 %RH. */
    return (uint32_t)(((uint64_t)v * 1000ULL) >> 22);
}

int bme280_read(struct bme280_dev *dev, struct bme280_reading *out)
{
    uint8_t raw[8];
    int32_t adc_p;
    int32_t adc_t;
    int32_t adc_h;

    if (dev == 0 || out == 0 || !dev->initialized) {
        return -1;
    }
    if (read_regs(dev, BME280_REG_DATA, raw, sizeof(raw)) != 0) {
        return -1;
    }

    adc_p = (int32_t)(((uint32_t)raw[0] << 12) |
                      ((uint32_t)raw[1] << 4) |
                      ((uint32_t)raw[2] >> 4));
    adc_t = (int32_t)(((uint32_t)raw[3] << 12) |
                      ((uint32_t)raw[4] << 4) |
                      ((uint32_t)raw[5] >> 4));
    adc_h = (int32_t)(((uint32_t)raw[6] << 8) | (uint32_t)raw[7]);

    out->temperature_centi_c = compensate_temperature(dev, adc_t);
    out->pressure_pa = compensate_pressure(dev, adc_p);
    out->humidity_milli_pct = compensate_humidity(dev, adc_h);
    return 0;
}
