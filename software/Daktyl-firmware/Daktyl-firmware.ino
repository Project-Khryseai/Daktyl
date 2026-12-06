#include <ESP32BLECombo.h>
#include "Daktyl-hardware.h"

ESP32BLECombo ble;
DaktylHardware hw;

void setup() {
    Serial.begin(115200);
    delay(2000); 

    hw.begin();
    // hw.calibrateLadder(); // Uncomment when you want to run calibration

    ESP32BLEComboConfig cfg;
    cfg.mode = ESP32BLEComboMode::KEYBOARD_MOUSE;
    cfg.deviceName = "Daktyl";
    cfg.manufacturer = "Pneuma";
    cfg.batteryLevel = 100;
    cfg.appearance = ESP32BLEComboAppearance::AUTO;
    
    ble.begin(cfg);
}

void loop() {
    hw.update();

    if (ble.isConnected()) {
        // --- RELATIVE MOUSE TRACKING ---
        static float remainderX = 0.0;
        static float remainderY = 0.0;
        const float SENSITIVITY = 0.35; 

        if (hw.justTouched) {
            remainderX = 0.0;
            remainderY = 0.0;
        }

        if (hw.deltaX != 0 || hw.deltaY != 0) {
            float calcX = (hw.deltaX * SENSITIVITY) + remainderX;
            float calcY = (hw.deltaY * SENSITIVITY) + remainderY;

            int outX = (int)calcX;
            int outY = (int)calcY;

            remainderX = calcX - outX;
            remainderY = calcY - outY;

            outX = constrain(outX, -127, 127);
            outY = constrain(outY, -127, 127);

            if (outX != 0 || outY != 0) {
                ble.mouseMove((int8_t)outX, (int8_t)outY);
            }
        }
        
       // --- CLICKS ---
        if (hw.justTapped) ble.mouseClick(ESP32BLECombo::MOUSE_LEFT);
        if (hw.justTwoFingerTapped) ble.mouseClick(ESP32BLECombo::MOUSE_RIGHT);
        
        static bool lastJoySw = false;
        if (hw.joySwDown && !lastJoySw) ble.mouseClick(ESP32BLECombo::MOUSE_MIDDLE);
        lastJoySw = hw.joySwDown;

        // ==================================================
        // --- JOYSTICK TO SCROLL LOGIC (DUAL AXIS) ---
        // ==================================================
        static float scrollRemainderV = 0.0;
        static float scrollRemainderH = 0.0;
        
        const int JOY_DEADZONE = 400;  
        const float SCROLL_SENSITIVITY = 0.003; 

        int deflectionX = hw.joyX - hw.joyCenterX;
        int deflectionY = hw.joyY - hw.joyCenterY;

        if (abs(deflectionX) < JOY_DEADZONE) {
            deflectionX = 0;
            scrollRemainderH = 0.0; 
        }
        
        if (abs(deflectionY) < JOY_DEADZONE) {
            deflectionY = 0;
            scrollRemainderV = 0.0; 
        }

        // Handle Vertical Scroll
        if (deflectionY != 0) {
            float calcScrollV = (deflectionY * SCROLL_SENSITIVITY) + scrollRemainderV;
            int outScrollV = (int)calcScrollV;
            scrollRemainderV = calcScrollV - outScrollV;

            if (outScrollV != 0) {
                ble.mouseScroll((int8_t)outScrollV);
            }
        }

        // Handle Horizontal Scroll
        if (deflectionX != 0) {
            float calcScrollH = (deflectionX * SCROLL_SENSITIVITY) + scrollRemainderH;
            int outScrollH = (int)calcScrollH;
            scrollRemainderH = calcScrollH - outScrollH;

            if (outScrollH != 0) {
                ble.mouseHScroll((int8_t)outScrollH);
            }
        }


        
    }
}