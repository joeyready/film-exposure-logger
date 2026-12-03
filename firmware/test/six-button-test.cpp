
#include <Arduino.h>

#define BUTTON_1 13
#define BUTTON_2 14
#define BUTTON_3 25
#define BUTTON_4 26
#define BUTTON_5 27
#define BUTTON_6 32

int lastButton1State = HIGH;
int lastButton2State = HIGH;
int lastButton3State = HIGH;
int lastButton4State = HIGH;
int lastButton5State = HIGH;
int lastButton6State = HIGH;

void setup() {
    Serial.begin(115200);

    pinMode(BUTTON_1, INPUT_PULLUP);
    pinMode(BUTTON_2, INPUT_PULLUP);
    pinMode(BUTTON_3, INPUT_PULLUP);
    pinMode(BUTTON_4, INPUT_PULLUP);
    pinMode(BUTTON_5, INPUT_PULLUP);
    pinMode(BUTTON_6, INPUT_PULLUP);

    Serial.println("FILM EXPOSURE LOGGER");
    Serial.println("BUTTON TEST READY");
}

void loop() {
    int button1State = digitalRead(BUTTON_1);
    int button2State = digitalRead(BUTTON_2);
    int button3State = digitalRead(BUTTON_3);
    int button4State = digitalRead(BUTTON_4);
    int button5State = digitalRead(BUTTON_5);
    int button6State = digitalRead(BUTTON_6);

    if (button1State == LOW && lastButton1State == HIGH) {
        Serial.println("BUTTON 1 PRESSED");
    }
    if (button2State == LOW && lastButton2State == HIGH) {
        Serial.println("BUTTON 2 PRESSED");
    }
    if (button3State == LOW && lastButton3State == HIGH) {
        Serial.println("BUTTON 3 PRESSED");
    }
    if (button4State == LOW && lastButton4State == HIGH) {
        Serial.println("BUTTON 4 PRESSED");
    }
    if (button5State == LOW && lastButton5State == HIGH) {
        Serial.println("BUTTON 5 PRESSED");
    }
    if (button6State == LOW && lastButton6State == HIGH) {
        Serial.println("BUTTON 6 PRESSED");
    }

    lastButton1State = button1State;
    lastButton2State = button2State;
    lastButton3State = button3State;
    lastButton4State = button4State;
    lastButton5State = button5State;
    lastButton6State = button6State;

    delay(20);
}
