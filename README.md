# MAX30102 C Driver — PIC24FJ256GB106

<div align="center">

![C](https://img.shields.io/badge/language-C-blue?style=for-the-badge&logo=c)
![Platform](https://img.shields.io/badge/platform-PIC24FJ256GB106-lightgrey?style=for-the-badge)
![License](https://img.shields.io/badge/license-MIT-green?style=for-the-badge)
![Status](https://img.shields.io/badge/status-stable-brightgreen?style=for-the-badge)
![Institution](https://img.shields.io/badge/CEFET--MG%20%7C%20UFCI-Final%20Project-orange?style=for-the-badge)

**A portable, hardware-independent C driver for the MAX30102 pulse oximetry and heart rate sensor, developed as a final project for the third year of the Integrated Technical High School in Electronics at CEFET-MG (now UFCI).**

[Overview](#-overview) · [Features](#-features) · [Quick Start](#-quick-start) · [Full API](#-full-api) · [Function Catalog](#-function-catalog) · [References](#-references)

</div>

---

## 📋 Table of Contents

- [Overview](#-overview)
- [Academic Context](#-academic-context)
- [Features](#-features)
- [Project Structure](#-project-structure)
- [Requirements](#-requirements)
- [Quick Start](#-quick-start)
  - [1. Include the driver](#1-include-the-driver)
  - [2. Implement the hardware callbacks](#2-implement-the-hardware-callbacks)
  - [3. Configure and initialize](#3-configure-and-initialize)
  - [4. Acquire samples](#4-acquire-samples)
- [Full API](#-full-api)
  - [Types and Structures](#types-and-structures)
  - [Initialization and Configuration](#initialization-and-configuration)
  - [Power Control](#power-control)
  - [Data Acquisition — FIFO](#data-acquisition--fifo)
  - [Interrupts](#interrupts)
  - [Internal Temperature](#internal-temperature)
  - [Direct Register Access](#direct-register-access)
- [Function Catalog](#-function-catalog)
- [I2C Configuration](#-i2c-configuration)
- [Important Notes](#-important-notes)
- [References](#-references)
- [Authors and Acknowledgements](#-authors-and-acknowledgements)
- [License](#-license)

---

## 🔍 Overview

The **MAX30102 C Driver** is a portable, hardware-independent C library for communicating with the **MAX30102** pulse oximetry and heart rate sensor from Maxim Integrated. The driver is designed for bare-metal environments, with primary support for the **PIC24FJ256GB106** microcontroller compiled via **MPLAB X / XC16**.

The library fully abstracts hardware access through application-supplied callbacks, making it reusable on any platform that provides I2C communication and millisecond timing. It delivers **raw ADC samples** from the RED and IR channels — signal processing, SpO₂ calculation, and heart rate estimation are entirely the responsibility of the application layer.

> **⚠️ Important:** This driver does not calculate heart rate, SpO₂, or any clinical result. It provides the raw data required for those algorithms to be implemented externally.

---

## 🎓 Academic Context

This project was developed by **Kelvin Saldanha Mateus, and Kauan Kerlon Costa de Jesus** as the **final project of the third year** of the Integrated Technical High School in Electronics at **CEFET-MG (now UFCI — Federal University of Sciences and Innovation)**, located in Belo Horizonte, Minas Gerais, Brazil.

The project integrates knowledge from biomedical instrumentation, embedded systems, I2C communication, and low-level software development acquired throughout the course. It represented an opportunity to apply, in a real and practical context, the clinical engineering and electronics concepts learned in the classroom — resulting in a functional, well-documented library ready for use in real-world projects.

**ChatGPT** (OpenAI) was used as a support tool during the development process — assisting with logic review, technical documentation writing, and validation of implementations against the MAX30102 datasheet.

---

## ✅ Features

| Category | Details |
|----------|---------|
| **Operating modes** | Heart Rate, SpO₂, Multi-LED |
| **FIFO control** | Burst reading, rollover, pointer tracking, overflow detection, A_FULL threshold |
| **LED control** | Independently adjustable pulse current for RED and IR channels |
| **ADC range** | Configurable full scale: 2048, 4096, 8192, or 16384 nA |
| **Sample rate** | 50, 100, 200, 400, 800, 1000, 1600, and 3200 SPS |
| **Pulse width** | 69, 118, 215, and 411 µs (15, 16, 17, and 18-bit resolution) |
| **Sample averaging** | 1, 2, 4, 8, 16, or 32 samples per FIFO slot |
| **Interrupts** | A_FULL, PPG_RDY, ALC_OVF, DIE_TEMP_RDY, PWR_RDY |
| **Temperature** | On-chip die temperature reading (not body temperature) |
| **Diagnostics** | Direct read/write of individual or burst registers |
| **Portability** | No direct hardware peripheral access — 100% callback-driven |
| **Robustness** | PART_ID verification, explicit error states, FIFO integrity tracking |

---

## 📁 Project Structure

```
kelvinsaldanha-max30102-c-driver-pic24/
├── README.md                        ← This file
├── LICENSE                          ← MIT License
├── include/
│   └── max30102.h                   ← Public declarations, types, and API
├── max30102.c                       ← Full driver implementation
└── examples/
    └── pic24fj256gb106/
        ├── README.md                ← Platform-specific instructions
        └── main.c                   ← Working example for the PIC24FJ256GB106
```

---

## 🔧 Requirements

### Hardware
- **Sensor:** MAX30102 (Maxim Integrated)
- **Microcontroller:** PIC24FJ256GB106 (or any MCU with I2C)
- **MAX30102 supply voltage:** 1.8 V (I/O) / 3.3 V (LEDs)
- **Protocol:** I2C, fixed 7-bit address: `0x57`

### Software
- **Compiler:** MPLAB XC16 (or any C99-compatible compiler)
- **IDE:** MPLAB X (recommended)
- **C standard:** C99 (`<stdbool.h>`, `<stdint.h>`, `<stddef.h>`)
- **No external dependencies** beyond the standard C library

### What the application must provide
The driver requires the application to implement **four callbacks**:

```c
// Write data over I2C
max30102_status_t app_i2c_write(uint8_t dev_addr, uint8_t reg_addr,
                                const uint8_t *data, uint16_t length,
                                uint16_t timeout_ms);

// Read data over I2C
max30102_status_t app_i2c_read(uint8_t dev_addr, uint8_t reg_addr,
                               uint8_t *data, uint16_t length,
                               uint16_t timeout_ms);

// Block for ms milliseconds
void app_delay_ms(uint16_t ms);

// Return current tick in milliseconds
uint32_t app_get_tick_ms(void);
```

---

## 🚀 Quick Start

### 1. Include the driver

```c
#include "max30102.h"
```

### 2. Implement the hardware callbacks

Implement the four functions above for your hardware. On the PIC24FJ256GB106 using the I2C2 peripheral:

```c
max30102_status_t app_i2c_write(uint8_t dev_addr, uint8_t reg_addr,
                                const uint8_t *data, uint16_t length,
                                uint16_t timeout_ms)
{
    // Your I2C write implementation here
    // Return MAX30102_OK on success, MAX30102_I2C_ERROR on failure
    (void)timeout_ms;
    return pic24_i2c_write(dev_addr, reg_addr, data, length)
               ? MAX30102_OK : MAX30102_I2C_ERROR;
}

max30102_status_t app_i2c_read(uint8_t dev_addr, uint8_t reg_addr,
                               uint8_t *data, uint16_t length,
                               uint16_t timeout_ms)
{
    (void)timeout_ms;
    return pic24_i2c_read(dev_addr, reg_addr, data, length)
               ? MAX30102_OK : MAX30102_I2C_ERROR;
}

void app_delay_ms(uint16_t ms)
{
    __delay_ms(ms); // or your delay function
}

uint32_t app_get_tick_ms(void)
{
    return system_tick_ms; // variable incremented by a Timer ISR
}
```

### 3. Configure and initialize

```c
max30102_t sensor;

max30102_io_t io = {
    .write       = app_i2c_write,
    .read        = app_i2c_read,
    .delay_ms    = app_delay_ms,
    .get_tick_ms = app_get_tick_ms
};

max30102_config_t cfg = {
    .mode                  = MAX30102_MODE_SPO2,
    .adc_range             = MAX30102_ADC_RANGE_4096_NA,
    .sample_rate           = MAX30102_SAMPLE_RATE_100_SPS,
    .pulse_width           = MAX30102_PULSE_WIDTH_411_US_18_BIT,
    .led1_current          = 0x24u,   // ~7.2 mA — RED LED
    .led2_current          = 0x24u,   // ~7.2 mA — IR LED
    .sample_average        = MAX30102_SAMPLE_AVERAGE_4,
    .fifo_rollover_enabled = false,
    .fifo_almost_full      = 0x0Fu,   // A_FULL interrupt with 15 empty slots
    .slot                  = { MAX30102_SLOT_NONE, MAX30102_SLOT_NONE,
                               MAX30102_SLOT_NONE, MAX30102_SLOT_NONE },
    .timeout_ms            = 100u,
    .interrupt_mask        = MAX30102_INTERRUPT_PPG_RDY
};

max30102_status_t status = MAX30102_Init(&sensor, &io, &cfg);

if (status != MAX30102_OK) {
    // Handle initialization error
}
```

### 4. Acquire samples

```c
max30102_sample_t samples[8];
uint8_t count = 0;

status = MAX30102_ReadFIFO(&sensor, samples, 8, &count);

if (status == MAX30102_OK) {
    for (uint8_t i = 0; i < count; i++) {
        uint32_t red = samples[i].red; // RED channel (red light)
        uint32_t ir  = samples[i].ir;  // IR channel  (infrared)
        // Feed into SpO2 / heart rate algorithm
    }
} else if (status == MAX30102_FIFO_OVERFLOW ||
           status == MAX30102_FIFO_UNSYNCHRONIZED) {
    MAX30102_ClearFIFO(&sensor); // Recover synchronization
}
```

---

## 📚 Full API

### Types and Structures

#### `max30102_status_t` — Return code
Every function returns a value of this type:

| Code | Meaning |
|------|---------|
| `MAX30102_OK` | Operation successful |
| `MAX30102_ERROR` | Unexpected internal failure |
| `MAX30102_INVALID_PARAMETER` | Invalid parameter passed |
| `MAX30102_TIMEOUT` | Operation timed out |
| `MAX30102_I2C_ERROR` | I2C communication failure |
| `MAX30102_DEVICE_NOT_FOUND` | Device not found on the bus |
| `MAX30102_FIFO_EMPTY` | FIFO is empty — no data available |
| `MAX30102_FIFO_OVERFLOW` | Overflow detected; data was lost |
| `MAX30102_FIFO_UNSYNCHRONIZED` | FIFO state is invalid; clear required |
| `MAX30102_NULL_POINTER` | Null pointer argument |
| `MAX30102_NOT_INITIALIZED` | Driver has not been initialized |
| `MAX30102_CONFIGURATION_INVALID` | Configuration cache is invalid |
| `MAX30102_DATA_NOT_READY` | Requested data is not yet ready |
| `MAX30102_UNSUPPORTED_CONFIGURATION` | SR/PW combination not supported |

#### `max30102_config_t` — Full configuration

```c
typedef struct {
    max30102_mode_t           mode;                  // Operating mode
    max30102_adc_range_t      adc_range;             // ADC full-scale range
    max30102_sample_rate_t    sample_rate;           // Samples per second
    max30102_pulse_width_t    pulse_width;           // LED pulse width
    uint8_t                   led1_current;          // RED LED current code
    uint8_t                   led2_current;          // IR LED current code
    max30102_sample_average_t sample_average;        // Hardware sample averaging
    bool                      fifo_rollover_enabled; // FIFO rollover on overflow
    uint8_t                   fifo_almost_full;      // A_FULL threshold (0..15)
    max30102_slot_t           slot[4];               // Multi-LED slot assignment
    uint16_t                  timeout_ms;            // Global I2C timeout
    uint16_t                  interrupt_mask;        // Active interrupt sources
} max30102_config_t;
```

#### `max30102_sample_t` — Raw ADC sample

```c
typedef struct {
    uint32_t red; // RED channel ADC value, up to 18 bits
    uint32_t ir;  // IR channel ADC value, up to 18 bits
} max30102_sample_t;
```

#### `max30102_io_t` — Hardware callbacks

```c
typedef struct {
    max30102_status_t (*write)(uint8_t dev_addr, uint8_t reg_addr,
                               const uint8_t *data, uint16_t length,
                               uint16_t timeout_ms);
    max30102_status_t (*read)(uint8_t dev_addr, uint8_t reg_addr,
                              uint8_t *data, uint16_t length,
                              uint16_t timeout_ms);
    void     (*delay_ms)(uint16_t ms);
    uint32_t (*get_tick_ms)(void);
} max30102_io_t;
```

---

### Initialization and Configuration

#### `MAX30102_Init()`
```c
max30102_status_t MAX30102_Init(max30102_t *dev,
                                const max30102_io_t *io,
                                const max30102_config_t *cfg);
```
Main entry point. Registers the callbacks, verifies the `PART_ID` (expected `0x15`), performs a software reset, applies the full configuration, and prepares the FIFO. Must be called before any other function.

---

#### `MAX30102_ApplyConfiguration()`
```c
max30102_status_t MAX30102_ApplyConfiguration(max30102_t *dev,
                                              const max30102_config_t *cfg);
```
Reapplies a complete configuration without reinitializing the driver. Useful for switching operating modes at runtime.

---

#### `MAX30102_VerifyCommunication()`
```c
max30102_status_t MAX30102_VerifyCommunication(max30102_t *dev);
```
Checks whether the MAX30102 is responding correctly over I2C by reading and validating the `PART_ID`.

---

#### `MAX30102_GetPartID()` / `MAX30102_GetRevisionID()`
```c
max30102_status_t MAX30102_GetPartID(max30102_t *dev, uint8_t *part_id);
max30102_status_t MAX30102_GetRevisionID(max30102_t *dev, uint8_t *revision_id);
```
Reads the part identifier (`0x15` for the MAX30102) and the chip revision directly from identification registers (`0xFF` and `0xFE`).

---

#### `MAX30102_GetDeviceInfo()`
```c
max30102_status_t MAX30102_GetDeviceInfo(max30102_t *dev,
                                         max30102_device_info_t *info);
```
Returns information already cached in the driver context: `part_id`, `revision_id`, `i2c_address_7bit`, and `expected_part_detected`.

---

#### `MAX30102_SetMode()`
```c
max30102_status_t MAX30102_SetMode(max30102_t *dev, max30102_mode_t mode);
```
Changes the sensor's operating mode:
- `MAX30102_MODE_HEART_RATE` — only the RED LED is active
- `MAX30102_MODE_SPO2` — both RED and IR LEDs are active
- `MAX30102_MODE_MULTI_LED` — full slot-level control

---

#### `MAX30102_SetADCRange()`
```c
max30102_status_t MAX30102_SetADCRange(max30102_t *dev,
                                       max30102_adc_range_t range);
```
Sets the optical ADC full-scale range:

| Enum | Range |
|------|-------|
| `MAX30102_ADC_RANGE_2048_NA` | 2048 nA |
| `MAX30102_ADC_RANGE_4096_NA` | 4096 nA |
| `MAX30102_ADC_RANGE_8192_NA` | 8192 nA |
| `MAX30102_ADC_RANGE_16384_NA` | 16384 nA |

---

#### `MAX30102_SetSampleRate()`
```c
max30102_status_t MAX30102_SetSampleRate(max30102_t *dev,
                                         max30102_sample_rate_t rate);
```
Configures how many samples per second the sensor produces. Must be compatible with the selected pulse width (see datasheet SR/PW matrix).

| Enum | Rate |
|------|------|
| `MAX30102_SAMPLE_RATE_50_SPS` | 50 samples/s |
| `MAX30102_SAMPLE_RATE_100_SPS` | 100 samples/s |
| `MAX30102_SAMPLE_RATE_200_SPS` | 200 samples/s |
| `MAX30102_SAMPLE_RATE_400_SPS` | 400 samples/s |
| `MAX30102_SAMPLE_RATE_800_SPS` | 800 samples/s |
| `MAX30102_SAMPLE_RATE_1000_SPS` | 1000 samples/s |
| `MAX30102_SAMPLE_RATE_1600_SPS` | 1600 samples/s |
| `MAX30102_SAMPLE_RATE_3200_SPS` | 3200 samples/s |

---

#### `MAX30102_SetPulseWidth()`
```c
max30102_status_t MAX30102_SetPulseWidth(max30102_t *dev,
                                         max30102_pulse_width_t pw);
```
Sets the LED pulse width and the effective ADC resolution.

| Enum | Width | Resolution |
|------|-------|------------|
| `MAX30102_PULSE_WIDTH_69_US_15_BIT` | 69 µs | 15 bits |
| `MAX30102_PULSE_WIDTH_118_US_16_BIT` | 118 µs | 16 bits |
| `MAX30102_PULSE_WIDTH_215_US_17_BIT` | 215 µs | 17 bits |
| `MAX30102_PULSE_WIDTH_411_US_18_BIT` | 411 µs | 18 bits |

---

#### `MAX30102_SetLED1Current()` / `MAX30102_SetLED2Current()` / `MAX30102_SetLEDs()`
```c
max30102_status_t MAX30102_SetLED1Current(max30102_t *dev, uint8_t code);
max30102_status_t MAX30102_SetLED2Current(max30102_t *dev, uint8_t code);
max30102_status_t MAX30102_SetLEDs(max30102_t *dev,
                                   uint8_t led1_code, uint8_t led2_code);
```
Adjusts the LED pulse amplitude. The code is written directly to the `LED1_PA` and `LED2_PA` registers. Typical current: `code × 0.2 mA` (e.g., `0x24` ≈ 7.2 mA).

---

#### `MAX30102_SetSampleAverage()`
```c
max30102_status_t MAX30102_SetSampleAverage(max30102_t *dev,
                                            max30102_sample_average_t avg);
```
Configures how many samples the hardware averages internally before writing to the FIFO. Reduces noise at no CPU cost.

---

#### `MAX30102_ConfigureFIFO()`
```c
max30102_status_t MAX30102_ConfigureFIFO(max30102_t *dev,
                                         max30102_sample_average_t avg,
                                         bool rollover_enabled,
                                         uint8_t almost_full_value);
```
Simultaneously configures all three FIFO parameters: sample averaging, rollover behavior on overflow, and the `A_FULL` threshold (empty slots remaining when the interrupt fires).

---

#### `MAX30102_ConfigureSlots()`
```c
max30102_status_t MAX30102_ConfigureSlots(max30102_t *dev,
                                          max30102_slot_t s1,
                                          max30102_slot_t s2,
                                          max30102_slot_t s3,
                                          max30102_slot_t s4);
```
Configures the channel sequence in Multi-LED mode. Each slot may be `NONE`, `RED`, or `IR`.

---

### Power Control

#### `MAX30102_Reset()` / `MAX30102_SoftReset()`
```c
max30102_status_t MAX30102_Reset(max30102_t *dev);
max30102_status_t MAX30102_SoftReset(max30102_t *dev);
```
Performs a software reset via the `RESET` bit in `MODE_CONFIG`. After reset, configuration must be reapplied with `MAX30102_ApplyConfiguration()`.

---

#### `MAX30102_Shutdown()` / `MAX30102_Wakeup()`
```c
max30102_status_t MAX30102_Shutdown(max30102_t *dev);
max30102_status_t MAX30102_Wakeup(max30102_t *dev);
```
Places the sensor in low-power mode (via the `SHDN` bit) and brings it back out, respectively.

---

### Data Acquisition — FIFO

#### `MAX30102_ClearFIFO()`
```c
max30102_status_t MAX30102_ClearFIFO(max30102_t *dev);
```
Resets `FIFO_WR_PTR`, `OVF_COUNTER`, and `FIFO_RD_PTR`, discarding all pending data. Must be called after `FIFO_OVERFLOW` or `FIFO_UNSYNCHRONIZED`.

---

#### `MAX30102_GetFIFOInfo()`
```c
max30102_status_t MAX30102_GetFIFOInfo(max30102_t *dev,
                                       max30102_fifo_info_t *info);
```
Reads FIFO pointer and overflow registers (`0x04`–`0x06`) and returns the information in a detailed structure.

---

#### `MAX30102_GetAvailableSamples()`
```c
max30102_status_t MAX30102_GetAvailableSamples(max30102_t *dev,
                                               uint8_t *available_samples);
```
Returns the number of complete samples available to read (0 to 31). Detects and reports overflow or desynchronization.

---

#### `MAX30102_ReadFIFO()` ⭐ Primary acquisition function
```c
max30102_status_t MAX30102_ReadFIFO(max30102_t *dev,
                                    max30102_sample_t *samples,
                                    uint8_t max_samples,
                                    uint8_t *samples_read);
```
**Core function of the driver.** Reads complete samples from the FIFO in a single I2C burst transaction. Each sample contains raw ADC values for the RED and IR channels.

**Key behaviors:**
- On burst failure, restores the original `FIFO_RD_PTR`
- If restoration fails, marks the FIFO as unsynchronized
- A failed post-burst integrity check returns an error with `samples_read = 0`
- The worst-case local raw buffer is **384 bytes** — verify full XC16 stack usage in the linker map, including ISR nesting

**Possible return values:**

| Status | Situation |
|--------|-----------|
| `MAX30102_OK` | One or more samples returned successfully |
| `MAX30102_FIFO_EMPTY` | No samples available |
| `MAX30102_FIFO_OVERFLOW` | Temporal continuity was lost |
| `MAX30102_FIFO_UNSYNCHRONIZED` | FIFO state is invalid |
| `MAX30102_I2C_ERROR` | I2C transaction failed |

---

### Interrupts

#### `MAX30102_ConfigureInterrupts()`
```c
max30102_status_t MAX30102_ConfigureInterrupts(max30102_t *dev,
                                               uint16_t interrupt_mask);
```
Completely replaces the current interrupt configuration. Unused bits are forced to zero.

---

#### `MAX30102_EnableInterrupts()` / `MAX30102_DisableInterrupts()`
```c
max30102_status_t MAX30102_EnableInterrupts(max30102_t *dev,
                                            uint16_t interrupt_mask);
max30102_status_t MAX30102_DisableInterrupts(max30102_t *dev,
                                             uint16_t interrupt_mask);
```
Enables or disables individual interrupt sources while preserving the rest.

**Available interrupt sources:**

| Flag | Event |
|------|-------|
| `MAX30102_INTERRUPT_A_FULL` | FIFO is approaching its threshold |
| `MAX30102_INTERRUPT_PPG_RDY` | New PPG sample is available |
| `MAX30102_INTERRUPT_ALC_OVF` | Ambient light cancellation overflow |
| `MAX30102_INTERRUPT_DIE_TEMP_RDY` | Die temperature conversion complete |
| `MAX30102_INTERRUPT_PWR_RDY` | Sensor powered up (status only) |

> **Note:** `PWR_RDY` has no enable bit — it is a status-only source.

---

#### `MAX30102_GetInterruptStatus()`
```c
max30102_status_t MAX30102_GetInterruptStatus(max30102_t *dev,
                                              uint16_t *interrupt_status);
```
Reads and clears interrupt status flags (`0x00`/`0x01`). If `PWR_RDY` is detected, the configuration cache and FIFO synchronization are invalidated.

---

### Internal Temperature

> ⚠️ **The temperature read is from the MAX30102 die itself, NOT the patient's body temperature.** It may be used for sensor drift compensation.

#### `MAX30102_StartTemperatureConversion()`
```c
max30102_status_t MAX30102_StartTemperatureConversion(max30102_t *dev);
```
Starts one die temperature conversion. The `TEMP_EN` bit self-clears in hardware after the conversion completes.

---

#### `MAX30102_IsTemperatureReady()`
```c
max30102_status_t MAX30102_IsTemperatureReady(max30102_t *dev, bool *ready);
```
Checks whether a conversion started through this driver context has completed.

---

#### `MAX30102_ReadTemperature()`
```c
max30102_status_t MAX30102_ReadTemperature(max30102_t *dev,
                                           float *temperature_celsius);
```
Starts if necessary, waits with timeout, and reads the internal die temperature in degrees Celsius. Formula: `T = TINT + TFRAC × 0.0625 °C`.

---

### Direct Register Access

> ⚠️ **Use only for diagnostics or laboratory work.** Direct writes may invalidate the driver's internal state.

```c
max30102_status_t MAX30102_ReadRegister(max30102_t *dev,
                                        uint8_t reg, uint8_t *value);

max30102_status_t MAX30102_WriteRegister(max30102_t *dev,
                                         uint8_t reg, uint8_t value);

max30102_status_t MAX30102_ReadRegisters(max30102_t *dev,
                                         uint8_t reg, uint8_t *buffer,
                                         uint16_t length);

max30102_status_t MAX30102_WriteRegisters(max30102_t *dev,
                                          uint8_t reg, const uint8_t *buffer,
                                          uint16_t length);
```

**Key warnings:**
- Reading status registers clears their flags
- Reading `FIFO_DATA` directly invalidates FIFO synchronization
- Critical writes invalidate the configuration cache before the attempt, even if I2C later reports an error

---

## 📋 Function Catalog

| Function | Typical call | Purpose |
|----------|-------------|---------|
| `MAX30102_Init()` | `MAX30102_Init(&max, &io, &cfg)` | Initializes the sensor: verifies PART_ID, resets, configures, and prepares the FIFO |
| `MAX30102_ApplyConfiguration()` | `MAX30102_ApplyConfiguration(&max, &cfg)` | Reapplies a full configuration without reinitializing |
| `MAX30102_VerifyCommunication()` | `MAX30102_VerifyCommunication(&max)` | Checks that the sensor is responding over I2C |
| `MAX30102_GetPartID()` | `MAX30102_GetPartID(&max, &id)` | Reads the PART_ID (must be `0x15`) |
| `MAX30102_GetRevisionID()` | `MAX30102_GetRevisionID(&max, &rev)` | Reads the chip revision ID |
| `MAX30102_GetDeviceInfo()` | `MAX30102_GetDeviceInfo(&max, &info)` | Returns cached sensor identification data |
| `MAX30102_Reset()` | `MAX30102_Reset(&max)` | Software reset; configuration must be reapplied |
| `MAX30102_SoftReset()` | `MAX30102_SoftReset(&max)` | Equivalent to Reset() |
| `MAX30102_Shutdown()` | `MAX30102_Shutdown(&max)` | Places the sensor in low-power mode |
| `MAX30102_Wakeup()` | `MAX30102_Wakeup(&max)` | Wakes the sensor from shutdown |
| `MAX30102_SetMode()` | `MAX30102_SetMode(&max, MAX30102_MODE_SPO2)` | Selects the operating mode |
| `MAX30102_SetADCRange()` | `MAX30102_SetADCRange(&max, MAX30102_ADC_RANGE_4096_NA)` | Sets the optical ADC full-scale range |
| `MAX30102_SetSampleRate()` | `MAX30102_SetSampleRate(&max, MAX30102_SAMPLE_RATE_100_SPS)` | Sets the sample rate |
| `MAX30102_SetPulseWidth()` | `MAX30102_SetPulseWidth(&max, MAX30102_PULSE_WIDTH_411_US_18_BIT)` | Sets LED pulse width and ADC resolution |
| `MAX30102_SetLED1Current()` | `MAX30102_SetLED1Current(&max, 0x24)` | Adjusts the RED LED pulse current |
| `MAX30102_SetLED2Current()` | `MAX30102_SetLED2Current(&max, 0x24)` | Adjusts the IR LED pulse current |
| `MAX30102_SetLEDs()` | `MAX30102_SetLEDs(&max, 0x24, 0x24)` | Adjusts both LEDs at once |
| `MAX30102_SetSampleAverage()` | `MAX30102_SetSampleAverage(&max, MAX30102_SAMPLE_AVERAGE_4)` | Configures hardware sample averaging |
| `MAX30102_ConfigureFIFO()` | `MAX30102_ConfigureFIFO(&max, ..., false, 15)` | Configures sample averaging, rollover, and A_FULL threshold |
| `MAX30102_ConfigureSlots()` | `MAX30102_ConfigureSlots(&max, ...)` | Configures the LED sequence in Multi-LED mode |
| `MAX30102_ClearFIFO()` | `MAX30102_ClearFIFO(&max)` | Resets FIFO pointers and discards pending data |
| `MAX30102_GetFIFOInfo()` | `MAX30102_GetFIFOInfo(&max, &info)` | Reads FIFO pointers, overflow, and available count |
| `MAX30102_GetAvailableSamples()` | `MAX30102_GetAvailableSamples(&max, &n)` | Returns the number of samples ready to read |
| `MAX30102_ReadFIFO()` | `MAX30102_ReadFIFO(&max, samples, 8, &read)` | ⭐ Primary acquisition — retrieves RED and IR samples |
| `MAX30102_ConfigureInterrupts()` | `MAX30102_ConfigureInterrupts(&max, mask)` | Replaces the full interrupt configuration |
| `MAX30102_EnableInterrupts()` | `MAX30102_EnableInterrupts(&max, mask)` | Enables selected interrupt sources |
| `MAX30102_DisableInterrupts()` | `MAX30102_DisableInterrupts(&max, mask)` | Disables selected interrupt sources |
| `MAX30102_GetInterruptStatus()` | `MAX30102_GetInterruptStatus(&max, &flags)` | Reads and clears interrupt status flags |
| `MAX30102_StartTemperatureConversion()` | `MAX30102_StartTemperatureConversion(&max)` | Starts an internal die temperature conversion |
| `MAX30102_IsTemperatureReady()` | `MAX30102_IsTemperatureReady(&max, &ready)` | Checks whether the conversion has completed |
| `MAX30102_ReadTemperature()` | `MAX30102_ReadTemperature(&max, &temp)` | Reads the die temperature in °C |
| `MAX30102_ReadRegister()` | `MAX30102_ReadRegister(&max, 0xFF, &val)` | Reads a single register directly (diagnostics) |
| `MAX30102_WriteRegister()` | `MAX30102_WriteRegister(&max, reg, val)` | Writes a single register directly (diagnostics) |
| `MAX30102_ReadRegisters()` | `MAX30102_ReadRegisters(&max, reg, buf, n)` | Sequential multi-register read |
| `MAX30102_WriteRegisters()` | `MAX30102_WriteRegisters(&max, reg, buf, n)` | Sequential multi-register write |

---

## 🔌 I2C Configuration

The driver never accesses hardware peripherals directly. Callbacks receive the **unshifted 7-bit I2C address `0x57`**. The application is responsible for shifting and for the repeated START read protocol.

**Full I2C read contract:**
```
START → address+W → reg_addr → REPEATED START → address+R
       → byte[0] ACK → byte[1] ACK → ... → byte[n-1] NACK → STOP
```

**FIFO_DATA reads must be one continuous burst transaction** — do not split them across multiple transactions.

**Concurrency:** The driver is **not reentrant**. Do not call it concurrently from main-line code and an ISR. If concurrency is required, the application must serialize access to both the driver context and the I2C bus.

---

## ⚠️ Important Notes

### FIFO and synchronization
- Changing acquisition parameters starts a new acquisition epoch and discards all pending FIFO data
- `FIFO_OVERFLOW` or `FIFO_UNSYNCHRONIZED` require `MAX30102_ClearFIFO()` or `MAX30102_ApplyConfiguration()` before acquisition can resume
- Equal pointers (WR_PTR == RD_PTR) are ambiguous — they can mean an empty FIFO or an exactly full 32-sample FIFO; the driver uses its synchronized state and reports ambiguity explicitly

### Multi-LED mode
- MAX30102 Rev. 1 provides normative SR/PW matrices only for Heart Rate and SpO₂ modes
- For Multi-LED, this driver applies the SpO₂ matrix as a conservative software policy — this is not a datasheet Multi-LED rule
- Applications using three or four slots must validate effective acquisition timing for their specific hardware and requirements

### PIC24FJ256GB106 stack usage
- The worst-case local raw buffer inside `MAX30102_ReadFIFO()` is **384 bytes**
- Always verify total stack usage in the XC16 linker map, including ISR nesting depth

### Die temperature
- The temperature returned by `MAX30102_ReadTemperature()` is the **MAX30102 chip's own die temperature**, not the patient's body temperature
- Use it for sensor drift compensation, not as a clinical measurement

---

## 📖 References

| Resource | Link |
|----------|------|
| MAX30102 Datasheet — Maxim Integrated | [Analog Devices / Maxim](https://www.analog.com/en/products/max30102.html) |
| Code reference base — libdriver/max30102 | [github.com/libdriver/max30102](https://github.com/libdriver/max30102) |
| PIC24FJ256GB106 Datasheet — Microchip | [Microchip Technology](https://www.microchip.com/en-us/product/PIC24FJ256GB106) |
| MPLAB XC16 Compiler | [Microchip MPLAB XC16](https://www.microchip.com/en-us/tools-resources/develop/mplab-xc-compilers) |
| This project's repository | [github.com/kelvinsaldanha/MAX30102-C-Driver-PIC24](https://github.com/kelvinsaldanha/MAX30102-C-Driver-PIC24) |

---

## 👥 Authors and Acknowledgements

**Developed by:**

| Name | Role |
|------|------|
| **Kelvin Saldanha Mateus** | Developer |
| **Kauan Kerlon Costa de Jesus** | Developer |

Third-year students of the Integrated Technical High School in Electronics  
**CEFET-MG (now UFCI — Federal University of Sciences and Innovation)**  
Belo Horizonte, Minas Gerais, Brazil

---

**Academic supervision:**

| Name | Role |
|------|------|
| **Prof. Alexandre Farias** | Project Advisor — Biomedical Instrumentation, CEFET-MG |
| **Prof. Tálita Sono** | Co-advisor — Embedded Systems, CEFET-MG |

---

**External tools and references:**

- Code reference base: [libdriver/max30102](https://github.com/libdriver/max30102) by libdriver
- Development assisted by **ChatGPT** (OpenAI) — used as a support tool for logic review, technical documentation, and validation against the MAX30102 datasheet

---

## 📄 License

This project is licensed under the **MIT License** — see the [LICENSE](LICENSE) file for full details.

```
MIT License

Copyright (c) 2024 Kelvin Saldanha Mateus, Kauan Kerlon Costa de Jesus

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

---

<div align="center">

**Made with 💙 by CEFET-MG (UFCI) students**  
*"From the classroom to the repository — biomedical instrumentation in practice."*

</div>
