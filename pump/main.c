#include "msp.h"

// wiring for insulin pump module
// wire monitor P3.3 TX to pump P3.2 RX
// wire monitor GND to pump GND
// wire servo signal to P2.4
// wire servo red to 5V
// wire servo brown to GND
// wire LED to P2.6
// wire buzzer signal to P3.6
// wire buzzer GND to GND

// globals
volatile uint16_t glucoseValue = 0;

// 10.0 mL = 100 tenths
volatile int insulin_tenths = 100;

// UART flags
volatile uint8_t newGlucoseFlag = 0;
volatile uint8_t haveValidGlucose = 0;

// prototypes
void UARTA2_init(void);
void Servo_PWM_init(void);
void Alarm_IO_init(void);
void Deliver_Insulin(void);
void Alarm_Check(void);


// UART setup
void UARTA2_init(void){
    // P3.2 = RX and P3.3 = TX
    P3->SEL0 |= BIT2 | BIT3;
    P3->SEL1 &= ~(BIT2 | BIT3);

    EUSCI_A2->CTLW0 = EUSCI_A_CTLW0_SWRST |
                      EUSCI_A_CTLW0_SSEL__SMCLK;

    // 3 MHz / 9600 baud
    EUSCI_A2->BRW = 19;
    EUSCI_A2->MCTLW = (8 << EUSCI_A_MCTLW_BRF_OFS) |
                      EUSCI_A_MCTLW_OS16;

    EUSCI_A2->CTLW0 &= ~EUSCI_A_CTLW0_SWRST;

    // enable UART RX interrupt
    EUSCI_A2->IE |= EUSCI_A_IE_RXIE;

    NVIC_EnableIRQ(EUSCIA2_IRQn);
}


// servo PWM setup
void Servo_PWM_init(void){
    // P2.4 = TA0.1
    P2->DIR |= BIT4;
    P2->SEL0 |= BIT4;
    P2->SEL1 &= ~BIT4;

    // 3 MHz / 50 Hz = 60000
    TIMER_A0->CCR[0] = 60000 - 1;
    TIMER_A0->CCTL[1] = TIMER_A_CCTLN_OUTMOD_7;

    // 1.5 ms neutral position
    TIMER_A0->CCR[1] = 4500;

    TIMER_A0->CTL = TIMER_A_CTL_SSEL__SMCLK |
                    TIMER_A_CTL_MC__UP |
                    TIMER_A_CTL_CLR;
}


// LED and buzzer setup
void Alarm_IO_init(void){
    // LED on P2.6
    P2->DIR |= BIT6;
    P2->OUT &= ~BIT6;

    // buzzer on P3.6
    P3->DIR |= BIT6;
    P3->OUT &= ~BIT6;
}


// deliver insulin
void Deliver_Insulin(void){
    // do nothing if reservoir is empty
    if(insulin_tenths <= 0){
        return;
    }

    // move servo forward
    TIMER_A0->CCR[1] = 3000;
    __delay_cycles(3000000);

    // return servo to neutral
    TIMER_A0->CCR[1] = 4500;
    __delay_cycles(1000000);

    // subtract 0.5 mL
    insulin_tenths -= 5;

    if(insulin_tenths < 0){
        insulin_tenths = 0;
    }
}


// alarm logic
void Alarm_Check(void){
    // keep alarms off before first glucose reading
    if(!haveValidGlucose){
        P2->OUT &= ~BIT6;
        P3->OUT &= ~BIT6;
        return;
    }

    // alarm if glucose is above 220 or reservoir is empty
    if(glucoseValue > 220 || insulin_tenths <= 0){
        P2->OUT |= BIT6;
        P3->OUT |= BIT6;
    }
    else{
        P2->OUT &= ~BIT6;
        P3->OUT &= ~BIT6;
    }
}


// UART interrupt
void EUSCIA2_IRQHandler(void){
    if(EUSCI_A2->IFG & EUSCI_A_IFG_RXIFG){
        // read glucose byte
        glucoseValue = EUSCI_A2->RXBUF;

        haveValidGlucose = 1;
        newGlucoseFlag = 1;
    }
}


// main
int main(void){
    WDT_A->CTL = WDT_A_CTL_PW | WDT_A_CTL_HOLD;

    UARTA2_init();
    Servo_PWM_init();
    Alarm_IO_init();

    __enable_irq();

    while(1){
        __sleep();
        __no_operation();

        if(newGlucoseFlag){
            newGlucoseFlag = 0;

            if(haveValidGlucose){

                // deliver 0.5 mL if glucose is above 180
                if(glucoseValue > 180 && insulin_tenths > 0){
                    Deliver_Insulin();
                }

                // check high glucose and empty reservoir
                Alarm_Check();
            }
            else{
                P2->OUT &= ~BIT6;
                P3->OUT &= ~BIT6;
            }
        }
    }
}
