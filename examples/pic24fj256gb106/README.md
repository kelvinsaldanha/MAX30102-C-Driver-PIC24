# PIC24FJ256GB106 Example

This example shows how to integrate the MAX30102 driver with the
**PIC24FJ256GB106** using **MPLAB X IDE** and **XC16**.

## Wiring

| PIC24FJ256GB106 | MAX30102 |
|---|---|
| SDA1 (PPS-selected RPx) | SDA |
| SCL1 (PPS-selected RPx) | SCL |
| 3V3 | VIN |
| GND | GND |

Add 4.7 kΩ pull-ups from SDA and SCL to 3.3 V. The MAX30102 is a 1.8 V core
device; if your module runs at 3.3 V, ensure it includes the required
level-shifting/regulator circuitry.

## What this example provides

The four hardware callbacks required by the driver:

| Callback | Implementation |
|---|---|
| `app_i2c_write` | I²C1 blocking write: START, addr+W, reg, data, STOP |
| `app_i2c_read`  | I²C1 blocking read: START, addr+W, reg, RESTART, addr+R, data (ACK/NACK), STOP |
| `app_delay_ms`  | Polls `g_tick_ms` (Timer1 ISR increments it) |
| `app_get_tick_ms` | Returns `g_tick_ms` |

## Things you must adjust

1. **Oscillator / configuration bits** – set these for your board in
   MPLAB X project properties. The example assumes `Fcy = 16 MHz`.
2. **PPS configuration** – `i2c1_pps_init()` contains a placeholder.
   Select the pins for SDA1 and SCL1 according to your board layout.
3. **Timer1 period** – `PR1 = 15999u` assumes `Fcy = 16 MHz`.
4. **I2C baud rate** – `I2C1BRG = 79` gives ~100 kHz at `Fcy = 16 MHz`.

## Debugging tips

- If `MAX30102_Init()` returns `MAX30102_DEVICE_NOT_FOUND`, check the
  I²C wiring and pull-ups.
- If `MAX30102_Init()` returns `MAX30102_I2C_ERROR`, verify PPS mapping
  and I²C address (7-bit `0x57`).
- If `MAX30102_ReadFIFO()` returns `MAX30102_FIFO_OVERFLOW` repeatedly,
  increase FIFO read frequency or enable rollover in the configuration.
