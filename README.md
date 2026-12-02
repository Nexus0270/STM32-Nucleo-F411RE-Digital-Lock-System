# Digital Lock on STM32 Nucleo-F411RE

A keypad-operated digital lock built on an **STM32 Nucleo-F411RE** with **Mbed OS 6**. It supports PIN entry, password changes, an escalating lockout against brute-force guessing, and an automatic high-temperature unlock as a fire-safety release.

[![Watch the demo](https://img.youtube.com/vi/_QIXN4VQNWs/hqdefault.jpg)](https://youtu.be/_QIXN4VQNWs)

▶️ **Demo video:** https://youtu.be/_QIXN4VQNWs

![Complete system wiring](docs/images/wiring.jpg)

---

## Features

| Feature | How it works |
|---|---|
| **PIN entry** | 4-digit code entered on a 4×4 keypad, masked as `****` on a 16×2 LCD. `#` confirms, `*` clears. |
| **Access feedback** | Green LED and "Access Granted" on success; red LED, two beeps and "Incorrect Pass" on failure. |
| **Escalating lockout** | After 3 wrong attempts the keypad is disabled for **10 s**, then **30 s**, **60 s** and **300 s** on each further set of 3 failures. The LCD shows a live countdown. |
| **Password change** | Press `A`, enter the current password, then the new one. Verification is enforced by a finite state machine. |
| **Fire-safety unlock** | If the temperature goes above **40 °C**, the lock opens: the buzzer sounds, the LCD alternates "HIGH TEMP ALERT!" / "LOCK UNLOCKED", and the red and yellow LEDs flash. |

## Hardware

| Component | Purpose |
|---|---|
| STM32 Nucleo-F411RE | Arm Cortex-M4 @ 100 MHz, 512 KB Flash, 128 KB SRAM |
| 4×4 membrane keypad | PIN input (matrix scanned) |
| 16×2 HD44780 LCD | Prompts, masked input, countdown, alerts (4-bit mode) |
| Red / green / yellow LEDs + 1 kΩ resistors | Denied / granted / fire-alert indicators |
| Active buzzer | Key clicks, error beeps, alarm |
| Grove temperature sensor (DHT11 module) | Temperature input for the fire unlock |

<p align="center">
  <img src="docs/images/nucleo.jpg" width="45%" alt="Nucleo-F411RE board">
  <img src="docs/images/keypad.jpg" width="45%" alt="4x4 keypad connected to the board">
</p>

### Pin map

| Component | Nucleo pin | Notes |
|---|---|---|
| LCD RS, E, D4–D7 | D2–D7 | TextLCD, 4-bit mode |
| Keypad rows R0–R3 | D8–D11 | `DigitalOut`, driven high one at a time |
| Keypad columns C0–C3 | D12–D15 | `DigitalIn`, internal pull-down |
| Red LED | A0 | Access denied |
| Green LED | A1 | Access granted / unlocked |
| Buzzer | A2 | Audio feedback |
| Yellow LED | A3 | Fire alert |
| Temperature sensor | A4 | Read with `Grove_temperature` |

All parts run from the board's 3.3 V and GND rails.

## How it works

### Keypad scanning
The firmware drives one row high at a time, waits 100 µs to let the lines settle, then reads the four columns. A high column identifies the key, from `keymap[row][col]`. After each press it waits for the key to be released, which acts as debouncing. Eight GPIO pins cover all 16 keys.

### State machine
Password handling is a three-state FSM, so the password can't be changed without first verifying the current one:

```mermaid
stateDiagram-v2
    [*] --> NORMAL
    NORMAL --> NORMAL: # correct → Access Granted
    NORMAL --> NORMAL: # wrong → beep ×2 (lockout after 3)
    NORMAL --> VERIFY_OLD: A pressed
    VERIFY_OLD --> SET_NEW: # current password correct
    VERIFY_OLD --> NORMAL: # wrong → "Wrong Pass"
    SET_NEW --> NORMAL: # → password saved
```

### Program flow
Each pass of the main loop scans the keypad, checks the temperature, and then handles any key that was pressed.

![System flowchart](docs/images/flowchart.png)

Connector **A** returns to the "Enter Password:" prompt, and **B** continues the main loop.

### Lockout escalation
`wrongAttempts` counts failures. On the third, the delay `lockoutDelays[lockStage]` (`{10, 30, 60, 300}` s) runs and `lockStage` advances, staying at 300 s once it gets there. A correct password resets both counters. During the countdown the screen is redrawn once per second with a short beep.

![Lockout countdown at each stage](docs/images/lockout_grid.jpg)

### Fire-safety unlock
The sensor on A4 is read on every loop pass with `tempSensor.getTemperature()` and printed to the serial console. Above 40 °C, a 2-second alert runs (4 × 0.5 s): the buzzer is on, the green LED stays lit, the yellow and red LEDs alternate, and the LCD switches between the temperature reading and "LOCK UNLOCKED". A 1-second pause follows.

<p align="center">
  <img src="docs/images/temperature.jpg" width="30%" alt="LCD showing temperature reading">
  <img src="docs/images/incorrect.jpg" width="52%" alt="LCD showing Incorrect Pass">
</p>

## Testing

| # | Test | Result |
|---|---|---|
| 1 | Correct PIN `1234` + `#` | ✅ Green LED, "Access Granted" |
| 2 | Wrong PIN | ✅ Red LED, two beeps, "Incorrect Pass" |
| 3 | 3 wrong PINs in a row | ✅ 10 s lockout with countdown |
| 4 | Continued failures | ✅ Escalates to 30 s → 60 s → 300 s |
| 5 | `*` during entry | ✅ Input cleared |
| 6 | `A` → current PIN → new PIN `5539` | ✅ "Pass Changed!" |
| 7 | Old PIN after the change | ✅ Rejected |
| 8 | New PIN `5539` | ✅ Accepted |
| 9 | Heat applied to the sensor | ✅ Alert sequence, lock opens |

## Build and run

1. Open [Keil Studio Cloud](https://studio.keil.arm.com) and create an **Mbed OS 6** project for **NUCLEO-F411RE**.
2. Add the libraries:
   - [TextLCD](https://os.mbed.com/users/simon/code/TextLCD/) by Simon Ford
   - [Grove_temperature](https://os.mbed.com/users/MACRUM/code/Grove_temperature/) by Toyomasa Watarai
3. Replace `main.cpp` with [`src/main.cpp`](src/main.cpp).
4. Build, then flash the board by dragging the `.bin` onto the NUCLEO drive (or use the IDE's run button).
5. Wire everything as in the pin map. The default PIN is **1234**.

## Limitations and ideas for improvement

- **The password is stored in RAM**, so it resets to `1234` after a power loss. Saving it to flash or EEPROM would fix this.
- **Wrong guesses at the "Current Pass:" step don't count towards the lockout**, so that path could be brute-forced. Sharing `wrongAttempts` between both states would close it.
- **Blocking delays:** the alert sequence and lockout use `wait_us()`, so the keypad isn't scanned during them. A timer- or `EventQueue`-based design would keep input responsive.
- **No logging** of failed attempts or password changes.
- Possible extensions: a mobile app or remote monitoring, and actuating a real solenoid lock.

## Repository structure

```
├── README.md
├── src/
│   └── main.cpp          # complete firmware
└── docs/images/          # photos and flowchart
```

## Team

Built by Muhammad Eusoff Amir bin Hazri, Muhammad Hakeem bin Muhamad Ramizal and Puteri Melissa binti Mohamad Fuad.
