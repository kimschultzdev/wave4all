/* wave4all: preset list, save / load / delete, and the on-screen keyboard for names.
 * Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
 *
 * Where presets come from:
 *   MY PRESETS   <data>/presets/*.w4p        (saved on the device; can be overwritten / deleted)
 *   STARTER      <app>/presets/*.w4p         (shipped with wave4all, read-only)
 *   .VITAL       <data>/presets/*.vital      (your own Vital presets copied over; wavetables not read yet)
 * Settings > PRESETS: A loads, Y / X load the next / previous one (fast browsing while playing),
 * SAVE overwrites your preset, SAVE AS NEW opens the keyboard. In PLAY: tap START = this page,
 * START + L1 / R1 = previous / next preset, START + Y = save. */
#include "app.h"
#include "ui.h"
#include <algorithm>
#include <dirent.h>
#include <sys/stat.h>
#include <cstring>
#include <vector>

struct Preset { std::string name, path; int kind, cat; };

const char* CAT_NAME[NCATS] = { "BASS", "LEAD", "PAD", "KEYS", "PLUCK", "SEQUENCE", "PERCUSSION", "SFX", "EXPERIMENT", "TEMPLATE" };
const char* CAT_FILE[NCATS] = { "Bass", "Lead", "Pad", "Keys", "Pluck", "Sequence", "Percussion", "SFX", "Experiment", "Template" };
int cat_of(const std::string& s) {
  for (int i = 0; i < NCATS; ++i) if (!strcasecmp(s.c_str(), CAT_FILE[i])) return i;
  return NCATS;
}

/* the category is near the top of the file (JSON keys are sorted): read only the first 16 KB */
static int file_cat(const std::string& path) {
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) return NCATS;
  char b[16384];
  size_t n = fread(b, 1, sizeof b - 1, f);
  fclose(f);
  b[n] = 0;
  const char* p = strstr(b, "\"preset_style\"");
  if (!p) return NCATS;
  p += 14;
  while (*p == ' ' || *p == ':') ++p;
  if (*p++ != '"') return NCATS;
  const char* e = strchr(p, '"');
  return e ? cat_of(std::string(p, e)) : NCATS;
}
enum { K_MINE, K_STARTER, K_VITAL };
static const char* KIND_NAME[] = { "MY PRESETS", "STARTER", ".VITAL FILE" };
static std::vector<Preset> g_list;
static std::vector<int> g_view;           /* the list as shown: only the chosen category */
static int g_filter = -1;                 /* -1 ALL, 0..NCATS-1, NCATS = no category */
static std::string g_cur_path;
static std::string g_mine_dir, g_starter_dir;

static bool ends_with(const std::string& s, const char* e) {
  size_t n = strlen(e);
  if (s.size() < n) return false;
  for (size_t i = 0; i < n; ++i) if (tolower((unsigned char)s[s.size() - n + i]) != e[i]) return false;
  return true;
}

static void scan_dir(const std::string& dir, int kind_w4p, bool vital_too) {
  DIR* d = opendir(dir.c_str());
  if (!d) return;
  while (struct dirent* e = readdir(d)) {
    std::string f = e->d_name;
    if (f[0] == '.') continue;
    int kind = ends_with(f, ".w4p") ? kind_w4p : vital_too && ends_with(f, ".vital") ? K_VITAL : -1;
    if (kind < 0) continue;
    std::string path = dir + "/" + f;
    g_list.push_back({ f.substr(0, f.rfind('.')), path, kind, file_cat(path) });
  }
  closedir(d);
}

void presets_scan(void) {
  if (g_mine_dir.empty()) {
    g_mine_dir = std::string(w4_data_dir()) + "/presets";
    mkdir(g_mine_dir.c_str(), 0755);
    const char* s = getenv("W4_STARTER_PRESETS");
    if (s && *s) g_starter_dir = s;
    else { char* b = SDL_GetBasePath(); g_starter_dir = std::string(b ? b : "./") + "presets"; SDL_free(b); }
  }
  g_list.clear();
  scan_dir(g_mine_dir, K_MINE, true);
  scan_dir(g_starter_dir, K_STARTER, false);
  std::sort(g_list.begin(), g_list.end(), [](const Preset& a, const Preset& b) {
    if (a.kind != b.kind) return a.kind < b.kind;
    if (a.kind == K_STARTER && (a.name == "INIT") != (b.name == "INIT")) return a.name == "INIT";   /* INIT first */
    if (a.cat != b.cat) return a.cat < b.cat;     /* then grouped: BASS, LEAD, PAD ... (Y/X browses one kind) */
    return strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
  });
  g_view.clear();
  for (int i = 0; i < (int)g_list.size(); ++i)
    if (g_filter < 0 || g_list[i].cat == g_filter) g_view.push_back(i);
}

static int counted(int cat) { int n = 0; for (auto& p : g_list) if (cat < 0 || p.cat == cat) n++; return n; }

const char* presets_filter_name(void) {
  static char b[48];
  snprintf(b, sizeof b, "%s  (%d)", g_filter < 0 ? "ALL" : g_filter == NCATS ? "NO CATEGORY" : CAT_NAME[g_filter], counted(g_filter));
  return b;
}

void presets_filter_step(int d) {     /* skips categories with nothing in them */
  for (int k = 0; k < NCATS + 2; ++k) {
    g_filter = (g_filter + 1 + d + NCATS + 2) % (NCATS + 2) - 1;
    if (g_filter < 0 || counted(g_filter) > 0) break;
  }
  presets_scan();
  g_ui.dirty = true;
}

void presets_style_step(int d) {
  int c = cat_of(g_ui.preset_style);
  c = (c + d + NCATS + 1) % (NCATS + 1);
  g_ui.preset_style = c < NCATS ? CAT_FILE[c] : "";
  g_ui.preset_changed = true;
  g_ui.dirty = true;
}

/* i = position in the view (the filtered list) */
static Preset* at(int i) { return i >= 0 && i < (int)g_view.size() ? &g_list[g_view[i]] : nullptr; }
int preset_count(void) { return (int)g_view.size(); }
const char* preset_name_at(int i) { return at(i) ? at(i)->name.c_str() : ""; }
const char* preset_kind_at(int i) {
  static char b[48];
  Preset* p = at(i);
  if (!p) return "";
  if (p->cat < NCATS) snprintf(b, sizeof b, "%s \xC2\xB7 %s", CAT_NAME[p->cat], KIND_NAME[p->kind]);
  else snprintf(b, sizeof b, "%s", KIND_NAME[p->kind]);
  return b;
}
bool preset_is_current(int i) { return at(i) && at(i)->path == g_cur_path; }
const char* preset_current_path(void) { return g_cur_path.c_str(); }

int preset_current_index(void) {
  for (int i = 0; i < (int)g_view.size(); ++i) if (g_list[g_view[i]].path == g_cur_path) return i;
  return -1;
}

static bool current_is_mine(void) {
  for (auto& p : g_list) if (p.path == g_cur_path) return p.kind == K_MINE;
  return false;
}

static bool load_entry(const Preset& e) {
  pads_all_off();
  std::string name = e.name, note;
  bool ok = synth_preset_load(e.path.c_str(), &name, &g_ui.preset_style, g_ui.quick, NQUICK, &note);
  g_ui.preset_name = e.kind == K_MINE ? e.name : name;
  g_cur_path = e.path;
  g_ui.preset_changed = false;
  settings_save();
  if (!note.empty()) ui_toast("%s: %s", g_ui.preset_name.c_str(), note.c_str());
  else ui_toast("%s", g_ui.preset_name.c_str());
  return ok;
}

bool preset_load(int i) {
  if (!at(i)) return false;
  return load_entry(*at(i));
}

bool preset_load_path(const char* path) {   /* at start: the last preset used */
  presets_scan();
  for (auto& e : g_list)
    if (e.path == path) { bool ok = load_entry(e); g_ui.toast[0] = 0; return ok; }
  return false;
}

void preset_step(int d) {
  if (g_list.empty()) presets_scan();
  int n = (int)g_list.size();
  if (!n) { ui_toast("No presets yet"); return; }
  int i = preset_current_index();
  i = i < 0 ? (d > 0 ? 0 : n - 1) : ((i + d) % n + n) % n;
  preset_load(i);
}

/* name -> file name: letters, digits, space - _ . only */
static std::string file_name(const std::string& n) {
  std::string f;
  for (char c : n) if (isalnum((unsigned char)c) || c == ' ' || c == '-' || c == '_' || c == '.' || c == '#') f += c;
  while (!f.empty() && (f.back() == ' ' || f.back() == '.')) f.pop_back();
  while (!f.empty() && f[0] == ' ') f.erase(0, 1);
  return f;
}

static bool save_as(const std::string& name) {
  std::string f = file_name(name);
  if (f.empty()) { ui_toast("Give the preset a name"); return false; }
  if (g_mine_dir.empty()) presets_scan();
  std::string path = g_mine_dir + "/" + f + ".w4p";
  if (!synth_preset_save(path.c_str(), f.c_str(), g_ui.preset_style.c_str(), g_ui.quick, NQUICK)) { ui_toast("Could not save %s", f.c_str()); return false; }
  g_cur_path = path;
  g_ui.preset_name = f;
  g_ui.preset_changed = false;
  presets_scan();
  settings_save();
  ui_toast("Saved %s", f.c_str());
  return true;
}

static bool mine_exists(const std::string& name) {
  std::string f = file_name(name);
  for (auto& p : g_list) if (p.kind == K_MINE && !strcasecmp(p.name.c_str(), f.c_str())) return true;
  return false;
}

/* ---- on-screen keyboard -------------------------------------------------------------------------- */
static const char* KB_ROWS[4] = { "1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM_.#" };
static const char* KB_KEYS[4] = { "SPACE", "DELETE", "CANCEL", "SAVE" };
struct Kb { bool open; std::string text; int r, c; bool confirm; };
static Kb g_kb;

bool kb_open(void) { return g_kb.open; }

static void kb_start(const std::string& name) {
  g_kb.open = true; g_kb.text = name.substr(0, 28); g_kb.r = 1; g_kb.c = 0; g_kb.confirm = false;
  g_ui.dirty = true;
}

static void kb_done(void) {
  if (mine_exists(g_kb.text) && !g_kb.confirm) {
    g_kb.confirm = true;
    ui_toast("%s exists: SAVE again to replace it", file_name(g_kb.text).c_str());
    return;
  }
  if (save_as(g_kb.text)) g_kb.open = false;
}

static void kb_key(void) {
  g_kb.confirm = false;
  if (g_kb.r < 4) {
    if (g_kb.text.size() < 28) g_kb.text += KB_ROWS[g_kb.r][g_kb.c];
    return;
  }
  int k = g_kb.c * 4 / 10;
  if (k == 0 && g_kb.text.size() < 28) g_kb.text += ' ';
  else if (k == 1 && !g_kb.text.empty()) g_kb.text.pop_back();
  else if (k == 2) g_kb.open = false;
  else if (k == 3) kb_done();
}

/* actions while the keyboard is open: d-pad moves, A types, B deletes (on empty: cancel), Y saves, X space */
void kb_action(int a) {
  g_ui.dirty = true;
  switch (a) {
    case ACT_UP: g_kb.r = (g_kb.r + 4) % 5; break;
    case ACT_DOWN: g_kb.r = (g_kb.r + 1) % 5; break;
    /* the bottom row has 4 wide keys: key k sits over columns k*10/4 .. */
    case ACT_LEFT: g_kb.c = g_kb.r == 4 ? ((g_kb.c * 4 / 10 + 3) % 4) * 10 / 4 + 1 : (g_kb.c + 9) % 10; break;
    case ACT_RIGHT: g_kb.c = g_kb.r == 4 ? ((g_kb.c * 4 / 10 + 1) % 4) * 10 / 4 + 1 : (g_kb.c + 1) % 10; break;
    case ACT_OK: kb_key(); break;
    case ACT_BACK: if (g_kb.text.empty()) g_kb.open = false; else { g_kb.text.pop_back(); g_kb.confirm = false; } break;
    case ACT_VAL_UP: case ACT_SAVE: kb_done(); break;
    case ACT_VAL_DOWN: if (g_kb.text.size() < 28) g_kb.text += ' '; break;
    default: break;
  }
}

void kb_draw(void) {
  if (!g_kb.open) return;
  int u = g_lay.u, W = g_lay.W, H = g_lay.H;
  fill(0, 0, W, H, SDL_Color{ 0, 0, 0, 150 });
  float w = std::min((float)W - u * 2, u * 34.0f), kh = std::max(font_h(FT_BODY) * 1.8f, u * 2.4f);
  float h = u * 0.6f + font_h(FT_SMALL) * 1.3f + kh * 6 + u * 1.6f, x = (W - w) / 2, y = (H - h) / 2;
  panel(x, y, w, h, TH.panel, u * 0.6f);
  frame(x, y, w, h, TH.acc3, 2);
  text(FT_SMALL, x + u, y + u * 0.6f, TH.dim, "PRESET NAME");
  float fy = y + u * 0.6f + font_h(FT_SMALL) * 1.3f;
  panel(x + u, fy, w - u * 2, kh, TH.bg, u * 0.3f);
  std::string t = g_kb.text + "_";
  text_fit(FT_BIG, x + u * 1.5f, fy + (kh - font_h(FT_BIG)) / 2, TH.text, t.c_str(), w - u * 3, 0);
  float ky = fy + kh + u * 0.6f, cw = (w - u * 2) / 10;
  for (int r = 0; r < 4; ++r)
    for (int c = 0; c < 10; ++c) {
      bool on = g_kb.r == r && g_kb.c == c;
      float kx = x + u + c * cw, yy = ky + r * kh;
      panel(kx + 2, yy + 2, cw - 4, kh - 4, on ? TH.acc3 : TH.panel2, u * 0.3f);
      char s[8] = { KB_ROWS[r][c], 0 };
      text_c(FT_BODY, kx + cw / 2, yy + (kh - font_h(FT_BODY)) / 2, on ? TH.bg : TH.text, s);
    }
  float bw = (w - u * 2) / 4, by = ky + 4 * kh;
  for (int k = 0; k < 4; ++k) {
    bool on = g_kb.r == 4 && g_kb.c * 4 / 10 == k;
    panel(x + u + k * bw + 2, by + 2, bw - 4, kh - 4, on ? TH.acc3 : TH.panel2, u * 0.3f);
    text_c(FT_BODY, x + u + k * bw + bw / 2, by + (kh - font_h(FT_BODY)) / 2, on ? TH.bg : k == 3 ? TH.acc : TH.text, KB_KEYS[k]);
  }
}

/* ---- the PRESETS page rows: 0 SAVE, 1 SAVE AS NEW, 2.. the list ---------------------------------------- */
void presets_ok(int row) {
  if (row == 0) {
    if (current_is_mine()) save_as(g_ui.preset_name);
    else kb_start(g_ui.preset_name == "INIT" ? "MY SOUND" : g_ui.preset_name);
  } else if (row == 1) kb_start(g_ui.preset_name == "INIT" ? "MY SOUND" : g_ui.preset_name);
  else if (row == 2) presets_style_step(1);
  else if (row == 3) presets_filter_step(1);
  else preset_load(row - PRESET_ROW0);
}

void presets_save_key(void) {   /* START + Y anywhere */
  if (current_is_mine()) save_as(g_ui.preset_name);
  else { g_ui.mode = MODE_EDIT; g_ui.tab = TAB_SET; g_ui.set_page = SET_PRESETS; g_ui.set_sel = 1; kb_start(g_ui.preset_name == "INIT" ? "MY SOUND" : g_ui.preset_name); }
}

/* SELECT + B on one of my presets: press twice to delete */
void presets_delete(int row) {
  static int armed = -1;
  static double t = 0;
  int i = row - PRESET_ROW0;
  Preset* p = at(i);
  if (!p) return;
  if (p->kind != K_MINE) { ui_toast("Only your own presets can be deleted"); return; }
  if (armed != i || now_seconds() - t > 3) { armed = i; t = now_seconds(); ui_toast("Delete %s? SELECT + B again", p->name.c_str()); return; }
  armed = -1;
  std::string name = p->name;
  if (remove(p->path.c_str()) == 0) {
    ui_toast("Deleted %s", name.c_str());
    if (p->path == g_cur_path) { g_cur_path.clear(); g_ui.preset_changed = true; }
    presets_scan();
  } else ui_toast("Could not delete %s", name.c_str());
}
