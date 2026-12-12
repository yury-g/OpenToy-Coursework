// SPDX-License-Identifier: MIT
#pragma once

#include "Ws7GrandTourEngine.h"
#include "Ws7GrandTourTypes.h"
#include "Ws7SuiteMetadata.h"

#include "Ws7SuiteRouter.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ws7_suite {

// Small PSRAM-hosted per-frame scanline cache (lives inside Ws7SuiteCompositor so stack stays tiny).
struct GrandTourRenderScratch {
  void (*service)() = nullptr;
  int16_t rowCenterX[SCREEN_H]{};
  int16_t rowHalfW[SCREEN_H]{};
};

class Ws7GrandTourRenderer {
 public:
  static inline constexpr uint16_t mk565(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((uint16_t(r & 0xF8U)) << 8U) |
                                 ((uint16_t(g & 0xFCU)) << 3U) |
                                 (uint16_t(b) >> 3U));
  }

  // Fast integer RGB565 tint/blend (used once per frame for lighting moods, never per pixel).
  static inline uint16_t tint565(uint16_t c, int rMulQ8, int gMulQ8, int bMulQ8, int rAdd = 0, int gAdd = 0, int bAdd = 0) {
    int r = int((c >> 11U) & 0x1FU) << 3;
    int g = int((c >> 5U) & 0x3FU) << 2;
    int b = int(c & 0x1FU) << 3;
    r = ((r * rMulQ8) >> 8) + rAdd;
    g = ((g * gMulQ8) >> 8) + gAdd;
    b = ((b * bMulQ8) >> 8) + bAdd;
    if (r < 0) r = 0; else if (r > 255) r = 255;
    if (g < 0) g = 0; else if (g > 255) g = 255;
    if (b < 0) b = 0; else if (b > 255) b = 255;
    return mk565(uint8_t(r), uint8_t(g), uint8_t(b));
  }

  static inline uint16_t blend565Half(uint16_t a, uint16_t b) {
    return static_cast<uint16_t>(((a & 0xF7DEU) >> 1U) + ((b & 0xF7DEU) >> 1U) + (a & b & 0x0821U));
  }

  struct TerrainPalette {
    uint16_t vergeA;
    uint16_t vergeB;
    uint16_t vergeC;
    uint16_t shoulder;
    uint16_t curbA;
    uint16_t curbB;
    uint16_t roadA;
    uint16_t roadB;
    uint16_t laneLine;
    uint16_t centerLine;
    uint16_t shadow;
    uint16_t accentA;
    uint16_t accentB;
    uint16_t waterDeep;
    uint16_t waterLight;
    uint16_t waterFoam;
  };

  static void renderFullRgb565(const GrandTourEngine& eng,
                               const GrandTourUiHighlight& hl,
                               bool overlayVisible,
                               uint32_t fbUpdateFps,
                               GrandTourRenderScratch& scratch,
                               uint16_t* dst) {
    if (!dst) return;

    const GrandTourChapterSpec& spec = eng.currentSpec();
    const TerrainPalette pal = eraPaint(buildPalette(spec.terrain, spec.lighting),eng.sceneryEra());
    if(eng.cab()) {
      cockpit(eng,pal,scratch,dst);
      drawTourControlsAndRibbon(eng,hl,overlayVisible,fbUpdateFps,dst);
      if (eng.state()==TOUR_STATE_PAUSED) drawPausedCard(dst);
      else if(eng.state()==TOUR_STATE_VICTORY) drawVictoryModal(eng.telemetry(),hl,dst);
      return;
    }
    const int32_t worldPx = eng.worldDistPx();
    const uint32_t animTick = eng.telemetry().simTicks;

    // 1. Precompute integer road/waterway scanline geometry once (480 rows, zero libm).
    for (int y = 0; y < SCREEN_H; ++y) {
      eng.roadGeometryAtScreenY(y, scratch.rowCenterX[y], scratch.rowHalfW[y]);
    }

    // 2. Render full 800x480 terrain + winding road/bridge/waterway scanlines.
    drawTerrainScanlines(spec, pal, worldPx, animTick, scratch, dst);

    // 3. Render scrolling roadside & waterway landmarks, buildings, trees, arches, piers, barges.
    drawSceneryLandmarks(spec, pal, worldPx, animTick, scratch, dst);

    // 4. Optional boat-ramp shoreline transition planks & checkered victory finish arch.
    const int rampY=eng.rampY();
    if (rampY>-30 && rampY<SCREEN_H+30) {
      const bool before=eng.approachingRamp();
      const bool water=spec.vehicle==TOUR_VEHICLE_BOAT;
      for(int y=before?0:std::max(0,rampY);y<(before?std::min(SCREEN_H,rampY):SCREEN_H);++y){
        auto* row=dst+size_t(y)*SCREEN_W;
        const int cx=scratch.rowCenterX[y], hw=scratch.rowHalfW[y];
        if (!water) {
          fillSpan(row,cx-hw,cx+hw,((y-rampY)&32)?mk565(21,135,183):mk565(26,161,193));
          for (int s:{-1,1}) fillSpan(row,cx+s*(hw-20)-4,cx+s*(hw-20)+4,mk565(194,255,252));
        } else {
          fillSpan(row,cx-hw,cx+hw,mk565(50,63,76));
          if ((y-rampY)&32)fillSpan(row,cx-3,cx+3,mk565(255,213,112));
        }
      }
      drawShoreRamp(rampY,scratch,dst);
      const auto c=scratch.rowCenterX[std::clamp(rampY,0,SCREEN_H-1)];
      const int zone=int(.32f*scratch.rowHalfW[std::clamp(rampY,0,SCREEN_H-1)]);
      fillRect(dst,c-zone,rampY-16,zone*2,32,mk565(6,145,127));
      for(int s:{-1,1})for(int i=0;i<14;++i)
        fillRect(dst,c+s*(zone-12)-i,rampY-10+i,2*i+1,2,mk565(240,241,122));
      drawCenteredText(dst,c-zone,zone*2,rampY-5,"+450",65535,2);
    }
    if (eng.approachingRamp() || eng.rampTransitionMs()>900)
      drawCenteredHaloText(dst,216,368,68,eng.approachingRamp() ?
        (spec.vehicle==TOUR_VEHICLE_CAR?"LAUNCH  /  AIM CENTER":"LAND  /  AIM CENTER") :
        (eng.centered()?"PERFECT  +450":"TRANSFER"),65535,0,2);
    const uint32_t remMs = eng.remainingMs();
    if (remMs < 5500U) {
      const int archY = GrandTourEngine::kPlayerScreenY - int((remMs * 380U) / 5500U);
      if (archY > -48 && archY < SCREEN_H + 24) {
        drawFinishArch(archY, scratch, dst);
      }
    }

    // 5. Render road/water hazards (oil slicks, cones, smoke puffs, buoys, drift logs).
    const TourHazard* hazards = eng.hazards();
    for (int i = 0; i < GrandTourEngine::kMaxHazards; ++i) {
      if (!hazards[i].active) continue;
      const int hy = int(hazards[i].screenY);
      if (hy < -24 || hy >= SCREEN_H + 24) continue;
      const int cy = std::max(0, std::min(SCREEN_H - 1, hy));
      const int hx = int(scratch.rowCenterX[cy]) + int(hazards[i].laneNorm * float(scratch.rowHalfW[cy]));
      drawHazard(hazards[i], hx, hy, animTick, dst);
    }

    // 6. Render particles behind/around vehicles (wakes, bow spray, splashes, sparks).
    const TourParticle* particles = eng.particles();
    for (int i = 0; i < GrandTourEngine::kMaxParticles; ++i) {
      if (!particles[i].active) continue;
      drawParticle(particles[i], dst);
    }

    // 7. Render traffic, rival spy vehicles, sailboats, cruisers, and patrol boats.
    const TourEntity* entities = eng.entities();
    for (int i = 0; i < GrandTourEngine::kMaxEntities; ++i) {
      if (!entities[i].active) continue;
      const int ey = int(entities[i].screenY);
      if (ey < -48 || ey >= SCREEN_H + 48) continue;
      const int cy = std::max(0, std::min(SCREEN_H - 1, ey));
      const int ex = int(scratch.rowCenterX[cy]) + int(entities[i].laneNorm * float(scratch.rowHalfW[cy]));
      const auto& a=entities[i];
      if(eng.sceneryEra()==0 || a.kind==ENTITY_WATER_SAILBOAT || a.kind==ENTITY_CARGO_VAN)
        drawEntityVehicle(a, ex, ey, spec.lighting, animTick, dst);
      else sculpt(dst,ex,ey,int(a.halfW),int(a.halfH),eng.sceneryEra(),spec.vehicle==TOUR_VEHICLE_BOAT,
                  false,(a.kind>=2&&a.kind<=4)||a.kind==7,a.slip ? 6:0,a.variant);
    }

    // Tracers, two distinct flying rockets, and a physical lane footprint
    // for the rear items. All positions come from fixed-step simulation.
    const Kit kind=eng.firedKit();
    const int age=eng.shotAge();
    if (kind==Kit::Burst && age < 180) {
      for(int y=GrandTourEngine::kPlayerScreenY-29-age/6;y>=eng.shotEndY();y-=26) {
        const int x=scratch.rowCenterX[y]+int(eng.effectLane()*scratch.rowHalfW[y]);
        for(int sign : {-1,1}) {
          fillRect(dst,x+sign*6-2,y-7,5,13,mk565(255,121,36));
          fillRect(dst,x+sign*6-1,y-7,3,10,mk565(255,253,154));
        }
      }
    }
    if (eng.inFlight()) {
      const int y=eng.effectY(), cy=std::clamp(y,0,SCREEN_H-1);
      const int x=scratch.rowCenterX[cy]+int(eng.effectLane()*scratch.rowHalfW[cy]);
      if (kind==Kit::Slick) {
        for(int j=-2;j<=2;++j) fillDisc(dst,x+j*15,y+(j&1)*6,12,mk565(17,17,37));
        fillRect(dst,x-28,y-6,25,3,mk565(157,106,206));
        fillRect(dst,x+12,y+5,17,3,mk565(45,192,176));
      } else if(kind==Kit::Tacks) {
        for(int j=-3;j<=3;++j) {
          const int tx=x+j*12, ty=y+(j&1)*7;
          fillDisc(dst,tx,ty,6,mk565(25,29,47));
          fillRect(dst,tx-5,ty-1,11,3,mk565(240,206,58));
          fillRect(dst,tx-1,ty-5,3,11,mk565(255,255,253));
        }
      } else {
        const auto c=kind==Kit::Seeker ? mk565(70,251,232):mk565(254,101,44);
        fillDisc(dst,x,y+18,5+int(animTick%5),mk565(252,183,48));
        fillRect(dst,x-10,y+6,21,6,c);
        fillRect(dst,x-6,y-8,13,20,mk565(23,38,59));
        fillRect(dst,x-4,y-9,9,16,mk565(255,255,241));
        for (int i=0;i<6;++i) fillRect(dst,x-i,y-15+i,2*i+1,1,c);
      }
    }
    const int flash=eng.flashAge();
    if (flash<280) {
      const int x=eng.shotEndX(), y=eng.shotEndY();
      const auto c=eng.shotHit()?mk565(255,170,52):mk565(130,225,246);
      if(flash<130) fillDisc(dst,x,y,20-flash/10,c);
      for(int i=0;i<12;++i) {
        const int r=12+flash/7+(i%3)*4;
        fillDisc(dst,x+r*tourCosQ12(i*21)/4096,y+r*tourSinQ12(i*21)/4096,
                 6-flash/48,i%2?c:mk565(255,253,197));
      }
      if (eng.shotHit()) drawCenteredHaloText(dst,x-50,100,y-12-flash/10,"+200",c,0,2);
    }

    // 8. Render player spy coupe or hydro-spy speedboat!
    {
      const int py = GrandTourEngine::kPlayerScreenY;
      const int px = int(scratch.rowCenterX[py]) + int(eng.playerLaneNorm() * float(scratch.rowHalfW[py]));
      const int bankPx = int(eng.playerBank() * 3.5f);
      const bool shimmer = (eng.bumpCooldownMs() > 0U) && (((eng.bumpCooldownMs() / 80U) & 1U) == 0U);
      const bool sea=spec.vehicle==TOUR_VEHICLE_BOAT;
      if(eng.playerEra()!=0 && !shimmer) {
        sculpt(dst,px,py,sea?21:22,sea?43:37,eng.playerEra(),sea,true,false,bankPx,0);
      } else if (sea) {
        drawPlayerBoat(px, py, bankPx, shimmer, animTick, dst);
      } else {
        spikes(dst,px,py,22);
        drawPlayerCar(px, py, bankPx, shimmer, spec.lighting, eng.playerSpeedKmh() > eng.targetSpeedKmh() + 8.0f, dst);
      }
    }

    // 9. Atmospheric snowfall flecks on Snow Pass.
    if (spec.terrain == TOUR_TERRAIN_SNOW) {
      drawSnowFlakes(worldPx, animTick, dst);
    }

    // 10. Crisp overlaid touch controls & minimal gameplay ribbon (no opaque full-width bars).
    drawTourControlsAndRibbon(eng, hl, overlayVisible, fbUpdateFps, dst);

    // 11. Paused or Victory overlay card.
    if (eng.state() == TOUR_STATE_PAUSED) {
      drawPausedCard(dst);
    } else if (eng.state() == TOUR_STATE_VICTORY) {
      drawVictoryModal(eng.telemetry(), hl, dst);
    }
  }

 private:
  // Curves are drawn as horizontal spans into the native RGB565 surface.
  static void lens(uint16_t* d,int x,int y,int w,int h,uint16_t c) {
    if (h<1 || w<1 || x+w<0 || x-w>=800) return;
    for(int i=std::max(-h,-y);i<=std::min(h,479-y);++i) {
      const int a=int(w*std::sqrt(float(h*h-i*i))/h);
      fillSpan(d+(y+i)*800,x-a,x+a+1,c);
    }
  }
  static void capsule(uint16_t* d,int x,int y,int w,int h,int radius,uint16_t c) {
    const int r=std::min({radius,h/2,w/2});
    for(int i=std::max(0,-y);i<std::min(h,480-y);++i) {
      const int v=std::max(0,r-1-std::min(i,h-1-i));
      const int inset=r-int(std::sqrt(float(r*r-v*v)));
      fillSpan(d+(y+i)*800,x+inset,x+w-inset,c);
    }
  }
  static void stroke(uint16_t* d,int x,int y,int u,int v,int r,uint16_t c) {
    const int steps=std::max({1,std::abs(u-x),std::abs(v-y)});
    for(int j=0;j<=steps;++j)
      fillRect(d,x+(u-x)*j/steps-r,y+(v-y)*j/steps-r,2*r+1,2*r+1,c);
  }
  static TerrainPalette eraPaint(TerrainPalette p,int era) {
    if(era==0) {
      p.roadA=mk565(53,37,93); p.roadB=mk565(67,41,106);
      p.centerLine=p.curbA=mk565(255,101,202); p.curbB=p.laneLine=mk565(101,244,254);
      p.vergeA=mk565(42,40,90); p.vergeB=mk565(77,49,128); p.vergeC=mk565(98,69,149);
      p.waterDeep=mk565(34,31,114); p.waterLight=mk565(51,92,184);
    } else if(era==1) {
      p.roadA=mk565(89,97,116); p.roadB=mk565(107,114,129);
      p.curbA=mk565(255,53,36); p.curbB=mk565(255,244,220);
      p.vergeA=tint565(p.vergeA,265,301,183); p.vergeB=tint565(p.vergeB,235,288,180);
    } else if(era==2) {
      p.roadA=mk565(71,76,80); p.roadB=mk565(74,82,82);
      p.vergeA=tint565(p.vergeA,270,223,181,20,5,1);
      p.vergeB=tint565(p.vergeB,270,229,193,30,5,1);
      p.centerLine=mk565(255,180,44);
    }
    return p;
  }
  static void spikes(uint16_t* d,int x,int y,int w) {
    for(int s:{-1,1}) for(int j:{-19,19}) {
      const int origin=x+s*w;
      lens(d,origin,y+j,5,7,0x1063);
      for(int k=-4;k<=4;++k) {
        const int tip=origin+s*(18-std::abs(k)*4);
        fillRect(d,std::min(origin,tip),y+j+k,std::abs(tip-origin)+1,1,
                 k<0 ? 0xfffe : k==0 ? 0xff06 : 0x5410);
      }
    }
  }
  // Rounded GT body, canopy, side intakes and a separate raised transom for boats.
  static void sculpt(uint16_t* d,int x,int y,int w,int h,int era,bool boat,bool hero,
                     bool rival,int bank,int variant) {
    const uint16_t ink=mk565(10,21,37),glass=mk565(29,67,91);
    const uint16_t paint=hero ? (era==3 ? mk565(255,159,44) : era==2 ? 0xf7bc:0x07fd) :
      rival ? (variant%2?0xf982:0xd907) : (variant%3==0?0xe739:variant%3==1?0x467c:0x95ba);
    const uint16_t light=tint565(paint,282,278,277,31,42,52);
    const uint16_t shade=tint565(paint,177,145,171);
    lens(d,x+4,y+5,w+3,h+2,boat?0x2495:0x20e6);
    if (!boat) {
      for(int s:{-1,1}) for (int j:{-1,1})
        capsule(d,x+s*(w-1)-3,y+j*h/2-7,7,15,3,ink);
      if(hero) spikes(d,x,y,w);
    } else {
      for(int s:{-1,1}) for(int i=0;i<44;++i)
        fillRect(d,x+s*(w-3+i*2/5),y+h-10+i,2+(i%3),1,(i/6)%2?0x9eff:0xf7ff);
    }
    for(int k=-h;k<=h;++k) {
      if(y+k<0 || y+k>=480) continue;
      auto* row=d+(y+k)*800;
      const int q=k*100/h, cx=x-bank*k/h;
      int a=w;
      if(boat) a=std::max(1,w*(100-(q<0?q*q/102:q*q/410))/100);
      else if(era==3) a=w-(q<0?std::max(0,-q-64)*std::max(0,-q-64)/113:
                                  std::max(0,q-70)*std::max(0,q-70)/103)
                         -std::max(0,36-std::abs(q))/12;
      else if(era==2) a=w-std::max(0,std::abs(q)-77)/4;
      else a=w-std::max(0,-q-49)/6;
      a=std::max(2,a);
      fillSpan(row,cx-a-1,cx+a+2,ink);
      if(std::abs(k)==h) continue;
      fillSpan(row,cx-a,cx+a+1,shade);
      fillSpan(row,cx-a+2,cx+a-3,paint);
      fillSpan(row,cx-a+3,cx-a+6,light);
      if(q<-36) fillSpan(row,cx-a/3,cx+a/3,light);
      if(q>-43 && q<55) {
        const int b=std::max(3,a-4-(q*q)/460);
        fillSpan(row,cx-b,cx+b+1,ink);
        if(q<-4 || q>27) {
          fillSpan(row,cx-b+2,cx+b-1,glass);
          fillSpan(row,cx-b+3,cx-b+6,q<-15 ? 0x969d:0x4496);
        } else if(!boat) fillSpan(row,cx-b+3,cx+b-2,light);
      }
    }
    for(int s:{-1,1}) {
      capsule(d,x+s*w/2-4,y+h-7,9,4,2,0xfa24);
      if(!boat) capsule(d,x+bank+s*(w-8)-4,y-h+6,9,4,2,0xfffe);
    }
    if(hero || rival) {
      capsule(d,x-bank-w+1,y+h-13,w*2,5,2,ink);
      fillRect(d,x-bank-w+3,y+h-13,w*2-4,1,light);
    }
    if(rival) {
      lens(d,x,y-2,10,5,ink);
      fillRect(d,x-8,y-4,7,4,0x063f); fillRect(d,x+1,y-4,7,4,0xf982);
    }
  }
  static void dialFace(uint16_t* d,int x,int y,int speed,uint16_t accent) {
    fillDisc(d,x,y,42,0x0842); fillDisc(d,x,y,40,0x9cb4); fillDisc(d,x,y,38,0x1105);
    for(int j=0;j<=24;++j) {
      const int p=98+j*8;
      const int u=tourCosQ12(p),v=tourSinQ12(p);
      const int t=j%4 ? 31:27;
      stroke(d,x+u*t/4096,y+v*t/4096,x+u*35/4096,y+v*35/4096,j%4?0:1,j>19?0xfae5:0xaffe);
    }
    const int angle=98+std::clamp(speed*192/240,0,192);
    stroke(d,x,y,x+tourCosQ12(angle)*28/4096,y+tourSinQ12(angle)*28/4096,1,accent);
    fillDisc(d,x,y,5,0xffff);
    char s[12]; std::snprintf(s,sizeof(s),"%d",speed);
    drawCenteredText(d,x-38,76,y+14,s,0xffff,2);
  }
  static void rear(uint16_t* d,int x,int y,int w,bool boat,bool rival,int era,int kind) {
    const uint16_t color = rival ? 0xf9a5 : (kind==1?0xd71c:0x469c);
    const int h=w*3/4;
    if (x+w<0 || x-w>=800) return;
    lens(d,x,y,w+4,w/6+1,boat?0xbfff:0x2187);
    if(boat) {
      for(int s:{-1,1}) stroke(d,x+s*w/3,y,x+s*(w+6),y+w/3,w/16,0xe7ff);
      if(kind==ENTITY_WATER_SAILBOAT) {
        for(int k=0;k<h*2;++k) fillRect(d,x,y-3*h+k,k/2+1,1,0xfff1);
      }
    } else {
      for(int s:{-1,1}) capsule(d,x+s*w*3/4-w/7,y-w/3,w/3+1,w/3+2,2,0x0862);
    }
    const int r=era==0?1:w/4;
    const int roof=kind==ENTITY_CARGO_VAN?h*2:h;
    capsule(d,x-w*7/10,y-roof,14*w/10,roof*4/5,r,color);
    capsule(d,x-w*6/10,y-roof+w/12,12*w/10,roof-h*6/10,r,0x1949);
    capsule(d,x-w,y-h*2/3,2*w,h*3/5,r,color);
    capsule(d,x-w+2,y-h/2,2*w-4,h/4,2,0x18c5);
    for(int s:{-1,1}) capsule(d,x+s*w*2/3-w/5,y-h/2,w*2/5,h/6+1,2,0xf9c4);
    fillRect(d,x-w/6,y-h/3,w/3,h/7+1,0xfff6);
    if(rival) {
      fillRect(d,x-w/3,y-roof-3,w/3,5,0x07ff);
      fillRect(d,x,y-roof-3,w/3,5,0xf800);
    }
  }
  // Both cameras consume identical longitudinal distances and lateral offsets.
  // Project each road row back onto the route. Entities use the inverse mapping.
  static void cockpit(const GrandTourEngine& e,const TerrainPalette& p,
                      GrandTourRenderScratch& sc,uint16_t* d) {
    const auto& spec=e.currentSpec();
    const bool boat=spec.vehicle==TOUR_VEHICLE_BOAT;
    const bool night=spec.lighting==TOUR_LIGHT_TWILIGHT;
    const bool dusk=spec.lighting==TOUR_LIGHT_GOLDEN;
    const int era=e.sceneryEra(),body=e.playerEra(),dist=e.worldDistPx();
    const bool neon=era==0,ice=spec.terrain==TOUR_TERRAIN_SNOW;
    const bool dry=spec.terrain==TOUR_TERRAIN_DESERT || spec.terrain==TOUR_TERRAIN_CANYON;
    const bool town=spec.terrain==TOUR_TERRAIN_DOWNTOWN || spec.terrain==TOUR_TERRAIN_HARBOR_CHANNEL;
    const int bank=int(e.playerBank()*18);
    const int me=e.playerScreenX();
    constexpr int horizon=148,origin=GrandTourEngine::kPlayerScreenY;
    const uint16_t accent=body==0?0xfaf9:body==1?0x07fe:body==2?0xfff8:boat?0x27f9:0xfd04;
    for(int y=0;y<=horizon;++y) {
      const int a=neon?y/10*10:y;
      const uint16_t sky=neon ? mk565(47+a,14+a/4,118+a/2) :
        night ? mk565(15+a/3,20+a/3,55+a/2) : dusk ? mk565(95+a,94+a/2,164-a/3) :
        mk565(26+a,122+a*3/4,202+a/3);
      fillSpan(d+y*800,0,800,sky);
    }
    const int sun=576-bank;
    fillDisc(d,sun,91,38,night?0x9cde:neon?0xfe0c:0xffb4);
    fillDisc(d,sun,91,32,night?0xdfff:0xfffa);
    if(neon) for(int i=0;i<5;++i) fillRect(d,sun-34,89+i*6,69,2,0xd09b);
    if (!night && !neon) for(int i=0;i<6;++i) {
      const int x=(i*189+dist/150)%935-60, y=57+(i*17)%45;
      lens(d,x,y,64,3,0xf7ff); lens(d,x-17,y-4,27,6,0xf7ff);
    }
    for(int i=0;i<2;++i) for(int x=0;x<800;) {
      const int u=x+dist/(i?21:51)+bank*2;
      const int step=town ? 14 : neon ? 6:2;
      int rise=32-i*13+(tourSinQ12(u/2)+tourSinQ12(u/5+37*i))/325+
                tourSinQ12(u+13)/645;
      if(town) rise=13+(int((unsigned(u/14)*2654435761U)>>25)%63);
      const int y=horizon-std::max(1,rise);
      fillRect(d,x,y,step,horizon-y+1,neon?(i?0x20e9:0x512e):
        dry?(i?0xa327:0xdcad):ice?(i?0x9ddb:0xe7be):night?(i?0x1927:0x41ef):(i?0x32ec:0x6c53));
      if(town) for(int k=y+3;k<horizon;k+=8) fillRect(d,x+3,k,4,3,dusk||night?0xff4c:0x950f);
      x+=step;
    }
    if(sc.service) sc.service();
    const int ramp=e.rampY();
    for(int y=horizon+1;y<382;++y) {
      if(sc.service && y%64==0) sc.service();
      const int t=y-horizon;
      const int z=std::min(1800,26400/t-120);
      const int pos=dist+z;
      int16_t cx,hw;
      e.roadGeometryAtScreenY(origin-z,cx,hw);
      const int center=400+(int(cx)-me)*t/91;
      const int half=int(hw)*t/91;
      sc.rowCenterX[y]=int16_t(center); sc.rowHalfW[y]=int16_t(half);
      const int l=center-half,r=center+half;
      const int strokeWidth=1+t/40;
      auto* row=d+800*y;
      fillSpan(row,0,800,(pos&64)?p.vergeA:p.vergeB);
      if(spec.terrain==TOUR_TERRAIN_HIGHWAY)
        fillSpan(row,r+10+t/4,800,(pos&32)?mk565(22,152,186):mk565(45,170,192));
      const bool bridge=spec.terrain==TOUR_TERRAIN_RIVER_BRIDGE;
      if(bridge) fillSpan(row,0,800,(pos&32)?p.waterLight:p.waterDeep);
      const bool onRamp=ramp>=-60 && origin-z<=ramp && origin-z>ramp-103;
      if (boat && !onRamp) {
        fillSpan(row,l,r,(pos&32)?p.waterDeep:p.waterLight);
        const int streak=int(unsigned(pos)*197u%unsigned(2*half+1));
        fillSpan(row,l+streak,l+streak+strokeWidth*4,p.waterFoam);
        for(int s:{-1,1}) {
          const int edge=center+s*half;
          fillSpan(row,edge-strokeWidth,edge+strokeWidth,p.waterFoam);
        }
      } else {
        const auto asphalt=(pos&64)?p.roadA:p.roadB;
        fillSpan(row,l,r,asphalt);
        if (neon && (pos&63)<3) fillSpan(row,l,r,0x9a7c);
        for(int s:{-1,1}) {
          const int edge=center+s*half;
          fillSpan(row,edge-2*strokeWidth,edge+2*strokeWidth,(pos&32)?p.curbA:p.curbB);
          const int line=edge-s*strokeWidth*4;
          fillSpan(row,line-strokeWidth,line+strokeWidth,p.laneLine);
          const int lane=center+s*half/3;
          if((pos&63)<31) fillSpan(row,lane-strokeWidth,lane+strokeWidth,p.centerLine);
        }
      }
      if(onRamp) {
        const int k=half/3;
        fillSpan(row,center-k,center+k,(pos&16)?0x1b70:0x236d);
        const int q=(pos&31)*k/32;
        for(int s:{-1,1}) fillSpan(row,center+s*q-strokeWidth*2,center+s*q+strokeWidth*2,0xff24);
      }
    }
    for(int k=10;k>=0;--k) {
      const int z=k*103+102-dist%103, y=horizon+26400/(z+120);
      const int a=std::max(3,(y-horizon)/7);
      for(int s:{-1,1}) {
        const int x=sc.rowCenterX[y]+s*(sc.rowHalfW[y]+a);
        if(x<-80||x>880) continue;
        fillRect(d,x-a/6,y-2*a,a/3+1,2*a,0x10c4);
        if(boat || spec.terrain==TOUR_TERRAIN_RIVER_BRIDGE) {
          fillRect(d,x-a/3,y-2*a,a*2/3+1,a,0xffbe);
          lens(d,x,y-2*a,a/2+1,a/2+1,s==1?0x07b3:0xf984);
        } else if(dry) {
          capsule(d,x-a/3,y-5*a,2*a/3+1,5*a,a/3,0x2b69);
          capsule(d,x-a,y-3*a,2*a,a/2+1,a/4,0x2b69);
          capsule(d,x-a,y-4*a,a/2+1,3*a/2,a/4,0x2b69);
        } else if(town) {
          fillRect(d,x-a/6,y-6*a,a/3+1,6*a,0x3249);
          lens(d,x,y-6*a,a,a/3+1,0xffb1);
        } else if(ice||spec.terrain==TOUR_TERRAIN_FOREST) {
          for(int i=0;i<5*a;++i) fillRect(d,x-i/4,y-6*a+i,i/2+1,1,
                    ice&&i<a*2 ? 0xffff : i%a==0 ? 0x2269 : 0x138b);
        } else {
          lens(d,x,y-3*a,2*a,2*a,neon?0x61f2:0x12e9);
          lens(d,x-a/2,y-4*a,a,a,neon?0xfb7d:0x5dc9);
        }
      }
    }
    auto projectY=[](int z){ return horizon+26400/(std::max(0,z)+120); };
    auto projectX=[&](int y,float lane){return sc.rowCenterX[y]+int(lane*sc.rowHalfW[y]);};
    for(int i=0;i<GrandTourEngine::kMaxHazards;++i) {
      const auto& h=e.hazards()[i];
      if(!h.active || h.screenY>origin) continue;
      const int y=projectY(origin-int(h.screenY)),x=projectX(y,h.laneNorm);
      const int a=std::max(5,int(h.radiusPx)*(y-horizon)/91);
      lens(d,x,y,a,a/3,0x18c5);
      if(h.kind>=HAZARD_ROAD_CONES) {
        for(int k=0;k<a;++k) fillRect(d,x-k/2,y-a+k,k+1,1,(k*3/a==1)?0xffff:0xfa24);
      }
    }
    int order[GrandTourEngine::kMaxEntities],n=0;
    const auto* actors=e.entities();
    for(int i=0;i<GrandTourEngine::kMaxEntities;++i) {
      if(!actors[i].active || actors[i].screenY>origin+12) continue;
      int j=n++;
      while(j && actors[order[j-1]].screenY>actors[i].screenY) {
        order[j]=order[j-1]; --j;
      }
      order[j]=i;
    }
    for(int i=0;i<n;++i) {
      const auto& a=actors[order[i]];
      const int y=projectY(origin-int(a.screenY));
      const int x=projectX(y,a.laneNorm),w=std::max(8,int(a.halfW)*(y-horizon)/91);
      const bool rival=(a.kind>=2&&a.kind<=4)||a.kind==7;
      rear(d,x,y,w,boat,rival,era,a.kind);
    }
    if(e.inFlight() && e.firedKit()<Kit::Tacks) {
      const int y=projectY(origin-e.effectY()),x=projectX(y,e.effectLane());
      stroke(d,x,y,x,y+25,3,0xfb84); lens(d,x,y,5,11,0xffff);
    }
    if(e.shotAge()<135 && e.firedKit()==Kit::Burst) {
      const int y=projectY(origin-e.shotEndY());
      for(int s:{-1,1}) stroke(d,400+s*90,367,projectX(y,e.playerLaneNorm()),y,1,0xff82);
    }
    if(e.flashAge()<240 && e.shotEndY()<origin) {
      const int y=projectY(origin-e.shotEndY());
      const int x=400+(e.shotEndX()-me)*(y-horizon)/91;
      fillDisc(d,x,y-10,28-e.flashAge()/10,0xfd24);
      fillDisc(d,x,y-10,17-e.flashAge()/15,0xffff);
    }
    if (e.approachingRamp()) drawCenteredHaloText(d,200,400,123,boat?"LAND RAMP":"LAUNCH RAMP",0xff67,0x0084,2);
    if (ice) drawSnowFlakes(dist,e.telemetry().simTicks,d);
    // A shallow rear-view mirror lets a pursuer or a trap stay in view.
    capsule(d,292,56,216,49,15,0x0843); capsule(d,296,60,208,39,12,0x755b);
    for(int i=0;i<26;++i) fillRect(d,365-2*i,73+i,70+4*i,1,boat?p.waterLight:p.roadB);
    for(int i=0;i<GrandTourEngine::kMaxEntities;++i) {
      const auto& a=actors[i];
      if(!a.active||a.screenY<=origin) continue;
      const int x=400+int(49*(a.laneNorm-e.playerLaneNorm()));
      rear(d,x,94,12,boat,a.tail,era,a.kind);
    }
    if(e.inFlight() && e.firedKit()>=Kit::Tacks) lens(d,400,95,16,3,0x0831);
    // Projected hood, stitched binnacle, raked pillars and a banked wheel.
    for(int y=0;y<480;++y) {
      auto* row=d+800*y;
      const int k=std::max(0,114-y/3);
      if(k>0) for(int s:{-1,1}) {
        int x=s>0?800-k:k;
        fillSpan(row,x-18,x+18,0x1926);
        fillSpan(row,x-4,x+4,0x638e);
      }
      if(y<344) continue;
      const int f=y-344;
      if(y<399) {
        const int w=boat ? f*7 : 112+int(std::sqrt(float(f*1150)));
        fillSpan(row,400-w,400+w,accent);
        fillSpan(row,399-w,407-w,0xfffa);
        fillSpan(row,393+w,401+w,0xac28);
        for(int s:{-1,1}) {
          const int x=400+s*(63+f*2);
          if(!boat) fillSpan(row,x-11,x+11,0x1926);
        }
      }
      if(y>=366) {
        const int edge=std::max(0,330-(y-366)*18);
        fillSpan(row,0,400-edge,0x18e5); fillSpan(row,400+edge,800,0x18e5);
        if(y<385) fillSpan(row,400-edge-6,400-edge,0x8c72);
      }
    }
    fillRect(d,0,439,800,41,0x0843);
    lens(d,400,440,239,59,0x08a4);
    dialFace(d,243,410,int(e.playerSpeedKmh()),accent);
    dialFace(d,557,410,int(e.targetSpeedKmh()),accent);
    for(int j=0;j<=128;++j) {
      const int x=400+tourCosQ12(j+128)*104/4096;
      const int y=474+tourSinQ12(j+128)*98/4096;
      fillDisc(d,x,y,10,0x420a);
    }
    for(int j=0;j<=128;j+=2) {
      const int x=400+tourCosQ12(j+128)*104/4096;
      const int y=474+tourSinQ12(j+128)*98/4096;
      fillDisc(d,x,y,7,std::abs(j-64-bank)<4 ? accent:0x0862);
    }
    for(int s:{-1,1}) stroke(d,400,450,400+s*90,421+s*bank,7,0x740f);
    lens(d,400,452,48,25,0x2106);
    drawCenteredText(d,345,110,411,boat?"MARINE":"GT",accent,3);
    drawCenteredText(d,345,110,436,"OPEN TOY",0xf7ff,1);
    if(sc.service) sc.service();
  }

  static inline void fillSpan(uint16_t* row, int x0, int x1, uint16_t color) {
    if (x0 < 0) x0 = 0;
    if (x1 > SCREEN_W) x1 = SCREEN_W;
    if (x1 <= x0) return;
    // An out-of-line four-byte memcpy here costs up to 192,000 calls per
    // frame on the S3. Write 16 pixels at a time. The two halves of each
    // word are identical, so this works in either byte order.
#if defined(__GNUC__)
    if (reinterpret_cast<uintptr_t>(row+x0) & 2U) row[x0++] = color;
    using Pair [[gnu::may_alias]] = uint32_t;
    const uint32_t pair = uint32_t(color) * 0x10001U;
    while (x0 + 16 <= x1) {
      auto* out = reinterpret_cast<Pair*>(row+x0);
      out[0] = pair;
      out[1] = pair;
      out[2] = pair;
      out[3] = pair;
      out[4] = pair;
      out[5] = pair;
      out[6] = pair;
      out[7] = pair;
      x0 += 16;
    }
#endif
    for (; x0 < x1; ++x0) row[x0] = color;
  }

  static inline void fillSpanBlend(uint16_t* row, int x0, int x1, uint16_t color) {
    if (x0 < 0) x0 = 0;
    if (x1 > SCREEN_W) x1 = SCREEN_W;
    for (int x = x0; x < x1; ++x) {
      row[x] = blend565Half(row[x], color);
    }
  }

  static void fillRect(uint16_t* dst, int x, int y, int w, int h, uint16_t c) {
    const int x0 = std::max(0, x);
    const int y0 = std::max(0, y);
    const int x1 = std::min(SCREEN_W, x + w);
    const int y1 = std::min(SCREEN_H, y + h);
    for (int py = y0; py < y1; ++py) {
      fillSpan(dst + size_t(py) * SCREEN_W, x0, x1, c);
    }
  }

  static void fillRectBlend(uint16_t* dst, int x, int y, int w, int h, uint16_t c) {
    const int x0 = std::max(0, x);
    const int y0 = std::max(0, y);
    const int x1 = std::min(SCREEN_W, x + w);
    const int y1 = std::min(SCREEN_H, y + h);
    for (int py = y0; py < y1; ++py) {
      fillSpanBlend(dst + size_t(py) * SCREEN_W, x0, x1, c);
    }
  }

  static void drawRectOutline(uint16_t* dst, int x, int y, int w, int h, uint16_t c, int t = 2) {
    fillRect(dst, x, y, w, t, c);
    fillRect(dst, x, y + h - t, w, t, c);
    fillRect(dst, x, y, t, h, c);
    fillRect(dst, x + w - t, y, t, h, c);
  }

  static void fillDisc(uint16_t* dst, int cx, int cy, int r, uint16_t c, bool blend = false) {
    if (r <= 0) return;
    const int r2 = r * r;
    const int y0 = std::max(0, cy - r);
    const int y1 = std::min(SCREEN_H - 1, cy + r);
    for (int y = y0; y <= y1; ++y) {
      const int dy = y - cy;
      int dx = r;
      while (dx > 0 && (dx * dx + dy * dy) > r2) --dx;
      uint16_t* row = dst + size_t(y) * SCREEN_W;
      if (blend) {
        fillSpanBlend(row, cx - dx, cx + dx + 1, c);
      } else {
        fillSpan(row, cx - dx, cx + dx + 1, c);
      }
    }
  }

  static void drawText(uint16_t* dst, int x, int y, const char* text, uint16_t c, int scale = 2) {
    if (!text || scale < 1) return;
    int cx = x;
    for (size_t i = 0; text[i] != '\0'; ++i) {
      const uint8_t* g = road_chase::render_detail::glyph3x5Ext(text[i]);
      for (int r = 0; r < 5; ++r) {
        const uint8_t bits = g[r];
        for (int col = 0; col < 3; ++col) {
          if ((bits & (4u >> col)) == 0u) continue;
          fillRect(dst, cx + col * scale, y + r * scale, scale, scale, c);
        }
      }
      cx += 4 * scale;
    }
  }

  static void drawHaloText(uint16_t* dst, int x, int y, const char* text, uint16_t fg, uint16_t halo, int scale = 2) {
    if (!text || scale < 1) return;
    const int pad = (scale >= 2) ? 2 : 1;
    int cx = x;
    for (size_t i = 0; text[i] != '\0'; ++i) {
      const uint8_t* g = road_chase::render_detail::glyph3x5Ext(text[i]);
      for (int r = 0; r < 5; ++r) {
        const uint8_t bits = g[r];
        for (int col = 0; col < 3; ++col) {
          if ((bits & (4u >> col)) == 0u) continue;
          fillRect(dst, cx + col * scale - pad, y + r * scale - pad, scale + 2 * pad, scale + 2 * pad, halo);
        }
      }
      cx += 4 * scale;
    }
    drawText(dst, x, y, text, fg, scale);
  }

  static void drawCenteredText(uint16_t* dst, int boxX, int boxW, int y, const char* text, uint16_t c, int scale = 2) {
    const int tw = road_chase::render_detail::textWidth(text, scale);
    drawText(dst, boxX + (boxW - tw) / 2, y, text, c, scale);
  }

  static void drawCenteredHaloText(uint16_t* dst, int boxX, int boxW, int y, const char* text, uint16_t fg, uint16_t halo, int scale = 2) {
    const int tw = road_chase::render_detail::textWidth(text, scale);
    drawHaloText(dst, boxX + (boxW - tw) / 2, y, text, fg, halo, scale);
  }

  static TerrainPalette buildPalette(GrandTourTerrain terrain, GrandTourLighting light) {
    TerrainPalette p{};
    switch (terrain) {
      case TOUR_TERRAIN_DESERT:
      case TOUR_TERRAIN_FOREST:
      case TOUR_TERRAIN_HIGHWAY:
        p.vergeA = mk565(74, 152, 72);
        p.vergeB = mk565(58, 134, 62);
        p.vergeC = mk565(96, 174, 84);
        p.shoulder = mk565(174, 168, 148);
        p.curbA = mk565(228, 86, 68);
        p.curbB = mk565(242, 240, 232);
        p.roadA = mk565(58, 64, 72);
        p.roadB = mk565(50, 56, 64);
        p.laneLine = mk565(242, 244, 248);
        p.centerLine = mk565(248, 198, 56);
        p.shadow = mk565(24, 34, 28);
        p.accentA = mk565(42, 110, 56);
        p.accentB = mk565(222, 118, 78);
        p.waterDeep = mk565(36, 118, 176);
        p.waterLight = mk565(88, 176, 214);
        p.waterFoam = mk565(232, 248, 252);
        break;

      case TOUR_TERRAIN_RIVER_BRIDGE:
        p.vergeA = mk565(26, 108, 174);
        p.vergeB = mk565(34, 128, 194);
        p.vergeC = mk565(76, 174, 224);
        p.shoulder = mk565(138, 152, 168);
        p.curbA = mk565(198, 92, 54);
        p.curbB = mk565(214, 222, 232);
        p.roadA = mk565(74, 82, 92);
        p.roadB = mk565(64, 72, 82);
        p.laneLine = mk565(244, 246, 250);
        p.centerLine = mk565(250, 206, 66);
        p.shadow = mk565(14, 48, 82);
        p.accentA = mk565(178, 186, 198);
        p.accentB = mk565(216, 104, 58);
        p.waterDeep = mk565(22, 96, 158);
        p.waterLight = mk565(92, 188, 232);
        p.waterFoam = mk565(228, 246, 254);
        break;

      case TOUR_TERRAIN_LAKE:
        p.vergeA = mk565(64, 140, 74);
        p.vergeB = mk565(50, 118, 60);
        p.vergeC = mk565(218, 198, 148);  // Sandy lake shore
        p.shoulder = mk565(198, 182, 134);
        p.curbA = mk565(126, 214, 226);
        p.curbB = mk565(216, 248, 252);
        p.roadA = mk565(24, 154, 178);
        p.roadB = mk565(18, 138, 166);
        p.laneLine = mk565(142, 224, 234);
        p.centerLine = mk565(84, 196, 214);
        p.shadow = mk565(12, 74, 96);
        p.accentA = mk565(152, 110, 72);
        p.accentB = mk565(46, 112, 58);
        p.waterDeep = mk565(18, 132, 162);
        p.waterLight = mk565(92, 208, 224);
        p.waterFoam = mk565(236, 252, 254);
        break;

      case TOUR_TERRAIN_CANYON:
        p.vergeA = mk565(198, 98, 56);
        p.vergeB = mk565(164, 72, 42);
        p.vergeC = mk565(226, 142, 82);
        p.shoulder = mk565(212, 156, 98);
        p.curbA = mk565(186, 86, 48);
        p.curbB = mk565(236, 188, 128);
        p.roadA = mk565(84, 72, 66);
        p.roadB = mk565(74, 62, 58);
        p.laneLine = mk565(246, 234, 206);
        p.centerLine = mk565(250, 196, 62);
        p.shadow = mk565(82, 34, 22);
        p.accentA = mk565(76, 134, 66);   // Saguaro green
        p.accentB = mk565(236, 166, 102); // Sandstone highlight
        p.waterDeep = mk565(140, 58, 34);
        p.waterLight = mk565(218, 128, 72);
        p.waterFoam = mk565(246, 214, 164);
        break;

      case TOUR_TERRAIN_SNOW:
        p.vergeA = mk565(224, 238, 248);
        p.vergeB = mk565(196, 218, 236);
        p.vergeC = mk565(244, 250, 254);
        p.shoulder = mk565(186, 208, 228);
        p.curbA = mk565(244, 250, 254);
        p.curbB = mk565(156, 188, 214);
        p.roadA = mk565(82, 96, 114);
        p.roadB = mk565(72, 86, 104);
        p.laneLine = mk565(246, 250, 254);
        p.centerLine = mk565(252, 186, 52);
        p.shadow = mk565(120, 148, 176);
        p.accentA = mk565(42, 96, 78);    // Alpine spruce
        p.accentB = mk565(244, 118, 42);  // Orange snow pole
        p.waterDeep = mk565(132, 168, 202);
        p.waterLight = mk565(212, 232, 248);
        p.waterFoam = mk565(252, 254, 255);
        break;

      case TOUR_TERRAIN_DOWNTOWN:
        p.vergeA = mk565(132, 138, 148);  // Sidewalk plaza
        p.vergeB = mk565(112, 118, 128);
        p.vergeC = mk565(162, 168, 178);
        p.shoulder = mk565(92, 98, 108);
        p.curbA = mk565(184, 190, 200);
        p.curbB = mk565(132, 138, 148);
        p.roadA = mk565(46, 52, 62);
        p.roadB = mk565(38, 44, 54);
        p.laneLine = mk565(234, 242, 248);
        p.centerLine = mk565(248, 204, 72);
        p.shadow = mk565(22, 26, 34);
        p.accentA = mk565(76, 208, 224);  // Cyan city glow
        p.accentB = mk565(252, 196, 86);  // Warm window glow
        p.waterDeep = mk565(44, 54, 72);
        p.waterLight = mk565(92, 112, 138);
        p.waterFoam = mk565(248, 236, 184);
        break;

      case TOUR_TERRAIN_HARBOR_CHANNEL:
      default:
        p.vergeA = mk565(98, 104, 112);   // Granite sea cliffs
        p.vergeB = mk565(74, 82, 92);
        p.vergeC = mk565(132, 140, 146);
        p.shoulder = mk565(116, 124, 132);
        p.curbA = mk565(222, 244, 252);   // Breaking surf ring
        p.curbB = mk565(120, 204, 232);
        p.roadA = mk565(18, 92, 162);
        p.roadB = mk565(14, 78, 144);
        p.laneLine = mk565(74, 164, 218);
        p.centerLine = mk565(56, 142, 204);
        p.shadow = mk565(8, 42, 86);
        p.accentA = mk565(226, 68, 56);   // Lighthouse red stripe
        p.accentB = mk565(248, 244, 232); // Lighthouse white
        p.waterDeep = mk565(12, 68, 132);
        p.waterLight = mk565(64, 164, 224);
        p.waterFoam = mk565(238, 250, 255);
        break;
    }

    // Subtle per-chapter lighting mood tinting (computed once per frame, zero per-pixel cost!).
    if (light == TOUR_LIGHT_GOLDEN) {
      auto golden = [](uint16_t c) { return tint565(c, 274, 248, 212, 12, 4, -8); };
      p.vergeA = golden(p.vergeA); p.vergeB = golden(p.vergeB); p.vergeC = golden(p.vergeC);
      p.shoulder = golden(p.shoulder); p.roadA = golden(p.roadA); p.roadB = golden(p.roadB);
      p.waterDeep = golden(p.waterDeep); p.waterLight = golden(p.waterLight);
    } else if (light == TOUR_LIGHT_TWILIGHT) {
      auto twi = [](uint16_t c) { return tint565(c, 188, 196, 238, -6, -4, 14); };
      p.vergeA = twi(p.vergeA); p.vergeB = twi(p.vergeB); p.vergeC = twi(p.vergeC);
      p.shoulder = twi(p.shoulder); p.roadA = twi(p.roadA); p.roadB = twi(p.roadB);
      p.waterDeep = twi(p.waterDeep); p.waterLight = twi(p.waterLight);
    } else if (light == TOUR_LIGHT_MORNING) {
      auto morn = [](uint16_t c) { return tint565(c, 252, 260, 268, 4, 6, 8); };
      p.vergeA = morn(p.vergeA); p.vergeB = morn(p.vergeB); p.vergeC = morn(p.vergeC);
    }
    if (terrain==TOUR_TERRAIN_DESERT) {
      p.vergeA=mk565(239,174,91); p.vergeB=mk565(250,193,111);
      p.vergeC=mk565(219,138,73); p.shoulder=mk565(170,94,59);
    } else if (terrain==TOUR_TERRAIN_FOREST) {
      p.vergeA=mk565(32,75,43); p.vergeB=mk565(34,86,59);
      p.vergeC=mk565(22,56,46); p.shoulder=mk565(141,128,80);
    }
    return p;
  }

  static void drawTerrainScanlines(const GrandTourChapterSpec& spec,
                                   const TerrainPalette& pal,
                                   int32_t worldPx,
                                   uint32_t animTick,
                                   const GrandTourRenderScratch& scratch,
                                   uint16_t* dst) {
    const bool isBoat = (spec.vehicle == TOUR_VEHICLE_BOAT);
    const bool isBridge = (spec.terrain == TOUR_TERRAIN_RIVER_BRIDGE);
    const bool isCanyon = (spec.terrain == TOUR_TERRAIN_CANYON);
    const bool isDowntown = (spec.terrain == TOUR_TERRAIN_DOWNTOWN);
    const bool isSnow = (spec.terrain == TOUR_TERRAIN_SNOW);

    for (int y = 0; y < SCREEN_H; ++y) {
      if (scratch.service && (y & 63) == 0) scratch.service();
      uint16_t* row = dst + size_t(y)*SCREEN_W;
      const int32_t wY = worldPx + (GrandTourEngine::kPlayerScreenY - y);
      const int cx = scratch.rowCenterX[y];
      const int hw = scratch.rowHalfW[y];
      const int leftEdge = cx - hw;
      const int rightEdge = cx + hw;

      const bool bandAlt = ((wY >> 5) & 1) != 0;
      const int curbLen = isBridge ? 24 : 28;
      const bool curbAlt = (((wY / curbLen) & 1) != 0);

      // --- Left & Right Verges ---
      if (isBridge) {
        // Shimmering wide river across both flanks with animated diagonal current bands!
        const uint16_t rivCol = (((wY + int32_t(animTick * 2U)) >> 4) & 1) ? pal.vergeA : pal.vergeB;
        fillSpan(row, 0, leftEdge - 14, rivCol);
        fillSpan(row, rightEdge + 14, SCREEN_W, rivCol);
        // Animated river sparkle streaks
        const int sparkPhase = int((wY * 3 + int32_t(animTick * 5U)) & 255);
        if ((wY & 15) < 3) {
          const int lx = (sparkPhase * 2) % std::max(32, leftEdge - 32);
          fillSpan(row, lx, lx + 26, pal.vergeC);
          const int rx = rightEdge + 36 + ((sparkPhase * 3) % std::max(32, SCREEN_W - rightEdge - 64));
          fillSpan(row, rx, rx + 26, pal.vergeC);
        }
        // Dramatic bridge drop shadow cast onto river on the right side
        fillSpan(row, rightEdge + 14, rightEdge + 38, pal.shadow);
        // Steel girder truss rails flanking the bridge deck
        fillSpan(row, leftEdge - 14, leftEdge, curbAlt ? pal.curbA : pal.curbB);
        fillSpan(row, leftEdge - 16, leftEdge - 14, pal.shadow);
        fillSpan(row, rightEdge, rightEdge + 14, curbAlt ? pal.curbA : pal.curbB);
        fillSpan(row, rightEdge + 14, rightEdge + 16, pal.shadow);
      } else if (isBoat) {
        // Lake or Harbor coastlines framing wide shimmering navigable water
        const int shoreWave = (tourSinQ12((wY >> 2) + 19) * 14) >> 12;
        const int lShore = leftEdge - 12 + shoreWave;
        const int rShore = rightEdge + 12 - shoreWave;
        fillSpan(row, 0, lShore - 18, bandAlt ? pal.vergeA : pal.vergeB);
        fillSpan(row, lShore - 18, lShore, pal.vergeC);
        fillSpan(row, lShore, leftEdge + 6, curbAlt ? pal.curbA : pal.curbB);

        fillSpan(row, rightEdge - 6, rShore, curbAlt ? pal.curbA : pal.curbB);
        fillSpan(row, rShore, rShore + 18, pal.vergeC);
        fillSpan(row, rShore + 18, SCREEN_W, bandAlt ? pal.vergeA : pal.vergeB);
      } else if (isCanyon) {
        // Stepped red-rock mesa strata along canyon walls
        const int cliffWob = (tourSinQ12(wY >> 2) * 16) >> 12;
        const int lRim = leftEdge - 26 + cliffWob;
        const int rRim = rightEdge + 26 - cliffWob;
        fillSpan(row, 0, lRim - 48, pal.vergeC);
        fillSpan(row, lRim - 48, lRim - 16, bandAlt ? pal.vergeA : pal.vergeB);
        fillSpan(row, lRim - 16, lRim, pal.shadow);
        fillSpan(row, lRim, leftEdge - 8, pal.shoulder);
        fillSpan(row, leftEdge - 8, leftEdge, curbAlt ? pal.curbA : pal.curbB);

        fillSpan(row, rightEdge, rightEdge + 8, curbAlt ? pal.curbA : pal.curbB);
        fillSpan(row, rightEdge + 8, rRim, pal.shoulder);
        fillSpan(row, rRim, rRim + 16, pal.shadow);
        fillSpan(row, rRim + 16, rRim + 54, bandAlt ? pal.vergeA : pal.vergeB);
        fillSpan(row, rRim + 54, SCREEN_W, pal.vergeC);
      } else if (isDowntown) {
        // Sidewalk tiles + urban curb
        const bool tileLine = (wY & 31) < 2;
        const uint16_t walkCol = tileLine ? pal.vergeB : pal.vergeA;
        fillSpan(row, 0, leftEdge - 10, walkCol);
        fillSpan(row, leftEdge - 10, leftEdge, pal.curbA);
        fillSpan(row, rightEdge, rightEdge + 10, pal.curbA);
        fillSpan(row, rightEdge + 10, SCREEN_W, walkCol);
      } else if (isSnow) {
        // Snowfields + sculpted raised snowbank berms
        const int drift = (tourSinQ12(wY >> 3) * 12) >> 12;
        fillSpan(row, 0, leftEdge - 24 + drift, bandAlt ? pal.vergeA : pal.vergeB);
        fillSpan(row, leftEdge - 24 + drift, leftEdge - 10, pal.vergeC);
        fillSpan(row, leftEdge - 10, leftEdge, pal.curbB);

        fillSpan(row, rightEdge, rightEdge + 10, pal.curbB);
        fillSpan(row, rightEdge + 10, rightEdge + 24 - drift, pal.vergeC);
        fillSpan(row, rightEdge + 24 - drift, SCREEN_W, bandAlt ? pal.vergeA : pal.vergeB);
      } else {
        // Coastal Highway rolling meadows + gravel shoulder + crisp curb
        const int contour = (tourSinQ12(wY >> 3) * 18) >> 12;
        fillSpan(row, 0, leftEdge - 72 + contour, pal.vergeC);
        fillSpan(row, leftEdge - 72 + contour, leftEdge - 20, bandAlt ? pal.vergeA : pal.vergeB);
        fillSpan(row, leftEdge - 20, leftEdge - 8, pal.shoulder);
        fillSpan(row, leftEdge - 8, leftEdge, curbAlt ? pal.curbA : pal.curbB);

        fillSpan(row, rightEdge, rightEdge + 8, curbAlt ? pal.curbA : pal.curbB);
        fillSpan(row, rightEdge + 8, rightEdge + 20, pal.shoulder);
        fillSpan(row, rightEdge + 20, rightEdge + 72 - contour, bandAlt ? pal.vergeA : pal.vergeB);
        fillSpan(row, rightEdge + 72 - contour, SCREEN_W, pal.vergeC);
      }

      // --- Road Asphalt or Navigable Waterway Surface ---
      if (isBoat) {
        const bool waveBand = (((wY + int32_t(animTick * 2U)) >> 4) & 1) != 0;
        fillSpan(row, leftEdge + 6, rightEdge - 6, waveBand ? pal.roadA : pal.roadB);
        // Sunlit water caustic ripples across the channel
        const int rip = (tourSinQ12(((wY * 3) >> 2) + int32_t(animTick * 3U)) * (hw - 42)) >> 12;
        if ((wY & 15) < 3) {
          fillSpan(row, cx + rip - 22, cx + rip + 22, pal.waterLight);
          fillSpan(row, cx - rip - 14, cx - rip + 14, pal.waterFoam);
        }
        // Subtle dashed channel center markers
        if (((wY / 44) & 3) == 0 && (wY % 44) < 12) {
          fillSpan(row, cx - 2, cx + 2, pal.laneLine);
        }
      } else {
        const uint16_t roadCol = (((wY >> 4) & 1) != 0) ? pal.roadA : pal.roadB;
        fillSpan(row, leftEdge, rightEdge, roadCol);

        // Bridge expansion joints
        if (isBridge && (wY & 63) < 3) {
          fillSpan(row, leftEdge + 4, rightEdge - 4, pal.shoulder);
        }

        // Downtown pedestrian zebra crosswalks every 256 px
        if (isDowntown && (wY & 255) < 22) {
          for (int zx = leftEdge + 18; zx < rightEdge - 24; zx += 24) {
            fillSpan(row, zx, zx + 13, pal.laneLine);
          }
        }

        // Solid outer road edge lines
        fillSpan(row, leftEdge + 7, leftEdge + 11, pal.laneLine);
        fillSpan(row, rightEdge - 11, rightEdge - 7, pal.laneLine);

        // Dashed 3-lane dividers
        const bool dashOn = ((wY & 63) < 34);
        if (dashOn) {
          const int laneOff = hw / 3;
          fillSpan(row, cx - laneOff - 2, cx - laneOff + 2, pal.laneLine);
          fillSpan(row, cx + laneOff - 2, cx + laneOff + 2, pal.laneLine);
        }

        // Double center road stripe (amber/gold)
        if (isCanyon || isSnow) {
          if (dashOn) {
            fillSpan(row, cx - 3, cx + 3, pal.centerLine);
          }
        } else {
          fillSpan(row, cx - 5, cx - 2, pal.centerLine);
          fillSpan(row, cx + 2, cx + 5, pal.centerLine);
        }
      }
      // The coast follows the outer shoulder. Use a second, slower wave
      // for the beach and small tints for whitecaps, all anchored to world Y.
      if (spec.terrain == TOUR_TERRAIN_HIGHWAY) {
        const bool west = spec.lap == 2;
        const bool late = spec.lighting == TOUR_LIGHT_GOLDEN;
        {
          const int d = worldPx + SCREEN_H - y;
          int width = (west ? scratch.rowCenterX[y] : SCREEN_W - scratch.rowCenterX[y]) -
              scratch.rowHalfW[y] - 110 + tourSinQ12(d/3) / 210;
          if (width > 0) {
          auto band = [&](int a, int b, uint16_t c) {
            a = std::max(0,a);
            if (b > a) fillSpan(row,west ? a : SCREEN_W-b, west ? b : SCREEN_W-a,c);
          };
          band(0,width,late ? mk565(240,183,109) : mk565(246,221,157));
          width -= 17 + tourCosQ12(d/2 + int(animTick/3))/950;
          band(0,width,mk565(209,244,227));
          band(0,width-3,mk565(69,201,191));
          band(0,width-18,late ? mk565(30,105,143) : mk565(12,139,178));
          if ((d & 31) == 0) band(width-57,width-39,mk565(130,219,226));
          }
        }
      }
    }
  }

  static void drawSceneryLandmarks(const GrandTourChapterSpec& spec,
                                   const TerrainPalette& pal,
                                   int32_t worldPx,
                                   uint32_t animTick,
                                   const GrandTourRenderScratch& scratch,
                                   uint16_t* dst) {
    const int32_t stride = (spec.terrain == TOUR_TERRAIN_DOWNTOWN) ? 96 :
                           (spec.terrain == TOUR_TERRAIN_RIVER_BRIDGE) ? 140 : 88;
    const int32_t firstIdx = (worldPx - 160) / stride;
    const int32_t lastIdx = (worldPx + SCREEN_H + 160) / stride;

    for (int32_t idx = firstIdx; idx <= lastIdx; ++idx) {
      const int32_t landmarkWorldY = idx * stride;
      const int sy = GrandTourEngine::kPlayerScreenY - (landmarkWorldY - worldPx);
      if (sy < -70 || sy > SCREEN_H + 70) continue;

      const int cy = std::max(0, std::min(SCREEN_H - 1, sy));
      const int cx = scratch.rowCenterX[cy];
      const int hw = scratch.rowHalfW[cy];
      const int leftX = cx - hw;
      const int rightX = cx + hw;
      const uint32_t h = uint32_t(idx * 2654435761u);

      if (spec.terrain == TOUR_TERRAIN_FOREST) {
        // Layered spruce canopies. Wrap the pattern in world space.
        for (int side : {-1,1}) {
          for (int j=0;j<6;++j) {
            const int x = (side<0?leftX:rightX)+side*(27+37*j+int((h>>(j*3))&15U));
            if (x < -24 || x > SCREEN_W+24) continue;
            const int y = sy + ((j*37 + int(h&7U))%99)-46;
            const int r = 18+int((h>>(j*2))&7U);
            fillDisc(dst,x+6,y+9,r,mk565(14,40,41));
            for (int u=0;u<3;u++) {
              const int tip=y-8-u*8;
              const int width=r-4*u;
              for(int z=0;z<width;++z) {
                fillRect(dst,x-z,tip+z,2*z+1,1,mk565(21+u*10,86+u*22,68+u*10));
                fillRect(dst,x-z,tip+z,z+1,1,mk565(64+u*12,147+u*20,85+u*5));
              }
            }
          }
        }
      } else if (spec.terrain == TOUR_TERRAIN_DESERT) {
        for (int side : {-1,1}) {
          int x=(side<0?leftX:rightX)+side*(40+int((h>>(side<0?3:15))&63U));
          int y=sy + side*23;
          const auto shade=mk565(182,99,54);
          fillDisc(dst,x+11,y+14,17,shade);
          if (((idx+side*2)&3)==0) {
            fillRect(dst,x-18,y-17,36,41,mk565(153,72,49));
            fillRect(dst,x-21,y-21,32,36,mk565(220,108,61));
            fillRect(dst,x-20,y-21,29,6,mk565(254,172,87));
            fillRect(dst,x-21,y-6,31,3,mk565(249,149,78));
          } else {
            const auto cactus=mk565(37,104,73);
            fillRect(dst,x-5,y-22,11,47,cactus);
            fillRect(dst,x-4,y-20,3,42,mk565(143,188,86));
            fillRect(dst,x-17,y+3,17,7,cactus);
            fillRect(dst,x-17,y-9,7,17,cactus);
            fillRect(dst,x+4,y-5,15,7,cactus);
            fillRect(dst,x+12,y-17,7,18,cactus);
            fillRect(dst,x-2,y-26,6,6,mk565(223,46,50));
          }
        }
      } else if (spec.terrain == TOUR_TERRAIN_HIGHWAY) {
        drawTreeCluster(dst, leftX - 42 - int(h & 31U), sy, pal.accentA, pal.vergeC, pal.shadow, 18 + int((h >> 5) & 7U));
        drawTreeCluster(dst, rightX + 42 + int((h >> 8) & 31U), sy + 14, pal.accentA, pal.vergeC, pal.shadow, 17 + int((h >> 12) & 7U));
        if ((idx & 3) == 0 && leftX > 110) {
          // Coastal villa with terracotta roof
          const int vx = leftX - 96;
          fillRect(dst, vx + 5, sy - 14, 42, 30, pal.shadow);
          fillRect(dst, vx, sy - 18, 42, 30, mk565(242, 234, 216));
          fillRect(dst, vx + 3, sy - 15, 36, 12, pal.accentB);
          fillRect(dst, vx + 16, sy + 1, 10, 8, mk565(74, 104, 132));
        }
        // Highway overhead route gantry every 5th stride
        if ((idx % 5) == 0 && sy >= 0 && sy < SCREEN_H - 14) {
          drawOverheadGantry(dst, leftX - 10, rightX + 10, sy, mk565(34, 118, 76), "TOUR ROUTE");
        }
      } else if (spec.terrain == TOUR_TERRAIN_RIVER_BRIDGE) {
        // Stone bridge piers & passing river barges below
        fillRect(dst, leftX - 24, sy - 10, 12, 20, pal.accentA);
        fillRect(dst, rightX + 12, sy - 10, 12, 20, pal.accentA);
        // Steel arch truss crossbeam overhead every 3rd span
        if ((idx % 3) == 0 && sy >= 0 && sy < SCREEN_H - 10) {
          fillRectBlend(dst, leftX - 14, sy + 6, (rightX - leftX) + 28, 6, pal.shadow);
          fillRect(dst, leftX - 14, sy - 2, (rightX - leftX) + 28, 7, pal.accentB);
          fillRect(dst, leftX - 14, sy + 1, (rightX - leftX) + 28, 2, pal.accentA);
        }
        // Scenic river barge gliding beneath the bridge
        if ((idx & 1) == 0 && leftX > 92) {
          const int bx = 26 + int((h >> 6) % uint32_t(std::max(24, leftX - 78)));
          const int by = sy + int((animTick >> 1) & 15U) - 8;
          fillRect(dst, bx - 9, by + 18, 18, 10, pal.waterFoam);
          fillRect(dst, bx - 10, by - 16, 20, 34, mk565(132, 74, 48));
          fillRect(dst, bx - 7, by - 10, 14, 18, mk565(198, 166, 118));
          fillRect(dst, bx - 6, by + 10, 12, 6, mk565(240, 242, 246));
        }
      } else if (spec.terrain == TOUR_TERRAIN_LAKE) {
        // Lakeside wooden piers & shoreline pines
        if (leftX > 52) {
          drawTreeCluster(dst, std::max(18, leftX - 36), sy, pal.accentB, pal.vergeA, pal.shadow, 15);
          if ((idx & 1) == 0) {
            fillRect(dst, leftX - 22, sy - 6, 36, 12, pal.accentA);
            fillRect(dst, leftX - 20, sy - 4, 32, 2, mk565(194, 148, 98));
          }
        }
        if (rightX < SCREEN_W - 52) {
          drawTreeCluster(dst, std::min(SCREEN_W - 18, rightX + 36), sy + 16, pal.accentB, pal.vergeA, pal.shadow, 15);
          if ((idx & 1) != 0) {
            fillRect(dst, rightX - 14, sy - 6, 36, 12, pal.accentA);
            fillRect(dst, rightX - 12, sy - 4, 32, 2, mk565(194, 148, 98));
          }
        }
      } else if (spec.terrain == TOUR_TERRAIN_CANYON) {
        // Desert boulders, saguaro cacti, and red sandstone arches
        const int lx = leftX - 44 - int(h & 31U);
        const int rx = rightX + 44 + int((h >> 6) & 31U);
        drawSaguaro(dst, lx, sy, pal.accentA, pal.shadow);
        fillDisc(dst, rx, sy + 12, 13 + int((h >> 10) & 7U), pal.shadow);
        fillDisc(dst, rx - 3, sy + 9, 12 + int((h >> 10) & 7U), pal.vergeB);
        fillDisc(dst, rx - 5, sy + 6, 7, pal.accentB);
        if ((idx % 6) == 0 && sy >= 0 && sy < SCREEN_H - 18) {
          // Natural sandstone canyon arch spanning overhead
          fillRectBlend(dst, leftX - 18, sy + 10, (rightX - leftX) + 36, 8, pal.shadow);
          fillRect(dst, leftX - 22, sy - 4, (rightX - leftX) + 44, 14, pal.vergeA);
          fillRect(dst, leftX - 16, sy - 2, (rightX - leftX) + 32, 4, pal.accentB);
        }
      } else if (spec.terrain == TOUR_TERRAIN_SNOW) {
        // Snow-dusted alpine spruce trees, cozy chalets, and orange marker poles
        const int lx = leftX - 40 - int(h & 31U);
        const int rx = rightX + 40 + int((h >> 7) & 31U);
        drawSnowSpruce(dst, lx, sy, pal.accentA, pal.vergeC, pal.shadow);
        drawSnowSpruce(dst, rx, sy + 18, pal.accentA, pal.vergeC, pal.shadow);
        // Orange reflective alpine road-edge marker poles
        fillRect(dst, leftX - 12, sy - 6, 4, 14, pal.accentB);
        fillRect(dst, leftX - 12, sy - 6, 4, 3, mk565(254, 250, 210));
        fillRect(dst, rightX + 8, sy - 6, 4, 14, pal.accentB);
        fillRect(dst, rightX + 8, sy - 6, 4, 3, mk565(254, 250, 210));
        if ((idx % 3) == 0 && rightX < SCREEN_W - 110) {
          const int chx = rightX + 46;
          fillRect(dst, chx + 4, sy - 16, 46, 34, pal.shadow);
          fillRect(dst, chx, sy - 20, 46, 34, mk565(132, 84, 52));
          fillRect(dst, chx - 3, sy - 22, 52, 14, mk565(242, 248, 254));
          fillRect(dst, chx + 10, sy - 2, 10, 10, mk565(252, 206, 86));  // Warm chalet window
          fillRect(dst, chx + 26, sy - 2, 10, 10, mk565(252, 206, 86));
        }
      } else if (spec.terrain == TOUR_TERRAIN_DOWNTOWN) {
        // Crisp architectural city blocks + glowing windows + street lamps
        if (leftX > 72) {
          drawCityBlock(dst, 8, sy - 38, leftX - 34, 74, h, pal, spec.lighting == TOUR_LIGHT_TWILIGHT);
        }
        if (rightX < SCREEN_W - 72) {
          drawCityBlock(dst, rightX + 26, sy - 34, SCREEN_W - rightX - 34, 74, h ^ 0x55AAu, pal,
                        spec.lighting == TOUR_LIGHT_TWILIGHT);
        }
        // Street lamp post + subtle warm light pool
        fillDisc(dst, leftX - 6, sy, 14, pal.accentB, true);
        fillDisc(dst, leftX - 6, sy, 4, mk565(255, 246, 204));
        fillDisc(dst, rightX + 6, sy, 14, pal.accentB, true);
        fillDisc(dst, rightX + 6, sy, 4, mk565(255, 246, 204));
      } else if (spec.terrain == TOUR_TERRAIN_HARBOR_CHANNEL) {
        // Granite coastal rock outcrops & iconic striped red/white lighthouse islets!
        if (leftX > 56) {
          const int lx = std::max(26, leftX - 36);
          fillDisc(dst, lx, sy, 22, pal.waterFoam);
          fillDisc(dst, lx, sy, 17, pal.vergeB);
          if ((idx % 3) == 0) {
            drawLighthouse(dst, lx, sy, animTick, pal.accentA, pal.accentB);
          }
        }
        if (rightX < SCREEN_W - 56) {
          const int rx = std::min(SCREEN_W - 26, rightX + 36);
          fillDisc(dst, rx, sy + 14, 21, pal.waterFoam);
          fillDisc(dst, rx, sy + 14, 16, pal.vergeB);
          if ((idx % 3) == 1) {
            drawLighthouse(dst, rx, sy + 14, animTick + 40U, pal.accentA, pal.accentB);
          }
        }
      }
    }
  }

  static void drawTreeCluster(uint16_t* dst, int x, int y, uint16_t darkLeaf, uint16_t lightLeaf, uint16_t shadow, int r) {
    fillDisc(dst, x + 6, y + 6, r, shadow, true);
    fillDisc(dst, x, y, r, darkLeaf);
    fillDisc(dst, x - 4, y - 4, (r * 2) / 3, lightLeaf);
    fillDisc(dst, x + 5, y - 2, r / 2, lightLeaf);
  }

  static void drawSnowSpruce(uint16_t* dst, int x, int y, uint16_t pine, uint16_t snowTop, uint16_t shadow) {
    fillDisc(dst, x + 5, y + 6, 15, shadow, true);
    fillDisc(dst, x, y, 15, pine);
    fillDisc(dst, x - 3, y - 3, 10, snowTop);
    fillDisc(dst, x + 4, y + 2, 5, snowTop);
  }

  static void drawSaguaro(uint16_t* dst, int x, int y, uint16_t green, uint16_t shadow) {
    fillRect(dst, x + 3, y - 10, 7, 22, shadow);
    fillRect(dst, x - 2, y - 12, 6, 24, green);
    fillRect(dst, x - 9, y - 6, 7, 4, green);
    fillRect(dst, x - 9, y - 12, 4, 8, green);
    fillRect(dst, x + 4, y - 2, 7, 4, green);
    fillRect(dst, x + 7, y - 9, 4, 9, green);
  }

  static void drawCityBlock(uint16_t* dst, int x, int y, int w, int h, uint32_t seed, const TerrainPalette& pal, bool twilight) {
    if (w < 24 || h < 24) return;
    static constexpr uint16_t kRoofColors[4] = {
        mk565(72, 84, 102), mk565(94, 78, 88), mk565(64, 96, 108), mk565(88, 92, 98)};
    const uint16_t roof = kRoofColors[seed & 3U];
    const uint16_t edge = tint565(roof, 175, 175, 185);
    fillRect(dst, x + 6, y + 6, w, h, pal.shadow);
    fillRect(dst, x, y, w, h, roof);
    drawRectOutline(dst, x, y, w, h, edge, 2);
    // Glowing architectural window grid / rooftop skylight bays
    const uint16_t winCol = twilight ? (((seed >> 2) & 1U) ? pal.accentB : pal.accentA) : mk565(178, 214, 232);
    for (int wy = y + 8; wy < y + h - 12; wy += 14) {
      for (int wx = x + 8; wx < x + w - 12; wx += 14) {
        if (((seed + uint32_t(wx * 3 + wy)) & 3U) != 0U) {
          fillRect(dst, wx, wy, 8, 7, winCol);
        } else {
          fillRect(dst, wx, wy, 8, 7, edge);
        }
      }
    }
  }

  static void drawLighthouse(uint16_t* dst, int x, int y, uint32_t animTick, uint16_t red, uint16_t white) {
    // Rotating golden lantern beam
    const int beamDir = (tourCosQ12(int32_t(animTick * 4U)) * 36) >> 12;
    fillRectBlend(dst, std::min(x, x + beamDir), y - 5, std::abs(beamDir) + 6, 10, mk565(254, 232, 120));
    fillDisc(dst, x, y, 12, white);
    fillDisc(dst, x, y, 9, red);
    fillDisc(dst, x, y, 5, white);
    fillDisc(dst, x, y, 3, mk565(255, 240, 128));
  }

  static void drawOverheadGantry(uint16_t* dst, int x0, int x1, int y, uint16_t signBg, const char* label) {
    const int w = x1 - x0;
    if (w < 80) return;
    fillRectBlend(dst, x0, y + 14, w, 8, mk565(18, 22, 26));
    fillRect(dst, x0, y, w, 6, mk565(176, 186, 196));
    const int sw = 124;
    const int sx = (x0 + x1 - sw) / 2;
    fillRect(dst, sx, y - 6, sw, 20, signBg);
    drawRectOutline(dst, sx, y - 6, sw, 20, mk565(242, 246, 250), 2);
    drawCenteredText(dst, sx, sw, y + 1, label, mk565(248, 250, 252), 1);
  }

  static void drawShoreRamp(int y, const GrandTourRenderScratch& scratch, uint16_t* dst) {
    const int cy = std::max(0, std::min(SCREEN_H - 1, y));
    const int x0 = scratch.rowCenterX[cy] - scratch.rowHalfW[cy];
    const int w = scratch.rowHalfW[cy] * 2;
    fillRect(dst, x0, y - 16, w, 32, mk565(156, 118, 76));
    for (int py = y - 14; py < y + 16; py += 6) {
      fillRect(dst, x0, py, w, 2, mk565(112, 82, 50));
    }
    fillRect(dst, x0, y - 18, w, 4, mk565(228, 248, 254));
    fillRect(dst, x0, y + 16, w, 4, mk565(228, 248, 254));
  }

  static void drawFinishArch(int y, const GrandTourRenderScratch& scratch, uint16_t* dst) {
    const int cy = std::max(0, std::min(SCREEN_H - 1, y));
    const int x0 = scratch.rowCenterX[cy] - scratch.rowHalfW[cy] - 10;
    const int w = scratch.rowHalfW[cy] * 2 + 20;
    // Checkered road line + golden victory banner
    for (int cx = x0; cx < x0 + w; cx += 12) {
      const bool alt = (((cx - x0) / 12) & 1) != 0;
      fillRect(dst, cx, y - 10, 12, 10, alt ? mk565(250, 250, 252) : mk565(22, 26, 32));
      fillRect(dst, cx, y, 12, 10, alt ? mk565(22, 26, 32) : mk565(250, 250, 252));
    }
    drawRectOutline(dst, x0, y - 12, w, 24, mk565(248, 204, 62), 2);
  }

  static void drawHazard(const TourHazard& h, int x, int y, uint32_t animTick, uint16_t* dst) {
    if (h.kind == HAZARD_OIL_SLICK) {
      fillDisc(dst, x, y, 15, mk565(20, 22, 28));
      fillDisc(dst, x - 3, y - 3, 10, mk565(46, 36, 78));
      fillDisc(dst, x + 4, y + 2, 6, mk565(32, 86, 98));
    } else if (h.kind == HAZARD_SMOKE_PUFF) {
      fillDisc(dst, x - 6, y, 12, mk565(188, 194, 204), true);
      fillDisc(dst, x + 6, y - 3, 11, mk565(224, 228, 236), true);
      fillDisc(dst, x, y + 4, 10, mk565(204, 210, 218), true);
    } else if (h.kind == HAZARD_ROAD_CONES) {
      for (int c = -1; c <= 1; ++c) {
        const int cx = x + c * 11;
        fillRect(dst, cx - 4, y - 4, 9, 9, mk565(242, 106, 32));
        fillRect(dst, cx - 2, y - 2, 5, 5, mk565(250, 248, 242));
      }
    } else if (h.kind == HAZARD_BUOY_RED || h.kind == HAZARD_BUOY_GREEN) {
      const int ringR = 13 + int((animTick >> 2) & 3U);
      fillDisc(dst, x, y, ringR, mk565(224, 248, 254), true);
      const uint16_t col = (h.kind == HAZARD_BUOY_RED) ? mk565(232, 62, 52) : mk565(42, 198, 108);
      fillDisc(dst, x, y, 9, col);
      fillDisc(dst, x, y, 4, mk565(250, 250, 246));
    } else {
      // Floating drift log
      fillRect(dst, x - 16, y - 5, 32, 10, mk565(214, 242, 250));
      fillRect(dst, x - 14, y - 4, 28, 8, mk565(136, 92, 54));
      fillRect(dst, x - 10, y - 2, 20, 2, mk565(178, 132, 86));
    }
  }

  static void drawParticle(const TourParticle& p, uint16_t* dst) {
    const int x = int(p.x);
    const int y = int(p.y);
    const int s = int(p.sizePx);
    uint16_t col = mk565(236, 250, 255);
    if (p.kind == PARTICLE_SPARK) col = mk565(254, 214, 72);
    else if (p.kind == PARTICLE_SMOKE) col = mk565(192, 198, 206);
    else if (p.kind == PARTICLE_WAKE) col = mk565(198, 242, 252);
    fillRect(dst, x - s / 2, y - s / 2, s, s, col);
  }

  static void drawPlayerCar(int x,
                            int y,
                            int bankPx,
                            bool shimmer,
                            GrandTourLighting light,
                            bool braking,
                            uint16_t* dst) {
    // Soft headlight cones ahead (brighter in twilight/snow)
    const int coneH = (light == TOUR_LIGHT_TWILIGHT) ? 62 : 34;
    for (int i=0; i<coneH; ++i) {
      const int half = 2 + i/6;
      for (int side : {-1,1}) {
        const int bx = x + side*(9 + i/8) + bankPx * i / coneH;
        fillRectBlend(dst, bx-half, y-26-i, half*2, 1, mk565(246-i,232-i,164-i));
      }
    }

    // Offset ground drop shadow
    fillRectBlend(dst, x - 14 + 5, y - 24 + 6, 30, 52, mk565(12, 16, 20));

    // Tires
    const uint16_t tire = mk565(22, 24, 28);
    fillRect(dst, x - 17, y - 18, 4, 11, tire);
    fillRect(dst, x + 13, y - 18, 4, 11, tire);
    fillRect(dst, x - 17, y + 8, 4, 12, tire);
    fillRect(dst, x + 13, y + 8, 4, 12, tire);

    // Sculpted OpenToy silver-teal spy coupe body
    const uint16_t bodyBase = shimmer ? mk565(252, 236, 152) : mk565(214, 228, 236);
    const uint16_t bodyHi = mk565(246, 252, 254);
    const uint16_t bodyTrim = mk565(34, 176, 164);
    const uint16_t outline = mk565(34, 46, 58);

    fillRect(dst, x - 14, y - 25, 28, 50, outline);
    fillRect(dst, x - 12, y - 23, 24, 46, bodyBase);
    fillRect(dst, x - 9, y - 27, 18, 5, bodyBase);  // Tapered front nose
    fillRect(dst, x - 6 + bankPx / 2, y - 22, 12, 12, bodyHi);  // Hood specular highlight
    // Teal twin spy stripes
    fillRect(dst, x - 3 + bankPx / 2, y - 26, 2, 49, bodyTrim);
    fillRect(dst, x + 1 + bankPx / 2, y - 26, 2, 49, bodyTrim);

    // Wraparound dark navy cockpit windshield & rear glass
    fillRect(dst, x - 10, y - 9, 20, 16, mk565(24, 42, 66));
    fillRect(dst, x - 8, y - 7, 16, 4, mk565(118, 184, 214));  // Glass glare
    fillRect(dst, x - 8, y + 9, 16, 6, mk565(26, 44, 68));

    // Rear aero wing + glowing ruby taillights
    fillRect(dst, x - 13, y + 20, 26, 4, outline);
    const uint16_t tailCol = braking ? mk565(255, 76, 56) : mk565(214, 42, 42);
    fillRect(dst, x - 11, y + 22, 7, 3, tailCol);
    fillRect(dst, x + 4, y + 22, 7, 3, tailCol);
    // Chrome mirrors and side vents.
    for (int side : {-1, 1}) {
      fillRect(dst,x + side*15 - 2,y - 8,5,3,bodyHi);
      fillRect(dst,x + side*10 - 1,y - 5,2,15,bodyTrim);
      for (int i=0; i<3; ++i) fillRect(dst,x+side*7-2,y-20+3*i,5,1,outline);
    }
    // Crisp headlights
    fillRect(dst, x - 11, y - 25, 5, 3, mk565(255, 248, 198));
    fillRect(dst, x + 6, y - 25, 5, 3, mk565(255, 248, 198));
  }

  static void drawPlayerBoat(int x, int y, int bankPx, bool shimmer, uint32_t animTick, uint16_t* dst) {
    // Dramatic V-wake foam behind stern
    for (int step = 0; step < 5; ++step) {
      const int wy = y + 28 + step * 9 + int((animTick & 3U) * 2U);
      const int spread = 10 + step * 6;
      fillRect(dst, x - spread - 3, wy, 5, 5, mk565(222, 248, 254));
      fillRect(dst, x + spread - 2, wy, 5, 5, mk565(222, 248, 254));
    }
    // Rooster tail center plume
    fillRect(dst, x - 3, y + 27, 6, 16 + int((animTick & 3U) * 3U), mk565(244, 252, 255));

    // Water shadow
    fillRectBlend(dst, x - 12 + 4, y - 22 + 5, 24, 50, mk565(8, 52, 78));

    const uint16_t hull = shimmer ? mk565(254, 236, 152) : mk565(244, 248, 252);
    const uint16_t coral = mk565(236, 92, 64);
    const uint16_t navy = mk565(22, 48, 82);

    // Pointed hydro-runabout bow + stepped hull
    fillRect(dst, x - 3 + bankPx / 2, y - 30, 6, 6, coral);
    fillRect(dst, x - 7 + bankPx / 2, y - 24, 14, 7, hull);
    fillRect(dst, x - 11, y - 17, 22, 10, hull);
    fillRect(dst, x - 13, y - 7, 26, 32, hull);
    drawRectOutline(dst, x - 13, y - 7, 26, 32, navy, 2);

    // Coral deck accent stripes & marine windshield
    fillRect(dst, x - 9, y - 14, 4, 34, coral);
    fillRect(dst, x + 5, y - 14, 4, 34, coral);
    fillRect(dst, x - 9, y - 4, 18, 12, navy);
    fillRect(dst, x - 7, y - 2, 14, 3, mk565(132, 214, 236));
    // Outboard motor housing
    fillRect(dst, x - 4, y + 23, 8, 6, mk565(54, 62, 72));
  }

  static void drawEntityVehicle(const TourEntity& e,
                                int x,
                                int y,
                                GrandTourLighting light,
                                uint32_t animTick,
                                uint16_t* dst) {
    static constexpr uint16_t kCivColors[6] = {
        mk565(236, 188, 58),   // Taxi mustard
        mk565(74, 156, 226),   // Sky coupe
        mk565(228, 96, 84),    // Coral hatch
        mk565(84, 186, 134),   // Mint sedan
        mk565(232, 222, 198),  // Cream wagon
        mk565(152, 124, 206),  // Lavender GT
    };
    const uint16_t shadow = mk565(14, 18, 22);
    const uint16_t glass = mk565(28, 44, 64);

    if (e.kind == ENTITY_WATER_SAILBOAT) {
      // Peaceful sailboat with billowed white & striped sail
      fillRectBlend(dst, x - 10 + 5, y - 16 + 6, 22, 38, mk565(10, 56, 82));
      fillRect(dst, x - 4, y + 20, 8, 10, mk565(212, 244, 252));
      fillRect(dst, x - 9, y - 16, 18, 36, mk565(242, 232, 206));
      fillRect(dst, x - 6, y - 22, 12, 7, mk565(242, 232, 206));
      // Billowed triangular sail
      for (int row = 0; row < 20; ++row) {
        const int sw = 4 + (row * 16) / 20;
        const uint16_t scol = ((row / 5) == 1) ? kCivColors[e.variant % 6U] : mk565(250, 252, 254);
        fillRect(dst, x - 2, y - 14 + row, sw, 2, scol);
      }
      fillRect(dst, x - 2, y - 15, 2, 24, mk565(122, 86, 54));
      return;
    }

    if (e.kind == ENTITY_WATER_CRUISER || e.kind == ENTITY_RIVAL_PATROL_BOAT) {
      const bool patrol = (e.kind == ENTITY_RIVAL_PATROL_BOAT);
      // Wake behind craft
      fillRect(dst, x - 11, y + 24, 4, 12, mk565(220, 248, 254));
      fillRect(dst, x + 7, y + 24, 4, 12, mk565(220, 248, 254));
      fillRectBlend(dst, x - 12 + 4, y - 22 + 5, 24, 48, mk565(10, 50, 78));
      const uint16_t hull = patrol ? mk565(32, 54, 96) : mk565(240, 236, 224);
      const uint16_t trim = patrol ? mk565(248, 118, 38) : mk565(156, 98, 56);
      fillRect(dst, x - 5, y - 28, 10, 7, trim);
      fillRect(dst, x - 12, y - 21, 24, 45, hull);
      drawRectOutline(dst, x - 12, y - 21, 24, 45, mk565(18, 30, 52), 2);
      fillRect(dst, x - 8, y - 10, 16, 16, patrol ? trim : glass);
      fillRect(dst, x - 6, y - 6, 12, 6, glass);
      if (patrol) {
        const bool flash = ((animTick / 6U) & 1U) != 0U;
        fillRect(dst, x - 5, y + 2, 5, 4, flash ? mk565(64, 184, 255) : mk565(255, 198, 48));
        fillRect(dst, x, y + 2, 5, 4, flash ? mk565(255, 198, 48) : mk565(64, 184, 255));
      }
      return;
    }

    // Road vehicles (civilian, cargo van, rival interceptor, sweeper SUV, gadget roadster)
    const int hw = int(e.halfW);
    const int hh = int(e.halfH);
    fillRectBlend(dst, x - hw + 5, y - hh + 6, hw * 2, hh * 2, shadow);

    if (e.kind == ENTITY_CARGO_VAN) {
      const uint16_t vanCol = ((e.variant & 1U) == 0U) ? mk565(234, 236, 240) : mk565(198, 224, 214);
      fillRect(dst, x - hw, y - hh, hw * 2, hh * 2, mk565(42, 48, 56));
      fillRect(dst, x - hw + 2, y - hh + 2, hw * 2 - 4, hh * 2 - 4, vanCol);
      fillRect(dst, x - hw + 4, y - hh + 5, hw * 2 - 8, 10, glass);
      for (int ry = y - hh + 20; ry < y + hh - 8; ry += 10) {
        fillRect(dst, x - hw + 5, ry, hw * 2 - 10, 2, mk565(174, 182, 190));
      }
    } else if (e.kind == ENTITY_RIVAL_INTERCEPTOR) {
      // Matte obsidian & crimson rival spy interceptor with flashing roof bar
      fillRect(dst, x - hw, y - hh, hw * 2, hh * 2, mk565(24, 26, 32));
      fillRect(dst, x - hw + 2, y - hh + 2, hw * 2 - 4, hh * 2 - 4, mk565(48, 34, 42));
      fillRect(dst, x - 3, y - hh + 2, 6, hh * 2 - 4, mk565(224, 52, 62));
      fillRect(dst, x - hw + 5, y - 9, hw * 2 - 10, 15, glass);
      const bool fl = ((animTick / 5U) & 1U) != 0U;
      fillRect(dst, x - 6, y - 2, 6, 4, fl ? mk565(255, 64, 56) : mk565(255, 206, 56));
      fillRect(dst, x, y - 2, 6, 4, fl ? mk565(255, 206, 56) : mk565(255, 64, 56));
    } else if (e.kind == ENTITY_RIVAL_SWEEPER_SUV) {
      // Heavy bronze/slate armored road sweeper with yellow/black striped front bumper
      fillRect(dst, x - hw, y - hh, hw * 2, hh * 2, mk565(34, 38, 44));
      fillRect(dst, x - hw + 2, y - hh + 6, hw * 2 - 4, hh * 2 - 8, mk565(142, 114, 78));
      // Striped hazard front bumper
      for (int bx = x - hw + 2; bx < x + hw - 2; bx += 6) {
        fillRect(dst, bx, y - hh, 4, 6, (((bx - x) & 4) == 0) ? mk565(248, 204, 48) : mk565(24, 24, 28));
      }
      fillRect(dst, x - hw + 5, y - 10, hw * 2 - 10, 14, glass);
      fillRect(dst, x - 4, y + 6, 8, 5, ((animTick / 6U) & 1U) ? mk565(255, 174, 42) : mk565(142, 86, 28));
    } else if (e.kind == ENTITY_RIVAL_GADGET_CAR) {
      // Lime & indigo spy roadster with cyan rear gadget bar
      fillRect(dst, x - hw, y - hh, hw * 2, hh * 2, mk565(36, 40, 74));
      fillRect(dst, x - hw + 2, y - hh + 2, hw * 2 - 4, hh * 2 - 4, mk565(132, 214, 64));
      fillRect(dst, x - hw + 5, y - 9, hw * 2 - 10, 14, mk565(42, 36, 88));
      fillRect(dst, x - hw + 4, y + hh - 6, hw * 2 - 8, 4, mk565(74, 232, 244));
    } else {
      // Friendly civilian traffic car
      const uint16_t col = kCivColors[e.variant % 6U];
      fillRect(dst, x - hw, y - hh, hw * 2, hh * 2, mk565(30, 34, 40));
      fillRect(dst, x - hw + 2, y - hh + 2, hw * 2 - 4, hh * 2 - 4, col);
      fillRect(dst, x - hw + 4, y - 9, hw * 2 - 8, 16, glass);
      fillRect(dst, x - hw + 6, y - 4, hw * 2 - 12, 8, col);
    }

    // Fender lips, mirrors, louvered glass and running lights, kept inside
    // the vehicle silhouette except for the two small mirror stems.
    for (int side : {-1,1}) {
      int edge = side < 0 ? x-hw : x+hw-3;
      fillRect(dst,edge,y-hh+6,3,10,shadow);
      fillRect(dst,edge,y+hh-16,3,10,shadow);
      fillRect(dst,edge+side*2,y-hh+14,3,3,glass);
      fillRect(dst,edge-side*4,y-hh+2,3,2,mk565(255,246,181));
    }
    if (e.kind != ENTITY_CARGO_VAN) {
      fillRect(dst,x-hw+4,y-hh+12,hw*2-8,6,glass);
      fillRect(dst,x-hw+5,y-hh+13,hw*2-13,2,mk565(110,158,189));
      fillRect(dst,x-hw+5,y+hh-14,hw*2-10,5,glass);
      fillRect(dst,x-hw+6,y+hh-12,hw*2-12,1,mk565(86,125,160));
    }
    // Blinker indicator when a rival is telegraphing a lane weave!
    if (e.blinkerDir != 0 && ((animTick / 5U) & 1U) != 0U) {
      const int bx = (e.blinkerDir < 0) ? (x - hw) : (x + hw - 4);
      fillRect(dst, bx, y - hh + 3, 4, 5, mk565(255, 204, 44));
      fillRect(dst, bx, y + hh - 8, 4, 5, mk565(255, 204, 44));
    }

    // Taillights & twilight headlights
    fillRect(dst, x - hw + 3, y + hh - 3, 5, 3, mk565(224, 54, 48));
    fillRect(dst, x + hw - 8, y + hh - 3, 5, 3, mk565(224, 54, 48));
    if (light == TOUR_LIGHT_TWILIGHT) {
      fillRectBlend(dst, x - hw + 3, y - hh - 20, 6, 20, mk565(250, 238, 174));
      fillRectBlend(dst, x + hw - 9, y - hh - 20, 6, 20, mk565(250, 238, 174));
    }
  }

  static void drawSnowFlakes(int32_t worldPx, uint32_t animTick, uint16_t* dst) {
    const uint16_t flake = mk565(248, 252, 255);
    for (int i = 0; i < 36; ++i) {
      const int sx = int((uint32_t(i * 97 + 23) + animTick * (1U + uint32_t(i & 1))) % SCREEN_W);
      const int sy = int((uint32_t(i * 53 + 17) + uint32_t(worldPx >> 1) + animTick * 3U) % SCREEN_H);
      fillRect(dst, sx, sy, (i & 3) == 0 ? 3 : 2, (i & 3) == 0 ? 3 : 2, flake);
    }
  }

  static void drawPillButton(uint16_t* dst,
                             const TourRect& r,
                             const char* line1,
                             const char* line2,
                             uint16_t bg,
                             uint16_t border,
                             uint16_t textCol,
                             bool activeDot = false,
                             uint16_t dotCol = 0U) {
    capsule(dst,r.x+1,r.y+3,r.w,r.h,15,0x0863);
    capsule(dst,r.x,r.y,r.w,r.h,15,border);
    capsule(dst,r.x+2,r.y+2,r.w-4,r.h-4,13,bg);
    if (activeDot) {
      fillRect(dst, r.x + 6, r.y + 6, 6, 6, dotCol);
    }
    if (line2 && line2[0]) {
      drawCenteredText(dst, r.x, r.w, r.y + (r.h / 2) - 12, line1, textCol, 2);
      drawCenteredText(dst, r.x, r.w, r.y + (r.h / 2) + 4, line2, textCol, 2);
    } else {
      drawCenteredText(dst, r.x, r.w, r.y + (r.h / 2) - 5, line1, textCol, 2);
    }
  }

  static void drawTourControlsAndRibbon(const GrandTourEngine& eng,
                                        const GrandTourUiHighlight& hl,
                                        bool overlayVisible,
                                        uint32_t fbUpdateFps,
                                        uint16_t* dst) {
    const GrandTourTelemetry& t = eng.telemetry();
    const uint16_t panelBg = mk565(26, 32, 42);
    const uint16_t panelHi = mk565(232, 178, 54);
    const uint16_t autoOnBg = mk565(24, 108, 92);
    const uint16_t manualBg = mk565(88, 56, 36);
    const uint16_t borderCol = mk565(142, 164, 184);
    const uint16_t textCol = mk565(244, 248, 252);
    const uint16_t haloDark = mk565(14, 18, 24);
    const uint16_t ledOn = mk565(104, 248, 178);
    const uint16_t ledOff = mk565(248, 178, 72);

    // Top-left utility pills
    drawPillButton(dst, tour_ui::kBtnApps, "APPS", nullptr,
                   hl.apps ? panelHi : panelBg, borderCol, textCol);
    drawPillButton(dst, tour_ui::kBtnPause, t.state == TOUR_STATE_PAUSED ? "PLAY" : "PAUSE", nullptr,
                   (hl.pause || t.state == TOUR_STATE_PAUSED) ? panelHi : panelBg, borderCol, textCol);
    drawPillButton(dst, tour_ui::kBtnClassic, "CLASSIC", nullptr,
                   hl.classic ? panelHi : panelBg, borderCol, textCol);

    // Top-right HUD toggle pill
    drawPillButton(dst, tour_ui::kBtnHud, "HUD", overlayVisible ? "ON" : "OFF",
                   hl.hud ? panelHi : (overlayVisible ? autoOnBg : panelBg), borderCol, textCol);

    // Top-center minimalist haloed tour stage ribbon (zero full-width opaque bar!)
    char topLine[64];
    std::snprintf(topLine, sizeof(topLine), "%02u/%02u  %s  %s",
                  unsigned(t.chapterIndex + 1U), unsigned(t.chapterCount),
                  t.chapterLabel, (t.vehicle == TOUR_VEHICLE_BOAT) ? "BOAT" : "CAR");
    drawCenteredHaloText(dst, 266, 442, 5, topLine, textCol, haloDark, 3);

    // Sleek tour progress bar + timer + live KMH
    const uint32_t secNow = t.activeTimeMs / 1000U;
    const uint32_t secTot = t.targetDurationMs / 1000U;
    char timeLine[64];
    std::snprintf(timeLine, sizeof(timeLine), "%02lu:%02lu/%02lu:%02lu  %lu KMH  LAP %u/%u",
                  static_cast<unsigned long>(secNow / 60U),
                  static_cast<unsigned long>(secNow % 60U),
                  static_cast<unsigned long>(secTot / 60U),
                  static_cast<unsigned long>(secTot % 60U),
                  static_cast<unsigned long>(t.speedKmh),
                  unsigned(t.lap), unsigned(t.totalLaps));
    drawCenteredHaloText(dst, 266, 442, 24, timeLine, mk565(250, 224, 128), haloDark, 2);

    // Thin progress rail directly below timer
    // Eight segments per lap. Cyan identifies a water leg ahead.
    for (unsigned i = 0; i < kGrandTourChapterCount; ++i) {
      const int bx = 290 + 16 * int(i) + 6 * int(i/8);
      const bool sea = kGrandTourChapters[i].vehicle == TOUR_VEHICLE_BOAT;
      const auto ink = sea ? mk565(72, 222, 255) : mk565(110, 250, 166);
      fillRect(dst, bx-1, 38, 16, 8, haloDark);
      fillRect(dst, bx, 39, 14, 6, sea ? mk565(42,108,151) : mk565(78,86,98));
      if (i <= t.chapterIndex) {
        const int w = (i < t.chapterIndex || t.victory) ? 14 :
            1 + int((t.activeTimeMs % kGrandTourChapterMs) * 13 / kGrandTourChapterMs);
        fillRect(dst, bx, 39, w, 6, ink);
        if (i == t.chapterIndex && !t.victory) fillRect(dst,bx,37,14,2,textCol);
      }
    }

    if (!t.victory) {
      const char* decades[]={"80S","90S","00S","20S"};
      char timecode[20];
      if(eng.sceneryEra()!=eng.playerEra()) {
        std::snprintf(timecode,sizeof(timecode),"%s + %s",decades[eng.sceneryEra()],decades[eng.playerEra()]);
      } else std::snprintf(timecode,sizeof(timecode),"%s%s",eng.era()?"":"AUTO ",decades[eng.sceneryEra()]);
      drawPillButton(dst,tour_ui::kBtnView,"VIEW",eng.cab()?"COCKPIT":"CHASE",hl.view?panelHi:panelBg,borderCol,textCol);
      drawPillButton(dst,tour_ui::kBtnEra,eng.sceneryEra()!=eng.playerEra()?"REMIX":"ERA",
                     timecode,hl.era?panelHi:panelBg,mk565(252,147,210),textCol);
      drawPillButton(dst,tour_ui::kBtnKit,kKitLabel[unsigned(eng.kit())],"SWITCH >",
                     hl.kit?panelHi:mk565(22,53,71),mk565(137,224,255),textCol);
      drawPillButton(dst,tour_ui::kBtnFire,eng.kit()>=Kit::Tacks?"DROP":"FIRE",nullptr,
                     (eng.shotAge()<150 || hl.fire) ? mk565(237,98,34) : mk565(147,44,26),
                     mk565(255,172,103),textCol);
      drawPillButton(dst,tour_ui::kBtnDial,"DIAL",
                     hl.dialState == 2 ? "ON" : hl.dialState ? "LOOKING" : "OFF",
                     hl.dialState == 2 ? autoOnBg : panelBg,borderCol,textCol);
    }

    // Bottom-left steering & live AUTO PILOT toggle
    drawPillButton(dst, tour_ui::kBtnSteerLeft, "<<", nullptr,
                   hl.steerLeft ? panelHi : panelBg, borderCol, textCol);
    drawPillButton(dst, tour_ui::kBtnSteerRight, ">>", nullptr,
                   hl.steerRight ? panelHi : panelBg, borderCol, textCol);
    drawPillButton(dst, tour_ui::kBtnAutoPilot, "PILOT", eng.steering() ? (eng.byDial() ? "DIAL" : "TOUCH") : t.autoPilot ? "AUTO" : "MAN",
                   hl.autoPilot ? panelHi : (t.autoPilot ? autoOnBg : manualBg),
                   t.autoPilot ? ledOn : ledOff, textCol, true, t.autoPilot ? ledOn : ledOff);

    // Bottom-right speed adjust & live AUTO SPEED toggle
    drawPillButton(dst, tour_ui::kBtnSpeedDown, "SPD-", nullptr,
                   hl.speedDown ? panelHi : panelBg, borderCol, textCol);
    drawPillButton(dst, tour_ui::kBtnSpeedUp, "SPD+", nullptr,
                   hl.speedUp ? panelHi : panelBg, borderCol, textCol);
    drawPillButton(dst, tour_ui::kBtnAutoSpeed, "SPEED", t.autoSpeed ? "AUTO" : "MAN",
                   hl.autoSpeed ? panelHi : (t.autoSpeed ? autoOnBg : manualBg),
                   t.autoSpeed ? ledOn : ledOff, textCol, true, t.autoSpeed ? ledOn : ledOff);

    // Bottom-center compact score & distance strip (haloed, no opaque box)
    char footLine[64];
    std::snprintf(footLine, sizeof(footLine), "SCORE %lu  DIST %lu.%luKM  PASS %lu  HIT %u",
                  static_cast<unsigned long>(t.score),
                  static_cast<unsigned long>(t.distanceMeters / 1000U),
                  static_cast<unsigned long>((t.distanceMeters % 1000U) / 100U),
                  static_cast<unsigned long>(t.overtakes), unsigned(eng.hits()));
    drawCenteredHaloText(dst, 156, 488, 456, footLine, textCol, haloDark, 2);

    // Opt-in diagnostic HUD (OFF by default; APP-STATUS-BAR.md compliant when toggled ON)
    if (overlayVisible) {
      char diagTop[80];
      std::snprintf(diagTop, sizeof(diagTop), "ROADCHASE V%s %s  %s  %lu FB/S",
                    SUITE_VERSION, SUITE_CREATED, SUITE_BATTERY_TEXT,
                    static_cast<unsigned long>(fbUpdateFps));
      drawCenteredHaloText(dst, 120, 560, 52, diagTop, mk565(250, 250, 252), haloDark, 2);

      char diagSub[96];
      std::snprintf(diagSub, sizeof(diagSub), "TER:%02X ENC:%02X BOAT:%u/%u BUMP:%lu AS:%lu/%lu",
                    unsigned(t.terrainsVisitedMask), unsigned(t.encountersSeenMask),
                    unsigned(t.boatChaptersVisited), unsigned(t.boatChaptersCompleted),
                    static_cast<unsigned long>(t.bumps),
                    static_cast<unsigned long>(t.autoSteerAdjusts),
                    static_cast<unsigned long>(t.autoSpeedAdjusts));
      drawCenteredHaloText(dst, 156, 488, 438, diagSub, mk565(172, 242, 224), haloDark, 1);
    }
  }

  static void drawPausedCard(uint16_t* dst) {
    fillRect(dst, 210, 176, 380, 116, mk565(22, 28, 38));
    drawRectOutline(dst, 210, 176, 380, 116, mk565(242, 198, 72), 3);
    drawCenteredText(dst, 210, 380, 200, "GRAND TOUR PAUSED", mk565(248, 250, 252), 3);
    drawCenteredText(dst, 210, 380, 246, "TAP PLAY TO RESUME", mk565(112, 228, 192), 2);
  }

  static void drawVictoryModal(const GrandTourTelemetry& t,
                               const GrandTourUiHighlight& hl,
                               uint16_t* dst) {
    fillRect(dst, 140, 74, 520, 376, mk565(18, 28, 42));
    drawRectOutline(dst, 140, 74, 520, 376, mk565(248, 206, 72), 3);

    drawCenteredText(dst, 140, 520, 96, "GRAND TOUR COMPLETE!", mk565(252, 218, 84), 3);
    drawCenteredText(dst, 140, 520, 134, "30:00 ALL TERRAINS, BOATS + RIVALS", mk565(118, 236, 198), 2);

    char line[72];
    std::snprintf(line, sizeof(line), "ACTIVE TIME: 30:00  SCORE: %lu", static_cast<unsigned long>(t.score));
    drawCenteredText(dst, 140, 520, 180, line, mk565(244, 248, 252), 2);

    std::snprintf(line, sizeof(line), "DISTANCE: %lu.%lu KM  LAPS: %u/%u",
                  static_cast<unsigned long>(t.distanceMeters / 1000U),
                  static_cast<unsigned long>((t.distanceMeters % 1000U) / 100U),
                  unsigned(t.lap), unsigned(t.totalLaps));
    drawCenteredText(dst, 140, 520, 214, line, mk565(244, 248, 252), 2);

    std::snprintf(line, sizeof(line), "TERRAINS: 9/9  BOAT CHAPTERS: %u", unsigned(t.boatChaptersCompleted));
    drawCenteredText(dst, 140, 520, 248, line, mk565(156, 224, 248), 2);

    std::snprintf(line, sizeof(line), "OVERTAKES: %lu  BUMPS: %lu",
                  static_cast<unsigned long>(t.overtakes),
                  static_cast<unsigned long>(t.bumps));
    drawCenteredText(dst, 140, 520, 282, line, mk565(244, 248, 252), 2);

    std::snprintf(line, sizeof(line), "ENCOUNTERS MASK: 0X%02X  AUTO ADJ: %lu",
                  unsigned(t.encountersSeenMask),
                  static_cast<unsigned long>(t.autoSteerAdjusts + t.autoSpeedAdjusts));
    drawCenteredText(dst, 140, 520, 316, line, mk565(184, 210, 228), 2);

    drawPillButton(dst, tour_ui::kBtnNewTour, "NEW GRAND TOUR", nullptr,
                   hl.newTour ? mk565(248, 206, 72) : mk565(38, 152, 124),
                   mk565(244, 248, 252), mk565(16, 22, 28));
  }
};

}  // namespace ws7_suite
