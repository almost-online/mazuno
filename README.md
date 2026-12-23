# mazuno
Arduino Uno maze game with a procedurally generated maze.

- Random maze generation for each level
- 15x13 maze on a 128x128 SH1107 I2C display
- 100-step limit for every level
- Collectible items:
  - :star: - collect every star to unlock the exit
  - :heart: - add 4 steps
- Level and total-score calculation
- Top-five score board shown after game over
- Sound effects that can be enabled or disabled
- Analog joystick or 5-button digital control

The middle joystick button (or the M button in digital mode) toggles sound. Direction buttons support immediate movement, debounce filtering, and auto-repeat when held.

# Using
- U8g2 library for SH1107 I2C display 128x128
- A 2-axis XY joystick, or a 5-button digital control module
- Piezo buzzer

  

![image](https://github.com/user-attachments/assets/04ce9575-4d35-4b29-b32e-e3587c632e11)


   Start Game | Exit unlocked
:-------------------------:|:-------------------------:
![image](https://github.com/user-attachments/assets/cc7d3fed-8caf-4516-bf1d-1268fd7119c6) | ![image](https://github.com/user-attachments/assets/279201a9-d9a5-447a-9980-0fec78df80e1)



# Wires

Display |  | UNO
--- | --- | ---
SDA | <--> | A4
SCL | <--> | A5
GND | <--> | GND
VCC | <--> | 5V



Analog joystick | | UNO
--- | --- | ---
VRY | <--> | A0
VRX | <--> | A1
SW | <--> | Optional digital pin for sound toggle
VCC | <--> | 5V
GND | <--> | GND

Digital 5-button module (default) | | UNO
--- | --- | ---
F / Up | <--> | D3
B / Down | <--> | D4
L / Left | <--> | D5
R / Right | <--> | D6
M / Middle | <--> | D7
VCC | <--> | 5V
GND | <--> | GND


Buzzer | | UNO
--- | --- | ---
GND | <--> | GND
VCC | <--> | D2

To switch input modes, change `INPUT_MODE` near the top of `mazuno.ino`:

```cpp
#define INPUT_MODE INPUT_DIGITAL
// #define INPUT_MODE INPUT_ANALOG
```

Analog pins, thresholds, joystick orientation, and the optional sound button can be configured with the constants in the input section. Digital control uses `INPUT_PULLUP`, so each button is read as pressed when it is connected to GND.




[WOKWI project](https://wokwi.com/projects/422621312997012481)

![image](https://github.com/user-attachments/assets/abe99a57-3721-4b30-a1d8-b5887e2bc1e0)


# Libs

[Maze alghorithm](https://en.wikipedia.org/wiki/Maze_generation_algorithm#Simple_algorithms)

[U8G2](https://github.com/olikraus/u8g2)


# issues
## U8G2
- [Screen contrast](https://github.com/olikraus/u8g2/issues/501#issuecomment-366543758)

## UNO R3
- max ~13x11~ 15x13 blocks due a memory limit
