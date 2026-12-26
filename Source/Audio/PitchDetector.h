#pragma once
#include <vector>

namespace tmf
{
// Detector YIN monofonico. Trabaja sobre la senal diezmada para ahorrar CPU.
class PitchDetector
{
public:
    void prepare (double sampleRate);
    // x: ultimas windowSize() muestras. Devuelve Hz, o 0 si no hay tono claro.
    float detect (const float* x);
    int windowSize() const { return window * step; }

private:
    double rate = 48000.0;
    int step = 1, window = 1024, minLag = 12, maxLag = 343;
    std::vector<float> dec, diff;
};
}
