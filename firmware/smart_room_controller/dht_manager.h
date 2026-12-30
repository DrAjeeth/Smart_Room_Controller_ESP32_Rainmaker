#ifndef DHT_MANAGER_H
#define DHT_MANAGER_H

#include <stdint.h>

class DhtManager {
public:
    void begin();
    bool update(float& outTempC, float& outHumidityPct); // Returns true when new valid data should be reported

private:
    uint32_t lastPollMs_       = 0;
    uint32_t lastReportMs_     = 0;
    float    lastTempC_        = 0.0f;
    float    lastHumidityPct_  = 0.0f;
    bool     hasValidReading_  = false;
};

#endif // DHT_MANAGER_H
