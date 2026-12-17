/* wave4all: Ableton Link -- shared tempo + beat with Ableton Live and other Link apps on the same WiFi.
 * Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
 * Ableton Link: github.com/Ableton/link, GPL-2.0-or-later (third_party/link); asio: Boost licence.
 *
 * Off by default (Settings > MIDI). The Link object (and its network threads) is only made the first
 * time Link is switched on. The audio thread reads the session with captureAudioSessionState()
 * (no locks, no allocation, as Link's docs require); tempo changes from wave4all go through the
 * app session state on the UI thread. */
#include "app.h"
#include <atomic>
#include <chrono>

#if defined(W4_LINK)
#include <ableton/Link.hpp>

static ableton::Link* g_link;
static std::atomic<ableton::Link*> g_link_audio(nullptr);   /* published once made */

void link_enable(bool on) {
  if (on && !g_link) {
    g_link = new ableton::Link(g_ui.bpm);
    g_link_audio.store(g_link);
  }
  if (g_link) g_link->enable(on);
}

bool link_enabled(void) { return g_link && g_link->isEnabled(); }
int  link_peers(void) { return g_link && g_link->isEnabled() ? (int)g_link->numPeers() : 0; }

double link_tempo(void) {
  if (!link_enabled()) return g_ui.bpm;
  return g_link->captureAppSessionState().tempo();
}

void link_set_tempo(double bpm) {
  if (!link_enabled()) return;
  auto s = g_link->captureAppSessionState();
  s.setTempo(bpm, g_link->clock().micros());
  g_link->commitAppSessionState(s);
}

/* audio thread: the beat (quantum 4 = one bar) at the moment this block reaches the speaker */
bool link_audio_beat(double latency_s, double* beat, double* bpm) {
  ableton::Link* l = g_link_audio.load(std::memory_order_acquire);
  if (!l || !l->isEnabled()) return false;
  auto s = l->captureAudioSessionState();
  auto t = l->clock().micros() + std::chrono::microseconds((long long)(latency_s * 1e6));
  *bpm = s.tempo();
  *beat = s.beatAtTime(t, 4.0);
  return true;
}
#else
void link_enable(bool) {}
bool link_enabled(void) { return false; }
int  link_peers(void) { return 0; }
double link_tempo(void) { return g_ui.bpm; }
void link_set_tempo(double) {}
bool link_audio_beat(double, double*, double*) { return false; }
#endif
