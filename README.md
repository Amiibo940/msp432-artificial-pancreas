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
