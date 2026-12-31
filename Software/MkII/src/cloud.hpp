#pragma once
#include "dsp.hpp"
namespace mini {
void cloud_init();
void cloud_params(float decay,float diffusion,float mod);
void cloud_process(const float* left,const float* right,Stereo* wet,size_t n);
size_t cloud_bytes();
}
