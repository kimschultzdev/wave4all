/* wave4all render / benchmark tool: drives Vital's sound engine with no UI.
 * Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
 *
 *   render [-s seconds] [-r rate] [-b block] [-o out.wav] [-n 48,55,60,64] [-t table] [-q] [name=value ...]
 *
 * Holds the notes for 75 % of the time, then releases them. name=value sets any Vital parameter
 * (real value, not 0..1), e.g. osc_1_unison_voices=8 filter_1_on=1 oversampling=0.
 * Prints peak, NaNs, render speed and the share of one CPU core the sound used. */
#include "sound_engine.h"
#include "synth_types.h"
#include "synth_constants.h"
#include "wavetables.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static void put32(FILE* f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void put16(FILE* f, uint16_t v) { fwrite(&v, 2, 1, f); }

static void write_wav(const char* path, const std::vector<int16_t>& pcm, int rate) {
  FILE* f = fopen(path, "wb");
  if (!f) { perror(path); return; }
  uint32_t bytes = (uint32_t)(pcm.size() * 2);
  fwrite("RIFF", 1, 4, f); put32(f, 36 + bytes); fwrite("WAVEfmt ", 1, 8, f);
  put32(f, 16); put16(f, 1); put16(f, 2); put32(f, rate); put32(f, rate * 4); put16(f, 4); put16(f, 16);
  fwrite("data", 1, 4, f); put32(f, bytes);
  fwrite(pcm.data(), 2, pcm.size(), f);
  fclose(f);
}

int main(int argc, char** argv) {
  double seconds = 4.0;
  int rate = 44100, block = 128;
  const char* out = nullptr;
  std::string notes = "48,55,60,64";
  bool quiet = false;
  int table = W4_INIT_SAW;
  std::vector<std::pair<std::string, float>> sets = { { "osc_1_on", 1.0f } };

  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "-s" && i + 1 < argc) seconds = atof(argv[++i]);
    else if (a == "-r" && i + 1 < argc) rate = atoi(argv[++i]);
    else if (a == "-b" && i + 1 < argc) block = atoi(argv[++i]);
    else if (a == "-o" && i + 1 < argc) out = argv[++i];
    else if (a == "-n" && i + 1 < argc) notes = argv[++i];
    else if (a == "-q") quiet = true;
    else if (a == "-t" && i + 1 < argc) table = atoi(argv[++i]);
    else if (a.find('=') != std::string::npos)
      sets.push_back({ a.substr(0, a.find('=')), (float)atof(a.c_str() + a.find('=') + 1) });
    else { fprintf(stderr, "unknown argument %s\n", argv[i]); return 2; }
  }
  if (block < 1 || block > vital::kMaxBufferSize) block = vital::kMaxBufferSize;

  vital::SoundEngine engine;
  for (int o = 0; o < vital::kNumOscillators; ++o) w4_load_table(engine.getWavetable(o), table);
  vital::control_map controls = engine.getControls();
  for (auto& s : sets) {
    auto it = controls.find(s.first);
    if (it == controls.end()) { fprintf(stderr, "no parameter called %s\n", s.first.c_str()); return 2; }
    it->second->set(s.second);
  }
  engine.setSampleRate(rate);
  engine.setBpm(120.0f);
  engine.updateAllModulationSwitches();
  engine.checkOversampling();  /* Vital: the host must call this, the engine does not */
  FloatVectorOperations::disableDenormalisedNumberSupport();

  std::vector<int> keys;
  for (const char* p = notes.c_str(); *p; ) {
    keys.push_back(atoi(p));
    while (*p && *p != ',') ++p;
    if (*p == ',') ++p;
  }

  long total = (long)(seconds * rate), release_at = total * 3 / 4, done = 0;
  std::vector<int16_t> pcm;
  if (out) pcm.reserve(total * 2);
  float peak = 0.0f;
  long nans = 0;
  int max_voices = 0;
  double busy = 0.0;

  for (size_t k = 0; k < keys.size(); ++k) engine.noteOn(keys[k], 0.8f, 0, 0);
  bool released = false;
  while (done < total) {
    int n = (int)std::min<long>(block, total - done);
    if (!released && done >= release_at) {
      for (int k : keys) engine.noteOff(k, 0.5f, 0, 0);
      released = true;
    }
    auto t0 = std::chrono::steady_clock::now();
    engine.process(n);
    busy += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    max_voices = std::max(max_voices, engine.getNumActiveVoices());

    const vital::mono_float* o = (const vital::mono_float*)engine.output(0)->buffer;
    for (int i = 0; i < n; ++i) {
      for (int c = 0; c < 2; ++c) {
        float v = o[vital::poly_float::kSize * i + c];
        if (!std::isfinite(v)) { ++nans; v = 0.0f; }
        peak = std::max(peak, std::fabs(v));
        if (out) pcm.push_back((int16_t)(std::max(-1.0f, std::min(1.0f, v)) * 32767.0f));
      }
    }
    done += n;
  }

  if (out) write_wav(out, pcm, rate);
  double speed = seconds / busy;
  if (quiet)
    printf("%.1f\n", 100.0 / speed);
  else
    printf("peak %.3f  nan %ld  voices %d  render %.1fx realtime  = %.1f %% of one core\n",
           peak, nans, max_voices, speed, 100.0 / speed);
  return nans ? 1 : 0;
}
