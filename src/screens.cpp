/* wave4all: screens (PLAY styles, EDIT tabs, MOD matrix, SETTINGS) and what the buttons do.
 * Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
 *
 * PLAY  = performance screen; its style (DECK / XY / SPLIT) is a choice in Settings.
 * EDIT  = Vital's sections as tabs (L1/R1): OSC FILTER ENV LFO FX MOD SET; units on L2/R2
 *         (OSC 1-3 + SAMPLE, FILTER 1-2, ENV 1-6, LFO 1-8, the 9 effects).
 * Sticks always drive their mod-matrix rows (STICK L X ... STICK R Y), in every screen. */
#include "app.h"
#include "ui.h"
#include "wavetables.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

Ui g_ui;
const char* TAB_NAME[NTABS] = { "OSC", "FILTER", "ENV", "LFO", "FX", "MOD", "SET" };
const char* PLAY_STYLE_NAME[NPLAYSTYLES] = { "DECK", "BIG XY", "SPLIT", "PADS" };
const char* VALKEY_NAME[NVALKEYS] = { "Y / X BUTTONS", "D-PAD LEFT / RIGHT", "RIGHT STICK" };
const char* NOTEMODE_NAME[NNOTEMODES] = { "SCALE PADS", "CHORD PADS", "ARP / LATCH", "MIDI ONLY" };
static const char* SET_PAGE_NAME[NSETPAGES] = { "PRESETS", "GENERAL", "AUDIO", "PAD MAP", "MIDI" };

/* ---- pages: which knobs each EDIT tab shows ------------------------------------------------- */
struct PDef { const char* suffix; const char* label; };

static const PDef OSC_P[] = {
  { "@table", "TABLE" }, { "on", "ON" }, { "wave_frame", "FRAME" }, { "destination", "OUTPUT" },
  { "spectral_morph_type", "MORPH" }, { "spectral_morph_amount", "MORPH AMT" },
  { "distortion_type", "WARP" }, { "distortion_amount", "WARP AMT" },
  { "unison_voices", "UNISON" }, { "unison_detune", "DETUNE" }, { "unison_blend", "BLEND" },
  { "stereo_spread", "STEREO" }, { "level", "LEVEL" }, { "pan", "PAN" }, { "transpose", "TRANSPOSE" },
  { "tune", "FINE" }, { nullptr, nullptr } };
static const PDef SMP_P[] = {
  { "on", "ON" }, { "level", "LEVEL" }, { "pan", "PAN" }, { "destination", "OUTPUT" },
  { "transpose", "TRANSPOSE" }, { "tune", "FINE" }, { "keytrack", "KEYTRACK" }, { "loop", "LOOP" },
  { "bounce", "BOUNCE" }, { "random_phase", "RND PHASE" }, { nullptr, nullptr } };
static const PDef FLT_P[] = {
  { "on", "ON" }, { "model", "MODEL" }, { "style", "STYLE" }, { "cutoff", "CUTOFF" },
  { "resonance", "RESONANCE" }, { "drive", "DRIVE" }, { "blend", "BLEND" }, { "keytrack", "KEYTRACK" },
  { "mix", "MIX" }, { "osc1_input", "OSC 1 IN" }, { "osc2_input", "OSC 2 IN" }, { "osc3_input", "OSC 3 IN" },
  { "sample_input", "SAMPLE IN" }, { "filter_input", "FILTER IN" }, { nullptr, nullptr } };
static const PDef ENV_P[] = {
  { "delay", "DELAY" }, { "attack", "ATTACK" }, { "hold", "HOLD" }, { "decay", "DECAY" },
  { "sustain", "SUSTAIN" }, { "release", "RELEASE" }, { "attack_power", "ATK CURVE" },
  { "decay_power", "DEC CURVE" }, { "release_power", "REL CURVE" }, { nullptr, nullptr } };
static const PDef LFO_P[] = {
  { "@shape", "SHAPE" }, { "sync_type", "MODE" }, { "sync", "TIMING" }, { "frequency", "RATE" },
  { "tempo", "TEMPO" }, { "phase", "PHASE" }, { "fade_time", "FADE IN" }, { "delay_time", "DELAY" },
  { "stereo", "STEREO" }, { "smooth_mode", "SMOOTH" }, { "smooth_time", "SMOOTH T" },
  { "keytrack_transpose", "KEYTRACK" }, { nullptr, nullptr } };

static const PDef FX_CHORUS[] = { { "on", "ON" }, { "dry_wet", "MIX" }, { "voices", "VOICES" }, { "frequency", "RATE" },
  { "sync", "TIMING" }, { "tempo", "TEMPO" }, { "mod_depth", "DEPTH" }, { "feedback", "FEEDBACK" },
  { "delay_1", "DELAY 1" }, { "delay_2", "DELAY 2" }, { "cutoff", "CUTOFF" }, { "spread", "SPREAD" }, { nullptr, nullptr } };
static const PDef FX_COMP[] = { { "on", "ON" }, { "mix", "MIX" }, { "attack", "ATTACK" }, { "release", "RELEASE" },
  { "enabled_bands", "BANDS" }, { "low_gain", "LOW GAIN" }, { "band_gain", "MID GAIN" }, { "high_gain", "HIGH GAIN" },
  { nullptr, nullptr } };
static const PDef FX_DELAY[] = { { "on", "ON" }, { "dry_wet", "MIX" }, { "feedback", "FEEDBACK" }, { "style", "STYLE" },
  { "sync", "TIMING" }, { "frequency", "TIME" }, { "tempo", "TEMPO" }, { "filter_cutoff", "FILTER" },
  { "filter_spread", "FLT SPREAD" }, { nullptr, nullptr } };
static const PDef FX_DIST[] = { { "on", "ON" }, { "type", "TYPE" }, { "drive", "DRIVE" }, { "mix", "MIX" },
  { "filter_order", "FILTER" }, { "filter_cutoff", "CUTOFF" }, { "filter_resonance", "RESONANCE" },
  { "filter_blend", "FLT BLEND" }, { nullptr, nullptr } };
static const PDef FX_EQ[] = { { "on", "ON" }, { "low_mode", "LOW MODE" }, { "low_cutoff", "LOW FREQ" }, { "low_gain", "LOW GAIN" },
  { "band_mode", "MID MODE" }, { "band_cutoff", "MID FREQ" }, { "band_gain", "MID GAIN" }, { "band_resonance", "MID Q" },
  { "high_mode", "HIGH MODE" }, { "high_cutoff", "HIGH FREQ" }, { "high_gain", "HIGH GAIN" }, { "low_resonance", "LOW Q" },
  { nullptr, nullptr } };
static const PDef FX_FLANGER[] = { { "on", "ON" }, { "dry_wet", "MIX" }, { "feedback", "FEEDBACK" }, { "frequency", "RATE" },
  { "sync", "TIMING" }, { "tempo", "TEMPO" }, { "mod_depth", "DEPTH" }, { "center", "CENTER" },
  { "phase_offset", "OFFSET" }, { nullptr, nullptr } };
static const PDef FX_PHASER[] = { { "on", "ON" }, { "dry_wet", "MIX" }, { "feedback", "FEEDBACK" }, { "frequency", "RATE" },
  { "sync", "TIMING" }, { "tempo", "TEMPO" }, { "mod_depth", "DEPTH" }, { "center", "CENTER" },
  { "phase_offset", "OFFSET" }, { "blend", "BLEND" }, { nullptr, nullptr } };
static const PDef FX_REVERB[] = { { "on", "ON" }, { "dry_wet", "MIX" }, { "decay_time", "DECAY" }, { "size", "SIZE" },
  { "delay", "PRE-DELAY" }, { "pre_low_cutoff", "LOW CUT" }, { "pre_high_cutoff", "HIGH CUT" },
  { "low_shelf_gain", "LOW SHELF" }, { "high_shelf_gain", "HIGH SHELF" }, { "chorus_amount", "CHORUS" },
  { "chorus_frequency", "CHO RATE" }, { nullptr, nullptr } };

struct FxDef { const char* prefix; const char* name; const PDef* p; };
static const FxDef FX[] = {
  { "chorus_", "CHORUS", FX_CHORUS }, { "compressor_", "COMP", FX_COMP }, { "delay_", "DELAY", FX_DELAY },
  { "distortion_", "DIST", FX_DIST }, { "eq_", "EQ", FX_EQ }, { "filter_fx_", "FILTER", FLT_P },
  { "flanger_", "FLANGER", FX_FLANGER }, { "phaser_", "PHASER", FX_PHASER }, { "reverb_", "REVERB", FX_REVERB } };
static const int NFX = sizeof FX / sizeof FX[0];

int page_units(int tab) {
  switch (tab) {
    case TAB_OSC: return 4;
    case TAB_FILTER: return 2;
    case TAB_ENV: return 6;
    case TAB_LFO: return 8;
    case TAB_FX: return NFX;
    default: return 1;
  }
}

const char* page_unit_name(int tab, int unit) {
  static char b[32];
  switch (tab) {
    case TAB_OSC: if (unit == 3) return "SAMPLE"; snprintf(b, sizeof b, "OSC %d", unit + 1); return b;
    case TAB_FILTER: snprintf(b, sizeof b, "FILTER %d", unit + 1); return b;
    case TAB_ENV: snprintf(b, sizeof b, "ENV %d", unit + 1); return b;
    case TAB_LFO: snprintf(b, sizeof b, "LFO %d", unit + 1); return b;
    case TAB_FX: return FX[unit].name;
    default: return TAB_NAME[tab];
  }
}

/* parameter names live in a pool so Ctl can hold plain pointers */
static const char* pooled(const std::string& s) {
  static std::map<std::string, std::string> pool;
  auto it = pool.find(s);
  if (it == pool.end()) it = pool.emplace(s, s).first;
  return it->second.c_str();
}

static std::map<std::string, std::string> g_dest_label;

int page_controls(int tab, int unit, Ctl* out, int max) {
  const PDef* p = nullptr;
  std::string prefix;
  char b[32];
  switch (tab) {
    case TAB_OSC:
      if (unit == 3) { p = SMP_P; prefix = "sample_"; }
      else { p = OSC_P; snprintf(b, sizeof b, "osc_%d_", unit + 1); prefix = b; }
      break;
    case TAB_FILTER: p = FLT_P; snprintf(b, sizeof b, "filter_%d_", unit + 1); prefix = b; break;
    case TAB_ENV: p = ENV_P; snprintf(b, sizeof b, "env_%d_", unit + 1); prefix = b; break;
    case TAB_LFO: p = LFO_P; snprintf(b, sizeof b, "lfo_%d_", unit + 1); prefix = b; break;
    case TAB_FX: p = FX[unit].p; prefix = FX[unit].prefix; break;
    default: return 0;
  }
  int n = 0;
  for (; p[n].suffix && n < max; ++n) {
    std::string name = p[n].suffix[0] == '@' ? std::string(p[n].suffix) + "_" + std::to_string(unit) : prefix + p[n].suffix;
    out[n].param = pooled(name);
    out[n].label = p[n].label;
    if (p[n].suffix[0] != '@' && !g_dest_label.count(name)) {
      std::string head = tab == TAB_FX ? FX[unit].name : page_unit_name(tab, unit);
      g_dest_label[name] = head + " " + p[n].label;
    }
  }
  return n;
}

const char* dest_label(const char* param) {
  auto it = g_dest_label.find(param);
  return it == g_dest_label.end() ? param : it->second.c_str();
}

/* every modulatable knob, in page order (for the MOD matrix destination list) */
static std::vector<const char*> g_dests;
static void build_dests(void) {
  if (!g_dests.empty()) return;
  Ctl c[32];
  for (int t = TAB_OSC; t <= TAB_FX; ++t)
    for (int u = 0; u < page_units(t); ++u) {
      int n = page_controls(t, u, c, 32);
      for (int i = 0; i < n; ++i) if (mod_dest_ok(c[i].param)) g_dests.push_back(c[i].param);
    }
}

float mod_on(const char* param) {
  float m = 0;
  ModRow r;
  for (int i = 0; mod_row(i, &r); ++i) if (r.dest == param) m += r.amount;
  return m;
}

/* ---- pseudo controls (not Vital parameters) ------------------------------------------------- */
static bool is_pseudo(const char* p) { return p[0] == '@'; }
static int pseudo_unit(const char* p) { return atoi(strrchr(p, '_') + 1); }
static const char* pseudo_text(const char* p) {
  if (!strncmp(p, "@table", 6)) return W4_TABLE_NAMES[synth_table(pseudo_unit(p))];
  if (!strncmp(p, "@shape", 6)) return LFO_SHAPE_NAME[synth_lfo_get_shape(pseudo_unit(p))];
  return "";
}
static void pseudo_step(const char* p, int d) {
  int u = pseudo_unit(p);
  if (!strncmp(p, "@table", 6)) synth_load_table(u, ((synth_table(u) + d) % W4_NUM_TABLES + W4_NUM_TABLES) % W4_NUM_TABLES);
  else if (!strncmp(p, "@shape", 6)) synth_lfo_shape(u, synth_lfo_get_shape(u) + d);
}

static void pseudo_cell(float x, float y, float w, float h, const char* p, const char* label, bool sel) {
  int u = g_lay.u;
  if (sel) panel(x + 2, y + 2, w - 4, h - 4, TH.panel2, u * 0.4f);
  float pw = w - u * 0.8f, ph = u * 1.6f, px = x + (w - pw) / 2, py = y + (h - ph) / 2 - font_h(FT_SMALL) * 0.4f;
  panel(px - 1, py - 1, pw + 2, ph + 2, alpha(TH.acc, 160), ph / 2 + 1);
  panel(px, py, pw, ph, TH.panel2, ph / 2);
  text_fit(FT_SMALL, px + pw / 2, py + (ph - font_h(FT_SMALL)) / 2, TH.acc, pseudo_text(p), pw - u * 0.4f, 1);
  text_fit(FT_SMALL, x + w / 2, py + ph + u * 0.2f, sel ? TH.acc3 : TH.dim, label, w - 4, 1);
}

/* one control cell, drawn the right way for its kind */
static void cell(float x, float y, float w, float h, const Ctl& c, bool sel) {
  if (is_pseudo(c.param)) pseudo_cell(x, y, w, h, c.param, c.label, sel);
  else if (param_indexed(c.param)) chooser(x, y, w, h, c.param, c.label, sel);
  else knob(x, y, w, h, c.param, c.label, sel, mod_on(c.param));
}

/* ---- top bar + hint bar ------------------------------------------------------------------------- */
static void top_bar(void) {
  int u = g_lay.u, W = g_lay.W, H = g_lay.top_h;
  fill(0, 0, W, H, TH.bar);
  float ty = (H - font_h(FT_BODY)) / 2;
  float x = u * 0.6f;
  text(FT_BODY, x, ty, TH.bar_acc, "wave4all");
  x += text_w(FT_BODY, "wave4all") + u * 0.6f;
  /* right side: voices, CPU, level meter */
  float rx = W - u * 0.6f, mw = u * 0.45f, mh = H - u * 0.8f;
  for (int c = 1; c >= 0; --c) {
    float lv = synth_level(c), db = lv > 1e-5f ? 20 * log10f(lv) : -60;
    float t = std::max(0.0f, std::min(1.0f, (db + 48) / 48));
    rx -= mw;
    fill(rx, u * 0.4f, mw - 2, mh, TH.panel2);
    fill(rx, u * 0.4f + mh * (1 - t), mw - 2, mh * t, db > -1 ? TH.bad : db > -9 ? TH.acc3 : TH.good);
  }
  rx -= u * 0.5f;
  char b[64];
  if (link_enabled()) {             /* Ableton Link: how many apps share the tempo */
    snprintf(b, sizeof b, "LINK %d", link_peers());
    text_r(FT_SMALL, rx, (H - font_h(FT_SMALL)) / 2, link_peers() ? TH.acc : TH.bar_dim, b);
    rx -= text_w(FT_SMALL, b) + u * 0.6f;
  }
  if (synth_limit() < 0.95f) {      /* the limiter is turning chords down */
    text_r(FT_SMALL, rx, (H - font_h(FT_SMALL)) / 2, TH.acc3, "LIMIT");
    rx -= text_w(FT_SMALL, "LIMIT") + u * 0.6f;
  }
  float cpu = synth_cpu();
  snprintf(b, sizeof b, "CPU %d%%", (int)(cpu + 0.5f));
  text_r(FT_SMALL, rx, (H - font_h(FT_SMALL)) / 2, cpu < 50 ? TH.bar_dim : cpu < 80 ? TH.acc3 : TH.bad, b);
  rx -= text_w(FT_SMALL, b) + u * 0.6f;
  snprintf(b, sizeof b, "%d/%d V", synth_voices(), (int)synth_get("polyphony"));
  text_r(FT_SMALL, rx, (H - font_h(FT_SMALL)) / 2, TH.bar_dim, b);
  rx -= text_w(FT_SMALL, b) + u * 0.8f;

  if (g_ui.mode == MODE_PLAY) {
    std::string pn = g_ui.preset_name + (g_ui.preset_changed ? " *" : "");
    text_fit(FT_BODY, x, ty, TH.bar_text, pn.c_str(), rx - x - u * 4, 0);
    snprintf(b, sizeof b, "PLAY \xC2\xB7 %s", PLAY_STYLE_NAME[g_ui.play_style]);
    text_r(FT_SMALL, rx, (H - font_h(FT_SMALL)) / 2, TH.style == STYLE_BEVEL ? TH.bar_text : TH.acc2, b);
  } else {
    /* tabs fill the space between the logo and the status */
    float tw = (rx - x) / NTABS;
    for (int t = 0; t < NTABS; ++t) {
      float tx = x + t * tw;
      bool on = t == g_ui.tab;
      if (on) panel(tx + 2, u * 0.25f, tw - 4, H - u * 0.5f, TH.panel2, u * 0.35f);
      text_fit(FT_SMALL, tx + tw / 2, (H - font_h(FT_SMALL)) / 2, on ? TH.acc3 : TH.bar_dim, TAB_NAME[t], tw - 4, 1);
      if (on && TH.style != STYLE_BEVEL) fill(tx + u * 0.4f, H - u * 0.3f, tw - u * 0.8f, std::max(2, u / 8), TH.acc3);
    }
  }
}

static const char* SHORT[NACT];
static void init_short(void) {
  for (int a = 0; a < NACT; ++a) SHORT[a] = ACT_NAME[a];
  SHORT[ACT_UP] = SHORT[ACT_DOWN] = SHORT[ACT_LEFT] = SHORT[ACT_RIGHT] = "move";
  SHORT[ACT_OK] = "open"; SHORT[ACT_BACK] = "back"; SHORT[ACT_VAL_UP] = "+"; SHORT[ACT_VAL_DOWN] = "-";
  SHORT[ACT_BIG_UP] = "++"; SHORT[ACT_BIG_DOWN] = "--";
  SHORT[ACT_TAB_PREV] = SHORT[ACT_TAB_NEXT] = "tab"; SHORT[ACT_UNIT_PREV] = SHORT[ACT_UNIT_NEXT] = "unit";
  SHORT[ACT_MODE] = "PLAY/EDIT"; SHORT[ACT_MOD_ASSIGN] = "modulate"; SHORT[ACT_DEFAULT] = "default";
  SHORT[ACT_TO_PLAY] = "to PLAY"; SHORT[ACT_PRESET_PREV] = SHORT[ACT_PRESET_NEXT] = "preset";
  SHORT[ACT_PRESETS] = "presets"; SHORT[ACT_SAVE] = "save"; SHORT[ACT_SETTINGS] = "settings";
  SHORT[ACT_PANIC] = "panic";
  SHORT[ACT_HOLD] = "hold"; SHORT[ACT_MIDI_LEARN] = "MIDI learn";
  SHORT[ACT_KEY_DOWN] = SHORT[ACT_KEY_UP] = "key"; SHORT[ACT_SCALE_NEXT] = "scale"; SHORT[ACT_NOTE_MODE] = "pad mode";
  SHORT[ACT_OCT_DOWN] = SHORT[ACT_OCT_UP] = "octave"; SHORT[ACT_BIG_UP] = SHORT[ACT_BIG_DOWN] = "big step";
}

static void hint_bar(void) {
  if (!g_ui.hints) return;
  int u = g_lay.u, W = g_lay.W, y0 = g_lay.H - g_lay.hint_h;
  fill(0, y0, W, g_lay.hint_h, TH.panel);
  if (!SHORT[0]) init_short();
  int l = pad_layer();
  float x = u * 0.5f, y = y0 + (g_lay.hint_h - font_h(FT_SMALL) * 1.15f) / 2;
  auto pair = [&](int b1, int b2, const char* name) {   /* "L1/R1 tab" when both share a meaning */
    int a1 = g_pad_map[l][b1], a2 = g_pad_map[l][b2];
    if (!a1 && !a2) return;
    char bb[16]; snprintf(bb, sizeof bb, "%s/%s", BNAME[b1], BNAME[b2]);
    x += chip(x, y, bb, name ? name : SHORT[a1 ? a1 : a2], l ? TH.acc2 : TH.dim);
  };
  auto one = [&](int b) { int a = g_pad_map[l][b]; if (a) x += chip(x, y, BNAME[b], SHORT[a], l ? TH.acc2 : TH.dim); };
  if (kb_open()) {
    x += chip(x, y, "D-PAD", "move", TH.dim); x += chip(x, y, "A", "type", TH.dim); x += chip(x, y, "B", "delete", TH.dim);
    x += chip(x, y, "X", "space", TH.dim); x += chip(x, y, "Y", "save", TH.acc);
    return;
  }
  if (l == LAYER_PLAIN && g_ui.mode == MODE_EDIT && g_ui.tab == TAB_SET && g_ui.set_page == SET_PRESETS) {
    x += chip(x, y, "UP/DN", "move", TH.dim); x += chip(x, y, "A", "load / save", TH.dim);
    x += chip(x, y, "Y/X", "next / prev", TH.acc); x += chip(x, y, "L2/R2", "category", TH.acc);
    if (x < W - u * 9) x += chip(x, y, "SEL+B", "delete", TH.dim);
    return;
  }
  if (l == LAYER_PLAIN && pads_shown() && g_ui.pad_share == PADS_HOLD_L2 && g_ui.play_style != PLAY_PADS) {
    x += chip(x, y, "L2 +", "D-PAD / ABXY play notes", TH.acc);
    x += chip(x, y, "START +", "UP/DN oct  L/R key", TH.dim);
  } else if (l == LAYER_PLAIN && pads_shown()) {
    x += chip(x, y, "D-PAD + ABXY", "notes", TH.acc);
    if (g_ui.play_style != PLAY_PADS) x += chip(x, y, "SEL +", "knobs", TH.dim);
    x += chip(x, y, "START +", "UP/DN oct  L/R key  L2 scale", TH.dim);
    if (x < W - u * 9) x += chip(x, y, "L1/R1", "style", TH.dim);
  } else if (l == LAYER_PLAIN && g_ui.mode == MODE_PLAY && g_ui.pad_share == PADS_HOLD_L2 && g_ui.note_mode != NOTE_MIDI) {
    x += chip(x, y, "D-PAD", "move", TH.dim); pair(B_Y, B_X, "value");
    x += chip(x, y, "hold L2", "notes", TH.acc);
    if (x < W - u * 9) x += chip(x, y, "SEL", "PLAY/EDIT", TH.dim);
  } else if (l == LAYER_SELECT && pads_shown()) {
    text(FT_SMALL, x, y + 1, TH.acc2, "SELECT +");
    x += text_w(FT_SMALL, "SELECT +") + u * 0.5f;
    x += chip(x, y, "D-PAD", "pick knob", TH.acc2);
    x += chip(x, y, g_ui.value_keys == VK_STICK ? "R STICK" : "Y/X", "turn knob", TH.acc2);
    x += chip(x, y, "A", "open in EDIT", TH.acc2);
  } else if (l == LAYER_PLAIN) {
    bool knobs = g_ui.mode == MODE_PLAY || g_ui.tab <= TAB_FX;
    if (g_ui.value_keys == VK_DPAD && knobs) { x += chip(x, y, "UP/DN", "move", TH.dim); x += chip(x, y, "L/R", "value", TH.dim); }
    else if (g_ui.value_keys == VK_STICK && knobs && g_ui.mode == MODE_EDIT) {
      x += chip(x, y, "D-PAD", "move", TH.dim); x += chip(x, y, "R STICK", "value", TH.dim);
    } else { x += chip(x, y, "D-PAD", "move", TH.dim); pair(B_Y, B_X, "value"); }
    one(B_A); one(B_B);
    if (g_ui.mode == MODE_EDIT) { pair(B_L1, B_R1, "tab"); pair(B_L2, B_R2, "unit"); }
    if (x < W - u * 9) x += chip(x, y, "SEL", "PLAY/EDIT", TH.dim);
    if (x < W - u * 9) chip(x, y, "START", "presets", TH.dim);
  } else {
    text(FT_SMALL, x, y + 1, TH.acc2, l == LAYER_SELECT ? "SELECT +" : "START +");
    x += text_w(FT_SMALL, l == LAYER_SELECT ? "SELECT +" : "START +") + u * 0.5f;
    /* pairs first (d-pad, shoulders), then the single buttons, as far as the bar goes */
    pair(B_UP, B_DOWN, nullptr); pair(B_LEFT, B_RIGHT, nullptr);
    const int rest[] = { B_A, B_B, B_X, B_Y, B_L1, B_R1, B_L2, B_R2, B_L3, B_R3 };
    for (int b : rest) if (x < W - u * 6) one(b);
  }
}

/* ---- grids ---------------------------------------------------------------------------------------- */
static int g_cols = 4, g_count = 0;   /* last drawn grid, for cursor moves */

static void control_grid(float x, float y, float w, float h, const Ctl* c, int n, int sel, int cols) {
  int rows = (n + cols - 1) / cols;
  float cw = w / cols, ch = std::min(h / std::max(1, rows), g_lay.u * (g_ui.big_knobs ? 10.0f : 7.5f));
  float minh = g_lay.u * (g_ui.big_knobs ? 6.5f : 4.6f);
  panel(x, y, w, h, TH.panel, g_lay.u * 0.5f);
  int first_row = 0;
  if (ch < minh) {                       /* too many rows: scroll to keep the selection visible */
    int vis = std::max(1, (int)(h / minh));
    ch = h / vis;
    first_row = std::max(0, std::min(sel / cols - vis / 2, rows - vis));
    rows = vis;
    if (first_row > 0) text_c(FT_SMALL, x + w / 2, y - font_h(FT_SMALL), TH.dim, "^");
  }
  for (int i = first_row * cols; i < n && i < (first_row + rows) * cols; ++i) {
    int r = i / cols - first_row, k = i % cols;
    cell(x + k * cw, y + r * ch, cw, ch, c[i], i == sel);
  }
  g_cols = cols; g_count = n;
}

static int grid_cols(float w) {
  int c = (int)(w / (g_lay.u * (g_ui.big_knobs ? 11.0f : 8.0f)));
  return std::max(g_ui.big_knobs ? 2 : 3, std::min(8, c));
}

/* ---- visuals for the EDIT tabs -------------------------------------------------------------------- */
static void filter_view(float x, float y, float w, float h, const char* pre) {
  int u = g_lay.u;
  panel(x, y, w, h, TH.panel, u * 0.5f);
  char k[64];
  snprintf(k, sizeof k, "%scutoff", pre); float cut = synth_get(k);
  snprintf(k, sizeof k, "%sresonance", pre); float res = synth_get(k);
  snprintf(k, sizeof k, "%sblend", pre); float blend = synth_get(k);
  snprintf(k, sizeof k, "%sstyle", pre); int style = (int)synth_get(k);
  snprintf(k, sizeof k, "%son", pre); bool on = synth_get(k) > 0.5f;
  const int NP = 120;
  float xs[NP], ys[NP];
  float q = 0.5f + res * res * 12.0f, fc = 440.0f * powf(2.0f, (cut - 69) / 12.0f);
  int poles = style == 1 || style == 3 ? 2 : 1;
  float ix = x + u * 0.5f, iw = w - u, iy = y + u * 0.6f, ih = h - u * 1.2f;
  for (int i = 0; i < NP; ++i) {
    float f = 20.0f * powf(1000.0f, (float)i / (NP - 1));   /* 20 Hz .. 20 kHz */
    float wr = f / fc, re = 1 - wr * wr, im = wr / q, den = re * re + im * im;
    float lp = 1.0f / sqrtf(den), bp = (wr / q) / sqrtf(den), hp = wr * wr / sqrtf(den);
    float b = std::max(-1.0f, std::min(1.0f, blend));
    float m = b < 0 ? lp + (bp - lp) * (b + 1) : bp + (hp - bp) * b;
    m = powf(std::max(m, 1e-4f), (float)poles);
    float db = 20 * log10f(m);
    xs[i] = ix + iw * i / (NP - 1);
    ys[i] = iy + ih * 0.35f - db / 48.0f * ih * 0.65f;
    ys[i] = std::max(iy, std::min(iy + ih, ys[i]));
  }
  for (int d = 1; d < 3; ++d) fill(ix, iy + ih * d / 3, iw, 1, alpha(TH.dim, 40));
  area(xs, ys, NP, iy + ih, alpha(on ? TH.acc : TH.dim, 50));
  polyline(xs, ys, NP, on ? TH.acc : TH.dim, std::max(2.0f, u * 0.14f));
  if (!on) text_c(FT_SMALL, x + w / 2, y + h / 2 - font_h(FT_SMALL) / 2, TH.dim, "OFF");
}

static void env_view(float x, float y, float w, float h, int e) {
  int u = g_lay.u;
  panel(x, y, w, h, TH.panel, u * 0.5f);
  char k[32];
  auto g = [&](const char* s) { snprintf(k, sizeof k, "env_%d_%s", e + 1, s); return synth_get(k); };
  float d = g("delay"), a = g("attack"), ho = g("hold"), de = g("decay"), s = g("sustain"), r = g("release");
  /* stage times as Vital shows them (quartic), drawn with a sustain plateau */
  float ta = a * a, td = de * de, tr = r * r, tdl = d * d, th = ho * ho;
  float total = tdl + ta + th + td + tr + 0.6f;
  float ix = x + u * 0.5f, iw = w - u, iy = y + u * 0.6f, ih = h - u * 1.2f;
  float pts[7][2] = { { 0, 0 }, { tdl, 0 }, { tdl + ta, 1 }, { tdl + ta + th, 1 }, { tdl + ta + th + td, s },
                      { tdl + ta + th + td + 0.6f, s }, { total, 0 } };
  float xs[7], ys[7];
  for (int i = 0; i < 7; ++i) { xs[i] = ix + iw * pts[i][0] / total; ys[i] = iy + ih * (1 - pts[i][1]); }
  area(xs, ys, 7, iy + ih, alpha(TH.acc, 50));
  polyline(xs, ys, 7, TH.acc, std::max(2.0f, u * 0.14f));
  for (int i = 1; i < 6; ++i) disc(xs[i], ys[i], u * 0.22f, TH.text);
}

static void lfo_view(float x, float y, float w, float h, int l) {
  int u = g_lay.u;
  panel(x, y, w, h, TH.panel, u * 0.5f);
  const int NP = 96;
  float xs[NP], ys[NP];
  float ix = x + u * 0.5f, iw = w - u, iy = y + u * 0.6f, ih = h - u * 1.2f;
  for (int i = 0; i < NP; ++i) {
    float p = (float)i / (NP - 1);
    xs[i] = ix + iw * p;
    ys[i] = iy + ih * (1 - synth_lfo_value(l, p));
  }
  fill(ix, iy + ih / 2, iw, 1, alpha(TH.dim, 50));
  area(xs, ys, NP, iy + ih, alpha(TH.acc, 50));
  polyline(xs, ys, NP, TH.acc, std::max(2.0f, u * 0.14f));
}

static void fx_chain(float x, float y, float w, float h, int sel) {
  int u = g_lay.u;
  panel(x, y, w, h, TH.panel, u * 0.5f);
  int cols = w > u * 30 ? NFX : (NFX + 1) / 2, rows = (NFX + cols - 1) / cols;
  float cw = (w - u * 0.6f) / cols, ch = (h - u * 0.6f) / rows;
  for (int i = 0; i < NFX; ++i) {
    float bx = x + u * 0.3f + (i % cols) * cw, by = y + u * 0.3f + (i / cols) * ch;
    bool on = synth_get(pooled(std::string(FX[i].prefix) + "on")) > 0.5f;
    panel(bx + 3, by + 3, cw - 6, ch - 6, i == sel ? TH.panel2 : TH.bg, u * 0.35f);
    frame(bx + 3, by + 3, cw - 6, ch - 6, i == sel ? TH.acc3 : on ? alpha(TH.acc, 160) : alpha(TH.dim, 60), 1);
    text_fit(FT_SMALL, bx + cw / 2, by + ch / 2 - font_h(FT_SMALL) * 0.9f, i == sel ? TH.acc3 : on ? TH.text : TH.dim,
             FX[i].name, cw - 8, 1);
    text_c(FT_SMALL, bx + cw / 2, by + ch / 2 + font_h(FT_SMALL) * 0.05f, on ? TH.acc : TH.dim, on ? "ON" : "off");
  }
}

/* unit strip: OSC 1 | OSC 2 | OSC 3 | SAMPLE (L2 / R2) */
static float unit_strip(float x, float y, float w) {
  int u = g_lay.u, n = page_units(g_ui.tab);
  float h = font_h(FT_SMALL) * 1.6f;
  if (n <= 1) return 0;
  if (g_ui.tab == TAB_FX) return 0;   /* the FX chain view is its own selector */
  float lab = text_w(FT_SMALL, "L2 / R2") + u * 0.6f;
  float bw = std::min((w - lab) / n, (float)u * 7);
  for (int i = 0; i < n; ++i) {
    bool on = i == g_ui.unit[g_ui.tab];
    float bx = x + i * bw;
    panel(bx + 2, y, bw - 4, h, on ? TH.panel2 : TH.panel, h / 2);
    text_fit(FT_SMALL, bx + bw / 2, y + (h - font_h(FT_SMALL)) / 2, on ? TH.acc3 : TH.dim,
             page_unit_name(g_ui.tab, i), bw - 8, 1);
  }
  text_r(FT_SMALL, x + w, y + (h - font_h(FT_SMALL)) / 2, TH.bar_dim, "L2 / R2");
  return h + g_lay.gap * 2;
}

static void edit_page(void) {
  const SDL_Rect& B = g_lay.body;
  int u = g_lay.u, t = g_ui.tab, un = g_ui.unit[t];
  float x = B.x + u * 0.5f, y = B.y + g_lay.gap * 2, w = B.w - u, h = B.h - g_lay.gap * 3;
  float sh = unit_strip(x, y, w);
  y += sh; h -= sh;
  Ctl c[32];
  int n = page_controls(t, un, c, 32);
  /* visual: on top for square / portrait screens, left column on wide ones */
  bool side = g_lay.W >= g_lay.H * 3 / 2;
  float vx = x, vy = y, vw = side ? w * 0.36f : w, vh = side ? h : h * (t == TAB_FX ? 0.24f : 0.30f);
  switch (t) {
    case TAB_OSC:
      if (un < 3) {
        char k[32]; snprintf(k, sizeof k, "osc_%d_wave_frame", un + 1);
        wave_view(vx, vy, vw, vh, un, synth_get(k));
      } else {
        panel(vx, vy, vw, vh, TH.panel, u * 0.5f);
        text_c(FT_SMALL, vx + vw / 2, vy + vh / 2 - font_h(FT_SMALL) / 2, TH.dim, "SAMPLE: built-in noise (loading samples comes later)");
      }
      break;
    case TAB_FILTER: { char p[16]; snprintf(p, sizeof p, "filter_%d_", un + 1); filter_view(vx, vy, vw, vh, p); break; }
    case TAB_ENV: env_view(vx, vy, vw, vh, un); break;
    case TAB_LFO: lfo_view(vx, vy, vw, vh, un); break;
    case TAB_FX: fx_chain(vx, vy, vw, vh, un); break;
  }
  float gx = side ? x + vw + u * 0.5f : x, gy = side ? y : y + vh + g_lay.gap * 2;
  float gw = side ? w - vw - u * 0.5f : w, gh = side ? h : h - vh - g_lay.gap * 2;
  control_grid(gx, gy, gw, gh, c, n, g_ui.sel[t], grid_cols(gw));
}

/* ---- MOD matrix ------------------------------------------------------------------------------------- */
static int g_mod_col = 0;   /* 0 source, 1 destination, 2 amount, 3 bipolar */

static void mod_page(void) {
  const SDL_Rect& B = g_lay.body;
  int u = g_lay.u;
  float x = B.x + u * 0.5f, y = B.y + g_lay.gap * 2, w = B.w - u;
  float rh = std::max(font_h(FT_BODY) * 1.6f, (float)u * 2.0f);
  float cs = w * 0.25f, cd = w * 0.37f, ca = w * 0.26f, cb = w - cs - cd - ca;
  text(FT_SMALL, x + u * 0.4f, y, TH.bar_dim, "SOURCE");
  text(FT_SMALL, x + cs + u * 0.4f, y, TH.bar_dim, "DESTINATION");
  text(FT_SMALL, x + cs + cd + u * 0.4f, y, TH.bar_dim, "AMOUNT");
  text(FT_SMALL, x + cs + cd + ca + u * 0.2f, y, TH.bar_dim, "BIPOLAR");
  y += font_h(FT_SMALL) * 1.4f;
  int n = mod_count(), sel = g_ui.sel[TAB_MOD];
  int vis = std::max(1, (int)((B.y + B.h - y - u * 0.5f) / rh));
  int first = std::max(0, std::min(sel - vis / 2, n + 1 - vis));
  for (int i = first; i <= n && i < first + vis; ++i) {
    float ry = y + (i - first) * rh;
    bool s = i == sel;
    panel(x, ry + 2, w, rh - 4, s ? TH.panel2 : TH.panel, u * 0.35f);
    if (i == n) {
      text(FT_BODY, x + u * 0.4f, ry + (rh - font_h(FT_BODY)) / 2, s ? TH.acc3 : TH.dim, "+  ADD MODULATION  (A)");
      continue;
    }
    ModRow r;
    mod_row(i, &r);
    float ty = ry + (rh - font_h(FT_BODY)) / 2;
    bool stick = r.source.compare(0, 14, "macro_control_") == 0;
    SDL_Color sc = stick ? TH.acc2 : TH.text;
    const float colx[4] = { x, x + cs, x + cs + cd, x + cs + cd + ca }, colw[4] = { cs, cd, ca, cb };
    if (s) frame(colx[g_mod_col] + 2, ry + 4, colw[g_mod_col] - 4, rh - 8, TH.acc3, 2);
    text_fit(FT_BODY, x + u * 0.4f, ty, sc, mod_label_for(r.source), cs - u * 0.8f, 0);
    text_fit(FT_BODY, x + cs + u * 0.4f, ty, TH.text, dest_label(r.dest.c_str()), cd - u * 0.8f, 0);
    /* amount: centred bar, magenta like the knob rings */
    float bx = x + cs + cd + u * 0.4f, bw = ca - u * 2.6f, by = ry + rh / 2 - u * 0.15f, mid = bx + bw / 2;
    fill(bx, by, bw, u * 0.3f, TH.bg);
    float a = std::max(-1.0f, std::min(1.0f, r.amount));
    fill(a >= 0 ? mid : mid + bw / 2 * a, by, bw / 2 * fabsf(a), u * 0.3f, TH.acc2);
    fill(mid - 1, by - u * 0.2f, 2, u * 0.7f, TH.dim);
    char b[16]; snprintf(b, sizeof b, "%+d%%", (int)roundf(r.amount * 100));
    text_r(FT_SMALL, x + cs + cd + ca - u * 0.3f, ry + (rh - font_h(FT_SMALL)) / 2, TH.text, b);
    text(FT_BODY, x + cs + cd + ca + u * 0.4f, ty, r.bipolar ? TH.acc : TH.dim, r.bipolar ? "YES" : "no");
  }
  g_count = n + 1;
}

/* ---- SETTINGS ------------------------------------------------------------------------------------ */
struct SetItem { const char* label; std::string value; };
static int g_set_n = 0;

static void set_items(std::vector<SetItem>& v) {
  char b[64];
  switch (g_ui.set_page) {
    case SET_PRESETS: {
      int cur = preset_current_index();
      bool mine = cur >= 0 && !strcmp(preset_kind_at(cur), "MY PRESETS");
      std::string nm = g_ui.preset_name + (g_ui.preset_changed ? " *" : "");
      v.push_back({ "SAVE", mine ? "overwrite " + nm : "give it a name..." });
      v.push_back({ "SAVE AS NEW", "keyboard" });
      { int c = cat_of(g_ui.preset_style); v.push_back({ "CATEGORY OF THIS SOUND", c < NCATS ? CAT_NAME[c] : "none" }); }
      v.push_back({ "SHOW", presets_filter_name() });
      for (int i = 0; i < preset_count(); ++i)
        v.push_back({ preset_name_at(i), std::string(preset_is_current(i) ? "LOADED \xC2\xB7 " : "") + preset_kind_at(i) });
      break;
    }
    case SET_GENERAL: {
      static const char* QL[NQUICK] = { "PLAY knob 1", "PLAY knob 2", "PLAY knob 3", "PLAY knob 4",
                                        "PLAY knob 5", "PLAY knob 6", "PLAY knob 7", "PLAY knob 8" };
      v.push_back({ "PLAY screen style", PLAY_STYLE_NAME[g_ui.play_style] });
      v.push_back({ "Look", THEMES[g_ui.theme].name });
      v.push_back({ "Knob size", g_ui.big_knobs ? "BIG (fewer per row)" : "NORMAL" });
      v.push_back({ "Turn knobs with", VALKEY_NAME[g_ui.value_keys] });
      v.push_back({ "Notes from the pad", NOTEMODE_NAME[g_ui.note_mode] });
      v.push_back({ "Pads and knobs share buttons", PADSHARE_NAME[g_ui.pad_share] });
      v.push_back({ "Key + scale", key_text() });
      v.push_back({ "Tempo (arp, synced LFOs + delay)", std::to_string((int)roundf(synth_bpm())) + " BPM" + (link_enabled() ? "  (LINK)" : "") });
      v.push_back({ "Button hints at the bottom", g_ui.hints ? "ON" : "OFF" });
      for (int i = 0; i < NQUICK; ++i) v.push_back({ QL[i], dest_label(g_ui.quick[i].c_str()) });
      break;
    }
    case SET_AUDIO: {
      snprintf(b, sizeof b, "%s kHz%s", g_ui.rate == 32000 ? "32" : "44.1",
               g_ui.rate != synth_rate() ? "  (after restart)" : g_ui.rate == 32000 ? "  (light)" : "");
      v.push_back({ "Sample rate", b });
      v.push_back({ "Oversampling", synth_get("oversampling") < 0.5f ? "1x (light)" : synth_get("oversampling") < 1.5f ? "2x (Vital default)" : "4x" });
      snprintf(b, sizeof b, "%d voices", (int)synth_get("polyphony"));
      v.push_back({ "Polyphony", b });
      param_text("volume", synth_get("volume"), b, sizeof b);
      v.push_back({ "Volume", b });
      v.push_back({ "Pitch bend range", std::to_string((int)synth_get("pitch_bend_range")) + " semitones" });
      v.push_back({ "Velocity", std::to_string((int)roundf(synth_get("velocity_track") * 100)) + " %" });
      break;
    }
    case SET_PAD:
      for (int bt = 0; bt < B_COUNT; ++bt) {
        if (bt == B_SELECT || bt == B_START) continue;
        v.push_back({ BNAME[bt], ACT_NAME[g_pad_map[g_ui.set_sel >= 100 ? 0 : 0][bt]] });
      }
      break;
    case SET_MIDI: {
      bool av = midi_switch_available(), busy = midi_switch_busy();
      v.push_back({ "USB MIDI to a computer", !av ? "not on this system" : busy ? "switching..." : midi_usb_on() ? "ON" : "OFF" });
      v.push_back({ "WiFi MIDI (Network MIDI)", !av ? "not on this system" : busy ? "switching..." : midi_wifi_on() ? "ON" : "OFF" });
      v.push_back({ "WiFi name + address", midi_net_name() });
      if (link_enabled()) {
        snprintf(b, sizeof b, "ON \xC2\xB7 %d %s \xC2\xB7 %.0f BPM", link_peers(), link_peers() == 1 ? "app" : "apps", synth_bpm());
        v.push_back({ "Ableton Link (WiFi tempo sync)", b });
      } else v.push_back({ "Ableton Link (WiFi tempo sync)", "OFF" });
      v.push_back({ "MIDI devices", midi_names() });
      v.push_back({ "Notes in", "all channels, sustain, mod, bend" });
      v.push_back({ "Sticks out", "CC 16 17 18 19 on channel 1 (L X, L Y, R X, R Y)" });
      v.push_back({ "USB: turn ON first, then plug the cable into the computer", "" });
      v.push_back({ "Mac WiFi: Audio MIDI Setup > MIDI Network > connect", "" });
      break;
    }
  }
}

static void set_page(void) {
  const SDL_Rect& B = g_lay.body;
  int u = g_lay.u;
  float x = B.x + u * 0.5f, y = B.y + g_lay.gap * 2, w = B.w - u;
  float lw = g_lay.wide ? w * 0.26f : w, rh = std::max(font_h(FT_BODY) * 1.7f, (float)u * 2.1f);
  /* page list: a column on wide screens, a strip on square ones */
  if (g_lay.wide) {
    for (int p = 0; p < NSETPAGES; ++p) {
      bool on = p == g_ui.set_page;
      panel(x, y + p * rh + 2, lw - u * 0.4f, rh - 4, on ? TH.panel2 : TH.panel, u * 0.35f);
      text(FT_BODY, x + u * 0.5f, y + p * rh + (rh - font_h(FT_BODY)) / 2, on ? TH.acc3 : TH.dim, SET_PAGE_NAME[p]);
    }
    x += lw; w -= lw;
  } else {
    float bw = w / NSETPAGES, h = font_h(FT_SMALL) * 1.6f;
    for (int p = 0; p < NSETPAGES; ++p) {
      bool on = p == g_ui.set_page;
      panel(x + p * bw + 2, y, bw - 4, h, on ? TH.panel2 : TH.panel, h / 2);
      text_fit(FT_SMALL, x + p * bw + bw / 2, y + (h - font_h(FT_SMALL)) / 2, on ? TH.acc3 : TH.dim, SET_PAGE_NAME[p], bw - 8, 1);
    }
    y += h + g_lay.gap * 3;
  }
  std::vector<SetItem> v;
  set_items(v);
  if (g_ui.set_page == SET_PAD) {
    text(FT_SMALL, x + u * 0.4f, y, TH.dim, "Layer: plain  (hold SELECT / START for the other two)  -  A: change");
    y += font_h(FT_SMALL) * 1.4f;
    rh = std::max(font_h(FT_SMALL) * 1.5f, (float)u * 1.6f);
  }
  int vis = std::max(1, (int)((B.y + B.h - y) / rh));
  int sel = g_ui.set_sel, first = std::max(0, std::min(sel - vis / 2, (int)v.size() - vis));
  int fs = g_ui.set_page == SET_PAD ? FT_SMALL : FT_BODY;
  for (int i = first; i < (int)v.size() && i < first + vis; ++i) {
    float ry = y + (i - first) * rh;
    bool s = i == sel;
    panel(x, ry + 2, w, rh - 4, s ? TH.panel2 : TH.panel, u * 0.35f);
    SDL_Color lc = s ? TH.acc3 : TH.text;
    if (g_ui.set_page == SET_PRESETS && i >= PRESET_ROW0 && preset_is_current(i - PRESET_ROW0) && !s) lc = TH.acc;
    if (g_ui.set_page == SET_PRESETS && i < PRESET_ROW0 && !s) lc = TH.acc2;
    text_fit(fs, x + u * 0.5f, ry + (rh - font_h(fs)) / 2, lc, v[i].label, w * 0.55f, 0);
    text_fit(fs, x + w - u * 0.5f, ry + (rh - font_h(fs)) / 2, TH.acc, v[i].value.c_str(), w * 0.42f, 2);
  }
  g_set_n = (int)v.size();
  /* credits on the general page */
  if (g_ui.set_page == SET_GENERAL)
    text_fit(FT_SMALL, x + w / 2, B.y + B.h - font_h(FT_SMALL) * 1.3f, TH.dim,
             "wave4all " W4_VERSION " \xC2\xB7 sound engine: Vital by Matt Tytel (GPL-3) \xC2\xB7 " W4_CREDITS, w, 1);
}

/* ---- PLAY screens ------------------------------------------------------------------------------------ */
static void quick_ctls(Ctl* c) {
  for (int i = 0; i < NQUICK; ++i) { c[i].param = g_ui.quick[i].c_str(); c[i].label = dest_label(c[i].param); }
}

/* pads drawn in place of the knobs; holding SELECT shows the knobs again to pick and turn them */
static bool draw_pads(void) { return pads_shown() && !(g_pad.down[B_SELECT] && g_ui.play_style != PLAY_PADS); }

static void play_deck(void) {   /* B1: wavetable, 8 big knobs, both sticks */
  const SDL_Rect& B = g_lay.body;
  int u = g_lay.u;
  float x = B.x + u * 0.5f, y = B.y + g_lay.gap * 2, w = B.w - u, h = B.h - g_lay.gap * 3;
  Ctl c[NQUICK];
  quick_ctls(c);
  bool side = g_lay.W >= g_lay.H * 3 / 2;
  if (side) {   /* wide: wave + sticks left, knobs right */
    float lw = w * 0.4f;
    wave_view(x, y, lw, h * 0.45f, 0, synth_get("osc_1_wave_frame"));
    float py = y + h * 0.45f + g_lay.gap * 2, ph = h - h * 0.45f - g_lay.gap * 2;
    xypad(x, py, lw / 2 - g_lay.gap, ph, STICK_LX, "L STICK");
    xypad(x + lw / 2 + g_lay.gap, py, lw / 2 - g_lay.gap, ph, STICK_RX, "R STICK");
    if (draw_pads()) pads_draw(x + lw + u * 0.5f, y, w - lw - u * 0.5f, h);
    else control_grid(x + lw + u * 0.5f, y, w - lw - u * 0.5f, h, c, NQUICK, g_ui.play_sel, 4);
    return;
  }
  float wh = h * 0.27f, kh = h * 0.43f, ph = h - wh - kh - g_lay.gap * 4;
  wave_view(x, y, w, wh, 0, synth_get("osc_1_wave_frame"));
  if (draw_pads()) pads_draw(x, y + wh + g_lay.gap * 2, w, kh);
  else control_grid(x, y + wh + g_lay.gap * 2, w, kh, c, NQUICK, g_ui.play_sel, 4);
  float py = y + wh + kh + g_lay.gap * 4;
  xypad(x, py, w / 2 - g_lay.gap, ph, STICK_LX, "L STICK");
  xypad(x + w / 2 + g_lay.gap, py, w / 2 - g_lay.gap, ph, STICK_RX, "R STICK");
}

static void play_xy(void) {     /* B2: two big XY pads, slim sliders */
  const SDL_Rect& B = g_lay.body;
  int u = g_lay.u;
  float x = B.x + u * 0.5f, y = B.y + g_lay.gap * 2, w = B.w - u, h = B.h - g_lay.gap * 3;
  float sh = std::max(h * (draw_pads() ? 0.42f : 0.30f), (float)u * 7), ph = h - sh - g_lay.gap * 2;
  float pw = std::min(w / 2 - g_lay.gap, ph * 1.3f);
  float px = x + (w - 2 * pw - 2 * g_lay.gap) / 2;
  xypad(px, y, pw, ph, STICK_LX, "L STICK");
  xypad(px + pw + 2 * g_lay.gap, y, pw, ph, STICK_RX, "R STICK");
  Ctl c[NQUICK];
  quick_ctls(c);
  float sy = y + ph + g_lay.gap * 2, cw = w / NQUICK;
  if (draw_pads()) { pads_draw(x, sy, w, sh); return; }
  for (int i = 0; i < NQUICK; ++i) vslider(x + i * cw, sy, cw, sh, c[i].param, c[i].label, i == g_ui.play_sel);
  g_cols = NQUICK; g_count = NQUICK;
}

static void play_split(void) {  /* B3: play on the left, quick-edit list of the current EDIT unit right */
  const SDL_Rect& B = g_lay.body;
  int u = g_lay.u;
  float x = B.x + u * 0.5f, y = B.y + g_lay.gap * 2, w = B.w - u, h = B.h - g_lay.gap * 3;
  float lw = w * 0.5f - g_lay.gap;
  float wh = h * 0.28f;
  wave_view(x, y, lw, wh, 0, synth_get("osc_1_wave_frame"));
  Ctl c[NQUICK];
  quick_ctls(c);
  float kh = h * 0.36f;
  /* the 4 first quick knobs, 2 x 2 (or the pads) */
  if (draw_pads()) pads_draw(x, y + wh + g_lay.gap * 2, lw, kh);
  else for (int i = 0; i < 4; ++i)
    knob(x + (i % 2) * lw / 2, y + wh + g_lay.gap * 2 + (i / 2) * kh / 2, lw / 2, kh / 2, c[i].param, c[i].label,
         false, mod_on(c[i].param));
  float py = y + wh + kh + g_lay.gap * 4, ph = h - wh - kh - g_lay.gap * 4;
  xypad(x, py, lw / 2 - g_lay.gap, ph, STICK_LX, "L STICK");
  xypad(x + lw / 2 + g_lay.gap, py, lw / 2 - g_lay.gap, ph, STICK_RX, "R STICK");
  /* right: list of the current EDIT unit */
  float rx = x + lw + 2 * g_lay.gap, rw = w - lw - 2 * g_lay.gap;
  int t = g_ui.tab == TAB_MOD || g_ui.tab == TAB_SET ? TAB_FILTER : g_ui.tab;
  panel(rx, y, rw, h, TH.panel, u * 0.5f);
  char hdr[48];
  snprintf(hdr, sizeof hdr, "%s  \xC2\xB7  %s", TAB_NAME[t], page_unit_name(t, g_ui.unit[t]));
  text(FT_BODY, rx + u * 0.5f, y + u * 0.4f, TH.acc3, hdr);
  Ctl pc[32];
  int n = page_controls(t, g_ui.unit[t], pc, 32);
  float ly = y + u * 0.4f + font_h(FT_BODY) * 1.5f, lh = std::max((float)u * 2.2f, (h - (ly - y)) / std::max(1, n));
  int vis = (int)((y + h - ly) / lh);
  int sel = g_ui.play_sel;
  int first = std::max(0, std::min(sel - vis / 2, n - vis));
  for (int i = first; i < n && i < first + vis; ++i) {
    float yy = ly + (i - first) * lh;
    if (is_pseudo(pc[i].param)) {
      if (i == sel) panel(rx + u * 0.3f, yy, rw - u * 0.6f, lh - 2, TH.panel2, u * 0.3f);
      text(FT_SMALL, rx + u * 0.7f, yy + (lh - font_h(FT_SMALL)) / 2 - u * 0.15f, i == sel ? TH.acc3 : TH.text, pc[i].label);
      text_r(FT_SMALL, rx + rw - u * 0.7f, yy + (lh - font_h(FT_SMALL)) / 2 - u * 0.15f, TH.acc, pseudo_text(pc[i].param));
    } else hbar(rx + u * 0.3f, yy, rw - u * 0.6f, lh - 2, pc[i].param, pc[i].label, i == sel);
  }
  g_cols = 1; g_count = n;
}

static void play_pads(void) {   /* PADS: big note pads on top, both sticks below */
  const SDL_Rect& B = g_lay.body;
  float x = B.x + g_lay.u * 0.5f, y = B.y + g_lay.gap * 2, w = B.w - g_lay.u, h = B.h - g_lay.gap * 3;
  float ph = h * 0.58f, sh = h - ph - g_lay.gap * 2;
  pads_draw(x, y, w, ph);
  float sy = y + ph + g_lay.gap * 2;
  xypad(x, sy, w / 2 - g_lay.gap, sh, STICK_LX, "L STICK");
  xypad(x + w / 2 + g_lay.gap, sy, w / 2 - g_lay.gap, sh, STICK_RX, "R STICK");
  g_count = 0;
}

/* ---- whole frame ------------------------------------------------------------------------------------- */
void ui_draw(void) {
  background();
  if (g_ui.mode == MODE_PLAY) {
    if (g_ui.play_style == PLAY_PADS) play_pads();
    else if (g_ui.play_style == PLAY_XY) play_xy();
    else if (g_ui.play_style == PLAY_SPLIT) play_split();
    else play_deck();
  } else if (g_ui.tab == TAB_MOD) mod_page();
  else if (g_ui.tab == TAB_SET) set_page();
  else edit_page();
  top_bar();
  hint_bar();
  kb_draw();
  if (g_ui.toast[0] && now_seconds() - g_ui.toast_t < 2.0) {
    int u = g_lay.u;
    float tw = text_w(FT_BODY, g_ui.toast) + u * 2, th = font_h(FT_BODY) * 2;
    float tx = (g_lay.W - tw) / 2, ty = g_lay.H - g_lay.hint_h - th - u;
    panel(tx, ty, tw, th, TH.panel2, th / 2);
    frame(tx, ty, tw, th, TH.acc3, 1);
    text_c(FT_BODY, g_lay.W / 2.0f, ty + (th - font_h(FT_BODY)) / 2, TH.text, g_ui.toast);
  }
}

void ui_toast(const char* fmt, ...) {
  va_list ap; va_start(ap, fmt); vsnprintf(g_ui.toast, sizeof g_ui.toast, fmt, ap); va_end(ap);
  g_ui.toast_t = now_seconds();
  g_ui.dirty = true;
}

/* ---- actions (definitions; do_action is further down) ------------------------------------------------------------------------------------------ */
static const char* current_param(void) {
  static Ctl c[32];
  if (g_ui.mode == MODE_PLAY) {
    if (g_ui.play_style == PLAY_SPLIT) {
      int t = g_ui.tab == TAB_MOD || g_ui.tab == TAB_SET ? TAB_FILTER : g_ui.tab;
      int n = page_controls(t, g_ui.unit[t], c, 32);
      return g_ui.play_sel < n ? c[g_ui.play_sel].param : nullptr;
    }
    return g_ui.quick[g_ui.play_sel].c_str();
  }
  int n = page_controls(g_ui.tab, g_ui.unit[g_ui.tab], c, 32);
  return g_ui.sel[g_ui.tab] < n ? c[g_ui.sel[g_ui.tab]].param : nullptr;
}

static void step_param(const char* p, float dir, bool big) {
  if (!p) return;
  if (is_pseudo(p)) { pseudo_step(p, (int)dir); return; }
  float lo, hi, def;
  param_range(p, &lo, &hi, &def);
  float step = param_indexed(p) ? (big ? std::max(1.0f, (hi - lo) / 4) : 1.0f) : (hi - lo) / (big ? 10.0f : 100.0f);
  synth_set(p, synth_get(p) + dir * step);
}

static void move_sel(int* sel, int d, int count) {
  if (count <= 0) return;
  *sel = std::max(0, std::min(count - 1, *sel + d));
  g_ui.dirty = true;
}

static void mod_change(int dir, bool big) {
  int sel = g_ui.sel[TAB_MOD], n = mod_count();
  if (sel >= n) return;
  build_dests();
  ModRow r;
  mod_row(sel, &r);
  /* simplest: rebuild the row with the change */
  std::string src = r.source, dst = r.dest;
  float amt = r.amount;
  if (g_mod_col == 0) {
    int ns = mod_num_sources(), k = 0;
    for (int i = 0; i < ns; ++i) if (src == mod_source_key(i)) k = i;
    src = mod_source_key(((k + dir) % ns + ns) % ns);
  } else if (g_mod_col == 1) {
    int nd = (int)g_dests.size(), k = 0;
    for (int i = 0; i < nd; ++i) if (dst == g_dests[i]) k = i;
    dst = g_dests[((k + dir * (big ? 8 : 1)) % nd + nd) % nd];
  } else if (g_mod_col == 2) {
    amt = std::max(-1.0f, std::min(1.0f, amt + dir * (big ? 0.1f : 0.01f)));
  }
  int sl = mod_slot_of_row(sel);
  if (g_mod_col == 2) { mod_amount(sl, amt); return; }
  if (g_mod_col == 3) {
    std::string k = "modulation_" + std::to_string(sl + 1) + "_bipolar";
    synth_set(k.c_str(), r.bipolar ? 0.0f : 1.0f);
    return;
  }
  mod_remove(sl);
  mod_connect(src.c_str(), dst.c_str(), amt);
}

static const char* current_param(void);
static void step_param(const char* p, float dir, bool big);
static void move_sel(int* sel, int d, int count);

/* the cursor is on knobs (PLAY, or an EDIT page with controls) */
static bool on_knobs(void) { return g_ui.mode == MODE_PLAY || g_ui.tab <= TAB_FX; }

/* Kim (Dec 8, R36 test): d-pad picks the knob, the right stick turns it. In EDIT on the knob pages,
 * and in PLAY while SELECT is held (that's when the knobs show). The left stick keeps modulating. */
bool stick_turns_knob(int axis) {
  if (g_ui.value_keys != VK_STICK || axis < STICK_RX) return false;
  if (g_ui.mode == MODE_EDIT) return g_ui.tab <= TAB_FX;
  return g_pad.down[B_SELECT];
}

/* right stick as a knob. Speed = push^3: a full push sweeps the whole range in 1 s (fast), a light push
 * moves very slowly (precise): 30 % push = about 40 s for the whole range. */
void ui_tick(double dt) {
  if (!stick_turns_knob(STICK_RX)) return;
  float v = g_pad.stick[STICK_RX];
  if (v == 0.0f) v = -g_pad.stick[STICK_RY];
  if (v == 0.0f) return;
  const char* p = current_param();
  if (!p) return;
  static double acc = 0;
  if (is_pseudo(p) || param_indexed(p)) {     /* lists: one step per 0.25 s */
    acc += dt * fabsf(v) * 4;
    if (acc >= 1) { acc = 0; step_param(p, v > 0 ? 1.0f : -1.0f, false); }
    return;
  }
  float lo, hi, def;
  param_range(p, &lo, &hi, &def);
  synth_set(p, synth_get(p) + v * v * v * (float)dt * (hi - lo));
}

void do_action(int a) {
  if (kb_open()) { kb_action(a); return; }
  int& tab = g_ui.tab;
  bool play = g_ui.mode == MODE_PLAY;
  bool presets_page = !play && tab == TAB_SET && g_ui.set_page == SET_PRESETS;
  if (presets_page && (a == ACT_VAL_UP || a == ACT_VAL_DOWN || a == ACT_BIG_UP || a == ACT_BIG_DOWN)) {
    /* Y / X: load the next / previous preset and follow it with the cursor (browse while playing) */
    int d = a == ACT_VAL_UP || a == ACT_BIG_UP ? 1 : -1;
    if (g_ui.set_sel == 2) { presets_style_step(d); return; }     /* this sound's category */
    if (g_ui.set_sel == 3) { presets_filter_step(d); return; }    /* which category is shown */
    int n = preset_count();
    if (!n) return;
    int r0 = PRESET_ROW0;
    int i = g_ui.set_sel >= r0 ? g_ui.set_sel - r0 : preset_current_index();
    int st = a == ACT_BIG_UP || a == ACT_BIG_DOWN ? 5 : 1;
    i = i < 0 ? 0 : ((i + d * st) % n + n) % n;
    if (g_ui.set_sel < r0 || i != g_ui.set_sel - r0 || !preset_is_current(i)) preset_load(i);
    g_ui.set_sel = i + r0;
    return;
  }
  if (presets_page && (a == ACT_UNIT_PREV || a == ACT_UNIT_NEXT)) {   /* L2 / R2: category shown */
    presets_filter_step(a == ACT_UNIT_NEXT ? 1 : -1);
    g_ui.set_sel = preset_current_index() >= 0 ? preset_current_index() + PRESET_ROW0 : 3;
    return;
  }
  if (presets_page && a == ACT_OK) { presets_ok(g_ui.set_sel); g_ui.set_sel = std::min(g_ui.set_sel, preset_count() + PRESET_ROW0 - 1); return; }
  if (presets_page && a == ACT_DEFAULT) { presets_delete(g_ui.set_sel); g_ui.set_sel = std::min(g_ui.set_sel, preset_count() + PRESET_ROW0 - 1); return; }
  if (g_ui.value_keys == VK_DPAD && on_knobs()) {   /* d-pad: up/down walk the knobs, left/right turn */
    if (a == ACT_LEFT) a = ACT_VAL_DOWN;
    else if (a == ACT_RIGHT) a = ACT_VAL_UP;
    else if (a == ACT_UP || a == ACT_DOWN) {
      int* sel = play ? &g_ui.play_sel : &g_ui.sel[tab];
      move_sel(sel, a == ACT_UP ? -1 : 1, g_count);
      return;
    }
  }
  int* sel = play ? &g_ui.play_sel : tab == TAB_SET ? &g_ui.set_sel : &g_ui.sel[tab];
  int count = tab == TAB_SET && !play ? g_set_n : g_count;
  int cols = tab == TAB_MOD && !play ? 1 : tab == TAB_SET && !play ? 1 : g_cols;
  switch (a) {
    case ACT_UP:
      if (!play && tab == TAB_SET && *sel == 0) break;
      move_sel(sel, -cols, count); break;
    case ACT_DOWN: move_sel(sel, cols, count); break;
    case ACT_LEFT:
      if (!play && tab == TAB_MOD) { g_mod_col = std::max(0, g_mod_col - 1); g_ui.dirty = true; }
      else if (!play && tab == TAB_SET) { g_ui.set_page = (g_ui.set_page + NSETPAGES - 1) % NSETPAGES; g_ui.set_sel = 0; if (g_ui.set_page == SET_PRESETS) presets_scan(); g_ui.dirty = true; }
      else if (cols > 1) move_sel(sel, -1, count);
      break;
    case ACT_RIGHT:
      if (!play && tab == TAB_MOD) { g_mod_col = std::min(3, g_mod_col + 1); g_ui.dirty = true; }
      else if (!play && tab == TAB_SET) { g_ui.set_page = (g_ui.set_page + 1) % NSETPAGES; g_ui.set_sel = 0; if (g_ui.set_page == SET_PRESETS) presets_scan(); g_ui.dirty = true; }
      else if (cols > 1) move_sel(sel, 1, count);
      break;
    case ACT_VAL_UP: case ACT_VAL_DOWN: case ACT_BIG_UP: case ACT_BIG_DOWN: {
      float d = a == ACT_VAL_UP || a == ACT_BIG_UP ? 1.0f : -1.0f;
      bool big = a == ACT_BIG_UP || a == ACT_BIG_DOWN;
      if (!play && tab == TAB_MOD) mod_change((int)d, big);
      else if (!play && tab == TAB_SET) {
        int k = g_ui.set_sel, di = (int)d;
        auto cyc = [&](int& x, int n) { x = ((x + di) % n + n) % n; };
        if (g_ui.set_page == SET_GENERAL && k == 0) cyc(g_ui.play_style, NPLAYSTYLES);
        else if (g_ui.set_page == SET_GENERAL && k == 1) { cyc(g_ui.theme, NTHEMES); theme_set(g_ui.theme); }
        else if (g_ui.set_page == SET_GENERAL && k == 2) g_ui.big_knobs = !g_ui.big_knobs;
        else if (g_ui.set_page == SET_GENERAL && k == 3) cyc(g_ui.value_keys, NVALKEYS);
        else if (g_ui.set_page == SET_GENERAL && k == 4) { cyc(g_ui.note_mode, NNOTEMODES); pads_all_off(); }
        else if (g_ui.set_page == SET_GENERAL && k == 5) { cyc(g_ui.pad_share, NPADSHARE); pads_all_off(); }
        else if (g_ui.set_page == SET_GENERAL && k == 6) { if (big) cyc(g_ui.scale, NSCALES); else cyc(g_ui.key, 12); }
        else if (g_ui.set_page == SET_GENERAL && k == 7) {
          g_ui.bpm = std::max(40.0f, std::min(240.0f, roundf(synth_bpm()) + di * (big ? 10 : 1)));
          synth_set_bpm(g_ui.bpm);
          link_set_tempo(g_ui.bpm);   /* with Link on, everyone in the session follows */
        }
        else if (g_ui.set_page == SET_GENERAL && k == 8) { g_ui.hints = !g_ui.hints; layout_compute(g_lay.W, g_lay.H); }
        else if (g_ui.set_page == SET_MIDI && k == 3) {
          g_ui.link = !g_ui.link;
          link_enable(g_ui.link);
          ui_toast(g_ui.link ? "Ableton Link ON: turn on LINK in Ableton (same WiFi)" : "Ableton Link OFF");
        }
        else if (g_ui.set_page == SET_MIDI && k <= 1 && midi_switch_available() && !midi_switch_busy()) {
          bool now = k == 0 ? midi_usb_on() : midi_wifi_on();
          midi_switch(k, !now);
          ui_toast(k == 0 ? (now ? "USB MIDI OFF: unplug the computer first" : "USB MIDI ON: wait, then plug the cable in")
                          : (now ? "WiFi MIDI OFF..." : "WiFi MIDI ON..."));
        }
        else if (g_ui.set_page == SET_AUDIO && k == 0) g_ui.rate = g_ui.rate == 32000 ? 44100 : 32000;
        else if (g_ui.set_page == SET_AUDIO && g_ui.set_sel == 1) step_param("oversampling", d, false);
        else if (g_ui.set_page == SET_AUDIO && g_ui.set_sel == 2) step_param("polyphony", d, big);
        else if (g_ui.set_page == SET_AUDIO && g_ui.set_sel == 3) step_param("volume", d, big);
        else if (g_ui.set_page == SET_AUDIO && g_ui.set_sel == 4) step_param("pitch_bend_range", d, false);
        else if (g_ui.set_page == SET_AUDIO && g_ui.set_sel == 5) step_param("velocity_track", d, big);
        settings_save();
        g_ui.dirty = true;
      } else step_param(current_param(), d, big);
      break;
    }
    case ACT_OK:
      if (!play && tab == TAB_SET) { do_action(ACT_VAL_UP); break; }
      if (!play && tab == TAB_MOD && g_ui.sel[TAB_MOD] == mod_count()) {
        if (mod_connect("lfo_1", "filter_1_cutoff", 0.0f) < 0) ui_toast("No free modulation slot");
        else g_mod_col = 1;
      } else if (play && g_ui.play_style != PLAY_SPLIT) {      /* jump to this knob's page in EDIT */
        const char* p = current_param();
        for (int t = TAB_OSC; t <= TAB_FX && p; ++t)
          for (int u = 0; u < page_units(t); ++u) {
            Ctl c[32];
            int n = page_controls(t, u, c, 32);
            for (int i = 0; i < n; ++i)
              if (!strcmp(c[i].param, p)) { g_ui.mode = MODE_EDIT; g_ui.tab = t; g_ui.unit[t] = u; g_ui.sel[t] = i; g_ui.dirty = true; return; }
          }
      } else if (!play && current_param() && param_indexed(current_param())) {
        const char* p = current_param();
        float lo, hi, def; param_range(p, &lo, &hi, &def);
        float v = synth_get(p) + 1; if (v > hi) v = lo;
        synth_set(p, v);
      }
      break;
    case ACT_BACK: if (!play) { g_ui.mode = MODE_PLAY; g_ui.dirty = true; } break;
    case ACT_TAB_PREV: case ACT_TAB_NEXT:
      if (!play) { tab = (tab + (a == ACT_TAB_NEXT ? 1 : NTABS - 1)) % NTABS; g_ui.dirty = true; }
      else { g_ui.play_style = (g_ui.play_style + (a == ACT_TAB_NEXT ? 1 : NPLAYSTYLES - 1)) % NPLAYSTYLES; g_ui.dirty = true; }
      break;
    case ACT_UNIT_PREV: case ACT_UNIT_NEXT: {
      int n = page_units(tab);
      if (n > 1) {
        g_ui.unit[tab] = (g_ui.unit[tab] + (a == ACT_UNIT_NEXT ? 1 : n - 1)) % n;
        Ctl c[32];
        int k = page_controls(tab, g_ui.unit[tab], c, 32);
        g_ui.sel[tab] = std::min(g_ui.sel[tab], k - 1);
        g_ui.dirty = true;
      }
      break;
    }
    case ACT_MODE: g_ui.mode = play ? MODE_EDIT : MODE_PLAY; g_ui.dirty = true; break;
    case ACT_DEFAULT:
      if (!play && tab == TAB_MOD) {
        if (g_ui.sel[TAB_MOD] < mod_count()) mod_remove(mod_slot_of_row(g_ui.sel[TAB_MOD]));
      } else if (const char* p = current_param()) {
        if (!is_pseudo(p)) { float lo, hi, def; param_range(p, &lo, &hi, &def); synth_set(p, def); }
      }
      break;
    case ACT_MOD_ASSIGN:
      if (const char* p = current_param()) {
        if (is_pseudo(p) || !mod_dest_ok(p)) { ui_toast("This control can't be modulated"); break; }
        int s = mod_connect("lfo_1", p, 0.25f);
        if (s < 0) ui_toast("No free modulation slot");
        else { g_ui.mode = MODE_EDIT; tab = TAB_MOD; g_ui.sel[TAB_MOD] = mod_count() - 1; g_mod_col = 0; ui_toast("LFO 1 -> %s: pick the source", dest_label(p)); }
      }
      break;
    case ACT_TO_PLAY:
      if (const char* p = current_param()) {
        if (is_pseudo(p)) break;
        g_ui.quick[g_ui.play_sel] = p;
        ui_toast("PLAY knob %d = %s", g_ui.play_sel + 1, dest_label(p));
      }
      break;
    case ACT_SETTINGS: g_ui.mode = MODE_EDIT; tab = TAB_SET; g_ui.dirty = true; break;
    case ACT_PANIC: pads_all_off(); ui_toast("All notes off"); break;
    case ACT_OCT_UP: g_ui.octave = std::min(4, g_ui.octave + 1); ui_toast("Octave %+d", g_ui.octave); break;
    case ACT_OCT_DOWN: g_ui.octave = std::max(-4, g_ui.octave - 1); ui_toast("Octave %+d", g_ui.octave); break;
    case ACT_HOLD: g_ui.hold = !g_ui.hold; ui_toast(g_ui.hold ? "Hold ON" : "Hold OFF"); if (!g_ui.hold) pads_all_off(); break;
    case ACT_PRESETS:
      if (presets_page) { g_ui.mode = MODE_PLAY; g_ui.dirty = true; break; }   /* tap START again: back to playing */
      presets_scan();
      g_ui.mode = MODE_EDIT; tab = TAB_SET; g_ui.set_page = SET_PRESETS;
      g_ui.set_sel = preset_current_index() >= 0 ? preset_current_index() + PRESET_ROW0 : PRESET_ROW0;
      g_ui.dirty = true;
      break;
    case ACT_PRESET_PREV: case ACT_PRESET_NEXT:
      preset_step(a == ACT_PRESET_NEXT ? 1 : -1);
      if (presets_page && preset_current_index() >= 0) g_ui.set_sel = preset_current_index() + PRESET_ROW0;
      break;
    case ACT_SAVE: presets_save_key(); break;
    case ACT_MIDI_LEARN: ui_toast("MIDI learn comes with MIDI input"); break;
    case ACT_KEY_UP: case ACT_KEY_DOWN:
      g_ui.key = (g_ui.key + (a == ACT_KEY_UP ? 1 : 11)) % 12; ui_toast("%s", key_text()); settings_save(); break;
    case ACT_SCALE_NEXT: g_ui.scale = (g_ui.scale + 1) % NSCALES; ui_toast("%s", key_text()); settings_save(); break;
    case ACT_NOTE_MODE:
      g_ui.note_mode = (g_ui.note_mode + 1) % NNOTEMODES; pads_all_off();
      ui_toast("Pads: %s", NOTEMODE_NAME[g_ui.note_mode]); settings_save(); break;
    default: break;
  }
}
