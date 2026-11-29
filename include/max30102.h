#ifndef MAX30102_H
#define MAX30102_H

/**
 * @file max30102.h
 * @brief Hardware-independent MAX30102 raw-data driver.
 *
 * This module targets bare-metal C applications, including MPLAB X/XC16 on
 * the PIC24FJ256GB106. It never accesses PIC24 I2C, clock, PPS, SDA, or SCL
 * registers. The application supplies blocking I2C and millisecond timing
 * callbacks.
 *
 * The driver returns unfiltered RED/IR ADC samples. It does not calculate
 * heart rate, SpO2, or any clinical result.
 *
 * @par I2C contract
 * Callbacks receive the unshifted 7-bit address 0x57. A read callback must
 * perform START, address+write, register address, repeated START,
 * address+read, ACK after intermediate bytes, NACK after the last byte, and
 * STOP. FIFO_DATA reads must remain one continuous burst transaction.
 *
 * @par Concurrency
 * This driver is not reentrant and has no internal lock. Do not call it
 * concurrently from main-line code and an ISR. If concurrency is required,
 * the application must serialize access to both the context and I2C bus.
 *
 * @par FIFO integrity
 * Changing acquisition parameters starts a new acquisition epoch and clears
 * pending FIFO data. Overflow and an unrecoverable burst-read failure require
 * MAX30102_ClearFIFO() or MAX30102_ApplyConfiguration() before acquisition
 * continues. Pointer equality alone cannot universally distinguish an empty
 * FIFO from an exactly full 32-sample FIFO; the driver uses its synchronized
 * state and a conservative timing guard and reports ambiguity explicitly.
 *
 * @par Multi-LED timing policy
 * MAX30102 Rev. 1 gives normative SR/PW matrices only for HR and SpO2 modes.
 * For Multi-LED, this driver deliberately applies the SpO2 matrix as a
 * conservative software policy; it is not claimed as a datasheet Multi-LED
 * rule. Applications using three or four slots must validate the effective
 * acquisition timing for their hardware and requirements.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MAX30102_I2C_ADDRESS_7BIT       (0x57u)
#define MAX30102_EXPECTED_PART_ID       (0x15u)
#define MAX30102_FIFO_DEPTH             (32u)
#define MAX30102_MAX_CHANNELS           (4u)
#define MAX30102_RAW_ADC_MASK           (0x0003FFFFUL)

/** Driver and transport result codes. */
typedef enum
{
    MAX30102_OK = 0,
    /** Internal invariant failure; not used for ordinary I2C errors. */
    MAX30102_ERROR,
    MAX30102_INVALID_PARAMETER,
    MAX30102_TIMEOUT,
    MAX30102_I2C_ERROR,
    MAX30102_DEVICE_NOT_FOUND,
    MAX30102_FIFO_EMPTY,
    MAX30102_FIFO_OVERFLOW,
    /** FIFO occupancy or read position is no longer trustworthy. */
    MAX30102_FIFO_UNSYNCHRONIZED,
    MAX30102_NULL_POINTER,
    MAX30102_NOT_INITIALIZED,
    /** Configuration cache is invalid; call ApplyConfiguration or Init. */
    MAX30102_CONFIGURATION_INVALID,
    MAX30102_DATA_NOT_READY,
    MAX30102_UNSUPPORTED_CONFIGURATION
} max30102_status_t;

/** Valid MAX30102 MODE_CONFIG.MODE field values. */
typedef enum
{
    MAX30102_MODE_HEART_RATE = 0x02u,
    MAX30102_MODE_SPO2       = 0x03u,
    MAX30102_MODE_MULTI_LED  = 0x07u
} max30102_mode_t;

/** SPO2_CONFIG.SPO2_ADC_RGE field values. */
typedef enum
{
    MAX30102_ADC_RANGE_2048_NA  = 0u,
    MAX30102_ADC_RANGE_4096_NA  = 1u,
    MAX30102_ADC_RANGE_8192_NA  = 2u,
    MAX30102_ADC_RANGE_16384_NA = 3u
} max30102_adc_range_t;

/** SPO2_CONFIG.SPO2_SR field values. */
typedef enum
{
    MAX30102_SAMPLE_RATE_50_SPS   = 0u,
    MAX30102_SAMPLE_RATE_100_SPS  = 1u,
    MAX30102_SAMPLE_RATE_200_SPS  = 2u,
    MAX30102_SAMPLE_RATE_400_SPS  = 3u,
    MAX30102_SAMPLE_RATE_800_SPS  = 4u,
    MAX30102_SAMPLE_RATE_1000_SPS = 5u,
    MAX30102_SAMPLE_RATE_1600_SPS = 6u,
    MAX30102_SAMPLE_RATE_3200_SPS = 7u
} max30102_sample_rate_t;

/** SPO2_CONFIG.LED_PW values and corresponding effective ADC resolutions. */
typedef enum
{
    MAX30102_PULSE_WIDTH_69_US_15_BIT  = 0u,
    MAX30102_PULSE_WIDTH_118_US_16_BIT = 1u,
    MAX30102_PULSE_WIDTH_215_US_17_BIT = 2u,
    MAX30102_PULSE_WIDTH_411_US_18_BIT = 3u
} max30102_pulse_width_t;

/** Distinct FIFO_CONFIG.SMP_AVE settings. Codes 6 and 7 also mean 32. */
typedef enum
{
    MAX30102_SAMPLE_AVERAGE_1  = 0u,
    MAX30102_SAMPLE_AVERAGE_2  = 1u,
    MAX30102_SAMPLE_AVERAGE_4  = 2u,
    MAX30102_SAMPLE_AVERAGE_8  = 3u,
    MAX30102_SAMPLE_AVERAGE_16 = 4u,
    MAX30102_SAMPLE_AVERAGE_32 = 5u
} max30102_sample_average_t;

/** Canonical Multi-LED slot selections. Duplicate off codes are not exposed. */
typedef enum
{
    MAX30102_SLOT_NONE = 0u,
    MAX30102_SLOT_RED  = 1u,
    MAX30102_SLOT_IR   = 2u
} max30102_slot_t;

/** Logical interrupt mask used by the public API. */
typedef enum
{
    MAX30102_INTERRUPT_NONE         = 0x0000u,
    MAX30102_INTERRUPT_A_FULL       = 0x0001u,
    MAX30102_INTERRUPT_PPG_RDY      = 0x0002u,
    MAX30102_INTERRUPT_ALC_OVF      = 0x0004u,
    MAX30102_INTERRUPT_DIE_TEMP_RDY = 0x0008u,
    /** Status-only source; there is no enable bit. */
    MAX30102_INTERRUPT_PWR_RDY      = 0x0010u
} max30102_interrupt_t;

/** Raw eight-bit LED pulse-amplitude code; datasheet currents are typical. */
typedef uint8_t max30102_led_current_code_t;

/** Hardware-abstraction callbacks used by the sensor driver. */
typedef struct
{
    max30102_status_t (*write)(uint8_t dev_addr,
                               uint8_t reg_addr,
                               const uint8_t *data,
                               uint16_t length,
                               uint16_t timeout_ms);
    max30102_status_t (*read)(uint8_t dev_addr,
                              uint8_t reg_addr,
                              uint8_t *data,
                              uint16_t length,
                              uint16_t timeout_ms);
    void (*delay_ms)(uint16_t ms);
    uint32_t (*get_tick_ms)(void);
} max30102_io_t;

/** FIFO settings used by the main configuration and private validation. */
typedef struct
{
    max30102_sample_average_t sample_average;
    bool rollover_enabled;
    /** Number of empty positions remaining when A_FULL is asserted, 0..15. */
    uint8_t almost_full_value;
} max30102_fifo_config_t;

/** Complete configuration applied as one coherent acquisition epoch. */
typedef struct
{
    max30102_mode_t mode;
    max30102_adc_range_t adc_range;
    max30102_sample_rate_t sample_rate;
    max30102_pulse_width_t pulse_width;
    max30102_led_current_code_t led1_current;
    max30102_led_current_code_t led2_current;
    max30102_sample_average_t sample_average;
    bool fifo_rollover_enabled;
    /** A_FULL threshold expressed as empty FIFO positions, 0..15. */
    uint8_t fifo_almost_full;
    max30102_slot_t slot[MAX30102_MAX_CHANNELS];
    uint16_t timeout_ms;
    uint16_t interrupt_mask;
} max30102_config_t;

/** Identification data cached from hardware. */
typedef struct
{
    uint8_t part_id;
    uint8_t revision_id;
    uint8_t i2c_address_7bit;
    bool expected_part_detected;
} max30102_device_info_t;

/** FIFO state captured from the pointer and overflow registers. */
typedef struct
{
    uint8_t write_pointer;
    uint8_t read_pointer;
    uint8_t overflow_counter;
    /** Valid only when occupancy_ambiguous is false. Range 0..31. */
    uint8_t available_samples;
    bool overflow_detected;
    /** True when equal pointers cannot safely be classified as empty. */
    bool occupancy_ambiguous;
} max30102_fifo_info_t;

/**
 * One logical FIFO sample.
 *
 * Heart Rate: channel[0] is RED. SpO2: channel[0] is RED and channel[1]
 * is IR. Multi-LED: channels follow active SLOT1..SLOT4 order. Values are
 * unfiltered, unnormalized ADC codes masked to 18 bits.
 */
typedef struct
{
    uint32_t channel[MAX30102_MAX_CHANNELS];
    uint8_t channel_count;
} max30102_sample_t;

/**
 * Per-instance driver context.
 *
 * @warning Members below are private driver state. Allocate the structure,
 * but do not read or modify its members directly. It is public only to permit
 * static allocation without malloc.
 */
typedef struct
{
    /* Private: do not modify directly. */
    max30102_io_t io;
    max30102_config_t config;
    bool io_ready;
    bool device_identified;
    bool initialized;
    bool configuration_valid;
    bool fifo_synchronized;
    bool fifo_empty_known;
    bool temperature_conversion_active;
    uint8_t part_id;
    uint8_t revision_id;
    uint32_t fifo_empty_reference_tick_ms;
} max30102_t;

/**
 * @brief Binds I2C, identifies, resets, and configures the MAX30102.
 * @param dev Context to initialize.
 * @param io Complete I2C/timing callback table.
 * @param config Complete acquisition configuration.
 * @retval MAX30102_OK Initialization completed.
 * @retval MAX30102_NULL_POINTER A required pointer/callback is NULL.
 * @retval MAX30102_INVALID_PARAMETER A field or timeout is invalid.
 * @retval MAX30102_UNSUPPORTED_CONFIGURATION Configuration is unsupported.
 * @retval MAX30102_DEVICE_NOT_FOUND PART_ID differs from 0x15.
 * @retval MAX30102_I2C_ERROR A transport operation failed.
 * @retval MAX30102_TIMEOUT RESET did not self-clear in time.
 * @post On success, configuration and FIFO state are valid and synchronized.
 * @note On failure, initialized remains false. If I/O was bound, diagnostic
 * identification and raw reads remain available.
 */
max30102_status_t MAX30102_Init(max30102_t *dev,
                                const max30102_io_t *io,
                                const max30102_config_t *config);

/**
 * @brief Applies a complete configuration as a new acquisition epoch.
 * @param dev Initialized context.
 * @param config New coherent configuration.
 * @return MAX30102_OK or a validation/state/I2C error.
 * @note Places the sensor in shutdown, programs configuration, clears FIFO and
 * status flags, then wakes it. Affects 0x02-0x0D and 0x11-0x12 as applicable;
 * reads 0x00-0x01. All pending samples are discarded.
 * @warning Partial failure invalidates configuration/FIFO and the driver tries
 * to leave the sensor in shutdown. Reapply or reinitialize before acquisition.
 */
max30102_status_t MAX30102_ApplyConfiguration(max30102_t *dev,
                                              const max30102_config_t *config);

/**
 * @brief Reads PART_ID and verifies that it equals 0x15.
 * @param dev Context with valid I2C callbacks; full initialization is optional.
 * @retval MAX30102_OK Expected part detected.
 * @retval MAX30102_DEVICE_NOT_FOUND A different value was read and cached.
 * @retval MAX30102_NOT_INITIALIZED I/O has not been bound.
 * @retval MAX30102_I2C_ERROR PART_ID could not be read.
 * @note Reads register 0xFF without changing configuration.
 */
max30102_status_t MAX30102_VerifyCommunication(max30102_t *dev);

/**
 * @brief Reads and caches PART_ID for diagnostics.
 * @param dev Context with valid I2C callbacks.
 * @param part_id Destination byte.
 * @return MAX30102_OK or a pointer/I2C/I/O-state error.
 * @note Works after a failed Init when I/O was already bound. Register 0xFF.
 */
max30102_status_t MAX30102_GetPartID(max30102_t *dev, uint8_t *part_id);

/**
 * @brief Reads and caches REVISION_ID for diagnostics.
 * @param dev Context with valid I2C callbacks.
 * @param revision_id Destination byte.
 * @return MAX30102_OK or a pointer/I2C/I/O-state error.
 * @note Works with io_ready even if complete initialization failed. Register 0xFE.
 */
max30102_status_t MAX30102_GetRevisionID(max30102_t *dev,
                                         uint8_t *revision_id);

/**
 * @brief Returns cached identification information.
 * @param dev Context with valid I2C callbacks.
 * @param info Destination structure.
 * @return MAX30102_OK or a pointer/I/O-state error.
 * @note Does not perform an I2C transaction.
 */
max30102_status_t MAX30102_GetDeviceInfo(max30102_t *dev,
                                         max30102_device_info_t *info);

/**
 * @brief Performs a timed software reset.
 * @param dev Initialized context.
 * @return MAX30102_OK, MAX30102_TIMEOUT, or a pointer/state/I2C error.
 * @note Configuration, FIFO synchronization, and temperature state are
 * invalidated before RESET is written. Call ApplyConfiguration afterwards.
 * Register affected: MODE_CONFIG (0x09).
 */
max30102_status_t MAX30102_Reset(max30102_t *dev);

/** @copydoc MAX30102_Reset */
max30102_status_t MAX30102_SoftReset(max30102_t *dev);

/**
 * @brief Places the sensor in software shutdown.
 * @param dev Initialized context.
 * @return MAX30102_OK or a pointer/state/I2C error.
 * @note Registers/FIFO are retained and interrupt status is cleared. Reserved
 * MODE_CONFIG bits are written as zero.
 */
max30102_status_t MAX30102_Shutdown(max30102_t *dev);

/**
 * @brief Leaves software shutdown.
 * @param dev Initialized context with valid complete configuration.
 * @return MAX30102_OK or a pointer/state/I2C error.
 * @note Rejected after reset, brownout, dangerous raw write, or partial apply.
 */
max30102_status_t MAX30102_Wakeup(max30102_t *dev);

/**
 * @brief Selects HR, SpO2, or Multi-LED mode as a new acquisition epoch.
 * @param dev Initialized context with valid configuration.
 * @param mode Valid operating mode.
 * @return MAX30102_OK or a validation/state/I2C error.
 * @note A real mode change safely performs a complete ApplyConfiguration,
 * including MODE_CONFIG (0x09), and discards FIFO data.
 */
max30102_status_t MAX30102_SetMode(max30102_t *dev, max30102_mode_t mode);

/**
 * @brief Changes optical ADC range and starts a new acquisition epoch.
 * @param dev Initialized context with valid configuration.
 * @param range Valid ADC range.
 * @return MAX30102_OK or a validation/state/I2C error.
 * @note Reapplies the complete configuration, including SPO2_CONFIG (0x0A),
 * and clears FIFO when the value changes.
 */
max30102_status_t MAX30102_SetADCRange(max30102_t *dev,
                                       max30102_adc_range_t range);

/**
 * @brief Changes sample rate after SR/PW validation.
 * @param dev Initialized context with valid configuration.
 * @param rate Valid sample-rate encoding.
 * @return MAX30102_OK or a validation/state/I2C error.
 * @note Reapplies the complete configuration, including SPO2_CONFIG (0x0A),
 * and clears FIFO when the value changes.
 */
max30102_status_t MAX30102_SetSampleRate(max30102_t *dev,
                                         max30102_sample_rate_t rate);

/**
 * @brief Changes pulse width/effective resolution after SR/PW validation.
 * @param dev Initialized context with valid configuration.
 * @param width Valid pulse-width encoding.
 * @return MAX30102_OK or a validation/state/I2C error.
 * @note Reapplies the complete configuration, including SPO2_CONFIG (0x0A),
 * and clears FIFO when the value changes.
 */
max30102_status_t MAX30102_SetPulseWidth(max30102_t *dev,
                                         max30102_pulse_width_t width);

/**
 * @brief Changes raw LED1/RED amplitude and starts a new acquisition epoch.
 * @param dev Initialized context with valid configuration.
 * @param current_code Raw 0x00..0xFF pulse-amplitude code.
 * @return MAX30102_OK or a pointer/state/I2C error.
 * @note Datasheet current values are typical. A complete reapply writes
 * LED1_PA (0x0C) and clears FIFO when changed.
 */
max30102_status_t MAX30102_SetLED1Current(max30102_t *dev,
                                          max30102_led_current_code_t current_code);

/**
 * @brief Changes raw LED2/IR amplitude and starts a new acquisition epoch.
 * @param dev Initialized context with valid configuration.
 * @param current_code Raw 0x00..0xFF pulse-amplitude code.
 * @return MAX30102_OK or a pointer/state/I2C error.
 * @note Datasheet current values are typical. A complete reapply writes
 * LED2_PA (0x0D) and clears FIFO when changed.
 */
max30102_status_t MAX30102_SetLED2Current(max30102_t *dev,
                                          max30102_led_current_code_t current_code);

/**
 * @brief Changes both raw LED amplitudes as one new acquisition epoch.
 * @param dev Initialized context with valid configuration.
 * @param led1_current_code Raw LED1/RED code.
 * @param led2_current_code Raw LED2/IR code.
 * @return MAX30102_OK or a pointer/state/I2C error.
 * @note Reapplies configuration, writes LED1_PA/LED2_PA (0x0C/0x0D), and
 * clears FIFO if either value changes.
 */
max30102_status_t MAX30102_SetLEDs(max30102_t *dev,
                                   max30102_led_current_code_t led1_current_code,
                                   max30102_led_current_code_t led2_current_code);

/**
 * @brief Changes FIFO sample averaging as a new acquisition epoch.
 * @param dev Initialized context with valid configuration.
 * @param average Distinct supported SMP_AVE value.
 * @return MAX30102_OK or a validation/state/I2C error.
 * @note Reapplies configuration, including FIFO_CONFIG.SMP_AVE (0x08), and
 * clears pending samples when changed.
 */
max30102_status_t MAX30102_SetSampleAverage(max30102_t *dev,
                                            max30102_sample_average_t average);

/**
 * @brief Configures averaging, rollover, and A_FULL threshold.
 * @param dev Initialized context with valid configuration.
 * @param average Supported sample average.
 * @param rollover_enabled True to roll when full.
 * @param almost_full_value Empty positions remaining at A_FULL, 0..15.
 * @return MAX30102_OK or a validation/state/I2C error.
 * @note A nonzero margin and prompt servicing are recommended. Changed values
 * start a new acquisition epoch, write FIFO_CONFIG (0x08), and clear FIFO.
 */
max30102_status_t MAX30102_ConfigureFIFO(max30102_t *dev,
                                         max30102_sample_average_t average,
                                         bool rollover_enabled,
                                         uint8_t almost_full_value);

/**
 * @brief Programs the four Multi-LED slots.
 * @param dev Initialized context with valid configuration.
 * @param slot1 First slot.
 * @param slot2 Second slot.
 * @param slot3 Third slot.
 * @param slot4 Fourth slot.
 * @return MAX30102_OK or a validation/state/I2C error.
 * @note Slots must be contiguous from SLOT1; repeated RED/IR is allowed. A
 * real slot change writes 0x11/0x12 through a complete reapply and discards
 * pending FIFO data.
 */
max30102_status_t MAX30102_ConfigureSlots(max30102_t *dev,
                                          max30102_slot_t slot1,
                                          max30102_slot_t slot2,
                                          max30102_slot_t slot3,
                                          max30102_slot_t slot4);

/**
 * @brief Clears FIFO pointers, overflow count, and synchronization errors.
 * @param dev Initialized context.
 * @return MAX30102_OK or a pointer/state/I2C error.
 * @note Writes zero to 0x04..0x06 and discards pending samples. Use after
 * FIFO_OVERFLOW or FIFO_UNSYNCHRONIZED. It does not change SHDN state. A
 * failed clear invalidates configuration and requires full reapplication.
 */
max30102_status_t MAX30102_ClearFIFO(max30102_t *dev);

/**
 * @brief Reads FIFO pointers, overflow, and safe modular availability.
 * @param dev Initialized context.
 * @param info Destination FIFO information.
 * @retval MAX30102_OK Information is usable.
 * @retval MAX30102_FIFO_OVERFLOW Data loss is recorded; call ClearFIFO.
 * @retval MAX30102_FIFO_UNSYNCHRONIZED Equal pointers are ambiguous or FIFO
 * state was invalidated; call ClearFIFO or ApplyConfiguration.
 * @note Reads FIFO_WR_PTR, OVF_COUNTER, and FIFO_RD_PTR (0x04-0x06). It never
 * invents 32 samples solely from WR_PTR == RD_PTR.
 */
max30102_status_t MAX30102_GetFIFOInfo(max30102_t *dev,
                                       max30102_fifo_info_t *info);

/**
 * @brief Returns safely determined unread FIFO samples.
 * @param dev Initialized context.
 * @param available_samples Destination count, 0..31 when successful.
 * @return MAX30102_OK, FIFO_OVERFLOW, FIFO_UNSYNCHRONIZED, or state/I2C error.
 * @note Reads the FIFO state registers 0x04-0x06.
 */
max30102_status_t MAX30102_GetAvailableSamples(max30102_t *dev,
                                               uint8_t *available_samples);

/**
 * @brief Reads complete raw samples in one FIFO_DATA burst.
 * @param dev Initialized, configured, FIFO-synchronized context.
 * @param samples Caller array with max_samples entries.
 * @param max_samples Nonzero sample capacity.
 * @param samples_read Completed samples; set to zero before work.
 * @retval MAX30102_OK One or more complete samples returned.
 * @retval MAX30102_FIFO_EMPTY FIFO is safely known empty.
 * @retval MAX30102_FIFO_OVERFLOW Temporal continuity was lost; no samples returned.
 * @retval MAX30102_FIFO_UNSYNCHRONIZED Occupancy/read position is untrustworthy.
 * @retval MAX30102_I2C_ERROR Pointer or burst transaction failed.
 * @note On burst failure the original FIFO_RD_PTR is restored. If restoration
 * fails, FIFO is marked unsynchronized. A failed post-burst integrity check
 * also returns an error with samples_read equal to zero. Reading FIFO_DATA
 * (0x07) clears PPG_RDY; pointer state is read from 0x04-0x06.
 * Worst-case local raw buffer is intentionally 384 bytes; verify complete
 * XC16 stack use in the linker map, including ISR nesting.
 */
max30102_status_t MAX30102_ReadFIFO(max30102_t *dev,
                                    max30102_sample_t *samples,
                                    uint8_t max_samples,
                                    uint8_t *samples_read);

/**
 * @brief Replaces all software-enableable interrupt sources.
 * @param dev Initialized context with valid configuration.
 * @param interrupt_mask Enableable sources; PWR_RDY is rejected.
 * @return MAX30102_OK or a validation/state/I2C error.
 * @note Writes complete INT_ENABLE1/2 bytes with unused bits forced zero.
 */
max30102_status_t MAX30102_ConfigureInterrupts(max30102_t *dev,
                                               uint16_t interrupt_mask);

/**
 * @brief Enables selected interrupt sources while preserving documented ones.
 * @param dev Initialized context with valid configuration.
 * @param interrupt_mask Enableable sources; PWR_RDY is rejected.
 * @return MAX30102_OK or a validation/state/I2C error.
 * @note Reserved bits are forced zero; partial failure invalidates configuration.
 */
max30102_status_t MAX30102_EnableInterrupts(max30102_t *dev,
                                            uint16_t interrupt_mask);

/**
 * @brief Disables selected interrupt sources while preserving documented ones.
 * @param dev Initialized context with valid configuration.
 * @param interrupt_mask Enableable sources; PWR_RDY is rejected.
 * @return MAX30102_OK or a validation/state/I2C error.
 * @note Reserved bits are forced zero; partial failure invalidates configuration.
 */
max30102_status_t MAX30102_DisableInterrupts(max30102_t *dev,
                                             uint16_t interrupt_mask);

/**
 * @brief Reads and clears documented interrupt status flags.
 * @param dev Initialized context.
 * @param interrupt_status Destination logical status mask.
 * @return MAX30102_OK or a pointer/state/I2C error.
 * @note Reading 0x00/0x01 clears flags. PWR_RDY invalidates configuration,
 * FIFO synchronization, and temperature conversion; reapply configuration.
 */
max30102_status_t MAX30102_GetInterruptStatus(max30102_t *dev,
                                              uint16_t *interrupt_status);

/**
 * @brief Starts one die-temperature conversion.
 * @param dev Initialized context.
 * @return MAX30102_OK or a pointer/state/I2C error.
 * @note Writes TEMP_CONFIG as 0x01, forcing reserved bits zero. TEMP_EN self-clears.
 */
max30102_status_t MAX30102_StartTemperatureConversion(max30102_t *dev);

/**
 * @brief Checks completion of a conversion started through this context.
 * @param dev Initialized context.
 * @param ready Destination readiness flag.
 * @retval MAX30102_OK A tracked conversion exists; ready contains its state.
 * @retval MAX30102_DATA_NOT_READY No tracked conversion exists.
 * @note Reads TEMP_CONFIG and does not clear DIE_TEMP_RDY.
 */
max30102_status_t MAX30102_IsTemperatureReady(max30102_t *dev, bool *ready);

/**
 * @brief Starts if necessary, waits with timeout, and reads die temperature.
 * @param dev Initialized context.
 * @param temperature_celsius Destination in degrees Celsius.
 * @return MAX30102_OK, MAX30102_TIMEOUT, or a pointer/state/I2C error.
 * @note TINT is signed two's complement; TFRAC adds positive 0.0625 C
 * increments. Reading TFRAC clears DIE_TEMP_RDY.
 */
max30102_status_t MAX30102_ReadTemperature(max30102_t *dev,
                                           float *temperature_celsius);

/**
 * @brief Reads one register for laboratory diagnostics.
 * @param dev Context with io_ready; full initialization is optional.
 * @param reg Register address.
 * @param value Destination byte.
 * @return MAX30102_OK or a pointer/I2C/I/O-state error.
 * @warning Status reads clear flags. FIFO_DATA consumes data and invalidates
 * synchronization. TFRAC clears DIE_TEMP_RDY.
 */
max30102_status_t MAX30102_ReadRegister(max30102_t *dev,
                                        uint8_t reg,
                                        uint8_t *value);

/**
 * @brief Writes one raw register for laboratory diagnostics.
 * @param dev Context with io_ready; full initialization is optional.
 * @param reg Register address.
 * @param value Raw byte.
 * @return MAX30102_OK or a pointer/I2C/I/O-state error.
 * @warning Critical state is invalidated before the attempt because an I2C
 * error can occur after hardware accepted the byte.
 */
max30102_status_t MAX30102_WriteRegister(max30102_t *dev,
                                         uint8_t reg,
                                         uint8_t value);

/**
 * @brief Reads multiple bytes through one callback transaction.
 * @param dev Context with io_ready.
 * @param reg Initial address.
 * @param buffer Destination buffer.
 * @param length Nonzero byte count.
 * @return MAX30102_OK or a validation/pointer/I2C/I/O-state error.
 * @warning A FIFO_DATA raw burst invalidates synchronization because semantic
 * sample framing is not enforced by this diagnostic API.
 */
max30102_status_t MAX30102_ReadRegisters(max30102_t *dev,
                                         uint8_t reg,
                                         uint8_t *buffer,
                                         uint16_t length);

/**
 * @brief Writes sequential raw registers in one callback transaction.
 * @param dev Context with io_ready.
 * @param reg Initial address.
 * @param buffer Source buffer.
 * @param length Nonzero count that must not wrap beyond 0xFF.
 * @return MAX30102_OK or a validation/pointer/I2C/I/O-state error.
 * @warning Relevant cached state is invalidated before any critical raw write,
 * even if the callback later reports an error.
 */
max30102_status_t MAX30102_WriteRegisters(max30102_t *dev,
                                          uint8_t reg,
                                          const uint8_t *buffer,
                                          uint16_t length);

/*
 * Conceptual use; application callbacks are not implemented here:
 *
 * max30102_t sensor;
 * max30102_io_t io = {
 *     app_i2c_write, app_i2c_read, app_delay_ms, app_get_tick_ms
 * };
 * max30102_config_t cfg = {
 *     MAX30102_MODE_SPO2,
 *     MAX30102_ADC_RANGE_4096_NA,
 *     MAX30102_SAMPLE_RATE_100_SPS,
 *     MAX30102_PULSE_WIDTH_411_US_18_BIT,
 *     0x24u, 0x24u,
 *     MAX30102_SAMPLE_AVERAGE_4,
 *     false, 0x0Fu,
 *     { MAX30102_SLOT_NONE, MAX30102_SLOT_NONE,
 *       MAX30102_SLOT_NONE, MAX30102_SLOT_NONE },
 *     100u,
 *     MAX30102_INTERRUPT_PPG_RDY
 * };
 * max30102_sample_t samples[4];
 * uint8_t count;
 *
 * status = MAX30102_Init(&sensor, &io, &cfg);
 * if (status == MAX30102_OK) {
 *     status = MAX30102_ReadFIFO(&sensor, samples, 4u, &count);
 *     if ((status == MAX30102_FIFO_OVERFLOW) ||
 *         (status == MAX30102_FIFO_UNSYNCHRONIZED)) {
 *         (void)MAX30102_ClearFIFO(&sensor);
 *     }
 * }
 */

#ifdef __cplusplus
}
#endif

#endif /* MAX30102_H */
