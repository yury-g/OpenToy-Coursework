// SPDX-License-Identifier: MIT
#include "DitherEngine.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <vector>
using namespace dither_gallery;
int main(){int cases=0;for(auto dim:{std::pair<int,int>{1,1},{2,3},{9,7},{128,64},{129,65},{400,300}}){int w=dim.first,h=dim.second;DitherEngine reused;assert(reused.init(w,h,123));std::vector<uint8_t>a(w*h),b(w*h);for(int previous=0;previous<8;previous++)for(auto target:{EffectId::Plasma,EffectId::Spiral})for(int extreme=0;extreme<3;extreme++){
 reused.selectEffect(EffectId(previous));reused.step(40);reused.renderBinary(a.data());reused.selectEffect(target);DitherEngine fresh;assert(fresh.init(w,h,123));fresh.selectEffect(target);const auto& desc=effectDescriptor(target);for(int p=0;p<desc.paramCount;p++){int v=extreme==0?desc.params[p].defaultVal:extreme==1?desc.params[p].minVal:desc.params[p].maxVal;reused.setParam(p,v);fresh.setParam(p,v);}reused.step(40);fresh.step(40);reused.renderBinary(a.data());fresh.renderBinary(b.data());assert(a==b);assert(memcmp(reused.effects().gray(),fresh.effects().gray(),w*h*sizeof(float))==0);cases++;
 }assert(reused.init(w,h,123));reused.renderBinary(a.data());DitherEngine fresh;assert(fresh.init(w,h,123));fresh.renderBinary(b.data());assert(a==b);}
 printf("cache/state fresh-engine equivalence %d cases; 6 dimension reinitializations PASS\n",cases);}
