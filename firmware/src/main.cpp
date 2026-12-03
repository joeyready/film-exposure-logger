
#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>

// OLED
#define OLED_SDA 21
#define OLED_SCL 22

U8G2_SSD1309_128X64_NONAME0_F_HW_I2C display(
    U8G2_R0,
    U8X8_PIN_NONE
);

// Physical buttons
#define BUTTON_1 13
#define BUTTON_2 14
#define BUTTON_3 25
#define BUTTON_4 26
#define BUTTON_5 27
#define BUTTON_6 32

// Exposure settings
int frameNumber = 1;
int selectedSetting = 0;

const char* settings[] = {
    "SHUTTER",
    "APERTURE",
    "ISO"
};

const char* shutters[] = {
    "1/30", "1/60", "1/125",
    "1/250", "1/500", "1/1000"
};

const char* apertures[] = {
    "f/2.8", "f/4", "f/5.6",
    "f/8", "f/11", "f/16"
};

const int isoValues[] = {
    100, 200, 400, 800, 1600
};

int shutterIndex = 2;
int apertureIndex = 2;
int isoIndex = 2;

bool lastStates[6] = {
    HIGH, HIGH, HIGH, HIGH, HIGH, HIGH
};

void drawDisplay() {
    display.clearBuffer();

    // Header
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(0, 9, "FILM EXPOSURE LOGGER");
    display.drawHLine(0, 12, 128);

    // Frame number
    char frameText[20];
    sprintf(frameText, "FRAME %03d", frameNumber);

    display.setFont(u8g2_font_ncenB14_tr);
    display.drawStr(0, 31, frameText);

    // Exposure settings
    display.setFont(u8g2_font_6x10_tf);

    display.drawStr(0, 43, "SHUTTER");
    display.drawStr(47, 43, "APERTURE");
    display.drawStr(100, 43, "ISO");

    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(0, 55, shutters[shutterIndex]);
    display.drawStr(53, 55, apertures[apertureIndex]);

    char isoText[8];
    sprintf(isoText, "%d", isoValues[isoIndex]);
    display.drawStr(100, 55, isoText);

    // Selection indicator
    display.drawHLine(
        selectedSetting == 0 ? 0 :
        selectedSetting == 1 ? 53 : 100,
        57,
        selectedSetting == 0 ? 35 :
        selectedSetting == 1 ? 35 : 20
    );

    display.sendBuffer();
}

void changeSetting(int direction) {
    if (selectedSetting == 0) {
        shutterIndex += direction;
        shutterIndex = constrain(shutterIndex, 0, 5);
    }

    if (selectedSetting == 1) {
        apertureIndex += direction;
        apertureIndex = constrain(apertureIndex, 0, 5);
    }

    if (selectedSetting == 2) {
        isoIndex += direction;
        isoIndex = constrain(isoIndex, 0, 4);
    }
}

void setup() {
    Serial.begin(115200);

    pinMode(BUTTON_1, INPUT_PULLUP);
    pinMode(BUTTON_2, INPUT_PULLUP);
    pinMode(BUTTON_3, INPUT_PULLUP);
    pinMode(BUTTON_4, INPUT_PULLUP);
    pinMode(BUTTON_5, INPUT_PULLUP);
    pinMode(BUTTON_6, INPUT_PULLUP);

    Wire.begin(OLED_SDA, OLED_SCL);

    display.setI2CAddress(0x3C * 2);
    display.begin();

    drawDisplay();

    Serial.println("FILM EXPOSURE LOGGER READY");
}

void loop() {
    int pins[] = {
        BUTTON_1, BUTTON_2, BUTTON_3,
        BUTTON_4, BUTTON_5, BUTTON_6
    };

    for (int i = 0; i < 6; i++) {
        bool currentState = digitalRead(pins[i]);

        if (currentState == LOW && lastStates[i] == HIGH) {

            if (i == 0) {
                selectedSetting--;
                if (selectedSetting < 0) selectedSetting = 2;
            }

            if (i == 1) {
                selectedSetting++;
                if (selectedSetting > 2) selectedSetting = 0;
            }

            if (i == 2) {
                changeSetting(-1);
            }

            if (i == 3) {
                changeSetting(1);
            }

            if (i == 4) {
                Serial.println("SELECT PRESSED");
            }

            if (i == 5) {
                Serial.println("FRAME RECORDED");

                frameNumber++;

                Serial.print("Next frame: ");
                Serial.println(frameNumber);
            }

            drawDisplay();
        }

        lastStates[i] = currentState;
    }

    delay(20);
}
