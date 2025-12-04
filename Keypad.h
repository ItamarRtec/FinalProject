
//=============================================================================

#ifndef KEYPAD_H
#define KEYPAD_H

#include "stm32f4xx.h"
#include <stdint.h>

//=============================================================================
// PIN DEFINITIONS
//=============================================================================

// KEYPAD ROWS (Outputs) - Port C
#define ROW_PORT        GPIOC
#define ROW1_PIN        GPIO_PIN_0  // Keypad physical pin 2 → PC0
#define ROW2_PIN        GPIO_PIN_1  // Keypad physical pin 7 → PC1
#define ROW3_PIN        GPIO_PIN_2  // Keypad physical pin 6 → PC2
#define ROW4_PIN        GPIO_PIN_3  // Keypad physical pin 4 → PC3
#define ALL_ROWS        (ROW1_PIN | ROW2_PIN | ROW3_PIN | ROW4_PIN)

// KEYPAD COLUMNS (Inputs with Pull-ups) - Port B
#define COL_PORT        GPIOB
#define COL1_PIN        GPIO_PIN_0  // Keypad physical pin 3 → PB0
#define COL2_PIN        GPIO_PIN_1  // Keypad physical pin 1 → PB1
#define COL3_PIN        GPIO_PIN_2  // Keypad physical pin 5 → PB2

//=============================================================================
// CONSTANTS
//=============================================================================

#define NO_KEY          '\0'        // Return value when no key pressed
#define DEBOUNCE_MS     50          // Debounce delay in milliseconds
#define SCAN_DELAY_MS   2           // Row stabilization delay

//=============================================================================
// FUNCTION PROTOTYPES
//=============================================================================

/**
 * @brief Initialize keypad GPIO pins
 * @note Must be called once before using Keypad_GetKey()
 * @note Enables clocks for GPIOB and GPIOC
 * @note Configures rows as outputs, columns as inputs with pull-ups
 * @param None
 * @return None
 */
void Keypad_Init(void);

/**
 * @brief Scan keypad matrix and return pressed key
 * @note This is a BLOCKING function - waits for key release
 * @note Implements debouncing automatically
 * @param None
 * @return char - Key character ('0'-'9', '*', '#') or NO_KEY if nothing pressed
 * 
 * @example
 *   char key = Keypad_GetKey();
 *   if (key != NO_KEY) {
 *       printf("You pressed: %c\n", key);
 *   }
 */
char Keypad_GetKey(void);

/**
 * @brief Check if any key is currently pressed (non-blocking)
 * @note Does NOT debounce - just checks current state
 * @note Useful for detecting key press without waiting
 * @param None
 * @return uint8_t - 1 if any key is pressed, 0 if no key pressed
 * 
 * @example
 *   if (Keypad_Available()) {
 *       char key = Keypad_GetKey();  // Now get which key
 *   }
 */
uint8_t Keypad_Available(void);

#endif // KEYPAD_H