#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "PS4Trackpad.h"

// ISRs must be global. We declare them inline to avoid compilation errors in headers.
inline volatile int32_t enc1_pos = 0;
inline volatile int32_t enc2_pos = 0;

void IRAM_ATTR isr_enc1() {
    if (digitalRead(25) != digitalRead(26)) enc1_pos++; else enc1_pos--;
}

void IRAM_ATTR isr_enc2() {
    if (digitalRead(27) != digitalRead(32)) enc2_pos++; else enc2_pos--;
}

class DaktylHardware {
private:
    const int PIN_SDA = 21, PIN_SCL = 22;
    const int PIN_JOY_X = 35, PIN_JOY_Y = 34, PIN_JOY_SW = 36;
    const int PIN_LADDER = 39;
    const int PIN_ENC1_A = 25, PIN_ENC1_B = 26, PIN_ENC1_SW = 23;
    const int PIN_ENC2_A = 27, PIN_ENC2_B = 32, PIN_ENC2_SW = 33;
    const int PIN_RGB1_R = 13, PIN_RGB1_G = 14, PIN_RGB1_B = 16;
    const int PIN_PIEZO = 4;

    PS4Trackpad trackpad;
    int ladderThresholds[5] = {0, 0, 0, 0, 0}; 

public:
    int touchX = 0, touchY = 0, deltaX = 0, deltaY = 0;
    bool isTouching = false, justTouched = false, justTapped = false, justTwoFingerTapped = false;
    
    int joyX = 0, joyY = 0;
    bool joySwDown = false;

    int joyCenterX = 2048;
    int joyCenterY = 2048;
    
    int enc1Pos = 0, enc2Pos = 0;
    bool enc1SwDown = false, enc2SwDown = false;
    
    int activeLadderButton = -1; 


    void begin() {
        pinMode(PIN_JOY_SW, INPUT);
        pinMode(PIN_ENC1_A, INPUT_PULLUP); pinMode(PIN_ENC1_B, INPUT_PULLUP); pinMode(PIN_ENC1_SW, INPUT_PULLUP);
        pinMode(PIN_ENC2_A, INPUT_PULLUP); pinMode(PIN_ENC2_B, INPUT_PULLUP); pinMode(PIN_ENC2_SW, INPUT_PULLUP);

        attachInterrupt(digitalPinToInterrupt(PIN_ENC1_A), isr_enc1, CHANGE);
        attachInterrupt(digitalPinToInterrupt(PIN_ENC2_A), isr_enc2, CHANGE);

        ledcAttach(PIN_RGB1_R, 5000, 8);
        ledcAttach(PIN_RGB1_G, 5000, 8);
        ledcAttach(PIN_RGB1_B, 5000, 8);
        ledcAttach(PIN_PIEZO, 2000, 8);
        setLED(0, 0, 0); 

        trackpad.begin(PIN_SDA, PIN_SCL);
        analogReadResolution(12);

        long sumX = 0, sumY = 0;
        for(int i = 0; i < 20; i++) {
            sumX += analogRead(PIN_JOY_X);
            sumY += analogRead(PIN_JOY_Y);
            delay(10);
        }
        joyCenterX = sumX / 20;
        joyCenterY = sumY / 20;
    }

    void update() {
        trackpad.read();
        isTouching = (trackpad.getTouchCount() > 0);
        justTouched = trackpad.justPressed(0);

        if (isTouching) {
            touchX = trackpad.getX(0);
            touchY = trackpad.getY(0);
            if (justTouched) {
                deltaX = 0; deltaY = 0;
            } else {
                deltaX = trackpad.getDeltaX(0);
                deltaY = trackpad.getDeltaY(0);
            }
        } else {
            deltaX = 0; deltaY = 0;
        }
        justTapped = trackpad.justTapped();
        justTwoFingerTapped = trackpad.justTwoFingerTapped();

        joyX = analogRead(PIN_JOY_X);
        joyY = analogRead(PIN_JOY_Y);
        joySwDown = (digitalRead(PIN_JOY_SW) == HIGH);

        enc1SwDown = (digitalRead(PIN_ENC1_SW) == LOW);
        enc2SwDown = (digitalRead(PIN_ENC2_SW) == LOW);
        enc1Pos = enc1_pos;
        enc2Pos = enc2_pos;

        int rawLadder = analogRead(PIN_LADDER);
        activeLadderButton = -1;
        if (rawLadder > 100) {
            for (int i = 0; i < 5; i++) {
                if (ladderThresholds[i] != 0 && abs(rawLadder - ladderThresholds[i]) < 200) {
                    activeLadderButton = i;
                    break;
                }
            }
        }
    }

    void setLED(uint8_t r, uint8_t g, uint8_t b) {
        ledcWrite(PIN_RGB1_R, r); ledcWrite(PIN_RGB1_G, g); ledcWrite(PIN_RGB1_B, b);
    }
    
    void calibrateLadder() {
        Serial.println("--- STARTING LADDER CALIBRATION ---");
        for (int i = 0; i < 5; i++) {
            Serial.printf("Press and hold Tactile Button %d...\n", i + 1);
            int stableValue = 0;
            while (analogRead(PIN_LADDER) < 100) { delay(10); }
            delay(100); 
            for(int j=0; j<10; j++) { stableValue += analogRead(PIN_LADDER); delay(10); }
            stableValue /= 10;
            ladderThresholds[i] = stableValue;
            Serial.printf("Button %d recorded at ADC: %d\n", i + 1, stableValue);
            Serial.println("Release button...");
            while (analogRead(PIN_LADDER) > 100) { delay(10); }
            delay(200); 
        }
        Serial.println("--- CALIBRATION COMPLETE ---");
    }
};