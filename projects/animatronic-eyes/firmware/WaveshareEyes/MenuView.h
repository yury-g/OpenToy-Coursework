// SPDX-License-Identifier: MIT
#pragma once
#include "Menu.h"
#include "Status.h"
#include <cstring>
namespace waveshare_eyes {
inline void buttonRow(uint16_t* row,int y,Rect r,const char* label,bool pressed,bool selected=false){
 if(y<r.y||y>=r.y+r.h)return;
 const uint16_t bg=pressed?0x07ff:0x1082,edge=pressed||selected?0xffff:0x7bef,ink=pressed?0x0000:0xffff;
 const int border=pressed?3:2;
 for(int x=r.x;x<r.x+r.w;x++)row[x]=(x<r.x+border||x>=r.x+r.w-border||y<r.y+border||y>=r.y+r.h-border)?edge:bg;
 const int barTop=r.y+(r.h-12)/2;
 if(selected&&y>=barTop&&y<barTop+12)for(int x=r.x+10;x<r.x+15;x++)row[x]=ink;
 textRow(row,y,r.x+(r.w-int(std::strlen(label))*12)/2,r.y+(r.h-14)/2,label,ink);
}
inline void menuLine(uint16_t* row,int y,int top,const char* text){textRow(row,y,180-int(std::strlen(text))*6,top,text,0xbdf7);}
inline void renderMenuRow(const Menu& m,int y,uint16_t* row,int battery){
 if(m.page==Page::Play){if(m.header)buttonRow(row,y,menuButton,"Menu",m.pressed(10));return;}
 char title[28];
 switch(m.page){
  case Page::Root:std::snprintf(title,sizeof title,"Menu %u of 4",(m.rootPage%4)+1);break;
  case Page::Apps:std::snprintf(title,sizeof title,"Apps");break;
  case Page::Personality:std::snprintf(title,sizeof title,"Personality %u of 2",(m.subPage%2)+1);break;
  case Page::Sound:if(m.audioReady)std::snprintf(title,sizeof title,"Sound %u of 2",(m.subPage%2)+1);else std::snprintf(title,sizeof title,"Sound");break;
  case Page::Display:if(m.lightReady)std::snprintf(title,sizeof title,"Display %u of 2",(m.subPage%2)+1);else std::snprintf(title,sizeof title,"Display");break;
  case Page::Controls:std::snprintf(title,sizeof title,"Controls %u of 3",(m.helpPage%3)+1);break;
  case Page::About:std::snprintf(title,sizeof title,"About");break;
  case Page::Performance:std::snprintf(title,sizeof title,"Performance");break;
  default:title[0]=0;
 }
 menuLine(row,y,100,title);
 for(int i=0;i<m.itemCount();i++)if(auto label=m.itemLabel(i))buttonRow(row,y,itemRect(i),label,m.pressed(i),m.selected(i));
 if(m.page==Page::Sound&&!m.audioReady){menuLine(row,y,148,"Speaker unavailable");menuLine(row,y,184,"Play still works");}
 if(m.page==Page::Display&&!m.lightReady)menuLine(row,y,206,"Backlight unavailable");
 if(m.page==Page::Controls){
  if(m.helpPage==0){menuLine(row,y,128,"Eyes 1 - poke either");menuLine(row,y,154,"Tap Menu for Apps");menuLine(row,y,186,"Fixed upright screen");menuLine(row,y,218,"BOOT RESET reserved");}
  else if(m.helpPage==1){menuLine(row,y,128,"Gallery - 17 slides");menuLine(row,y,154,"Tap L-R or swipe");menuLine(row,y,186,"Tap center to pause");menuLine(row,y,218,"Auto every 12s");}
  else {menuLine(row,y,128,"Performance restore");menuLine(row,y,156,"Hold top-center edge");menuLine(row,y,182,"for 0.8s");menuLine(row,y,214,"Release before play");}
 }
 if(m.page==Page::About){
  char id[40],volts[8],bat[24];std::snprintf(id,sizeof id,"%s v%s",activeAppName(m.appIndex()),version);batteryText(battery,volts);std::snprintf(bat,sizeof bat,"Battery %s",volts);
  menuLine(row,y,126,id);menuLine(row,y,148,created);menuLine(row,y,174,"Waveshare 1.85C");menuLine(row,y,196,"BOX V2");menuLine(row,y,222,bat);
 }
 if(m.page==Page::Performance){menuLine(row,y,126,"Hold top-center edge");menuLine(row,y,148,"for 0.8s to restore");menuLine(row,y,170,"Menu and information");}
 buttonRow(row,y,backButton,"Back",m.pressed(12));
 if(m.hasNext())buttonRow(row,y,nextButton,"Next",m.pressed(13));
}
struct FrameSnapshot {
 Menu menu;
 int battery=-1;
 unsigned persona=1;
 uint16_t color=0xffff;
 const uint16_t* galleryFrame=nullptr;
 bool galleryPaused=false;
 bool galleryBadge=false;
};
inline void renderGalleryBadgeRow(int y,uint16_t* row,bool paused,bool showBadge){
 if(!paused&&!showBadge)return;
 if(showBadge&&y>=325&&y<347){
  const int cy=336;
  for(int x=155;x<=205;x++){
   bool inPill=(x>=166&&x<=194)||((x-166)*(x-166)+(y-cy)*(y-cy)<=121)||((x-194)*(x-194)+(y-cy)*(y-cy)<=121);
   if(!inPill)continue;
   row[x]=0x18e4; // dark charcoal pill
   if(paused){
    if(y>=330&&y<342&&((x>=173&&x<177)||(x>=183&&x<187)))row[x]=0xf79c; // cream pause bars
   } else if(x>=176&&x<186){
    int halfH=(10-(x-176))*6/10;
    if(y>=cy-halfH&&y<=cy+halfH)row[x]=0xf79c; // cream play triangle
   }
  }
 } else if(paused&&y>=342&&y<=350){
  // Subtle crimson dot near 6 o'clock inner edge while paused (stays clear of top status arc)
  for(int x=176;x<=184;x++){
   int dx=x-180,dy=y-346;
   if(dx*dx+dy*dy<=16)row[x]=0xb944;
  }
 }
}
inline void renderFrameRow(const FrameSnapshot& frame,const uint8_t* mono,int y,uint16_t* row){
 if(frame.menu.playing()){
  if(frame.menu.isGallery()&&frame.galleryFrame){
   std::memcpy(row,frame.galleryFrame+y*360,360*sizeof(uint16_t));
   renderGalleryBadgeRow(y,row,frame.galleryPaused,frame.galleryBadge);
  } else {
   renderRow(mono,y,row,frame.color);
  }
 } else {
  std::fill(row,row+360,0);
 }
 renderStatusRow(y,row,frame.menu.header,frame.battery,frame.persona,frame.menu.muted,frame.menu.appIndex());
 renderMenuRow(frame.menu,y,row,frame.battery);
}
template<class EmitStrip,class ServiceStrip>
inline bool renderFrameStrips(const FrameSnapshot& frame,const uint8_t* mono,int stripRows,uint16_t* buffer,bool bigEndian,EmitStrip&& emit,ServiceStrip&& service){
 for(int y=0;y<360;y+=stripRows){
  for(int r=0;r<stripRows;r++){
   auto* row=buffer+r*360;
   renderFrameRow(frame,mono,y+r,row);
   if(bigEndian)for(int x=0;x<360;x++)row[x]=(row[x]>>8)|(row[x]<<8);
  }
  if(!emit(y,buffer))return false;
  service(y);
 }
 return true;
}
}
