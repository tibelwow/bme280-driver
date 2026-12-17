#include "bme280.h"

/*
 * Adapter that lets a board keep its I2C HAL in one struct without making the
 * core driver depend on any vendor API.
 */

static int ops_read(void *ctx, uint8_t addr, uint8_t reg,
                    uint8_t *buf, size_t len)
{
    struct bme280_i2c_ops *ops = (struct bme280_i2c_ops *)ctx;

    if (ops == 0 || ops->read == 0) {
        return -1;
    }
    return ops->read(ops->ctx, addr, reg, buf, len);
}

static int ops_write(void *ctx, uint8_t addr, uint8_t reg,
                     const uint8_t *buf, size_t len)
{
    struct bme280_i2c_ops *ops = (struct bme280_i2c_ops *)ctx;

    if (ops == 0 || ops->write == 0) {
        return -1;
    }
    return ops->write(ops->ctx, addr, reg, buf, len);
}

void bme280_i2c_bind(struct bme280_dev *dev, uint8_t addr,
                     struct bme280_i2c_ops *ops)
{
    if (dev == 0 || ops == 0) {
        return;
    }
    bme280_init(dev, addr, ops_read, ops_write, ops);
}
