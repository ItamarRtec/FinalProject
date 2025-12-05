// AUTHOR:	Theodore Thorpe
// DATE:	10/27/25
// DESCRIPTION : Capture the period of a square wave connected to Port B pin 6

#include "stm32f4xx.h" // Device header
#include <stdio.h>
#include <string.h>
#include <math.h> 
//=============================================================================
// GLOBAL VARIABLES & CONSTANTS
//=============================================================================
#define TIMER4_CH1 6 // PortB Pin 6
#define TIM4_CH4 9		// pwm signal port B pin9

int PERIOD = 0;
float distanceCM = 0; 

//=============================================================================
// main function
//=============================================================================
int main(void)
{
 	// 1. Enable clocks for timer 4 and GPIO port B
 	RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;
 	RCC->AHB1ENR |=	RCC_AHB1ENR_GPIOBEN;

 	// 2. Set POrtB Pin 6 for Alternate Function
 	GPIOB->MODER |= (0x2 << 2* TIMER4_CH1);
 	GPIOB->AFR[0] |=  (0x2 << 4* TIMER4_CH1); // AF2 = TIM4_CH1

 	// 3 .Set the PSC (Prescalar) to configure appropriate frequency of Counter.
 	TIM4->PSC = 15; // divides clock by 16 meaning we are counting every 1us


	// 4. Setup Timer 4 Channel 1 for INPUT MODE (CCMR1 register)
	TIM4->CCMR1 |=  TIM_CCMR1_CC1S_0;             

	// 5. Select the EDGE of the transition (CCER Register)
	TIM4->CCER |=(TIM_CCER_CC1P);						//11 SETS AS Both EDGES TRIGGERED
	TIM4->CCER |=(TIM_CCER_CC1NP);

	// 6. Input Filter (optional) 
	//TODO: figure out later

	// 7. Setup Input PRESCALER (CCMR1 register)
	TIM4->CCMR1 &= ~(TIM_CCMR1_OC1PE);  
	TIM4->CCMR1 &= ~(TIM_CCMR1_OC1FE);

	// 8. Enable Capture from the counter (CCER register)
	TIM4->CCER |= TIM_CCER_CC1E;

	// 9. Enable Capture Interrupt (DIER register)
	TIM4->DIER |= TIM_DIER_CC1IE;  // Enable CC1 interrupt only

	// 10. Enable Counter (CR1 register)
	TIM4->CR1 |= TIM_CR1_CEN;      // Start Timer 4

	///////////////////////////////////////////////
	// Let CMSIS take care of NVIC interrupt regs
	__enable_irq();
	NVIC_SetPriority(TIM4_IRQn, 0);
	NVIC_ClearPendingIRQ(TIM4_IRQn);
	NVIC_EnableIRQ(TIM4_IRQn);

	// DONE WITH NVIC
	///////////////////////////////////////////////




// 1. Enable clocks for timer 4 and GPIO port D
	RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;

	
	
	// 2. Set POrtB Pin 9 for Alternate Function
	GPIOB->MODER |= (0x2 << 2* TIM4_CH4);			// 10 alternate function mode
	GPIOB->AFR[1] |=  (0x2 << 4* (TIM4_CH4 -8));    // AF2 for 
	
	
	// 4. Setup Timer 4 Channel 4 for OUTPUT MODE (CCMR2 register)
	TIM4->CCMR2 &= ~TIM_CCMR2_CC4S_0;             //00 CC4 IS CONFIGURED AS AN OUTPUT
	TIM4->CCMR2 &= ~TIM_CCMR2_CC4S_1;             
	
	// 5. Select the polarity by writing to the CCxP bit in the CCER register
	TIM4->CCER |= TIM_CCER_CC4E;
	
	TIM4->CCER &= ~(TIM_CCER_CC4NP);	// keep clear
	TIM4->CCER |= TIM_CCER_CC4P; 		// ACTIVE HIGH MODE
	// Select the PWM mode (PWM1 or PWM2) by writing OCxM bits in the CCMRx 
	TIM4->CCMR2 |= (0x6 << TIM_CCMR2_OC4M_Pos); 
	
	// Program the period and the duty cycle respectively in the ARR and CCRx registers
	TIM4->ARR = 15999;  //auto reload register 
	TIM4->CCR4 = 1599	; 	// 10% duty cycle for a 1ms period
	
	//Set the preload bit in CCMRx register and the ARPE bit in the CR1 register. 
	TIM4->CCMR2 |= TIM_CCMR2_OC4PE;
	TIM4->CCMR2 &= ~TIM_CCMR2_OC4FE;
	
	TIM4->CR1 |= TIM_CR1_ARPE; 
	
	// Select the counting mode:
	// 		a. PWM edge aligned mode: the counter must be configured up-counting or down-counting
	TIM4->CR1 &= ~TIM_CR1_CMS; 	// EDGE ALIGNED LIKE IN SLIDES FROM CLASS
	TIM4->CR1 &=~ TIM_CR1_DIR; 
	
	// Enable the counter. 
	TIM4->CR1 |= TIM_CR1_CEN;


	
	while (1)
	{

		distanceCM = (float)(PERIOD) * (0.034 / 2); 
	
	}
}


//=============================================================================
// TIM4 Interrupt Handler
// The CCRx register stores the value of the counter when input is captured.
// On Capture, the CCxIF flag of TIMx_SR is set.
// CCxIF is cleared by software by writing it to 0 or by reading CCRx register.
//=============================================================================
void TIM4_IRQHandler(void)
{

	// 1. IF CC1IF flag is SET. We got here because of capture interrupt.
	
if (TIM4->SR & TIM_SR_CC1IF)   // capture event on CH1
    {
        static uint32_t rise_time = 0;
        static uint8_t  waiting_for_fall = 0;
				uint32_t pulse_ticks;
			
        uint32_t capture = TIM4->CCR1;

        if (!waiting_for_fall)
        {
            // RISING edge
            rise_time = capture;

            // switch to FALLING edge
            TIM4->CCER |=  TIM_CCER_CC1P;
            TIM4->CCER &= ~TIM_CCER_CC1NP;

            waiting_for_fall = 1;
        }
        else
        {
            // FALLING edge
            uint32_t fall_time = capture;

            if (fall_time >= rise_time)
                pulse_ticks = fall_time - rise_time;
            else
                pulse_ticks = ((TIM4->ARR + 1) - rise_time) + fall_time;

            PERIOD = (int)pulse_ticks;   // high time in µs

            // go back to RISING edge
            TIM4->CCER &= ~(TIM_CCER_CC1P | TIM_CCER_CC1NP);
            waiting_for_fall = 0;
}
				}
			}


//=============================================================================
// End of file
//=============================================================================