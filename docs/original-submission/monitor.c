#include "msp.h"
#include "lcdLib_432.h"

//globals
volatile uint16_t adcResult = 0;      // Holds latest raw ADC conversion result 0-4095
volatile uint16_t glucoseValue = 0;   // Holds latest glucose reading in mg/dL
volatile uint8_t  newSampleFlag = 0;  // Set to 1 when a new ADC sample is ready to process

// Insulin level mirror for display: 10.0 mL = 100 tenths; each dose = 0.5 mL = 5 tenths
int insulin_tenths_monitor = 100;

// Counts 10 ms ticks from Timer A1
volatile uint16_t tick10ms_count = 0;

//Protypes
void ADC14_init(void);                 // Setup ADC14 to sample
void TimerA1_init(void);               // Setup Timer A1 to interrupt every 10 ms
void UARTA2_init(void);                // Setup UART A2 at 9600 baud
void sendGlucoseUART(uint16_t value);  // Send one-byte glucose value to pump
void update_LCD(void);                 // Refresh LCD contents with current values

// MAIN
int main(void){
    WDT_A->CTL = WDT_A_CTL_PW | WDT_A_CTL_HOLD;
    lcdInit();                                   // Initialize external LCD
    lcdClear();                                  // Clear LCD display
    lcdSetText("Glucose Monitor", 0, 0);
    lcdSetText("Initializing...", 0, 1);         // Status line while hardware starts
    ADC14_init();                                // Configure ADC  for sensor input
    TimerA1_init();                              // Configure 10 ms timer interrupts (for 5 s period)
    UARTA2_init();                               // Configure UART A2 for serial link to pump
    __enable_irq();                              // Enable global interrupts

    while (1){
        __sleep();                               // Enter low-power sleep until an interrupt occurs
        __no_operation();

        if (newSampleFlag){                    // If a new ADC reading is ready
            newSampleFlag = 0;                   // Clear the flag
            // Convert raw ADC to approximate glucose
            glucoseValue = (adcResult * 400) / 4095;
            // If glucose > 180 mg/dL and we still have insulin, subtract one 0.5 mL dose.
            if (glucoseValue > 180 && insulin_tenths_monitor > 0){
                insulin_tenths_monitor -= 5;     // Subtract 0.5 mL
                if (insulin_tenths_monitor < 0)  // Clamp at zero to avoid negative values
                    insulin_tenths_monitor = 0;
            }
            // Send current glucose value to the pump via UART
            sendGlucoseUART(glucoseValue);
            // Update LCD lines with glucose and insulin information
            update_LCD();
        }
    }
}


//Adx INIT
void ADC14_init(void){
    // Select analog function for P5.5
    P5->SEL1 |= BIT5;
    P5->SEL0 |= BIT5;

    //configure ADC sample/hold and power
    ADC14->CTL0 = ADC14_CTL0_SHT0_2    |   // Sample-and-hold time: 16 ADC clocks
                  ADC14_CTL0_SHP       |   // Use sampling timer
                  ADC14_CTL0_ON;           // Turn ADC module ON

    //12-bit conversion resolution
    ADC14->CTL1 = ADC14_CTL1_RES_2;
    // Memory control register 0: input channel selection
    ADC14->MCTL[0] = ADC14_MCTLN_INCH_0;   // Use channel A0
    // Enable interrupt on MEM[0] conversion
    ADC14->IER0 = ADC14_IER0_IE0;
    // Enable ADC14 interrupt in the NVIC
    NVIC_EnableIRQ(ADC14_IRQn);
}

//Timer A1 10 ms tick
void TimerA1_init(void){
    // 10 ms per interrupt
    TIMER_A1->CCR[0]  = 30000 - 1;              // Period value
    TIMER_A1->CCTL[0] = TIMER_A_CCTLN_CCIE;     // Enable CCR0 interrupt
    // Timer control: SMCLK source, up mode, clear TAR
    TIMER_A1->CTL     = TIMER_A_CTL_SSEL__SMCLK |
                        TIMER_A_CTL_MC__UP      |
                        TIMER_A_CTL_CLR;

    // Enable Timer A1 CCR0 interrupt in the NVIC
    NVIC_EnableIRQ(TA1_0_IRQn);
}

// UART A2 INIT (P3.2 RX, P3.3 TX, 9600 baud)
void UARTA2_init(void){
    // Configure P3.2 (RX) and P3.3 (TX) for UART
    P3->SEL0 |= BIT2 | BIT3;
    P3->SEL1 &= ~(BIT2 | BIT3);

    // Put eUSCI A2 in software reset while configuring
    EUSCI_A2->CTLW0 = EUSCI_A_CTLW0_SWRST;

    // SMCLK 3 MHz for UART clock source
    EUSCI_A2->CTLW0 |= EUSCI_A_CTLW0_SSEL__SMCLK;

    // Baud rate configuration for 9600 baud at 3 MHz:
    // BRW = 19, BRF = 8, oversampling enabled
    EUSCI_A2->BRW   = 19;
    EUSCI_A2->MCTLW = (8 << EUSCI_A_MCTLW_BRF_OFS) | EUSCI_A_MCTLW_OS16;
    // Release UART from reset so it starts working
    EUSCI_A2->CTLW0 &= ~EUSCI_A_CTLW0_SWRST;
}

// SEND GLUCOSE TO PUMP (single byte 0–255)
void sendGlucoseUART(uint16_t value){
    // Ensure glucose value fits in one byte
    uint8_t sendByte = (value > 255) ? 255 : (uint8_t)value;
    // Wait until transmit buffer is ready
    while (!(EUSCI_A2->IFG & EUSCI_A_IFG_TXIFG));
    // Load byte into TX buffer to send it
    EUSCI_A2->TXBUF = sendByte;
}

// LCD UPDATE
void update_LCD(void){
    lcdClear();    // Clear both LCD lines
    // Line 0: Glucose
    lcdSetText("Glu:", 0, 0);
    lcdSetInt(glucoseValue, 4, 0);   // Print numeric value starting at column 4
    lcdSetText("mg/dL", 9, 0);
    // Line 1: Insulin
    lcdSetText("Ins:", 0, 1);
    lcdSetInt(insulin_tenths_monitor / 10, 4, 1);// Whole mL part at column 4
    lcdSetText(".", 6, 1);
    lcdSetInt(insulin_tenths_monitor % 10, 7, 1);// Tenths of mL at column 7
    lcdSetText("mL", 9, 1);
}

// Timer A1 ISR 10 ms ticks
void TA1_0_IRQHandler(void){
    TIMER_A1->CCTL[0] &= ~TIMER_A_CCTLN_CCIFG;   // Clear CCR0 interrupt flag

    tick10ms_count++;                            // Increment 10 ms tick counter

    if (tick10ms_count >= 500){                   // 500 * 10 ms = 5000 ms = 5 secs
        tick10ms_count = 0;                      // Reset counter

        // Start an ADC conversion: enable and start sample-and-convert
        ADC14->CTL0 |= ADC14_CTL0_ENC | ADC14_CTL0_SC;
    }
}

// ADC14 ISR
void ADC14_IRQHandler(void){
    if (ADC14->IFGR0 & ADC14_IFGR0_IFG0){         // Check if MEM[0] interrupt flag is set
        adcResult = ADC14->MEM[0];               // Read conversion result from MEM[0]
        newSampleFlag = 1;                       // Signal main loop that new data is ready
        ADC14->CLRIFGR0 = ADC14_CLRIFGR0_CLRIFG0;// Clear MEM[0] interrupt flag
    }
}