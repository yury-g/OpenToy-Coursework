// SPDX-License-Identifier: MIT
#include "DitherEngine.h"
#include <vector>
#include <cstdio>
#include <cmath>
#include <cassert>
using namespace dither_gallery;
int main(int argc,char**argv){assert(argc==2);FILE*f=fopen(argv[1],"wb");assert(f);
for(int w:{1,2,3,4,7,8,9,31,64,127,128,129,400})for(int h:{1,2,3,7,19,64,300})for(int p=0;p<8;++p){
 std::vector<float> g(w*h),s(w*3),z(w*h),zs(5*w);std::vector<uint8_t>b(w*h);uint32_t r=0x12345678;
 for(int i=0;i<w*h;++i){r=r*1664525u+1013904223u;switch(p){case 0:g[i]=128;break;case 1:g[i]=std::nextafter(128.f,0.f);break;case 2:g[i]=std::nextafter(128.f,255.f);break;case 3:g[i]=float(r%256);break;case 4:g[i]=float(r&0xffffff)*255.f/16777215.f;break;case 5:g[i]=i%2?255:0;break;case 6:g[i]=float(i%w)*255.f/float(w>1?w-1:1);break;default:g[i]=float(int(r%2048)-1024)/4;}}
 for(int a=0;a<9;++a){uint32_t rng=0x12345;applyAlgorithm(AlgorithmId(a),g.data(),b.data(),w,h,rng,s.data(),false);fwrite(b.data(),1,b.size(),f);}
 DitherEngine e; assert(e.init(w,h,0x12345)); std::copy(g.begin(),g.end(),const_cast<float*>(e.effects().gray()));
 for(float zoom:{1.f,1.25f,2.f,2.5f,4.f}){e.setZoom(zoom);e.invalidateBinaryCache();e.renderBinary(b.data());const float* out=zoom>1.0001f?e.zoomGrayScratch():e.effects().gray();fwrite(out,sizeof(float),g.size(),f);}
}fclose(f);}
