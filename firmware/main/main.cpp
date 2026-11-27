// main.cpp — Matter template: a single On/Off Light.
//
// On boot the device:
//   1. creates the Matter node and an On/Off Light endpoint (endpoint 1),
//   2. starts the Matter stack (WiFi on ESP32/ESP32-C6, Thread on ESP32-H2,
//      BLE for commissioning on all three),
//   3. turns the light on, then off, as a visible self-test,
//   4. prints the pairing codes if the device is not commissioned yet.
//
// After pairing, a Matter controller (Apple Home, Google Home, Home Assistant,
// chip-tool...) can switch the light; LIGHT_PIN follows the On/Off attribute.
// Hold the BOOT button for 5 s to factory-reset the Matter credentials.

#include <Arduino.h>

#include "MatterInit.h"
#include "MatterLight.h"

// ─── Pins (override with -D LIGHT_PIN=... in platformio.ini) ────────────────
#ifndef LIGHT_PIN
#ifdef RGB_BUILTIN
#define LIGHT_PIN RGB_BUILTIN   // addressable LED on the C6/H2 dev kits; digitalWrite() drives it white
#else
#define LIGHT_PIN 2             // blue LED on most ESP32 DevKit boards
#endif
#endif

#ifndef RESET_BUTTON_PIN
#define RESET_BUTTON_PIN BOOT_PIN   // BOOT button (GPIO0 on ESP32, GPIO9 on C6/H2)
#endif

static constexpr uint32_t STARTUP_ON_MS       = 1000;   // self-test: how long the light stays on
static constexpr uint32_t FACTORY_RESET_MS    = 5000;   // hold BOOT this long to decommission
static constexpr uint32_t PAIRING_REMINDER_MS = 30000;  // reprint pairing codes while unpaired

static MatterLight gLight;

static void haltWithError(const char *msg) {
    Serial.printf("FATAL: %s\n", msg);
    while (true) delay(1000);
}

void setup() {
    Serial.begin(115200);
    pinMode(LIGHT_PIN, OUTPUT);
    pinMode(RESET_BUTTON_PIN, INPUT_PULLUP);

    // The listener runs for every change of the On/Off attribute, whether it
    // comes from a controller or from gLight.setOnOff() below.
    gLight.onChange([](bool on) {
        digitalWrite(LIGHT_PIN, on ? HIGH : LOW);
        Serial.printf("Light %s\n", on ? "ON" : "OFF");
    });

    if (!MatterInit::init())        haltWithError("Matter node init failed");
    if (!gLight.begin(false))       haltWithError("Light endpoint creation failed");
    if (!MatterInit::start())       haltWithError("Matter stack start failed");

    // Startup self-test: on, then off. Each call updates the Matter attribute,
    // so a paired controller sees both changes.
    gLight.setOnOff(true);
    delay(STARTUP_ON_MS);
    gLight.setOnOff(false);

    if (!MatterInit::isCommissioned()) {
        Serial.println("Not commissioned yet. Pair with one of these codes:");
        MatterInit::printOnboardingCodes();
    }
}

void loop() {
    static uint32_t lastReminder = millis();
    static uint32_t pressedSince = 0;

    if (MatterInit::getAndClearJustCommissioned()) {
        Serial.println("Commissioned. The light can now be controlled from your Matter app.");
    }

    if (!MatterInit::isCommissioned() && millis() - lastReminder >= PAIRING_REMINDER_MS) {
        lastReminder = millis();
        MatterInit::printOnboardingCodes();
    }

    // Long-press BOOT to factory-reset (erases fabrics and reboots into pairing mode).
    if (digitalRead(RESET_BUTTON_PIN) == LOW) {
        if (pressedSince == 0) pressedSince = millis();
        if (millis() - pressedSince >= FACTORY_RESET_MS) {
            Serial.println("Factory reset...");
            MatterInit::decommission();
        }
    } else {
        pressedSince = 0;
    }

    delay(50);
}
