#include "daisy_seed.h"
#include "dsp.hpp"
#include "cloud.hpp"
#include <atomic>

using namespace daisy;
using namespace mini;
DaisySeed hw;
DSY_SDRAM_BSS Memory memory;
Engine engine(memory);
std::atomic<unsigned> max_cycles{0}, current_mode{0}, overruns{0};

void AudioCallback(AudioHandle::InputBuffer in,AudioHandle::OutputBuffer out,size_t n) {
    uint32_t start=DWT->CYCCNT;
    if(n!=block) {
        // Do not pass non-standard callback lengths into the fixed-size CloudSeed block.
        for(size_t i=0;i<n;++i){out[0][i]=in[0][i];out[1][i]=in[1][i];}
        return;
    }
    Controls p{hw.adc.GetFloat(0),hw.adc.GetFloat(1),hw.adc.GetFloat(2),hw.adc.GetFloat(3),hw.adc.GetFloat(4)};
    engine.control(p);
    current_mode.store(engine.mode(),std::memory_order_relaxed);
    Stereo wet[block]{};
    if(engine.mode()==Cloud){
        cloud_params(engine.A(),engine.B(),engine.C());
        cloud_process(in[0],in[1],wet,n);
    }
    for(size_t i=0;i<n;++i){
        auto v=engine.tick({in[0][i],in[1][i]},engine.mode()==Cloud?wet[i]:Stereo{0,0});
        out[0][i]=v.l;out[1][i]=v.r;
    }
    unsigned elapsed=DWT->CYCCNT-start;
    unsigned old=max_cycles.load(std::memory_order_relaxed);
    while(elapsed>old && !max_cycles.compare_exchange_weak(old,elapsed,std::memory_order_relaxed)){}
    if(elapsed>uint32_t(float(SystemCoreClock)*float(n)/rate))overruns.fetch_add(1,std::memory_order_relaxed);
}
int main(){
    hw.Init(true);
    hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);
    hw.SetAudioBlockSize(block);
    AdcChannelConfig adc[5];
    // MiniVerb v1.1; DaisyDuino A0-A4 correspond to libDaisy Seed D15-D19.
    for(unsigned i=0;i<5;++i)adc[i].InitSingle(hw.GetPin(15+i));
    hw.adc.Init(adc,5);
    hw.adc.Start();
    engine.init();
    cloud_init();
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT=0;DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    hw.StartLog(false);
    hw.PrintLine("MiniVerb MkII / CloudSeed SDRAM arena used: %lu bytes",(unsigned long)cloud_bytes());
    hw.StartAudio(AudioCallback);
    for(;;){
        hw.DelayMs(500);
        unsigned peak=max_cycles.exchange(0,std::memory_order_relaxed);
        unsigned load=unsigned(100.f*rate*float(peak)/(float(SystemCoreClock)*block));
        unsigned mode=current_mode.load(std::memory_order_relaxed);
        unsigned over=overruns.load(std::memory_order_relaxed);
        hw.SetLed(over!=0 || load>=85);
        hw.PrintLine("FX %u: %s | peak CPU %u%% | overruns %u",mode,names[mode],load,over);
    }
}
