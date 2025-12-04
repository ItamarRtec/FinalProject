

#include "Keypad.h"

//=============================================================================
// PRIVATE VARIABLES
//=============================================================================

// Key mapping - phone-style layout
// This maps the physical button positions to characters
static const char keys[4][3] = {
    {'1', '2', '3'},  // ROW1: Top row
    {'4', '5', '6'},  // ROW2: Second row
    {'7', '8', '9'},  // ROW3: Third row
    {'*', '0', '#'}   // ROW4: Bottom row
};

//=============================================================================
// PRIVATE FUNCTION PROTOTYPES
//=============================================================================

/**
 * @brief Software delay in milliseconds
 * @param ms - Number of milliseconds to delay
 * @note Approximate delay assuming 16 MHz HSI clock
 */
static void Delay_ms(uint32_t ms);

//=============================================================================
// PUBLIC FUNCTIONS
//=============================================================================

/**
 * @brief Initialize GPIO pins for keypad scanning
 * 
 * Configures:
 * - PC0-PC3 as outputs (rows) - initially HIGH
 * - PB0-PB2 as inputs with pull-ups (columns) - read HIGH when not pressed
 * 
 * Must be called once before using Keypad_GetKey()
 */
void Keypad_Init(void)
{
    // Enable clocks for GPIO Port B and Port C
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;  // Clock for Port B (columns)
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN;  // Clock for Port C (rows)
    
    //-------------------------------------------------------------------------
    // Configure ROWS (PC0-PC3) as OUTPUTS
    //-------------------------------------------------------------------------
    
    // Clear mode bits for PC0-PC3 (bits 0-7 in MODER register)
    GPIOC->MODER &= ~(0xFF);
    
    // Set as outputs (01 binary for each pin)
    GPIOC->MODER |= (0x01 << (0*2)) |  // PC0 = output
                    (0x01 << (1*2)) |  // PC1 = output
                    (0x01 << (2*2)) |  // PC2 = output
                    (0x01 << (3*2));   // PC3 = output
    
    // Set output type to push-pull (default, but explicit is better)
    GPIOC->OTYPER &= ~(ALL_ROWS);
    
    // Set speed to low (we don't need high speed for keypad scanning)
    GPIOC->OSPEEDR &= ~(0xFF);
    
    // No pull-up or pull-down resistors on outputs
    GPIOC->PUPDR &= ~(0xFF);
    
    // Set all rows HIGH initially (idle state)
    GPIOC->ODR |= ALL_ROWS;
    
    //-------------------------------------------------------------------------
    // Configure COLUMNS (PB0-PB2) as INPUTS with PULL-UPS
    //-------------------------------------------------------------------------
    
    // Clear mode bits for PB0-PB2 (input mode = 00)
    GPIOB->MODER &= ~((0x3 << (0*2)) |  // PB0
                      (0x3 << (1*2)) |  // PB1
                      (0x3 << (2*2)));  // PB2
    
    // Configure pull-up resistors (01 = pull-up)
    GPIOB->PUPDR &= ~((0x3 << (0*2)) |  // Clear PB0 pull bits
                      (0x3 << (1*2)) |  // Clear PB1 pull bits
                      (0x3 << (2*2)));  // Clear PB2 pull bits
    
    GPIOB->PUPDR |= (0x01 << (0*2)) |   // PB0 pull-up enabled
                    (0x01 << (1*2)) |   // PB1 pull-up enabled
                    (0x01 << (2*2));    // PB2 pull-up enabled
}

/**
 * @brief Scan keypad matrix and return pressed key
 * 
 * Algorithm:
 * 1. For each row (0-3):
 *    a. Set all rows HIGH
 *    b. Set current row LOW
 *    c. Wait for signal stabilization
 *    d. Check each column
 *       - If column reads LOW, key is pressed at [row][col]
 *       - Wait for key release (debouncing)
 *       - Return the key character
 * 2. If no key found, return NO_KEY
 * 
 * @return char - Key character or NO_KEY if nothing pressed
 * 
 * @note This function BLOCKS until key is released (for debouncing)
 * @note Debounce time is DEBOUNCE_MS (typically 50ms)
 */
char Keypad_GetKey(void)
{
    // Array of row pins for easy iteration
    uint16_t rows[4] = {ROW1_PIN, ROW2_PIN, ROW3_PIN, ROW4_PIN};
    
    // Array of column pins for easy iteration
    uint16_t cols[3] = {COL1_PIN, COL2_PIN, COL3_PIN};
    
    // Scan each row
    for (int row = 0; row < 4; row++)
    {
        // Step 1: Set ALL rows HIGH
        GPIOC->ODR |= ALL_ROWS;
        
        // Step 2: Set CURRENT row LOW (active row)
        GPIOC->ODR &= ~rows[row];
        
        // Step 3: Wait for signal to stabilize
        // When we change a row from HIGH to LOW, the electrical signal
        // takes a few microseconds to propagate through the circuit
        Delay_ms(SCAN_DELAY_MS);
        
        // Step 4: Check each column in this row
        for (int col = 0; col < 3; col++)
        {
            // Read column pin
            // If LOW (0), it means:
            // - Current row is LOW (we set it)
            // - This column is connected to this row (button pressed)
            // - Current flows: Row (LOW) → Button → Column → Ground
            if ((GPIOB->IDR & cols[col]) == 0)
            {
                // Key detected at position [row][col]
                
                // DEBOUNCING: Wait for user to release the key
                // This prevents counting one press as multiple presses
                // due to mechanical switch bounce
                while((GPIOB->IDR & cols[col]) == 0)
                {
                    Delay_ms(10);  // Check every 10ms
                }
                
                // Additional debounce delay AFTER release
                // This ensures switch has fully settled
                Delay_ms(DEBOUNCE_MS);
                
                // Return the character at this position
                return keys[row][col];
            }
        }
    }
    
    // No key was pressed
    return NO_KEY;
}

/**
 * @brief Check if any key is currently pressed (non-blocking)
 * 
 * Similar to Keypad_GetKey() but:
 * - Does NOT wait for key release
 * - Does NOT debounce
 * - Returns immediately with yes/no answer
 * 
 * Useful for checking if user is pressing anything without blocking
 * 
 * @return uint8_t - 1 if any key pressed, 0 if no key pressed
 * 
 * @note Does NOT tell you WHICH key is pressed
 * @note Does NOT debounce - may give false positives during bounce
 */
uint8_t Keypad_Available(void)
{
    uint16_t rows[4] = {ROW1_PIN, ROW2_PIN, ROW3_PIN, ROW4_PIN};
    uint16_t cols[3] = {COL1_PIN, COL2_PIN, COL3_PIN};
    
    // Quick scan - just check if anything is pressed
    for (int row = 0; row < 4; row++)
    {
        GPIOC->ODR |= ALL_ROWS;        // All rows HIGH
        GPIOC->ODR &= ~rows[row];      // Current row LOW
        Delay_ms(1);                   // Brief stabilization
        
        // Check all columns
        for (int col = 0; col < 3; col++)
        {
            if ((GPIOB->IDR & cols[col]) == 0)
            {
                return 1;  // Something is pressed
            }
        }
    }
    
    return 0;  // Nothing pressed
}

//=============================================================================
// PRIVATE FUNCTIONS
//=============================================================================

/**
 * @brief Simple software delay in milliseconds
 * 
 * @param ms - Number of milliseconds to delay
 * 
 * @note This is an approximate delay based on:
 *       - 16 MHz HSI internal oscillator (default STM32F4 clock)
 *       - Empirically determined loop count
 *       - Not cycle-accurate but sufficient for keypad timing
 * 
 * @warning If you change system clock frequency, this delay will be affected
 *          For precise timing, use hardware timers instead
 */
static void Delay_ms(uint32_t ms)
{
    // Each iteration takes approximately 1/4000 of a millisecond at 16 MHz
    // So: ms * 4000 iterations ≈ ms milliseconds
    // This is NOT exact but close enough for debouncing
    for(uint32_t i = 0; i < ms * 4000; i++)
    {
        __NOP();  // No Operation - just waste CPU cycles
    }
}