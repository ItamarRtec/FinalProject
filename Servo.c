// AUTHOR:	Theodore Thorpe
// DATE:	10/27/25
// DESCRIPTION : Capture the period of a square wave connected to Port B pin 6
#include "..\Library\LCD.h"
#include "stm32f4xx.h" // Device header
#include <stdio.h>
#include <string.h>
#include <math.h>
#define PA1 1
#define PA2 2
int ADC_DATA1=0; // GLobal variable to store the ADC conversion
int ADC_DATA2=0; // GLobal variable to store the ADC conversion
float adcVoltage1;
float adcVoltage2; 
int angle;
int adcIndex =0; // 0 = CH1 (PA1), 1 = CH2 (PA2)
//=============================================================================
// GLOBAL VARIABLES & CONSTANTS
//=============================================================================

#define TIM4_CH4 15	// this will create the pwm signal to control servo port b pin 6
/*reminder that duty cycle controls the angle of the motors axle thing*/
float dutyTime; 
//=============================================================================
// main function
//=============================================================================
void setAngle(int angle);
void adcInit(){
	// initialize clock for Port A and ADC
	RCC->AHB1ENR|=RCC_AHB1ENR_GPIOAEN;
	RCC->APB2ENR |= RCC_APB2ENR_ADC1EN; 
	
		
	// initialize Port A pin 1 as ADC pin
	GPIOA->MODER |= (3 << 2*PA1); // set as analog function mode
	GPIOA->MODER |= (3 << 2*PA2); // set as analog function mode
	
	
	// Set resolution to 10 bit in CR1 register (default is 12 bit)
	
	ADC1->CR1 |= (1 << ADC_CR1_RES_Pos); 
	
	// enable scan mode for multiple inputs 
	ADC1->CR1 |= 1<< ADC_CR1_SCAN_Pos;
	
	// Set Sampling time to 84 (100) cycles in SMPR2 register (default is 000 3 cycles)
	ADC1->SMPR2 |= 4 << ADC_SMPR2_SMP1_Pos;		// SMP1 is pin 1 
	ADC1->SMPR2 |= 4 << ADC_SMPR2_SMP2_Pos;		// SMP2  is pin 2
	
	// Set Continuous sampling mode ADC (CR2 register)
	ADC1->CR2 |= ADC_CR2_CONT; 

	// set Sequencing length to 2 on SQR1 register
	ADC1->SQR1 |= 1 << ADC_SQR1_L_Pos; 
	

	// Specify channel number 1 of the 1st conversion in SQR3 register
	ADC1->SQR3 |=  (1 << ADC_SQR3_SQ1_Pos); 
	// Specify channel number 2 to the 2nd conversion in SQR3 register
	ADC1->SQR3 |=  (2 << ADC_SQR3_SQ2_Pos);

	// Set end of conversion to end after each regular conversion instead of sequence
	ADC1->CR2 |= 1 << ADC_CR2_EOCS_Pos; 

	
	//Set end of conversion interrupt in CR1 register
	ADC1->CR1 |= ADC_CR1_EOCIE; // enables end of conversion interrupt
	
	
	// Turn on ADC conversion 
	ADC1->CR2 |= ADC_CR2_ADON; 
	
	
	// Start Conversion
	ADC1->CR2 |= ADC_CR2_SWSTART; 
	
	// LET NVIC handle ADC Interrupts
	__enable_irq();
	NVIC_ClearPendingIRQ(ADC_IRQn);
	NVIC_SetPriority(ADC_IRQn,0);
	NVIC_EnableIRQ(ADC_IRQn);
	
	
}

int main(void)
{
	adcInit(); 
	//char str[20];  
 	// 1. Enable clocks for timer 4 and GPIO port D
	// 1. Enable clocks for timer 4 and GPIO port D
	RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;
	RCC->AHB1ENR |=	RCC_AHB1ENR_GPIODEN;


 	// 2. Set POrtD Pin 15 for Alternate Function
 	GPIOD->MODER |= (0x2 << 2* TIM4_CH4);			// 10 alternate function mode
 	GPIOD->AFR[1] |=  (0x2 << 4* (TIM4_CH4 -8));    // AF2 for 
 

	// 2. Set POrtD Pin 15 for Alternate Function
	GPIOD->MODER |= (0x2 << 2* TIM4_CH4);			// 10 alternate function mode
	GPIOD->AFR[1] |=  (0x2 << 4* (TIM4_CH4 -8));    // AF2 for 
	     
	
	// 4. Setup Timer 4 Channel 4 for OUTPUT MODE (CCMR2 register)
	TIM4->CCMR2 &= ~TIM_CCMR2_CC4S_0;             //00 CC4 IS CONFIGURED AS AN OUTPUT
	TIM4->CCMR2 &= ~TIM_CCMR2_CC4S_1;             
	
	// 5. Select the polarity by writing to the CCxP bit in the CCER register
	TIM4->CCER |= TIM_CCER_CC4E;
	
	TIM4->CCER &= ~(TIM_CCER_CC1NP);	// keep clear
	TIM4->CCER |= TIM_CCER_CC1P; 		// ACTIVE HIGH MODE
	// Select the PWM mode (PWM1 or PWM2) by writing OCxM bits in the CCMRx 
	TIM4->CCMR2 |= (0x6 << TIM_CCMR2_OC4M_Pos); 
	
	// Program the period and the duty cycle respectively in the ARR and CCRx registers
	TIM4->PSC = 19;
	TIM4->ARR = 15999;  //auto reload register 
	TIM4->CCR4 = 300; 	// 50% duty cycle time of duty cycle is ~ 5ms range is from 300-2100 center is 1200 for some reason
	
	/*------------	5ms = 8000/(16mhz / 16000)-----------------*/

	//Set the preload bit in CCMRx register and the ARPE bit in the CR1 register. 
	TIM4->CCMR2 |= TIM_CCMR2_OC4PE;
	TIM4->CCMR2 &= ~TIM_CCMR2_OC4FE;
	
	TIM4->CR1 |= TIM_CR1_ARPE; 
	
	// Select the counting mode:
	// 		a. PWM edge aligned mode: the counter must be configured up-counting or down-counting
	TIM4->CR1 &= ~TIM_CR1_CMS; 	// EDGE ALIGNED LIKE IN SLIDES FROM CLASS
	TIM4->CR1 |= TIM_CR1_DIR; 
	
	// Enable the counter. 
	TIM4->CR1 |= TIM_CR1_CEN;

	LCD_port_init(); // note LCD competes with use of TIM6 so TIM5 is now in use for LCD timer
	LCD_init();
	// place_lcd_cursor(0x80);
	
	//setup pins for output
	/*Main Loop*/
	int angle = 90; 
	 
	setAngle(angle); 
	
	while(1){
		
		
		// Convert to volts, Vref = 3.0 V, 10-bit => /1023
		adcVoltage1 = 3*(float)ADC_DATA1 / 1023.0;
    adcVoltage2 = 3*(float)ADC_DATA2 / 1023.0;
		
		if (fabs(adcVoltage1 - adcVoltage2) > 0.05){
			if(adcVoltage1 < adcVoltage2){
				angle = angle -5; 
				if(angle < 0){
				angle = 0; 
				}
			}
			else if (adcVoltage1 > adcVoltage2){
			angle = angle +5; 
				if (angle > 180){
					angle = 180; 
				}
			}
		}
		setAngle(angle); 
		delay(50);

	}
}
void setAngle(int angle){
	TIM4->CCR4 = (angle*10) +300; 
}
void ADC_IRQHandler(void){
	//NVIC_ClearPendingIRQ(ADC_IRQn);
	// read the converted value from Register DR into ADC_DATA variable.
	 // Check End Of Conversion flag (optional but good practice)
    if (ADC1->SR & ADC_SR_EOC)
    {
        uint16_t sample = ADC1->DR;   // reading DR clears EOC

        if (adcIndex == 0)
        {
            ADC_DATA1 = sample;       // result from CH1 (PA1)
        }
        else
        {
            ADC_DATA2 = sample;       // result from CH2 (PA2)
        }

        adcIndex ^= 1;                // toggle 0 <-> 1


    }
}
		
