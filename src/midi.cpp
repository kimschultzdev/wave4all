/* wave4all: MIDI in / out (Linux: raw /dev/snd/midiC*D* devices, no ALSA library).
 * Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
 *
 * In: notes, velocity, sustain (CC 64), mod wheel (CC 1), pitch bend -> the synth.
 * Out: the four stick axes as CC 16-19 (channel 1), so a computer DAW (Ableton ...) can map them
 *      when the R36 is connected as a USB MIDI device (see "wave4all USB MIDI.sh").
 * A reader thread waits on the devices and re-scans every 2 s, so a keyboard plugged in later, or
 * the USB-gadget port that appears after the cable goes in, is found without a restart. It hands
 * messages to the main loop through a lock-free ring + an SDL event (the synth queue has one writer). */
#include "app.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <cstdlib>
#include <unistd.h>

static const int RQ = 1024;
static uint32_t g_ring[RQ];
static std::atomic<int> g_rh(0), g_rt(0);
static std::atomic<int> g_ndev(0);
static char g_names[256];
static Uint32 g_ev = (Uint32)-1;

#if defined(__linux__)
#include <fcntl.h>
#include <glob.h>
#include <poll.h>
#include <unistd.h>
#include <thread>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define MAXDEV 8
static int g_fd[MAXDEV];
static std::string g_path[MAXDEV];
static int g_nfd;
static std::atomic<bool> g_run(false);
static int g_wake[2] = { -1, -1 };                 /* main loop -> reader: something to send */
static uint32_t g_out[RQ];
static std::atomic<int> g_oh(0), g_ot(0);

/* "/dev/snd/midiC2D0" -> what it is: USB (computer), WiFi, or the device's own name */
static std::string port_label(const std::string& path) {
  int card = atoi(path.c_str() + 15);
  char f[64], id[64] = "";
  snprintf(f, sizeof f, "/proc/asound/card%d/id", card);
  if (FILE* fp = fopen(f, "r")) { if (fgets(id, sizeof id, fp)) id[strcspn(id, "\n")] = 0; fclose(fp); }
  if (!strncmp(id, "R36MIDI", 7)) return "USB (computer)";
  if (!strncmp(id, "VirMIDI", 7)) return "WiFi";
  return id[0] ? id : path.substr(9);
}

static void rescan(void) {
  glob_t g;
  if (glob("/dev/snd/midiC*D*", 0, nullptr, &g) != 0) return;
  for (size_t i = 0; i < g.gl_pathc && g_nfd < MAXDEV; ++i) {
    bool have = false;
    for (int k = 0; k < g_nfd; ++k) if (g_path[k] == g.gl_pathv[i]) have = true;
    if (have) continue;
    int fd = open(g.gl_pathv[i], O_RDWR | O_NONBLOCK);
    if (fd < 0) fd = open(g.gl_pathv[i], O_RDONLY | O_NONBLOCK);
    if (fd < 0) continue;
    g_fd[g_nfd] = fd; g_path[g_nfd] = g.gl_pathv[i]; g_nfd++;
    w4_log("midi: %s", g.gl_pathv[i]);
  }
  globfree(&g);
  std::string n;
  for (int k = 0; k < g_nfd; ++k) n += (k ? ", " : "") + port_label(g_path[k]);
  snprintf(g_names, sizeof g_names, "%s", n.c_str());
  g_ndev.store(g_nfd);
}

static void push(uint32_t m) {
  int h = g_rh.load(std::memory_order_relaxed), n = (h + 1) % RQ;
  if (n == g_rt.load(std::memory_order_acquire)) return;
  g_ring[h] = m;
  g_rh.store(n, std::memory_order_release);
}

static void reader(void) {
  uint8_t st[MAXDEV] = {}, d[MAXDEV][2];
  int dn[MAXDEV] = {};
  double last_scan = 0;
  while (g_run.load()) {
    double t = SDL_GetTicks() / 1000.0;
    if (t - last_scan > 2.0) { rescan(); last_scan = t; }
    struct pollfd p[MAXDEV + 1];
    for (int k = 0; k < g_nfd; ++k) { p[k].fd = g_fd[k]; p[k].events = POLLIN; p[k].revents = 0; }
    p[g_nfd].fd = g_wake[0]; p[g_nfd].events = POLLIN; p[g_nfd].revents = 0;
    if (poll(p, g_nfd + 1, 250) <= 0) continue;
    if (p[g_nfd].revents & POLLIN) {             /* send what the main loop queued, to every device */
      uint8_t junk[64];
      while (read(g_wake[0], junk, sizeof junk) > 0) {}
      int ot = g_ot.load(std::memory_order_relaxed);
      while (ot != g_oh.load(std::memory_order_acquire)) {
        uint8_t m[3] = { (uint8_t)g_out[ot], (uint8_t)(g_out[ot] >> 8), (uint8_t)(g_out[ot] >> 16) };
        for (int k = 0; k < g_nfd; ++k) if (write(g_fd[k], m, 3) < 0) {}
        ot = (ot + 1) % RQ;
      }
      g_ot.store(ot, std::memory_order_release);
    }
    bool any = false;
    for (int k = 0; k < g_nfd; ++k) {
      if (p[k].revents & (POLLERR | POLLHUP | POLLNVAL)) {   /* unplugged: drop it, the scan finds it again */
        close(g_fd[k]);
        w4_log("midi: %s gone", g_path[k].c_str());
        g_fd[k] = g_fd[g_nfd - 1]; g_path[k] = g_path[g_nfd - 1]; st[k] = st[g_nfd - 1]; dn[k] = 0; --g_nfd; --k;
        g_ndev.store(g_nfd);
        continue;
      }
      if (!(p[k].revents & POLLIN)) continue;
      uint8_t buf[256];
      int n = (int)read(g_fd[k], buf, sizeof buf);
      for (int i = 0; i < n; ++i) {
        uint8_t b = buf[i];
        if (b >= 0xF8) continue;                         /* clock / active sensing */
        if (b & 0x80) { st[k] = b < 0xF0 ? b : 0; dn[k] = 0; continue; }
        if (!st[k]) continue;
        d[k][dn[k]++] = b;
        int need = (st[k] & 0xF0) == 0xC0 || (st[k] & 0xF0) == 0xD0 ? 1 : 2;
        if (dn[k] < need) continue;
        push((uint32_t)st[k] | (uint32_t)d[k][0] << 8 | (uint32_t)(need > 1 ? d[k][1] : 0) << 16);
        dn[k] = 0;                                       /* running status */
        any = true;
      }
    }
    if (any && g_ev != (Uint32)-1) {
      SDL_Event e = {};
      e.type = g_ev;
      SDL_PushEvent(&e);                                  /* wakes the main loop right away */
    }
  }
}

void midi_init(void) {
  g_ev = SDL_RegisterEvents(1);
  if (pipe(g_wake) == 0) { fcntl(g_wake[0], F_SETFL, O_NONBLOCK); fcntl(g_wake[1], F_SETFL, O_NONBLOCK); }
  rescan();
  g_run = true;
  std::thread(reader).detach();
}

void midi_send(uint8_t a, uint8_t b, uint8_t c) {   /* main loop only */
  if (g_wake[1] < 0 || !g_ndev.load()) return;
  int h = g_oh.load(std::memory_order_relaxed), n = (h + 1) % RQ;
  if (n == g_ot.load(std::memory_order_acquire)) return;
  g_out[h] = (uint32_t)a | (uint32_t)b << 8 | (uint32_t)c << 16;
  g_oh.store(n, std::memory_order_release);
  uint8_t one = 1;
  if (write(g_wake[1], &one, 1) < 0) {}
}
#else
void midi_init(void) { g_ev = SDL_RegisterEvents(1); }
void midi_send(uint8_t, uint8_t, uint8_t) {}
#endif

/* ---- USB MIDI / WiFi MIDI switches (the R36's r36midi scripts, AURKNIX) --------------------
 * The launcher sets W4_R36MIDI to ports/r36midi. Scripts run in a thread (USB can take ~40 s:
 * it waits for the 5 V output to switch off); their last line comes back as a toast. */
static std::atomic<int> g_busy(0);
static char g_msg[256];
static std::atomic<bool> g_msg_new(false);

static const char* r36midi_dir(void) { const char* d = getenv("W4_R36MIDI"); return d && *d ? d : nullptr; }

bool midi_switch_available(void) {
#if defined(__linux__)
  const char* d = r36midi_dir();
  if (!d) return false;
  std::string a = std::string(d) + "/usbmidi.sh";
  return access(a.c_str(), X_OK) == 0 || access(a.c_str(), R_OK) == 0;
#else
  return false;
#endif
}

bool midi_usb_on(void) {
  FILE* f = fopen("/sys/kernel/config/usb_gadget/r36midi/UDC", "r");
  if (!f) return false;
  char b[64] = "";
  bool on = fgets(b, sizeof b, f) && b[0] > ' ';
  fclose(f);
  return on;
}

bool midi_wifi_on(void) {
  FILE* f = fopen("/var/run/rtpmidid/rtpmidid.pid", "r");
  if (!f) return false;
  int pid = 0;
  bool ok = fscanf(f, "%d", &pid) == 1 && pid > 0;
  fclose(f);
  if (!ok) return false;
  char p[64];
  snprintf(p, sizeof p, "/proc/%d", pid);
  FILE* q = fopen(p, "r");
  if (q) fclose(q);
  return q != nullptr;
}

bool midi_switch_busy(void) { return g_busy.load() != 0; }

void midi_switch(int which, bool on) {   /* which: 0 = USB, 1 = WiFi */
#if defined(__linux__)
  const char* d = r36midi_dir();
  if (!d || g_busy.load()) return;
  g_busy = which + 1;
  std::string cmd = "sh '" + std::string(d) + (which ? "/wifimidi.sh' " : "/usbmidi.sh' ") + (on ? "on" : "off") + " 2>&1";
  std::thread([cmd]() {
    char line[256] = "", last[256] = "";
    if (FILE* p = popen(cmd.c_str(), "r")) {
      while (fgets(line, sizeof line, p)) { line[strcspn(line, "\n")] = 0; if (line[0]) snprintf(last, sizeof last, "%s", line); }
      pclose(p);
    }
    /* the script's own line starts with a time stamp: "2026-12-09 01:54:54 WiFi MIDI OFF" */
    const char* m = last;
    if (strlen(m) > 20 && m[4] == '-' && m[13] == ':') m += 20;
    snprintf(g_msg, sizeof g_msg, "%s", m);
    w4_log("r36midi: %s", last);
    g_msg_new = true;
    g_busy = 0;
    if (g_ev != (Uint32)-1) { SDL_Event e = {}; e.type = g_ev; SDL_PushEvent(&e); }
  }).detach();
#else
  (void)which; (void)on;
#endif
}

/* new script result (once), else nullptr */
const char* midi_switch_message(void) { return g_msg_new.exchange(false) ? g_msg : nullptr; }

/* "Aurknix  192.168.0.65" for the WiFi row */
const char* midi_net_name(void) {
  static char b[96];
  char host[64] = "?";
  gethostname(host, sizeof host);
  std::string ip = "no WiFi";
#if defined(__linux__)
  struct ifaddrs* ifs = nullptr;
  if (getifaddrs(&ifs) == 0) {
    for (struct ifaddrs* i = ifs; i; i = i->ifa_next)
      if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && strcmp(i->ifa_name, "lo")) {
        char a[32];
        inet_ntop(AF_INET, &((struct sockaddr_in*)i->ifa_addr)->sin_addr, a, sizeof a);
        ip = a;
        if (!strncmp(i->ifa_name, "wlan", 4)) break;
      }
    freeifaddrs(ifs);
  }
#endif
  snprintf(b, sizeof b, "%s  %s", host, ip.c_str());
  return b;
}

int midi_count(void) { return g_ndev.load(); }
const char* midi_names(void) { return g_ndev.load() ? g_names : "none"; }
Uint32 midi_event_type(void) { return g_ev; }

static bool g_sustain;
static bool g_sus_held[128];

/* main loop: apply what the reader thread received */
void midi_poll(void) {
  int t = g_rt.load(std::memory_order_relaxed);
  while (t != g_rh.load(std::memory_order_acquire)) {
    uint32_t m = g_ring[t];
    t = (t + 1) % RQ;
    int st = m & 0xF0, d1 = (m >> 8) & 0x7F, d2 = (m >> 16) & 0x7F;
    if (st == 0x90 && d2 > 0) { synth_note(d1, d2 / 127.0f, true); g_sus_held[d1] = false; }
    else if (st == 0x80 || st == 0x90) {
      if (g_sustain || g_ui.hold) g_sus_held[d1] = true;
      else synth_note(d1, 0, false);
    } else if (st == 0xB0 && d1 == 64) {
      g_sustain = d2 >= 64;
      if (!g_sustain) for (int n = 0; n < 128; ++n) if (g_sus_held[n]) { synth_note(n, 0, false); g_sus_held[n] = false; }
    } else if (st == 0xB0 && d1 == 1) synth_set("mod_wheel", d2 / 127.0f);
    else if (st == 0xB0 && (d1 == 120 || d1 == 123)) synth_panic();
    else if (st == 0xE0) synth_set("pitch_wheel", ((d1 | d2 << 7) - 8192) / 8192.0f);
  }
  g_rt.store(t, std::memory_order_release);
}

/* sticks -> CC 16-19 on channel 1, only when the value changes (0..127) */
void midi_stick_out(int axis, float v) {
  static int last[4] = { -1, -1, -1, -1 };
  if (axis < 0 || axis > 3) return;
  int c = (int)((v + 1.0f) * 63.5f + 0.5f);
  c = c < 0 ? 0 : c > 127 ? 127 : c;
  if (c == last[axis]) return;
  last[axis] = c;
  midi_send(0xB0, (uint8_t)(16 + axis), (uint8_t)c);
}
