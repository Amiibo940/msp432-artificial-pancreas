#include "msp.h"
#include "lcdLib_432.h"

// wiring for glucose monitor module
// wire glucose pot center to P5.5 / A0
// wire pot outer pins to 3.3V and GND
// wire monitor P3.3 TX to pump P3.2 RX
// wire monitor GND to pump GND
// LCD uses Port 4 through lcdLib_432

// globals
volatile uint16_t adcResult = 0;
volatile uint16_t glucoseValue = 0;
volatile uint8_t newSampleFlag = 0;

// 10.0 mL = 100 tenths
volatile int insulin_tenths_monitor = 100;

// timer counter
volatile uint16_t tick10ms_count = 0;

// prototypes
void ADC14_init(void);
void TimerA1_init(void);
void UARTA2_init(void);
void sendGlucoseUART(uint16_t value);
void update_LCD(void);


// adc setup for glucose pot
void ADC14_init(void){
    // P5.5 = A0
    P5->SEL1 |= BIT5;
    P5->SEL0 |= BIT5;

    ADC14->CTL0 = ADC14_CTL0_SHT0_2 |
                  ADC14_CTL0_SHP |
                  ADC14_CTL0_ON;

    // 12-bit ADC
    ADC14->CTL1 = ADC14_CTL1_RES_2;

    // A0 input
    ADC14->MCTL[0] = ADC14_MCTLN_INCH_0;

    // ADC interrupt
    ADC14->IER0 = ADC14_IER0_IE0;
    NVIC_EnableIRQ(ADC14_IRQn);
}


// timer setup
void TimerA1_init(void){
    // 3 MHz / 30000 = 100 Hz = 10 ms
    TIMER_A1->CCR[0] = 30000 - 1;

    TIMER_A1->CCTL[0] = TIMER_A_CCTLN_CCIE;

    TIMER_A1->CTL = TIMER_A_CTL_SSEL__SMCLK |
                    TIMER_A_CTL_MC__UP |
                    TIMER_A_CTL_CLR;

    NVIC_EnableIRQ(TA1_0_IRQn);
}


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
}


// send glucose value to pump
void sendGlucoseUART(uint16_t value){
    uint8_t sendByte;

    // UART sends one byte
    if(value > 255){
        sendByte = 255;
    }
    else{
        sendByte = (uint8_t)value;
    }

    while(!(EUSCI_A2->IFG & EUSCI_A_IFG_TXIFG));

    EUSCI_A2->TXBUF = sendByte;
}


// update LCD
void update_LCD(void){
    lcdClear();

    // glucose on first line
    lcdSetText("Glu:", 0, 0);
    lcdSetInt(glucoseValue, 4, 0);
    lcdSetText("mg/dL", 9, 0);

    // insulin remaining on second line
    lcdSetText("Ins:", 0, 1);
    lcdSetInt(insulin_tenths_monitor / 10, 4, 1);
    lcdSetText(".", 6, 1);
    lcdSetInt(insulin_tenths_monitor % 10, 7, 1);
    lcdSetText("mL", 9, 1);
}


// Timer A1 interrupt
void TA1_0_IRQHandler(void){
    TIMER_A1->CCTL[0] &= ~TIMER_A_CCTLN_CCIFG;

    tick10ms_count++;

    // 500 x 10 ms = 5 seconds
    if(tick10ms_count >= 500){
        tick10ms_count = 0;

        // start ADC
        ADC14->CTL0 |= ADC14_CTL0_ENC |
                       ADC14_CTL0_SC;
    }
}


// ADC interrupt
void ADC14_IRQHandler(void){
    if(ADC14->IFGR0 & ADC14_IFGR0_IFG0){
        // save ADC value
        adcResult = ADC14->MEM[0];

        // tell main new data is ready
        newSampleFlag = 1;

        ADC14->CLRIFGR0 = ADC14_CLRIFGR0_CLRIFG0;
    }
}


// main
int main(void){
    WDT_A->CTL = WDT_A_CTL_PW | WDT_A_CTL_HOLD;

    lcdInit();
    lcdClear();

    lcdSetText("Glucose Monitor", 0, 0);
    lcdSetText("Initializing...", 0, 1);

    ADC14_init();
    TimerA1_init();
    UARTA2_init();

    __enable_irq();

    while(1){
        __sleep();
        __no_operation();

        if(newSampleFlag){
            newSampleFlag = 0;

            // convert ADC to 0-400 mg/dL
            glucoseValue = (adcResult * 400) / 4095;

            // dose if glucose is above 180
            if(glucoseValue > 180 && insulin_tenths_monitor > 0){
                insulin_tenths_monitor -= 5;

                if(insulin_tenths_monitor < 0){
                    insulin_tenths_monitor = 0;
                }
            }

            // send glucose to pump
            sendGlucoseUART(glucoseValue);

            // show values
            update_LCD();
        }
    }
}
