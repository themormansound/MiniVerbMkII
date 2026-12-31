// Stereo CloudSeed adapter for MiniVerb MkII. Upstream license in vendor/CloudSeed.
#include "cloud.hpp"
#include <cstdlib>
#include <cassert>
#include <cstring>
#include <new>
#include <cstddef>
#include "Default.h"
#include "ReverbController.h"
#include "FastSin.h"
#include "AudioLib/ValueTables.h"
namespace {
constexpr size_t arena_size=16u*1024u*1024u;
#ifdef MINI_HOST
alignas(std::max_align_t) unsigned char arena[arena_size];
#else
alignas(std::max_align_t) DSY_SDRAM_BSS unsigned char arena[arena_size];
#endif
size_t used=0;
CloudSeed::ReverbController* verb=nullptr;
float last[3]={-1,-1,-1};
unsigned updates=0;
}
void* custom_pool_allocate(size_t n) {
    constexpr size_t alignment=alignof(std::max_align_t);
    size_t start=(used+alignment-1)&~(alignment-1);
    if(start>arena_size || n>arena_size-start)std::abort();
    void* p=arena+start;used=start+n;
    std::memset(p,0,n);return p;
}
namespace mini {
size_t cloud_bytes(){return used;}
void cloud_init() {
    if(verb)return;
    AudioLib::ValueTables::Init();
    CloudSeed::FastSin::Init();
    // Construct only after Daisy initializes SDRAM.
    verb=new(custom_pool_allocate(sizeof(CloudSeed::ReverbController))) CloudSeed::ReverbController(int(rate));
    verb->initFactoryHyperplane();
    verb->SetParameter(::Parameter::DryOut,0.f);
    verb->SetParameter(::Parameter::MainOut,.85f);
    verb->SetParameter(::Parameter::EarlyOut,.75f);
    verb->SetParameter(::Parameter::Interpolation,1.f);
    verb->ClearBuffers();
    float in[2*block]{},out[2*block]{};
    // Prewarm: upstream multitap copies pending tap arrays on first block.
    verb->Process(in,out,block);
}
void cloud_params(float decay,float diffusion,float mod) {
    if(++updates<24)return;updates=0;
    const float vals[]={unit(decay),unit(diffusion),unit(mod)};
    const ::Parameter ps[]={::Parameter::LineDecay,::Parameter::LateDiffusionFeedback,::Parameter::LineModAmount};
    const float mapped[]={.30f+.58f*vals[0],.15f+.60f*vals[1],.04f+.72f*vals[2]};
    for(unsigned i=0;i<3;++i)if(std::fabs(last[i]-mapped[i])>.008f){verb->SetParameter(ps[i],mapped[i]);last[i]=mapped[i];}
}
void cloud_process(const float* left,const float* right,Stereo* wet,size_t n) {
    // Upstream controller's fixed block buffers accept at most 48 frames.
    for(size_t base=0;base<n;base+=block){
        size_t count=std::min(block,n-base);
        float in[block*2]{},out[block*2]{};
        for(size_t i=0;i<count;++i){in[2*i]=left[base+i];in[2*i+1]=right[base+i];}
        verb->Process(in,out,int(count));
        for(size_t i=0;i<count;++i) {
#ifdef MINI_HOST
            assert(std::isfinite(out[2*i]) && std::isfinite(out[2*i+1]));
#endif
            wet[base+i]={safe(out[2*i]),safe(out[2*i+1])};
        }
    }
}
}
