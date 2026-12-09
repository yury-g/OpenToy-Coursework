/**
 * OpenToy — Arduino Nesso N1 + Modulino Knob Full-Color Print Gallery (16 Slides)
 *
 * Target:  Arduino Nesso N1 (TPX00227, ESP32-C6, 240x135 RGB565 IPS TFT)
 * Board:   esp32:esp32:arduino_nesso_n1:PartitionScheme=app3M_fat9M_16MB
 * Control: Arduino Modulino Knob over Qwiic (M5.In_I2C: SYS_SDA=GPIO 10, SYS_SCL=GPIO 8)
 *          Auto-detects Modulino Knob (0x3A / 0x3B), M5 Unit Encoder (0x40),
 *          or SparkFun Qwiic Twist (0x3F), with hot-plug re-probing.
 *
 * Slides (16 total, 100% offline in flash PROGMEM):
 * - 0..6:  7 Augustus L. Jansson / Queen City Printing Ink Co. specimen cards (1903-1907)
 * - 7..15: 9 Delsarte "Attitudes of the Eyeball" engraved plates (Genevieve Stebbins, 1886)
 *
 * Controls:
 * - Turn Modulino Knob CW / CCW : Scroll next / previous through all 16 prints (wraps 1 <-> 16)
 * - Press Modulino Knob button  : Jump to a random non-repeating print
 * - Nesso BtnA / BtnB           : Next / Previous print (fallback)
 * - Touchscreen left / right    : Previous / Next print (fallback)
 * - USB Serial (115200 baud)    : status, scan, next, prev, rand, 0..15
 */

#include <Arduino.h>
#include <M5Unified.h>
#include <esp_random.h>

#include "gallery_frames.h"

SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace {

constexpr const char *APP_NAME = "OpenToy Nesso N1 Knob Gallery";
constexpr const char *APP_VERSION = "0.1.0";
constexpr const char *APP_DATE = "2026-12-09";
constexpr uint32_t I2C_FREQ = 100000;

enum class KnobKind : uint8_t {
    None = 0,
    ModulinoKnob,   // Arduino Modulino Knob (STM32C011): 7-bit 0x3A (0x74>>1) or 0x3B (0x76>>1)
    M5UnitEncoder,  // M5Stack Unit Encoder: 7-bit 0x40
    QwiicTwist,     // SparkFun Qwiic Twist: 7-bit 0x3F
};

struct KnobState {
    KnobKind kind = KnobKind::None;
    uint8_t addr = 0;
    bool initialized = false;
    int16_t lastPos = 0;
    bool lastPressed = false;
    uint32_t lastReadMs = 0;
    uint32_t lastProbeMs = 0;
    uint32_t turnEvents = 0;
    uint32_t pressEvents = 0;
    uint32_t readErrors = 0;
};

KnobState knob;
uint8_t currentSlide = 0;
bool boardReady = false;
uint32_t overlayUntilMs = 0;
bool overlayVisible = false;
uint32_t framesDrawn = 0;
char serialLine[48]{};
size_t serialLen = 0;

const char *knobKindName(KnobKind k) {
    switch (k) {
        case KnobKind::ModulinoKnob:  return "modulino_knob";
        case KnobKind::M5UnitEncoder: return "m5_unit_encoder";
        case KnobKind::QwiicTwist:    return "qwiic_twist";
        default:                      return "none";
    }
}

bool readModulinoKnob(uint8_t addr, int16_t &pos, bool &pressed) {
    uint8_t raw[4]{};
    if (!M5.In_I2C.start(addr, true, I2C_FREQ)) {
        return false;
    }
    const bool ok = M5.In_I2C.read(raw, sizeof(raw), true);
    M5.In_I2C.stop();
    if (!ok) {
        return false;
    }
    // Arduino_Modulino Module::read() discards raw[0] (pinstrap address),
    // then ModulinoKnob::get() unpacks int16_t LE at raw[1..2] and button at raw[3].
    pos = static_cast<int16_t>(static_cast<uint16_t>(raw[1]) | (static_cast<uint16_t>(raw[2]) << 8));
    pressed = (raw[3] != 0);
    return true;
}

bool readM5UnitEncoder(uint8_t addr, int16_t &pos, bool &pressed) {
    uint8_t enc[2]{};
    uint8_t btn = 1;
    if (!M5.In_I2C.readRegister(addr, 0x10, enc, 2, I2C_FREQ)) return false;
    if (!M5.In_I2C.readRegister(addr, 0x20, &btn, 1, I2C_FREQ)) return false;
    pos = static_cast<int16_t>(static_cast<uint16_t>(enc[0]) | (static_cast<uint16_t>(enc[1]) << 8));
    pressed = (btn == 0);
    return true;
}

bool readQwiicTwist(uint8_t addr, int16_t &pos, bool &pressed) {
    uint8_t cnt[2]{};
    uint8_t st = 0;
    if (!M5.In_I2C.readRegister(addr, 0x05, cnt, 2, I2C_FREQ)) return false;
    if (!M5.In_I2C.readRegister(addr, 0x01, &st, 1, I2C_FREQ)) return false;
    pos = static_cast<int16_t>(static_cast<uint16_t>(cnt[0]) | (static_cast<uint16_t>(cnt[1]) << 8));
    pressed = ((st & 0x04) != 0);
    return true;
}

bool readKnobRaw(int16_t &pos, bool &pressed) {
    switch (knob.kind) {
        case KnobKind::ModulinoKnob:  return readModulinoKnob(knob.addr, pos, pressed);
        case KnobKind::M5UnitEncoder: return readM5UnitEncoder(knob.addr, pos, pressed);
        case KnobKind::QwiicTwist:    return readQwiicTwist(knob.addr, pos, pressed);
        default:                      return false;
    }
}

void logI2cScan() {
    bool found[120]{};
    M5.In_I2C.scanID(found, I2C_FREQ);
    Serial.print("i2c_sys_bus_addrs=");
    bool any = false;
    for (uint8_t addr = 0x08; addr < 0x78; ++addr) {
        if (found[addr]) {
            if (any) Serial.print(",");
            Serial.printf("0x%02x", addr);
            any = true;
        }
    }
    if (!any) Serial.print("none");
    Serial.println();
}

bool probeKnob() {
    struct Candidate {
        uint8_t addr;
        KnobKind kind;
    };
    static constexpr Candidate kCandidates[] = {
        {0x3A, KnobKind::ModulinoKnob},  // Default Arduino Modulino Knob (0x74 >> 1)
        {0x3B, KnobKind::ModulinoKnob},  // Alternate Arduino Modulino Knob (0x76 >> 1)
        {0x40, KnobKind::M5UnitEncoder}, // M5Stack Unit Encoder
        {0x3F, KnobKind::QwiicTwist},    // SparkFun Qwiic Twist
    };

    for (const auto &c : kCandidates) {
        if (M5.In_I2C.scanID(c.addr, I2C_FREQ)) {
            knob.kind = c.kind;
            knob.addr = c.addr;
            int16_t pos = 0;
            bool pressed = false;
            if (readKnobRaw(pos, pressed)) {
                knob.lastPos = pos;
                knob.lastPressed = pressed;
                knob.initialized = true;
                knob.readErrors = 0;
                Serial.printf("knob_detected=1 kind=%s addr=0x%02x initial_pos=%d pressed=%d\n",
                              knobKindName(knob.kind), knob.addr, pos, pressed ? 1 : 0);
                return true;
            }
        }
    }
    knob.kind = KnobKind::None;
    knob.addr = 0;
    knob.initialized = false;
    return false;
}

void drawProgressBar(uint8_t idx) {
    // Thin 3px scroll indicator rail along the bottom edge (y = 132..134)
    const uint16_t trackCol = M5.Display.color565(222, 214, 198);
    const uint16_t thumbCol = M5.Display.color565(184, 34, 34);
    M5.Display.fillRect(0, GALLERY_H - 3, GALLERY_W, 3, trackCol);
    const int segW = GALLERY_W / GALLERY_SLIDE_COUNT; // 240 / 16 = 15px exact!
    const int x0 = static_cast<int>(idx) * segW;
    M5.Display.fillRect(x0, GALLERY_H - 3, segW, 3, thumbCol);
}

void drawBadgeOverlay(uint8_t idx) {
    // Compact top-right slide counter pill ("01/16") that auto-clears after 1.6 s
    char buf[16];
    snprintf(buf, sizeof(buf), "%02u/%02u", static_cast<unsigned>(idx + 1), static_cast<unsigned>(GALLERY_SLIDE_COUNT));
    const int w = 38;
    const int h = 13;
    const int x = GALLERY_W - w - 4;
    const int y = 3;
    M5.Display.fillRoundRect(x, y, w, h, 3, M5.Display.color565(28, 26, 24));
    M5.Display.setTextColor(M5.Display.color565(250, 245, 232), M5.Display.color565(28, 26, 24));
    M5.Display.setTextSize(1);
    M5.Display.setCursor(x + 4, y + 3);
    M5.Display.print(buf);
}

void renderSlide(uint8_t idx, bool showBadge) {
    if (!boardReady) return;
    currentSlide = idx % GALLERY_SLIDE_COUNT;
    M5.Display.startWrite();
    M5.Display.pushImage(0, 0, GALLERY_W, GALLERY_H, GALLERY_FRAMES[currentSlide]);
    drawProgressBar(currentSlide);
    if (showBadge) {
        drawBadgeOverlay(currentSlide);
        overlayVisible = true;
        overlayUntilMs = millis() + 1600;
    } else {
        overlayVisible = false;
    }
    M5.Display.endWrite();
    ++framesDrawn;
}

void stepSlide(int delta, const char *source) {
    if (delta == 0) return;
    int next = (static_cast<int>(currentSlide) + delta) % static_cast<int>(GALLERY_SLIDE_COUNT);
    if (next < 0) next += GALLERY_SLIDE_COUNT;
    renderSlide(static_cast<uint8_t>(next), true);
    Serial.printf("event=slide source=%s delta=%d slide=%u/%u label=%s\n",
                  source,
                  delta,
                  static_cast<unsigned>(currentSlide + 1),
                  static_cast<unsigned>(GALLERY_SLIDE_COUNT),
                  GALLERY_LABELS[currentSlide]);
}

void jumpRandomSlide(const char *source) {
    uint8_t next = currentSlide;
    if (GALLERY_SLIDE_COUNT > 1) {
        next = static_cast<uint8_t>((currentSlide + 1 + (esp_random() % (GALLERY_SLIDE_COUNT - 1))) % GALLERY_SLIDE_COUNT);
    }
    renderSlide(next, true);
    Serial.printf("event=random source=%s slide=%u/%u label=%s\n",
                  source,
                  static_cast<unsigned>(currentSlide + 1),
                  static_cast<unsigned>(GALLERY_SLIDE_COUNT),
                  GALLERY_LABELS[currentSlide]);
}

void printStatus() {
    Serial.printf("STATUS app=%s version=%s board=nesso_n1 display=%dx%d slide=%u/%u label=\"%s\" knob=%s addr=0x%02x pos=%d turns=%lu presses=%lu errors=%lu frames=%lu bat=%ld%%\n",
                  APP_NAME,
                  APP_VERSION,
                  M5.Display.width(),
                  M5.Display.height(),
                  static_cast<unsigned>(currentSlide + 1),
                  static_cast<unsigned>(GALLERY_SLIDE_COUNT),
                  GALLERY_LABELS[currentSlide],
                  knobKindName(knob.kind),
                  knob.addr,
                  knob.lastPos,
                  static_cast<unsigned long>(knob.turnEvents),
                  static_cast<unsigned long>(knob.pressEvents),
                  static_cast<unsigned long>(knob.readErrors),
                  static_cast<unsigned long>(framesDrawn),
                  static_cast<long>(M5.Power.getBatteryLevel()));
}

void pollKnob(uint32_t now) {
    if (knob.kind == KnobKind::None) {
        if (now - knob.lastProbeMs >= 2000) {
            knob.lastProbeMs = now;
            probeKnob();
        }
        return;
    }

    if (now - knob.lastReadMs < 20) return; // 50 Hz responsive polling
    knob.lastReadMs = now;

    int16_t pos = 0;
    bool pressed = false;
    if (!readKnobRaw(pos, pressed)) {
        knob.readErrors++;
        if (knob.readErrors >= 10) {
            Serial.println("knob_lost=1 reprobing");
            knob.kind = KnobKind::None;
            knob.addr = 0;
            knob.initialized = false;
            knob.lastProbeMs = now;
        }
        return;
    }
    knob.readErrors = 0;

    if (!knob.initialized) {
        knob.lastPos = pos;
        knob.lastPressed = pressed;
        knob.initialized = true;
        return;
    }

    const int16_t delta = static_cast<int16_t>(pos - knob.lastPos);
    if (delta != 0) {
        knob.lastPos = pos;
        knob.turnEvents++;
        stepSlide(delta, "knob");
    }

    if (pressed && !knob.lastPressed) {
        knob.pressEvents++;
        jumpRandomSlide("knob_btn");
    }
    knob.lastPressed = pressed;
}

void pollLocalInputs() {
    M5.update();
    if (M5.BtnA.wasPressed()) {
        stepSlide(+1, "btnA");
    } else if (M5.BtnB.wasPressed()) {
        stepSlide(-1, "btnB");
    }

    if (M5.Touch.getCount() > 0) {
        const auto &pt = M5.Touch.getDetail(0);
        if (pt.wasClicked()) {
            stepSlide((pt.x < M5.Display.width() / 2) ? -1 : +1, "touch");
        }
    }
}

void handleSerialCommand(const char *cmd) {
    if (strcmp(cmd, "?") == 0 || strcmp(cmd, "status") == 0) {
        printStatus();
    } else if (strcmp(cmd, "scan") == 0) {
        logI2cScan();
        probeKnob();
    } else if (strcmp(cmd, "next") == 0 || strcmp(cmd, "+") == 0) {
        stepSlide(+1, "serial");
    } else if (strcmp(cmd, "prev") == 0 || strcmp(cmd, "-") == 0) {
        stepSlide(-1, "serial");
    } else if (strcmp(cmd, "rand") == 0) {
        jumpRandomSlide("serial");
    } else if (cmd[0] >= '0' && cmd[0] <= '9') {
        int n = atoi(cmd);
        if (n >= 0 && n < GALLERY_SLIDE_COUNT) {
            renderSlide(static_cast<uint8_t>(n), true);
            printStatus();
        }
    }
}

void pollSerial() {
    while (Serial.available() > 0) {
        const char ch = static_cast<char>(Serial.read());
        if (ch == '\r' || ch == '\n' || ch == ';') {
            if (serialLen > 0) {
                serialLine[serialLen] = '\0';
                handleSerialCommand(serialLine);
                serialLen = 0;
            }
        } else if (serialLen + 1 < sizeof(serialLine)) {
            serialLine[serialLen++] = ch;
        }
    }
}

} // namespace

void setup() {
    Serial.begin(115200);
    delay(250);

    Serial.println();
    Serial.println("=== OpenToy Nesso N1 Knob Gallery ===");
    Serial.printf("app=%s version=%s date=%s slides=%u gallery_sha256=%.16s\n",
                  APP_NAME, APP_VERSION, APP_DATE, GALLERY_SLIDE_COUNT, GALLERY_SHA256);

    auto cfg = M5.config();
    cfg.internal_imu = false;
    cfg.internal_spk = false;
    cfg.internal_mic = false;
    M5.begin(cfg);

    boardReady = (M5.getBoard() == m5::board_t::board_ArduinoNessoN1) && (M5.Display.width() > 0);
    if (!boardReady) {
        Serial.printf("ERR board autodetect failed (board=%d w=%d h=%d)\n",
                      static_cast<int>(M5.getBoard()), M5.Display.width(), M5.Display.height());
        return;
    }

    M5.Display.setRotation(1); // 240x135 landscape
    M5.Display.setBrightness(210);
    M5.Display.setSwapBytes(true); // Interpret uint16_t as standard RGB565

    logI2cScan();
    if (!probeKnob()) {
        Serial.println("knob_detected=0 (will keep probing Qwiic I2C every 2s; BtnA/BtnB/touch active)");
    }

    renderSlide(0, true);
    printStatus();
}

void loop() {
    const uint32_t now = millis();
    if (boardReady) {
        pollKnob(now);
        pollLocalInputs();
        if (overlayVisible && static_cast<int32_t>(now - overlayUntilMs) >= 0) {
            renderSlide(currentSlide, false); // Auto-hide top-right counter badge
        }
    }
    pollSerial();
    delay(4);
}
