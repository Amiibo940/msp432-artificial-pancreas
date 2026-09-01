# MSP432 Artificial Pancreas

A two-module embedded systems project built with MSP432 microcontrollers that simulates blood glucose monitoring and automatic insulin delivery.

## Project Overview

The system is divided into two independent MSP432 modules:

### Glucose Monitor Module
- Reads a simulated glucose sensor using ADC14 on P5.5
- Samples glucose every 5 seconds using Timer_A1 interrupts
- Converts the ADC reading into a glucose value in mg/dL
- Displays glucose and remaining insulin on a 16x2 LCD
- Sends glucose values to the pump module using UART

### Insulin Pump Module
- Receives glucose values through UART interrupts
- Delivers a simulated 0.5 mL insulin dose using a PWM-controlled servo
- Tracks the remaining insulin reservoir
- Activates an LED and buzzer alarm when glucose exceeds 220 mg/dL or the reservoir is empty

## Control Logic

| Glucose Reading | System Response |
|---|---|
| 180 mg/dL or below | System remains idle |
| Above 180 mg/dL | Deliver 0.5 mL insulin dose |
| Above 220 mg/dL | Deliver dose and activate LED + buzzer alarm |
| Insulin reservoir empty | Stop dosing and activate LED + buzzer alarm |

## Embedded Systems Features

- MSP432 microcontrollers
- C programming
- 12-bit ADC14
- UART communication
- Timer interrupts
- PWM servo control
- GPIO
- Low-power mode
- Interrupt service routines
- Multi-MCU communication
- Hardware/software integration

## Hardware

### Monitor Module
- MSP432 LaunchPad
- Potentiometer used as simulated glucose sensor
- 16x2 character LCD
- UART TX on P3.3

### Pump Module
- MSP432 LaunchPad
- Servo motor on P2.4
- LED alarm on P2.6
- Buzzer on P3.6
- UART RX on P3.2

## Communication

The glucose monitor sends the latest glucose value to the pump using UART A2.

```text
Monitor P3.3 (TX)  --->  Pump P3.2 (RX)
Monitor GND        --->  Pump GND
```

The pump receives the glucose value using a UART receive interrupt and uses the received value to determine insulin delivery and alarm behavior.

## Timing

The monitor uses Timer_A1 with a 10 ms interrupt period.

```text
500 timer interrupts x 10 ms = 5 seconds
```

An ADC conversion is triggered every 5 seconds.

The pump servo uses Timer_A0 PWM at approximately 50 Hz with a 20 ms PWM period.

## Repository Structure

```text
msp432-artificial-pancreas/
├── monitor/
│   ├── main.c
│   ├── lcdLib_432.c
│   └── lcdLib_432.h
├── pump/
│   └── main.c
└── README.md
```

## Development Tools

- Texas Instruments MSP432P401R
- Code Composer Studio
- C
- Breadboard prototyping

## Course

ECE 2304 - Introduction to Embedded Systems

The project demonstrates the use of subroutines, low-power modes, Port I/O, timers, PWM, ADC, UART, and interrupt-driven programming.
