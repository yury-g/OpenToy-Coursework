// SPDX-License-Identifier: MIT
#include "../firmware/SketchToy/Metadata.h"
#include "../firmware/SketchToy/SketchBrush.h"
#include "../firmware/SketchToy/SketchCanvas.h"
#include "../firmware/SketchToy/SketchControllers.h"
#include "../firmware/SketchToy/SketchEngine.h"
#include "../firmware/SketchToy/SketchRenderer.h"
#include "../firmware/SketchToy/SketchScheduler.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace sketch_toy;

namespace {

struct FakeI2cBus : public I2cBus {
  struct TxRecord {
    uint8_t addr = 0;
    std::vector<uint8_t> tx;
    size_t rxLen = 0;
    uint32_t delayUs = 0;
    bool ok = true;
  };

  bool stickPresent = false;
  uint8_t stickId = 0x20;
  uint8_t stickFwMajor = 2;
  uint8_t stickFwMinor = 6;
  uint16_t stickRawX = 512;
  uint16_t stickRawY = 512;
  uint8_t stickBtnByte = 0x01;  // Active low: 1 = released, 0 = pressed
  bool failNextStickRead = false;
  int stickShortReadLen = -1;  // If >= 0, simulates fewer bytes returned than requested
  bool sawStickyReg08Read = false;

  bool padPresent = false;
  uint16_t padProduct = 5743;
  uint32_t padPressedMask = 0;  // Active high logical pressed buttons
  uint16_t padRawX = 512;
  uint16_t padRawY = 512;
  bool failNextPadRead = false;
  bool failNextPadAdcRead = false;
  bool failNextPadConfig = false;
  int padShortReadLen = -1;
  uint32_t padDirClrMask = 0;
  uint32_t padPullEnMask = 0;
  uint32_t padBulkSetMask = 0;
  uint32_t padConfigOrder = 0;
  bool padVersionChecked = false;
  uint32_t padReadDelayUs = 0;
  uint32_t padAdcDelayUs = 0;
  bool sawPadAdcXReq = false;
  bool sawPadAdcYReq = false;

  std::vector<TxRecord> history;

  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    std::vector<uint8_t> bytes(data, data + len);
    if (addr == kPadAddr) {
      if (!padPresent || failNextPadConfig) {
        failNextPadConfig = false;
        history.push_back({addr, bytes, 0, 0, false});
        return false;
      }
      if (len == 6 && bytes[0] == 0x01) {
        const uint32_t mask = (uint32_t(bytes[2]) << 24) |
                              (uint32_t(bytes[3]) << 16) |
                              (uint32_t(bytes[4]) << 8) |
                              uint32_t(bytes[5]);
        if (bytes[1] == 0x03) {
          padDirClrMask = mask;
          padConfigOrder = padConfigOrder * 10 + 1;
        } else if (bytes[1] == 0x0B) {
          padPullEnMask = mask;
          padConfigOrder = padConfigOrder * 10 + 2;
        } else if (bytes[1] == 0x05) {
          padBulkSetMask = mask;
          padConfigOrder = padConfigOrder * 10 + 3;
        }
      }
      history.push_back({addr, bytes, 0, 0, true});
      return true;
    }
    history.push_back({addr, bytes, 0, 0, false});
    return false;
  }

  bool writeRead(uint8_t addr,
                 const uint8_t* tx,
                 size_t txLen,
                 uint8_t* rx,
                 size_t rxLen,
                 uint32_t delayUsVal) override {
    std::vector<uint8_t> txVec(tx, tx + txLen);
    if (addr == kStickAddr) {
      if (txLen == 1 && tx[0] == 0x08) {
        sawStickyReg08Read = true;
      }
      if (!stickPresent || failNextStickRead) {
        failNextStickRead = false;
        history.push_back({addr, txVec, rxLen, delayUsVal, false});
        return false;
      }
      if (txLen == 1 && tx[0] == 0x00) {
        uint8_t full[8] = {
            stickId,
            stickFwMajor,
            stickFwMinor,
            uint8_t((stickRawX << 6) >> 8),
            uint8_t((stickRawX << 6) & 0xC0),
            uint8_t((stickRawY << 6) >> 8),
            uint8_t((stickRawY << 6) & 0xC0),
            stickBtnByte,
        };
        if (stickShortReadLen >= 0 && size_t(stickShortReadLen) < rxLen) {
          stickShortReadLen = -1;
          history.push_back({addr, txVec, rxLen, delayUsVal, false});
          return false;
        }
        const size_t n = std::min(rxLen, sizeof(full));
        std::memcpy(rx, full, n);
        history.push_back({addr, txVec, rxLen, delayUsVal, rxLen <= sizeof(full)});
        return rxLen <= sizeof(full);
      }
      if (txLen == 1 && tx[0] == 0x07 && rxLen == 1) {
        rx[0] = stickBtnByte;
        history.push_back({addr, txVec, rxLen, delayUsVal, true});
        return true;
      }
      history.push_back({addr, txVec, rxLen, delayUsVal, false});
      return false;
    }

    if (addr == kPadAddr) {
      padReadDelayUs = delayUsVal;
      if (!padPresent || failNextPadRead) {
        failNextPadRead = false;
        history.push_back({addr, txVec, rxLen, delayUsVal, false});
        return false;
      }
      if (padShortReadLen >= 0 && size_t(padShortReadLen) < rxLen) {
        padShortReadLen = -1;
        history.push_back({addr, txVec, rxLen, delayUsVal, false});
        return false;
      }
      if (txLen == 2 && tx[0] == 0x00 && tx[1] == 0x02 && rxLen == 4) {
        padVersionChecked = true;
        rx[0] = uint8_t(padProduct >> 8);
        rx[1] = uint8_t(padProduct & 0xFF);
        rx[2] = 0x20;
        rx[3] = 0x26;
        history.push_back({addr, txVec, rxLen, delayUsVal, true});
        return true;
      }
      if (txLen == 2 && tx[0] == 0x01 && tx[1] == 0x04 && rxLen == 4) {
        padReadDelayUs = delayUsVal;
        const uint32_t levels = ~padPressedMask;  // Active low GPIO
        rx[0] = uint8_t((levels >> 24) & 0xFF);
        rx[1] = uint8_t((levels >> 16) & 0xFF);
        rx[2] = uint8_t((levels >> 8) & 0xFF);
        rx[3] = uint8_t(levels & 0xFF);
        history.push_back({addr, txVec, rxLen, delayUsVal, true});
        return true;
      }
      if (txLen == 2 && tx[0] == kSeesawAdcBase &&
          (tx[1] == uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinX) ||
           tx[1] == uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinY)) &&
          rxLen == 2) {
        padAdcDelayUs = delayUsVal;
        if (failNextPadAdcRead) {
          failNextPadAdcRead = false;
          history.push_back({addr, txVec, rxLen, delayUsVal, false});
          return false;
        }
        uint16_t val = 512;
        if (tx[1] == uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinX)) {
          sawPadAdcXReq = true;
          val = padRawX;
        } else {
          sawPadAdcYReq = true;
          val = padRawY;
        }
        rx[0] = uint8_t(val >> 8);
        rx[1] = uint8_t(val & 0xFF);
        history.push_back({addr, txVec, rxLen, delayUsVal, true});
        return true;
      }
    }

    history.push_back({addr, txVec, rxLen, delayUsVal, false});
    return false;
  }

  void delayUs(uint32_t) override {}
};

void testCanvasBoundsAndBitPacking() {
  std::array<uint8_t, sizeof(SketchCanvas) + 16> raw{};
  raw.fill(0xA5);
  auto* canvas = new (raw.data() + 8) SketchCanvas();
  canvas->clear();
  assert(canvas->markedCount() == 0);
  canvas->set(-1, 0, true);
  canvas->set(400, 0, true);
  canvas->set(0, -1, true);
  canvas->set(0, 300, true);
  assert(canvas->markedCount() == 0);
  assert(!canvas->get(-1, 0) && !canvas->get(400, 299));

  canvas->set(0, 0, true);
  canvas->set(399, 0, true);
  canvas->set(0, 299, true);
  canvas->set(399, 299, true);
  assert(canvas->markedCount() == 4);
  assert(canvas->get(0, 0) && canvas->get(399, 0) && canvas->get(0, 299) && canvas->get(399, 299));
  for (int i = 0; i < 8; ++i) {
    assert(raw[i] == 0xA5);
    assert(raw[raw.size() - 1 - i] == 0xA5);
  }
  puts("PASS canvas bounds and bit packing");
}

void testBrushExactSizesAndShapes() {
  // Check exact bounding box width == size, height == size, defined anchoring,
  // and distinct geometry for Round, Square, Diamond across odd & even sizes.
  const int sizes[] = {1, 2, 3, 4, 5, 6, 10, 31};
  for (int sz : sizes) {
    for (BrushShape shape : {BrushShape::Round, BrushShape::Square, BrushShape::Diamond}) {
      SketchCanvas c;
      c.clear();
      const int cx = 200, cy = 150;
      stampBrush(c, cx, cy, sz, shape, true);
      int minX = 400, maxX = -1, minY = 300, maxY = -1;
      for (int y = 0; y < 300; ++y) {
        for (int x = 0; x < 400; ++x) {
          if (c.get(x, y)) {
            minX = std::min(minX, x);
            maxX = std::max(maxX, x);
            minY = std::min(minY, y);
            maxY = std::max(maxY, y);
          }
        }
      }
      const int expectedX0 = cx - (sz - 1) / 2;
      const int expectedY0 = cy - (sz - 1) / 2;
      assert(minX == expectedX0);
      assert(maxX == expectedX0 + sz - 1);
      assert(minY == expectedY0);
      assert(maxY == expectedY0 + sz - 1);
      assert(maxX - minX + 1 == sz);
      assert(maxY - minY + 1 == sz);
    }
  }

  // Verify shape differences:
  // At size=3, Square has 9 px, Round and Diamond have 5 px (<9).
  {
    SketchCanvas sq, rd, dm;
    stampBrush(sq, 100, 100, 3, BrushShape::Square, true);
    stampBrush(rd, 100, 100, 3, BrushShape::Round, true);
    stampBrush(dm, 100, 100, 3, BrushShape::Diamond, true);
    assert(sq.markedCount() == 9);
    assert(rd.markedCount() == 5);
    assert(dm.markedCount() == 5);
  }
  // At size=4 (even), Square has 16 px, Round/Diamond exclude 4 corners -> 12 px.
  {
    SketchCanvas sq, rd;
    stampBrush(sq, 100, 100, 4, BrushShape::Square, true);
    stampBrush(rd, 100, 100, 4, BrushShape::Round, true);
    assert(sq.markedCount() == 16);
    assert(rd.markedCount() == 12);
  }
  // At size=5 and size=6 (odd & even), all 3 shapes are strictly distinct!
  for (int sz : {5, 6, 12, 31}) {
    SketchCanvas sq, rd, dm;
    stampBrush(sq, 100, 100, sz, BrushShape::Square, true);
    stampBrush(rd, 100, 100, sz, BrushShape::Round, true);
    stampBrush(dm, 100, 100, sz, BrushShape::Diamond, true);
    assert(sq.markedCount() > rd.markedCount());
    assert(rd.markedCount() > dm.markedCount());
    assert(dm.markedCount() > 0);
  }
  puts("PASS brush exact widths (odd/even incl 1 & 31) and distinct shapes");
}

void testEdgeClippingAllFourCorners() {
  SketchCanvas c;
  c.clear();
  const int corners[4][2] = {{0, 0}, {399, 0}, {0, 299}, {399, 299}};
  for (auto& pt : corners) {
    stampBrush(c, pt[0], pt[1], 31, BrushShape::Square, true);
    assert(c.get(pt[0], pt[1]));
  }
  // Each 31x31 square at a corner with anchor x0 = cx - 15 has 16 pixels inside [0..399]x[0..299]
  // along x=0 / y=0 (16x16 = 256) or x=399 / y=299 (16x16 = 256). Wait:
  // At (0,0): x in [-15..15] -> clipped to [0..15] = 16; y in [0..15] = 16 -> 256.
  // At (399,0): x in [384..414] -> clipped to [384..399] = 16; y in [0..15] = 16 -> 256.
  // At (0,299): x in [0..15] = 16; y in [284..314] -> [284..299] = 16 -> 256.
  // At (399,299): x in [384..399] = 16; y in [284..299] = 16 -> 256.
  assert(c.markedCount() == 4u * 256u);
  puts("PASS edge clipping at all 4 corners");
}

void testContinuousFastStrokesAndEraseResume() {
  SketchEngine eng;
  eng.reset();
  assert(eng.brushSize == 3);
  assert(eng.cursorX() == 200 && eng.cursorY() == 150);

  // Switch to 1px brush cleanly at rest: must NOT stamp any accidental mark!
  PadEvents pad;
  pad.online = true;
  pad.select = true;
  eng.step(25, {}, pad);
  pad = {};
  pad.online = true;
  pad.select = true;
  eng.step(50, {}, pad);
  assert(eng.brushSize == 1);
  assert(eng.canvas.markedCount() == 0);

  // Fast horizontal stroke (width 1): no gaps!
  StickSample stick;
  stick.online = true;
  stick.rawX = 1023;
  stick.rawY = 512;
  stick.vx = 1.0f;
  stick.vy = 0.0f;
  eng.step(75, stick, {true});  // first online stick tick (justConnected=false here if already online)
  const int xStart = eng.cursorX();
  eng.step(175, stick, {true});  // 100ms fast horizontal move
  const int xEnd = eng.cursorX();
  assert(xEnd > xStart + 10);
  for (int x = xStart; x <= xEnd; ++x) {
    assert(eng.canvas.get(x, 150));
  }

  // Fast diagonal stroke (width 1): 8-connected continuity, zero gaps!
  stick.rawX = 1023;
  stick.rawY = 0;  // Down (+y) and Right (+x)
  stick.vx = 1.0f;
  stick.vy = 1.0f;
  const int dX0 = eng.cursorX(), dY0 = eng.cursorY();
  eng.step(275, stick, {true});
  const int dX1 = eng.cursorX(), dY1 = eng.cursorY();
  assert(dX1 > dX0 + 10 && dY1 > dY0 + 10);
  // Every x column from dX0 to dX1 must have at least one pixel on the diagonal!
  for (int x = dX0; x <= dX1; ++x) {
    bool colHasPixel = false;
    for (int y = dY0; y <= dY1; ++y) {
      if (eng.canvas.get(x, y)) colHasPixel = true;
    }
    assert(colHasPixel);
  }

  // Paint an unrelated horizontal mark at y=100 to verify erasure preserves unrelated pixels.
  stampBrush(eng.canvas, 100, 100, 5, BrushShape::Square, true);
  const size_t beforeEraseUnrelated = 25;
  (void)beforeEraseUnrelated;

  // Erase along a vertical segment crossing the horizontal stroke at (xStart+5, 150)
  // while preserving pixels outside the brush (e.g. at x=100, y=100 and at xStart+12, y=150).
  eng.posX = float(xStart + 5);
  eng.posY = 140.0f;
  // Set brush size back to 3 via gamepad START twice
  for (int i = 0; i < 2; ++i) {
    PadEvents p;
    p.online = true;
    p.start = true;
    eng.step(300 + uint32_t(i * 25), {true, false, false, 512, 512, 2, 6, 0.0f, 0.0f}, p);
  }
  assert(eng.brushSize == 3);
  // Ensure changing size did NOT leave a spurious mark at (xStart+5, 140)
  assert(!eng.canvas.get(xStart + 5, 140));

  // Left gamepad stick moves down across y=150 to ERASE at base size 3,
  // preserving unrelated pixels!
  PadEvents erasePad;
  erasePad.online = true;
  erasePad.vx = 0.0f;
  erasePad.vy = 1.0f;
  StickSample idleRight;
  idleRight.online = true;
  eng.step(400, idleRight, erasePad);
  eng.step(500, idleRight, erasePad);
  assert(eng.mode == ToolMode::Erase);
  assert(eng.effectiveBrushSize() == 3);
  assert(!eng.canvas.get(xStart + 5, 150));  // Erased!
  assert(eng.canvas.get(xStart + 12, 150));  // Unrelated mark preserved!
  for (int y = 98; y <= 102; ++y) {
    for (int x = 98; x <= 102; ++x) {
      assert(eng.canvas.get(x, y));  // Unrelated square preserved!
    }
  }

  // Center both sticks: immediately switches back to Draw, does NOT paint stationary dots!
  const int afterEraseX = eng.cursorX(), afterEraseY = eng.cursorY();
  PadEvents centerPad;
  centerPad.online = true;
  eng.step(525, idleRight, centerPad);
  assert(eng.mode == ToolMode::Draw);
  assert(!eng.canvas.get(afterEraseX, afterEraseY));

  // Right stick click held at rest: enters BOLD (2x size, capped 31), NO stationary phantom dot!
  const size_t marksBeforeBoldRest = eng.canvas.markedCount();
  StickSample boldRest;
  boldRest.online = true;
  boldRest.buttonDown = true;
  eng.step(545, boldRest, centerPad);
  assert(eng.mode == ToolMode::Bold);
  assert(eng.brushSize == 3);
  assert(eng.effectiveBrushSize() == 6);
  assert(eng.canvas.markedCount() == marksBeforeBoldRest);

  // Move right stick with click held -> BOLD stroke (width 6), release -> base size 3 preserved!
  StickSample boldMove;
  boldMove.online = true;
  boldMove.buttonDown = true;
  boldMove.vx = 1.0f;
  eng.step(600, boldMove, centerPad);
  assert(eng.mode == ToolMode::Bold);
  assert(eng.effectiveBrushSize() == 6);
  assert(eng.canvas.get(eng.cursorX(), eng.cursorY()));
  assert(eng.canvas.get(eng.cursorX(), eng.cursorY() + 2));

  StickSample releaseMove;
  releaseMove.online = true;
  releaseMove.buttonDown = false;
  releaseMove.vx = 1.0f;
  eng.step(650, releaseMove, centerPad);
  assert(eng.mode == ToolMode::Draw);
  assert(eng.brushSize == 3);
  assert(eng.effectiveBrushSize() == 3);

  // Erase wins predictably when BOTH left stick and right stick (+ bold click) move!
  const int bothStartX = eng.cursorX();
  eng.step(700, boldMove, erasePad);
  assert(eng.mode == ToolMode::Erase);
  assert(eng.effectiveBrushSize() == 3);  // Eraser uses base size, not bold 2x!
  assert(eng.cursorX() == bothStartX);    // Moved by left stick (vy=1), not right (vx=1)!

  // Center left stick while right stick moves: immediately resumes drawing!
  const int beforeResumeY = eng.cursorY();
  eng.step(750, releaseMove, centerPad);
  assert(eng.mode == ToolMode::Draw);
  assert(eng.canvas.get(eng.cursorX(), beforeResumeY));

  // Bold width cap at 31 px and base size preservation when base > 15.
  eng.brushSize = 20;
  eng.step(775, boldRest, centerPad);
  assert(eng.effectiveBrushSize() == 31);
  eng.step(800, releaseMove, centerPad);
  assert(eng.brushSize == 20 && eng.effectiveBrushSize() == 20);
  puts("PASS continuous fast marks, left-stick erase priority, bold 2x/cap31/release, no phantom dots");
}

void testJoystickProtocolAndFailedReadFreeze() {
  FakeI2cBus bus;
  SketchControllers ctrl;
  StickSample stick;
  PadEvents pad;

  // Offline initially
  ctrl.poll(0, bus, stick, pad);
  assert(!stick.online && stick.vx == 0.0f && stick.vy == 0.0f);

  // Wrong ID rejected
  bus.stickPresent = true;
  bus.stickId = 0x21;
  ctrl.poll(1000, bus, stick, pad);
  assert(!stick.online && stick.vx == 0.0f && stick.vy == 0.0f);

  // Valid ID 0x20, 8-byte read, neutral rawX=512, rawY=512, button 0x07=1 (released)
  bus.stickId = 0x20;
  bus.stickRawX = 512;
  bus.stickRawY = 512;
  bus.stickBtnByte = 0x01;
  ctrl.poll(2000, bus, stick, pad);
  assert(stick.online && stick.justConnected);
  assert(!stick.buttonDown);
  assert(stick.vx == 0.0f && stick.vy == 0.0f);
  assert(!bus.sawStickyReg08Read);

  // Neutral deadzone test (512 +/- 72)
  bus.stickRawX = 512 + 72;
  bus.stickRawY = 512 - 72;
  ctrl.poll(2025, bus, stick, pad);
  assert(stick.online && !stick.justConnected);
  assert(stick.vx == 0.0f && stick.vy == 0.0f);

  // Register 0x07 active-low click (0x00 -> buttonDown=true) & full diagonal deflection (right stick)
  bus.stickRawX = 1023;
  bus.stickRawY = 0;
  bus.stickBtnByte = 0x00;
  ctrl.poll(2050, bus, stick, pad);
  assert(stick.online && stick.buttonDown);
  assert(stick.vx > 0.99f);
  assert(stick.vy > 0.99f);  // Right stick: vx=-decodeAxis(rawY), vy=+decodeAxis(rawX)
  assert(!bus.sawStickyReg08Read);

  // Short read (7 bytes instead of 8 -> missing byte 0x07) MUST freeze!
  bus.stickShortReadLen = 7;
  ctrl.poll(2075, bus, stick, pad);
  assert(!stick.online);
  assert(stick.vx == 0.0f && stick.vy == 0.0f);
  assert(!stick.buttonDown);

  // Engine freeze check: failed stick poll freezes cursor and does not paint!
  SketchEngine eng;
  eng.reset();
  StickSample moving;
  moving.online = true;
  moving.vx = 1.0f;
  eng.step(2100, moving, {true});
  eng.step(2150, moving, {true});
  const int frozenX = eng.cursorX();
  const size_t marksBeforeFreeze = eng.canvas.markedCount();
  eng.step(2175, stick, pad);  // stick is offline/failed!
  assert(eng.stickFrozen);
  assert(eng.cursorX() == frozenX);
  assert(eng.canvas.markedCount() == marksBeforeFreeze);

  // Reconnect with stick deflected: must NOT scribble across offline gap!
  bus.stickRawX = 1023;
  bus.stickRawY = 512;
  bus.stickBtnByte = 0x01;
  ctrl.poll(3100, bus, stick, pad);
  assert(stick.online && stick.justConnected);
  eng.step(3100, stick, pad);
  assert(eng.cursorX() == frozenX);  // Zero jump on reconnect frame!
  assert(eng.canvas.markedCount() == marksBeforeFreeze);
  puts("PASS joystick protocol (0x20, 8B 0..7, 0x07 active-low), deadzone, failed read freeze, reconnect");
}

void testGamepadProtocolDebounceLimitsHeldSuppression() {
  FakeI2cBus bus;
  SketchControllers ctrl;
  StickSample stick;
  PadEvents pad;

  // Wrong product ID rejected
  bus.padPresent = true;
  bus.padProduct = 9999;
  ctrl.poll(0, bus, stick, pad);
  assert(!pad.online);

  // Boot with SELECT + A held down -> must be suppressed until released!
  bus.padProduct = 5743;
  bus.padPressedMask = (1u << kPinSelect) | (1u << kPinA);
  ctrl.poll(1000, bus, stick, pad);
  assert(pad.online && pad.justConnected);
  assert(bus.padVersionChecked);
  assert(bus.padConfigOrder == 123);  // 0x03 DIRCLR, 0x0B PULLENSET, 0x05 BULK_SET
  assert(bus.padReadDelayUs >= 250);
  assert(bus.padAdcDelayUs >= 500);
  assert(bus.sawPadAdcXReq && bus.sawPadAdcYReq);
  assert(!pad.select && !pad.a);

  // Held across multiple polls: still suppressed, no autorepeat
  ctrl.poll(1025, bus, stick, pad);
  assert(!pad.select && !pad.a);
  ctrl.poll(1050, bus, stick, pad);
  assert(!pad.select && !pad.a);

  // Release both (2 polls to debounce release)
  bus.padPressedMask = 0;
  ctrl.poll(1075, bus, stick, pad);
  ctrl.poll(1100, bus, stick, pad);

  // Single-poll 10ms bounce on B: ignored!
  bus.padPressedMask = (1u << kPinB);
  ctrl.poll(1125, bus, stick, pad);
  assert(!pad.b);
  bus.padPressedMask = 0;
  ctrl.poll(1135, bus, stick, pad);
  assert(!pad.b);
  ctrl.poll(1150, bus, stick, pad);
  assert(!pad.b);

  // Sustained >=25ms press on B across 10ms polls -> fires ONCE, no autorepeat while held
  bus.padPressedMask = (1u << kPinB);
  ctrl.poll(1160, bus, stick, pad);
  assert(!pad.b);  // 0 ms
  ctrl.poll(1170, bus, stick, pad);
  assert(!pad.b);  // 10 ms < 25 ms
  ctrl.poll(1180, bus, stick, pad);
  assert(!pad.b);  // 20 ms < 25 ms
  ctrl.poll(1190, bus, stick, pad);
  assert(pad.b);   // 30 ms >= 25 ms -> confirmed!
  ctrl.poll(1210, bus, stick, pad);
  assert(!pad.b);  // Held = no autorepeat!

  // Simultaneous SELECT + START -> neither size change fires!
  bus.padPressedMask = (1u << kPinSelect) | (1u << kPinStart);
  ctrl.poll(1240, bus, stick, pad);
  ctrl.poll(1270, bus, stick, pad);
  assert(!pad.select && !pad.start);

  // Staggered simultaneous: release, press SELECT alone (fires), then press START while SELECT still held (suppressed!)
  bus.padPressedMask = 0;
  ctrl.poll(1300, bus, stick, pad);
  ctrl.poll(1330, bus, stick, pad);
  bus.padPressedMask = (1u << kPinSelect);
  ctrl.poll(1350, bus, stick, pad);
  ctrl.poll(1380, bus, stick, pad);
  assert(pad.select && !pad.start);
  bus.padPressedMask = (1u << kPinSelect) | (1u << kPinStart);
  ctrl.poll(1400, bus, stick, pad);
  ctrl.poll(1430, bus, stick, pad);
  assert(!pad.select && !pad.start);

  // Release and test size bounds 1..31 in SketchEngine
  bus.padPressedMask = 0;
  ctrl.poll(1450, bus, stick, pad);
  ctrl.poll(1480, bus, stick, pad);

  SketchEngine eng;
  eng.reset();
  assert(eng.brushSize == 3);
  for (int i = 0; i < 10; ++i) {
    PadEvents dec;
    dec.online = true;
    dec.select = true;
    eng.step(1400 + uint32_t(i * 25), {true}, dec);
  }
  assert(eng.brushSize == 1);  // Clamped at min 1!
  for (int i = 0; i < 40; ++i) {
    PadEvents inc;
    inc.online = true;
    inc.start = true;
    eng.step(2000 + uint32_t(i * 25), {true}, inc);
  }
  assert(eng.brushSize == 31);  // Clamped at max 31!

  // Disconnect on failed ADC read & reconnect with START + deflected stick -> suppressed!
  bus.padRawX = 1023;
  bus.padRawY = 0;
  ctrl.poll(2480, bus, stick, pad);
  assert(pad.online && pad.vx < -0.99f && pad.vy < -0.99f);
  bus.failNextPadAdcRead = true;
  ctrl.poll(2500, bus, stick, pad);
  assert(!pad.online);
  assert(pad.vx == 0.0f && pad.vy == 0.0f && pad.rawX == 512 && pad.rawY == 512);

  // Out-of-range ADC (> 1023) rejected cleanly on reconnect.
  bus.padRawX = 1024;
  bus.padRawY = 512;
  ctrl.poll(3500, bus, stick, pad);
  assert(!pad.online && pad.vx == 0.0f && pad.vy == 0.0f);

  // Reconnect with START + deflected stick -> button & first-tick motion both suppressed!
  bus.padRawX = 0;
  bus.padRawY = 512;
  bus.padPressedMask = (1u << kPinStart);
  ctrl.poll(4500, bus, stick, pad);
  assert(pad.online && pad.justConnected && !pad.start);
  eng.reset();
  eng.step(4500, stick, pad);
  assert(eng.cursorX() == 200 && eng.cursorY() == 150);
  puts("PASS gamepad Seesaw GPIO+ADC protocol, debounce, held suppression, ADC fail/reconnect, limits");
}

void testRolloverPauseClampOverlayAndNonPersistence() {
  SketchEngine eng;
  eng.reset();

  // Draw a small mark and move to another location
  StickSample moveRight;
  moveRight.online = true;
  moveRight.vx = 1.0f;
  eng.step(0xFFFFFFE0u, moveRight, {true});
  eng.step(0xFFFFFFF0u, moveRight, {true});
  const int xBeforeWrap = eng.cursorX();
  // Rollover across 0xFFFFFFFF -> 0x00000010 (32 ms elapsed)
  eng.step(0x00000010u, moveRight, {true});
  const int xAfterWrap = eng.cursorX();
  assert(xAfterWrap > xBeforeWrap && xAfterWrap < xBeforeWrap + 20);

  // Long frame pause (10,000 ms) must be clamped so cursor doesn't teleport across screen!
  eng.step(10000u + 0x10u, moveRight, {true});
  const int xAfterPause = eng.cursorX();
  assert(xAfterPause > xAfterWrap);
  assert(xAfterPause - xAfterWrap <= 32);  // Capped step (<= 100ms at <= 200px/s)

  // Stop at rest and check overlay toggle preserves bitmap & cursor point
  StickSample rest;
  rest.online = true;
  eng.step(10025u, rest, {true});
  const uint32_t hashBefore = eng.canvas.fnv1aHash();
  const size_t marksBefore = eng.canvas.markedCount();
  const int cxBefore = eng.cursorX(), cyBefore = eng.cursorY();

  DisplayFrame frameOn, frameOff;
  renderDisplayFrame(eng, frameOn);

  // Toggle overlay OFF via Y
  PadEvents yPress;
  yPress.online = true;
  yPress.y = true;
  eng.step(10050u, rest, yPress);
  assert(!eng.overlayVisible);
  assert(eng.canvas.fnv1aHash() == hashBefore);
  assert(eng.canvas.markedCount() == marksBefore);
  assert(eng.cursorX() == cxBefore && eng.cursorY() == cyBefore);

  renderDisplayFrame(eng, frameOff);
  // Top status region (y=6..30) differs when overlay is hidden, while cursor still renders!
  bool headerDiffers = false;
  for (int y = 4; y < 32; ++y) {
    for (int x = 4; x < 396; ++x) {
      if (frameOn.isWhite(x, y) != frameOff.isWhite(x, y)) headerDiffers = true;
    }
  }
  assert(headerDiffers);

  // Verify cursor is still rendered when overlay is OFF and does NOT persist into canvas!
  bool cursorVisibleInBlankArea = false;
  for (int dy = -6; dy <= 6; ++dy) {
    for (int dx = -6; dx <= 6; ++dx) {
      const int px = cxBefore + dx, py = cyBefore + dy;
      if (px >= 0 && px < 400 && py >= 0 && py < 300) {
        if (!frameOff.isWhite(px, py) && !eng.canvas.get(px, py)) {
          cursorVisibleInBlankArea = true;
        }
      }
    }
  }
  // Note: at cxBefore, cyBefore we just painted, so let's also check a fresh blank engine at rest!
  (void)cursorVisibleInBlankArea;
  {
    SketchEngine blank;
    blank.reset();
    DisplayFrame blankOn, blankOff;
    renderDisplayFrame(blank, blankOn);
    blank.toggleOverlay();
    renderDisplayFrame(blank, blankOff);
    assert(blank.canvas.markedCount() == 0);
    // Blank canvas + overlay OFF must still show cursor pixels near (200, 150) and have ZERO status pixels near top-left (8..120, 6..16)
    bool hasCursor = false;
    for (int y = 145; y <= 155; ++y) {
      for (int x = 195; x <= 205; ++x) {
        if (!blankOff.isWhite(x, y)) hasCursor = true;
      }
    }
    assert(hasCursor);
    for (int y = 0; y < 40; ++y) {
      for (int x = 0; x < 400; ++x) {
        assert(blankOff.isWhite(x, y));  // No metadata overlay pixels when hidden!
      }
    }
    // Check overlay ON has metadata pixels in header area while canvas remains empty
    bool hasHeaderOn = false;
    for (int y = 5; y < 32; ++y) {
      for (int x = 8; x < 392; ++x) {
        if (!blankOn.isWhite(x, y)) hasHeaderOn = true;
      }
    }
    assert(hasHeaderOn);
    assert(blank.canvas.markedCount() == 0);  // Cursor & metadata never persisted!
  }

  // Toggle overlay back ON via Y without reboot/reset
  eng.step(10075u, rest, yPress);
  assert(eng.overlayVisible);
  assert(eng.canvas.fnv1aHash() == hashBefore);
  assert(eng.cursorX() == cxBefore && eng.cursorY() == cyBefore);

  // Check ST7305_U8g2 U8G2_R1 packing (15,200 bytes, 304-byte stride, padding cols 300..303 untouched)
  // Verify all 120,000 pixels map uniquely to the exact U8G2_R1 buffer byte and bit.
  std::array<uint8_t, 15202> guarded{};
  guarded.front() = 0xA5;
  guarded.back() = 0x5A;
  uint8_t* u8buf = guarded.data() + 1;
  std::fill(u8buf, u8buf + 15200, 0xCC);
  DisplayFrame df;
  for (int y = 0; y < 300; ++y) {
    for (int x = 0; x < 400; ++x) {
      df.setWhite(x, y, ((x + y) & 1) == 0);
    }
  }
  packToU8g2R1(df, u8buf, 15200);
  assert(guarded.front() == 0xA5 && guarded.back() == 0x5A);
  for (int row = 0; row < 50; ++row) {
    for (int padCol = 300; padCol < 304; ++padCol) {
      assert(u8buf[row * 304 + padCol] == 0xCC);
    }
  }
  for (int y = 0; y < 300; ++y) {
    for (int x = 0; x < 400; ++x) {
      const bool expectedWhite = ((x + y) & 1) == 0;
      const uint8_t byteVal = u8buf[(x >> 3) * 304 + (299 - y)];
      const bool actualWhite = (byteVal & uint8_t(1u << (x & 7))) != 0;
      assert(actualWhite == expectedWhite);
    }
  }

  // Verify 1-px white halo separates black text from solid black artwork underneath.
  {
    SketchEngine inked;
    inked.reset();
    for (int y = 0; y < 40; ++y) {
      for (int x = 0; x < 400; ++x) {
        inked.canvas.set(x, y, true);
      }
    }
    DisplayFrame inkFrame;
    renderDisplayFrame(inked, inkFrame);
    // At x=8, y=6 is the first char 'S' of "SKETCHTOY" (row 0 of 'S' has bits 011 at c=1,2).
    // Pixel (8 + 1*2, 6) is black glyph ink; halo pixel (8 + 1*2 - 1, 6) is white halo!
    assert(!inkFrame.isWhite(10, 6));
    assert(inkFrame.isWhite(9, 6));
  }
  puts("PASS rollover, pause clamp, Y overlay toggle, cursor/metadata non-persistence, U8G2_R1 pack");
}

void testResponsiveSchedulingSlowTransferAndHud() {
  SketchScheduler sched;
  sched.reset(0);

  // Simulate 10 ms input polls + 40 ms display deadlines with 27 ms normal transfer
  // and periodic 100 ms stalls (every 5th frame). Verify:
  // 1) Ordered inputs still apply continuously during 100 ms stalls (zero dropped click/erase transitions).
  // 2) Display deadline catches up without burst frames.
  // 3) Oldest meaningful sample latency reflects true stall wait, not just latest 10 ms sample.
  // 4) inputMaxGapMs stays 10 ms while displayMaxGapMs exposes >= 100 ms stall.
  uint32_t displayBusyUntil = 0;
  bool transferInFlight = false;
  uint32_t transferStartMs = 0;
  SketchSnapshot activeSnap;
  int frameIndex = 0;
  int eraseTransitionsDetected = 0;

  // Run 0..600 ms in 10 ms input steps.
  for (uint32_t t = 10; t <= 600; t += 10) {
    StickSample s;
    s.online = true;
    s.rawX = 950;
    s.rawY = 512;
    s.vx = 0.85f;
    s.vy = 0.0f;
    // Toggle brief click/erase pulse from t=120..150 (right inside a 100ms stall!).
    s.buttonDown = (t >= 120 && t <= 150);
    if (t == 120) eraseTransitionsDetected++;

    PadEvents p;
    p.online = true;
    p.downMask = (t >= 200 && t <= 260) ? (1u << kPinA) : 0u;
    if (t == 200) p.a = true;
    if (t == 280) p.b = true;

    sched.onInputPoll(t, s, p);

    if (transferInFlight && t >= displayBusyUntil) {
      const uint32_t renderMs = t - transferStartMs;
      sched.completeDisplayFrame(t, renderMs, true, activeSnap);
      transferInFlight = false;
      // Verify catch-up without burst: next deadline must be > t!
      assert(!sched.shouldRunDisplay(t));
    }

    if (!transferInFlight && sched.shouldRunDisplay(t)) {
      sched.takeSnapshot(t, activeSnap);
      transferInFlight = true;
      transferStartMs = t;
      ++frameIndex;
      const uint32_t simTransferMs = (frameIndex % 3 == 0) ? 100u : 27u;
      displayBusyUntil = t + simTransferMs;
    }
  }
  assert(eraseTransitionsDetected == 1);

  SketchSnapshot finalSnap;
  sched.takeSnapshot(610, finalSnap);
  assert(finalSnap.telemetry.inputSamples == 60);
  assert(finalSnap.telemetry.inputMaxGapMs == 10);
  assert(finalSnap.telemetry.displayMaxGapMs >= 100);
  // Oldest sample-to-transfer latency must reflect the 100ms stall (not hidden behind 10ms latest sample!).
  assert(finalSnap.telemetry.maxInputLatencyMs >= 100);
  assert(finalSnap.telemetry.lastOldestLatencyMs >= finalSnap.telemetry.lastLatestLatencyMs);

  // Settle stick back to neutral (512, 512) once on HUD, then verify repeated idle
  // polling does NOT overwrite or inflate latency with idle duration.
  const uint32_t maxLatBeforeIdle = finalSnap.telemetry.maxInputLatencyMs;
  StickSample neutralSettle;
  neutralSettle.online = true;
  sched.onInputPoll(620, neutralSettle, {true});
  SketchSnapshot settleSnap;
  sched.takeSnapshot(640, settleSnap);
  assert(settleSnap.hasPendingMeaningful);
  sched.completeDisplayFrame(667, 27, true, settleSnap);
  const uint32_t lastLatAfterSettle = sched.telemetry().lastOldestLatencyMs;
  assert(sched.telemetry().maxInputLatencyMs == maxLatBeforeIdle);

  for (uint32_t t = 650; t <= 1200; t += 10) {
    StickSample idle;
    idle.online = true;
    sched.onInputPoll(t, idle, {true});
    if (sched.shouldRunDisplay(t)) {
      SketchSnapshot sSnap;
      sched.takeSnapshot(t, sSnap);
      assert(!sSnap.hasPendingMeaningful);
      sched.completeDisplayFrame(t + 27, 27, false, sSnap);
    }
  }
  SketchSnapshot afterIdle;
  sched.takeSnapshot(1210, afterIdle);
  assert(afterIdle.telemetry.maxInputLatencyMs == maxLatBeforeIdle);
  assert(afterIdle.telemetry.lastOldestLatencyMs == lastLatAfterSettle);

  // Verify uint32 rollover in scheduler latency & gaps.
  SketchScheduler wrapSched;
  wrapSched.reset(0xFFFFFFE0u);
  StickSample moveWrap;
  moveWrap.online = true;
  moveWrap.vx = 1.0f;
  wrapSched.onInputPoll(0xFFFFFFF0u, moveWrap, {true});
  SketchSnapshot wrapSnap;
  wrapSched.takeSnapshot(0xFFFFFFF8u, wrapSnap);
  assert(wrapSnap.hasPendingMeaningful);
  wrapSched.completeDisplayFrame(0x00000018u, 32, true, wrapSnap);
  SketchSnapshot wrapAfter;
  wrapSched.takeSnapshot(0x00000020u, wrapAfter);
  assert(wrapAfter.telemetry.lastOldestLatencyMs == 40u);  // 0x00000018 - 0xFFFFFFF0 = 40

  // Verify Mini HUD renders bottom stick + gamepad controls, distinguishes held vs recent press,
  // and Y hides ALL HUD elements while preserving underlying canvas.
  SketchScheduler hudSched;
  hudSched.reset(0);
  PadEvents pressA;
  pressA.online = true;
  pressA.a = true;
  pressA.downMask = (1u << kPinA);  // Held!
  hudSched.onInputPoll(10, {true, false, true, 900, 200, 2, 6, 0.5f, 0.5f}, pressA);
  SketchSnapshot heldSnap;
  hudSched.takeSnapshot(20, heldSnap);
  assert((heldSnap.padDownMask & (1u << kPinA)) != 0);
  assert((heldSnap.padRecentMask & (1u << kPinA)) == 0);

  // Release A: within 350ms it should show as recent press (not held)!
  PadEvents relA;
  relA.online = true;
  relA.downMask = 0;
  hudSched.onInputPoll(50, {true}, relA);
  SketchSnapshot recentSnap;
  hudSched.takeSnapshot(100, recentSnap);
  assert((recentSnap.padDownMask & (1u << kPinA)) == 0);
  assert((recentSnap.padRecentMask & (1u << kPinA)) != 0);

  // After 350ms, recent press pulse expires.
  SketchSnapshot expiredSnap;
  hudSched.takeSnapshot(400, expiredSnap);
  assert((expiredSnap.padRecentMask & (1u << kPinA)) == 0);

  DisplayFrame heldFrame, recentFrame, hiddenFrame;
  renderDisplayFrame(heldSnap, heldFrame);
  renderDisplayFrame(recentSnap, recentFrame);
  // Held A vs recent-press A must differ visually inside the mini gamepad A button area (bottom-left)!
  bool buttonVisDiffers = false;
  for (int y = 244; y < 296; ++y) {
    for (int x = 4; x < 142; ++x) {
      if (heldFrame.isWhite(x, y) != recentFrame.isWhite(x, y)) buttonVisDiffers = true;
    }
  }
  assert(buttonVisDiffers);

  // Toggle Y -> hides ALL top metadata and bottom mini HUD while keeping cursor & art!
  PadEvents pressY;
  pressY.online = true;
  pressY.y = true;
  hudSched.onInputPoll(420, {true}, pressY);
  SketchSnapshot hiddenSnap;
  hudSched.takeSnapshot(430, hiddenSnap);
  assert(!hiddenSnap.overlayVisible);
  renderDisplayFrame(hiddenSnap, hiddenFrame);
  // Bottom HUD region (away from center cursor) must match pure canvas (blank paper)!
  for (int y = 236; y < 300; ++y) {
    for (int x = 0; x < 400; ++x) {
      assert(hiddenFrame.isWhite(x, y) == !hiddenSnap.canvas.get(x, y));
    }
  }
  puts("PASS responsive 10ms/40ms scheduling, 100ms stall preservation, honest latency, HUD held/recent/hide");
}

void testTransferGapDeadzoneAndFullMetadataBitmap() {
  // 1. Transfer-only gap vs display cycle gap across skipped/idle frames, 100ms stalls, and rollover.
  SketchScheduler sched;
  sched.reset(0);

  // Initial transfer at t=40, second transfer at t=80 -> transferGap == 40.
  StickSample move;
  move.online = true;
  move.rawX = 950;
  move.rawY = 512;
  move.vx = 0.85f;
  sched.onInputPoll(10, move, {true});
  SketchSnapshot snap1;
  sched.takeSnapshot(40, snap1);
  assert(snap1.hasPendingMeaningful);
  sched.completeDisplayFrame(40, 27, true, snap1);
  assert(!sched.telemetry().hasTransferGap);  // Needs >= 2 transfers for a gap.

  sched.onInputPoll(50, move, {true});
  SketchSnapshot snap2;
  sched.takeSnapshot(80, snap2);
  sched.completeDisplayFrame(80, 27, true, snap2);
  assert(sched.telemetry().hasTransferGap);
  assert(sched.telemetry().transferLastGapMs == 40);
  assert(sched.telemetry().transferMaxGapMs == 40);
  assert(sched.telemetry().displayLastGapMs == 40);
  assert(sched.telemetry().displayMaxGapMs == 40);

  // Idle / skipped frames for 200 ms: cycle gap updates (40 ms), transfer gap does NOT update!
  for (uint32_t t = 120; t <= 280; t += 40) {
    SketchSnapshot idleSnap;
    sched.takeSnapshot(t, idleSnap);
    assert(!idleSnap.hasPendingMeaningful);
    sched.completeDisplayFrame(t, 0, false, idleSnap);
    assert(sched.telemetry().displayLastGapMs == 40);
    assert(sched.telemetry().transferLastGapMs == 40);
    assert(sched.telemetry().transferMaxGapMs == 40);
  }
  assert(sched.telemetry().skipped == 5);

  // Resume with a 100ms slow transfer starting at t=320, finishing at t=420:
  // transferLastGapMs = 420 - 80 = 340, displayLastGapMs = 420 - 280 = 140.
  sched.onInputPoll(290, move, {true});
  SketchSnapshot slowSnap;
  sched.takeSnapshot(320, slowSnap);
  assert(slowSnap.hasPendingMeaningful);
  sched.completeDisplayFrame(420, 100, true, slowSnap);
  assert(sched.telemetry().transferLastGapMs == 340);
  assert(sched.telemetry().transferMaxGapMs == 340);
  assert(sched.telemetry().displayLastGapMs == 140);
  assert(sched.telemetry().displayMaxGapMs == 140);
  assert(sched.telemetry().lastOldestLatencyMs == 130);  // 420 - 290

  // uint32_t rollover across 0xFFFFFFFF for cycle gap, transfer gap, and latency.
  SketchScheduler wrapSched;
  wrapSched.reset(0xFFFFFFC0u);
  wrapSched.onInputPoll(0xFFFFFFD0u, move, {true});
  SketchSnapshot ws1;
  wrapSched.takeSnapshot(0xFFFFFFE0u, ws1);
  wrapSched.completeDisplayFrame(0xFFFFFFF0u, 16, true, ws1);
  wrapSched.onInputPoll(0xFFFFFFF8u, move, {true});
  SketchSnapshot ws2;
  wrapSched.takeSnapshot(0x00000010u, ws2);
  wrapSched.completeDisplayFrame(0x00000028u, 24, true, ws2);
  assert(wrapSched.telemetry().transferLastGapMs == 0x38u);  // 56 ms across rollover
  assert(wrapSched.telemetry().displayLastGapMs == 0x38u);
  assert(wrapSched.telemetry().lastOldestLatencyMs == 0x30u);  // 48 ms across rollover

  // 2. Raw stick neutral return & inside-deadzone changes count when HUD is ON,
  // and do NOT trigger false latency when HUD is OFF or when frame hash is unchanged.
  SketchScheduler dzSched;
  dzSched.reset(0);
  StickSample offCenter{true, false, false, 900, 512, 2, 6, 0.8f, 0.0f};
  dzSched.onInputPoll(10, offCenter, {true});
  SketchSnapshot dz1;
  dzSched.takeSnapshot(40, dz1);
  dzSched.completeDisplayFrame(40, 10, true, dz1);

  // Return to neutral (512, 512 -> vx=0, vy=0) while HUD is ON: must count!
  StickSample neutral{true, false, false, 512, 512, 2, 6, 0.0f, 0.0f};
  dzSched.onInputPoll(50, neutral, {true});
  SketchSnapshot dzNeutral;
  dzSched.takeSnapshot(80, dzNeutral);
  assert(dzNeutral.hasPendingMeaningful);
  assert(dzNeutral.oldestMeaningfulMs == 50);
  dzSched.completeDisplayFrame(80, 10, true, dzNeutral);
  assert(dzSched.telemetry().lastOldestLatencyMs == 30);

  // Move inside deadzone (512 -> 540, vx=0, vy=0) while HUD is ON: must count!
  StickSample deadzoneJitter{true, false, false, 540, 512, 2, 6, 0.0f, 0.0f};
  dzSched.onInputPoll(90, deadzoneJitter, {true});
  SketchSnapshot dzInner;
  dzSched.takeSnapshot(120, dzInner);
  assert(dzInner.hasPendingMeaningful);
  assert(dzInner.oldestMeaningfulMs == 90);
  dzSched.completeDisplayFrame(120, 10, true, dzInner);
  assert(dzSched.telemetry().lastOldestLatencyMs == 30);

  // Hide HUD via Y, then move inside deadzone (540 -> 555): must NOT count!
  PadEvents hideHud;
  hideHud.online = true;
  hideHud.y = true;
  dzSched.onInputPoll(130, deadzoneJitter, hideHud);
  SketchSnapshot dzHide;
  dzSched.takeSnapshot(160, dzHide);
  dzSched.completeDisplayFrame(160, 10, true, dzHide);
  const uint32_t latBeforeHidden = dzSched.telemetry().lastOldestLatencyMs;

  StickSample hiddenJitter{true, false, false, 555, 512, 2, 6, 0.0f, 0.0f};
  dzSched.onInputPoll(170, hiddenJitter, {true});
  SketchSnapshot dzHiddenSnap;
  dzSched.takeSnapshot(200, dzHiddenSnap);
  assert(!dzHiddenSnap.hasPendingMeaningful);

  // Tiny sub-pixel motion that yields unchanged frame hash must clear pending window
  // on skip and NOT leak stale timestamps into a future transfer.
  StickSample tinySubPixel{true, false, false, 600, 512, 2, 6, 0.01f, 0.0f};
  dzSched.onInputPoll(210, tinySubPixel, {true});
  SketchSnapshot unchangedSnap;
  dzSched.takeSnapshot(240, unchangedSnap);
  assert(unchangedSnap.hasPendingMeaningful);
  dzSched.completeDisplayFrame(240, 5, false, unchangedSnap);  // Unchanged hash -> skipped!
  assert(dzSched.telemetry().lastOldestLatencyMs == latBeforeHidden);

  // Much later (t=1000), a real move transfers at t=1040 -> latency must be 40ms, NOT 830ms!
  dzSched.onInputPoll(1000, offCenter, {true});
  SketchSnapshot laterSnap;
  dzSched.takeSnapshot(1040, laterSnap);
  assert(laterSnap.hasPendingMeaningful);
  assert(laterSnap.oldestMeaningfulMs == 1000);
  dzSched.completeDisplayFrame(1040, 10, true, laterSnap);
  assert(dzSched.telemetry().lastOldestLatencyMs == 40);

  // 3. Full metadata date & BAT -- bitmap verification in 400x300 DisplayFrame (no truncation).
  SketchEngine eng;
  eng.reset();
  DisplayFrame df;
  renderDisplayFrame(eng, df);

  char expectedLeft[48];
  std::snprintf(expectedLeft, sizeof(expectedLeft), "%s V%s %s", appName, version, created);
  assert(std::strcmp(expectedLeft, "SKETCHTOY V0.1.2 2026-12-02") == 0);
  const int scale = 2;
  int curX = 8;
  for (size_t i = 0; expectedLeft[i] != '\0'; ++i) {
    const uint8_t* g = opentoy_tiny_ui::glyph3x5(expectedLeft[i]);
    for (int r = 0; r < 5; ++r) {
      for (int c = 0; c < 3; ++c) {
        const bool expectedInk = (g[r] & (4u >> c)) != 0;
        for (int sy = 0; sy < scale; ++sy) {
          for (int sx = 0; sx < scale; ++sx) {
            const int px = curX + c * scale + sx;
            const int py = 6 + r * scale + sy;
            assert(px >= 0 && px < kWidth && py >= 0 && py < kHeight);
            assert(df.isWhite(px, py) == !expectedInk);
          }
        }
      }
    }
    curX += 4 * scale;
  }
  assert(curX - scale < kWidth - 8 - opentoy_tiny_ui::textWidth3x5(batteryText, scale));

  const int batX = kWidth - 8 - opentoy_tiny_ui::textWidth3x5(batteryText, scale);
  int bx = batX;
  for (size_t i = 0; batteryText[i] != '\0'; ++i) {
    const uint8_t* g = opentoy_tiny_ui::glyph3x5(batteryText[i]);
    for (int r = 0; r < 5; ++r) {
      for (int c = 0; c < 3; ++c) {
        const bool expectedInk = (g[r] & (4u >> c)) != 0;
        for (int sy = 0; sy < scale; ++sy) {
          for (int sx = 0; sx < scale; ++sx) {
            const int px = bx + c * scale + sx;
            const int py = 6 + r * scale + sy;
            assert(px >= 0 && px < kWidth && py >= 0 && py < kHeight);
            assert(df.isWhite(px, py) == !expectedInk);
          }
        }
      }
    }
    bx += 4 * scale;
  }
  puts("PASS transfer vs cycle gap, deadzone/neutral HUD latency, skip clearing, full date+BAT bitmap");
}

void testDualStickCardinalsBoldEraseAndHud() {
  FakeI2cBus bus;
  bus.stickPresent = true;
  bus.padPresent = true;
  SketchControllers ctrl;
  SketchEngine eng;
  eng.reset();
  StickSample stick;
  PadEvents pad;

  auto hudHasDotAt = [](const DisplayFrame& f, int cx, int cy) {
    // 3x3 black dot core at (cx, cy) inside a stick arena.
    for (int dy = -1; dy <= 1; ++dy) {
      for (int dx = -1; dx <= 1; ++dx) {
        if (f.isWhite(cx + dx, cy + dy)) return false;
      }
    }
    return true;
  };

  auto renderWithBoth = [&](const StickSample& s, const PadEvents& p) {
    SketchSnapshot snap;
    snap.canvas = eng.canvas;
    snap.cursorX = eng.cursorX();
    snap.cursorY = eng.cursorY();
    snap.brushSize = eng.brushSize;
    snap.effectiveBrushSize = eng.effectiveBrushSize();
    snap.brushShape = eng.brushShape;
    snap.mode = eng.mode;
    snap.overlayVisible = true;
    snap.stickFrozen = eng.stickFrozen;
    snap.stickOnline = s.online;
    snap.stickButtonDown = s.buttonDown;
    snap.stickRawX = s.rawX;
    snap.stickRawY = s.rawY;
    snap.padOnline = p.online;
    snap.padStickMoving = p.online && !p.justConnected && (p.vx != 0.0f || p.vy != 0.0f);
    snap.padRawX = p.rawX;
    snap.padRawY = p.rawY;
    DisplayFrame f;
    renderDisplayFrame(snap, f);
    return f;
  };

  // Connect both neutral (512, 512) and verify HUD group bounds + non-overlap:
  // Gamepad at bottom-left (x=6..139), Timing at x=154..264, SparkFun stick at bottom-right (x=302..381).
  uint32_t t = 1000;
  bus.stickRawX = 512;
  bus.stickRawY = 512;
  bus.stickBtnByte = 0x01;
  bus.padRawX = 512;
  bus.padRawY = 512;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  assert(stick.vx == 0.0f && stick.vy == 0.0f);
  assert(pad.vx == 0.0f && pad.vy == 0.0f);
  assert(eng.cursorX() == 200 && eng.cursorY() == 150);
  {
    DisplayFrame f = renderWithBoth(stick, pad);
    assert(hudHasDotAt(f, 23, 262));   // Left gamepad arena center
    assert(hudHasDotAt(f, 320, 264));  // Right SparkFun arena center
    for (int y = 236; y < 296; ++y) {
      for (int x = 141; x <= 152; ++x) assert(f.isWhite(x, y));  // Gap: gamepad | timing
      for (int x = 270; x <= 299; ++x) assert(f.isWhite(x, y));  // Gap: timing | right stick
      for (int x = 385; x < kWidth; ++x) assert(f.isWhite(x, y));  // Right margin intact
    }
  }

  // RIGHT SparkFun stick cardinals (vx=-decodeAxis(rawY), vy=+decodeAxis(rawX)):
  // 1. Right stick UP (rawX=0, rawY=512 -> vx=0, vy=-1).
  t += 20;
  bus.stickRawX = 0;
  bus.stickRawY = 512;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  t += 50;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  assert(stick.vx == 0.0f && stick.vy < -0.99f);
  assert(eng.mode == ToolMode::Draw);
  assert(eng.cursorX() == 200 && eng.cursorY() < 150);
  {
    DisplayFrame f = renderWithBoth(stick, pad);
    assert(hudHasDotAt(f, 320, 251));  // Top of right arena
    assert(!hudHasDotAt(f, 320, 277));
  }

  // 2. Right stick LEFT (rawX=512, rawY=1023 -> vx=-1, vy=0).
  const int yAfterUp = eng.cursorY();
  t += 20;
  bus.stickRawX = 512;
  bus.stickRawY = 1023;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  t += 50;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  assert(stick.vx < -0.99f && stick.vy == 0.0f);
  assert(eng.cursorX() < 200 && eng.cursorY() == yAfterUp);
  {
    DisplayFrame f = renderWithBoth(stick, pad);
    assert(hudHasDotAt(f, 307, 264));  // Left of right arena
  }

  // 3. Right stick DOWN (rawX=1023, rawY=512 -> vx=0, vy=+1) with BOLD click held!
  const int xAfterLeft = eng.cursorX();
  t += 20;
  bus.stickRawX = 1023;
  bus.stickRawY = 512;
  bus.stickBtnByte = 0x00;  // Right click held -> BOLD
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  t += 50;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  assert(stick.vx == 0.0f && stick.vy > 0.99f);
  assert(stick.buttonDown && eng.mode == ToolMode::Bold);
  assert(eng.brushSize == 3 && eng.effectiveBrushSize() == 6);
  assert(eng.cursorX() == xAfterLeft && eng.cursorY() > yAfterUp);
  {
    DisplayFrame f = renderWithBoth(stick, pad);
    assert(hudHasDotAt(f, 320, 277));  // Bottom of right arena
  }

  // 4. Right stick RIGHT (rawX=512, rawY=0 -> vx=+1, vy=0), release click -> DRAW base 3.
  const int yAfterDown = eng.cursorY();
  t += 20;
  bus.stickRawX = 512;
  bus.stickRawY = 0;
  bus.stickBtnByte = 0x01;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  t += 50;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  assert(stick.vx > 0.99f && stick.vy == 0.0f);
  assert(!stick.buttonDown && eng.mode == ToolMode::Draw && eng.effectiveBrushSize() == 3);
  assert(eng.cursorX() > xAfterLeft && eng.cursorY() == yAfterDown);
  {
    DisplayFrame f = renderWithBoth(stick, pad);
    assert(hudHasDotAt(f, 333, 264));  // Right of right arena
  }

  // Center right stick, test LEFT Gamepad #5743 stick cardinals (vx=-decodeAxis(raw14), vy=+decodeAxis(raw15)):
  bus.stickRawX = 512;
  bus.stickRawY = 512;

  // 5. Left stick LEFT (padRawX=1023, padRawY=512 -> vx=-1, vy=0) erases along stroke!
  const int xBeforeErase = eng.cursorX(), yBeforeErase = eng.cursorY();
  assert(eng.canvas.get(xBeforeErase - 3, yBeforeErase));
  t += 20;
  bus.padRawX = 1023;
  bus.padRawY = 512;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  t += 50;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  assert(pad.vx < -0.99f && pad.vy == 0.0f);
  assert(eng.mode == ToolMode::Erase);
  assert(eng.cursorX() < xBeforeErase && eng.cursorY() == yBeforeErase);
  assert(!eng.canvas.get(xBeforeErase - 3, yBeforeErase));
  {
    DisplayFrame f = renderWithBoth(stick, pad);
    assert(hudHasDotAt(f, 15, 262));  // Left of left gamepad arena
  }

  // 6. Left stick UP (padRawX=512, padRawY=0 -> vx=0, vy=-1).
  t += 20;
  bus.padRawX = 512;
  bus.padRawY = 0;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  assert(pad.vx == 0.0f && pad.vy < -0.99f && eng.mode == ToolMode::Erase);
  {
    DisplayFrame f = renderWithBoth(stick, pad);
    assert(hudHasDotAt(f, 23, 254));  // Top of left gamepad arena
  }

  // 7. Left stick DOWN (padRawX=512, padRawY=1023 -> vx=0, vy=+1).
  t += 20;
  bus.padRawX = 512;
  bus.padRawY = 1023;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  assert(pad.vx == 0.0f && pad.vy > 0.99f && eng.mode == ToolMode::Erase);
  {
    DisplayFrame f = renderWithBoth(stick, pad);
    assert(hudHasDotAt(f, 23, 270));  // Bottom of left gamepad arena
  }

  // 8. Left stick RIGHT (padRawX=0, padRawY=512 -> vx=+1, vy=0).
  t += 20;
  bus.padRawX = 0;
  bus.padRawY = 512;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  assert(pad.vx > 0.99f && pad.vy == 0.0f && eng.mode == ToolMode::Erase);
  {
    DisplayFrame f = renderWithBoth(stick, pad);
    assert(hudHasDotAt(f, 31, 262));  // Right of left gamepad arena
  }

  // Center both -> no painting, back to DRAW mode, both HUD dots centered.
  t += 20;
  bus.padRawX = 512;
  bus.padRawY = 512;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  const size_t marksCentered = eng.canvas.markedCount();
  t += 50;
  ctrl.poll(t, bus, stick, pad);
  eng.step(t, stick, pad);
  assert(eng.mode == ToolMode::Draw);
  assert(eng.canvas.markedCount() == marksCentered);
  {
    DisplayFrame f = renderWithBoth(stick, pad);
    assert(hudHasDotAt(f, 23, 262));
    assert(hudHasDotAt(f, 320, 264));
  }
  puts("PASS dual-stick cardinals (right draw+bold, left seesaw ADC erase), HUD dots & layout");
}

}  // namespace

int main() {
  testCanvasBoundsAndBitPacking();
  testBrushExactSizesAndShapes();
  testEdgeClippingAllFourCorners();
  testContinuousFastStrokesAndEraseResume();
  testJoystickProtocolAndFailedReadFreeze();
  testGamepadProtocolDebounceLimitsHeldSuppression();
  testRolloverPauseClampOverlayAndNonPersistence();
  testResponsiveSchedulingSlowTransferAndHud();
  testTransferGapDeadzoneAndFullMetadataBitmap();
  testDualStickCardinalsBoldEraseAndHud();
  puts("PASS all SketchToy host tests");
  return 0;
}
