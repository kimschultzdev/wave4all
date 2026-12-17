/* wave4all: pad layers and the button -> action table.
 * Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
 *
 *   plain            the button's own action
 *   hold SELECT      layer 2: knob tools (big steps, modulate, default, MIDI learn, octave)
 *   hold START       layer 3: presets / settings / panic
 *   tap SELECT       PLAY <-> EDIT
 *   tap START        preset browser
 *   SELECT + START   held together for one second: quit
 *
 * Same rules as daw4all2: the layer is taken when a button goes down, every slot is mappable
 * (mapping.conf in the data folder), SELECT and START stay the layer keys. */
#include "app.h"
#include <cstdio>
#include <cstring>

const char* BNAME[B_COUNT] = { "A", "B", "X", "Y", "L1", "R1", "L2", "R2", "L3", "R3",
                               "SELECT", "START", "UP", "DOWN", "LEFT", "RIGHT" };
const char* LAYER_NAME[NLAYERS] = { "plain", "select", "start" };

#define X_KEY(id, name, rep) #id,
#define X_NAME(id, name, rep) name,
#define X_REP(id, name, rep) rep,
const char* ACT_KEY[NACT] = { ACTIONS(X_KEY) };
const char* ACT_NAME[NACT] = { ACTIONS(X_NAME) };
static const unsigned char ACT_REPEAT[NACT] = { ACTIONS(X_REP) };

int g_pad_map[NLAYERS][B_COUNT];
PadState g_pad;

static const double QUIT_HOLD = 1.0, REP_DELAY = 0.35, REP_RATE = 0.06;

void mapping_defaults(void) {
  memset(g_pad_map, 0, sizeof g_pad_map);
  int* p = g_pad_map[LAYER_PLAIN];
  p[B_A] = ACT_OK; p[B_B] = ACT_BACK; p[B_Y] = ACT_VAL_UP; p[B_X] = ACT_VAL_DOWN;
  p[B_L1] = ACT_TAB_PREV; p[B_R1] = ACT_TAB_NEXT; p[B_L2] = ACT_UNIT_PREV; p[B_R2] = ACT_UNIT_NEXT;
  p[B_L3] = ACT_MOD_ASSIGN; p[B_R3] = ACT_DEFAULT;
  p[B_UP] = ACT_UP; p[B_DOWN] = ACT_DOWN; p[B_LEFT] = ACT_LEFT; p[B_RIGHT] = ACT_RIGHT;
  int* s = g_pad_map[LAYER_SELECT];
  s[B_Y] = ACT_BIG_UP; s[B_X] = ACT_BIG_DOWN; s[B_A] = ACT_MOD_ASSIGN; s[B_B] = ACT_DEFAULT;
  s[B_L1] = ACT_MIDI_LEARN; s[B_R1] = ACT_TO_PLAY; s[B_L2] = ACT_OCT_DOWN; s[B_R2] = ACT_OCT_UP;
  s[B_UP] = ACT_BIG_UP; s[B_DOWN] = ACT_BIG_DOWN;
  int* t = g_pad_map[LAYER_START];
  t[B_A] = ACT_PRESETS; t[B_Y] = ACT_SAVE; t[B_X] = ACT_SETTINGS; t[B_B] = ACT_PANIC;
  t[B_L1] = ACT_PRESET_PREV; t[B_R1] = ACT_PRESET_NEXT; t[B_R2] = ACT_HOLD;
  t[B_UP] = ACT_OCT_UP; t[B_DOWN] = ACT_OCT_DOWN; t[B_LEFT] = ACT_KEY_DOWN; t[B_RIGHT] = ACT_KEY_UP;
  t[B_L2] = ACT_SCALE_NEXT; t[B_L3] = ACT_NOTE_MODE;
}

static void map_path(char* out, size_t n, const char* dir) { snprintf(out, n, "%s/mapping.conf", dir); }

int mapping_load(const char* dir) {
  mapping_defaults();
  char p[1100];
  map_path(p, sizeof p, dir);
  FILE* f = fopen(p, "r");
  if (!f) return -1;
  char line[256];
  while (fgets(line, sizeof line, f)) {
    char lay[32], btn[32], act[64];
    if (line[0] == '#' || sscanf(line, " %31[a-z].%31[A-Z0-9] = %63[A-Z0-9_]", lay, btn, act) != 3) continue;
    int l = -1, b = -1, a = -1;
    for (int i = 0; i < NLAYERS; ++i) if (!strcmp(LAYER_NAME[i], lay)) l = i;
    for (int i = 0; i < B_COUNT; ++i) if (!strcmp(BNAME[i], btn)) b = i;
    for (int i = 0; i < NACT; ++i) if (!strcmp(ACT_KEY[i], act)) a = i;
    if (l < 0 || b < 0 || a < 0 || b == B_SELECT || b == B_START) continue;
    g_pad_map[l][b] = a;
  }
  fclose(f);
  return 0;
}

int mapping_save(const char* dir) {
  char p[1100], tmp[1110];
  map_path(p, sizeof p, dir);
  snprintf(tmp, sizeof tmp, "%s.tmp", p);
  FILE* f = fopen(tmp, "w");
  if (!f) return -1;
  fprintf(f, "# wave4all pad mapping: layer.BUTTON = ACTION (layers: plain, select, start)\n");
  for (int l = 0; l < NLAYERS; ++l)
    for (int b = 0; b < B_COUNT; ++b)
      if (b != B_SELECT && b != B_START) fprintf(f, "%s.%s = %s\n", LAYER_NAME[l], BNAME[b], ACT_KEY[g_pad_map[l][b]]);
  bool ok = fclose(f) == 0;
  return ok && rename(tmp, p) == 0 ? 0 : -1;
}

int pad_layer(void) {
  if (g_pad.down[B_SELECT] && !g_pad.down[B_START]) return LAYER_SELECT;
  if (g_pad.down[B_START] && !g_pad.down[B_SELECT]) return LAYER_START;
  return LAYER_PLAIN;
}

void pad_press(int b, double t) {
  if (b < 0 || b >= B_COUNT || g_pad.down[b]) return;
  g_pad.down[b] = true;
  g_pad.t_down[b] = t;
  g_ui.dirty = true;
  if (b == B_SELECT || b == B_START) {
    if (g_pad.down[B_SELECT] && g_pad.down[B_START]) { g_pad.quit_t = t; g_pad.start_used = g_pad.select_used = true; }
    else if (b == B_START) g_pad.start_used = false;
    else g_pad.select_used = false;
    return;
  }
  if (g_pad.down[B_SELECT] && g_pad.down[B_START]) { g_pad.layer_at_press[b] = -1; return; }
  if (g_pad.down[B_START]) g_pad.start_used = true;
  if (g_pad.down[B_SELECT]) g_pad.select_used = true;
  int l = pad_layer();
  if (l == LAYER_PLAIN && pads_press(b, true)) { g_pad.layer_at_press[b] = -1; return; }
  /* pads on the buttons: hold SELECT to use the same buttons on the knobs (plain actions) */
  if (l == LAYER_SELECT && pads_shown() && is_pad_button(b)) l = LAYER_PLAIN;
  g_pad.layer_at_press[b] = l;
  g_pad.rep_next[b] = t + REP_DELAY;
  if (int a = g_pad_map[l][b]) do_action(a);
}

void pad_release(int b, double t) {
  (void)t;
  if (b < 0 || b >= B_COUNT || !g_pad.down[b]) return;
  g_pad.down[b] = false;
  g_ui.dirty = true;
  if (b == B_SELECT || b == B_START) g_pad.quit_t = 0;
  pads_press(b, false);
  if (b == B_START && !g_pad.start_used && !g_pad.down[B_SELECT]) do_action(ACT_PRESETS);
  if (b == B_SELECT && !g_pad.select_used && !g_pad.down[B_START]) do_action(ACT_MODE);
}

void pad_tick(double t) {
  if (g_pad.quit_t > 0 && t - g_pad.quit_t >= QUIT_HOLD) { g_pad.quit_t = 0; g_ui.quit = true; }
  for (int b = 0; b < B_COUNT; ++b) {
    if (!g_pad.down[b] || b == B_SELECT || b == B_START) continue;
    int l = g_pad.layer_at_press[b];
    if (l < 0) continue;
    int a = g_pad_map[l][b];
    if (!a || !ACT_REPEAT[a]) continue;
    while (t >= g_pad.rep_next[b]) { do_action(a); g_pad.rep_next[b] += REP_RATE; }
  }
}
