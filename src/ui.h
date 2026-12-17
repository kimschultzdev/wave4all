/* wave4all: drawing helpers shared by the screens. Kim Schultz -- GPL-3.0-or-later */
#pragma once
#include "app.h"

enum { FT_SMALL, FT_BODY, FT_BIG, FT_TITLE, NFONTS };

enum { STYLE_FLAT, STYLE_BEVEL, STYLE_GLOSS };
struct Theme {
  const char* name;
  int style;
  SDL_Color bg, bg2, panel, panel2, text, dim, acc, acc2, acc3, good, bad;
  SDL_Color bar, bar_text, bar_dim, bar_acc;   /* top bar */
};
enum { THEME_NEON, THEME_GRAPHITE, THEME_DESKTOP95, THEME_AERO, NTHEMES };
extern Theme TH;
extern const Theme THEMES[NTHEMES];
void theme_set(int t);
void background(void);
extern SDL_Renderer* R;

float text_w(int f, const char* s);
float font_h(int f);
void  text(int f, float x, float y, SDL_Color c, const char* s);
void  textf(int f, float x, float y, SDL_Color c, const char* fmt, ...);
void  text_c(int f, float cx, float y, SDL_Color c, const char* s);
void  text_r(int f, float rx, float y, SDL_Color c, const char* s);
void  text_fit(int f, float x, float y, SDL_Color c, const char* s, float maxw, int align /* 0 left 1 centre 2 right */);

SDL_Color alpha(SDL_Color c, int a);
SDL_Color mix(SDL_Color a, SDL_Color b, float t);
void fill(float x, float y, float w, float h, SDL_Color c);
void frame(float x, float y, float w, float h, SDL_Color c, float t);
void panel(float x, float y, float w, float h, SDL_Color c, float radius);
void line(float x0, float y0, float x1, float y1, SDL_Color c, float t);
void polyline(const float* xs, const float* ys, int n, SDL_Color c, float t);
void area(const float* xs, const float* ys, int n, float base, SDL_Color c);
void disc(float cx, float cy, float r, SDL_Color c);
void arc(float cx, float cy, float r, float a0, float a1, SDL_Color c, float t);

void  knob(float x, float y, float w, float h, const char* param, const char* label, bool sel, float mod);
void  chooser(float x, float y, float w, float h, const char* param, const char* label, bool sel);
void  hbar(float x, float y, float w, float h, const char* param, const char* label, bool sel);
void  vslider(float x, float y, float w, float h, const char* param, const char* label, bool sel);
void  xypad(float x, float y, float w, float h, int stick_x, const char* title);
void  wave_view(float x, float y, float w, float h, int osc, float frame_pos);
float chip(float x, float y, const char* btn, const char* txt, SDL_Color c);

/* short name for a parameter on screen: "FLT1 CUTOFF", "OSC1 FRAME", "REVERB MIX" */
const char* dest_label(const char* param);
/* total modulation on a parameter, as a share of its range (for the magenta ring) */
float mod_on(const char* param);
