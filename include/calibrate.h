#pragma once
#include "constants.h"
#include <math.h>
#include <stdint.h>

typedef int16_t    adc_t;
typedef float      resistance_t;
typedef float      rzero_t;
typedef float      ppm_t;
typedef uint16_t   sample_count_t;
typedef uint32_t   millis_t;

resistance_t calculateResistance(adc_t adc) {
    if (adc == 0) return -1.0f;
    return ((1023.0f / (float)adc) * 5.0f - 1.0f) * RLOAD;
}

rzero_t calculateRZero(resistance_t resistance) {
    if (resistance < 0.0f) return -1.0f;
    return resistance * powf((ATMOCO2 / PARA), (1.0f / PARB));
}

struct AsyncResistanceAverager {
    uint8_t        pin;
    sample_count_t totalSamples;
    sample_count_t collectedSamples;
    sample_count_t validSamples;

    resistance_t   sum;
    resistance_t   values[100];

    millis_t       lastSampleTime;
    uint16_t       delayMs;
    bool           finished;

    void begin(uint8_t _pin, sample_count_t samples = 100, uint16_t _delayMs = 100) {
        pin              = _pin;
        totalSamples     = samples;
        collectedSamples = 0;
        validSamples     = 0;
        sum              = 0.0f;
        lastSampleTime   = 0;
        delayMs          = _delayMs;
        finished         = false;
    }

    void update() {
        if (finished) return;

        millis_t now = millis();
        if (now - lastSampleTime >= (millis_t)delayMs) {
            lastSampleTime = now;

            adc_t adc = analogRead(pin);
            resistance_t rs = calculateResistance(adc);
            if (rs > 0.0f && validSamples < 100) {
                values[validSamples] = rs;
                sum += rs;
                validSamples++;
            }

            collectedSamples++;

            if (collectedSamples >= totalSamples) {
                finished = true;
            }
        }
    }

    bool isFinished() {
        return finished;
    }

    resistance_t getAverage() {
        if (validSamples < 3) return -1.0f;

        resistance_t mean = sum / validSamples;

        resistance_t variance = 0.0f;
        for (sample_count_t i = 0; i < validSamples; i++) {
            resistance_t diff = values[i] - mean;
            variance += diff * diff;
        }
        variance /= validSamples;
        resistance_t stdDev = sqrtf(variance);

        resistance_t filteredSum = 0.0f;
        sample_count_t count = 0;
        for (sample_count_t i = 0; i < validSamples; i++) {
            if (fabsf(values[i] - mean) <= 2.0f * stdDev) {
                filteredSum += values[i];
                count++;
            }
        }

        return (count > 0) ? (filteredSum / count) : -1.0f;
    }
};
