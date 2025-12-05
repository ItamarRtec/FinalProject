
#include "..\Library\LCD.h"
#include "stm32f4xx.h"
#include "Keypad.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

//=============================================================================
// HARDWARE PIN DEFINITIONS
//=============================================================================
#define PA1 1               // ADC Channel 1 - Light Sensor 1
#define PA2 2               // ADC Channel 2 - Light Sensor 2
#define PA3 3               // ADC Channel 3 - Charge Controller Voltage
#define PA4 4               // ADC Channel 4 - Temperature Sensor
#define TIM4_CH4 15         // PD15 - PWM output to servo

//=============================================================================
// SYSTEM MODE DEFINITIONS
//=============================================================================

/**
 * System Operating Modes
 * 
 * MODE_AUTO:   Automatic sun tracking enabled
 *              - Reads light sensors continuously
 *              - Adjusts servo angle to follow brightest light
 *              - User can override at any time
 * 
 * MODE_MANUAL: Manual control via keypad
 *              - Light sensors read but ignored
 *              - Servo position controlled only by keypad commands
 *              - Useful for testing, maintenance, or specific positioning
 */
typedef enum {
    MODE_AUTO,      // Automatic sun tracking
    MODE_MANUAL     // Manual keypad control
} SystemMode_t;

// Current system mode (starts in AUTO)
SystemMode_t currentMode = MODE_AUTO;

//=============================================================================
// COMMAND BUFFER DEFINITIONS
//=============================================================================

#define BUFFER_SIZE 10      // Maximum command length

// Command buffer for storing keypad input
char commandBuffer[BUFFER_SIZE];
uint8_t bufferIndex = 0;

//=============================================================================
// GLOBAL VARIABLES - ADC and Servo Control
//=============================================================================

// ADC raw values (0-1023, 10-bit resolution)
int ADC_DATA1 = 0;          // Raw value from light sensor 1
int ADC_DATA2 = 0;          // Raw value from light sensor 2
int ADC_DATA3 = 0;          // Raw value from Charge Controller
int ADC_DATA4 = 0;          // Raw value from Temperature Sensor

// ADC converted voltages (0-3.0V)
float adcVoltage1;          // Voltage from sensor 1
float adcVoltage2;          // Voltage from sensor 2
float adcVoltage3;          // Voltage from Charge Controller
float adcVoltage4;          // Voltage from Temperature Sensor
float temperature;          // Temperature in Celsius

// Servo control
int angle;                  // Current servo angle (0-180 degrees)
int adcIndex = 0;           // ADC channel selector (0, 1, 2, or 3)

// Legacy variable (unused but kept for compatibility)
float dutyTime;

//=============================================================================
// FUNCTION PROTOTYPES
//=============================================================================

// Existing functions
void setAngle(int angle);
void adcInit(void);

// New keypad functions
void processKeyInput(char key);
void executeCommand(void);
void clearCommandBuffer(void);
void displayStatus(void);

//=============================================================================
// ADC INITIALIZATION
//=============================================================================

/**
 * @brief Initialize ADC for dual light sensor reading
 * 
 * Configuration:
 * - ADC1 in scan mode (reads multiple channels sequentially)
 * - 10-bit resolution (0-1023)
 * - Continuous conversion mode
 * - Channels: PA1 (CH1), PA2 (CH2), PA3 (CH3), PA4 (CH4)
 * - Interrupt-driven (ADC_IRQHandler updates ADC_DATA1, ADC_DATA2, ADC_DATA3, ADC_DATA4)
 */
void adcInit()
{
    // Enable clocks
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;    // GPIO Port A clock
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;     // ADC1 clock
    
    // Configure PA1, PA2, PA3, PA4 as analog inputs
    GPIOA->MODER |= (3 << 2*PA1);           // PA1 analog mode
    GPIOA->MODER |= (3 << 2*PA2);           // PA2 analog mode
    GPIOA->MODER |= (3 << 2*PA3);           // PA3 analog mode
    GPIOA->MODER |= (3 << 2*PA4);           // PA4 analog mode
    
    // Set ADC resolution to 10-bit (default is 12-bit)
    ADC1->CR1 |= (1 << ADC_CR1_RES_Pos);
    
    // Enable scan mode for reading multiple channels
    ADC1->CR1 |= 1 << ADC_CR1_SCAN_Pos;
    
    // Set sampling time to 84 cycles for all channels
    ADC1->SMPR2 |= 4 << ADC_SMPR2_SMP1_Pos; // CH1 (PA1)
    ADC1->SMPR2 |= 4 << ADC_SMPR2_SMP2_Pos; // CH2 (PA2)
    ADC1->SMPR2 |= 4 << ADC_SMPR2_SMP3_Pos; // CH3 (PA3)
    ADC1->SMPR2 |= 4 << ADC_SMPR2_SMP4_Pos; // CH4 (PA4)
    
    // Enable continuous conversion mode
    ADC1->CR2 |= ADC_CR2_CONT;
    
    // Set sequence length to 4 channels
    ADC1->SQR1 |= 3 << ADC_SQR1_L_Pos;
    
    // Configure conversion sequence
    ADC1->SQR3 |= (1 << ADC_SQR3_SQ1_Pos);  // 1st conversion: CH1
    ADC1->SQR3 |= (2 << ADC_SQR3_SQ2_Pos);  // 2nd conversion: CH2
    ADC1->SQR3 |= (3 << ADC_SQR3_SQ3_Pos);  // 3rd conversion: CH3
    ADC1->SQR3 |= (4 << ADC_SQR3_SQ4_Pos);  // 4th conversion: CH4
    
    // End of conversion after each conversion (not sequence)
    ADC1->CR2 |= 1 << ADC_CR2_EOCS_Pos;
    
    // Enable end-of-conversion interrupt
    ADC1->CR1 |= ADC_CR1_EOCIE;
    
    // Turn on ADC
    ADC1->CR2 |= ADC_CR2_ADON;
    
    // Start conversion
    ADC1->CR2 |= ADC_CR2_SWSTART;
    
    // Configure NVIC for ADC interrupts
    __enable_irq();
    NVIC_ClearPendingIRQ(ADC_IRQn);
    NVIC_SetPriority(ADC_IRQn, 0);
    NVIC_EnableIRQ(ADC_IRQn);
}

//=============================================================================
// SERVO CONTROL
//=============================================================================

/**
 * @brief Set servo angle
 * 
 * @param angle - Desired angle (0-180 degrees)
 *                0° = fully counter-clockwise
 *                90° = center position
 *                180° = fully clockwise
 * 
 * PWM Details:
 * - Frequency: 50 Hz (20ms period)
 * - Pulse width: 1.0ms to 2.1ms
 * - Formula: CCR4 = (angle * 10) + 300
 *   - 0°   → CCR4 = 300  (1.0ms pulse)
 *   - 90°  → CCR4 = 1200 (1.5ms pulse)
 *   - 180° → CCR4 = 2100 (2.1ms pulse)
 */
void setAngle(int angle)
{
    TIM4->CCR4 = (angle * 10) + 300;
}

//=============================================================================
// ADC INTERRUPT HANDLER
//=============================================================================

/**
 * @brief ADC conversion complete interrupt
 * 
 * Called automatically when ADC completes a conversion
 * Cycles through storing CH1, CH2, CH3, and CH4 data
 */
void ADC_IRQHandler(void)
{
    if (ADC1->SR & ADC_SR_EOC)
    {
        uint16_t sample = ADC1->DR;         // Read data (clears EOC flag)
        
        if (adcIndex == 0) {
            ADC_DATA1 = sample;              // Store CH1 (PA1)
            adcIndex = 1;
        } else if (adcIndex == 1) {
            ADC_DATA2 = sample;              // Store CH2 (PA2)
            adcIndex = 2;
        } else if (adcIndex == 2) {
            ADC_DATA3 = sample;              // Store CH3 (PA3)
            adcIndex = 3;
        } else {
            ADC_DATA4 = sample;              // Store CH4 (PA4)
            adcIndex = 0;
        }
    }
}

//=============================================================================
// KEYPAD COMMAND PROCESSING
//=============================================================================

/**
 * @brief Process individual keypress from keypad
 * 
 * @param key - Character from Keypad_GetKey() ('0'-'9', '*', '#', or NO_KEY)
 * 
 * Behavior:
 * - '#' : Execute command in buffer
 * - '*' : Clear command buffer
 * - '0'-'9' : Add digit to buffer
 */
void processKeyInput(char key)
{
    if (key == '#') {
        // Execute command
        executeCommand();
        clearCommandBuffer();
    }
    else if (key == '*') {
        // Clear buffer
        clearCommandBuffer();
        
        place_lcd_cursor(0xC0);
        lcd_print_str("Cleared         ");
        delay(500);
    }
    else {
        // Add digit to buffer
        if (bufferIndex < BUFFER_SIZE - 1) {
            commandBuffer[bufferIndex] = key;
            bufferIndex++;
            commandBuffer[bufferIndex] = '\0';  // Null terminate
            
            // Display what user is typing
            place_lcd_cursor(0xC0);
            lcd_print_str("Cmd: ");
            lcd_print_str(commandBuffer);
            lcd_print_str("     ");  // Clear rest of line
        }
        else {
            // Buffer full
            place_lcd_cursor(0xC0);
            lcd_print_str("Buffer Full!    ");
            delay(500);
            clearCommandBuffer();
        }
    }
}

/**
 * @brief Execute command stored in buffer
 * 
 * Recognized Commands:
 * - "0000" : Switch to AUTO mode (sun tracking)
 * - "1XXX" : Switch to MANUAL mode, set angle to XXX (000-180)
 * - "2"    : Increment angle by 5° (MANUAL mode only)
 * - "8"    : Decrement angle by 5° (MANUAL mode only)
 * - "5"    : Return to center position (90°)
 */
void executeCommand(void)
{
    //-------------------------------------------------------------------------
    // Command: "0000" = Switch to AUTO mode
    //-------------------------------------------------------------------------
    if (strcmp(commandBuffer, "0000") == 0) {
        currentMode = MODE_AUTO;
        
        place_lcd_cursor(0x80);
        lcd_print_str("Mode: AUTO      ");
        place_lcd_cursor(0xC0);
        lcd_print_str("Sun Tracking ON ");
        delay(1000);
    }
    
    //-------------------------------------------------------------------------
    // Command: "1XXX" = MANUAL mode, set angle to XXX
    //-------------------------------------------------------------------------
    else if (commandBuffer[0] == '1' && bufferIndex == 4) {
        currentMode = MODE_MANUAL;
        
        // Extract angle from last 3 digits
        // Example: "1090" → "090" → 90
        char angleStr[4];
        angleStr[0] = commandBuffer[1];
        angleStr[1] = commandBuffer[2];
        angleStr[2] = commandBuffer[3];
        angleStr[3] = '\0';
        
        int newAngle = atoi(angleStr);
        
        // Validate angle range
        if (newAngle >= 0 && newAngle <= 180) {
            angle = newAngle;
            setAngle(angle);
            
            place_lcd_cursor(0x80);
            lcd_print_str("Mode: MANUAL    ");
            
            char display[17];
            sprintf(display, "Angle: %d deg   ", angle);
            place_lcd_cursor(0xC0);
            lcd_print_str(display);
            delay(1000);
        }
        else {
            // Invalid angle
            place_lcd_cursor(0xC0);
            lcd_print_str("Angle 0-180!    ");
            delay(1000);
        }
    }
    
    //-------------------------------------------------------------------------
    // Command: "2" = Increment angle by 5 degrees
    //-------------------------------------------------------------------------
    else if (strcmp(commandBuffer, "2") == 0) {
        if (currentMode == MODE_MANUAL) {
            angle += 5;
            if (angle > 180) angle = 180;   // Clamp to max
            setAngle(angle);
            
            char display[17];
            sprintf(display, "Angle: %d deg   ", angle);
            place_lcd_cursor(0xC0);
            lcd_print_str(display);
            delay(500);
        }
        else {
            // Must be in MANUAL mode
            place_lcd_cursor(0xC0);
            lcd_print_str("Use in MANUAL!  ");
            delay(1000);
        }
    }
    
    //-------------------------------------------------------------------------
    // Command: "8" = Decrement angle by 5 degrees
    //-------------------------------------------------------------------------
    else if (strcmp(commandBuffer, "8") == 0) {
        if (currentMode == MODE_MANUAL) {
            angle -= 5;
            if (angle < 0) angle = 0;       // Clamp to min
            setAngle(angle);
            
            char display[17];
            sprintf(display, "Angle: %d deg   ", angle);
            place_lcd_cursor(0xC0);
            lcd_print_str(display);
            delay(500);
        }
        else {
            // Must be in MANUAL mode
            place_lcd_cursor(0xC0);
            lcd_print_str("Use in MANUAL!  ");
            delay(1000);
        }
    }
    
    //-------------------------------------------------------------------------
    // Command: "5" = Return to center position (90 degrees)
    //-------------------------------------------------------------------------
    else if (strcmp(commandBuffer, "5") == 0) {
        angle = 90;
        setAngle(angle);
        
        place_lcd_cursor(0xC0);
        lcd_print_str("Center: 90 deg  ");
        delay(1000);
    }
    
    //-------------------------------------------------------------------------
    // Unknown command
    //-------------------------------------------------------------------------
    else {
        place_lcd_cursor(0xC0);
        lcd_print_str("Unknown Cmd!    ");
        delay(1000);
    }
}

/**
 * @brief Clear the command buffer
 */
void clearCommandBuffer(void)
{
    memset(commandBuffer, 0, BUFFER_SIZE);
    bufferIndex = 0;
}

/**
 * @brief Update LCD with current system status
 * 
 * Display Format:
 * 
 * AUTO Mode:
 * Line 1: "V1:X.X V2:X.X   "
 * Line 2: "V3:X.X T:XX.XC  "
 * 
 * MANUAL Mode:
 * Line 1: "V1:X.X V2:X.X   "
 * Line 2: "V3:X.X T:XX.XC  "
 */
void displayStatus(void)
{
    char line1[17], line2[17];
    
    // Format: "V1:1.2 V2:1.2   "
    sprintf(line1, "V1:%.1f V2:%.1f   ", adcVoltage1, adcVoltage2);
    
    // Format: "V3:1.2 T:25.0C  "
    sprintf(line2, "V3:%.1f T:%.1fC   ", adcVoltage3, temperature);
    
    place_lcd_cursor(0x80);
    lcd_print_str(line1);
    place_lcd_cursor(0xC0);
    lcd_print_str(line2);
}

//=============================================================================
// MAIN FUNCTION
//=============================================================================

int main(void)
{
    //-------------------------------------------------------------------------
    // INITIALIZATION PHASE
    //-------------------------------------------------------------------------
    
    // Initialize ADC for light sensors
    adcInit();
    
    //-------------------------------------------------------------------------
    // Configure Timer 4 for PWM servo control
    //-------------------------------------------------------------------------
    
    // Enable clocks
    RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;
    
    // Configure PD15 as alternate function (TIM4_CH4)
    GPIOD->MODER |= (0x2 << 2* TIM4_CH4);           // Alternate function mode
    GPIOD->AFR[1] |= (0x2 << 4* (TIM4_CH4 - 8));    // AF2 = TIM4
    
    // Configure Timer 4 Channel 4 as output
    TIM4->CCMR2 &= ~TIM_CCMR2_CC4S_0;               // CC4 configured as output
    TIM4->CCMR2 &= ~TIM_CCMR2_CC4S_1;
    
    // Configure output polarity
    TIM4->CCER |= TIM_CCER_CC4E;                    // Enable output
    TIM4->CCER &= ~(TIM_CCER_CC1NP);                // Clear
    TIM4->CCER |= TIM_CCER_CC1P;                    // Active high
    
    // Configure PWM mode 1
    TIM4->CCMR2 |= (0x6 << TIM_CCMR2_OC4M_Pos);
    
    // Configure timer period and duty cycle
    TIM4->PSC = 19;                                 // Prescaler: 16MHz / 20 = 800kHz
    TIM4->ARR = 15999;                              // Period: 800kHz / 16000 = 50Hz (20ms)
    TIM4->CCR4 = 300;                               // Initial duty cycle (0 degrees)
    
    // Enable preload
    TIM4->CCMR2 |= TIM_CCMR2_OC4PE;
    TIM4->CCMR2 &= ~TIM_CCMR2_OC4FE;
    TIM4->CR1 |= TIM_CR1_ARPE;
    
    // Configure counting mode (edge-aligned, down-counting)
    TIM4->CR1 &= ~TIM_CR1_CMS;
    TIM4->CR1 |= TIM_CR1_DIR;
    
    // Enable timer
    TIM4->CR1 |= TIM_CR1_CEN;
    
    //-------------------------------------------------------------------------
    // Initialize LCD
    //-------------------------------------------------------------------------
    LCD_port_init();
    LCD_init();
    
    //-------------------------------------------------------------------------
    // Initialize Keypad
    //-------------------------------------------------------------------------
    Keypad_Init();
    
    //-------------------------------------------------------------------------
    // Initialize System State
    //-------------------------------------------------------------------------
    currentMode = MODE_AUTO;
    clearCommandBuffer();
    angle = 90;
    setAngle(angle);
    
    //-------------------------------------------------------------------------
    // Display Startup Message
    //-------------------------------------------------------------------------
    place_lcd_cursor(0x80);
    lcd_print_str("System Ready    ");
    place_lcd_cursor(0xC0);
    lcd_print_str("Mode: AUTO      ");
    delay(2000);
    
    //=========================================================================
    // MAIN LOOP
    //=========================================================================
    
    while(1)
    {
        //---------------------------------------------------------------------
        // PHASE 1: Check for keypad input (highest priority)
        //---------------------------------------------------------------------
        char key = Keypad_GetKey();
        
        if (key != NO_KEY) {
            // Key pressed - process it
            processKeyInput(key);
        }
        
        //---------------------------------------------------------------------
        // PHASE 2: Execute mode-dependent behavior
        //---------------------------------------------------------------------
        
        if (currentMode == MODE_AUTO) {
            //=================================================================
            // AUTO MODE: Automatic Sun Tracking
            //=================================================================
            
            // Convert ADC values to voltages (Vref = 3.0V, 10-bit resolution)
            adcVoltage1 = 3.0 * (float)ADC_DATA1 / 1023.0;
            adcVoltage2 = 3.0 * (float)ADC_DATA2 / 1023.0;
            adcVoltage3 = 3.0 * (float)ADC_DATA3 / 1023.0;
            adcVoltage4 = 3.0 * (float)ADC_DATA4 / 1023.0;
            
            // Convert voltage to temperature (MCP9700A: T = (V - 0.5) / 0.01)
            temperature = (adcVoltage4 - 0.5) / 0.01;
            
            // Check if there's significant difference between sensors
            // Threshold: 0.05V (prevents jitter from noise)
            if (fabs(adcVoltage1 - adcVoltage2) > 0.05) {
                
                if (adcVoltage1 < adcVoltage2) {
                    // Sensor 2 brighter - tilt right (decrease angle)
                    angle = angle - 5;
                    if (angle < 0) {
                        angle = 0;  // Limit to minimum
                    }
                }
                else if (adcVoltage1 > adcVoltage2) {
                    // Sensor 1 brighter - tilt left (increase angle)
                    angle = angle + 5;
                    if (angle > 180) {
                        angle = 180;  // Limit to maximum
                    }
                }
                
                // Apply new angle to servo
                setAngle(angle);
            }
            
            // Update LCD display periodically (avoid flicker)
            static int displayCounter = 0;
            if (++displayCounter >= 10) {  // Update every 10 loops (500ms)
                displayStatus();
                displayCounter = 0;
            }
        }
        else if (currentMode == MODE_MANUAL) {
            //=================================================================
            // MANUAL MODE: Hold Position
            //=================================================================
            
            // Read sensors but don't act on them
            adcVoltage1 = 3.0 * (float)ADC_DATA1 / 1023.0;
            adcVoltage2 = 3.0 * (float)ADC_DATA2 / 1023.0;
            adcVoltage3 = 3.0 * (float)ADC_DATA3 / 1023.0;
            adcVoltage4 = 3.0 * (float)ADC_DATA4 / 1023.0;
            
            // Convert voltage to temperature
            temperature = (adcVoltage4 - 0.5) / 0.01;
            
            // Servo holds current position
            // Only keypad commands can change angle in this mode
            
            // Note: displayStatus() is called in executeCommand()
            // when angle changes via keypad
        }
        
        //---------------------------------------------------------------------
        // Loop delay - determines scan rate
        //---------------------------------------------------------------------
        delay(50);  // 50ms = 20 scans per second
    }
}