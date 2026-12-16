/*
  Momentum-PD: the tone pages and drawings. Included by Display.h.

  Page layout as the subtractive Momentum: the four encoders in the corners, title at y=150,
  page indicator below, voice grid and ARP/SEQ/CLK/KEY indicators at the top. The drawings
  go in the band between the indicators and the title (y 92-146).
*/
#ifndef MOMENTUM_PD_DISPLAY_H
#define MOMENTUM_PD_DISPLAY_H

#define PD_DRAW_TOP 92
#define PD_DRAW_H 42

// The page title, voice grid, indicators, page indicator and encoder corners.
// grey: the title of a page for a line the line select doesn't play.
FLASHMEM void renderPDPageChrome(String title, uint8_t pages, uint8_t no, bool grey = false)
{
  tft.setFont(Arial_16);
  tft.setTextColor(grey ? ILI9341_DARKGREY : ILI9341_BLUE);
  tft.setTextDatum(TC_DATUM);
  tft.drawString(title, 160, 150);
  renderVoiceGrid();
  renderArpIndicator();
  if (!arpRunning)
    renderSeqIndicator();
  renderMidiClk();
  renderKeyboardIndicator();
  renderPageIndicator(pages, no, 175);
  renderCorners();
}

// "Line 1 " with the line being edited
FLASHMEM String pdLineTitle(const char *what)
{
  return "Line " + String(pdLine + 1) + " " + what;
}

FLASHMEM bool pdEditLineUsed()
{
  return pdLineUsed(groupvec[activeGroupIndex]->getTone().lineSelect, pdLine);
}

// A CZ envelope: up to 8 steps from level 0, each to its level at its rate. The end step goes
// back to 0. The key is held at the sustain step (drawn as a grey hold). Higher rates are
// faster, so shorter segments. selStep is drawn highlighted.
FLASHMEM void renderPDEnvelope(const PDEnv &e, uint8_t selStep, int16_t x0, int16_t y0, int16_t w, int16_t h)
{
  const uint8_t end = min((uint8_t)7, e.end);
  const bool hasSustain = e.sustain != PD_NO_SUSTAIN && e.sustain < end;
  const int16_t holdW = hasSustain ? w / 8 : 0;
  float segW[8];
  float total = 0.0f;
  uint8_t prev = 0;
  for (uint8_t i = 0; i <= end; i++)
  {
    uint8_t target = i == end ? 0 : e.level[i];
    float dist = abs((int)target - (int)prev) / 99.0f;
    float slow = (99 - e.rate[i]) * (99 - e.rate[i]) / 99.0f; // Slow rates take much longer
    segW[i] = 2.0f + slow * (0.25f + 0.75f * dist);
    total += segW[i];
    prev = target;
  }
  // Every step at least minW wide, so its number can be read; the rest shared by time
  const float minW = 9.0f;
  float scale = (w - holdW - minW * (end + 1)) / total;
  for (uint8_t i = 0; i <= end; i++)
    segW[i] = segW[i] * scale + minW;
  scale = 1.0f;
  auto yFor = [&](uint8_t level) -> int16_t
  { return y0 + h - (int16_t)(level * h / 99); };

  tft.drawFastHLine(x0, y0 + h, w, ILI9341_DARKERGREY);
  float x = x0;
  int16_t y = yFor(0);
  tft.setFont(Arial_8);
  tft.setTextDatum(TC_DATUM);
  for (uint8_t i = 0; i <= end; i++)
  {
    float nx = x + segW[i] * scale;
    int16_t ny = yFor(i == end ? 0 : e.level[i]);
    bool sel = i == selStep;
    uint16_t colour = sel ? ILI9341_YELLOW : ILI9341_CYAN;
    tft.drawLine(x, y, nx, ny, colour);
    if (sel)
      tft.drawLine(x, y - 1, nx, ny - 1, colour); // Thicker
    tft.setTextColor(sel ? ILI9341_YELLOW : ILI9341_MIDGREY);
    tft.drawString(String(i + 1), (x + nx) / 2, y0 + h + 3);
    x = nx;
    y = ny;
    if (hasSustain && i == e.sustain) // Key held: stays here
    {
      for (int16_t d = 0; d < holdW; d += 4)
        tft.drawFastHLine(x + d, y, 2, ILI9341_LIGHTGREY);
      tft.drawFastVLine(x, y0, h, ILI9341_DARKGREY);
      tft.setTextColor(ILI9341_LIGHTGREY);
      tft.drawString(F("S"), x + holdW / 2, y0 - 10);
      x += holdW;
    }
  }
}

FLASHMEM void renderEditEnvelope(uint8_t kind, int16_t x0, int16_t w)
{
  renderPDEnvelope(pdEditLine().env[kind], pdStep[kind], x0, PD_DRAW_TOP + 2, w, PD_DRAW_H);
}

// One cycle of a wave (its code and the line's window) at DCW amount d (0-1)
FLASHMEM void renderPDCycle(uint8_t code, uint8_t window, float d, int16_t x0, int16_t y0, int16_t w, int16_t h, uint16_t colour)
{
  int16_t mid = y0 + h / 2;
  int16_t px = x0, py = mid;
  for (int16_t i = 0; i <= w; i++)
  {
    float v = PDEngine::shape(code, window, (float)i / (w + 1), d); // -1..1
    int16_t y = mid - (int16_t)(v * (h / 2));
    if (i > 0)
      tft.drawLine(px, py, x0 + i, y, colour);
    px = x0 + i;
    py = y;
  }
}

// The waves of a line as it plays them: wave 1, then wave 2 on the next cycle if it's on
FLASHMEM void renderPDLineWaves(const PDLine &ln, float d, int16_t x0, int16_t y0, int16_t w, int16_t h, uint16_t colour)
{
  tft.drawFastHLine(x0, y0 + h / 2, w, ILI9341_DARKERGREY);
  if (ln.wave2On)
  {
    renderPDCycle(ln.wave1, ln.window, d, x0, y0, w / 2 - 1, h, colour);
    renderPDCycle(ln.wave2, ln.window, d, x0 + w / 2, y0, w / 2 - 1, h, colour);
  }
  else
    renderPDCycle(ln.wave1, ln.window, d, x0, y0, w, h, colour);
}

// Two cycles of the vibrato wave (1 triangle, 2 saw up, 3 saw down, 4 square)
FLASHMEM void renderVibratoWave(uint8_t wave, int16_t x0, int16_t y0, int16_t w, int16_t h)
{
  int16_t mid = y0 + h / 2;
  tft.drawFastHLine(x0, mid, w, ILI9341_DARKERGREY);
  int16_t px = x0, py = mid;
  for (int16_t i = 0; i <= w; i++)
  {
    float ph = fmodf(2.0f * i / w, 1.0f);
    float v;
    switch (wave)
    {
    case 2:
      v = 2.0f * ph - 1.0f;
      break;
    case 3:
      v = 1.0f - 2.0f * ph;
      break;
    case 4:
      v = ph < 0.5f ? 1.0f : -1.0f;
      break;
    default:
      v = ph < 0.25f ? 4.0f * ph : (ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f);
      break;
    }
    int16_t y = mid - (int16_t)(v * (h / 2));
    if (i > 0)
      tft.drawLine(px, py, x0 + i, y, ILI9341_CYAN);
    px = x0 + i;
    py = y;
  }
}

FLASHMEM void renderDCOPage(uint8_t no)
{
  tft.fillScreen(ILI9341_BLACK);
  bool used = pdEditLineUsed();
  if (no == 1)
  {
    // At most of the waveshape, so the waves look as they're named
    renderPDLineWaves(pdEditLine(), 0.8f, 70, PD_DRAW_TOP + 2, 180, PD_DRAW_H, used ? ILI9341_CYAN : ILI9341_DARKGREY);
    renderPDPageChrome(pdLineTitle("Waves"), 3, no, !used);
  }
  else
  {
    renderEditEnvelope(PDENV_DCO, 70, 180);
    renderPDPageChrome(pdLineTitle("Pitch Env"), 3, no, !used);
  }
}

FLASHMEM void renderLinePage(uint8_t no)
{
  tft.fillScreen(ILI9341_BLACK);
  const PDTone &t = groupvec[activeGroupIndex]->getTone();
  tft.setTextDatum(TC_DATUM);
  if (no == 1)
  {
    tft.setFont(Arial_24);
    tft.setTextColor(ILI9341_WHITE);
    tft.drawString(PD_LINESEL_STR[t.lineSelect & 3], 160, 98);
    String mod = pdIsRingMod(t.modulation) ? F("Ring") : (pdIsNoiseMod(t.modulation) ? F("Noise") : F(""));
    if (t.muteLine1)
      mod += mod.length() ? F(", line 1 muted") : F("Line 1 muted");
    tft.setFont(Arial_12);
    tft.setTextColor(ILI9341_MIDGREY);
    tft.drawString(mod, 160, 128);
    renderPDPageChrome(F("Lines"), 2, no);
  }
  else
  {
    // The second line's detune, as the CZ shows it
    tft.setFont(Arial_20);
    tft.setTextColor(t.lineSelect >= 2 ? ILI9341_WHITE : ILI9341_DARKGREY);
    String s = String(t.detuneDown ? "-" : "+") + String(t.detuneOct) + F(" oct  ") + String(t.detuneNote) + F(" st  ") + String(t.detuneFine);
    tft.drawString(s, 160, 104);
    renderPDPageChrome(F("Detune"), 2, no, t.lineSelect < 2);
  }
}

FLASHMEM void renderDCWPage(uint8_t no)
{
  tft.fillScreen(ILI9341_BLACK);
  bool used = pdEditLineUsed();
  if (no == 1)
  {
    // The envelope, and the waves at the level of the step being edited
    renderEditEnvelope(PDENV_DCW, 50, 150);
    const PDLine &ln = pdEditLine();
    float d = ln.env[PDENV_DCW].level[pdStep[PDENV_DCW]] / 99.0f;
    renderPDLineWaves(ln, d, 215, PD_DRAW_TOP + 2, 56, PD_DRAW_H, used ? ILI9341_GREEN : ILI9341_DARKGREY);
  }
  else
    renderEditEnvelope(PDENV_DCW, 70, 180);
  renderPDPageChrome(pdLineTitle("Timbre Env"), 2, no, !used);
}

FLASHMEM void renderVibPage()
{
  tft.fillScreen(ILI9341_BLACK);
  renderVibratoWave(groupvec[activeGroupIndex]->getTone().vibWave, 100, PD_DRAW_TOP + 4, 120, 36);
  renderPDPageChrome(F("Vibrato"), 3, 1);
}

FLASHMEM void renderCtrlPage(uint8_t no)
{
  tft.fillScreen(ILI9341_BLACK);
  renderPDPageChrome(no == 1 ? F("Bend & Portamento") : F("Wheel & Aftertouch"), 3, no + 1);
}

FLASHMEM void renderDCAPage(uint8_t no)
{
  tft.fillScreen(ILI9341_BLACK);
  if (no == 3)
  {
    renderPDPageChrome(F("Velocity"), 3, no);
    return;
  }
  bool used = pdEditLineUsed();
  renderEditEnvelope(PDENV_DCA, 70, 180);
  renderPDPageChrome(pdLineTitle("Amp Env"), 3, no, !used);
}

// CZ .syx files: banks on the left, files in /SYX on the right
FLASHMEM void renderSyxPage()
{
  tft.fillScreen(ILI9341_BLACK);
  tft.setFont(Arial_16);
  tft.setTextColor(ILI9341_YELLOW);
  tft.setTextDatum(TC_DATUM);
  tft.drawString(F("CZ .syx Files"), 160, 19);
  tft.drawFastHLine(10, 42, tft.width() - 20, ILI9341_RED);
  renderBankList();
  tft.setTextDatum(TL_DATUM);
  tft.setFont(Arial_12);
  if (!cardStatus)
  {
    tft.setTextColor(ILI9341_RED);
    tft.drawString(F("No SD card"), 110, 57);
  }
  else if (syxFiles.size() == 0)
  {
    tft.setTextColor(ILI9341_DARKYELLOW);
    tft.drawString(F("No .syx files in"), 110, 57);
    tft.drawString(F("the SYX folder"), 110, 77);
  }
  else
  {
    // Up to 7 files, scrolled to keep the selected one in view
    const uint8_t rows = 7;
    uint8_t first = syxFileIndex >= rows ? syxFileIndex - rows + 1 : 0;
    for (uint8_t r = 0; r < rows && first + r < syxFiles.size(); r++)
    {
      uint8_t i = first + r;
      String name = syxFiles[i];
      if (name.length() > 22)
        name = name.substring(0, 20) + "..";
      int16_t y = 57 + 20 * r;
      if (i == syxFileIndex)
      {
        tft.getTextBounds(name, 110, y, &xt, &yt, &wt, &ht);
        tft.fillRect(108, yt - 1, wt + 4, ht + 2, ILI9341_ORANGE);
        tft.setTextColor(ILI9341_BLACK);
      }
      else
        tft.setTextColor(ILI9341_DARKYELLOW);
      tft.drawString(name, 110, y);
    }
  }
  if (syxStatus.length() > 0)
  {
    tft.setTextColor(ILI9341_WHITE); // Right column, clear of the bank list and the corners
    tft.drawString(syxStatus, 110, 195);
  }
  renderCorners();
}

// Tone browser: .syx files on the left (as the banks on the Recall page), their tones on the right
FLASHMEM void renderVoiceBrowserPage()
{
  tft.fillScreen(ILI9341_BLACK);
  tft.setFont(Arial_16);
  tft.setTextColor(ILI9341_YELLOW);
  tft.setTextDatum(TC_DATUM);
  tft.drawString(F("CZ Tones"), 160, 26);
  tft.drawFastHLine(10, 48, tft.width() - 20, ILI9341_RED);
  tft.setTextDatum(TL_DATUM);
  const uint8_t rows = 8;
  if (!cardStatus || syxFiles.size() == 0)
  {
    tft.setFont(Arial_12);
    tft.setTextColor(cardStatus ? ILI9341_DARKYELLOW : ILI9341_RED);
    tft.drawString(cardStatus ? F("No .syx files in") : F("No SD card"), 110, 57);
    if (cardStatus)
      tft.drawString(F("the SYX folder"), 110, 77);
    renderCorners();
    return;
  }

  // Files, without .syx, scrolled to keep the selected one in view
  tft.setFont(Arial_12_Bold);
  uint8_t first = syxFileIndex >= rows ? syxFileIndex - rows + 1 : 0;
  for (uint8_t r = 0; r < rows && first + r < syxFiles.size(); r++)
  {
    uint8_t i = first + r;
    String name = syxFiles[i].substring(0, syxFiles[i].length() - 4);
    if (name.length() > 9)
      name = name.substring(0, 8) + "..";
    int16_t y = 57 + 20 * r;
    if (i == syxFileIndex)
    {
      tft.getTextBounds(name, 2, y, &xt, &yt, &wt, &ht);
      tft.fillRect(0, yt - 1, wt + 2, ht + 2, ILI9341_ORANGE);
      tft.setTextColor(ILI9341_BLACK);
    }
    else
      tft.setTextColor(ILI9341_RED);
    tft.drawString(name, 2, y);
  }

  // Tones, a page of 8 at a time, as the patches on the Recall page
  if (vbCount == 0)
  {
    tft.setFont(Arial_12);
    tft.setTextColor(ILI9341_DARKYELLOW);
    tft.drawString(vbStatus, 110, 57);
  }
  else
  {
    char name[CZ_NAME_LEN + 8];
    uint8_t page = vbVoiceIndex / rows * rows;
    for (uint8_t r = 0; r < rows && page + r < vbCount; r++)
    {
      uint8_t v = page + r;
      vbVoiceName(v, name, sizeof(name));
      String toneStr = String(v + 1) + " " + name;
      if (toneStr.length() > 20)
        toneStr = toneStr.substring(0, 18) + "..";
      int16_t y = 57 + 20 * r;
      if (v == vbVoiceIndex)
      {
        tft.getTextBounds(toneStr, 110, y, &xt, &yt, &wt, &ht);
        tft.fillRect(xt - 2, yt - 1, wt + 4, ht + 2, ILI9341_YELLOW);
        tft.setTextColor(ILI9341_BLACK);
      }
      else
        tft.setTextColor(ILI9341_DARKYELLOW);
      tft.drawString(toneStr, 110, y);
    }
  }
  renderCorners();
}

// A long job in progress (pdProgress), over whatever was on the screen
FLASHMEM void renderProgressOverlay()
{
  tft.fillRect(40, 60, 240, 110, ILI9341_NAVY);
  tft.drawRect(40, 60, 240, 110, ILI9341_BLUE);
  tft.setTextDatum(TC_DATUM);
  tft.setFont(Arial_14);
  tft.setTextColor(ILI9341_YELLOW);
  tft.drawString(pdProgress.title, 160, 75);
  tft.setFont(Arial_12);
  tft.setTextColor(ILI9341_WHITE);
  tft.drawString(String(pdProgress.done) + F(" of ") + String(pdProgress.total), 160, 105);
  const int16_t barX = 60, barY = 135, barW = 200, barH = 14;
  tft.drawRect(barX, barY, barW, barH, ILI9341_WHITE);
  if (pdProgress.total > 0)
    tft.fillRect(barX + 2, barY + 2, (barW - 4) * pdProgress.done / pdProgress.total, barH - 4, ILI9341_GREEN);
  tft.setTextDatum(TL_DATUM);
}

// Main page, top right: the line select and the waves of the lines played
FLASHMEM void renderMainPagePD()
{
  const PDTone &t = groupvec[activeGroupIndex]->getTone();
  tft.setFont(Arial_10);
  tft.setTextColor(ILI9341_MIDGREY);
  tft.setTextDatum(TC_DATUM);
  tft.drawString("LINE " + String(PD_LINESEL_STR[t.lineSelect & 3]), 274, 48);
  bool two = pdLineUsed(t.lineSelect, 0) && pdLineUsed(t.lineSelect, 1);
  int16_t w = two ? 28 : 60;
  if (pdLineUsed(t.lineSelect, 0))
    renderPDLineWaves(t.line[0], 0.8f, 245, 62, w, 22, ILI9341_CYAN);
  if (pdLineUsed(t.lineSelect, 1))
    renderPDLineWaves(t.line[1], 0.8f, two ? 277 : 245, 62, w, 22, ILI9341_GREEN);
}

#endif
