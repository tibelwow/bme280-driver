# I2C bus timing and integration notes

Datasheet rev 1.6, section 6.2 and section 4.2.3.

- Clock: standard mode 100 kHz and fast mode 400 kHz are both supported. Keep
  pull-ups at 4.7 kOhm for 100 kHz and 2.2 kOhm to 4.7 kOhm for 400 kHz
  depending on bus capacitance.
- Burst limit: the sensor auto-increments registers, but keep single bursts at
  32 bytes or fewer. The driver reads 26 bytes at 0x88, 7 bytes at 0xE1 and
  8 bytes at 0xF7.
- Reset: after a power-on or soft reset, wait 2 ms before touching calibration
  registers. `bme280_probe()` does not sleep; call it after your board bring-up
  delay.
- Forced mode: write `ctrl_hum` before `ctrl_meas`; the humidity oversampling
  value is latched when `ctrl_meas` is written. On BME280, a forced conversion
  takes up to 40 ms with x16 oversampling on all three channels.
- Normal mode: the driver writes `ctrl_meas` once. Poll `status` bit 3
  (`measuring`) before reading if you need the freshest sample.

## Unit test

`test/test_bme280.c` stubs the bus with the datasheet calibration constants and
sample raw values, then checks the compensated result:

```sh
cc -std=c99 -Wall -Wextra -Iinclude \
   src/bme280.c test/test_bme280.c -o /tmp/test_bme280
/tmp/test_bme280
```
