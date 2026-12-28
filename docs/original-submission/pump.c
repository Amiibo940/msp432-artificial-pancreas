#include "msp.h"

volatile uint16_t glucoseValue = 0;

// Remaining insulin
volatile int insulin_tenths = 100;
// Flag set to 1 when a new glucose byte has been received via UART
volatile uint8_t newGlucoseFlag = 0;
// Set to 1 after at least one valid glucose byte has been received
volatile uint8_t haveValidGlucose = 0;

//Protoypes
void UARTA2_init(void);
void Servo_PWM_init(void);
void Alarm_IO_init(void);
void Deliver_Insulin(void);
void Alarm_Check(void);

//main
int main(void){
    WDT_A->CTL = WDT_A_CTL_PW | WDT_A_CTL_HOLD;
    UARTA2_init();
    Servo_PWM_init();
    Alarm_IO_init();
    __enable_irq();                               // Enable global interrupts
    while (1){                                    // Main pump control loop
        __sleep();                                // Sleep until UART interrupt wakes CPU
        __no_operation();

        if (newGlucoseFlag){                     // If new glucose data
            newGlucoseFlag = 0;                   // Reset the flag

            if (haveValidGlucose){                // Only act after first valid reading
                // Deliver dose whenever glucose > 180 mg/dL and reservoir not empty
                if (glucoseValue > 180 && insulin_tenths > 0){
                    Deliver_Insulin();            // Move servo and subtract 0.5 mL
                }

                // Update LED/buzzer state based on glucose and insulin
                Alarm_Check();
            }else{
                // No valid data yet/ keep both alarms off
                P2->OUT &= ~BIT6;
                P3->OUT &= ~BIT6;
            }
        }
    }
}

//Uart init
void UARTA2_init(void){
    // Select UART function on P3.2 (RX) and P3.3 (TX)
    P3->SEL0 |= BIT2 | BIT3;
    P3->SEL1 &= ~(BIT2 | BIT3);

    // Put eUSCI A2 into reset while configuring
    EUSCI_A2->CTLW0 = EUSCI_A_CTLW0_SWRST;

    // Use SMCLK (~3 MHz) as clock source
    EUSCI_A2->CTLW0 |= EUSCI_A_CTLW0_SSEL__SMCLK;

    // Baud rate configuration: 9600 baud at 3 MHz
    EUSCI_A2->BRW   = 19;                                       // Integer divider
    EUSCI_A2->MCTLW = (8 << EUSCI_A_MCTLW_BRF_OFS) |            // Fractional part
                      EUSCI_A_MCTLW_OS16;                       // Enable oversampling

    // Release UART from reset so it starts operating
    EUSCI_A2->CTLW0 &= ~EUSCI_A_CTLW0_SWRST;

    // Enable RX interrupt for eUSCI A2
    EUSCI_A2->IE |= EUSCI_A_IE_RXIE;

    // Enable eUSCI A2 interrupt in NVIC
    NVIC_EnableIRQ(EUSCIA2_IRQn);
}

//UART A2 ISR
void EUSCIA2_IRQHandler(void){
    if (EUSCI_A2->IFG & EUSCI_A_IFG_RXIFG){        // Check if RX flag is set
        uint8_t b = EUSCI_A2->RXBUF;             // Read received byte

        glucoseValue     = b;                    // Store as latest glucose value
        haveValidGlucose = 1;                    // Mark that we have at least one reading
        newGlucoseFlag   = 1;                    // Signal main loop to process it
    }
}

//Servo PWM
void Servo_PWM_init(void){
    // Configure P2.4 as Timer A0.1 output for PWM
    P2->DIR  |= BIT4;                            // Set P2.4 as output
    P2->SEL0 |= BIT4;
    P2->SEL1 &= ~BIT4;                           // Clear SEL1 for TA0.1

    // Set up Timer A0 for 50 Hz PWM
    // Period = 20 ms = 3 MHz * 0.02 = 60000 counts
    TIMER_A0->CCR[0]  = 60000 - 1;               // PWM period
    // Configure CCR1 in reset/set mode for PWM
    TIMER_A0->CCTL[1] = TIMER_A_CCTLN_OUTMOD_7;
    // Set neutral pulse width (~1.5 ms → 4500 counts)
    TIMER_A0->CCR[1]  = 4500;
    // Start Timer A0: SMCLK source, up mode, clear TAR
    TIMER_A0->CTL = TIMER_A_CTL_SSEL__SMCLK |
                    TIMER_A_CTL_MC__UP      |
                    TIMER_A_CTL_CLR;
}

//Insline delivery
void Deliver_Insulin(void){
    if (insulin_tenths <= 0) return;// If reservoir is empty, do nothing

    // Move servo f
    // Use ~1.0 ms pulse for
    TIMER_A0->CCR[1] = 3000;       // Set duty for forward position
    __delay_cycles(3000000);       // Hold 1 second at 3 MHz

    // Return servo to neutral position
    TIMER_A0->CCR[1] = 4500;    // Neutral duty
    __delay_cycles(1000000);    // Hold .33 second

    // Subtract one 0.5 mL dose
    insulin_tenths -= 5;
    if (insulin_tenths < 0)  // Clamp at zero
        insulin_tenths = 0;
}

//LED/buzzer
void Alarm_IO_init(void){
    // LED output on P2.6
    P2->DIR |= BIT6;
    P2->OUT &= ~BIT6;
    // Buzzer output on P3.6
    P3->DIR |= BIT6;
    P3->OUT &= ~BIT6;
}

//Alarm
void Alarm_Check(void){
    // If we have never received any valid glucose data, keep alarms off
    if (!haveValidGlucose){
        P2->OUT &= ~BIT6;                        // LED off
        P3->OUT &= ~BIT6;                        // Buzzer off
        return;
    }
    // Turn alarm on if: Glucose is > 220 mg/dL, or Insulin reservoir is empty
    if (glucoseValue > 220 || insulin_tenths <= 0){
        P2->OUT |= BIT6;                         // Turn LED on
        P3->OUT |= BIT6;                         // Turn buzzer on
    }else{
        // Otherwise keep alarms off
        P2->OUT &= ~BIT6;                        // LED off
        P3->OUT &= ~BIT6;                        // Buzzer off
    }
}