/* wave4all bench: measures on screen how much of ONE CPU core Vital's sound engine needs for
 * a set of test patches, then plays a pad through the speaker and shows the live load.
 * Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
 *
 * Env: W4_HANDHELD=1 fullscreen; W4_RES=720x720 window size; W4_OUT=bench.txt result file;
 *      W4_SECONDS=2 audio rendered per test; W4_SHOT=x.png save the final screen and quit
 *      (use with SDL_VIDEODRIVER=dummy); W4_LIVE=0 skip the speaker test. */
#include "sound_engine.h"
#include "synth_constants.h"
#include "wavetables.h"

#include <SDL.h>
#include "stb_truetype.h"
#include "stb_image_write.h"

#include <cstdarg>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <unistd.h>
#if defined(__linux__)
#include <fcntl.h>
#endif

extern "C" const unsigned char font_semibold[], font_bold[];

/* ---- test patches ------------------------------------------------------------------- */
struct Patch { const char* name; std::vector<int> notes; std::vector<std::pair<const char*, float>> sets; };

static const std::vector<Patch> PATCHES = {
  { "Init saw, 1 note", { 60 }, {} },
  { "Init saw, 4 notes", { 48, 55, 60, 64 }, {} },
  { "Init saw, 8 notes", { 48, 52, 55, 60, 64, 67, 72, 76 }, {} },
  { "Supersaw 8 unison, 4 notes", { 48, 55, 60, 64 }, { { "osc_1_unison_voices", 8 } } },
  { "Supersaw 16 unison, 4 notes", { 48, 55, 60, 64 }, { { "osc_1_unison_voices", 16 } } },
  { "2 osc + filter, 4 notes", { 48, 55, 60, 64 }, { { "osc_2_on", 1 }, { "filter_1_on", 1 } } },
  { "Bass: 3 osc + filter + dist, 1 note", { 36 },
    { { "osc_2_on", 1 }, { "osc_3_on", 1 }, { "filter_1_on", 1 }, { "distortion_on", 1 } } },
  { "Lead: 2 osc x4 uni + delay, 1 note", { 72 },
    { { "osc_1_unison_voices", 4 }, { "osc_2_on", 1 }, { "osc_2_unison_voices", 4 }, { "delay_on", 1 } } },
  { "Pad: 2 osc x4 + filt + cho + rev, 6 n", { 48, 55, 60, 64, 67, 72 },
    { { "osc_1_unison_voices", 4 }, { "osc_2_on", 1 }, { "osc_2_unison_voices", 4 }, { "filter_1_on", 1 },
      { "chorus_on", 1 }, { "reverb_on", 1 } } },
  { "FX only: reverb + delay + chorus", { 60 }, { { "reverb_on", 1 }, { "delay_on", 1 }, { "chorus_on", 1 } } },
  { "Heavy: 3 osc x8 + 2 filt + all FX, 8 n", { 48, 52, 55, 60, 64, 67, 72, 76 },
    { { "osc_1_unison_voices", 8 }, { "osc_2_on", 1 }, { "osc_2_unison_voices", 8 }, { "osc_3_on", 1 },
      { "osc_3_unison_voices", 8 }, { "filter_1_on", 1 }, { "filter_2_on", 1 }, { "chorus_on", 1 },
      { "reverb_on", 1 }, { "delay_on", 1 }, { "distortion_on", 1 }, { "phaser_on", 1 }, { "flanger_on", 1 },
      { "compressor_on", 1 }, { "eq_on", 1 } } },
};
static const int LIVE_PATCH = 8; /* the pad */

/* ---- shared state (bench thread writes, UI reads) ------------------------------------- */
/* three ways to run the engine: 44.1 kHz 1x, 44.1 kHz 2x oversampling (Vital default), 32 kHz 1x */
static const int NCOL = 3;
static const int COL_RATE[NCOL] = { 44100, 44100, 32000 };
static const int COL_OS[NCOL] = { 0, 1, 0 };
static const char* const COL_NAME[NCOL] = { "44k 1x", "44k 2x", "32k 1x" };
struct Row { float cpu[NCOL] = { -1, -1, -1 }; };
static SDL_mutex* g_lock;
static Row g_rows[32];
static int g_current = 0;          /* test running now */
static int g_phase = 0;            /* 0 measuring, 1 live test, 2 done */
static float g_live_now = 0, g_live_max = 0;
static int g_live_over = 0;
static std::string g_status = "starting";
static int g_rss_mb = 0;
static int g_version = 0;
static FILE* g_out = nullptr;

static int env_int(const char* n, int d) { const char* v = getenv(n); return v && *v ? atoi(v) : d; }

static void out_line(const char* fmt, ...) {
  char buf[512];
  va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
  printf("%s\n", buf); fflush(stdout);
  if (g_out) { fprintf(g_out, "%s\n", buf); fflush(g_out); fsync(fileno(g_out)); }
}

static std::string read_file(const char* path) {
  FILE* f = fopen(path, "r");
  if (!f) return "";
  char buf[256] = {}; size_t n = fread(buf, 1, sizeof buf - 1, f); fclose(f);
  std::string s(buf, n);
  while (!s.empty() && (s.back() == '\n' || s.back() == ' ')) s.pop_back();
  return s;
}

static int rss_mb() {
#if defined(__linux__)
  FILE* f = fopen("/proc/self/status", "r");
  if (!f) return 0;
  char line[256]; int kb = 0;
  while (fgets(line, sizeof line, f)) if (!strncmp(line, "VmRSS:", 6)) kb = atoi(line + 6);
  fclose(f);
  return kb / 1024;
#else
  return 0;
#endif
}

static vital::SoundEngine* make_engine(const Patch& p, int oversampling, int rate) {
  vital::SoundEngine* e = new vital::SoundEngine();
  for (int o = 0; o < vital::kNumOscillators; ++o) w4_load_table(e->getWavetable(o), W4_INIT_SAW);
  vital::control_map c = e->getControls();
  c["osc_1_on"]->set(1.0f);
  c["oversampling"]->set((float)oversampling);
  for (auto& s : p.sets) c[s.first]->set(s.second);
  e->setSampleRate(rate);
  e->setBpm(120.0f);
  e->updateAllModulationSwitches();
  e->checkOversampling();  /* Vital: the host must call this, the engine does not */
  return e;
}

/* ---- the measuring thread -------------------------------------------------------------- */
static int bench_thread(void*) {
  FloatVectorOperations::disableDenormalisedNumberSupport();
  const double seconds = env_int("W4_SECONDS", 2);
  out_line("%-40s %8s %8s %8s", "patch (share of one core)", COL_NAME[0], COL_NAME[1], COL_NAME[2]);
  for (size_t i = 0; i < PATCHES.size(); ++i) {
    SDL_LockMutex(g_lock); g_current = (int)i; g_status = "measuring: " + std::string(PATCHES[i].name); ++g_version; SDL_UnlockMutex(g_lock);
    for (int os = 0; os < NCOL; ++os) {
      const int rate = COL_RATE[os];
      vital::SoundEngine* e = make_engine(PATCHES[i], COL_OS[os], rate);
      for (int n : PATCHES[i].notes) e->noteOn(n, 0.8f, 0, 0);
      long total = (long)(seconds * rate), done = 0;
      double busy = 0;
      while (done < total) {
        int n = (int)std::min<long>(vital::kMaxBufferSize, total - done);
        if (done < total * 3 / 4 && done + n >= total * 3 / 4) for (int k : PATCHES[i].notes) e->noteOff(k, 0.5f, 0, 0);
        auto t0 = std::chrono::steady_clock::now();
        e->process(n);
        busy += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        done += n;
      }
      int rss = rss_mb();
      delete e;
      SDL_LockMutex(g_lock); g_rows[i].cpu[os] = (float)(100.0 * busy / seconds); g_rss_mb = std::max(g_rss_mb, rss); ++g_version; SDL_UnlockMutex(g_lock);
    }
    out_line("%-40s %7.1f%% %7.1f%% %7.1f%%", PATCHES[i].name, g_rows[i].cpu[0], g_rows[i].cpu[1], g_rows[i].cpu[2]);
  }
  out_line("max memory (RSS) during tests: %d MB", g_rss_mb);
  SDL_LockMutex(g_lock); g_phase = 1; ++g_version; SDL_UnlockMutex(g_lock);
  return 0;
}

/* ---- live test: the pad through the speaker -------------------------------------------- */
struct Live { vital::SoundEngine* e; double budget; };
static void live_cb(void* ud, Uint8* stream, int len) {
  static bool ftz = false;
  if (!ftz) { FloatVectorOperations::disableDenormalisedNumberSupport(); ftz = true; }
  Live* l = (Live*)ud;
  float* out = (float*)stream;
  int frames = len / (int)(2 * sizeof(float));
  auto t0 = std::chrono::steady_clock::now();
  for (int done = 0; done < frames; ) {
    int n = std::min(frames - done, vital::kMaxBufferSize);
    l->e->process(n);
    const vital::mono_float* o = (const vital::mono_float*)l->e->output(0)->buffer;
    for (int i = 0; i < n; ++i) {
      out[2 * (done + i)] = 0.3f * o[vital::poly_float::kSize * i];
      out[2 * (done + i) + 1] = 0.3f * o[vital::poly_float::kSize * i + 1];
    }
    done += n;
  }
  double load = 100.0 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / (frames / 44100.0);
  SDL_LockMutex(g_lock);
  g_live_now = (float)load; g_live_max = std::max(g_live_max, (float)load);
  if (load > 90.0) ++g_live_over;
  ++g_version;
  SDL_UnlockMutex(g_lock);
}

/* ---- drawing ---------------------------------------------------------------------------- */
struct Font { stbtt_bakedchar ch[224]; float px; int y0; };
static Font g_big, g_small;
static SDL_Texture* g_atlas;
static const int AW = 1024, AH = 1024;

static void bake(SDL_Renderer* r, float scale) {
  std::vector<unsigned char> mono(AW * AH);
  g_big.px = 40 * scale; g_small.px = 27 * scale;
  int h1 = AH / 2;
  stbtt_BakeFontBitmap(font_bold, 0, g_big.px, mono.data(), AW, h1, 32, 224, g_big.ch);
  stbtt_BakeFontBitmap(font_semibold, 0, g_small.px, mono.data() + AW * h1, AW, AH - h1, 32, 224, g_small.ch);
  g_big.y0 = 0; g_small.y0 = h1;
  std::vector<Uint32> rgba(AW * AH);
  for (int i = 0; i < AW * AH; ++i) rgba[i] = 0x00FFFFFFu | ((Uint32)mono[i] << 24);
  g_atlas = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, AW, AH);
  SDL_UpdateTexture(g_atlas, nullptr, rgba.data(), AW * 4);
  SDL_SetTextureBlendMode(g_atlas, SDL_BLENDMODE_BLEND);
}

static unsigned next_cp(const char*& s) {
  unsigned char c = (unsigned char)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) return ((c & 0x1F) << 6) | ((unsigned char)*s++ & 0x3F);
  while ((*s & 0xC0) == 0x80) ++s;
  return '?';
}

static float text_w(Font& f, const char* s) {
  float w = 0;
  while (*s) { unsigned cp = next_cp(s); if (cp >= 32 && cp < 256) w += f.ch[cp - 32].xadvance; }
  return w;
}

static void text(SDL_Renderer* r, Font& f, float x, float y, SDL_Color c, const char* s) {
  SDL_SetTextureColorMod(g_atlas, c.r, c.g, c.b);
  float bx = x, by = y + f.px * 0.8f;
  int bh = (&f == &g_big) ? AH / 2 : AH - AH / 2;
  while (*s) {
    unsigned cp = next_cp(s);
    if (cp < 32 || cp >= 256) continue;
    stbtt_aligned_quad q;
    stbtt_GetBakedQuad(f.ch, AW, bh, (int)cp - 32, &bx, &by, &q, 1);
    SDL_Rect src = { (int)(q.s0 * AW), f.y0 + (int)(q.t0 * bh), (int)((q.s1 - q.s0) * AW), (int)((q.t1 - q.t0) * bh) };
    SDL_FRect dst = { q.x0, q.y0, q.x1 - q.x0, q.y1 - q.y0 };
    SDL_RenderCopyF(r, g_atlas, &src, &dst);
  }
}

static void fill(SDL_Renderer* r, float x, float y, float w, float h, SDL_Color c) {
  SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
  SDL_FRect rc = { x, y, w, h };
  SDL_RenderFillRectF(r, &rc);
}

static const SDL_Color BG = { 13, 15, 22, 255 }, PANEL = { 24, 28, 40, 255 }, TXT = { 230, 234, 242, 255 },
                       DIM = { 130, 138, 158, 255 }, ACC = { 0, 229, 255, 255 }, GOOD = { 64, 220, 120, 255 },
                       WARN = { 255, 196, 0, 255 }, BAD = { 255, 64, 96, 255 };

static SDL_Color load_col(float v) { return v < 50 ? GOOD : v < 80 ? WARN : BAD; }

static std::string g_info;

static void draw(SDL_Renderer* r, int W, int H) {
  float s = std::min(W, H) / 720.0f, ox = (W - 720 * s) / 2, oy = (H - 720 * s) / 2;
  fill(r, 0, 0, (float)W, (float)H, BG);
  SDL_LockMutex(g_lock);
  int phase = g_phase, cur = g_current, over = g_live_over;
  float now = g_live_now, mx = g_live_max;
  std::string status = g_status;
  std::vector<Row> rows(g_rows, g_rows + PATCHES.size());
  SDL_UnlockMutex(g_lock);

  float x = ox + 24 * s, y = oy + 16 * s;
  text(r, g_big, x, y, ACC, "wave4all");
  text(r, g_big, x + text_w(g_big, "wave4all ") , y, TXT, "BENCH");
  text(r, g_small, x, y + 46 * s, DIM, g_info.c_str());

  /* table */
  float ty = oy + 108 * s, rh = 38 * s;
  const float cx_[NCOL] = { ox + 440 * s, ox + 535 * s, ox + 630 * s };
  text(r, g_small, x, ty, DIM, "test sound  (% of ONE core)");
  for (int o = 0; o < NCOL; ++o) text(r, g_small, cx_[o], ty, DIM, COL_NAME[o]);
  ty += rh;
  for (size_t i = 0; i < PATCHES.size(); ++i) {
    float yy = ty + i * rh;
    if (phase == 0 && (int)i == cur) fill(r, ox + 12 * s, yy - 3 * s, 696 * s, rh - 2 * s, PANEL);
    text(r, g_small, x, yy, (int)i <= cur || phase > 0 ? TXT : DIM, PATCHES[i].name);
    for (int o = 0; o < NCOL; ++o) {
      float v = rows[i].cpu[o], cx = cx_[o];
      char b[32];
      if (v < 0) { text(r, g_small, cx, yy, DIM, (phase == 0 && (int)i == cur) ? "..." : "-"); continue; }
      fill(r, cx - 4 * s, yy + 28 * s, std::min(v, 100.0f) * 0.8f * s, 4 * s, load_col(v));
      snprintf(b, sizeof b, "%.0f %%", v);
      text(r, g_small, cx, yy, load_col(v), b);
    }
  }

  /* status / live test */
  float sy = oy + 580 * s;
  fill(r, ox + 12 * s, sy - 8 * s, 696 * s, 92 * s, PANEL);
  char b[160];
  if (phase == 0) {
    snprintf(b, sizeof b, "Measuring %d / %d  (no sound yet)", cur + 1, (int)PATCHES.size());
    text(r, g_small, x, sy, TXT, b);
    text(r, g_small, x, sy + 36 * s, DIM, status.c_str());
  } else if (phase == 1) {
    snprintf(b, sizeof b, "LIVE: pad playing on the speaker   load %.0f %%  max %.0f %%", now, mx);
    text(r, g_small, x, sy, load_col(mx), b);
    text(r, g_small, x, sy + 36 * s, DIM, "green < 50 %  yellow < 80 %  red = risk of crackles");
  } else {
    snprintf(b, sizeof b, "DONE  live max %.0f %%, %d blocks over 90 %%", mx, over);
    text(r, g_small, x, sy, over ? WARN : GOOD, b);
    text(r, g_small, x, sy + 36 * s, TXT, "Results saved to bench.txt  -  press any button to exit");
  }
  text(r, g_small, x, oy + 684 * s, DIM, "Kim Schultz · @kimschultz.jpg · kimschultz.com.br");
}

/* ---- main ------------------------------------------------------------------------------- */
int main(int, char**) {
  const char* shot = getenv("W4_SHOT");
  bool handheld = env_int("W4_HANDHELD", 0) != 0;
  const char* outp = getenv("W4_OUT");
  g_out = fopen(outp && *outp ? outp : "bench.txt", "w");
  setvbuf(stdout, nullptr, _IOLBF, 0);

  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
    out_line("SDL_Init failed: %s", SDL_GetError());
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) return 1;
  }
  g_lock = SDL_CreateMutex();

  std::string cpu_part, gov = read_file("/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor"),
              mx = read_file("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq");
  int cores = (int)sysconf(_SC_NPROCESSORS_ONLN);
  char info[200];
  snprintf(info, sizeof info, "%d cores, %s, max %s MHz, Vital engine + pffft + wave cache",
           cores, gov.empty() ? "governor ?" : gov.c_str(), mx.empty() ? "?" : std::to_string(atoi(mx.c_str()) / 1000).c_str());
  g_info = info;
  out_line("== wave4all bench == %s", info);
  out_line("driver: video %s, audio %s", SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "-",
           SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "-");

  int W = 720, H = 720;
  if (const char* res = getenv("W4_RES")) sscanf(res, "%dx%d", &W, &H);
  SDL_Window* win = nullptr;
  SDL_Renderer* r = nullptr;
  SDL_Surface* shot_s = nullptr;
  if (shot) {
    shot_s = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ABGR8888);
    r = SDL_CreateSoftwareRenderer(shot_s);
  } else {
    win = SDL_CreateWindow("wave4all bench", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H,
                           SDL_WINDOW_SHOWN | (handheld ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    if (!win) { out_line("window failed: %s", SDL_GetError()); }
    else {
      r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
      if (!r) r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
      SDL_GetRendererOutputSize(r, &W, &H);
    }
  }
  out_line("screen %dx%d", W, H);
  if (r) bake(r, std::min(W, H) / 720.0f);
  for (int i = 0; i < SDL_NumJoysticks(); ++i) {
    if (SDL_IsGameController(i)) SDL_GameControllerOpen(i); else SDL_JoystickOpen(i);
  }

  SDL_Thread* th = SDL_CreateThread(bench_thread, "bench", nullptr);
  Live live = { nullptr, 0 };
  SDL_AudioDeviceID dev = 0;
  Uint32 live_start = 0;
  bool live_wanted = env_int("W4_LIVE", shot ? 0 : 1) != 0;
  int shown = -1;
  bool quit = false;

  while (!quit) {
    SDL_Event e;
    int got = SDL_WaitEventTimeout(&e, 100);
    while (got) {
      if (e.type == SDL_QUIT) quit = true;
      if (g_phase == 2 && (e.type == SDL_KEYDOWN || e.type == SDL_JOYBUTTONDOWN || e.type == SDL_CONTROLLERBUTTONDOWN)) quit = true;
      got = SDL_PollEvent(&e);
    }
    SDL_LockMutex(g_lock); int phase = g_phase; SDL_UnlockMutex(g_lock);

    if (phase == 1 && !live.e) {
      SDL_WaitThread(th, nullptr); th = nullptr;
      if (live_wanted) {
        live.e = make_engine(PATCHES[LIVE_PATCH], 0, 44100);
        SDL_AudioSpec want = {}, have = {};
        want.freq = 44100; want.format = AUDIO_F32SYS; want.channels = 2; want.samples = 512;
        want.callback = live_cb; want.userdata = &live;
        dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (!dev) { out_line("no audio device: %s", SDL_GetError()); live_wanted = false; }
        else {
          out_line("live test: audio %d Hz, %d frames per block", have.freq, have.samples);
          for (int n : PATCHES[LIVE_PATCH].notes) live.e->noteOn(n, 0.7f, 0, 0);
          SDL_PauseAudioDevice(dev, 0);
          live_start = SDL_GetTicks();
        }
      }
      if (!live_wanted) { SDL_LockMutex(g_lock); g_phase = 2; ++g_version; SDL_UnlockMutex(g_lock); }
    }
    if (phase == 1 && dev) {
      Uint32 t = SDL_GetTicks() - live_start;
      static bool released = false;
      if (t > 6000 && !released) {
        SDL_LockAudioDevice(dev);
        for (int n : PATCHES[LIVE_PATCH].notes) live.e->noteOff(n, 0.5f, 0, 0);
        SDL_UnlockAudioDevice(dev);
        released = true;
      }
      if (t > 8000) {
        SDL_CloseAudioDevice(dev); dev = 0;
        out_line("live test (pad, 6 notes, speaker): max load %.0f %%, %d blocks over 90 %%", g_live_max, g_live_over);
        out_line("done");
        SDL_LockMutex(g_lock); g_phase = 2; ++g_version; SDL_UnlockMutex(g_lock);
      }
    }

    SDL_LockMutex(g_lock); int v = g_version; SDL_UnlockMutex(g_lock);
    if (r && v != shown) {
      shown = v;
      draw(r, W, H);
      if (shot_s) SDL_RenderFlush(r); else SDL_RenderPresent(r);
    }
    if (shot && g_phase == 2) {
      draw(r, W, H); SDL_RenderFlush(r);
      stbi_write_png(shot, W, H, 4, shot_s->pixels, shot_s->pitch);
      out_line("screenshot %s", shot);
      quit = true;
    }
  }
  if (th) SDL_WaitThread(th, nullptr);
  if (dev) SDL_CloseAudioDevice(dev);
  delete live.e;
  if (g_out) fclose(g_out);
  SDL_Quit();
  return 0;
}
