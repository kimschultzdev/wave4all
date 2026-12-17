/* wave4all: playing notes from the pad -- scale pads, chord pads, arp / latch.
 * Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
 *
 * 8 pads = the d-pad (LEFT DOWN UP RIGHT) + the face buttons (Y B X A), low to high, always in
 * the chosen key and scale, so a wrong note is impossible. Camelot codes shown for DJs.
 * How the pads share the buttons with the knobs is a setting (Kim, Dec 8):
 *   PADS IN PLAY   the PLAY screen is always pads; hold SELECT to use the buttons on the knobs
 *   PADS STYLE     only the PLAY style "PADS" plays notes; the other styles keep the knobs
 *   HOLD L2        knobs as usual; while L2 is held the 8 buttons are pads */
#include "app.h"
#include "ui.h"
#include <cmath>
#include <cstdio>
#include <cstring>

const char* PADSHARE_NAME[NPADSHARE] = { "PADS IN PLAY", "PADS STYLE", "HOLD L2" };
const char* KEY_NAME[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

struct Scale { const char* name; int n; int step[7]; };
static const Scale SCALES[NSCALES] = {
  { "MINOR", 7, { 0, 2, 3, 5, 7, 8, 10 } },      { "MAJOR", 7, { 0, 2, 4, 5, 7, 9, 11 } },
  { "DORIAN", 7, { 0, 2, 3, 5, 7, 9, 10 } },     { "PHRYGIAN", 7, { 0, 1, 3, 5, 7, 8, 10 } },
  { "MIXOLYDIAN", 7, { 0, 2, 4, 5, 7, 9, 10 } }, { "HARM MINOR", 7, { 0, 2, 3, 5, 7, 8, 11 } },
  { "MINOR PENTA", 5, { 0, 3, 5, 7, 10 } },      { "MAJOR PENTA", 5, { 0, 2, 4, 7, 9 } },
};
const char* scale_name(int s) { return SCALES[(s % NSCALES + NSCALES) % NSCALES].name; }

static const int PADB[NPADS] = { B_LEFT, B_DOWN, B_UP, B_RIGHT, B_Y, B_B, B_X, B_A };
static int pad_of(int b) { for (int i = 0; i < NPADS; ++i) if (PADB[i] == b) return i; return -1; }

static int held[NPADS][4], nheld[NPADS];   /* notes each pad is sounding */
static bool lit[NPADS];

/* arp: latched chord, 1/16 notes */
static int arp_pad = -1, arp_notes[4], arp_step = 0, arp_on_note = -1;
static double arp_t = 0;

static int degree_note(int d) {
  const Scale& s = SCALES[g_ui.scale];
  int root = 48 + g_ui.key + 12 * g_ui.octave;
  int o = d >= 0 ? d / s.n : -((-d + s.n - 1) / s.n);
  return root + 12 * o + s.step[d - o * s.n];
}

/* notes a pad plays: one note, or the scale's own triad on that degree */
static int pad_notes(int p, int* out) {
  out[0] = degree_note(p);
  if (g_ui.note_mode == NOTE_SCALE) return 1;
  out[1] = degree_note(p + 2);
  out[2] = degree_note(p + 4);
  return 3;
}

void pad_label(int p, char* b, int n) {
  int nt[4];
  int k = pad_notes(p, nt);
  if (k == 1) { snprintf(b, n, "%s%d", KEY_NAME[nt[0] % 12], nt[0] / 12 - 1); return; }
  int third = nt[1] - nt[0], fifth = nt[2] - nt[0];
  const char* q = third == 4 ? (fifth == 8 ? "+" : "") : third == 3 ? (fifth == 6 ? "dim" : "m") : "sus";
  snprintf(b, n, "%s%s", KEY_NAME[nt[0] % 12], q);
}

/* "A MINOR \xC2\xB7 8A" (Camelot for major / minor) */
const char* key_text(void) {
  static char b[48];
  int code = 0;
  if (g_ui.scale == SCALE_MINOR) code = ((g_ui.key - 9 + 12) * 7 % 12) + 8;
  if (g_ui.scale == SCALE_MAJOR) code = (g_ui.key * 7 % 12) + 8;
  code = code > 12 ? code - 12 : code;
  if (code) snprintf(b, sizeof b, "%s %s \xC2\xB7 %d%c", KEY_NAME[g_ui.key], scale_name(g_ui.scale), code,
                     g_ui.scale == SCALE_MINOR ? 'A' : 'B');
  else snprintf(b, sizeof b, "%s %s", KEY_NAME[g_ui.key], scale_name(g_ui.scale));
  return b;
}

bool pads_active(void) {
  if (g_ui.mode != MODE_PLAY || g_ui.note_mode == NOTE_MIDI) return false;
  if (g_ui.play_style == PLAY_PADS) return true;
  if (g_ui.pad_share == PADS_IN_PLAY) return true;
  if (g_ui.pad_share == PADS_HOLD_L2) return g_pad.down[B_L2];
  return false;
}

bool pads_shown(void) {   /* draw pads instead of knobs */
  return g_ui.mode == MODE_PLAY && g_ui.note_mode != NOTE_MIDI &&
         (g_ui.play_style == PLAY_PADS || g_ui.pad_share == PADS_IN_PLAY ||
          (g_ui.pad_share == PADS_HOLD_L2 && g_pad.down[B_L2]));
}

bool is_pad_button(int b) { return pad_of(b) >= 0; }

static void arp_stop(void) {
  if (arp_pad >= 0) synth_arp(nullptr, 0);
  arp_on_note = -1;
  if (arp_pad >= 0) lit[arp_pad] = false;
  arp_pad = -1;
}

/* called for every pad-button press / release in the plain layer; true = it was a note */
bool pads_press(int b, bool down) {
  /* HOLD L2: L2 itself is the "pads" key in PLAY */
  if (b == B_L2 && g_ui.mode == MODE_PLAY && g_ui.pad_share == PADS_HOLD_L2 && g_ui.note_mode != NOTE_MIDI) {
    g_ui.dirty = true;
    return true;
  }
  int p = pad_of(b);
  if (p < 0) return false;
  if (!down) {
    if (!nheld[p]) return false;
    if (!g_ui.hold) for (int i = 0; i < nheld[p]; ++i) synth_note(held[p][i], 0, false);
    nheld[p] = 0;
    if (g_ui.note_mode != NOTE_ARP) lit[p] = false;
    g_ui.dirty = true;
    return true;
  }
  if (!pads_active()) return false;
  g_ui.dirty = true;
  if (g_ui.note_mode == NOTE_ARP) {         /* latch: a pad starts its chord, the same pad stops it */
    bool same = arp_pad == p;
    arp_stop();
    if (!same) {
      int n[4];
      pad_notes(p, n);
      n[1] = degree_note(p + 2); n[2] = degree_note(p + 4); n[3] = n[0] + 12;
      memcpy(arp_notes, n, sizeof n);
      arp_pad = p; lit[p] = true; arp_step = 0; arp_t = 0;
      synth_arp(arp_notes, 4);   /* the audio thread plays it: first note now, then every 1/16 on the grid */
    }
    nheld[p] = 0;
    return true;
  }
  nheld[p] = pad_notes(p, held[p]);
  for (int i = 0; i < nheld[p]; ++i) synth_note(held[p][i], 0.8f, true);
  lit[p] = true;
  return true;
}

void pads_tick(double dt) {
  if (arp_pad < 0) return;
  if (g_ui.note_mode != NOTE_ARP) { arp_stop(); return; }
  (void)dt;
}

void pads_all_off(void) { arp_stop(); for (int p = 0; p < NPADS; ++p) { nheld[p] = 0; lit[p] = false; } synth_panic(); }

/* ---- drawing: two diamonds like the buttons themselves (d-pad left, face buttons right) ---- */
static void diamond(float cx, float cy, float s, int first, const char* const* btn) {
  int u = g_lay.u;
  const float off[4][2] = { { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 0 } };   /* LEFT/Y, DOWN/B, UP/X, RIGHT/A */
  float r = s * 0.42f;
  for (int i = 0; i < 4; ++i) {
    int p = first + i;
    float px = cx + off[i][0] * s, py = cy + off[i][1] * s;
    bool on = lit[p];
    bool root = degree_note(p) % 12 == (g_ui.key + 120) % 12;
    SDL_Color c = on ? TH.acc : root ? mix(TH.panel2, TH.acc, 0.25f) : TH.panel2;
    disc(px, py, r + 2, on ? TH.acc3 : alpha(TH.dim, 90));
    disc(px, py, r, c);
    char b[16];
    pad_label(p, b, sizeof b);
    int f = r > u * 2.2f ? FT_BIG : FT_BODY;
    text_c(f, px, py - font_h(f) * 0.62f, on ? TH.bg : TH.text, b);
    text_c(FT_SMALL, px, py + font_h(f) * 0.38f, on ? TH.bg : TH.dim, btn[i]);
  }
}

void pads_draw(float x, float y, float w, float h) {
  int u = g_lay.u;
  panel(x, y, w, h, TH.panel, u * 0.5f);
  char hdr[96];
  snprintf(hdr, sizeof hdr, "%s  \xC2\xB7  %s  \xC2\xB7  OCT %+d%s", NOTEMODE_NAME[g_ui.note_mode], key_text(), g_ui.octave,
           g_ui.hold ? "  \xC2\xB7  HOLD" : "");
  text_fit(FT_SMALL, x + u * 0.6f, y + u * 0.4f, TH.acc3, hdr, w - u * 1.2f, 0);
  if (g_ui.note_mode == NOTE_ARP) {
    char b[48]; snprintf(b, sizeof b, link_enabled() ? "LINK %.0f BPM  1/16" : "%.0f BPM  1/16", synth_bpm());
    text_r(FT_SMALL, x + w - u * 0.6f, y + u * 0.4f, TH.dim, b);
  }
  float top = y + u * 0.6f + font_h(FT_SMALL);
  float ah = h - (top - y) - u * 0.4f;
  /* centre-to-pad distance: a diamond is 2s + 2r wide and tall (r = 0.42 s) -> 2.84 s, plus a margin */
  float s = std::min(w / 2 / 3.0f, ah / 3.0f);
  static const char* DP[4] = { "LEFT", "DOWN", "UP", "RIGHT" };
  static const char* FB[4] = { "Y", "B", "X", "A" };
  diamond(x + w * 0.25f, top + ah / 2, s, 0, DP);
  diamond(x + w * 0.75f, top + ah / 2, s, 4, FB);
}
