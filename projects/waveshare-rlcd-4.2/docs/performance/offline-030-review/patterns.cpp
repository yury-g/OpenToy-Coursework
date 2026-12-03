// SPDX-License-Identifier: MIT
#include "DitherEngine.h"
#include <vector>
#include <cstdio>
#include <cassert>
#include <string>
using namespace dither_gallery;
int main(int argc,char**argv){assert(argc==2);FILE*f=fopen(argv[1],"wb");assert(f);
 for(int c=0;c<6;++c)for(unsigned phase:{0u,60000u,3600000u}){
 DitherEngine e;assert(e.init(400,300,0xD174E201u));e.selectEffect(c<3?EffectId::Plasma:EffectId::Spiral,true);
 if(c==1){e.setParam(0,1);e.setParam(1,1);}if(c==2){e.setParam(0,10);e.setParam(1,30);e.setZoom(2.5f);}
 if(c==4){e.setParam(0,-10);e.setParam(1,10);e.setParam(2,1);e.setZoom(4.f);}if(c==5){e.setParam(0,10);e.setParam(1,1);e.setParam(2,20);}
 e.effects().stepExact(phase);
 for(int fr=0;fr<8;++fr){if(fr)e.step(40);std::vector<uint8_t>b(120000),d(120000);e.selectAlgorithm(AlgorithmId::Bayer4);e.renderBinary(b.data());const float*g=e.zoom()>1.0001?e.zoomGrayScratch():e.effects().gray();
 fwrite(g,4,120000,f);fwrite(b.data(),1,120000,f);e.selectAlgorithm(AlgorithmId::Floyd);e.renderBinary(d.data());fwrite(d.data(),1,120000,f);}
 }fclose(f);}
