/* wave4all -- a wavetable synth for Linux handhelds (Vital's sound engine + a handheld interface)
 * Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
 *
 * Shared declarations. The app is plain, C-style C++: Vital's engine is C++, everything else
 * keeps the decks4all / daw4all2 style (SDL2 only, global state, no exceptions, no RTTI). */
#pragma once
#include <SDL.h>
#include <stdint.h>
#include <string>

#define W4_VERSION "0.1-dev"
#define W4_CREDITS "Kim Schultz \xC2\xB7 @kimschultz.jpg \xC2\xB7 kimschultz.com.br"

int    envi(const char* k, int def);
double now_seconds(void);
void   w4_log(const char* fmt, ...);

/* ---- screen + layout grid ------------------------------------------------------------
 * Everything is placed in units of g_lay.u, worked out from the logical screen size
 * (720x720 is the reference: u = 20). Short screens (under 400 px tall, e.g. 480x320) are
 * drawn at 1.5x logical size and scaled down by SDL so text stays readable. */
struct Layout {
  int W, H;          /* logical size */
  int u;             /* grid unit */
  int gap;           /* gap between panels */
  int top_h;         /* top bar */
  int hint_h;        /* button hint bar */
  SDL_Rect body;     /* the area between them */
  bool wide;         /* landscape with room for two columns (W >= 1.25 H) */
};
extern Layout g_lay;
void layout_compute(int w, int h);

/* ---- pad buttons + layers ------------------------------------------------------------- */
enum { B_A, B_B, B_X, B_Y, B_L1, B_R1, B_L2, B_R2, B_L3, B_R3,
       B_SELECT, B_START, B_UP, B_DOWN, B_LEFT, B_RIGHT, B_COUNT };
extern const char* BNAME[B_COUNT];
enum { LAYER_PLAIN, LAYER_SELECT, LAYER_START, NLAYERS };
extern const char* LAYER_NAME[NLAYERS];

/* Every function is an action; each layer maps buttons to actions (mapping.conf).
 * rep = auto-repeat while held. */
#define ACTIONS(X) \
  X(NONE,        "--",                        0) \
  X(UP,          "Cursor up",                 1) \
  X(DOWN,        "Cursor down",               1) \
  X(LEFT,        "Cursor left",               1) \
  X(RIGHT,       "Cursor right",              1) \
  X(OK,          "Select / open",             0) \
  X(BACK,        "Back",                      0) \
  X(VAL_UP,      "Value up",                  1) \
  X(VAL_DOWN,    "Value down",                1) \
  X(TAB_PREV,    "Previous tab",              0) \
  X(TAB_NEXT,    "Next tab",                  0) \
  X(UNIT_PREV,   "Previous unit (OSC 1-3..)", 0) \
  X(UNIT_NEXT,   "Next unit",                 0) \
  X(MODE,        "PLAY <-> EDIT",             0) \
  X(MOD_ASSIGN,  "Modulate this knob",        0) \
  X(DEFAULT,     "Knob to default",           0) \
  X(TO_PLAY,     "Put knob on PLAY screen",   0) \
  X(BIG_UP,      "Value up (big step)",       1) \
  X(BIG_DOWN,    "Value down (big step)",     1) \
  X(PRESET_PREV, "Previous preset",           0) \
  X(PRESET_NEXT, "Next preset",               0) \
  X(PRESETS,     "Preset browser",            0) \
  X(SAVE,        "Save preset",               0) \
  X(SETTINGS,    "Settings",                  0) \
  X(PANIC,       "All notes off",             0) \
  X(OCT_DOWN,    "Octave down",               0) \
  X(OCT_UP,      "Octave up",                 0) \
  X(HOLD,        "Hold notes (latch)",        0) \
  X(MIDI_LEARN,  "MIDI learn this knob",      0) \
  X(KEY_DOWN,    "Key down (pads)",           0) \
  X(KEY_UP,      "Key up (pads)",             0) \
  X(SCALE_NEXT,  "Next scale (pads)",         0) \
  X(NOTE_MODE,   "Scale / chord / arp pads",  0)

#define X_ENUM(id, name, rep) ACT_##id,
enum { ACTIONS(X_ENUM) NACT };
#undef X_ENUM
extern const char* ACT_KEY[NACT];
extern const char* ACT_NAME[NACT];

extern int g_pad_map[NLAYERS][B_COUNT];
void mapping_defaults(void);
int  mapping_load(const char* dir);
int  mapping_save(const char* dir);
int  pad_layer(void);
void pad_press(int b, double t);
void pad_release(int b, double t);
void pad_tick(double t);

struct PadState {
  bool down[B_COUNT];
  double t_down[B_COUNT], rep_next[B_COUNT];
  int layer_at_press[B_COUNT];
  bool select_used, start_used;
  double quit_t;
  float stick[4];          /* LX LY RX RY, -1..1 */
};
extern PadState g_pad;

/* ---- the synth (synth.cpp): Vital's engine behind a lock-free queue -------------------- */
enum { STICK_LX, STICK_LY, STICK_RX, STICK_RY, NSTICK };
extern const char* STICK_NAME[NSTICK];

bool  synth_init(int sample_rate);
void  synth_render(float* out, int frames);          /* audio thread: interleaved stereo */
float synth_get(const char* param);                   /* UI thread: current value (real units) */
void  synth_set(const char* param, float value);      /* UI thread: queued to the audio thread */
void  synth_note(int note, float velocity, bool on);
void  synth_stick(int stick, float value);            /* -1..1 */
void  synth_panic(void);
void  synth_arp(const int* notes, int n);             /* arp in the audio thread: 1/16 on the beat grid; n = 0 stops */
void  synth_set_bpm(float bpm);                       /* tempo when Link is off */
float synth_bpm(void);                                /* tempo the engine runs at (Link or setting) */

/* Ableton Link (link.cpp) */
void   link_enable(bool on);
bool   link_enabled(void);
int    link_peers(void);
double link_tempo(void);
void   link_set_tempo(double bpm);
bool   link_audio_beat(double latency_s, double* beat, double* bpm);   /* audio thread */
void  synth_load_table(int osc, int table);
int   synth_table(int osc);
int   synth_voices(void);
float synth_cpu(void);
float synth_limit(void);                              /* limiter gain 0..1 (1 = not limiting) */                                /* audio-thread load, % of real time */
float synth_level(int ch);                            /* peak, decays */
int   synth_rate(void);
/* the oscillator's current frame, resampled to n points (for drawing) */
int   synth_wave(int osc, int frame, float* out, int n);
int   synth_frames(int osc);
/* LFO shapes: Vital's preset lines (sine, triangle, saw up, saw down, square) */
enum { LFO_SINE, LFO_TRI, LFO_SAW_UP, LFO_SAW_DOWN, LFO_SQUARE, NLFOSHAPES };
extern const char* LFO_SHAPE_NAME[NLFOSHAPES + 1];   /* + CUSTOM (from a .vital file) */
void  synth_lfo_shape(int lfo, int shape);
int   synth_lfo_get_shape(int lfo);
float synth_lfo_value(int lfo, float phase);   /* 0..1 */
bool  mod_dest_ok(const char* param);
/* presets: Vital's JSON layout + a "wave4all" block. Loading pauses the audio for one block. */
bool  synth_preset_save(const char* path, const char* name, const char* style, const std::string* quick, int nquick);
bool  synth_preset_load(const char* path, std::string* name, std::string* style, std::string* quick, int nquick, std::string* note);
/* preset categories = Vital's "preset_style" (+ PLUCK), so .vital files sort themselves */
#define NCATS 10
extern const char* CAT_NAME[NCATS];   /* shown: "BASS" */
extern const char* CAT_FILE[NCATS];   /* in the file: "Bass" */
int  cat_of(const std::string& style); /* index, or NCATS = no category */

/* modulation matrix (Vital's 64 slots) */
struct ModRow { std::string source, dest; float amount; bool bipolar; };
int  mod_count(void);
bool mod_row(int i, ModRow* r);
int  mod_connect(const char* source, const char* dest, float amount);   /* slot or -1 */
void mod_amount(int slot, float amount);
void mod_remove(int slot);
int  mod_slot_of_row(int row);        /* Vital slot of the n-th used row */
int  mod_num_sources(void);
const char* mod_source_key(int i);   /* Vital name, e.g. "lfo_1" or "macro_control_1" (= stick) */
const char* mod_source_label(int i); /* shown name, e.g. "LFO 1", "STICK L X" */
const char* mod_label_for(const std::string& source);

/* parameter info from Vital's table */
bool param_exists(const char* name);
void param_range(const char* name, float* lo, float* hi, float* def);
bool param_indexed(const char* name);
const char* param_label(const char* name);            /* Vital's display name, e.g. "Cutoff" */
void param_text(const char* name, float v, char* buf, int n);  /* "1.2 kHz", "LADDER", "45 %" */
float param_to_unit(const char* name, float v);       /* 0..1 position on the knob */

/* ---- MIDI (midi.cpp) ------------------------------------------------------------------ */
void   midi_init(void);
void   midi_poll(void);                 /* main loop: apply received notes / CCs */
void   midi_send(uint8_t a, uint8_t b, uint8_t c);
void   midi_stick_out(int axis, float v);   /* stick -> CC 16-19 */
int    midi_count(void);
const char* midi_names(void);
Uint32 midi_event_type(void);
bool   midi_switch_available(void);       /* the R36's r36midi scripts are there */
bool   midi_usb_on(void);                 /* USB MIDI to a computer is on */
bool   midi_wifi_on(void);                /* WiFi MIDI (rtpmidid) is on */
bool   midi_switch_busy(void);
void   midi_switch(int which, bool on);   /* 0 = USB, 1 = WiFi; runs the script in a thread */
const char* midi_switch_message(void);    /* the script's answer, once */
const char* midi_net_name(void);          /* "Aurknix  192.168.0.65" */

/* ---- screens + UI state ---------------------------------------------------------------- */
enum { MODE_PLAY, MODE_EDIT };
enum { TAB_OSC, TAB_FILTER, TAB_ENV, TAB_LFO, TAB_FX, TAB_MOD, TAB_SET, NTABS };
extern const char* TAB_NAME[NTABS];
enum { PLAY_DECK, PLAY_XY, PLAY_SPLIT, PLAY_PADS, NPLAYSTYLES };
extern const char* PLAY_STYLE_NAME[NPLAYSTYLES];
enum { SET_PRESETS, SET_GENERAL, SET_AUDIO, SET_PAD, SET_MIDI, NSETPAGES };

#define NQUICK 8   /* knobs on the PLAY screen */
enum { VK_YX, VK_DPAD, VK_STICK, NVALKEYS };            /* how values change in EDIT */
extern const char* VALKEY_NAME[NVALKEYS];
enum { NOTE_SCALE, NOTE_CHORD, NOTE_ARP, NOTE_MIDI, NNOTEMODES };   /* notes from the pad */
extern const char* NOTEMODE_NAME[NNOTEMODES];
enum { PADS_IN_PLAY, PADS_STYLE, PADS_HOLD_L2, NPADSHARE };     /* how pads share the buttons */
extern const char* PADSHARE_NAME[NPADSHARE];
enum { SCALE_MINOR, SCALE_MAJOR, SCALE_DORIAN, SCALE_PHRYGIAN, SCALE_MIXO, SCALE_HARMMINOR,
       SCALE_MINPENTA, SCALE_MAJPENTA, NSCALES };
extern const char* KEY_NAME[12];
const char* scale_name(int s);
const char* key_text(void);                 /* "A MINOR · 8A" */
#define NPADS 8
bool pads_active(void);                     /* the 8 buttons play notes right now */
bool pads_shown(void);                      /* PLAY draws pads instead of knobs */
bool is_pad_button(int b);
bool pads_press(int b, bool down);          /* true = consumed as a note */
void pads_tick(double dt);
void pads_all_off(void);
void pads_draw(float x, float y, float w, float h);

struct Ui {
  int mode, tab, unit[NTABS], sel[NTABS];
  int play_style, play_sel, set_page, set_sel;
  int octave;
  bool hold;
  std::string quick[NQUICK];        /* parameter names on the PLAY knobs */
  std::string preset_name;
  bool preset_changed;
  std::string preset_style;        /* category of the sound ("Bass" ...), saved with it */             /* edited since load / save: "*" after the name */
  bool dirty, quit;
  char toast[128]; double toast_t;
  bool hints;                      /* hint bar on/off */
  int theme, value_keys, note_mode, rate;
  int pad_share, key, scale;
  float bpm;
  bool link;                       /* Ableton Link on */
  bool big_knobs;
};
extern Ui g_ui;

void ui_init(SDL_Renderer* r);
void ui_resize(void);              /* after layout_compute: rebakes fonts */
void ui_draw(void);
void ui_toast(const char* fmt, ...);
void do_action(int a);
void ui_tick(double dt);           /* continuous controls (right stick as a knob) */
bool stick_turns_knob(int axis);   /* true: this stick edits the selected knob instead of modulating */
void settings_save(void);
const char* w4_data_dir(void);

/* presets (presets.cpp) */
void presets_scan(void);
int  preset_count(void);
const char* preset_name_at(int i);
const char* preset_kind_at(int i);
bool preset_is_current(int i);
int  preset_current_index(void);
const char* preset_current_path(void);
bool preset_load(int i);
bool preset_load_path(const char* path);
void preset_step(int d);               /* next / previous preset */
#define PRESET_ROW0 4                  /* PRESETS page: SAVE, SAVE AS NEW, CATEGORY, SHOW, then the list */
void presets_ok(int row);              /* PRESETS page: A on a row */
void presets_filter_step(int d);       /* SHOW: ALL / BASS / ... */
const char* presets_filter_name(void);
void presets_style_step(int d);        /* category of the current sound */
void presets_save_key(void);           /* START + Y */
void presets_delete(int row);          /* SELECT + B, twice */
bool kb_open(void);                    /* name keyboard */
void kb_action(int a);
void kb_draw(void);

/* a page = the controls of one EDIT tab for the current unit */
struct Ctl { const char* param; const char* label; };
int  page_controls(int tab, int unit, Ctl* out, int max);
int  page_units(int tab);
const char* page_unit_name(int tab, int unit);
