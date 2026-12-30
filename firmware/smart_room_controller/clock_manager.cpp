#include "clock_manager.h"
#include "config.h"
#include <Arduino.h>
#include <TM1637Display.h>
#include <time.h>

static TM1637Display s_display(PIN_TM1637_CLK, PIN_TM1637_DIO);

static const uint8_t SEG_DASHES[4] = {
    SEG_G, SEG_G, SEG_G, SEG_G
};

void ClockManager::begin() {
    configTzTime(IST_TZ_POSIX, "pool.ntp.org", "time.nist.gov");
    s_display.setBrightness(CLOCK_BRIGHTNESS_DAY, true);
    s_display.setSegments(SEG_DASHES);
    lastBrightness_ = CLOCK_BRIGHTNESS_DAY;
    lastSynced_     = false;
}

void ClockManager::update() {
    const uint32_t nowMs   = millis();
    const bool     colonOn = CLOCK_BLINK_COLON ? (((nowMs / CLOCK_COLON_BLINK_MS) % 2U) == 0U) : true;

    struct tm timeinfo{};
    const bool synced = getLocalTime(&timeinfo, 0) && (timeinfo.tm_year >= (2024 - 1900));

    if (!synced) {
        if (lastSynced_ || lastColonOn_ != colonOn) {
            lastSynced_  = false;
            lastColonOn_ = colonOn;
            s_display.setBrightness(CLOCK_BRIGHTNESS_DAY, true);
            uint8_t segs[4] = { SEG_G, static_cast<uint8_t>(SEG_G | (colonOn ? 0x80 : 0x00)), SEG_G, SEG_G };
            s_display.setSegments(segs);
        }
        return;
    }

    // 06:00–20:59 -> brightness 4, 21:00–05:59 -> brightness 1
    const uint8_t hour24 = static_cast<uint8_t>(timeinfo.tm_hour);
    const uint8_t targetBrightness =
        (hour24 >= CLOCK_DAY_START_HOUR && hour24 < CLOCK_NIGHT_START_HOUR)
            ? CLOCK_BRIGHTNESS_DAY
            : CLOCK_BRIGHTNESS_NIGHT;

    // Convert to 12-hour format (1..12)
    uint8_t hour12 = hour24 % 12U;
    if (hour12 == 0U) {
        hour12 = 12U;
    }
    const uint16_t hhmm = static_cast<uint16_t>(hour12 * 100U + timeinfo.tm_min);

    if (lastSynced_ &&
        hhmm == lastDisplayedHhmm_ &&
        colonOn == lastColonOn_ &&
        targetBrightness == lastBrightness_) {
        return;
    }

    if (targetBrightness != lastBrightness_) {
        s_display.setBrightness(targetBrightness, true);
        lastBrightness_ = targetBrightness;
    }

    // Show 12-hr time without leading zero on single-digit hours (e.g. " 1:05", "12:30")
    s_display.showNumberDecEx(hhmm, colonOn ? 0x40 : 0x00, false);

    lastSynced_        = true;
    lastDisplayedHhmm_ = hhmm;
    lastColonOn_       = colonOn;
}
