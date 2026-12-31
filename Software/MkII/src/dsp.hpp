#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace mini {
constexpr float rate = 48000.f;
constexpr size_t block = 48;
constexpr float pi = 3.14159265359f;
constexpr unsigned mode_count = 11;
enum Mode : unsigned { Bypass, Cloud, Hall, Shimmer, PingPong, Tape, Chorus, Flange, Phaser, Crush, Tremolo };
constexpr const char* names[] = {"Bypass","CloudSeed","Hall","Shimmer","Ping-Pong","Tape","Chorus","Flanger","Phaser","Bitcrusher","Tremolo"};
struct Stereo { float l, r; };
struct Controls {float select, mix, a, b, c;};
inline float unit(float x) {return std::max(0.f,std::min(1.f,x));}
inline float clamp(float x, float lo, float hi) {return std::max(lo,std::min(hi,x));}
inline float safe(float x) {return std::isfinite(x)?clamp(x,-1.f,1.f):0.f;}
inline float soft(float x) {return x/(1.f+std::fabs(x));}
inline float interp(float a,float b,float t) {return a+(b-a)*t;}
inline float sinus(float phase) {return std::sin(2.f*pi*phase);}
inline float wrap(float x) {return x-std::floor(x);}
inline float lp(float x,float& z,float coeff) {z+=coeff*(x-z); return z;}

template<size_t N> struct Ring {
    float data[N];
    size_t pos, valid; // trivial SDRAM storage: initialized only by reset()
    void reset() {pos=valid=0;} // no buffer clearing in the real-time thread
    void write(float x) {data[pos]=x;if(++pos==N)pos=0;if(valid<N)++valid;}
    float read(float delay) const {
        delay=clamp(delay,1.f,float(N-2));
        size_t n=size_t(delay);float f=delay-float(n);
        if(n>valid)return 0.f;
        size_t i=(pos+N-n)%N;
        return interp(data[i],n+1<=valid?data[(i+N-1)%N]:0.f,f);
    }
};
struct Memory {
    Ring<96004> delay[2];
    Ring<4096> hall[4];
    Ring<4096> pitch[2];
};
static_assert(std::is_trivial<Memory>::value, "SDRAM memory must not have a pre-init constructor");
class Fx {
    Memory& mem;
    float phase=0,phase2=0, pitchPhase=0, time=4800;
    float filter[4]{}, ap[2][6]{}, feedback[2]{}, held[2]{};
    unsigned hold=0;
    Stereo hallLast{0,0};
    float a=.5f,b=.5f,c=.5f;
    float lfo(float off=0.f) const {return sinus(phase+off);}
    void advance(float hz) {phase=wrap(phase+hz/rate);}
    Stereo reverb(Stereo s,bool shimmer) {
        const float damping=interp(.025f,.75f,c*c);
        if(shimmer) {
            // Two crossfaded read heads at 2x pitch in the wet feedback path.
            pitchPhase=wrap(pitchPhase+1.f/2048.f);
            float p=pitchPhase,p2=wrap(p+.5f);
            float w=.5f-.5f*std::cos(2.f*pi*p);
            float wl=mem.pitch[0].read(32+2048*(1-p))*w+mem.pitch[0].read(32+2048*(1-p2))*(1-w);
            float wr=mem.pitch[1].read(32+2048*(1-p))*w+mem.pitch[1].read(32+2048*(1-p2))*(1-w);
            mem.pitch[0].write(hallLast.l);mem.pitch[1].write(hallLast.r);
            s.l+=.32f*b*wl;s.r+=.32f*b*wr;
        }
        constexpr float lengths[]={1499,1877,2399,3251};
        float q[4],sum=0;
        for(unsigned i=0;i<4;++i) {
            float mod=(shimmer?.6f:12.f*b)*lfo(.25f*i);
            q[i]=lp(mem.hall[i].read(lengths[i]+mod),filter[i],damping);
            sum+=q[i];
        }
        float gain=.45f+.51f*a;
        if(shimmer)gain=std::min(gain,.88f-.15f*b);
        // Orthogonal Householder feedback matrix, input injection scaled for headroom.
        for(unsigned i=0;i<4;++i)
            mem.hall[i].write(safe(.35f*(i%2?s.r:s.l)+gain*(q[i]-.5f*sum)));
        hallLast={.5f*(q[0]+q[1]-q[2]+q[3]),.5f*(q[0]-q[1]+q[2]+q[3])};
        advance(.28f);
        return hallLast;
    }
public:
    explicit Fx(Memory& m):mem(m){}
    void reset() {
        for(auto& d:mem.delay)d.reset();
        for(auto& d:mem.hall)d.reset();
        for(auto& d:mem.pitch)d.reset();
        phase=phase2=pitchPhase=0;time=4800;hold=0;hallLast={0,0};
        for(auto& f:filter)f=0;
        for(auto& v:ap)for(auto& z:v)z=0;
        for(auto& f:feedback)f=0;
        held[0]=held[1]=0;
    }
    void params(float pa,float pb,float pc){a=unit(pa);b=unit(pb);c=unit(pc);}
    Stereo tick(Mode mode,Stereo s) {
        float x[2]={s.l,s.r},y[2]={s.l,s.r};
        switch(mode) {
        case Hall: return reverb(s,false);
        case Shimmer: return reverb(s,true);
        case PingPong:
        case Tape: {
            float target=rate*(.025f+1.85f*a*a);
            time+=.001f*(target-time);
            float t=time;
            if(mode==Tape){t+=25.f*lfo()+5.f*sinus(phase2);advance(.3f);phase2=wrap(phase2+3.9f/rate);}
            y[0]=mem.delay[0].read(t);
            y[1]=mem.delay[1].read(t*(mode==PingPong?.79f:1.f));
            float l=lp(y[0],filter[0],.025f+.8f*c*c),r=lp(y[1],filter[1],.025f+.8f*c*c);
            float fb=.91f*b;
            if(mode==Tape){mem.delay[0].write(soft(1.5f*(x[0]+fb*l)));mem.delay[1].write(soft(1.5f*(x[1]+fb*r)));}
            else{mem.delay[0].write(safe(x[0]+fb*r));mem.delay[1].write(safe(x[1]+fb*l));}
            break;
        }
        case Chorus:
        case Flange: {
            bool fl=mode==Flange;
            for(unsigned i=0;i<2;++i){
                float off=i?(fl?.5f:.5f*c):0.f;
                float d=fl? (85.f+80.f*b*lfo(off)) : (850.f+650.f*b*lfo(off));
                y[i]=mem.delay[i].read(d);
                mem.delay[i].write(safe(x[i]+(fl?.8f*c*y[i]:0.f)));
            }
            advance(.05f+4.95f*a*a);
            break;
        }
        case Phaser:
            for(unsigned i=0;i<2;++i){
                float k=clamp(.45f+.5f*b*lfo(i*.5f),-.85f,.95f);
                float v=safe(x[i]+.75f*c*feedback[i]);
                for(unsigned n=0;n<6;++n){float w=ap[i][n]-k*v;ap[i][n]=v+k*w;v=w;}
                feedback[i]=v;y[i]=v;
            }
            advance(.05f+5.f*a*a);break;
        case Crush: {
            unsigned period=1+unsigned(95.f*b*b);
            float levels=float(1u << (2u+unsigned(14.f*(1.f-a))));
            if(hold==0){for(unsigned i=0;i<2;++i)held[i]=std::round(x[i]*levels)/levels;hold=period;}
            --hold;
            for(unsigned i=0;i<2;++i)y[i]=lp(held[i],filter[i],.02f+.98f*c);
            break;
        }
        case Tremolo:
            for(unsigned i=0;i<2;++i){float wave=lfo(i*.5f*c);y[i]=x[i]*(1.f-b*(.5f+.5f*wave));}
            advance(.1f+19.9f*a*a);break;
        default: break;
        }
        return {y[0],y[1]};
    }
};
// Absolute selector position, Schmitt hysteresis, dwell, and dry-mix fade.
class Engine {
    Fx fx;
    Mode active=Bypass, candidate=Bypass, requested=Bypass;
    unsigned stable=0;
    float fade=1,mix=.0f,a=.5f,b=.5f,c=.5f;
    bool ready=false;
    float applied=0;
public:
    explicit Engine(Memory& m):fx(m){}
    Mode mode()const{return active;}
    void init(){fx.reset();}
    void control(Controls p) {
        float x=unit(p.select)*mode_count;
        Mode raw=Mode(std::min(mode_count-1,unsigned(x)));
        // 2% of one bin hysteresis at boundaries.
        if(x>=float(requested)-.08f && x<float(requested)+1.08f)raw=requested;
        if(raw==candidate){if(stable<30)++stable;}
        else{candidate=raw;stable=0;}
        if(stable>=30)requested=candidate;
        if(!ready){mix=unit(p.mix);a=unit(p.a);b=unit(p.b);c=unit(p.c);ready=true;}
        mix+=.14f*(unit(p.mix)-mix);a+=.12f*(unit(p.a)-a);b+=.12f*(unit(p.b)-b);c+=.12f*(unit(p.c)-c);
        if(requested!=active) {
            fade=std::max(0.f,fade-.10f);
            if(fade==0 && applied<.0005f){active=requested;fx.reset();}
        }else fade=std::min(1.f,fade+.10f);
        fx.params(a,b,c);
    }
    float A()const{return a;} float B()const{return b;} float C()const{return c;}
    Stereo tick(Stereo dry,Stereo cloud) {
        Stereo wet=active==Cloud?cloud:fx.tick(active,dry);
        float wetmix=active==Bypass?0.f:mix*fade;
        applied+=.025f*(wetmix-applied);
        return {safe(interp(dry.l,wet.l,applied)),safe(interp(dry.r,wet.r,applied))};
    }
};
}
