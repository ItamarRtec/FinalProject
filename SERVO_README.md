# Solar Panel Servo Control System

## Overview

A dual-mode servo control system for solar panel tracking on STM32F407VGTx.

- **AUTO Mode:** Automatic sun tracking using light sensors
- **MANUAL Mode:** Keypad-controlled positioning

## Files

| File | Description |
|------|-------------|
| `Servo.c` | Main application with ADC, PWM, and keypad integration |
| `Keypad.h` / `Keypad.c` | Keypad driver (required dependency) |
| `LCD.h` / `LCD.c` | LCD display driver (required dependency) |

## Hardware Connections

### Servo Motor (PWM)
```
Servo Wire    → Connection
================================
Red (Power)   → +5V External Supply
Brown (GND)   → Common Ground
Orange (PWM)  → PD15 (TIM4_CH4)
```

### Light Sensors (ADC)
```
Sensor    → STM32 Pin
=====================
Sensor 1  → PA1 (ADC CH1)
Sensor 2  → PA2 (ADC CH2)
```

### Keypad
See `KEYPAD_README.md` for full wiring.

## Operating Modes

### AUTO Mode (Default)

System automatically tracks sunlight:
1. Reads both light sensors continuously
2. Compares voltages (threshold: 0.05V)
3. Tilts toward brighter sensor (5° increments)
4. Updates every 50ms

**LCD Display:**
```
AUTO V1:2.54    
A:75 V2:2.48    
```

### MANUAL Mode

User controls servo via keypad:
- Servo holds commanded position
- Light sensors read but ignored
- Only keypad commands change angle

**LCD Display:**
```
MANUAL Ang:90   
                
```

## Keypad Commands

| Command | Action | Mode |
|---------|--------|------|
| `0000#` | Switch to AUTO mode | Any |
| `1XXX#` | Switch to MANUAL, set angle to XXX (000-180) | Any |
| `2#` | Increment angle +5° | Manual only |
| `8#` | Decrement angle -5° | Manual only |
| `5#` | Center position (90°) | Any |
| `*` | Clear command buffer | Any |

### Examples

```
Set to 45°:     Press 1, 0, 4, 5, #
Set to 90°:     Press 1, 0, 9, 0, #
Increment:      Press 2, #
Return to AUTO: Press 0, 0, 0, 0, #
```

## Technical Details

### PWM Configuration (Servo)
```
Timer:      TIM4 Channel 4
Frequency:  50 Hz (20ms period)
Prescaler:  19 (16MHz / 20 = 800kHz)
ARR:        15999 (800kHz / 16000 = 50Hz)

Angle to CCR4: (angle * 10) + 300
  0°   → CCR4 = 300  (0.375ms pulse)
  90°  → CCR4 = 1200 (1.5ms pulse)
  180° → CCR4 = 2100 (2.625ms pulse)
```

### ADC Configuration (Light Sensors)
```
Resolution:   10-bit (0-1023)
Reference:    3.0V
Channels:     CH1 (PA1), CH2 (PA2)
Mode:         Continuous scan, interrupt-driven
Sampling:     84 cycles per channel
```

### Sun Tracking Algorithm
```c
if (|V1 - V2| > 0.05V) {
    if (V1 < V2) angle -= 5;  // Tilt toward sensor 2
    if (V1 > V2) angle += 5;  // Tilt toward sensor 1
    clamp(angle, 0, 180);
    setAngle(angle);
}
```

## API Reference

### `void adcInit(void)`
Initialize ADC for dual light sensor reading with interrupts.

### `void setAngle(int angle)`
Set servo position (0-180 degrees).

### `void processKeyInput(char key)`
Process keypad input and build command buffer.

### `void executeCommand(void)`
Parse and execute command in buffer.

### `void clearCommandBuffer(void)`
Reset command buffer to empty.

### `void displayStatus(void)`
Update LCD with current mode and readings.

## Dependencies

1. **Keypad Driver** - `Keypad.h`, `Keypad.c`
2. **LCD Library** - `..\Library\LCD.h`, `..\Library\LCD.c`
   - Functions: `LCD_port_init()`, `LCD_init()`, `place_lcd_cursor()`, `lcd_print_str()`, `delay()`

## Building

Ensure all files are added to your Keil project:
- `Servo.c` (main)
- `Keypad.c`
- LCD library files

Include paths must contain the project directory.

## Troubleshooting

| Problem | Solution |
|---------|----------|
| Servo doesn't move | Check 5V power, PD15 connection |
| No sun tracking | Check PA1/PA2 sensor connections |
| Keypad not responding | Verify `Keypad_Init()` called |
| LCD blank | Check LCD library wiring and init |
| Erratic movement | Increase ADC threshold (0.05 → 0.10) |

## Safety Limits

- Angle clamped to 0-180° in code
- Servo power separate from MCU power
- 0.05V deadband prevents oscillation
