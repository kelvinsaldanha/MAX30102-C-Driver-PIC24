markdown
# MAX30102 C Driver

A portable C driver for the **MAX30102 pulse oximeter and heart-rate sensor**,
designed with a hardware-independent I²C interface.

The driver separates sensor communication from microcontroller-specific
implementations, making it adaptable to different embedded platforms.

## Features

- Hardware-independent C implementation
- I²C communication through user-provided callbacks
- Heart Rate, SpO₂, and Multi-LED modes
- FIFO data acquisition with overflow detection
- Interrupt configuration and status handling
- Die temperature measurement
- Raw register access for diagnostics
- RED and IR raw ADC sample acquisition

**Note:** This library provides sensor configuration and raw data acquisition.
It does **not** calculate heart rate or SpO₂ values, nor does it provide
clinical measurements.

## Repository Structure

```text
MAX30102-C-Driver-PIC24/
├── include/
│   └── max30102.h
├── src/
│   └── max30102.c
├── examples/
│   └── pic24fj256gb106/
│       ├── main.c
│       └── README.md
├── README.md
├── .gitignore
└── LICENSE
Hardware Compatibility
The driver is independent of the microcontroller hardware. The
platform-specific implementation must provide four callbacks:

Callback	Purpose
write	I²C data transmission
read	I²C data reception (with repeated START)
delay_ms	Millisecond delay function
get_tick_ms	Millisecond time counter
The I²C read callback must implement the full transaction sequence:
START → address+W → register → repeated START → address+R → read bytes → NACK on last byte → STOP. FIFO_DATA reads must remain a single continuous
burst transaction.

Tested Platform
Component	Environment
Microcontroller	PIC24FJ256GB106
IDE	MPLAB X IDE
Compiler	XC16
Sensor	MAX30102
Quick Start
Add include/ to the compiler's include search paths.

Add src/max30102.c to your project.

Implement the four platform callbacks (see examples/pic24fj256gb106/).

Initialize the driver with MAX30102_Init().

Configure the sensor and retrieve raw samples with MAX30102_ReadFIFO().

Limitations
The driver uses blocking I²C callbacks.

The driver is not reentrant.

Applications must prevent simultaneous access from the main program and ISRs.

Stack usage should be considered during integration (worst-case FIFO burst
buffer is 384 bytes in MAX30102_ReadFIFO).

Development Environment
Developed and tested with MPLAB X IDE and the XC16 compiler on the
PIC24FJ256GB106.
