# Keypad Driver for STM32F407VGTx

## Overview

A matrix scanning driver for the **Adafruit 3845 3x4 Keypad** on the STM32F407VGTx Discovery Board.

## Files

| File | Description |
|------|-------------|
| `Keypad.h` | Header with pin definitions and function prototypes |
| `Keypad.c` | Implementation of keypad scanning and debouncing |
| `Keypad_Test.c` | Standalone test program with LED feedback |

## Hardware Connections

```
Keypad Pin → Function → STM32 Pin
=========================================
Pin 1      → COL2     → PB1 (Input, Pull-up)
Pin 2      → ROW1     → PC0 (Output)
Pin 3      → COL1     → PB0 (Input, Pull-up)
Pin 4      → ROW4     → PC3 (Output)
Pin 5      → COL3     → PB2 (Input, Pull-up)
Pin 6      → ROW3     → PC2 (Output)
Pin 7      → ROW2     → PC1 (Output)
```

### Key Layout
```
┌─────┬─────┬─────┐
│  1  │  2  │  3  │  ← ROW1 (PC0)
├─────┼─────┼─────┤
│  4  │  5  │  6  │  ← ROW2 (PC1)
├─────┼─────┼─────┤
│  7  │  8  │  9  │  ← ROW3 (PC2)
├─────┼─────┼─────┤
│  *  │  0  │  #  │  ← ROW4 (PC3)
└─────┴─────┴─────┘
  ↑     ↑     ↑
 COL1  COL2  COL3
 PB0   PB1   PB2
```

## API Reference

### `void Keypad_Init(void)`

Initialize GPIO pins for keypad scanning.

- Enables clocks for GPIOB and GPIOC
- Configures PC0-PC3 as outputs (rows)
- Configures PB0-PB2 as inputs with pull-ups (columns)

**Call once before using other functions.**

```c
int main(void) {
    Keypad_Init();
    // ... use keypad
}
```

### `char Keypad_GetKey(void)`

Scan keypad and return pressed key.

**Returns:** `'0'`-`'9'`, `'*'`, `'#'`, or `NO_KEY` (`'\0'`)

**Note:** This is a **BLOCKING** function - waits for key release.

```c
char key = Keypad_GetKey();
if (key != NO_KEY) {
    printf("Pressed: %c\n", key);
}
```

### `uint8_t Keypad_Available(void)`

Check if any key is currently pressed (non-blocking).

**Returns:** `1` if any key pressed, `0` if no key pressed

```c
if (Keypad_Available()) {
    char key = Keypad_GetKey();  // Get which key
}
```

## Constants

| Constant | Value | Description |
|----------|-------|-------------|
| `NO_KEY` | `'\0'` | Return value when no key pressed |
| `DEBOUNCE_MS` | `50` | Debounce delay in milliseconds |
| `SCAN_DELAY_MS` | `2` | Row stabilization delay |

## How It Works

1. Set all rows HIGH (inactive)
2. Set one row LOW (active)
3. Wait for signal stabilization (2ms)
4. Check each column:
   - If column reads LOW → key pressed at [row][col]
   - Wait for key release (debouncing)
   - Return key character
5. Repeat for all rows
6. Return `NO_KEY` if nothing pressed

## Testing

Use `Keypad_Test.c` to verify hardware:

1. Build and upload `Keypad_Test.c`
2. Observe startup LED sequence
3. Press each key 1-9, *, 0, #
4. LEDs should blink corresponding patterns

| Key | LED Pattern |
|-----|-------------|
| 1-3 | Blue blinks 1-3× |
| 4-6 | Orange blinks 1-3× |
| 7-9 | Red blinks 1-3× |
| * | Rapid red flashes |
| 0 | All LEDs flash |
| # | Green stays on 500ms |

## Troubleshooting

| Problem | Solution |
|---------|----------|
| No keys detected | Check `Keypad_Init()` called, verify wiring |
| Entire row fails | Check corresponding PC0-PC3 connection |
| Entire column fails | Check corresponding PB0-PB2 connection |
| Multiple detections | Increase `DEBOUNCE_MS` in header |
