/**
 * @file main.c
 * @brief Example: PIC24FJ256GB106 + MAX30102 using MPLAB X + XC16.
 *
 * Provides the four hardware callbacks required by the MAX30102 driver:
 *   - app_i2c_write
 *   - app_i2c_read
 *   - app_delay_ms
 *   - app_get_tick_ms
 */

#include <xc.h>
#include <stdint.h>
#include "max30102.h"

/* ============================================================
 * Millisecond tick (Timer1)
 * ============================================================ */
static volatile uint32_t g_tick_ms = 0;

void __attribute__((__interrupt__, no_auto_psv)) _T1Interrupt(void)
{
    IFS0bits.T1IF = 0;
    g_tick_ms++;
}

static void timer1_init_1ms(void)
{
    /* Assumes Fcy = 16 MHz. PR1 = Fcy/1000 - 1 = 15999. */
    T1CON = 0x0000;
    TMR1  = 0;
    PR1   = 15999u;
    IPC0bits.T1IP = 4;
    IFS0bits.T1IF = 0;
    IEC0bits.T1IE = 1;
    T1CON = 0x8000; /* TON = 1, prescaler 1:1 */
}

/* ============================================================
 * Delay and tick callbacks
 * ============================================================ */
static void app_delay_ms(uint16_t ms)
{
    uint32_t start = g_tick_ms;
    while ((uint32_t)(g_tick_ms - start) < (uint32_t)ms) {
        /* busy-wait */
    }
}

static uint32_t app_get_tick_ms(void)
{
    return g_tick_ms;
}

/* ============================================================
 * I2C1 (blocking) helpers
 * ============================================================ */
static void i2c1_pps_init(void)
{
    /* Placeholder: configure SDA1/SCL1 pins via PPS for YOUR board.
     * See PIC24FJ256GB106 datasheet, "Peripheral Pin Select". */
}

static void i2c1_init_100k(void)
{
    /* Fcy = 16 MHz, Fsck ~ 100 kHz: I2C1BRG = 79 */
    I2C1BRG = 79;
    I2C1CON = 0x8000; /* I2CEN = 1 */
}

static int i2c1_wait_idle(uint16_t timeout_ms)
{
    uint32_t start = g_tick_ms;
    while (I2C1STATbits.TRSTAT) {
        if ((uint32_t)(g_tick_ms - start) > timeout_ms) return -1;
    }
    return 0;
}

static int i2c1_start(uint16_t timeout_ms)
{
    uint32_t start = g_tick_ms;
    I2C1CONbits.SEN = 1;
    while (I2C1CONbits.SEN) {
        if ((uint32_t)(g_tick_ms - start) > timeout_ms) return -1;
    }
    if (I2C1STATbits.BCL || I2C1STATbits.IWCOL) return -1;
    return 0;
}

static int i2c1_restart(uint16_t timeout_ms)
{
    uint32_t start = g_tick_ms;
    I2C1CONbits.RSEN = 1;
    while (I2C1CONbits.RSEN) {
        if ((uint32_t)(g_tick_ms - start) > timeout_ms) return -1;
    }
    return 0;
}

static int i2c1_stop(uint16_t timeout_ms)
{
    uint32_t start = g_tick_ms;
    I2C1CONbits.PEN = 1;
    while (I2C1CONbits.PEN) {
        if ((uint32_t)(g_tick_ms - start) > timeout_ms) return -1;
    }
    return 0;
}

static int i2c1_write_byte(uint8_t byte, uint16_t timeout_ms, int *acked)
{
    uint32_t start = g_tick_ms;
    I2C1TRN = byte;
    while (I2C1STATbits.TRSTAT) {
        if ((uint32_t)(g_tick_ms - start) > timeout_ms) return -1;
    }
    if (I2C1STATbits.BCL) return -1;
    *acked = (I2C1STATbits.ACKSTAT == 0) ? 1 : 0;
    return 0;
}

static int i2c1_read_byte(uint8_t *byte, int send_ack, uint16_t timeout_ms)
{
    uint32_t start = g_tick_ms;
    I2C1CONbits.RCEN = 1;
    while (I2C1CONbits.RCEN) {
        if ((uint32_t)(g_tick_ms - start) > timeout_ms) return -1;
    }
    *byte = I2C1RCV;

    I2C1CONbits.ACKDT = send_ack ? 0 : 1;
    I2C1CONbits.ACKEN = 1;
    while (I2C1CONbits.ACKEN) {
        if ((uint32_t)(g_tick_ms - start) > timeout_ms) return -1;
    }
    return 0;
}

/* ============================================================
 * MAX30102 I/O callbacks
 * ============================================================ */
static max30102_status_t app_i2c_write(uint8_t dev_addr,
                                       uint8_t reg_addr,
                                       const uint8_t *data,
                                       uint16_t length,
                                       uint16_t timeout_ms)
{
    const uint8_t addr_w = (uint8_t)((dev_addr << 1) & 0xFEu);
    int acked = 0;
    uint16_t i;

    if (i2c1_start(timeout_ms) != 0) goto err;
    if (i2c1_write_byte(addr_w, timeout_ms, &acked) != 0 || !acked) goto err;
    if (i2c1_write_byte(reg_addr, timeout_ms, &acked) != 0 || !acked) goto err;
    for (i = 0; i < length; ++i) {
        if (i2c1_write_byte(data[i], timeout_ms, &acked) != 0 || !acked) goto err;
    }
    (void)i2c1_stop(timeout_ms);
    return MAX30102_OK;

err:
    (void)i2c1_stop(timeout_ms);
    return MAX30102_I2C_ERROR;
}

static max30102_status_t app_i2c_read(uint8_t dev_addr,
                                      uint8_t reg_addr,
                                      uint8_t *data,
                                      uint16_t length,
                                      uint16_t timeout_ms)
{
    const uint8_t addr_w = (uint8_t)((dev_addr << 1) & 0xFEu);
    const uint8_t addr_r = (uint8_t)((dev_addr << 1) | 0x01u);
    int acked = 0;
    uint16_t i;

    if (length == 0u) return MAX30102_INVALID_PARAMETER;

    if (i2c1_start(timeout_ms) != 0) goto err;
    if (i2c1_write_byte(addr_w, timeout_ms, &acked) != 0 || !acked) goto err;
    if (i2c1_write_byte(reg_addr, timeout_ms, &acked) != 0 || !acked) goto err;
    if (i2c1_restart(timeout_ms) != 0) goto err;
    if (i2c1_write_byte(addr_r, timeout_ms, &acked) != 0 || !acked) goto err;

    for (i = 0; i < length; ++i) {
        int send_ack = (i + 1u < length) ? 1 : 0;
        if (i2c1_read_byte(&data[i], send_ack, timeout_ms) != 0) goto err;
    }
    (void)i2c1_stop(timeout_ms);
    return MAX30102_OK;

err:
    (void)i2c1_stop(timeout_ms);
    return MAX30102_I2C_ERROR;
}

/* ============================================================
 * main
 * ============================================================ */
int main(void)
{
    i2c1_pps_init();
    timer1_init_1ms();
    i2c1_init_100k();

    app_delay_ms(10);

    max30102_t sensor;
    max30102_io_t io = {
        .write       = app_i2c_write,
        .read        = app_i2c_read,
        .delay_ms    = app_delay_ms,
        .get_tick_ms = app_get_tick_ms
    };
    max30102_config_t cfg = {
        .mode                = MAX30102_MODE_SPO2,
        .adc_range           = MAX30102_ADC_RANGE_4096_NA,
        .sample_rate         = MAX30102_SAMPLE_RATE_100_SPS,
        .pulse_width         = MAX30102_PULSE_WIDTH_411_US_18_BIT,
        .led1_current        = 0x24u,
        .led2_current        = 0x24u,
        .sample_average      = MAX30102_SAMPLE_AVERAGE_4,
        .fifo_rollover_enabled = false,
        .fifo_almost_full    = 0x0Fu,
        .slot = { MAX30102_SLOT_NONE, MAX30102_SLOT_NONE,
                  MAX30102_SLOT_NONE, MAX30102_SLOT_NONE },
        .timeout_ms          = 100u,
        .interrupt_mask      = MAX30102_INTERRUPT_PPG_RDY
    };

    if (MAX30102_Init(&sensor, &io, &cfg) != MAX30102_OK) {
        while (1) { /* Halt on init failure */ }
    }

    max30102_sample_t samples[4];

    while (1) {
        uint8_t count = 0u;
        max30102_status_t st = MAX30102_ReadFIFO(&sensor, samples, 4u, &count);

        if (st == MAX30102_OK) {
            /* Use samples[0..count-1]:
             *   channel[0] = RED
             *   channel[1] = IR
             */
        } else if (st == MAX30102_FIFO_EMPTY) {
            app_delay_ms(10u);
        } else if (st == MAX30102_FIFO_OVERFLOW ||
                   st == MAX30102_FIFO_UNSYNCHRONIZED) {
            (void)MAX30102_ClearFIFO(&sensor);
        } else {
            app_delay_ms(50u);
        }
    }

    return 0;
}
