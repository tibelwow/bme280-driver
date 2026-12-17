# bme280-driver

Small, dependency-free C driver for the Bosch BME280 environmental sensor over I2C.
Reads compensated temperature, relative humidity and pressure on Cortex-M targets
without pulling in an RTOS or a vendor HAL.

## Why

Most BME280 examples are tied to Arduino or a specific board. This driver keeps the
bus layer behind two callbacks (`read` and `write`) so the same code runs on bare-metal
Cortex-M, Zephyr or a Linux test harness. Compensation math follows the Bosch
datasheet (rev 1.6, section 4.2.3 and appendix A).

## Install

Copy `include/bme280.h` and `src/` into your project, or add this repository as a
submodule:

```sh
git submodule add https://github.com/tibelwow/bme280-driver.git third_party/bme280-driver
```

Compile with any C99 toolchain:

```sh
cc -std=c99 -Wall -Wextra -Iinclude -c src/bme280.c -o bme280.o
cc -std=c99 -Wall -Wextra -Iinclude -c src/bme280_i2c.c -o bme280_i2c.o
```

## Usage

```c
#include "bme280.h"

static int i2c_read(void *ctx, uint8_t addr, uint8_t reg, uint8_t *buf, size_t len);
static int i2c_write(void *ctx, uint8_t addr, uint8_t reg, const uint8_t *buf, size_t len);

int main(void)
{
    struct bme280_dev dev;
    struct bme280_reading r;

    bme280_init(&dev, 0x76, i2c_read, i2c_write, &my_i2c_bus);
    if (bme280_probe(&dev) != 0) {
        return -1;
    }
    bme280_configure(&dev, BME280_OSRS_X2, BME280_OSRS_X1, BME280_OSRS_X16,
                     BME280_MODE_NORMAL);
    if (bme280_read(&dev, &r) == 0) {
        /* r.temperature_centi_c, r.humidity_milli_pct, r.pressure_pa */
    }
    return 0;
}
```

The sensor address is 0x76 when `SDO` is tied low and 0x77 when tied high.

## Pinout and power

| Pin | Connection | Notes |
| --- | --- | --- |
| VDD | 1.8 V - 3.6 V | Decouple with 100 nF close to the package |
| VDDIO | 1.2 V - 3.6 V | Match the MCU IO rail |
| GND | Ground | |
| SDA | MCU I2C SDA | 4.7 kOhm pull-up to VDDIO |
| SCL | MCU I2C SCL | 4.7 kOhm pull-up to VDDIO |
| SDO | GND or VDDIO | Selects address 0x76 or 0x77 |
| CSB | VDDIO | Selects I2C mode |

Typical active current is ~700 uA in normal mode with x16 pressure oversampling;
forced mode with one measurement per minute averages under 10 uA.

## Errata

- Datasheet rev 1.6, section 3.5: the humidity measurement must be enabled before
  the first conversion in forced mode, otherwise the first reading is stale.
- Datasheet rev 1.6, section 4.2.3: after a soft reset, wait at least 2 ms before
  reading calibration registers.
- I2C burst reads above 32 bytes are not supported by the sensor; this driver keeps
  all transactions within that limit.

## Layout

```
include/bme280.h     public types, register masks and API
src/bme280.c         register access, calibration parsing, compensation math
src/bme280_i2c.c     default I2C transport helpers built on bus callbacks
```

## License

MIT, see LICENSE.
