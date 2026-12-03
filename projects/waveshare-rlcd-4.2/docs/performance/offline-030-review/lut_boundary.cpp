// SPDX-License-Identifier: MIT
#include "DitherAlgorithms.h"
#include <cstdio>
int main(){for(float x:{-1e-9f,-1e-8f,-3e-8f,0.f,1e-9f})printf("cycles %.9g sin %.9g gray %.9g\n",x,dither_gallery::fastSinCyc(x),(dither_gallery::fastSinCyc(x)+1)*127.5f);}
