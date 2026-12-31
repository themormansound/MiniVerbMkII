#include "dsp.hpp"
#include "cloud.hpp"
#include <cassert>
#include <cstdio>
#include <new>
#include <cstdlib>
static mini::Memory memory;
static bool audio_active=false;
static unsigned allocations=0;
void* operator new(size_t n) {
    if(audio_active)++allocations;
    if(auto* p=std::malloc(n))return p;
    throw std::bad_alloc();
}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete(void* p,size_t)noexcept{std::free(p);}
int main(){
    using namespace mini;
    Engine e(memory);e.init();cloud_init();
    printf("CloudSeed pool usage: %zu bytes\n",cloud_bytes());
    float l[block]{},r[block]{};
    Stereo wet[block]{};
    unsigned long frames=0;
    audio_active=true;
    // Exercise all effects, selector changes, full-wet, and extreme parameters.
    for(unsigned m=0;m<mode_count;++m){
        float energy=0, difference=0;
        for(unsigned j=0;j<2200;++j){
            float z=(j%700)/699.f;
            e.control({(m+.5f)/mode_count,1.f,z,1.f-z,z});
            for(size_t i=0;i<block;++i){
                l[i]=j<100?0.2f*std::sin(2*pi*220.f*float(frames+i)/rate):0.f;
                r[i]=j<100?0.13f*std::sin(2*pi*330.f*float(frames+i)/rate):0.f;
            }
            if(e.mode()==Cloud){
                cloud_params(e.A(),e.B(),e.C());cloud_process(l,r,wet,block);
            }
            for(size_t i=0;i<block;++i){
                auto out=e.tick({l[i],r[i]},wet[i]);
                assert(std::isfinite(out.l)&&std::isfinite(out.r));
                assert(std::fabs(out.l)<=1.f && std::fabs(out.r)<=1.f);
                if(j>150 && j<1000)energy+=std::fabs(out.l)+std::fabs(out.r);
                if(j>80 && j<100)difference+=std::fabs(out.l-l[i])+std::fabs(out.r-r[i]);
            }
            frames+=block;
        }
        assert(e.mode()==Mode(m));
        if(m==Bypass)assert(difference<.001f);
        else assert(difference>.01f);
        if(m==Cloud || m==Hall || m==Shimmer || m==PingPong || m==Tape)assert(energy>0.001f);
        printf("mode %u %-12s passed (tail energy %.3f)\n",m,names[m],energy);
    }
    audio_active=false;
    printf("Audio-loop allocations: %u\n",allocations);
    assert(allocations==0);
    printf("Passed %lu stereo frames\n",frames);
}
