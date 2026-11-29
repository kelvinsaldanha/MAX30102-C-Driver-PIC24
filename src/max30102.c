/**
 * @file max30102.c
 * @brief Hardware-independent MAX30102 raw-data driver implementation.
 *
 * Register definitions follow MAX30102 Rev. 1, October 2018. Proximity-mode
 * registers from older revisions are intentionally not implemented.
 */

#include "max30102.h"

/* Register map. */
#define MAX30102_REG_INT_STATUS1             (0x00u)
#define MAX30102_REG_INT_STATUS2             (0x01u)
#define MAX30102_REG_INT_ENABLE1             (0x02u)
#define MAX30102_REG_INT_ENABLE2             (0x03u)
#define MAX30102_REG_FIFO_WR_PTR             (0x04u)
#define MAX30102_REG_OVF_COUNTER             (0x05u)
#define MAX30102_REG_FIFO_RD_PTR             (0x06u)
#define MAX30102_REG_FIFO_DATA               (0x07u)
#define MAX30102_REG_FIFO_CONFIG             (0x08u)
#define MAX30102_REG_MODE_CONFIG             (0x09u)
#define MAX30102_REG_SPO2_CONFIG             (0x0Au)
#define MAX30102_REG_LED1_PA                 (0x0Cu)
#define MAX30102_REG_LED2_PA                 (0x0Du)
#define MAX30102_REG_MULTI_LED_CTRL1         (0x11u)
#define MAX30102_REG_MULTI_LED_CTRL2         (0x12u)
#define MAX30102_REG_TEMP_INTEGER            (0x1Fu)
#define MAX30102_REG_TEMP_FRACTION           (0x20u)
#define MAX30102_REG_TEMP_CONFIG             (0x21u)
#define MAX30102_REG_REVISION_ID             (0xFEu)
#define MAX30102_REG_PART_ID                 (0xFFu)

/* Interrupt fields. Unused enable bits must be written as zero. */
#define MAX30102_INT1_A_FULL_MASK             (0x80u)
#define MAX30102_INT1_PPG_RDY_MASK            (0x40u)
#define MAX30102_INT1_ALC_OVF_MASK            (0x20u)
#define MAX30102_INT1_ENABLE_MASK             (0xE0u)
#define MAX30102_INT1_PWR_RDY_MASK            (0x01u)
#define MAX30102_INT2_DIE_TEMP_RDY_MASK       (0x02u)
#define MAX30102_INT2_ENABLE_MASK             (0x02u)

/* FIFO pointer and configuration fields. */
#define MAX30102_FIFO_POINTER_MASK            (0x1Fu)
#define MAX30102_FIFO_SMP_AVE_MASK            (0xE0u)
#define MAX30102_FIFO_SMP_AVE_SHIFT           (5u)
#define MAX30102_FIFO_ROLLOVER_MASK           (0x10u)
#define MAX30102_FIFO_A_FULL_MASK             (0x0Fu)
#define MAX30102_FIFO_A_FULL_MAX              (0x0Fu)

/* MODE_CONFIG fields. Bits 5:3 are always written as zero. */
#define MAX30102_MODE_SHDN_MASK               (0x80u)
#define MAX30102_MODE_RESET_MASK              (0x40u)
#define MAX30102_MODE_FIELD_MASK              (0x07u)

/* SPO2_CONFIG fields. Bit 7 is always written as zero. */
#define MAX30102_SPO2_ADC_RANGE_MASK          (0x60u)
#define MAX30102_SPO2_ADC_RANGE_SHIFT         (5u)
#define MAX30102_SPO2_SAMPLE_RATE_MASK        (0x1Cu)
#define MAX30102_SPO2_SAMPLE_RATE_SHIFT       (2u)
#define MAX30102_SPO2_PULSE_WIDTH_MASK        (0x03u)

/* Multi-LED slot fields. Bits 7 and 3 are always written as zero. */
#define MAX30102_SLOT_FIELD_MASK              (0x07u)
#define MAX30102_SLOT_UPPER_MASK              (0x70u)
#define MAX30102_SLOT_UPPER_SHIFT             (4u)

/* Temperature fields. TEMP_CONFIG bits 7:1 are always written as zero. */
#define MAX30102_TEMP_ENABLE_MASK             (0x01u)
#define MAX30102_TEMP_FRACTION_MASK           (0x0Fu)
#define MAX30102_TEMP_SIGN_BIT_MASK           (0x80u)
#define MAX30102_TEMP_BYTE_MODULUS            (256)
#define MAX30102_TEMP_FRACTION_SCALE_C        (0.0625f)

/* Transfer sizing and timing. */
#define MAX30102_BYTES_PER_CHANNEL            (3u)
#define MAX30102_FIFO_MAX_BURST_BYTES         \
    (MAX30102_FIFO_DEPTH * MAX30102_MAX_CHANNELS * MAX30102_BYTES_PER_CHANNEL)
#define MAX30102_FIFO_POINTER_REGISTER_COUNT  (3u)
#define MAX30102_INTERRUPT_REGISTER_COUNT     (2u)
#define MAX30102_LED_REGISTER_COUNT           (2u)
#define MAX30102_SLOT_REGISTER_COUNT          (2u)
#define MAX30102_TEMPERATURE_REGISTER_COUNT   (2u)
#define MAX30102_POLL_INTERVAL_MS             (1u)
#define MAX30102_DEFAULT_TIMEOUT_MS           (100u)
#define MAX30102_REGISTER_ADDRESS_SPACE       (256u)
#define MAX30102_MILLISECONDS_PER_SECOND      ((uint32_t)1000u)
#define MAX30102_FIFO_TIMING_MAX_ELAPSED_MS   ((uint32_t)1000u)

#define MAX30102_INTERRUPT_ENABLEABLE_MASK    \
    ((uint16_t)(MAX30102_INTERRUPT_A_FULL | MAX30102_INTERRUPT_PPG_RDY | \
                MAX30102_INTERRUPT_ALC_OVF | MAX30102_INTERRUPT_DIE_TEMP_RDY))

/* Private helpers. */
static bool prv_io_is_valid(const max30102_io_t *io);
static uint16_t prv_get_timeout_ms(const max30102_t *dev);
static max30102_status_t prv_require_io(const max30102_t *dev);
static max30102_status_t prv_require_initialized(const max30102_t *dev);
static max30102_status_t prv_require_valid_configuration(const max30102_t *dev);
static max30102_status_t prv_read_multiple(max30102_t *dev,
                                           uint8_t reg,
                                           uint8_t *buffer,
                                           uint16_t length);
static max30102_status_t prv_write_multiple(max30102_t *dev,
                                            uint8_t reg,
                                            const uint8_t *buffer,
                                            uint16_t length);
static max30102_status_t prv_read_register(max30102_t *dev,
                                           uint8_t reg,
                                           uint8_t *value);
static max30102_status_t prv_write_register(max30102_t *dev,
                                            uint8_t reg,
                                            uint8_t value);
static max30102_status_t prv_validate_mode(max30102_mode_t mode);
static max30102_status_t prv_validate_adc_range(max30102_adc_range_t range);
static max30102_status_t prv_validate_sample_rate(max30102_sample_rate_t rate);
static max30102_status_t prv_validate_pulse_width(max30102_pulse_width_t width);
static max30102_status_t prv_validate_sample_average(max30102_sample_average_t average);
static max30102_status_t prv_validate_sample_rate_pulse_width(max30102_mode_t mode,
                                                              max30102_sample_rate_t rate,
                                                              max30102_pulse_width_t width);
static max30102_status_t prv_validate_fifo_config(const max30102_fifo_config_t *fifo);
static max30102_status_t prv_validate_slots(const max30102_slot_t slot[MAX30102_MAX_CHANNELS],
                                            bool active_slot_required);
static max30102_status_t prv_validate_interrupt_mask(uint16_t interrupt_mask);
static max30102_status_t prv_validate_config(const max30102_config_t *config);
static void prv_invalidate_fifo(max30102_t *dev);
static void prv_mark_fifo_empty(max30102_t *dev);
static void prv_invalidate_configuration(max30102_t *dev);
static void prv_invalidate_after_power_loss(max30102_t *dev);
static uint16_t prv_sample_rate_to_sps(max30102_sample_rate_t rate);
static bool prv_fifo_cannot_receive_count(const max30102_t *dev,
                                          uint8_t sample_count,
                                          uint32_t reference_tick);
static uint8_t prv_build_fifo_config(const max30102_config_t *config);
static uint8_t prv_build_spo2_config(const max30102_config_t *config);
static void prv_build_slot_registers(const max30102_slot_t slot[MAX30102_MAX_CHANNELS],
                                     uint8_t *control1,
                                     uint8_t *control2);
static void prv_interrupt_mask_to_registers(uint16_t interrupt_mask,
                                            uint8_t *enable1,
                                            uint8_t *enable2);
static uint16_t prv_registers_to_interrupt_status(uint8_t status1,
                                                  uint8_t status2);
static max30102_status_t prv_write_interrupt_mask(max30102_t *dev,
                                                  uint16_t interrupt_mask);
static max30102_status_t prv_set_shutdown_state(max30102_t *dev,
                                                bool shutdown,
                                                max30102_mode_t mode);
static void prv_try_shutdown(max30102_t *dev, max30102_mode_t mode);
static max30102_status_t prv_wait_for_reset_clear(max30102_t *dev);
static max30102_status_t prv_wait_for_temperature_ready(max30102_t *dev);
static max30102_status_t prv_soft_reset_internal(max30102_t *dev);
static max30102_status_t prv_clear_fifo_internal(max30102_t *dev);
static max30102_status_t prv_clear_interrupt_status(max30102_t *dev);
static max30102_status_t prv_apply_configuration_internal(max30102_t *dev,
                                                          const max30102_config_t *config);
static max30102_status_t prv_read_fifo_pointers(max30102_t *dev,
                                                uint8_t *write_pointer,
                                                uint8_t *read_pointer,
                                                uint8_t *overflow_counter);
static uint8_t prv_fifo_modular_difference(uint8_t write_pointer,
                                           uint8_t read_pointer);
static max30102_status_t prv_get_fifo_info_internal(max30102_t *dev,
                                                    max30102_fifo_info_t *info);
static max30102_status_t prv_refresh_fifo_after_read(max30102_t *dev,
                                                     uint8_t base_remaining,
                                                     uint32_t burst_start_tick);
static uint8_t prv_get_active_channel_count(const max30102_t *dev);
static uint8_t prv_get_bytes_per_sample(const max30102_t *dev);
static uint32_t prv_bytes_to_18bit(const uint8_t *bytes);
static float prv_convert_temperature(uint8_t integer_byte,
                                     uint8_t fraction_byte);
static bool prv_transfer_range_is_valid(uint8_t reg,
                                        uint16_t length,
                                        bool fifo_read);
static bool prv_range_touches(uint8_t reg,
                              uint16_t length,
                              uint8_t target);
static bool prv_range_touches_configuration(uint8_t reg, uint16_t length);
static void prv_invalidate_for_raw_write(max30102_t *dev,
                                         uint8_t reg,
                                         uint16_t length);
static void prv_process_raw_read_side_effects(max30102_t *dev,
                                              uint8_t reg,
                                              uint8_t *buffer,
                                              uint16_t length);

static bool prv_io_is_valid(const max30102_io_t *io)
{
    return (io != NULL) &&
           (io->write != NULL) &&
           (io->read != NULL) &&
           (io->delay_ms != NULL) &&
           (io->get_tick_ms != NULL);
}

static uint16_t prv_get_timeout_ms(const max30102_t *dev)
{
    return (dev->config.timeout_ms != 0u)
               ? dev->config.timeout_ms
               : MAX30102_DEFAULT_TIMEOUT_MS;
}

static max30102_status_t prv_require_io(const max30102_t *dev)
{
    if (dev == NULL)
    {
        return MAX30102_NULL_POINTER;
    }
    if ((!dev->io_ready) || (!prv_io_is_valid(&dev->io)))
    {
        return MAX30102_NOT_INITIALIZED;
    }
    return MAX30102_OK;
}

static max30102_status_t prv_require_initialized(const max30102_t *dev)
{
    max30102_status_t status = prv_require_io(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    return dev->initialized ? MAX30102_OK : MAX30102_NOT_INITIALIZED;
}

static max30102_status_t prv_require_valid_configuration(const max30102_t *dev)
{
    max30102_status_t status = prv_require_initialized(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    return dev->configuration_valid
               ? MAX30102_OK
               : MAX30102_CONFIGURATION_INVALID;
}

static max30102_status_t prv_read_multiple(max30102_t *dev,
                                           uint8_t reg,
                                           uint8_t *buffer,
                                           uint16_t length)
{
    max30102_status_t bus_status;

    if ((dev == NULL) || (buffer == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    if (length == 0u)
    {
        return MAX30102_INVALID_PARAMETER;
    }

    bus_status = dev->io.read(MAX30102_I2C_ADDRESS_7BIT,
                              reg,
                              buffer,
                              length,
                              prv_get_timeout_ms(dev));
    return (bus_status == MAX30102_OK) ? MAX30102_OK : MAX30102_I2C_ERROR;
}

static max30102_status_t prv_write_multiple(max30102_t *dev,
                                            uint8_t reg,
                                            const uint8_t *buffer,
                                            uint16_t length)
{
    max30102_status_t bus_status;

    if ((dev == NULL) || (buffer == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    if (length == 0u)
    {
        return MAX30102_INVALID_PARAMETER;
    }

    bus_status = dev->io.write(MAX30102_I2C_ADDRESS_7BIT,
                               reg,
                               buffer,
                               length,
                               prv_get_timeout_ms(dev));
    return (bus_status == MAX30102_OK) ? MAX30102_OK : MAX30102_I2C_ERROR;
}

static max30102_status_t prv_read_register(max30102_t *dev,
                                           uint8_t reg,
                                           uint8_t *value)
{
    return prv_read_multiple(dev, reg, value, 1u);
}

static max30102_status_t prv_write_register(max30102_t *dev,
                                            uint8_t reg,
                                            uint8_t value)
{
    return prv_write_multiple(dev, reg, &value, 1u);
}

static max30102_status_t prv_validate_mode(max30102_mode_t mode)
{
    if ((mode != MAX30102_MODE_HEART_RATE) &&
        (mode != MAX30102_MODE_SPO2) &&
        (mode != MAX30102_MODE_MULTI_LED))
    {
        return MAX30102_INVALID_PARAMETER;
    }
    return MAX30102_OK;
}

static max30102_status_t prv_validate_adc_range(max30102_adc_range_t range)
{
    switch (range)
    {
        case MAX30102_ADC_RANGE_2048_NA:
        case MAX30102_ADC_RANGE_4096_NA:
        case MAX30102_ADC_RANGE_8192_NA:
        case MAX30102_ADC_RANGE_16384_NA:
            return MAX30102_OK;
        default:
            return MAX30102_INVALID_PARAMETER;
    }
}

static max30102_status_t prv_validate_sample_rate(max30102_sample_rate_t rate)
{
    switch (rate)
    {
        case MAX30102_SAMPLE_RATE_50_SPS:
        case MAX30102_SAMPLE_RATE_100_SPS:
        case MAX30102_SAMPLE_RATE_200_SPS:
        case MAX30102_SAMPLE_RATE_400_SPS:
        case MAX30102_SAMPLE_RATE_800_SPS:
        case MAX30102_SAMPLE_RATE_1000_SPS:
        case MAX30102_SAMPLE_RATE_1600_SPS:
        case MAX30102_SAMPLE_RATE_3200_SPS:
            return MAX30102_OK;
        default:
            return MAX30102_INVALID_PARAMETER;
    }
}

static max30102_status_t prv_validate_pulse_width(max30102_pulse_width_t width)
{
    switch (width)
    {
        case MAX30102_PULSE_WIDTH_69_US_15_BIT:
        case MAX30102_PULSE_WIDTH_118_US_16_BIT:
        case MAX30102_PULSE_WIDTH_215_US_17_BIT:
        case MAX30102_PULSE_WIDTH_411_US_18_BIT:
            return MAX30102_OK;
        default:
            return MAX30102_INVALID_PARAMETER;
    }
}

static max30102_status_t prv_validate_sample_average(max30102_sample_average_t average)
{
    switch (average)
    {
        case MAX30102_SAMPLE_AVERAGE_1:
        case MAX30102_SAMPLE_AVERAGE_2:
        case MAX30102_SAMPLE_AVERAGE_4:
        case MAX30102_SAMPLE_AVERAGE_8:
        case MAX30102_SAMPLE_AVERAGE_16:
        case MAX30102_SAMPLE_AVERAGE_32:
            return MAX30102_OK;
        default:
            return MAX30102_INVALID_PARAMETER;
    }
}

static max30102_status_t prv_validate_sample_rate_pulse_width(max30102_mode_t mode,
                                                              max30102_sample_rate_t rate,
                                                              max30102_pulse_width_t width)
{
    /* MAX30102 Rev. 1, Table 12: HR allowed-setting envelope. */
    static const uint8_t hr_max_rate_by_width[4] = {
        (uint8_t)MAX30102_SAMPLE_RATE_3200_SPS,
        (uint8_t)MAX30102_SAMPLE_RATE_1600_SPS,
        (uint8_t)MAX30102_SAMPLE_RATE_1600_SPS,
        (uint8_t)MAX30102_SAMPLE_RATE_1000_SPS
    };
    /* MAX30102 Rev. 1, Table 11: SpO2 allowed-setting envelope. */
    static const uint8_t spo2_max_rate_by_width[4] = {
        (uint8_t)MAX30102_SAMPLE_RATE_1600_SPS,
        (uint8_t)MAX30102_SAMPLE_RATE_1000_SPS,
        (uint8_t)MAX30102_SAMPLE_RATE_800_SPS,
        (uint8_t)MAX30102_SAMPLE_RATE_400_SPS
    };
    /*
     * Driver policy, not a datasheet Multi-LED table: Rev. 1 does not provide
     * a separate SR/PW matrix for Multi-LED. Until an authoritative matrix is
     * available, Multi-LED is constrained to the conservative two-channel
     * SpO2 envelope. This policy is intentionally isolated for future change.
     */
    static const uint8_t multi_led_policy_max_rate_by_width[4] = {
        (uint8_t)MAX30102_SAMPLE_RATE_1600_SPS,
        (uint8_t)MAX30102_SAMPLE_RATE_1000_SPS,
        (uint8_t)MAX30102_SAMPLE_RATE_800_SPS,
        (uint8_t)MAX30102_SAMPLE_RATE_400_SPS
    };
    const uint8_t *maximum_rate_table;
    max30102_status_t status;

    status = prv_validate_mode(mode);
    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_validate_sample_rate(rate);
    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_validate_pulse_width(width);
    if (status != MAX30102_OK)
    {
        return status;
    }

    if (mode == MAX30102_MODE_HEART_RATE)
    {
        maximum_rate_table = hr_max_rate_by_width;
    }
    else if (mode == MAX30102_MODE_SPO2)
    {
        maximum_rate_table = spo2_max_rate_by_width;
    }
    else
    {
        maximum_rate_table = multi_led_policy_max_rate_by_width;
    }

    return ((uint8_t)rate <= maximum_rate_table[(uint8_t)width])
               ? MAX30102_OK
               : MAX30102_UNSUPPORTED_CONFIGURATION;
}

static max30102_status_t prv_validate_fifo_config(const max30102_fifo_config_t *fifo)
{
    max30102_status_t status;

    if (fifo == NULL)
    {
        return MAX30102_NULL_POINTER;
    }
    status = prv_validate_sample_average(fifo->sample_average);
    if (status != MAX30102_OK)
    {
        return status;
    }
    return (fifo->almost_full_value <= MAX30102_FIFO_A_FULL_MAX)
               ? MAX30102_OK
               : MAX30102_INVALID_PARAMETER;
}

static max30102_status_t prv_validate_slots(const max30102_slot_t slot[MAX30102_MAX_CHANNELS],
                                            bool active_slot_required)
{
    uint8_t index;
    uint8_t active_count = 0u;
    bool none_seen = false;

    if (slot == NULL)
    {
        return MAX30102_NULL_POINTER;
    }

    for (index = 0u; index < MAX30102_MAX_CHANNELS; ++index)
    {
        if ((slot[index] != MAX30102_SLOT_NONE) &&
            (slot[index] != MAX30102_SLOT_RED) &&
            (slot[index] != MAX30102_SLOT_IR))
        {
            return MAX30102_INVALID_PARAMETER;
        }
        if (slot[index] == MAX30102_SLOT_NONE)
        {
            none_seen = true;
        }
        else
        {
            if (none_seen)
            {
                return MAX30102_INVALID_PARAMETER;
            }
            ++active_count;
        }
    }

    if (active_slot_required && (active_count == 0u))
    {
        return MAX30102_UNSUPPORTED_CONFIGURATION;
    }
    return MAX30102_OK;
}

static max30102_status_t prv_validate_interrupt_mask(uint16_t interrupt_mask)
{
    return ((interrupt_mask & (uint16_t)(~MAX30102_INTERRUPT_ENABLEABLE_MASK)) == 0u)
               ? MAX30102_OK
               : MAX30102_INVALID_PARAMETER;
}

static max30102_status_t prv_validate_config(const max30102_config_t *config)
{
    max30102_fifo_config_t fifo;
    max30102_status_t status;

    if (config == NULL)
    {
        return MAX30102_NULL_POINTER;
    }
    if (config->timeout_ms == 0u)
    {
        return MAX30102_INVALID_PARAMETER;
    }
    status = prv_validate_mode(config->mode);
    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_validate_adc_range(config->adc_range);
    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_validate_sample_rate_pulse_width(config->mode,
                                                  config->sample_rate,
                                                  config->pulse_width);
    if (status != MAX30102_OK)
    {
        return status;
    }

    fifo.sample_average = config->sample_average;
    fifo.rollover_enabled = config->fifo_rollover_enabled;
    fifo.almost_full_value = config->fifo_almost_full;
    status = prv_validate_fifo_config(&fifo);
    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_validate_slots(config->slot,
                                config->mode == MAX30102_MODE_MULTI_LED);
    if (status != MAX30102_OK)
    {
        return status;
    }
    return prv_validate_interrupt_mask(config->interrupt_mask);
}

static void prv_invalidate_fifo(max30102_t *dev)
{
    dev->fifo_synchronized = false;
    dev->fifo_empty_known = false;
}

static void prv_mark_fifo_empty(max30102_t *dev)
{
    dev->fifo_synchronized = true;
    dev->fifo_empty_known = true;
    dev->fifo_empty_reference_tick_ms = dev->io.get_tick_ms();
}

static void prv_invalidate_configuration(max30102_t *dev)
{
    dev->configuration_valid = false;
    prv_invalidate_fifo(dev);
}

static void prv_invalidate_after_power_loss(max30102_t *dev)
{
    prv_invalidate_configuration(dev);
    dev->temperature_conversion_active = false;
}

static uint16_t prv_sample_rate_to_sps(max30102_sample_rate_t rate)
{
    static const uint16_t rates[8] = {
        50u, 100u, 200u, 400u, 800u, 1000u, 1600u, 3200u
    };

    return ((uint8_t)rate < 8u) ? rates[(uint8_t)rate] : 0u;
}

static bool prv_fifo_cannot_receive_count(const max30102_t *dev,
                                          uint8_t sample_count,
                                          uint32_t reference_tick)
{
    uint16_t samples_per_second;
    uint32_t elapsed_ms;
    uint32_t conservative_elapsed_ms;
    uint32_t earliest_fill_product;

    if (sample_count <= 1u)
    {
        return false;
    }
    samples_per_second = prv_sample_rate_to_sps(dev->config.sample_rate);
    if (samples_per_second == 0u)
    {
        return false;
    }

    elapsed_ms = (uint32_t)(dev->io.get_tick_ms() - reference_tick);
    if (elapsed_ms >= MAX30102_FIFO_TIMING_MAX_ELAPSED_MS)
    {
        return false;
    }

    /* Add one millisecond for tick quantization and assume the first sample
     * can arrive immediately. Sample averaging is deliberately ignored, which
     * makes this bound conservative rather than optimistic. */
    conservative_elapsed_ms = elapsed_ms + (uint32_t)1u;
    earliest_fill_product = ((uint32_t)sample_count - (uint32_t)1u) *
                            MAX30102_MILLISECONDS_PER_SECOND;
    return (conservative_elapsed_ms * (uint32_t)samples_per_second) <
           earliest_fill_product;
}

static uint8_t prv_build_fifo_config(const max30102_config_t *config)
{
    uint8_t value = (uint8_t)(((uint16_t)(uint8_t)config->sample_average <<
                               MAX30102_FIFO_SMP_AVE_SHIFT) &
                              (uint16_t)MAX30102_FIFO_SMP_AVE_MASK);

    if (config->fifo_rollover_enabled)
    {
        value |= MAX30102_FIFO_ROLLOVER_MASK;
    }
    value |= (uint8_t)(config->fifo_almost_full & MAX30102_FIFO_A_FULL_MASK);
    return value;
}

static uint8_t prv_build_spo2_config(const max30102_config_t *config)
{
    return (uint8_t)((((uint16_t)(uint8_t)config->adc_range <<
                       MAX30102_SPO2_ADC_RANGE_SHIFT) &
                      (uint16_t)MAX30102_SPO2_ADC_RANGE_MASK) |
                     (((uint16_t)(uint8_t)config->sample_rate <<
                       MAX30102_SPO2_SAMPLE_RATE_SHIFT) &
                      (uint16_t)MAX30102_SPO2_SAMPLE_RATE_MASK) |
                     ((uint8_t)config->pulse_width &
                      MAX30102_SPO2_PULSE_WIDTH_MASK));
}

static void prv_build_slot_registers(const max30102_slot_t slot[MAX30102_MAX_CHANNELS],
                                     uint8_t *control1,
                                     uint8_t *control2)
{
    *control1 = (uint8_t)(((uint8_t)slot[0] & MAX30102_SLOT_FIELD_MASK) |
                          (((uint16_t)(uint8_t)slot[1] <<
                            MAX30102_SLOT_UPPER_SHIFT) &
                           (uint16_t)MAX30102_SLOT_UPPER_MASK));
    *control2 = (uint8_t)(((uint8_t)slot[2] & MAX30102_SLOT_FIELD_MASK) |
                          (((uint16_t)(uint8_t)slot[3] <<
                            MAX30102_SLOT_UPPER_SHIFT) &
                           (uint16_t)MAX30102_SLOT_UPPER_MASK));
}

static void prv_interrupt_mask_to_registers(uint16_t interrupt_mask,
                                            uint8_t *enable1,
                                            uint8_t *enable2)
{
    uint8_t value1 = 0u;
    uint8_t value2 = 0u;

    if ((interrupt_mask & (uint16_t)MAX30102_INTERRUPT_A_FULL) != 0u)
    {
        value1 |= MAX30102_INT1_A_FULL_MASK;
    }
    if ((interrupt_mask & (uint16_t)MAX30102_INTERRUPT_PPG_RDY) != 0u)
    {
        value1 |= MAX30102_INT1_PPG_RDY_MASK;
    }
    if ((interrupt_mask & (uint16_t)MAX30102_INTERRUPT_ALC_OVF) != 0u)
    {
        value1 |= MAX30102_INT1_ALC_OVF_MASK;
    }
    if ((interrupt_mask & (uint16_t)MAX30102_INTERRUPT_DIE_TEMP_RDY) != 0u)
    {
        value2 |= MAX30102_INT2_DIE_TEMP_RDY_MASK;
    }
    *enable1 = value1;
    *enable2 = value2;
}

static uint16_t prv_registers_to_interrupt_status(uint8_t status1,
                                                  uint8_t status2)
{
    uint16_t result = (uint16_t)MAX30102_INTERRUPT_NONE;

    if ((status1 & MAX30102_INT1_A_FULL_MASK) != 0u)
    {
        result |= (uint16_t)MAX30102_INTERRUPT_A_FULL;
    }
    if ((status1 & MAX30102_INT1_PPG_RDY_MASK) != 0u)
    {
        result |= (uint16_t)MAX30102_INTERRUPT_PPG_RDY;
    }
    if ((status1 & MAX30102_INT1_ALC_OVF_MASK) != 0u)
    {
        result |= (uint16_t)MAX30102_INTERRUPT_ALC_OVF;
    }
    if ((status1 & MAX30102_INT1_PWR_RDY_MASK) != 0u)
    {
        result |= (uint16_t)MAX30102_INTERRUPT_PWR_RDY;
    }
    if ((status2 & MAX30102_INT2_DIE_TEMP_RDY_MASK) != 0u)
    {
        result |= (uint16_t)MAX30102_INTERRUPT_DIE_TEMP_RDY;
    }
    return result;
}

static max30102_status_t prv_write_interrupt_mask(max30102_t *dev,
                                                  uint16_t interrupt_mask)
{
    uint8_t registers[MAX30102_INTERRUPT_REGISTER_COUNT];

    prv_interrupt_mask_to_registers(interrupt_mask,
                                    &registers[0],
                                    &registers[1]);
    registers[0] &= MAX30102_INT1_ENABLE_MASK;
    registers[1] &= MAX30102_INT2_ENABLE_MASK;
    return prv_write_multiple(dev,
                              MAX30102_REG_INT_ENABLE1,
                              registers,
                              MAX30102_INTERRUPT_REGISTER_COUNT);
}

static max30102_status_t prv_set_shutdown_state(max30102_t *dev,
                                                bool shutdown,
                                                max30102_mode_t mode)
{
    uint8_t value = (uint8_t)mode & MAX30102_MODE_FIELD_MASK;

    if (shutdown)
    {
        value |= MAX30102_MODE_SHDN_MASK;
    }
    return prv_write_register(dev, MAX30102_REG_MODE_CONFIG, value);
}

static void prv_try_shutdown(max30102_t *dev, max30102_mode_t mode)
{
    (void)prv_set_shutdown_state(dev, true, mode);
}

static max30102_status_t prv_wait_for_reset_clear(max30102_t *dev)
{
    uint32_t start_tick = dev->io.get_tick_ms();
    uint32_t poll_count = 0UL;
    uint8_t mode_config;
    max30102_status_t status;

    for (;;)
    {
        status = prv_read_register(dev, MAX30102_REG_MODE_CONFIG, &mode_config);
        if (status != MAX30102_OK)
        {
            return status;
        }
        if ((mode_config & MAX30102_MODE_RESET_MASK) == 0u)
        {
            return MAX30102_OK;
        }
        if (((uint32_t)(dev->io.get_tick_ms() - start_tick) >=
             (uint32_t)prv_get_timeout_ms(dev)) ||
            (poll_count >= (uint32_t)prv_get_timeout_ms(dev)))
        {
            return MAX30102_TIMEOUT;
        }
        dev->io.delay_ms(MAX30102_POLL_INTERVAL_MS);
        ++poll_count;
    }
}

static max30102_status_t prv_wait_for_temperature_ready(max30102_t *dev)
{
    uint32_t start_tick = dev->io.get_tick_ms();
    uint32_t poll_count = 0UL;
    uint8_t temperature_config;
    max30102_status_t status;

    for (;;)
    {
        status = prv_read_register(dev,
                                   MAX30102_REG_TEMP_CONFIG,
                                   &temperature_config);
        if (status != MAX30102_OK)
        {
            return status;
        }
        if ((temperature_config & MAX30102_TEMP_ENABLE_MASK) == 0u)
        {
            return MAX30102_OK;
        }
        if (((uint32_t)(dev->io.get_tick_ms() - start_tick) >=
             (uint32_t)prv_get_timeout_ms(dev)) ||
            (poll_count >= (uint32_t)prv_get_timeout_ms(dev)))
        {
            return MAX30102_TIMEOUT;
        }
        dev->io.delay_ms(MAX30102_POLL_INTERVAL_MS);
        ++poll_count;
    }
}

static max30102_status_t prv_soft_reset_internal(max30102_t *dev)
{
    max30102_status_t status;

    /* Invalidate before issuing RESET: an error response does not prove that
     * hardware rejected the byte. */
    prv_invalidate_after_power_loss(dev);
    status = prv_write_register(dev,
                                MAX30102_REG_MODE_CONFIG,
                                MAX30102_MODE_RESET_MASK);
    if (status != MAX30102_OK)
    {
        return status;
    }
    return prv_wait_for_reset_clear(dev);
}

static max30102_status_t prv_clear_fifo_internal(max30102_t *dev)
{
    const uint8_t clear_values[MAX30102_FIFO_POINTER_REGISTER_COUNT] = {
        0u, 0u, 0u
    };
    max30102_status_t status;

    prv_invalidate_fifo(dev);
    status = prv_write_multiple(dev,
                                MAX30102_REG_FIFO_WR_PTR,
                                clear_values,
                                MAX30102_FIFO_POINTER_REGISTER_COUNT);
    if (status == MAX30102_OK)
    {
        prv_mark_fifo_empty(dev);
    }
    return status;
}

static max30102_status_t prv_clear_interrupt_status(max30102_t *dev)
{
    uint8_t ignored[MAX30102_INTERRUPT_REGISTER_COUNT];

    return prv_read_multiple(dev,
                             MAX30102_REG_INT_STATUS1,
                             ignored,
                             MAX30102_INTERRUPT_REGISTER_COUNT);
}

static max30102_status_t prv_apply_configuration_internal(max30102_t *dev,
                                                          const max30102_config_t *config)
{
    uint8_t led_values[MAX30102_LED_REGISTER_COUNT];
    uint8_t slot_values[MAX30102_SLOT_REGISTER_COUNT];
    uint8_t fifo_value;
    uint8_t spo2_value;
    max30102_status_t status;

    prv_invalidate_configuration(dev);
    dev->temperature_conversion_active = false;

    status = prv_set_shutdown_state(dev, true, config->mode);
    if (status != MAX30102_OK)
    {
        prv_try_shutdown(dev, config->mode);
        return status;
    }

    status = prv_clear_fifo_internal(dev);
    if (status != MAX30102_OK)
    {
        goto apply_failed;
    }

    fifo_value = prv_build_fifo_config(config);
    status = prv_write_register(dev, MAX30102_REG_FIFO_CONFIG, fifo_value);
    if (status != MAX30102_OK)
    {
        goto apply_failed;
    }

    spo2_value = prv_build_spo2_config(config);
    status = prv_write_register(dev, MAX30102_REG_SPO2_CONFIG, spo2_value);
    if (status != MAX30102_OK)
    {
        goto apply_failed;
    }

    led_values[0] = config->led1_current;
    led_values[1] = config->led2_current;
    status = prv_write_multiple(dev,
                                MAX30102_REG_LED1_PA,
                                led_values,
                                MAX30102_LED_REGISTER_COUNT);
    if (status != MAX30102_OK)
    {
        goto apply_failed;
    }

    prv_build_slot_registers(config->slot, &slot_values[0], &slot_values[1]);
    status = prv_write_multiple(dev,
                                MAX30102_REG_MULTI_LED_CTRL1,
                                slot_values,
                                MAX30102_SLOT_REGISTER_COUNT);
    if (status != MAX30102_OK)
    {
        goto apply_failed;
    }

    status = prv_write_interrupt_mask(dev, config->interrupt_mask);
    if (status != MAX30102_OK)
    {
        goto apply_failed;
    }

    /* Keep shutdown asserted while selecting the final mode. */
    status = prv_set_shutdown_state(dev, true, config->mode);
    if (status != MAX30102_OK)
    {
        goto apply_failed;
    }

    /* Second clear guarantees that no stale or partially formatted sample
     * survives any register programming sequence. */
    status = prv_clear_fifo_internal(dev);
    if (status != MAX30102_OK)
    {
        goto apply_failed;
    }

    status = prv_clear_interrupt_status(dev);
    if (status != MAX30102_OK)
    {
        goto apply_failed;
    }

    status = prv_set_shutdown_state(dev, false, config->mode);
    if (status != MAX30102_OK)
    {
        goto apply_failed;
    }

    dev->config = *config;
    dev->configuration_valid = true;
    prv_mark_fifo_empty(dev);
    return MAX30102_OK;

apply_failed:
    prv_invalidate_configuration(dev);
    dev->temperature_conversion_active = false;
    prv_try_shutdown(dev, config->mode);
    return status;
}

static max30102_status_t prv_read_fifo_pointers(max30102_t *dev,
                                                uint8_t *write_pointer,
                                                uint8_t *read_pointer,
                                                uint8_t *overflow_counter)
{
    uint8_t values[MAX30102_FIFO_POINTER_REGISTER_COUNT];
    max30102_status_t status;

    if ((write_pointer == NULL) ||
        (read_pointer == NULL) ||
        (overflow_counter == NULL))
    {
        return MAX30102_NULL_POINTER;
    }

    status = prv_read_multiple(dev,
                               MAX30102_REG_FIFO_WR_PTR,
                               values,
                               MAX30102_FIFO_POINTER_REGISTER_COUNT);
    if (status != MAX30102_OK)
    {
        return status;
    }
    *write_pointer = (uint8_t)(values[0] & MAX30102_FIFO_POINTER_MASK);
    *overflow_counter = (uint8_t)(values[1] & MAX30102_FIFO_POINTER_MASK);
    *read_pointer = (uint8_t)(values[2] & MAX30102_FIFO_POINTER_MASK);
    return MAX30102_OK;
}

static uint8_t prv_fifo_modular_difference(uint8_t write_pointer,
                                           uint8_t read_pointer)
{
    uint16_t difference = (uint16_t)(
        (uint16_t)write_pointer +
        (uint16_t)MAX30102_FIFO_DEPTH -
        (uint16_t)read_pointer);

    return (uint8_t)(difference & (uint16_t)MAX30102_FIFO_POINTER_MASK);
}

static max30102_status_t prv_get_fifo_info_internal(max30102_t *dev,
                                                    max30102_fifo_info_t *info)
{
    uint8_t available;
    max30102_status_t status;

    info->write_pointer = 0u;
    info->read_pointer = 0u;
    info->overflow_counter = 0u;
    info->available_samples = 0u;
    info->overflow_detected = false;
    info->occupancy_ambiguous = false;

    status = prv_read_fifo_pointers(dev,
                                    &info->write_pointer,
                                    &info->read_pointer,
                                    &info->overflow_counter);
    if (status != MAX30102_OK)
    {
        return status;
    }

    info->overflow_detected = info->overflow_counter != 0u;
    if (info->overflow_detected)
    {
        prv_invalidate_fifo(dev);
        return MAX30102_FIFO_OVERFLOW;
    }
    if (!dev->fifo_synchronized)
    {
        info->occupancy_ambiguous = true;
        return MAX30102_FIFO_UNSYNCHRONIZED;
    }

    available = prv_fifo_modular_difference(info->write_pointer,
                                            info->read_pointer);
    if (available != 0u)
    {
        info->available_samples = available;
        dev->fifo_empty_known = false;
        return MAX30102_OK;
    }

    if ((!dev->fifo_empty_known) ||
        (!prv_fifo_cannot_receive_count(dev,
                                        MAX30102_FIFO_DEPTH,
                                        dev->fifo_empty_reference_tick_ms)))
    {
        info->occupancy_ambiguous = true;
        prv_invalidate_fifo(dev);
        return MAX30102_FIFO_UNSYNCHRONIZED;
    }
    return MAX30102_OK;
}

static max30102_status_t prv_refresh_fifo_after_read(max30102_t *dev,
                                                     uint8_t base_remaining,
                                                     uint32_t burst_start_tick)
{
    uint8_t write_pointer;
    uint8_t read_pointer;
    uint8_t overflow_counter;
    uint8_t available;
    max30102_status_t status;

    status = prv_read_fifo_pointers(dev,
                                    &write_pointer,
                                    &read_pointer,
                                    &overflow_counter);
    if ((status != MAX30102_OK) || (overflow_counter != 0u))
    {
        prv_invalidate_fifo(dev);
        return (status != MAX30102_OK)
                   ? status
                   : MAX30102_FIFO_OVERFLOW;
    }

    available = prv_fifo_modular_difference(write_pointer, read_pointer);
    if (available != 0u)
    {
        dev->fifo_synchronized = true;
        dev->fifo_empty_known = false;
        return MAX30102_OK;
    }

    if ((base_remaining == 0u) &&
        prv_fifo_cannot_receive_count(dev,
                                      MAX30102_FIFO_DEPTH,
                                      burst_start_tick))
    {
        prv_mark_fifo_empty(dev);
        return MAX30102_OK;
    }

    /* Equal pointers with remaining data, or enough elapsed time for 32 new
     * samples, cannot be classified safely from an instantaneous snapshot. */
    prv_invalidate_fifo(dev);
    return MAX30102_FIFO_UNSYNCHRONIZED;
}

static uint8_t prv_get_active_channel_count(const max30102_t *dev)
{
    uint8_t count = 0u;
    uint8_t index;

    if (dev->config.mode == MAX30102_MODE_HEART_RATE)
    {
        return 1u;
    }
    if (dev->config.mode == MAX30102_MODE_SPO2)
    {
        return 2u;
    }
    if (dev->config.mode == MAX30102_MODE_MULTI_LED)
    {
        for (index = 0u; index < MAX30102_MAX_CHANNELS; ++index)
        {
            if (dev->config.slot[index] == MAX30102_SLOT_NONE)
            {
                break;
            }
            ++count;
        }
    }
    return count;
}

static uint8_t prv_get_bytes_per_sample(const max30102_t *dev)
{
    return (uint8_t)(prv_get_active_channel_count(dev) *
                     MAX30102_BYTES_PER_CHANNEL);
}

static uint32_t prv_bytes_to_18bit(const uint8_t *bytes)
{
    uint32_t raw = ((uint32_t)bytes[0] << 16) |
                   ((uint32_t)bytes[1] << 8) |
                   (uint32_t)bytes[2];

    return raw & MAX30102_RAW_ADC_MASK;
}

static float prv_convert_temperature(uint8_t integer_byte,
                                     uint8_t fraction_byte)
{
    int16_t signed_integer;
    uint8_t fraction = (uint8_t)(fraction_byte &
                                 MAX30102_TEMP_FRACTION_MASK);

    if ((integer_byte & MAX30102_TEMP_SIGN_BIT_MASK) != 0u)
    {
        signed_integer = (int16_t)integer_byte -
                         (int16_t)MAX30102_TEMP_BYTE_MODULUS;
    }
    else
    {
        signed_integer = (int16_t)integer_byte;
    }

    return (float)signed_integer +
           ((float)fraction * MAX30102_TEMP_FRACTION_SCALE_C);
}

static bool prv_transfer_range_is_valid(uint8_t reg,
                                        uint16_t length,
                                        bool fifo_read)
{
    uint16_t remaining_registers;

    if (length == 0u)
    {
        return false;
    }
    if (fifo_read && (reg == MAX30102_REG_FIFO_DATA))
    {
        return true;
    }
    remaining_registers = (uint16_t)(MAX30102_REGISTER_ADDRESS_SPACE -
                                     (uint16_t)reg);
    return length <= remaining_registers;
}

static bool prv_range_touches(uint8_t reg,
                              uint16_t length,
                              uint8_t target)
{
    uint16_t start = (uint16_t)reg;
    uint16_t end = start + length;
    uint16_t address = (uint16_t)target;

    return (length != 0u) && (address >= start) && (address < end);
}

static bool prv_range_touches_configuration(uint8_t reg, uint16_t length)
{
    return prv_range_touches(reg, length, MAX30102_REG_INT_ENABLE1) ||
           prv_range_touches(reg, length, MAX30102_REG_INT_ENABLE2) ||
           prv_range_touches(reg, length, MAX30102_REG_FIFO_CONFIG) ||
           prv_range_touches(reg, length, MAX30102_REG_MODE_CONFIG) ||
           prv_range_touches(reg, length, MAX30102_REG_SPO2_CONFIG) ||
           prv_range_touches(reg, length, MAX30102_REG_LED1_PA) ||
           prv_range_touches(reg, length, MAX30102_REG_LED2_PA) ||
           prv_range_touches(reg, length, MAX30102_REG_MULTI_LED_CTRL1) ||
           prv_range_touches(reg, length, MAX30102_REG_MULTI_LED_CTRL2);
}

static void prv_invalidate_for_raw_write(max30102_t *dev,
                                         uint8_t reg,
                                         uint16_t length)
{
    if (prv_range_touches_configuration(reg, length))
    {
        prv_invalidate_configuration(dev);
    }
    if (prv_range_touches(reg, length, MAX30102_REG_FIFO_WR_PTR) ||
        prv_range_touches(reg, length, MAX30102_REG_OVF_COUNTER) ||
        prv_range_touches(reg, length, MAX30102_REG_FIFO_RD_PTR) ||
        prv_range_touches(reg, length, MAX30102_REG_FIFO_DATA))
    {
        prv_invalidate_fifo(dev);
    }
    if (prv_range_touches(reg, length, MAX30102_REG_MODE_CONFIG) ||
        prv_range_touches(reg, length, MAX30102_REG_TEMP_CONFIG))
    {
        dev->temperature_conversion_active = false;
    }
}

static void prv_process_raw_read_side_effects(max30102_t *dev,
                                              uint8_t reg,
                                              uint8_t *buffer,
                                              uint16_t length)
{
    uint16_t status1_index;

    if (prv_range_touches(reg, length, MAX30102_REG_FIFO_DATA))
    {
        prv_invalidate_fifo(dev);
    }
    if (prv_range_touches(reg, length, MAX30102_REG_TEMP_FRACTION))
    {
        dev->temperature_conversion_active = false;
    }
    if (prv_range_touches(reg, length, MAX30102_REG_INT_STATUS1))
    {
        status1_index = (uint16_t)MAX30102_REG_INT_STATUS1 - (uint16_t)reg;
        if ((buffer[status1_index] & MAX30102_INT1_PWR_RDY_MASK) != 0u)
        {
            prv_invalidate_after_power_loss(dev);
        }
    }
}

max30102_status_t MAX30102_Init(max30102_t *dev,
                                const max30102_io_t *io,
                                const max30102_config_t *config)
{
    uint8_t part_id;
    uint8_t revision_id;
    max30102_status_t status;

    if (dev == NULL)
    {
        return MAX30102_NULL_POINTER;
    }

    dev->io_ready = false;
    dev->device_identified = false;
    dev->initialized = false;
    dev->configuration_valid = false;
    dev->fifo_synchronized = false;
    dev->fifo_empty_known = false;
    dev->temperature_conversion_active = false;
    dev->part_id = 0u;
    dev->revision_id = 0u;
    dev->fifo_empty_reference_tick_ms = 0UL;

    if ((io == NULL) || (config == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    if (!prv_io_is_valid(io))
    {
        return MAX30102_NULL_POINTER;
    }

    dev->io = *io;
    dev->config = *config;
    dev->io_ready = true;

    status = prv_validate_config(config);
    if (status != MAX30102_OK)
    {
        return status;
    }

    status = prv_read_register(dev, MAX30102_REG_PART_ID, &part_id);
    if (status != MAX30102_OK)
    {
        return status;
    }
    dev->part_id = part_id;
    dev->device_identified = part_id == MAX30102_EXPECTED_PART_ID;
    if (!dev->device_identified)
    {
        return MAX30102_DEVICE_NOT_FOUND;
    }

    status = prv_read_register(dev, MAX30102_REG_REVISION_ID, &revision_id);
    if (status != MAX30102_OK)
    {
        return status;
    }
    dev->revision_id = revision_id;

    status = prv_soft_reset_internal(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_clear_fifo_internal(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_apply_configuration_internal(dev, config);
    if (status != MAX30102_OK)
    {
        return status;
    }

    dev->initialized = true;
    return MAX30102_OK;
}

max30102_status_t MAX30102_ApplyConfiguration(max30102_t *dev,
                                              const max30102_config_t *config)
{
    max30102_config_t candidate;
    uint16_t previous_timeout;
    max30102_status_t status;

    if ((dev == NULL) || (config == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    status = prv_require_initialized(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    candidate = *config;
    status = prv_validate_config(&candidate);
    if (status != MAX30102_OK)
    {
        return status;
    }

    previous_timeout = dev->config.timeout_ms;
    dev->config.timeout_ms = candidate.timeout_ms;
    status = prv_apply_configuration_internal(dev, &candidate);
    if (status != MAX30102_OK)
    {
        dev->config.timeout_ms = previous_timeout;
    }
    return status;
}

max30102_status_t MAX30102_VerifyCommunication(max30102_t *dev)
{
    uint8_t part_id;
    max30102_status_t status = prv_require_io(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_read_register(dev, MAX30102_REG_PART_ID, &part_id);
    if (status != MAX30102_OK)
    {
        return status;
    }
    dev->part_id = part_id;
    dev->device_identified = part_id == MAX30102_EXPECTED_PART_ID;
    return dev->device_identified ? MAX30102_OK : MAX30102_DEVICE_NOT_FOUND;
}

max30102_status_t MAX30102_GetPartID(max30102_t *dev, uint8_t *part_id)
{
    max30102_status_t status;

    if ((dev == NULL) || (part_id == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    status = prv_require_io(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_read_register(dev, MAX30102_REG_PART_ID, part_id);
    if (status == MAX30102_OK)
    {
        dev->part_id = *part_id;
        dev->device_identified = *part_id == MAX30102_EXPECTED_PART_ID;
    }
    return status;
}

max30102_status_t MAX30102_GetRevisionID(max30102_t *dev,
                                         uint8_t *revision_id)
{
    max30102_status_t status;

    if ((dev == NULL) || (revision_id == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    status = prv_require_io(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_read_register(dev, MAX30102_REG_REVISION_ID, revision_id);
    if (status == MAX30102_OK)
    {
        dev->revision_id = *revision_id;
    }
    return status;
}

max30102_status_t MAX30102_GetDeviceInfo(max30102_t *dev,
                                         max30102_device_info_t *info)
{
    max30102_status_t status;

    if ((dev == NULL) || (info == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    status = prv_require_io(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    info->part_id = dev->part_id;
    info->revision_id = dev->revision_id;
    info->i2c_address_7bit = MAX30102_I2C_ADDRESS_7BIT;
    info->expected_part_detected = dev->device_identified;
    return MAX30102_OK;
}

max30102_status_t MAX30102_SoftReset(max30102_t *dev)
{
    max30102_status_t status = prv_require_initialized(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    return prv_soft_reset_internal(dev);
}

max30102_status_t MAX30102_Reset(max30102_t *dev)
{
    return MAX30102_SoftReset(dev);
}

max30102_status_t MAX30102_Shutdown(max30102_t *dev)
{
    max30102_mode_t mode;
    max30102_status_t status = prv_require_initialized(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    mode = dev->configuration_valid ? dev->config.mode : MAX30102_MODE_HEART_RATE;
    /* The write may reach hardware even when the callback reports failure. */
    dev->temperature_conversion_active = false;
    status = prv_set_shutdown_state(dev, true, mode);
    return status;
}

max30102_status_t MAX30102_Wakeup(max30102_t *dev)
{
    max30102_status_t status = prv_require_valid_configuration(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    return prv_set_shutdown_state(dev, false, dev->config.mode);
}

max30102_status_t MAX30102_SetMode(max30102_t *dev, max30102_mode_t mode)
{
    max30102_config_t candidate;
    max30102_status_t status = prv_require_valid_configuration(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_validate_mode(mode);
    if (status != MAX30102_OK)
    {
        return status;
    }
    if (mode == dev->config.mode)
    {
        return MAX30102_OK;
    }
    candidate = dev->config;
    candidate.mode = mode;
    return MAX30102_ApplyConfiguration(dev, &candidate);
}

max30102_status_t MAX30102_SetADCRange(max30102_t *dev,
                                       max30102_adc_range_t range)
{
    max30102_config_t candidate;
    max30102_status_t status = prv_require_valid_configuration(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_validate_adc_range(range);
    if (status != MAX30102_OK)
    {
        return status;
    }
    if (range == dev->config.adc_range)
    {
        return MAX30102_OK;
    }
    candidate = dev->config;
    candidate.adc_range = range;
    return MAX30102_ApplyConfiguration(dev, &candidate);
}

max30102_status_t MAX30102_SetSampleRate(max30102_t *dev,
                                         max30102_sample_rate_t rate)
{
    max30102_config_t candidate;
    max30102_status_t status = prv_require_valid_configuration(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_validate_sample_rate(rate);
    if (status != MAX30102_OK)
    {
        return status;
    }
    if (rate == dev->config.sample_rate)
    {
        return MAX30102_OK;
    }
    candidate = dev->config;
    candidate.sample_rate = rate;
    return MAX30102_ApplyConfiguration(dev, &candidate);
}

max30102_status_t MAX30102_SetPulseWidth(max30102_t *dev,
                                         max30102_pulse_width_t width)
{
    max30102_config_t candidate;
    max30102_status_t status = prv_require_valid_configuration(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_validate_pulse_width(width);
    if (status != MAX30102_OK)
    {
        return status;
    }
    if (width == dev->config.pulse_width)
    {
        return MAX30102_OK;
    }
    candidate = dev->config;
    candidate.pulse_width = width;
    return MAX30102_ApplyConfiguration(dev, &candidate);
}

max30102_status_t MAX30102_SetLED1Current(max30102_t *dev,
                                          max30102_led_current_code_t current_code)
{
    max30102_config_t candidate;
    max30102_status_t status = prv_require_valid_configuration(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    if (current_code == dev->config.led1_current)
    {
        return MAX30102_OK;
    }
    candidate = dev->config;
    candidate.led1_current = current_code;
    return MAX30102_ApplyConfiguration(dev, &candidate);
}

max30102_status_t MAX30102_SetLED2Current(max30102_t *dev,
                                          max30102_led_current_code_t current_code)
{
    max30102_config_t candidate;
    max30102_status_t status = prv_require_valid_configuration(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    if (current_code == dev->config.led2_current)
    {
        return MAX30102_OK;
    }
    candidate = dev->config;
    candidate.led2_current = current_code;
    return MAX30102_ApplyConfiguration(dev, &candidate);
}

max30102_status_t MAX30102_SetLEDs(max30102_t *dev,
                                   max30102_led_current_code_t led1_current_code,
                                   max30102_led_current_code_t led2_current_code)
{
    max30102_config_t candidate;
    max30102_status_t status = prv_require_valid_configuration(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    if ((led1_current_code == dev->config.led1_current) &&
        (led2_current_code == dev->config.led2_current))
    {
        return MAX30102_OK;
    }
    candidate = dev->config;
    candidate.led1_current = led1_current_code;
    candidate.led2_current = led2_current_code;
    return MAX30102_ApplyConfiguration(dev, &candidate);
}

max30102_status_t MAX30102_SetSampleAverage(max30102_t *dev,
                                            max30102_sample_average_t average)
{
    max30102_config_t candidate;
    max30102_status_t status = prv_require_valid_configuration(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_validate_sample_average(average);
    if (status != MAX30102_OK)
    {
        return status;
    }
    if (average == dev->config.sample_average)
    {
        return MAX30102_OK;
    }
    candidate = dev->config;
    candidate.sample_average = average;
    return MAX30102_ApplyConfiguration(dev, &candidate);
}

max30102_status_t MAX30102_ConfigureFIFO(max30102_t *dev,
                                         max30102_sample_average_t average,
                                         bool rollover_enabled,
                                         uint8_t almost_full_value)
{
    max30102_fifo_config_t fifo;
    max30102_config_t candidate;
    max30102_status_t status = prv_require_valid_configuration(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    fifo.sample_average = average;
    fifo.rollover_enabled = rollover_enabled;
    fifo.almost_full_value = almost_full_value;
    status = prv_validate_fifo_config(&fifo);
    if (status != MAX30102_OK)
    {
        return status;
    }
    if ((average == dev->config.sample_average) &&
        (rollover_enabled == dev->config.fifo_rollover_enabled) &&
        (almost_full_value == dev->config.fifo_almost_full))
    {
        return MAX30102_OK;
    }
    candidate = dev->config;
    candidate.sample_average = average;
    candidate.fifo_rollover_enabled = rollover_enabled;
    candidate.fifo_almost_full = almost_full_value;
    return MAX30102_ApplyConfiguration(dev, &candidate);
}

max30102_status_t MAX30102_ConfigureSlots(max30102_t *dev,
                                          max30102_slot_t slot1,
                                          max30102_slot_t slot2,
                                          max30102_slot_t slot3,
                                          max30102_slot_t slot4)
{
    max30102_config_t candidate;
    max30102_slot_t slots[MAX30102_MAX_CHANNELS];
    max30102_status_t status = prv_require_valid_configuration(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    slots[0] = slot1;
    slots[1] = slot2;
    slots[2] = slot3;
    slots[3] = slot4;
    status = prv_validate_slots(slots,
                                dev->config.mode == MAX30102_MODE_MULTI_LED);
    if (status != MAX30102_OK)
    {
        return status;
    }
    if ((slot1 == dev->config.slot[0]) &&
        (slot2 == dev->config.slot[1]) &&
        (slot3 == dev->config.slot[2]) &&
        (slot4 == dev->config.slot[3]))
    {
        return MAX30102_OK;
    }
    candidate = dev->config;
    candidate.slot[0] = slot1;
    candidate.slot[1] = slot2;
    candidate.slot[2] = slot3;
    candidate.slot[3] = slot4;
    return MAX30102_ApplyConfiguration(dev, &candidate);
}

max30102_status_t MAX30102_ClearFIFO(max30102_t *dev)
{
    max30102_status_t status = prv_require_initialized(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_clear_fifo_internal(dev);
    if (status != MAX30102_OK)
    {
        prv_invalidate_configuration(dev);
    }
    return status;
}

max30102_status_t MAX30102_GetFIFOInfo(max30102_t *dev,
                                       max30102_fifo_info_t *info)
{
    max30102_status_t status;

    if ((dev == NULL) || (info == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    status = prv_require_valid_configuration(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    return prv_get_fifo_info_internal(dev, info);
}

max30102_status_t MAX30102_GetAvailableSamples(max30102_t *dev,
                                               uint8_t *available_samples)
{
    max30102_fifo_info_t info;
    max30102_status_t status;

    if (available_samples == NULL)
    {
        return MAX30102_NULL_POINTER;
    }
    *available_samples = 0u;
    status = MAX30102_GetFIFOInfo(dev, &info);
    if (status == MAX30102_OK)
    {
        *available_samples = info.available_samples;
    }
    return status;
}

max30102_status_t MAX30102_ReadFIFO(max30102_t *dev,
                                    max30102_sample_t *samples,
                                    uint8_t max_samples,
                                    uint8_t *samples_read)
{
    /* Stack usage intentional: worst-case FIFO burst buffer = 384 bytes.
     * Verify total XC16 stack use in the linker map, including ISR nesting. */
    uint8_t fifo_bytes[MAX30102_FIFO_MAX_BURST_BYTES];
    max30102_fifo_info_t info;
    uint8_t samples_to_read;
    uint8_t channel_count;
    uint8_t bytes_per_sample;
    uint8_t sample_index;
    uint8_t channel_index;
    uint8_t base_remaining;
    uint8_t restore_pointer;
    uint16_t byte_index;
    uint16_t transfer_length;
    uint32_t burst_start_tick;
    max30102_status_t restore_status;
    max30102_status_t status;

    if (dev == NULL)
    {
        return MAX30102_NULL_POINTER;
    }
    if ((samples == NULL) || (samples_read == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    *samples_read = 0u;
    if (max_samples == 0u)
    {
        return MAX30102_INVALID_PARAMETER;
    }
    status = prv_require_valid_configuration(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    if (!dev->fifo_synchronized)
    {
        return MAX30102_FIFO_UNSYNCHRONIZED;
    }

    status = prv_get_fifo_info_internal(dev, &info);
    if (status != MAX30102_OK)
    {
        return status;
    }
    if (info.available_samples == 0u)
    {
        return MAX30102_FIFO_EMPTY;
    }

    channel_count = prv_get_active_channel_count(dev);
    bytes_per_sample = prv_get_bytes_per_sample(dev);
    if ((channel_count == 0u) ||
        (channel_count > MAX30102_MAX_CHANNELS) ||
        (bytes_per_sample == 0u))
    {
        prv_invalidate_configuration(dev);
        return MAX30102_ERROR;
    }

    samples_to_read = (info.available_samples < max_samples)
                          ? info.available_samples
                          : max_samples;
    transfer_length = (uint16_t)samples_to_read *
                      (uint16_t)bytes_per_sample;
    restore_pointer = info.read_pointer;
    burst_start_tick = dev->io.get_tick_ms();

    status = prv_read_multiple(dev,
                               MAX30102_REG_FIFO_DATA,
                               fifo_bytes,
                               transfer_length);
    if (status != MAX30102_OK)
    {
        /* No partial sample is exposed. Restore the sample-level read pointer
         * exactly as recommended by the datasheet. */
        restore_status = prv_write_register(dev,
                                            MAX30102_REG_FIFO_RD_PTR,
                                            (uint8_t)(restore_pointer &
                                                      MAX30102_FIFO_POINTER_MASK));
        if (restore_status != MAX30102_OK)
        {
            prv_invalidate_fifo(dev);
        }
        return MAX30102_I2C_ERROR;
    }

    byte_index = 0u;
    for (sample_index = 0u; sample_index < samples_to_read; ++sample_index)
    {
        samples[sample_index].channel_count = channel_count;
        for (channel_index = 0u;
             channel_index < MAX30102_MAX_CHANNELS;
             ++channel_index)
        {
            samples[sample_index].channel[channel_index] = 0UL;
        }
        for (channel_index = 0u;
             channel_index < channel_count;
             ++channel_index)
        {
            samples[sample_index].channel[channel_index] =
                prv_bytes_to_18bit(&fifo_bytes[byte_index]);
            byte_index = (uint16_t)(byte_index +
                                    MAX30102_BYTES_PER_CHANNEL);
        }
    }

    base_remaining = (uint8_t)(info.available_samples - samples_to_read);
    status = prv_refresh_fifo_after_read(dev,
                                         base_remaining,
                                         burst_start_tick);
    if (status != MAX30102_OK)
    {
        /* The burst itself completed, but continuity after it cannot be
         * guaranteed. Do not publish the batch as a reliable acquisition. */
        *samples_read = 0u;
        return status;
    }
    *samples_read = samples_to_read;
    return MAX30102_OK;
}

max30102_status_t MAX30102_ConfigureInterrupts(max30102_t *dev,
                                               uint16_t interrupt_mask)
{
    max30102_status_t status = prv_require_valid_configuration(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_validate_interrupt_mask(interrupt_mask);
    if (status != MAX30102_OK)
    {
        return status;
    }

    dev->configuration_valid = false;
    status = prv_write_interrupt_mask(dev, interrupt_mask);
    if (status != MAX30102_OK)
    {
        prv_invalidate_configuration(dev);
        prv_try_shutdown(dev, dev->config.mode);
        return status;
    }
    dev->config.interrupt_mask = interrupt_mask;
    dev->configuration_valid = true;
    return MAX30102_OK;
}

max30102_status_t MAX30102_EnableInterrupts(max30102_t *dev,
                                            uint16_t interrupt_mask)
{
    max30102_status_t status = prv_require_valid_configuration(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_validate_interrupt_mask(interrupt_mask);
    if (status != MAX30102_OK)
    {
        return status;
    }
    return MAX30102_ConfigureInterrupts(dev,
                                        (uint16_t)(dev->config.interrupt_mask |
                                                   interrupt_mask));
}

max30102_status_t MAX30102_DisableInterrupts(max30102_t *dev,
                                             uint16_t interrupt_mask)
{
    max30102_status_t status = prv_require_valid_configuration(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_validate_interrupt_mask(interrupt_mask);
    if (status != MAX30102_OK)
    {
        return status;
    }
    return MAX30102_ConfigureInterrupts(dev,
                                        (uint16_t)(dev->config.interrupt_mask &
                                                   (uint16_t)(~interrupt_mask)));
}

max30102_status_t MAX30102_GetInterruptStatus(max30102_t *dev,
                                              uint16_t *interrupt_status)
{
    uint8_t registers[MAX30102_INTERRUPT_REGISTER_COUNT];
    max30102_status_t status;

    if ((dev == NULL) || (interrupt_status == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    status = prv_require_initialized(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    *interrupt_status = (uint16_t)MAX30102_INTERRUPT_NONE;

    status = prv_read_multiple(dev,
                               MAX30102_REG_INT_STATUS1,
                               registers,
                               MAX30102_INTERRUPT_REGISTER_COUNT);
    if (status != MAX30102_OK)
    {
        return status;
    }
    *interrupt_status = prv_registers_to_interrupt_status(registers[0],
                                                          registers[1]);
    if ((*interrupt_status & (uint16_t)MAX30102_INTERRUPT_PWR_RDY) != 0u)
    {
        prv_invalidate_after_power_loss(dev);
    }
    return MAX30102_OK;
}

max30102_status_t MAX30102_StartTemperatureConversion(max30102_t *dev)
{
    max30102_status_t status = prv_require_initialized(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    dev->temperature_conversion_active = false;
    status = prv_write_register(dev,
                                MAX30102_REG_TEMP_CONFIG,
                                MAX30102_TEMP_ENABLE_MASK);
    if (status == MAX30102_OK)
    {
        dev->temperature_conversion_active = true;
    }
    return status;
}

max30102_status_t MAX30102_IsTemperatureReady(max30102_t *dev, bool *ready)
{
    uint8_t temperature_config;
    max30102_status_t status;

    if ((dev == NULL) || (ready == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    status = prv_require_initialized(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    *ready = false;
    if (!dev->temperature_conversion_active)
    {
        return MAX30102_DATA_NOT_READY;
    }

    status = prv_read_register(dev,
                               MAX30102_REG_TEMP_CONFIG,
                               &temperature_config);
    if (status != MAX30102_OK)
    {
        return status;
    }
    *ready = (temperature_config & MAX30102_TEMP_ENABLE_MASK) == 0u;
    return MAX30102_OK;
}

max30102_status_t MAX30102_ReadTemperature(max30102_t *dev,
                                           float *temperature_celsius)
{
    uint8_t temperature_bytes[MAX30102_TEMPERATURE_REGISTER_COUNT];
    max30102_status_t status;

    if ((dev == NULL) || (temperature_celsius == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    status = prv_require_initialized(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    if (!dev->temperature_conversion_active)
    {
        status = MAX30102_StartTemperatureConversion(dev);
        if (status != MAX30102_OK)
        {
            return status;
        }
    }

    status = prv_wait_for_temperature_ready(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    status = prv_read_multiple(dev,
                               MAX30102_REG_TEMP_INTEGER,
                               temperature_bytes,
                               MAX30102_TEMPERATURE_REGISTER_COUNT);
    if (status != MAX30102_OK)
    {
        return status;
    }
    *temperature_celsius = prv_convert_temperature(temperature_bytes[0],
                                                    temperature_bytes[1]);
    dev->temperature_conversion_active = false;
    return MAX30102_OK;
}

max30102_status_t MAX30102_ReadRegister(max30102_t *dev,
                                        uint8_t reg,
                                        uint8_t *value)
{
    max30102_status_t status;

    if ((dev == NULL) || (value == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    status = prv_require_io(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    if (reg == MAX30102_REG_FIFO_DATA)
    {
        prv_invalidate_fifo(dev);
    }
    status = prv_read_register(dev, reg, value);
    if (status == MAX30102_OK)
    {
        prv_process_raw_read_side_effects(dev, reg, value, 1u);
    }
    return status;
}

max30102_status_t MAX30102_WriteRegister(max30102_t *dev,
                                         uint8_t reg,
                                         uint8_t value)
{
    max30102_status_t status = prv_require_io(dev);

    if (status != MAX30102_OK)
    {
        return status;
    }
    prv_invalidate_for_raw_write(dev, reg, 1u);
    return prv_write_register(dev, reg, value);
}

max30102_status_t MAX30102_ReadRegisters(max30102_t *dev,
                                         uint8_t reg,
                                         uint8_t *buffer,
                                         uint16_t length)
{
    max30102_status_t status;

    if ((dev == NULL) || (buffer == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    status = prv_require_io(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    if (!prv_transfer_range_is_valid(reg, length, true))
    {
        return MAX30102_INVALID_PARAMETER;
    }
    if (prv_range_touches(reg, length, MAX30102_REG_FIFO_DATA))
    {
        prv_invalidate_fifo(dev);
    }
    status = prv_read_multiple(dev, reg, buffer, length);
    if (status == MAX30102_OK)
    {
        prv_process_raw_read_side_effects(dev, reg, buffer, length);
    }
    return status;
}

max30102_status_t MAX30102_WriteRegisters(max30102_t *dev,
                                          uint8_t reg,
                                          const uint8_t *buffer,
                                          uint16_t length)
{
    max30102_status_t status;

    if ((dev == NULL) || (buffer == NULL))
    {
        return MAX30102_NULL_POINTER;
    }
    status = prv_require_io(dev);
    if (status != MAX30102_OK)
    {
        return status;
    }
    if (!prv_transfer_range_is_valid(reg, length, false))
    {
        return MAX30102_INVALID_PARAMETER;
    }
    prv_invalidate_for_raw_write(dev, reg, length);
    return prv_write_multiple(dev, reg, buffer, length);
}
