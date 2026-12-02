#include "mbed.h"
#include "TextLCD.h"
#include <cstring>
#include "Grove_temperature.h"

DigitalOut yellowLED(A3); // Example pin, adjust if needed
Grove_temperature tempSensor(A4); // A4 for AnalogIn on Grove temp

// === LCD Setup ===
// rs, e, d4, d5, d6, d7
TextLCD lcd(D2, D3, D4, D5, D6, D7, TextLCD::LCD16x2);

// === Keypad Setup ===
DigitalOut rowPins[4] = { D8, D9, D10, D11 };
DigitalIn  colPins[4] = { D12, D13, D14, D15 };

// === Output Devices ===
DigitalOut redLED(A0);
DigitalOut greenLED(A1);
DigitalOut buzzer(A2);

// === Password Storage ===
char correctPassword[5] = "1234";
char inputPassword[5] = {0};
int passIndex = 0;
int wrongAttempts = 0;
int lockStage = 0;
int lockoutDelays[] = {10, 30, 60, 300};

// === Keypad Map ===
char keymap[4][4] = {
    {'1','2','3','A'},
    {'4','5','6','B'},
    {'7','8','9','C'},
    {'*','0','#','D'}
};

// === State Management ===
enum State {
    NORMAL,
    VERIFY_OLD,
    SET_NEW
};
State currentState = NORMAL;

// === Functions ===
void resetSystem() {
    redLED = 0;
    greenLED = 0;
    buzzer = 0;
    lcd.cls();
    lcd.locate(0, 0);
    lcd.printf("Enter Password:");
    passIndex = 0;
    memset(inputPassword, 0, sizeof(inputPassword));
    currentState = NORMAL;
}

void lockoutDelay(int seconds) {
    for (int i = seconds; i > 0; i--) {
        lcd.cls();
        lcd.locate(0, 0);
        lcd.printf("Try again after");
        lcd.locate(0, 1);
        lcd.printf("%2d seconds", i);

        buzzer = 1;
        wait_us(100000); // Beep 100ms
        buzzer = 0;

        wait_us(900000); // Remaining time for 1 second
    }
    resetSystem();
}

char scanKeypad() {
    for (int row = 0; row < 4; row++) {
        for (int i = 0; i < 4; i++) {
            rowPins[i] = (i == row);
        }

        wait_us(100); // Debounce

        for (int col = 0; col < 4; col++) {
            if (colPins[col].read()) {
                return keymap[row][col];
            }
        }
    }
    return '\0';
}

// === Main Program ===
int main() {
    for (int i = 0; i < 4; i++) {
        colPins[i].mode(PullDown);
    }

    resetSystem();

    while (true) {
        char key = scanKeypad();

        // === Temperature Monitoring ===
        float currentTemp = tempSensor.getTemperature();
        printf("Current Temperature: %.2f C\n", currentTemp);
        if (currentTemp > 40.0f) {
            // Start 2-second alert sequence (4 x 0.5s intervals)

            buzzer = 1;
            for (int i = 0; i < 4; i++) {
                if (i % 2 == 0) {
                    yellowLED = 1;
                    greenLED = 1;
                    redLED = 0;
                    lcd.cls();
                    lcd.printf("HIGH TEMP ALERT!");
                    lcd.locate(0, 1);
                    lcd.printf("%.2f Celsius", currentTemp);
                } else {
                    yellowLED = 0;
                    redLED = 1;
                    greenLED = 1;
                    lcd.cls();
                    lcd.printf("HIGH TEMP ALERT!");
                    lcd.locate(0, 1);
                    lcd.printf("LOCK UNLOCKED");
                }
                wait_us(500000); // 0.5s interval
            }
            // End of 2s alert
            yellowLED = 0;
            redLED = 0;
            buzzer = 0;
            wait_us(1000000); // 1s delay
        }

        if (key != '\0') {
            // Beep on key press
            buzzer = 1;
            wait_us(100000);
            buzzer = 0;

            if (key == '#') {
                inputPassword[passIndex] = '\0';

                if (currentState == NORMAL) {
                    lcd.cls();
                    if (strcmp(inputPassword, correctPassword) == 0) {
                        greenLED = 1;
                        lcd.printf("Access Granted");
                        wrongAttempts = 0;
                        lockStage = 0;
                        wait_us(100000);
                        buzzer = 0;
                        wait_us(100000);
                        buzzer = 1;
                        wait_us(200000);
                        buzzer = 0;
                    } else {
                        redLED = 1;
                        lcd.printf("Incorrect Pass");

                        for (int i = 0; i < 2; i++) {
                            buzzer = 1;
                            redLED = 1;
                            wait_us(500000);
                            buzzer = 0;
                            redLED = 0;
                            wait_us(500000);
                        }

                        wrongAttempts++;
                        if (wrongAttempts >= 3) {
                            int delaySeconds = lockoutDelays[lockStage];
                            if (lockStage < 3) lockStage++;
                            wrongAttempts = 0;
                            lockoutDelay(delaySeconds);
                        }
                    }
                    wait_us(2000000);
                    resetSystem();

                } else if (currentState == VERIFY_OLD) {
                    if (strcmp(inputPassword, correctPassword) == 0) {
                        lcd.cls();
                        lcd.printf("New Pass:");
                        currentState = SET_NEW;
                        passIndex = 0;
                        memset(inputPassword, 0, sizeof(inputPassword));
                    } else {
                        lcd.cls();
                        lcd.printf("Wrong Pass");
                        for (int i = 0; i < 2; i++) {
                            buzzer = 1;
                            redLED = 1;
                            wait_us(500000);
                            buzzer = 0;
                            redLED = 0;
                            wait_us(500000);
                        }
                        wait_us(2000000);
                        resetSystem();
                    }

                } else if (currentState == SET_NEW) {
                    inputPassword[passIndex] = '\0';
                    strcpy(correctPassword, inputPassword);
                    lcd.cls();
                    lcd.printf("Pass Changed!");
                    wait_us(2000000);
                    resetSystem();
                }

            } else if (key == '*') {
                resetSystem();

            } else if (key == 'A' && currentState == NORMAL) {
                lcd.cls();
                lcd.printf("Current Pass:");
                currentState = VERIFY_OLD;
                passIndex = 0;
                memset(inputPassword, 0, sizeof(inputPassword));

            } else if (passIndex < 4) {
                inputPassword[passIndex++] = key;
                lcd.locate(0, 1);
                for (int i = 0; i < passIndex; i++) {
                    lcd.putc('*');
                }
            }

            while (scanKeypad() != '\0'); // Wait for release
        }
    }
}
