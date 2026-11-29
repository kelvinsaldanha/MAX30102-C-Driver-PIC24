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
├── docs/
├── README.md
├── .gitignore
└── LICENSE
