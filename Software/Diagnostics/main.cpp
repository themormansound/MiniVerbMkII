#include "daisy_seed.h"
#include <atomic>
#include <cmath>
#include <cstdint>
using namespace daisy;

DaisySeed hw;
constexpr float sample_rate = 48000.f;
constexpr float cycle = 6.28318530718f;
constexpr float amplitude = 0.1f; // -20 dBFS peak
constexpr float step_l = cycle * 440.f / sample_rate;
constexpr float step_r = cycle * 880.f / sample_rate;
float phase_l = 0.f, phase_r = 0.f;
std::atomic<unsigned> input_peak[2] = {};

void publish_peak(unsigned ch, float peak)
{
    // 10000 represents 100.00% FS. Saturate before integer conversion.
    const unsigned value = unsigned(std::fmin(2.f, peak) * 10000.f);
    unsigned old = input_peak[ch].load(std::memory_order_relaxed);
    while(value > old &&
          !input_peak[ch].compare_exchange_weak(old, value, std::memory_order_relaxed)) {}
}

void AudioCallback(AudioHandle::InputBuffer in,
                   AudioHandle::OutputBuffer out, size_t n)
{
    float peak_l = 0.f, peak_r = 0.f;
    for(size_t i = 0; i < n; ++i)
    {
        peak_l = std::fmax(peak_l, std::fabs(in[0][i]));
        peak_r = std::fmax(peak_r, std::fabs(in[1][i]));
        // Independent generated tones: absolutely no input-to-output routing.
        out[0][i] = amplitude * std::sin(phase_l);
        out[1][i] = amplitude * std::sin(phase_r);
        phase_l += step_l;
        if(phase_l >= cycle) phase_l -= cycle;
        phase_r += step_r;
        if(phase_r >= cycle) phase_r -= cycle;
    }
    publish_peak(0, peak_l);
    publish_peak(1, peak_r);
}

int main()
{
    hw.Init(true);
    hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);
    hw.SetAudioBlockSize(48);
    hw.SetLed(false);
    hw.StartLog(false);
    hw.PrintLine("MiniVerb stereo diagnostics: L=440 Hz, R=880 Hz, -20 dBFS");
    hw.PrintLine("Input peaks in percent FS; USER LED: 1=L, 2=R, 3=both");
    hw.StartAudio(AudioCallback);
    for(;;)
    {
        // One-second peak hold. The atomic exchange also clears the meter.
        const unsigned l = input_peak[0].exchange(0, std::memory_order_relaxed);
        const unsigned r = input_peak[1].exchange(0, std::memory_order_relaxed);
        hw.PrintLine("IN L: %u.%02u%% | IN R: %u.%02u%%",
                     l / 100, l % 100, r / 100, r % 100);
        // Offline visual input test; 1% FS threshold (-40 dBFS peak).
        const unsigned blinks = (l >= 100 ? 1u : 0u) + (r >= 100 ? 2u : 0u);
        for(unsigned i = 0; i < blinks; ++i)
        {
            hw.SetLed(true);
            hw.DelayMs(100);
            hw.SetLed(false);
            hw.DelayMs(150);
        }
        hw.DelayMs(1000 - 250 * blinks);
    }
}
