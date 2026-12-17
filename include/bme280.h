#ifndef BME280_H
#define BME280_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BME280_I2C_ADDR_LOW   0x76u
#define BME280_I2C_ADDR_HIGH  0x77u
#define BME280_CHIP_ID        0x60u

/* Register map (datasheet rev 1.6, section 5.1). */
#define BME280_REG_DIG_T1     0x88u
#define BME280_REG_CHIP_ID    0xD0u
#define BME280_REG_RESET      0xE0u
#define BME280_REG_CALIB_0    0x88u
#define BME280_REG_CALIB_1    0xE1u
#define BME280_REG_CTRL_HUM   0xF2u
#define BME280_REG_STATUS     0xF3u
#define BME280_REG_CTRL_MEAS  0xF4u
#define BME280_REG_CONFIG     0xF5u
#define BME280_REG_DATA       0xF7u

/* Oversampling settings for ctrl_hum / ctrl_meas. */
enum bme280_osrs {
    BME280_OSRS_SKIP = 0,
    BME280_OSRS_X1   = 1,
    BME280_OSRS_X2   = 2,
    BME280_OSRS_X4   = 3,
    BME280_OSRS_X8   = 4,
    BME280_OSRS_X16  = 5
};

/* Power modes for ctrl_meas. */
enum bme280_mode {
    BME280_MODE_SLEEP  = 0,
    BME280_MODE_FORCED = 1,
    BME280_MODE_NORMAL = 3
};

/*
 * Bus callbacks. `reg` is the first register to access; a write carries the
 * register index followed by `len` data bytes on the wire.
 */
typedef int (*bme280_read_fn)(void *ctx, uint8_t addr, uint8_t reg,
                              uint8_t *buf, size_t len);
typedef int (*bme280_write_fn)(void *ctx, uint8_t addr, uint8_t reg,
                               const uint8_t *buf, size_t len);

struct bme280_calib {
    uint16_t dig_t1;
    int16_t  dig_t2;
    int16_t  dig_t3;
    uint16_t dig_p1;
    int16_t  dig_p2;
    int16_t  dig_p3;
    int16_t  dig_p4;
    int16_t  dig_p5;
    int16_t  dig_p6;
    int16_t  dig_p7;
    int16_t  dig_p8;
    int16_t  dig_p9;
    uint8_t  dig_h1;
    int16_t  dig_h2;
    uint8_t  dig_h3;
    int16_t  dig_h4;
    int16_t  dig_h5;
    int8_t   dig_h6;
};

struct bme280_dev {
    uint8_t addr;
    bme280_read_fn read;
    bme280_write_fn write;
    void *ctx;
    struct bme280_calib calib;
    int32_t t_fine;
    uint8_t initialized;
};

struct bme280_reading {
    int32_t  temperature_centi_c; /* 0.01 degC */
    uint32_t humidity_milli_pct;  /* 0.001 %RH */
    uint32_t pressure_pa;         /* Pa */
};

struct bme280_i2c_ops {
    int (*read)(void *ctx, uint8_t addr, uint8_t reg,
                uint8_t *buf, size_t len);
    int (*write)(void *ctx, uint8_t addr, uint8_t reg,
                 const uint8_t *buf, size_t len);
    void *ctx;
};

/* Register the driver callbacks on a device instance. */
int bme280_init(struct bme280_dev *dev, uint8_t addr,
                bme280_read_fn read, bme280_write_fn write, void *ctx);

/* Verify the chip id and load factory calibration. Returns 0 on success. */
int bme280_probe(struct bme280_dev *dev);

/* Set oversampling and power mode. Returns 0 on success. */
int bme280_configure(struct bme280_dev *dev, enum bme280_osrs osrs_h,
                     enum bme280_osrs osrs_t, enum bme280_osrs osrs_p,
                     enum bme280_mode mode);

/* Burst-read raw data and apply compensation. Returns 0 on success. */
int bme280_read(struct bme280_dev *dev, struct bme280_reading *out);

/* Bind a struct bme280_i2c_ops transport to a device (src/bme280_i2c.c). */
void bme280_i2c_bind(struct bme280_dev *dev, uint8_t addr,
                     struct bme280_i2c_ops *ops);

#ifdef __cplusplus
}
#endif

#endif /* BME280_H */
