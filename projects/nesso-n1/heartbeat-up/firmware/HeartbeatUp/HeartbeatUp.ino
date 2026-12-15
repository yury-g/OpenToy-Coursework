// Heartbeat Up | Arduino Nesso N1 | 2026-12-15
#include <Arduino.h>
#include <M5Unified.h>
#include <Preferences.h>
#include "Beat.h"
#include "View.h"
#include "Accessories.h"
#include "Power.h"

namespace {
M5Canvas panel(&M5.Display);
Beat beat;
Battery battery;
Accessories<m5::I2C_Class> io(M5.In_I2C);
bool ready=false, header=true, powerPage=false;
uint32_t started, noticeAt, changedAt;
const char *notice=nullptr;
int changed=-1, selected=0;
uint32_t clickAt=0;
bool touchClear=true;
uint32_t touches=0,frames=0;

void toast(const char *s) { notice=s; noticeAt=millis(); }
void change(int index, int detents) {
  if(!detents) return;
  selected=index;
  beat.adjust(index,detents);
  changed=index;
  changedAt=millis();
  battery.reset();
}

struct Preset {
  uint16_t version,bpm,intensity,fade;
};
bool preset(bool save) {
  Preferences prefs;
  if(!prefs.begin("heartbeat",!save)) return false;
  Preset live{1,uint16_t(beat.bpm),uint16_t(beat.intensity),uint16_t(beat.fade)};
  bool ok=!save || prefs.putBytes("favorite",&live,sizeof live)==sizeof live;
  Preset stored{};
  ok=ok && prefs.getBytes("favorite",&stored,sizeof stored)==sizeof stored;
  prefs.end();
  if(!ok || stored.version!=1 || stored.bpm<40 || stored.bpm>160 ||
      stored.intensity>100 || stored.fade<40 || stored.fade>500) return false;
  if(save) return !memcmp(&live,&stored,sizeof live);
  beat.bpm=stored.bpm; beat.intensity=stored.intensity; beat.fade=stored.fade;
  battery.reset();
  return true;
}

bool wordAt(uint8_t reg,int &value) {
  uint8_t data[2];
  if(!M5.In_I2C.readRegister(0x55,reg,data,2,100000)) return false;
  value=int16_t(data[0]|(data[1]<<8));
  return true;
}
void measure() {
  int mv,ma;
  uint8_t pins;
  if(wordAt(0x08,mv) && wordAt(0x0c,ma) &&
      M5.In_I2C.readRegister(0x44,0x0f,&pins,1,100000))
    battery.update(mv,ma,(pins&32)!=0);
  else battery.update(0,0,false);
}

void inputs(uint32_t now) {
  M5.update();
  if(now-started<350) return;
  if(M5.BtnA.wasClicked()) toast(preset(true)?"Favorite saved":"Save failed");
  if(M5.BtnA.wasHold()) toast(preset(false)?"Favorite recalled":"No favorite yet");
  if(M5.BtnB.wasClicked()) powerPage=!powerPage;
  if(M5.BtnB.wasHold()) { header=!header; powerPage=false; }
  static bool down=false;
  static int field=-1,lastY;
  static uint32_t tapAt;
  uint8_t data[5]{};
  bool valid=touchClear && M5.In_I2C.readRegister(0x38,2,data,5,100000) && (data[0]&15)==1 &&
             !(data[1]&0x40);
  m5gfx::touch_point_t pt{};
  pt.x=((data[1]&15)<<8)|data[2]; pt.y=((data[3]&15)<<8)|data[4];
  if(!valid || pt.x>=135 || pt.y>=240) { down=false; return; }
  M5.Display.convertRawXY(&pt,1);
  if(!down) {
    down=true; field=-1;
    if(now-tapAt<240) return;
    tapAt=now; ++touches;
    if(powerPage || pt.y<24) powerPage=!powerPage;
    else if(pt.y<80) { beat.paused=!beat.paused; battery.reset(); }
    else { selected=field=pt.x/80; lastY=pt.y; }
  } else if(field>=0 && field<3) {
    int d=(lastY-pt.y)/4;
    if(d) { change(field,d); lastY-=4*d; }
  }
}

void status() {
  Serial.printf("Heartbeat Up 1.1.0 bpm=%d bps=%.2f intensity=%d fade=%d paused=%d "
    "mV=%d mA=%d mW=%d ext=%d pct=%d min=%d touches=%u frames=%u ",
    beat.bpm,beat.bpm/60.,beat.intensity,beat.fade,beat.paused,
    battery.mv,battery.ma,battery.mw(),battery.external,battery.percent,battery.minutes,touches,frames);
  Serial.printf("selected=%d touch_ok=%d ",selected,touchClear);
  io.report(Serial);
}

void identify(bool verbose) {
  uint8_t id=0,vendor=0;
  bool ok=M5.In_I2C.readRegister(0x38,0xA3,&id,1,100000) &&
          M5.In_I2C.readRegister(0x38,0xA8,&vendor,1,100000);
  touchClear=ok && id==0x64 && vendor==0x11;
  io.discover();
  if(verbose) {
    Serial.printf("FT id=%02x vendor=%02x\n", id,vendor);
    Serial.print("DATA bus");
    for(int a=8;a<=0x77;a++) if(M5.In_I2C.scanID(a,100000)) Serial.printf(" %02x",a);
    Serial.println();
  }
}
void serialInput() {
  static char cmd[16];
  static int len=0;
  for(int n=0;n<32 && Serial.available();++n) {
    char c=Serial.read();
    if(c=='\n'||c=='\r'){
      cmd[len]=0;
      if(!strcmp(cmd,"status")||!strcmp(cmd,"?")) status();
      if(!strcmp(cmd,"scan")) { identify(true); status(); }
      len=0;
    } else if(len<15) cmd[len++]=c;
  }
}
bool recoverSysI2cIfStuck() {
    constexpr int PIN_SYS_SCL = 8;
    constexpr int PIN_SYS_SDA = 10;
    pinMode(PIN_SYS_SDA, INPUT_PULLUP);
    pinMode(PIN_SYS_SCL, INPUT_PULLUP);
    delayMicroseconds(20);
    if (digitalRead(PIN_SYS_SDA) == HIGH) {
        pinMode(PIN_SYS_SDA, INPUT);
        pinMode(PIN_SYS_SCL, INPUT);
        return false;
    }

    pinMode(PIN_SYS_SCL, OUTPUT_OPEN_DRAIN);
    digitalWrite(PIN_SYS_SCL, HIGH);
    for (int i = 0; i < 9 && digitalRead(PIN_SYS_SDA) == LOW; ++i) {
        digitalWrite(PIN_SYS_SCL, LOW);
        delayMicroseconds(10);
        digitalWrite(PIN_SYS_SCL, HIGH);
        delayMicroseconds(10);
    }
    pinMode(PIN_SYS_SDA, OUTPUT_OPEN_DRAIN);
    digitalWrite(PIN_SYS_SDA, LOW);
    delayMicroseconds(10);
    digitalWrite(PIN_SYS_SCL, HIGH);
    delayMicroseconds(10);
    digitalWrite(PIN_SYS_SDA, HIGH);
    delayMicroseconds(10);

    pinMode(PIN_SYS_SDA, INPUT);
    pinMode(PIN_SYS_SCL, INPUT);
    return true;
}

void info(int y,const char* s,uint32_t color,int size=1) {
  panel.setTextSize(size);
  panel.setTextColor(color);
  panel.setCursor((240-int(strlen(s))*6*size)/2,y);
  panel.print(s);
}
void drawPower() {
  char s[48];
  panel.fillScreen(0x080E18U);
  panel.setFont(&fonts::Font0);
  panel.setTextDatum(TL_DATUM);
  info(5,"BATTERY   /   TAP TO RETURN",0x8ad4ffU);
  if(battery.percent<0) { info(55,"No gauge data",0xffffffU,2); return; }
  snprintf(s,sizeof s,"%.2f V   ~%d%%",battery.mv/1000.,battery.percent);
  info(20,s,0xffffffU,2);
  snprintf(s,sizeof s,"%+d mA   %d mW",battery.ma,battery.mw());
  info(43,s,0x63efbcU,2);
  info(66,battery.ma>0?"INTO CELL  /  charging":battery.ma<0?"FROM CELL  /  discharge":"CELL IDLE",0xccccccU);
  if(battery.external) strcpy(s,"Unplug for runtime");
  else if(battery.minutes<0) strcpy(s,"Sampling load...");
  else snprintf(s,sizeof s,"~%dh %02dm left",battery.minutes/60,battery.minutes%60);
  info(82,s,0xffcb67U,2);
  info(106,"mW = volts x |mA| at the battery",0xbbd1e4U);
  info(120,battery.external?"USB input power is not measured":"Estimate uses 250 mAh x level / load",0xbbd1e4U);
}
void render(uint32_t now) {
  if(powerPage) drawPower();
  else {
    drawHeartbeat(panel,beat,battery.percent,io.knob!=0,io.motor!=0,touchClear,header,selected);
    if(header && battery.percent>=0) {
      char row[40];
      if(battery.minutes>=0)
        snprintf(row,sizeof row,"%dmA %dmW ~%dh%02dm",-battery.ma,battery.mw(),battery.minutes/60,battery.minutes%60);
      else
        snprintf(row,sizeof row,"%s %+dmA %dmW",battery.external?"USB":"Cell",battery.ma,battery.mw());
      heartbeat_view::drawHaloText(panel,row,235-int(strlen(row))*6,13,1,
                                   panel.color565(121,234,214),0);
    }
    if(changed>=0 && now-changedAt<1000)
      panel.fillRoundRect(changed*80+12,96,56,2,1,0xffcf50U);
  }
  if(notice && now-noticeAt<1500) {
    panel.fillRoundRect(4,43,232,32,6,0x153435U);
    info(51,notice,0x8affd1U,2);
  }
  panel.pushSprite(0,0);
  ++frames;
}
} // namespace

void setup() {
  Serial.setTxBufferSize(2048);
  Serial.begin(115200);
  delay(200);
  recoverSysI2cIfStuck();
  pinMode(18,INPUT_PULLUP);
  auto cfg=M5.config();
  cfg.internal_imu=cfg.internal_spk=cfg.internal_mic=false;
  cfg.external_display_value=0;
  M5.begin(cfg);
  if(M5.getBoard()!=m5::board_t::board_ArduinoNessoN1) return;
  auto *spi=static_cast<lgfx::Bus_SPI*>(M5.Display.panel()->bus());
  auto sc=spi->config(); sc.dma_channel=0; spi->config(sc);
  M5.Display.setRotation(1);
  M5.Display.setBrightness(160);
  M5.Display.setSwapBytes(true);
  if(auto *t=M5.Display.touch()) {
    auto tc=t->config(); tc.bus_shared=false; tc.freq=100000; t->config(tc);
  }
  if(M5.Display.width()!=240 || M5.Display.height()!=135) return;
  panel.setColorDepth(16);
  panel.setSwapBytes(true);
  if(!panel.createSprite(240,135)) return;
  M5.update(); M5.update();
  M5.BtnA.setHoldThresh(900);
  M5.BtnB.setHoldThresh(900);
  if(preset(false)) toast("Favorite loaded");
  measure();
  identify(false);
  started=millis(); ready=true;
  status();
}

void loop() {
  if(!ready) { Serial.println("Nesso display init failed"); delay(1000); return; }
  static uint32_t controls,scan,output,draw,gauge;
  static int previous=0;
  uint32_t now=millis();
  if(now-controls>=16){
    controls=now;
    inputs(now);
    int delta=io.turn();
    if(io.pressed && now-clickAt>220) {
      clickAt=now; selected=(selected+1)%3; powerPage=false;
      toast(selected==0?"Speed":selected==1?"Intensity":"Fade time");
    }
    if(delta) { powerPage=false; change(selected,delta); }
  }
  beat.tick(now);
  if(now-output>=20){
    output=now;
    int a=beat.power(0), b=beat.power(1);
    if(io.motor && (a || b || previous)) io.drive(a,b);
    previous=a+b;
  }
  if(now-draw>=40) { draw=now; render(now); }
  if(now-gauge>=1000) { gauge=now; measure(); }
  if((!io.knob || !io.motor || !touchClear) && now-scan>=1500) {
    scan=now; identify(false);
  }
  serialInput();
  delay(1);
}
