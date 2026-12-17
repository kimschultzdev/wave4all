/* wave4all: startup, SDL window + audio, the pad, test mode.
 * Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
 *
 * Test mode (no device needed, renders screenshots + WAV offline):
 *   W4_TEST=1 W4_RES=720x720 W4_SECONDS=2 W4_SCRIPT="0:note=60,0.5:shot=a.png" ./build/wave4all.host
 * Script commands: tap=A / down=L1 / up=L1 (pad), note=60 / off=60, stick=0;0.7 (axis;-1..1),
 *   mode=play|edit, tab=0..6, unit=n, sel=n, style=0..2, setpage=n, set=param;value, table=osc;n,
 *   shot=path.png, quit */
#include "app.h"
#include "ui.h"
#include "stb_image_write.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <vector>

static bool g_test;
static double g_vt, g_t0;
static char g_data[1024] = ".";

int envi(const char* k, int def) { const char* v = getenv(k); return v && *v ? atoi(v) : def; }
double now_seconds(void) { return g_test ? g_vt : SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency() - g_t0; }
void w4_log(const char* fmt, ...) {
  va_list ap; va_start(ap, fmt); vfprintf(stderr, fmt, ap); va_end(ap);
  fputc('\n', stderr);
}

/* ---- settings.conf (key = value) ----------------------------------------------------------- */
const char* w4_data_dir(void) { return g_data; }
static std::string g_last_preset;

void settings_save(void) {
  if (g_test) return;
  char p[1100], tmp[1110];
  snprintf(p, sizeof p, "%s/settings.conf", g_data);
  snprintf(tmp, sizeof tmp, "%s.tmp", p);
  FILE* f = fopen(tmp, "w");
  if (!f) return;
  fprintf(f, "# wave4all settings\nversion = 2\nplay_style = %d\ntheme = %d\nbig_knobs = %d\nvalue_keys = %d\nnote_mode = %d\n"
             "hints = %d\nrate = %d\npad_share = %d\nkey = %d\nscale = %d\nbpm = %d\nlink = %d\n", g_ui.play_style, g_ui.theme,
          g_ui.big_knobs, g_ui.value_keys, g_ui.note_mode, g_ui.hints, g_ui.rate, g_ui.pad_share, g_ui.key, g_ui.scale,
          (int)g_ui.bpm, g_ui.link ? 1 : 0);
  for (int i = 0; i < NQUICK; ++i) fprintf(f, "quick%d = %s\n", i + 1, g_ui.quick[i].c_str());
  fprintf(f, "preset = %s\n", preset_current_path());
  if (fclose(f) == 0) rename(tmp, p);
}

static void settings_load(void) {
  char p[1100], line[256], k[64], v[160];
  snprintf(p, sizeof p, "%s/settings.conf", g_data);
  FILE* f = fopen(p, "r");
  if (!f) return;
  auto clampi = [](int x, int n) { return x < 0 || x >= n ? 0 : x; };
  int version = 1;
  while (fgets(line, sizeof line, f)) {
    if (!strncmp(line, "preset = ", 9)) { g_last_preset = line + 9; while (!g_last_preset.empty() && g_last_preset.back() <= ' ') g_last_preset.pop_back(); continue; }
    if (line[0] == '#' || sscanf(line, " %63[a-z_0-9] = %159s", k, v) != 2) continue;
    int n = atoi(v);
    if (!strcmp(k, "version")) version = n;
    else if (!strcmp(k, "play_style")) g_ui.play_style = clampi(n, NPLAYSTYLES);
    else if (!strcmp(k, "theme")) g_ui.theme = clampi(n, NTHEMES);
    else if (!strcmp(k, "big_knobs")) g_ui.big_knobs = n != 0;
    else if (!strcmp(k, "value_keys")) g_ui.value_keys = clampi(n, NVALKEYS);
    else if (!strcmp(k, "note_mode")) g_ui.note_mode = clampi(n, NNOTEMODES);
    else if (!strcmp(k, "hints")) g_ui.hints = n != 0;
    else if (!strcmp(k, "rate")) g_ui.rate = n == 32000 ? 32000 : 44100;
    else if (!strcmp(k, "pad_share")) g_ui.pad_share = clampi(n, NPADSHARE);
    else if (!strcmp(k, "key")) g_ui.key = clampi(n, 12);
    else if (!strcmp(k, "scale")) g_ui.scale = clampi(n, NSCALES);
    else if (!strcmp(k, "bpm") && n >= 40 && n <= 240) g_ui.bpm = (float)n;
    else if (!strcmp(k, "link")) g_ui.link = n != 0;
    else if (!strncmp(k, "quick", 5) && atoi(k + 5) >= 1 && atoi(k + 5) <= NQUICK && param_exists(v)) g_ui.quick[atoi(k + 5) - 1] = v;
  }
  fclose(f);
  /* files from the first R36 test (Dec 8) move to Kim's new defaults once: 44.1 kHz, right stick turns knobs */
  if (version < 2) { g_ui.rate = 44100; g_ui.value_keys = VK_STICK; w4_log("settings: updated to version 2"); }
}

/* ---- default patch + UI ------------------------------------------------------------------ */
static void ui_defaults(void) {
  g_ui = Ui();
  g_ui.hints = true;
  g_ui.preset_name = "INIT";
  g_ui.play_style = PLAY_DECK;
  g_ui.value_keys = VK_STICK;   /* Kim (Dec 8): d-pad picks a knob, the right stick turns it */
  g_ui.rate = 44100;   /* Kim (Dec 8, after the R36 test: 5 notes = 50 % of a core): 44.1 kHz default */
  g_ui.key = 9; g_ui.scale = SCALE_MINOR; g_ui.bpm = 120;   /* A minor = 8A */
  const char* q[NQUICK] = { "filter_1_cutoff", "filter_1_resonance", "osc_1_wave_frame", "osc_1_unison_detune",
                            "env_1_attack", "env_1_release", "distortion_drive", "reverb_dry_wet" };
  for (int i = 0; i < NQUICK; ++i) g_ui.quick[i] = q[i];
  Ctl c[32];   /* fill the parameter-name table used for short labels */
  for (int t = TAB_OSC; t <= TAB_FX; ++t)
    for (int u = 0; u < page_units(t); ++u) page_controls(t, u, c, 32);
}

/* wave4all's starting sound: Vital's init + filter 1 on, the sticks wired to something useful */
static void patch_defaults(void) {
  synth_set("filter_1_on", 1.0f);
  synth_set("osc_1_unison_voices", 3.0f);
  mod_connect("macro_control_1", "filter_1_cutoff", 0.5f);       /* L stick X: filter sweep */
  mod_connect("macro_control_2", "filter_1_resonance", 0.4f);    /* L stick Y: resonance */
  mod_connect("macro_control_3", "osc_1_wave_frame", 0.5f);      /* R stick X: wavetable position */
  mod_connect("macro_control_4", "osc_1_unison_detune", 0.5f);   /* R stick Y: unison width (reverb is off: CPU) */
}

/* ---- sticks -------------------------------------------------------------------------------- */
static void stick_set(int axis, int raw) {
  if (axis < 0 || axis >= 4) return;
  float v = raw / 32767.0f;
  v = v > 1 ? 1 : v < -1 ? -1 : v;
  const float dz = 0.12f;                     /* dead zone: sticks rest a little off centre */
  v = fabsf(v) < dz ? 0 : (v - (v > 0 ? dz : -dz)) / (1 - dz);
  if (g_pad.stick[axis] == v) return;
  g_pad.stick[axis] = v;
  /* screen Y grows down; a stick pushed up should turn the modulation up */
  if (!stick_turns_knob(axis)) synth_stick(axis, (axis & 1) ? -v : v);
  midi_stick_out(axis, (axis & 1) ? -v : v);
  g_ui.dirty = true;
}

/* ---- pad ----------------------------------------------------------------------------------------- */
static SDL_Joystick* g_joy;
static SDL_GameController* g_gc;
static int g_map[64];
static int g_axis_map[4] = { 0, 1, 2, 3 };

static bool pad_native(void) {
  const char* p = getenv("W4_PAD");
  if (p && !strcmp(p, "native")) return true;
  if (p && !strcmp(p, "gc")) return false;
  return getenv("W4_BTN_EAST") || getenv("W4_BTN_START");
}
static void pad_config(void) {
  for (int i = 0; i < 64; ++i) g_map[i] = -1;
  struct { const char* env; int def, btn; } m[] = {
    { "W4_BTN_EAST", 1, B_A }, { "W4_BTN_SOUTH", 0, B_B }, { "W4_BTN_NORTH", 2, B_X }, { "W4_BTN_WEST", 3, B_Y },
    { "W4_BTN_L1", 4, B_L1 }, { "W4_BTN_R1", 5, B_R1 }, { "W4_BTN_L2", 6, B_L2 }, { "W4_BTN_R2", 7, B_R2 },
    { "W4_BTN_SELECT", 8, B_SELECT }, { "W4_BTN_START", 9, B_START },
    { "W4_BTN_L3", 11, B_L3 }, { "W4_BTN_R3", 12, B_R3 },
    { "W4_BTN_UP", 13, B_UP }, { "W4_BTN_DOWN", 14, B_DOWN }, { "W4_BTN_LEFT", 15, B_LEFT }, { "W4_BTN_RIGHT", 16, B_RIGHT },
  };
  for (auto& e : m) { int i = envi(e.env, e.def); if (i >= 0 && i < 64) g_map[i] = e.btn; }
}
static int key_button(SDL_Keycode k) {
  switch (k) {
    case SDLK_z: return B_A;   case SDLK_x: return B_B;   case SDLK_s: return B_X;   case SDLK_a: return B_Y;
    case SDLK_q: return B_L1;  case SDLK_w: return B_R1;  case SDLK_1: return B_L2;  case SDLK_2: return B_R2;
    case SDLK_3: return B_L3;  case SDLK_4: return B_R3;
    case SDLK_LSHIFT: case SDLK_RSHIFT: return B_SELECT;
    case SDLK_RETURN: case SDLK_SPACE: return B_START;
    case SDLK_UP: return B_UP; case SDLK_DOWN: return B_DOWN; case SDLK_LEFT: return B_LEFT; case SDLK_RIGHT: return B_RIGHT;
  }
  return -1;
}
/* desktop: the computer keyboard's bottom row plays notes (like a tracker) */
static int key_note(SDL_Keycode k) {
  static const char* row = "cfvgbnjmk,l.";   /* not the pad keys: C C# D ... from 'c' */
  const char* p = k < 128 ? strchr(row, (int)k) : nullptr;
  return p && k ? 48 + (int)(p - row) : -1;
}

/* ---- screen size ------------------------------------------------------------------------------ */
static void pick_logical(int pw, int ph, int* lw, int* lh) {
  *lw = pw; *lh = ph;
  if (ph < 400) { *lw = pw * 3 / 2; *lh = ph * 3 / 2; }   /* 480x320 -> 720x480 */
}
static bool parse_res(const char* s, int* w, int* h) { return s && sscanf(s, "%dx%d", w, h) == 2 && *w > 0 && *h > 0; }

/* ---- audio --------------------------------------------------------------------------------------- */
static void audio_cb(void*, Uint8* stream, int len) { synth_render((float*)stream, len / (int)(2 * sizeof(float))); }

/* ---- test mode ------------------------------------------------------------------------------------ */
static SDL_Surface* g_shot_s;
static int g_pw, g_ph;

static void screenshot(const char* path) {
  ui_draw();
  SDL_RenderPresent(R);
  /* scale back to the physical size the device would show (480x320 is drawn at 720x480) */
  SDL_Surface* out = g_shot_s;
  if (g_pw != g_shot_s->w) {
    out = SDL_CreateRGBSurfaceWithFormat(0, g_pw, g_ph, 32, SDL_PIXELFORMAT_ABGR8888);
    SDL_BlitScaled(g_shot_s, nullptr, out, nullptr);
  }
  if (!stbi_write_png(path, out->w, out->h, 4, out->pixels, out->pitch)) w4_log("test: cannot write %s", path);
  else w4_log("test: %s (%dx%d, unit %d)", path, out->w, out->h, g_lay.u);
  if (out != g_shot_s) SDL_FreeSurface(out);
}

static int name_button(const char* s) {
  for (int b = 0; b < B_COUNT; ++b) if (!strcmp(BNAME[b], s)) return b;
  return -1;
}

static void run_cmd(char* c) {
  char* v = strchr(c, '=');
  if (v) *v++ = 0; else v = (char*)"";
#define IS(s) (!strcmp(c, s))
  if (IS("tap")) { int b = name_button(v); pad_press(b, g_vt); pad_release(b, g_vt); }
  else if (IS("down")) pad_press(name_button(v), g_vt);
  else if (IS("up")) pad_release(name_button(v), g_vt);
  else if (IS("note")) synth_note(atoi(v), 0.8f, true);
  else if (IS("off")) synth_note(atoi(v), 0.0f, false);
  else if (IS("stick")) { int a = atoi(v); const char* p = strchr(v, ';'); if (p) stick_set(a, (int)(atof(p + 1) * 32767)); }
  else if (IS("mode")) g_ui.mode = !strcmp(v, "edit") ? MODE_EDIT : MODE_PLAY;
  else if (IS("tab")) { g_ui.mode = MODE_EDIT; g_ui.tab = atoi(v); }
  else if (IS("unit")) g_ui.unit[g_ui.tab] = atoi(v);
  else if (IS("sel")) { if (g_ui.mode == MODE_PLAY) g_ui.play_sel = atoi(v); else if (g_ui.tab == TAB_SET) g_ui.set_sel = atoi(v); else g_ui.sel[g_ui.tab] = atoi(v); }
  else if (IS("style")) g_ui.play_style = atoi(v) % NPLAYSTYLES;
  else if (IS("setpage")) { g_ui.mode = MODE_EDIT; g_ui.tab = TAB_SET; g_ui.set_page = atoi(v); }
  else if (IS("set")) { char* p = strchr(v, ';'); if (p) { *p = 0; synth_set(v, (float)atof(p + 1)); } }
  else if (IS("table")) { char* p = strchr(v, ';'); if (p) synth_load_table(atoi(v), atoi(p + 1)); }
  else if (IS("theme")) { g_ui.theme = atoi(v) % NTHEMES; theme_set(g_ui.theme); }
  else if (IS("big")) g_ui.big_knobs = atoi(v) != 0;
  else if (IS("vk")) g_ui.value_keys = atoi(v) % NVALKEYS;
  else if (IS("share")) g_ui.pad_share = atoi(v) % NPADSHARE;
  else if (IS("notes")) g_ui.note_mode = atoi(v) % NNOTEMODES;
  else if (IS("shot")) screenshot(v);
  else if (IS("save")) {   /* save=path/NAME.w4p */
    std::string n = strrchr(v, '/') ? strrchr(v, '/') + 1 : v;
    if (n.size() > 4 && n.compare(n.size() - 4, 4, ".w4p") == 0) n.resize(n.size() - 4);
    g_ui.preset_name = n; synth_preset_save(v, n.c_str(), g_ui.preset_style.c_str(), g_ui.quick, NQUICK);
  }
  else if (IS("load")) { std::string n, note; synth_preset_load(v, &n, &g_ui.preset_style, g_ui.quick, NQUICK, &note); g_ui.preset_name = n; if (!note.empty()) w4_log("load: %s", note.c_str()); }
  else if (IS("preset")) preset_load(atoi(v));
  else if (IS("rescan")) presets_scan();
  else if (IS("lfo")) { char* p = strchr(v, ';'); if (p) synth_lfo_shape(atoi(v), atoi(p + 1)); }
  else if (IS("mod")) { char* p = strchr(v, ';'); char* q = p ? strchr(p + 1, ';') : nullptr; if (q) { *p = 0; *q = 0; mod_connect(v, p + 1, (float)atof(q + 1)); } }
  else if (IS("kb")) { do_action(ACT_SAVE); }
  else if (IS("cat")) g_ui.preset_style = v;                 /* cat=Bass (category for save=) */
  else if (IS("filter")) presets_filter_step(atoi(v));
  else if (IS("uibench")) {   /* uibench=n: draw the current screen n times, log ms per frame */
    int n = atoi(v); double t0 = SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency();
    for (int i = 0; i < n; ++i) { ui_draw(); SDL_RenderPresent(R); }
    double t1 = SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency();
    w4_log("uibench: %.3f ms per frame", (t1 - t0) * 1000.0 / n);
  }
  else if (IS("link")) { g_ui.link = atoi(v) != 0; link_enable(g_ui.link); }
  else if (IS("sleep")) SDL_Delay(atoi(v));                 /* real time (Link discovery) */
  else if (IS("bpm")) { g_ui.bpm = (float)atof(v); synth_set_bpm(g_ui.bpm); link_set_tempo(g_ui.bpm); }
  else if (IS("quit")) g_ui.quit = true;
  else w4_log("test: unknown command '%s'", c);
#undef IS
}

static int test_main(int lw, int lh) {
  g_shot_s = SDL_CreateRGBSurfaceWithFormat(0, lw, lh, 32, SDL_PIXELFORMAT_ABGR8888);
  SDL_Renderer* r = g_shot_s ? SDL_CreateSoftwareRenderer(g_shot_s) : nullptr;
  if (!r) { w4_log("test: renderer failed: %s", SDL_GetError()); return 1; }
  ui_init(r);
  ui_resize();
  /* script values use ';' inside a command (commas separate commands) */
  std::string script = getenv("W4_SCRIPT") ? getenv("W4_SCRIPT") : "";
  double end = envi("W4_SECONDS", 2);
  const int fps = 60, per = synth_rate() / fps;
  std::vector<float> buf(2 * per);
  FILE* wav = getenv("W4_WAV") ? fopen(getenv("W4_WAV"), "wb") : nullptr;
  long frames_out = 0;
  if (wav) fseek(wav, 44, SEEK_SET);
  char* next = script.empty() ? nullptr : &script[0];
  for (int frame = 0; !g_ui.quit; ++frame) {
    g_vt = (double)frame / fps;
    if (g_vt > end) break;
    while (next && *next) {
      char* colon = strchr(next, ':');
      if (!colon || atof(next) > g_vt + 1e-9) break;
      char* comma = strchr(colon + 1, ',');
      if (comma) *comma = 0;
      run_cmd(colon + 1);
      next = comma ? comma + 1 : nullptr;
    }
    pad_tick(g_vt);
    ui_tick(1.0 / fps);
    pads_tick(1.0 / fps);
    synth_render(buf.data(), per);
    if (wav) {
      for (int i = 0; i < 2 * per; ++i) { short s = (short)lrintf(buf[i] * 32767); fwrite(&s, 2, 1, wav); }
      frames_out += per;
    }
  }
  if (wav) {
    unsigned char h[44] = "RIFF\0\0\0\0WAVEfmt \x10\0\0\0\x01\0\x02\0\0\0\0\0\0\0\0\0\x04\0\x10\0data";
    uint32_t data = (uint32_t)(frames_out * 4), riff = 36 + data, rate = (uint32_t)synth_rate(), br = rate * 4;
    memcpy(h + 4, &riff, 4); memcpy(h + 24, &rate, 4); memcpy(h + 28, &br, 4); memcpy(h + 40, &data, 4);
    fseek(wav, 0, SEEK_SET); fwrite(h, 1, 44, wav); fclose(wav);
  }
  return 0;
}

/* ---- main ----------------------------------------------------------------------------------------- */
int main(int, char**) {
  g_test = envi("W4_TEST", 0) != 0;
  if (!g_test) g_t0 = SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency();
  w4_log("wave4all %s -- %s", W4_VERSION, W4_CREDITS);
  mapping_defaults();
  ui_defaults();
  if (g_test && getenv("W4_DATA")) snprintf(g_data, sizeof g_data, "%s", getenv("W4_DATA"));   /* test: presets folder */
  if (!g_test) {
    const char* dd = getenv("W4_DATA");
    if (dd && *dd) { snprintf(g_data, sizeof g_data, "%s", dd); mkdir(g_data, 0755); }
    else { char* p = SDL_GetPrefPath("kimschultz", "wave4all"); snprintf(g_data, sizeof g_data, "%s", p ? p : "."); SDL_free(p); }
    size_t dl = strlen(g_data);
    if (dl > 1 && g_data[dl - 1] == '/') g_data[dl - 1] = 0;
    settings_load();
  }
  int rate = envi("W4_RATE", g_ui.rate);
  synth_init(rate);
  theme_set(g_ui.theme);
  patch_defaults();
  synth_set_bpm(g_ui.bpm);
  if (g_ui.link && !g_test) link_enable(true);
  g_ui.preset_changed = false;
  if (!g_last_preset.empty() && !g_test) preset_load_path(g_last_preset.c_str());   /* the sound you had last time */
  else presets_scan();

  int pw = 720, ph = 720, lw, lh;
  if (g_test) {
    if (SDL_Init(SDL_INIT_EVENTS) != 0) { w4_log("SDL_Init: %s", SDL_GetError()); return 1; }
    parse_res(getenv("W4_RES"), &pw, &ph);
    g_pw = pw; g_ph = ph;
    pick_logical(pw, ph, &lw, &lh);
    layout_compute(lw, lh);
    int rc = test_main(lw, lh);
    SDL_Quit();
    return rc;
  }

  bool handheld = envi("W4_HANDHELD", 0) != 0, native = pad_native();
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  SDL_SetHint(SDL_HINT_RENDER_BATCHING, "1");
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_JOYSTICK | SDL_INIT_EVENTS |
               (native ? 0 : SDL_INIT_GAMECONTROLLER)) != 0) {
    w4_log("SDL_Init: %s", SDL_GetError());
    return 1;
  }
  if (mapping_load(g_data) != 0) mapping_save(g_data);
  pad_config();

  /* audio: float stereo, small block (Vital processes 128 samples at a time) */
  SDL_AudioSpec want = {}, have = {};
  want.freq = rate; want.format = AUDIO_F32SYS; want.channels = 2;
  want.samples = (Uint16)envi("W4_BLOCK", 256);
  want.callback = audio_cb;
  SDL_AudioDeviceID dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
  if (!dev) w4_log("audio: %s", SDL_GetError());
  else w4_log("audio: %d Hz, block %d", have.freq, have.samples);

  SDL_DisplayMode dm;
  bool have_dm = SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0;
  bool full = envi("W4_FULLSCREEN", handheld) != 0;
  if (parse_res(getenv("W4_RES"), &pw, &ph)) {}
  else if (full && have_dm) { pw = dm.w; ph = dm.h; }
  else if (have_dm && dm.h < 820) pw = ph = dm.h * 85 / 100;
  pick_logical(pw, ph, &lw, &lh);
  layout_compute(lw, lh);
  Uint32 wf = SDL_WINDOW_SHOWN | (full ? SDL_WINDOW_FULLSCREEN_DESKTOP : SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
  SDL_Window* win = SDL_CreateWindow("wave4all", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, pw, ph, wf);
  if (!win) { w4_log("window: %s", SDL_GetError()); return 1; }
  SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (!r) r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
  if (!r) { w4_log("renderer: %s", SDL_GetError()); return 1; }
  SDL_RendererInfo ri;
  SDL_GetRendererInfo(r, &ri);
  SDL_RenderSetLogicalSize(r, lw, lh);
  SDL_ShowCursor(full ? SDL_DISABLE : SDL_ENABLE);
  ui_init(r);
  ui_resize();
  w4_log("video: %s, renderer %s, screen %dx%d, layout %dx%d (unit %d)", SDL_GetCurrentVideoDriver(), ri.name, pw, ph, lw, lh, g_lay.u);
  if (!native)
    for (int i = 0; i < SDL_NumJoysticks() && !g_gc; ++i)
      if (SDL_IsGameController(i)) g_gc = SDL_GameControllerOpen(i);
  if (!g_gc && SDL_NumJoysticks() > 0) g_joy = SDL_JoystickOpen(0);
  if (g_gc) w4_log("pad: %s (game controller)", SDL_GameControllerName(g_gc));
  else if (g_joy) w4_log("pad: %s (native: %d buttons, %d axes, %d hats)", SDL_JoystickName(g_joy),
                         SDL_JoystickNumButtons(g_joy), SDL_JoystickNumAxes(g_joy), SDL_JoystickNumHats(g_joy));
  else w4_log("pad: none found");
  const char* ax = getenv("W4_AXES");
  if (ax) sscanf(ax, "%d,%d,%d,%d", &g_axis_map[0], &g_axis_map[1], &g_axis_map[2], &g_axis_map[3]);
  midi_init();
  if (dev) SDL_PauseAudioDevice(dev, 0);
  else ui_toast("NO AUDIO DEVICE -- see log.txt");

  /* drawing (optimisation round, Dec 9): at most 30 frames/s for changes, 15 frames/s while only
   * the meters / CPU / voice numbers move (notes sounding), one frame when a message goes away,
   * nothing at all when idle. Sticks and held buttons keep the loop awake, not the drawing. */
  const double FRAME = 1.0 / 30, METER_FRAME = 1.0 / 15;
  double last_draw = -1, toast_seen = -1, ui_ms = 0, ui_log_t = 0;
  int ui_frames = 0;
  while (!g_ui.quit) {
    double t = now_seconds();
    bool meters = synth_voices() > 0 || synth_level(0) > 1e-4f || (g_ui.mode == MODE_PLAY && g_ui.note_mode == NOTE_ARP);
    bool stick_knob = stick_turns_knob(STICK_RX) && (g_pad.stick[STICK_RX] != 0 || g_pad.stick[STICK_RY] != 0);
    if (g_ui.toast[0] && g_ui.toast_t != toast_seen && t >= g_ui.toast_t + 2.0) { g_ui.dirty = true; toast_seen = g_ui.toast_t; }
    double due = 1e9;                                   /* when the next frame may be drawn */
    if (g_ui.dirty) due = last_draw + FRAME;
    else if (meters) due = last_draw + METER_FRAME;
    if (g_ui.toast[0] && g_ui.toast_t != toast_seen) due = std::min(due, g_ui.toast_t + 2.0);
    double wait = std::min(due - t, 0.25);
    if (stick_knob) wait = std::min(wait, 0.010);       /* the right stick turns a knob: keep ticking */
    for (int b = 0; b < B_COUNT; ++b)
      if (g_pad.down[b]) wait = std::min(wait, g_pad.rep_next[b] - t);
    if (g_pad.quit_t > 0) wait = std::min(wait, 0.020);
    int wait_ms = wait <= 0.0005 ? 0 : (int)(wait * 1000 + 0.5);
    if (wait > 0.0005 && wait_ms < 1) wait_ms = 1;
    SDL_Event e;
    int got = wait_ms ? SDL_WaitEventTimeout(&e, wait_ms) : SDL_PollEvent(&e);
    while (got) {
      t = now_seconds();
      {   /* the first 40 pad events go to log.txt: shows what the sticks and buttons really send */
        static int logged = 0;
        if (logged < 40) {
          if (e.type == SDL_JOYAXISMOTION && abs(e.jaxis.value) > 16000) { w4_log("pad event: axis %d = %d", e.jaxis.axis, e.jaxis.value); logged++; }
          else if (e.type == SDL_JOYHATMOTION) { w4_log("pad event: hat %d = %d", e.jhat.hat, e.jhat.value); logged++; }
          else if (e.type == SDL_JOYBUTTONDOWN) { w4_log("pad event: button %d", e.jbutton.button); logged++; }
          else if (e.type == SDL_KEYDOWN) { w4_log("pad event: key %s", SDL_GetKeyName(e.key.keysym.sym)); logged++; }
          else if (e.type == SDL_CONTROLLERAXISMOTION && abs(e.caxis.value) > 16000) { w4_log("pad event: gc axis %d", e.caxis.axis); logged++; }
          else if (e.type == SDL_CONTROLLERBUTTONDOWN) { w4_log("pad event: gc button %d", e.cbutton.button); logged++; }
        }
      }
      switch (e.type) {
        case SDL_QUIT: g_ui.quit = true; break;
        case SDL_WINDOWEVENT: g_ui.dirty = true; break;
        case SDL_KEYDOWN: {
          if (e.key.repeat) break;
          if (e.key.keysym.sym == SDLK_ESCAPE && !handheld) { g_ui.quit = true; break; }
          int n = key_note(e.key.keysym.sym);
          if (n >= 0) synth_note(n + 12 * g_ui.octave, 0.8f, true);
          else pad_press(key_button(e.key.keysym.sym), t);
          break;
        }
        case SDL_KEYUP: {
          int n = key_note(e.key.keysym.sym);
          if (n >= 0) { if (!g_ui.hold) synth_note(n + 12 * g_ui.octave, 0.0f, false); }
          else pad_release(key_button(e.key.keysym.sym), t);
          break;
        }
        case SDL_JOYBUTTONDOWN: case SDL_JOYBUTTONUP: {
          if (g_gc) break;
          int b = e.jbutton.button < 64 ? g_map[e.jbutton.button] : -1;
          if (e.type == SDL_JOYBUTTONDOWN) pad_press(b, t); else pad_release(b, t);
          break;
        }
        case SDL_JOYAXISMOTION:
          if (g_gc) break;
          for (int k = 0; k < 4; ++k) if (g_axis_map[k] == e.jaxis.axis) stick_set(k, e.jaxis.value);
          break;
        case SDL_JOYHATMOTION: {
          if (g_gc) break;
          static int prev;
          int v = e.jhat.value;
          static const int HB[4] = { B_UP, B_RIGHT, B_DOWN, B_LEFT };
          for (int k = 0; k < 4; ++k) {
            int m = 1 << k;
            if ((v & m) && !(prev & m)) pad_press(HB[k], t);
            if (!(v & m) && (prev & m)) pad_release(HB[k], t);
          }
          prev = v;
          break;
        }
        case SDL_CONTROLLERBUTTONDOWN: case SDL_CONTROLLERBUTTONUP: {
          /* by position: right = A, bottom = B, top = X, left = Y (handheld labels) */
          int b = -1;
          switch (e.cbutton.button) {
            case SDL_CONTROLLER_BUTTON_A: b = B_B; break;
            case SDL_CONTROLLER_BUTTON_B: b = B_A; break;
            case SDL_CONTROLLER_BUTTON_X: b = B_Y; break;
            case SDL_CONTROLLER_BUTTON_Y: b = B_X; break;
            case SDL_CONTROLLER_BUTTON_BACK: b = B_SELECT; break;
            case SDL_CONTROLLER_BUTTON_START: b = B_START; break;
            case SDL_CONTROLLER_BUTTON_LEFTSTICK: b = B_L3; break;
            case SDL_CONTROLLER_BUTTON_RIGHTSTICK: b = B_R3; break;
            case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: b = B_L1; break;
            case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: b = B_R1; break;
            case SDL_CONTROLLER_BUTTON_DPAD_UP: b = B_UP; break;
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN: b = B_DOWN; break;
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT: b = B_LEFT; break;
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: b = B_RIGHT; break;
          }
          if (e.type == SDL_CONTROLLERBUTTONDOWN) pad_press(b, t); else pad_release(b, t);
          break;
        }
        case SDL_CONTROLLERAXISMOTION: {
          static int tr[2];
          if (e.caxis.axis <= SDL_CONTROLLER_AXIS_RIGHTY) { stick_set(e.caxis.axis, e.caxis.value); break; }
          int k = e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? 0 : e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT ? 1 : -1;
          if (k < 0) break;
          int on = tr[k] ? e.caxis.value > 8000 : e.caxis.value > 16000;
          if (on != tr[k]) { tr[k] = on; if (on) pad_press(k ? B_R2 : B_L2, t); else pad_release(k ? B_R2 : B_L2, t); }
          break;
        }
        case SDL_CONTROLLERDEVICEADDED:
          if (!g_gc && !native) g_gc = SDL_GameControllerOpen(e.cdevice.which);
          break;
      }
      got = SDL_PollEvent(&e);
    }
    t = now_seconds();
    pad_tick(t);
    midi_poll();
    if (const char* m = midi_switch_message()) ui_toast("%s", m);
    if (midi_switch_busy() && g_ui.mode == MODE_EDIT && g_ui.tab == TAB_SET) g_ui.dirty = true;
    static double last_tick = t;
    ui_tick(t - last_tick);
    pads_tick(t - last_tick);
    last_tick = t;
    if ((g_ui.dirty && t - last_draw >= FRAME) || (meters && t - last_draw >= METER_FRAME)) {
      double d0 = SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency();
      g_ui.dirty = false;
      ui_draw();
      ui_ms += (SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency() - d0) * 1000.0;
      ui_frames++;
      SDL_RenderPresent(r);
      last_draw = t;
    }
    if (t - ui_log_t >= 15.0) {   /* log.txt: what the screen costs on this device */
      if (ui_frames) w4_log("ui: %d frames in %.0f s, %.2f ms per frame (drawing), audio CPU %.0f %%",
                            ui_frames, t - ui_log_t, ui_ms / ui_frames, synth_cpu());
      ui_frames = 0; ui_ms = 0; ui_log_t = t;
    }
  }
  if (dev) SDL_CloseAudioDevice(dev);
  mapping_save(g_data);
  settings_save();
  SDL_Quit();
  return 0;
}
