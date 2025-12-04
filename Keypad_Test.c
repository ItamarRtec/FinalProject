

#include "stm32f4xx.h"
#include <stdint.h>

//=============================================================================
// PIN DEFINITIONS - Adafruit 3845 Keypad
//=============================================================================

// KEYPAD ROWS (Outputs) - Port C
#define ROW_PORT        GPIOC
#define ROW1_PIN        GPIO_PIN_0  // Physical Pin 2 on keypad
#define ROW2_PIN        GPIO_PIN_1  // Physical Pin 7 on keypad
#define ROW3_PIN        GPIO_PIN_2  // Physical Pin 6 on keypad
#define ROW4_PIN        GPIO_PIN_3  // Physical Pin 4 on keypad
#define ALL_ROWS        (ROW1_PIN | ROW2_PIN | ROW3_PIN | ROW4_PIN)

// KEYPAD COLUMNS (Inputs with Pull-ups) - Port B
#define COL_PORT        GPIOB
#define COL1_PIN        GPIO_PIN_0  // Physical Pin 3 on keypad
#define COL2_PIN        GPIO_PIN_1  // Physical Pin 1 on keypad
#define COL3_PIN        GPIO_PIN_2  // Physical Pin 5 on keypad

// LEDs for Feedback (Discovery Board) - Port D
#define LED_PORT        GPIOD
#define LED_GREEN       GPIO_PIN_12
#define LED_ORANGE      GPIO_PIN_13
#define LED_RED         GPIO_PIN_14
#define LED_BLUE        GPIO_PIN_15
#define ALL_LEDS        (LED_GREEN | LED_ORANGE | LED_RED | LED_BLUE)

//=============================================================================
// FUNCTION PROTOTYPES
//=============================================================================
void System_Init(void);
void Keypad_Init(void);
void LED_Init(void);
char Keypad_Scan(void);
void Delay_ms(uint32_t ms);
void Blink_LED(uint16_t led_pin, uint8_t times);
void Display_Key_Pattern(char key);
void Startup_Sequence(void);

//=============================================================================
// MAIN FUNCTION
//=============================================================================

int main(void)
{
    // Initialize system
    System_Init();
    Keypad_Init();
    LED_Init();
    
    // Startup sequence to confirm system is ready
    Startup_Sequence();
    
    // Main loop - continuously scan keypad
    char key;
    
    while(1)
    {
        key = Keypad_Scan();
        
        if (key != '\0') {
            // Key detected! Show feedback
            Display_Key_Pattern(key);
        }
        
        // Scan rate: 100ms (10 times per second)
        Delay_ms(100);
    }
}

//=============================================================================
// INITIALIZATION FUNCTIONS
//=============================================================================

void System_Init(void)
{
    // Enable clocks for GPIO ports
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;  // Port B (keypad columns)
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN;  // Port C (keypad rows)
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;  // Port D (LEDs)
}

void Keypad_Init(void)
{
    // Configure ROWS (PC0-PC3) as outputs
    // Clear mode bits for PC0-PC3 (bits 0-7 in MODER)
    GPIOC->MODER &= ~(0xFF);
    // Set as outputs (01 for each pin)
    GPIOC->MODER |= (0x01 << (0*2)) |  // PC0
                    (0x01 << (1*2)) |  // PC1
                    (0x01 << (2*2)) |  // PC2
                    (0x01 << (3*2));   // PC3
    
    // Set as push-pull output type
    GPIOC->OTYPER &= ~(ALL_ROWS);
    
    // Set speed to low
    GPIOC->OSPEEDR &= ~(0xFF);
    
    // No pull-up/pull-down
    GPIOC->PUPDR &= ~(0xFF);
    
    // Set all rows HIGH initially
    GPIOC->ODR |= ALL_ROWS;
    
    // Configure COLUMNS (PB0-PB2) as inputs with pull-ups
    // Clear mode bits (input = 00)
    GPIOB->MODER &= ~((0x3 << (0*2)) | (0x3 << (1*2)) | (0x3 << (2*2)));
    
    // Set pull-ups (01 for each pin)
    GPIOB->PUPDR &= ~((0x3 << (0*2)) | (0x3 << (1*2)) | (0x3 << (2*2)));
    GPIOB->PUPDR |= (0x01 << (0*2)) |  // PB0 pull-up
                    (0x01 << (1*2)) |  // PB1 pull-up
                    (0x01 << (2*2));   // PB2 pull-up
}

void LED_Init(void)
{
    // Configure LEDs (PD12-PD15) as outputs
    // Clear mode bits (bits 24-31)
    GPIOD->MODER &= ~(0xFF000000);
    // Set as outputs (01)
    GPIOD->MODER |= 0x55000000;
    
    // Push-pull output type
    GPIOD->OTYPER &= ~(ALL_LEDS);
    
    // High speed
    GPIOD->OSPEEDR |= 0xFF000000;
    
    // Turn off all LEDs initially
    GPIOD->ODR &= ~(ALL_LEDS);
}

//=============================================================================
// KEYPAD SCANNING FUNCTION
//=============================================================================

char Keypad_Scan(void)
{
    // Key mapping - phone layout
    char keys[4][3] = {
        {'1', '2', '3'},  // ROW1
        {'4', '5', '6'},  // ROW2
        {'7', '8', '9'},  // ROW3
        {'*', '0', '#'}   // ROW4
    };
    
    // Row pins array
    uint16_t rows[4] = {ROW1_PIN, ROW2_PIN, ROW3_PIN, ROW4_PIN};
    
    // Column pins array
    uint16_t cols[3] = {COL1_PIN, COL2_PIN, COL3_PIN};
    
    // Scan each row
    for (int row = 0; row < 4; row++)
    {
        // Step 1: Set all rows HIGH
        GPIOC->ODR |= ALL_ROWS;
        
        // Step 2: Set current row LOW
        GPIOC->ODR &= ~rows[row];
        
        // Step 3: Wait for signal to stabilize
        Delay_ms(2);
        
        // Step 4: Check each column
        for (int col = 0; col < 3; col++)
        {
            // Read column - if LOW, key is pressed
            if ((GPIOB->IDR & cols[col]) == 0)
            {
                // Key detected at [row][col]
                
                // Debounce: Wait for key release
                while((GPIOB->IDR & cols[col]) == 0)
                {
                    Delay_ms(10);
                }
                
                // Additional debounce delay after release
                Delay_ms(50);
                
                // Return the key character
                return keys[row][col];
            }
        }
    }
    
    // No key pressed
    return '\0';
}

//=============================================================================
// LED FEEDBACK FUNCTIONS
//=============================================================================

void Display_Key_Pattern(char key)
{
    // Always toggle green LED to show ANY keypress detected
    GPIOD->ODR ^= LED_GREEN;
    
    // Key-specific patterns
    switch(key)
    {
        case '1':
            Blink_LED(LED_BLUE, 1);
            break;
            
        case '2':
            Blink_LED(LED_BLUE, 2);
            break;
            
        case '3':
            Blink_LED(LED_BLUE, 3);
            break;
            
        case '4':
            Blink_LED(LED_ORANGE, 1);
            break;
            
        case '5':
            Blink_LED(LED_ORANGE, 2);
            break;
            
        case '6':
            Blink_LED(LED_ORANGE, 3);
            break;
            
        case '7':
            Blink_LED(LED_RED, 1);
            break;
            
        case '8':
            Blink_LED(LED_RED, 2);
            break;
            
        case '9':
            Blink_LED(LED_RED, 3);
            break;
            
        case '*':
            // Rapid red flashes
            for(int i = 0; i < 5; i++) {
                GPIOD->ODR ^= LED_RED;
                Delay_ms(50);
            }
            GPIOD->ODR &= ~LED_RED;  // Ensure off
            break;
            
        case '0':
            // All LEDs flash together
            GPIOD->ODR |= (LED_BLUE | LED_ORANGE | LED_RED);
            Delay_ms(300);
            GPIOD->ODR &= ~(LED_BLUE | LED_ORANGE | LED_RED);
            break;
            
        case '#':
            // Green LED stays on for 500ms
            GPIOD->ODR |= LED_GREEN;
            Delay_ms(500);
            GPIOD->ODR &= ~LED_GREEN;
            break;
            
        default:
            // Unknown key - shouldn't happen
            break;
    }
}

void Blink_LED(uint16_t led_pin, uint8_t times)
{
    for(uint8_t i = 0; i < times; i++)
    {
        GPIOD->ODR |= led_pin;      // LED ON
        Delay_ms(150);
        GPIOD->ODR &= ~led_pin;     // LED OFF
        Delay_ms(150);
    }
}

void Startup_Sequence(void)
{
    // Blink each LED in sequence to show system initialized
    
    // Green LED - 2 blinks
    Blink_LED(LED_GREEN, 2);
    Delay_ms(200);
    
    // Orange LED - 2 blinks
    Blink_LED(LED_ORANGE, 2);
    Delay_ms(200);
    
    // Red LED - 2 blinks
    Blink_LED(LED_RED, 2);
    Delay_ms(200);
    
    // Blue LED - 2 blinks
    Blink_LED(LED_BLUE, 2);
    Delay_ms(200);
    
    // All LEDs ON together
    GPIOD->ODR |= ALL_LEDS;
    Delay_ms(500);
    
    // All LEDs OFF
    GPIOD->ODR &= ~ALL_LEDS;
    Delay_ms(500);
    
    // System ready!
}

//=============================================================================
// UTILITY FUNCTIONS
//=============================================================================

void Delay_ms(uint32_t ms)
{
    // Simple software delay
    // Approximate delay at 16 MHz (HSI default)
    // Adjust multiplier if using different clock speed
    for(uint32_t i = 0; i < ms * 4000; i++)
    {
        __NOP();  // No operation - just waste CPU cycles
    }
}