/* wave4all: the synth -- Vital's SoundEngine behind a lock-free queue.
 * Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
 *
 * The UI thread never touches the engine while it plays: parameter changes, notes, stick
 * moves and modulation (dis)connections go through a single-producer / single-consumer ring
 * that the audio thread empties at the start of each callback (no locks, no allocation). */
#include "app.h"
#include "wavetables.h"

#include "sound_engine.h"
#include "synth_constants.h"
#include "synth_parameters.h"
#include "synth_types.h"
#include "modulation_connection_processor.h"
#include "line_generator.h"
#include "wavetable.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <map>
#include <vector>

/* ---- event queue -------------------------------------------------------------------------- */
enum { EV_VALUE, EV_NOTE_ON, EV_NOTE_OFF, EV_PANIC, EV_MOD, EV_ARP };
struct Event {
  int type;
  vital::Value* value;
  float f;
  int a;
  int notes[4];
  vital::modulation_change mod;
};
static const int QN = 4096;
static Event g_q[QN];
static std::atomic<int> g_qhead(0), g_qtail(0);

static void push(const Event& e) {
  int h = g_qhead.load(std::memory_order_relaxed), n = (h + 1) % QN;
  if (n == g_qtail.load(std::memory_order_acquire)) return;   /* full: drop (never happens in use) */
  g_q[h] = e;
  g_qhead.store(n, std::memory_order_release);
}

/* ---- state -------------------------------------------------------------------------------- */
static vital::SoundEngine* E;
static vital::control_map C;
static std::map<std::string, float> g_val;         /* UI copy of every parameter */
static int g_rate = 44100;
static int g_table[vital::kNumOscillators];
static std::atomic<float> g_cpu(0), g_peak[2], g_gr(1);

/* master limiter (Kim, Dec 8: big chords got too loud and crackled). Stereo-linked, instant attack,
 * 150 ms release, ceiling -1 dBFS: stacked notes get turned down instead of clipping. */
static float g_lim = 1.0f, g_lim_rel = 0.0f;
static const float LIM_CEIL = 0.891f;
static std::atomic<int> g_voices(0);

static void refresh_view(int osc);

/* tempo + beat clock (audio thread). Ableton Link drives it when on, else the Tempo setting.
 * The arp lives here so every 1/16 lands on the exact sample (and on Link's grid). */
static std::atomic<float> g_bpm_ui(120.0f);
static std::atomic<float> g_bpm_now(120.0f);
static float g_engine_bpm = 120.0f;
static double g_beat_free = 0.0;
static int g_arp_n = 0, g_arp_notes[4], g_arp_step = 0, g_arp_on = -1;
static long long g_arp_idx = 0;
static double g_arp_off_beat = 0.0;
static double g_beat_cur = 0.0;
/* silence gate (optimisation round, Dec 9): no voices + output under -100 dB for 1 s = the engine
 * sleeps (zeros out) until something arrives in the queue. Reverb / delay tails ring out first. */
static long g_silent_samples = 0;

/* preset loading stops the audio thread for a moment (as Vital does), so the UI may touch the engine */
static std::atomic<bool> g_pause(false), g_in_render(false);

/* modulation slots, UI side (Vital's bank holds the processors) */
static std::string g_mod_src[vital::kMaxModulationConnections], g_mod_dst[vital::kMaxModulationConnections];

const char* STICK_NAME[NSTICK] = { "STICK L X", "STICK L Y", "STICK R X", "STICK R Y" };

bool synth_init(int sample_rate) {
  g_rate = sample_rate;
  E = new vital::SoundEngine();
  C = E->getControls();
  for (auto& c : C) g_val[c.first] = c.second->value();
  for (int l = 0; l < vital::kNumLfos; ++l) synth_lfo_shape(l, LFO_TRI);   /* Vital init: triangle LFOs */
  for (int o = 0; o < vital::kNumOscillators; ++o) {
    g_table[o] = o == 0 ? W4_INIT_SAW : W4_BASIC_SHAPES;
    w4_load_table(E->getWavetable(o), g_table[o]);
    refresh_view(o);
  }
  /* wave4all init patch = Vital's init (osc 1 on) at 1x oversampling (lighter on the R36);
   * sticks rest in the middle: macros at 0.5, connected bipolar */
  auto init = [](const char* n, float v) { C[n]->set(v); g_val[n] = v; };
  init("osc_1_on", 1.0f);
  init("oversampling", 0.0f);
  for (int s = 0; s < NSTICK; ++s) init(("macro_control_" + std::to_string(s + 1)).c_str(), 0.5f);
  E->setSampleRate(sample_rate);
  E->setBpm(120.0f);
  E->updateAllModulationSwitches();
  E->checkOversampling();
  return true;
}

int synth_rate(void) { return g_rate; }

/* ---- audio thread ------------------------------------------------------------------------- */
static void apply_events(void) {
  int t = g_qtail.load(std::memory_order_relaxed);
  while (t != g_qhead.load(std::memory_order_acquire)) {
    Event& e = g_q[t];
    switch (e.type) {
      case EV_VALUE: e.value->set(e.f); break;
      case EV_NOTE_ON: E->noteOn(e.a, e.f, 0, 0); break;
      case EV_NOTE_OFF: E->noteOff(e.a, 0.5f, 0, 0); break;
      case EV_PANIC: E->allSoundsOff(); break;
      case EV_MOD:
        if (e.a) E->connectModulation(e.mod); else E->disconnectModulation(e.mod);
        break;
      case EV_ARP:
        if (g_arp_on >= 0) { E->noteOff(g_arp_on, 0.5f, 0, 0); g_arp_on = -1; }
        g_arp_n = e.a;
        memcpy(g_arp_notes, e.notes, sizeof g_arp_notes);
        g_arp_step = 0;
        g_arp_idx = (long long)floor(g_beat_cur * 4.0) - 1;   /* first note right now, then on the grid */
        break;
    }
    t = (t + 1) % QN;
  }
  g_qtail.store(t, std::memory_order_release);
}

void synth_render(float* out, int frames) {
  static bool ftz = false;
  if (!ftz) { FloatVectorOperations::disableDenormalisedNumberSupport(); ftz = true; }
  g_in_render.store(true);
  if (g_pause.load()) {            /* a preset is loading: silence for this block */
    memset(out, 0, sizeof(float) * 2 * frames);
    g_in_render.store(false);
    return;
  }
  auto t0 = std::chrono::steady_clock::now();
  /* where are we on the beat grid? Link (when on) gives the beat as this block reaches the speaker */
  double bpm = g_bpm_ui.load(std::memory_order_relaxed), beat;
  bool linked = link_audio_beat(2.0 * frames / g_rate, &beat, &bpm);
  if (!linked) beat = g_beat_free;
  bpm = std::max(20.0, std::min(999.0, bpm));
  g_beat_cur = beat;
  static const bool gate = !getenv("W4_NO_GATE");   /* W4_NO_GATE=1: engine always runs (tests) */
  if (gate && g_silent_samples > g_rate && g_arp_n == 0 &&
      g_qtail.load(std::memory_order_relaxed) == g_qhead.load(std::memory_order_acquire)) {
    memset(out, 0, sizeof(float) * 2 * frames);
    g_peak[0].store(0.0f, std::memory_order_relaxed); g_peak[1].store(0.0f, std::memory_order_relaxed);
    g_voices.store(0, std::memory_order_relaxed);
    g_cpu.store(g_cpu.load(std::memory_order_relaxed) * 0.95f, std::memory_order_relaxed);
    g_beat_free = beat + frames * bpm / 60.0 / g_rate;
    g_in_render.store(false);
    return;
  }
  if (g_qtail.load(std::memory_order_relaxed) != g_qhead.load(std::memory_order_acquire)) g_silent_samples = 0;
  apply_events();
  if ((float)bpm != g_engine_bpm) { g_engine_bpm = (float)bpm; E->setBpm(g_engine_bpm); }
  E->correctToTime(beat * 60.0 / bpm);   /* tempo-synced LFOs follow the beat clock (Link's bar when on) */
  g_bpm_now.store((float)bpm, std::memory_order_relaxed);
  E->checkOversampling();
  float pk[2] = { 0, 0 }, gr = 1.0f;
  if (g_lim_rel == 0.0f) g_lim_rel = 1.0f - expf(-1.0f / (0.15f * g_rate));
  const double beats_per_sample = bpm / 60.0 / g_rate;
  for (int done = 0; done < frames; ) {
    int n = std::min(frames - done, vital::kMaxBufferSize);
    if (g_arp_n > 0) {   /* arp: 1/16 notes, gate 1/32; split the block at the next event */
      double b = beat + done * beats_per_sample;
      long long idx = (long long)floor(b * 4.0 + 1e-9);
      if (idx > g_arp_idx) {
        if (g_arp_on >= 0) E->noteOff(g_arp_on, 0.5f, 0, 0);
        g_arp_on = g_arp_notes[g_arp_step++ % g_arp_n];
        E->noteOn(g_arp_on, 0.8f, 0, 0);
        g_arp_idx = idx;
        g_arp_off_beat = idx / 4.0 + 0.125;
      }
      if (g_arp_on >= 0 && b >= g_arp_off_beat) { E->noteOff(g_arp_on, 0.5f, 0, 0); g_arp_on = -1; }
      double next = (idx + 1) / 4.0;
      if (g_arp_on >= 0) next = std::min(next, g_arp_off_beat);
      int until = (int)ceil((next - b) / beats_per_sample);
      n = std::max(1, std::min(n, until));
    }
    E->process(n);
    const vital::mono_float* o = (const vital::mono_float*)E->output(0)->buffer;
    for (int i = 0; i < n; ++i) {
      float l = o[vital::poly_float::kSize * i], r = o[vital::poly_float::kSize * i + 1];
      if (!std::isfinite(l) || !std::isfinite(r)) l = r = 0.0f;
      float peak = std::max(fabsf(l), fabsf(r));
      g_lim += (1.0f - g_lim) * g_lim_rel;
      if (peak * g_lim > LIM_CEIL) g_lim = LIM_CEIL / peak;
      gr = std::min(gr, g_lim);
      float v[2] = { l * g_lim, r * g_lim };
      for (int c = 0; c < 2; ++c) {
        v[c] = v[c] > 1.0f ? 1.0f : v[c] < -1.0f ? -1.0f : v[c];   /* the device must never get > 0 dBFS */
        out[2 * (done + i) + c] = v[c];
        pk[c] = std::max(pk[c], fabsf(v[c]));
      }
    }
    done += n;
  }
  for (int c = 0; c < 2; ++c) {
    float p = g_peak[c].load(std::memory_order_relaxed) * 0.9f;
    g_peak[c].store(std::max(p, pk[c]), std::memory_order_relaxed);
  }
  g_gr.store(std::min(gr, g_gr.load(std::memory_order_relaxed) * 0.9f + 0.1f), std::memory_order_relaxed);
  int voices = E->getNumActiveVoices();
  g_voices.store(voices, std::memory_order_relaxed);
  if (voices == 0 && pk[0] < 1e-5f && pk[1] < 1e-5f) g_silent_samples += frames; else g_silent_samples = 0;
  double used = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  float load = (float)(100.0 * used * g_rate / frames);
  float old = g_cpu.load(std::memory_order_relaxed);
  g_cpu.store(load > old ? load : old * 0.95f + load * 0.05f, std::memory_order_relaxed);
  g_beat_free = beat + frames * beats_per_sample;
  g_in_render.store(false);
}

float synth_limit(void) { return g_gr.load(std::memory_order_relaxed); }
float synth_cpu(void) { return g_cpu.load(std::memory_order_relaxed); }
float synth_level(int ch) { return g_peak[ch & 1].load(std::memory_order_relaxed); }
int   synth_voices(void) { return g_voices.load(std::memory_order_relaxed); }

/* ---- UI side ------------------------------------------------------------------------------ */
float synth_get(const char* p) {
  auto it = g_val.find(p);
  return it == g_val.end() ? 0.0f : it->second;
}

void synth_set(const char* p, float v) {
  auto c = C.find(p);
  if (c == C.end()) return;
  float lo, hi, def;
  param_range(p, &lo, &hi, &def);
  v = std::max(lo, std::min(hi, v));
  if (param_indexed(p)) v = roundf(v);
  g_val[p] = v;
  if (strncmp(p, "macro_control_", 14)) g_ui.preset_changed = true;   /* sticks don't count as an edit */
  Event e = {}; e.type = EV_VALUE; e.value = c->second; e.f = v;
  push(e);
  g_ui.dirty = true;
}

void synth_note(int note, float vel, bool on) {
  if (note < 0 || note > 127) return;
  Event e = {}; e.type = on ? EV_NOTE_ON : EV_NOTE_OFF; e.a = note; e.f = vel;
  push(e);
}

void synth_stick(int s, float v) {
  if (s < 0 || s >= NSTICK) return;
  synth_set(("macro_control_" + std::to_string(s + 1)).c_str(), 0.5f + 0.5f * v);
}

void synth_panic(void) { Event e = {}; e.type = EV_PANIC; push(e); }

void synth_arp(const int* notes, int n) {   /* n = 0 stops it */
  Event e = {}; e.type = EV_ARP; e.a = std::max(0, std::min(4, n));
  for (int i = 0; i < e.a; ++i) e.notes[i] = notes[i];
  push(e);
}
void  synth_set_bpm(float bpm) { g_bpm_ui.store(bpm); }
float synth_bpm(void) { return g_bpm_now.load(std::memory_order_relaxed); }

void synth_load_table(int osc, int table) {
  if (osc < 0 || osc >= vital::kNumOscillators) return;
  g_table[osc] = table;
  w4_load_table(E->getWavetable(osc), table);   /* Vital waits for the audio block, then swaps */
  refresh_view(osc);
  g_ui.preset_changed = true;
  g_ui.dirty = true;
}
int synth_table(int osc) { return osc >= 0 && osc < vital::kNumOscillators ? g_table[osc] : 0; }

/* drawing copy of each oscillator's table (Vital lends its data to the audio thread only) */
static const int VIEW_PTS = 128;
static std::vector<float> g_view[vital::kNumOscillators];
static int g_view_frames[vital::kNumOscillators];
static void refresh_view(int osc) {
  g_view[osc].resize((size_t)vital::kNumOscillatorWaveFrames * VIEW_PTS);
  g_view_frames[osc] = w4_table_view(g_table[osc], g_view[osc].data(), VIEW_PTS, vital::kNumOscillatorWaveFrames);
}

int synth_frames(int osc) { return osc >= 0 && osc < vital::kNumOscillators ? g_view_frames[osc] : 0; }

int synth_wave(int osc, int frame, float* out, int n) {
  if (osc < 0 || osc >= vital::kNumOscillators || g_view_frames[osc] < 1) return 0;
  frame = std::max(0, std::min(frame, g_view_frames[osc] - 1));
  const float* w = &g_view[osc][(size_t)frame * VIEW_PTS];
  for (int i = 0; i < n; ++i) out[i] = w[(size_t)i * VIEW_PTS / n];
  return n;
}

/* ---- LFO shapes ---------------------------------------------------------------------------- */
const char* LFO_SHAPE_NAME[NLFOSHAPES + 1] = { "SINE", "TRIANGLE", "SAW UP", "SAW DOWN", "SQUARE", "CUSTOM" };
static int g_lfo_shape[vital::kNumLfos];

void synth_lfo_shape(int lfo, int shape) {
  if (lfo < 0 || lfo >= vital::kNumLfos) return;
  shape = (shape % NLFOSHAPES + NLFOSHAPES) % NLFOSHAPES;   /* from CUSTOM (= NLFOSHAPES), +1 goes to TRIANGLE */
  LineGenerator* g = E->getLfoSource(lfo);
  switch (shape) {     /* Vital re-renders the line in place, as its own editor does while playing */
    case LFO_SINE: g->initSin(); break;
    case LFO_TRI: g->initTriangle(); break;
    case LFO_SAW_UP: g->initSawUp(); break;
    case LFO_SAW_DOWN: g->initSawDown(); break;
    default: g->initSquare(); break;
  }
  g_lfo_shape[lfo] = shape;
  g_ui.preset_changed = true;
  g_ui.dirty = true;
}
int synth_lfo_get_shape(int lfo) { return lfo >= 0 && lfo < vital::kNumLfos ? g_lfo_shape[lfo] : 0; }
float synth_lfo_value(int lfo, float phase) {
  return lfo >= 0 && lfo < vital::kNumLfos ? E->getLfoSource(lfo)->valueAtPhase(phase) : 0.0f;
}
bool mod_dest_ok(const char* p) { return p[0] != '@' && E->getMonoModulationDestination(p) != nullptr; }

/* ---- modulation ----------------------------------------------------------------------------- */
static vital::modulation_change make_change(vital::ModulationConnection* c) {
  vital::modulation_change ch;
  ch.source = E->getModulationSource(c->source_name);
  ch.mono_destination = E->getMonoModulationDestination(c->destination_name);
  ch.mono_modulation_switch = E->getMonoModulationSwitch(c->destination_name);
  ch.destination_scale = vital::Parameters::getParameterRange(c->destination_name);
  ch.poly_modulation_switch = E->getPolyModulationSwitch(c->destination_name);
  ch.poly_destination = E->getPolyModulationDestination(c->destination_name);
  ch.modulation_processor = c->modulation_processor.get();
  int audio_rate = 0;
  vital::ModulationConnectionBank& bank = E->getModulationBank();
  for (int i = 0; i < vital::kMaxModulationConnections; ++i)
    if (bank.atIndex(i)->source_name == c->source_name && bank.atIndex(i)->destination_name != c->destination_name &&
        !bank.atIndex(i)->modulation_processor->isControlRate())
      audio_rate++;
  ch.num_audio_rate = audio_rate;
  ch.disconnecting = false;
  return ch;
}

int mod_count(void) {
  int n = 0;
  for (int i = 0; i < vital::kMaxModulationConnections; ++i) if (!g_mod_src[i].empty()) n++;
  return n;
}

/* i = n-th used slot */
bool mod_row(int i, ModRow* r) {
  for (int s = 0; s < vital::kMaxModulationConnections; ++s) {
    if (g_mod_src[s].empty()) continue;
    if (i-- == 0) {
      r->source = g_mod_src[s]; r->dest = g_mod_dst[s];
      std::string k = "modulation_" + std::to_string(s + 1);
      r->amount = synth_get((k + "_amount").c_str());
      r->bipolar = synth_get((k + "_bipolar").c_str()) > 0.5f;
      return true;
    }
  }
  return false;
}

int mod_slot_of_row(int i) {
  for (int s = 0; s < vital::kMaxModulationConnections; ++s)
    if (!g_mod_src[s].empty() && i-- == 0) return s;
  return -1;
}

int mod_connect(const char* source, const char* dest, float amount) {
  if (!E->getModulationSource(source) || !E->getMonoModulationDestination(dest)) return -1;
  vital::ModulationConnection* c = E->getModulationBank().createConnection(source, dest);
  if (!c) return -1;
  vital::modulation_change ch = make_change(c);
  if (ch.poly_destination && ch.poly_destination->router() == ch.modulation_processor) {
    c->source_name = ""; c->destination_name = "";
    return -1;
  }
  int slot = c->modulation_processor->index();
  g_mod_src[slot] = source; g_mod_dst[slot] = dest;
  Event e = {}; e.type = EV_MOD; e.a = 1; e.mod = ch;
  push(e);
  std::string k = "modulation_" + std::to_string(slot + 1);
  synth_set((k + "_bipolar").c_str(), vital::ModulationConnection::isModulationSourceDefaultBipolar(source) ||
                                         !strncmp(source, "macro_control_", 14) ? 1.0f : 0.0f);
  synth_set((k + "_amount").c_str(), amount);
  return slot;
}

void mod_amount(int slot, float amount) {
  synth_set(("modulation_" + std::to_string(slot + 1) + "_amount").c_str(), amount);
}

void mod_remove(int slot) {
  if (slot < 0 || slot >= vital::kMaxModulationConnections || g_mod_src[slot].empty()) return;
  vital::ModulationConnection* c = E->getModulationBank().atIndex(slot);
  vital::modulation_change ch = make_change(c);
  ch.disconnecting = true;
  c->source_name = ""; c->destination_name = "";
  g_mod_src[slot].clear(); g_mod_dst[slot].clear();
  Event e = {}; e.type = EV_MOD; e.a = 0; e.mod = ch;
  push(e);
  g_ui.preset_changed = true;
  g_ui.dirty = true;
}

struct Src { const char* key; const char* label; };
static const Src SOURCES[] = {
  { "macro_control_1", "STICK L X" }, { "macro_control_2", "STICK L Y" },
  { "macro_control_3", "STICK R X" }, { "macro_control_4", "STICK R Y" },
  { "env_1", "ENV 1" }, { "env_2", "ENV 2" }, { "env_3", "ENV 3" }, { "env_4", "ENV 4" },
  { "env_5", "ENV 5" }, { "env_6", "ENV 6" },
  { "lfo_1", "LFO 1" }, { "lfo_2", "LFO 2" }, { "lfo_3", "LFO 3" }, { "lfo_4", "LFO 4" },
  { "lfo_5", "LFO 5" }, { "lfo_6", "LFO 6" }, { "lfo_7", "LFO 7" }, { "lfo_8", "LFO 8" },
  { "random_1", "RANDOM 1" }, { "random_2", "RANDOM 2" }, { "random_3", "RANDOM 3" }, { "random_4", "RANDOM 4" },
  { "velocity", "VELOCITY" }, { "note", "NOTE" }, { "note_in_octave", "NOTE IN OCT" },
  { "aftertouch", "AFTERTOUCH" }, { "mod_wheel", "MOD WHEEL" }, { "pitch_wheel", "PITCH WHEEL" },
  { "slide", "SLIDE" }, { "lift", "LIFT" }, { "random", "VOICE RANDOM" }, { "stereo", "STEREO" },
};
static const int NSRC = sizeof SOURCES / sizeof SOURCES[0];
int mod_num_sources(void) { return NSRC; }
const char* mod_source_key(int i) { return i >= 0 && i < NSRC ? SOURCES[i].key : ""; }
const char* mod_source_label(int i) { return i >= 0 && i < NSRC ? SOURCES[i].label : ""; }
const char* mod_label_for(const std::string& s) {
  for (int i = 0; i < NSRC; ++i) if (s == SOURCES[i].key) return SOURCES[i].label;
  return s.c_str();
}

/* ---- parameter info --------------------------------------------------------------------------- */
bool param_exists(const char* n) { return vital::Parameters::isParameter(n); }

void param_range(const char* n, float* lo, float* hi, float* def) {
  if (!vital::Parameters::isParameter(n)) { *lo = 0; *hi = 1; *def = 0; return; }
  const vital::ValueDetails& d = vital::Parameters::getDetails(n);
  *lo = d.min; *hi = d.max; *def = d.default_value;
}

bool param_indexed(const char* n) {
  return vital::Parameters::isParameter(n) &&
         vital::Parameters::getDetails(n).value_scale == vital::ValueDetails::kIndexed;
}

const char* param_label(const char* n) {
  return vital::Parameters::isParameter(n) ? vital::Parameters::getDetails(n).display_name.c_str() : n;
}

float param_to_unit(const char* n, float v) {
  float lo, hi, def;
  param_range(n, &lo, &hi, &def);
  return hi > lo ? (v - lo) / (hi - lo) : 0.0f;
}

void param_text(const char* n, float v, char* buf, int len) {
  if (!vital::Parameters::isParameter(n)) { snprintf(buf, len, "%.2f", v); return; }
  const vital::ValueDetails& d = vital::Parameters::getDetails(n);
  if (d.string_lookup) {
    int i = (int)roundf(v - d.min);
    snprintf(buf, len, "%s", d.string_lookup[std::max(0, std::min(i, (int)(d.max - d.min)))].c_str());
    for (char* p = buf; *p; ++p) *p = (char)toupper((unsigned char)*p);
    return;
  }
  const std::string& u = d.display_units;
  if (u == " semitones") {                     /* cutoffs: show the frequency like Vital does */
    float hz = 440.0f * powf(2.0f, (v - 69.0f) / 12.0f);
    if (hz >= 1000.0f) snprintf(buf, len, "%.1f kHz", hz / 1000.0f);
    else snprintf(buf, len, "%.0f Hz", hz);
    return;
  }
  float x = v;
  switch (d.value_scale) {
    case vital::ValueDetails::kQuadratic: x = v * v; break;
    case vital::ValueDetails::kCubic: x = v * v * v; break;
    case vital::ValueDetails::kQuartic: x = v * v * v * v; break;
    case vital::ValueDetails::kSquareRoot: x = sqrtf(std::max(0.0f, v)); break;
    case vital::ValueDetails::kExponential: x = powf(2.0f, v); break;
    default: break;
  }
  x = x * d.display_multiply + d.post_offset;
  if (d.display_invert && x != 0.0f) x = 1.0f / x;
  if (u == " secs") {
    if (x < 0.01f) snprintf(buf, len, "%.1f ms", x * 1000.0f);
    else if (x < 1.0f) snprintf(buf, len, "%.0f ms", x * 1000.0f);
    else snprintf(buf, len, "%.2f s", x);
  } else if (d.value_scale == vital::ValueDetails::kIndexed || (u.empty() && d.max - d.min >= 100)) {
    snprintf(buf, len, "%.0f%s", x, u.c_str());
  } else {
    float a = fabsf(x);
    const char* f = a >= 100 ? "%.0f%s" : a >= 10 ? "%.1f%s" : "%.2f%s";
    snprintf(buf, len, f, x, u.c_str());
  }
}

/* ---- presets ----------------------------------------------------------------------------------
 * The file is Vital's own preset layout (JSON: "settings" = every control + "modulations" + "lfos"),
 * so a .vital file made on a computer opens here too, and ours carry a "wave4all" block on top
 * (built-in wavetables, LFO shape names, PLAY knobs). Custom wavetables / samples in .vital files
 * are not read yet: those oscillators get the built-in init saw. "oversampling" is a device setting
 * (Settings > AUDIO) and is never taken from a preset. */
#include <fstream>
#include <sstream>

static void pause_audio(bool on) {
  g_pause.store(on);
  if (on) for (int n = 0; g_in_render.load() && n < 500; ++n) SDL_Delay(1);   /* the block in flight ends */
}

static void connect_at(int slot, const std::string& src, const std::string& dst) {   /* audio paused */
  vital::ModulationConnection* c = E->getModulationBank().atIndex(slot);
  c->source_name = src; c->destination_name = dst;
  vital::modulation_change ch = make_change(c);
  if (ch.poly_destination && ch.poly_destination->router() == ch.modulation_processor) {
    c->source_name = ""; c->destination_name = "";
    return;
  }
  E->connectModulation(ch);
  g_mod_src[slot] = src; g_mod_dst[slot] = dst;
}

bool synth_preset_save(const char* path, const char* name, const char* style, const std::string* quick, int nquick) {
  json s;
  for (auto& c : C) s[c.first] = g_val[c.first];
  int last = -1;
  for (int i = 0; i < vital::kMaxModulationConnections; ++i) if (!g_mod_src[i].empty()) last = i;
  json mods = json::array();
  for (int i = 0; i <= last; ++i) {   /* the position in the list is the slot (modulation_N_amount ...) */
    json m;
    m["source"] = g_mod_src[i]; m["destination"] = g_mod_dst[i];
    mods.push_back(m);
  }
  s["modulations"] = mods;
  json lfos = json::array(), shapes = json::array(), tables = json::array(), q = json::array();
  for (int i = 0; i < vital::kNumLfos; ++i) { lfos.push_back(E->getLfoSource(i)->stateToJson()); shapes.push_back(g_lfo_shape[i]); }
  s["lfos"] = lfos;
  for (int o = 0; o < vital::kNumOscillators; ++o) tables.push_back(g_table[o]);
  for (int i = 0; i < nquick; ++i) q.push_back(quick[i]);
  json d;
  d["preset_name"] = name;
  d["author"] = "wave4all";
  d["comments"] = "Made with wave4all (" W4_CREDITS ")";
  d["preset_style"] = style ? style : "";
  d["synth_version"] = "1.5.5";
  d["settings"] = s;
  d["wave4all"] = { { "version", W4_VERSION }, { "tables", tables }, { "lfo_shapes", shapes }, { "play_knobs", q } };
  std::string tmp = std::string(path) + ".tmp";
  FILE* f = fopen(tmp.c_str(), "wb");
  if (!f) return false;
  std::string txt = d.dump();
  bool ok = fwrite(txt.data(), 1, txt.size(), f) == txt.size();
  ok = fclose(f) == 0 && ok;
  if (ok) ok = rename(tmp.c_str(), path) == 0;   /* never a half-written preset */
  else remove(tmp.c_str());
  return ok;
}

bool synth_preset_load(const char* path, std::string* name, std::string* style, std::string* quick, int nquick, std::string* note) {
  std::ifstream in(path, std::ios::binary);
  if (!in) { *note = "can't open the file"; return false; }
  std::stringstream ss;
  ss << in.rdbuf();
  json d = json::parse(ss.str(), nullptr, false);
  if (d.is_discarded() || !d.is_object() || !d.count("settings") || !d["settings"].is_object()) {
    *note = "not a preset (damaged file?)";
    return false;
  }
  note->clear();
  pause_audio(true);
  bool ok = true;
  try {
    const json& s = d["settings"];
    const json* w = d.count("wave4all") && d["wave4all"].is_object() ? &d["wave4all"] : nullptr;
    apply_events();                 /* what was still queued goes first */
    E->allSoundsOff();
    vital::ModulationConnectionBank& bank = E->getModulationBank();
    for (int i = 0; i < vital::kMaxModulationConnections; ++i) {
      if (!g_mod_src[i].empty()) {
        vital::ModulationConnection* c = bank.atIndex(i);
        vital::modulation_change ch = make_change(c);
        ch.disconnecting = true;
        E->disconnectModulation(ch);
        c->source_name = ""; c->destination_name = "";
        g_mod_src[i].clear(); g_mod_dst[i].clear();
      }
      bank.atIndex(i)->modulation_processor->lineMapGenerator()->initLinear();
    }
    for (auto& c : C) {
      if (c.first == "oversampling") continue;
      float v = vital::Parameters::getDetails(c.first).default_value;
      auto it = s.find(c.first);
      if (it != s.end() && it->is_number()) v = it->get<float>();
      c.second->set(v);
      g_val[c.first] = v;
    }
    if (s.count("modulations") && s["modulations"].is_array()) {
      int i = 0;
      for (const json& m : s["modulations"]) {
        if (i >= vital::kMaxModulationConnections) break;
        int slot = i++;
        if (!m.is_object() || !m.count("source") || !m["source"].is_string() || !m["destination"].is_string()) continue;
        std::string src = m["source"], dst = m["destination"];
        if (src.empty() || dst.empty() || !E->getModulationSource(src) || !E->getMonoModulationDestination(dst)) continue;
        connect_at(slot, src, dst);
        if (m.count("line_mapping") && LineGenerator::isValidJson(m["line_mapping"]))
          bank.atIndex(slot)->modulation_processor->lineMapGenerator()->jsonToState(m["line_mapping"]);
      }
    }
    const json* lfos = s.count("lfos") && s["lfos"].is_array() ? &s["lfos"] : nullptr;
    for (int i = 0; i < vital::kNumLfos; ++i) {
      LineGenerator* g = E->getLfoSource(i);
      if (lfos && i < (int)lfos->size() && LineGenerator::isValidJson((*lfos)[i])) {
        g->jsonToState((*lfos)[i]);
        int sh = NLFOSHAPES;     /* CUSTOM, unless ours says which built-in shape it is */
        if (w && w->count("lfo_shapes") && (*w)["lfo_shapes"].is_array() && i < (int)(*w)["lfo_shapes"].size() &&
            (*w)["lfo_shapes"][i].is_number_integer())
          sh = std::max(0, std::min((int)NLFOSHAPES, (*w)["lfo_shapes"][i].get<int>()));
        g_lfo_shape[i] = sh;
      } else { g->initTriangle(); g_lfo_shape[i] = LFO_TRI; }
    }
    bool custom_tables = !w && s.count("wavetables");
    for (int o = 0; o < vital::kNumOscillators; ++o) {
      int t = o == 0 ? W4_INIT_SAW : W4_BASIC_SHAPES;
      if (custom_tables) t = W4_INIT_SAW;
      if (w && w->count("tables") && (*w)["tables"].is_array() && o < (int)(*w)["tables"].size() && (*w)["tables"][o].is_number_integer())
        t = (*w)["tables"][o].get<int>();
      if (t < 0 || t >= W4_NUM_TABLES) t = W4_INIT_SAW;
      g_table[o] = t;
      w4_load_table(E->getWavetable(o), t);
      refresh_view(o);
    }
    if (custom_tables) *note = "its own wavetables are not read yet: init saw";
    if (w && w->count("play_knobs") && (*w)["play_knobs"].is_array())
      for (int i = 0; i < nquick && i < (int)(*w)["play_knobs"].size(); ++i)
        if ((*w)["play_knobs"][i].is_string()) {
          std::string k = (*w)["play_knobs"][i];
          if (param_exists(k.c_str())) quick[i] = k;
        }
    if (style) *style = d.count("preset_style") && d["preset_style"].is_string() ? d["preset_style"].get<std::string>() : "";
    if (d.count("preset_name") && d["preset_name"].is_string() && !d["preset_name"].get<std::string>().empty())
      *name = d["preset_name"].get<std::string>();
    E->updateAllModulationSwitches();
  } catch (const std::exception& e) {
    *note = "damaged preset, partly loaded";
    ok = false;
  }
  pause_audio(false);
  g_ui.dirty = true;
  return ok;
}
