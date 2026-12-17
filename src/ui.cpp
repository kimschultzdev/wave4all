/* wave4all: drawing core -- layout grid, fonts, primitives, widgets.
 * Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
 *
 * Everything is measured in grid units (g_lay.u), so one layout works from 480x320 up to
 * 1920x1080. Fonts are baked again for each screen size so text is always sharp. */
#include "app.h"
#include "ui.h"
#include "stb_truetype.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <vector>

extern "C" const unsigned char font_semibold[], font_bold[];

Layout g_lay;
SDL_Renderer* R;

/* Looks (Kim picks one in Settings). NEON = decks4all's favourite: dark navy, cyan / magenta / yellow. */
const Theme THEMES[NTHEMES] = {
  { "NEON", STYLE_FLAT,
    { 10, 12, 19, 255 }, { 10, 12, 19, 255 }, { 20, 24, 36, 255 }, { 30, 36, 54, 255 },
    { 230, 234, 242, 255 }, { 128, 137, 160, 255 }, { 0, 229, 255, 255 }, { 255, 61, 240, 255 },
    { 255, 212, 0, 255 }, { 64, 220, 120, 255 }, { 255, 64, 96, 255 },
    { 20, 24, 36, 255 }, { 230, 234, 242, 255 }, { 128, 137, 160, 255 }, { 0, 229, 255, 255 } },
  { "GRAPHITE", STYLE_FLAT,   /* studio grey, warm orange values, cool blue modulation */
    { 22, 22, 24, 255 }, { 22, 22, 24, 255 }, { 34, 34, 38, 255 }, { 50, 50, 56, 255 },
    { 236, 236, 236, 255 }, { 140, 140, 150, 255 }, { 255, 138, 36, 255 }, { 80, 190, 255, 255 },
    { 255, 255, 255, 255 }, { 120, 210, 110, 255 }, { 255, 70, 70, 255 },
    { 34, 34, 38, 255 }, { 236, 236, 236, 255 }, { 140, 140, 150, 255 }, { 255, 138, 36, 255 } },
  { "DESKTOP 95", STYLE_BEVEL, /* grey windows on a teal desktop, navy title bar */
    { 0, 128, 128, 255 }, { 0, 128, 128, 255 }, { 192, 192, 192, 255 }, { 222, 218, 210, 255 },
    { 0, 0, 0, 255 }, { 80, 80, 80, 255 }, { 0, 0, 160, 255 }, { 160, 0, 160, 255 },
    { 176, 0, 0, 255 }, { 0, 140, 0, 255 }, { 220, 0, 0, 255 },
    { 0, 0, 128, 255 }, { 255, 255, 255, 255 }, { 170, 190, 230, 255 }, { 255, 255, 255, 255 } },
  { "AERO", STYLE_GLOSS,       /* frutiger aero: sky, glass panels, glossy pills */
    { 70, 160, 230, 255 }, { 200, 240, 255, 255 }, { 255, 255, 255, 150 }, { 255, 255, 255, 230 },
    { 16, 40, 72, 255 }, { 60, 92, 130, 255 }, { 0, 112, 210, 255 }, { 225, 40, 150, 255 },
    { 230, 110, 0, 255 }, { 40, 170, 60, 255 }, { 220, 30, 60, 255 },
    { 255, 255, 255, 120 }, { 16, 40, 72, 255 }, { 50, 85, 130, 255 }, { 0, 100, 200, 255 } },
};
Theme TH = THEMES[0];
void theme_set(int t) { if (t >= 0 && t < NTHEMES) TH = THEMES[t]; g_ui.dirty = true; }

void layout_compute(int w, int h) {
  g_lay.W = w; g_lay.H = h;
  int m = w < h * 5 / 4 ? w : h * 5 / 4;
  int div = h <= 500 ? 30 : 36;            /* short screens: bigger text, fewer things per row */
  g_lay.u = m / div < 10 ? 10 : m / div;
  int u = g_lay.u;
  g_lay.gap = u / 4 < 2 ? 2 : u / 4;
  g_lay.top_h = u * 2;
  g_lay.hint_h = g_ui.hints ? u * 8 / 5 : 0;
  g_lay.body = { 0, g_lay.top_h, w, h - g_lay.top_h - g_lay.hint_h };
  g_lay.wide = w * 4 >= h * 5;
}

/* ---- fonts ---------------------------------------------------------------------------------- */
struct Font { stbtt_bakedchar ch[224]; SDL_Texture* tex; int tw, th; float px, asc; };
static Font F[NFONTS];

static void bake_one(Font& f, const unsigned char* data, float px) {
  if (f.tex) SDL_DestroyTexture(f.tex);
  f.px = px;
  stbtt_fontinfo info;
  stbtt_InitFont(&info, data, stbtt_GetFontOffsetForIndex(data, 0));
  int a, d, g;
  stbtt_GetFontVMetrics(&info, &a, &d, &g);
  f.asc = a * stbtt_ScaleForPixelHeight(&info, px);
  for (int size = 256;; size *= 2) {
    std::vector<unsigned char> mono(size * size);
    if (stbtt_BakeFontBitmap(data, 0, px, mono.data(), size, size, 32, 224, f.ch) > 0 || size >= 4096) {
      std::vector<Uint32> rgba(size * size);
      for (int i = 0; i < size * size; ++i) rgba[i] = 0x00FFFFFFu | ((Uint32)mono[i] << 24);
      f.tex = SDL_CreateTexture(R, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, size, size);
      SDL_UpdateTexture(f.tex, nullptr, rgba.data(), size * 4);
      SDL_SetTextureBlendMode(f.tex, SDL_BLENDMODE_BLEND);
      f.tw = f.th = size;
      return;
    }
  }
}

void ui_init(SDL_Renderer* r) {
  R = r;
  SDL_SetRenderDrawBlendMode(R, SDL_BLENDMODE_BLEND);
}

void ui_resize(void) {
  float u = (float)g_lay.u;
  bake_one(F[FT_SMALL], font_semibold, u * 0.78f);
  bake_one(F[FT_BODY], font_semibold, u * 1.0f);
  bake_one(F[FT_BIG], font_bold, u * 1.35f);
  bake_one(F[FT_TITLE], font_bold, u * 1.9f);
  g_ui.dirty = true;
}

static unsigned next_cp(const char*& s) {
  unsigned char c = (unsigned char)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) return ((c & 0x1F) << 6) | ((unsigned char)*s++ & 0x3F);
  while ((*s & 0xC0) == 0x80) ++s;
  return '?';
}

float text_w(int f, const char* s) {
  float w = 0;
  while (*s) { unsigned cp = next_cp(s); if (cp >= 32 && cp < 256) w += F[f].ch[cp - 32].xadvance; }
  return w;
}
float font_h(int f) { return F[f].px; }

/* y = top of the text line */
void text(int f, float x, float y, SDL_Color c, const char* s) {
  Font& ft = F[f];
  if (!ft.tex) return;
  SDL_SetTextureColorMod(ft.tex, c.r, c.g, c.b);
  SDL_SetTextureAlphaMod(ft.tex, c.a);
  float bx = roundf(x), by = roundf(y + ft.asc);
  while (*s) {
    unsigned cp = next_cp(s);
    if (cp < 32 || cp >= 256) continue;
    stbtt_aligned_quad q;
    stbtt_GetBakedQuad(ft.ch, ft.tw, ft.th, (int)cp - 32, &bx, &by, &q, 1);
    SDL_Rect src = { (int)(q.s0 * ft.tw + 0.5f), (int)(q.t0 * ft.th + 0.5f),
                     (int)((q.s1 - q.s0) * ft.tw + 0.5f), (int)((q.t1 - q.t0) * ft.th + 0.5f) };
    SDL_FRect dst = { q.x0, q.y0, q.x1 - q.x0, q.y1 - q.y0 };
    SDL_RenderCopyF(R, ft.tex, &src, &dst);
  }
}

void textf(int f, float x, float y, SDL_Color c, const char* fmt, ...) {
  char b[256];
  va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  text(f, x, y, c, b);
}

/* fit into maxw: shorten with "..." */
void text_fit(int f, float x, float y, SDL_Color c, const char* s, float maxw, int align) {
  char b[256];
  snprintf(b, sizeof b, "%s", s);
  float w = text_w(f, b);
  if (w > maxw) {
    int n = (int)strlen(b);
    while (n > 0 && text_w(f, b) > maxw) {
      n--;
      while (n > 0 && ((unsigned char)b[n] & 0xC0) == 0x80) n--;
      strcpy(b + n, "...");
    }
    w = text_w(f, b);
  }
  if (align == 1) x -= w / 2; else if (align == 2) x -= w;
  text(f, x, y, c, b);
}

void text_c(int f, float cx, float y, SDL_Color c, const char* s) { text(f, cx - text_w(f, s) / 2, y, c, s); }
void text_r(int f, float rx, float y, SDL_Color c, const char* s) { text(f, rx - text_w(f, s), y, c, s); }

/* ---- primitives ------------------------------------------------------------------------------ */
SDL_Color alpha(SDL_Color c, int a) { c.a = (Uint8)(c.a * a / 255); return c; }
SDL_Color mix(SDL_Color a, SDL_Color b, float t) {
  return { (Uint8)(a.r + (b.r - a.r) * t), (Uint8)(a.g + (b.g - a.g) * t), (Uint8)(a.b + (b.b - a.b) * t),
           (Uint8)(a.a + (b.a - a.a) * t) };
}

void fill(float x, float y, float w, float h, SDL_Color c) {
  SDL_SetRenderDrawColor(R, c.r, c.g, c.b, c.a);
  SDL_FRect r = { x, y, w, h };
  SDL_RenderFillRectF(R, &r);
}

void frame(float x, float y, float w, float h, SDL_Color c, float t) {
  fill(x, y, w, t, c); fill(x, y + h - t, w, t, c);
  fill(x, y + t, t, h - 2 * t, c); fill(x + w - t, y + t, t, h - 2 * t, c);
}

static std::vector<SDL_Vertex> V;
static std::vector<int> I;
static void flush_geo(void) {
  if (!V.empty()) SDL_RenderGeometry(R, nullptr, V.data(), (int)V.size(), I.data(), (int)I.size());
  V.clear(); I.clear();
}
static int vert(float x, float y, SDL_Color c) {
  V.push_back({ { x, y }, c, { 0, 0 } });
  return (int)V.size() - 1;
}

/* rounded panel: corner radius rr (cheap: 4 quarter fans) */
static void panel_plain(float x, float y, float w, float h, SDL_Color c, float rr);
void panel(float x, float y, float w, float h, SDL_Color c, float rr) {
  if (TH.style == STYLE_BEVEL) {             /* square, light edge top-left, dark edge bottom-right */
    fill(x, y, w, h, c);
    if (w < 6 || h < 6) return;
    fill(x, y, w, 1, { 255, 255, 255, 220 }); fill(x, y, 1, h, { 255, 255, 255, 220 });
    fill(x, y + h - 1, w, 1, { 0, 0, 0, 200 }); fill(x + w - 1, y, 1, h, { 0, 0, 0, 200 });
    fill(x + 1, y + h - 2, w - 2, 1, { 128, 128, 128, 200 }); fill(x + w - 2, y + 1, 1, h - 2, { 128, 128, 128, 200 });
    return;
  }
  panel_plain(x, y, w, h, c, rr);
  if (TH.style == STYLE_GLOSS && h > 6)       /* glass shine on the top half */
    panel_plain(x + 1, y + 1, w - 2, h * 0.45f, { 255, 255, 255, (Uint8)(c.a > 200 ? 70 : 90) }, std::max(0.0f, rr - 1));
}

static void panel_plain(float x, float y, float w, float h, SDL_Color c, float rr) {
  if (rr < 1) { fill(x, y, w, h, c); return; }
  rr = std::min(rr, std::min(w, h) / 2);
  fill(x + rr - 1, y, w - 2 * rr + 2, h, c);   /* 1 px overlap: no seam next to the corner fans */
  if (h - 2 * rr >= 0.5f) {
    fill(x, y + rr, rr, h - 2 * rr, c);
    fill(x + w - rr, y + rr, rr, h - 2 * rr, c);
  }
  const float cx[4] = { x + rr, x + w - rr, x + w - rr, x + rr }, cy[4] = { y + rr, y + rr, y + h - rr, y + h - rr };
  for (int k = 0; k < 4; ++k) {
    int c0 = vert(cx[k], cy[k], c);
    const int seg = 5;
    for (int s = 0; s <= seg; ++s) {
      float a = (float)M_PI * (1.0f + k * 0.5f + 0.5f * s / seg);
      vert(cx[k] + cosf(a) * rr, cy[k] + sinf(a) * rr, c);
      if (s > 0) { I.push_back(c0); I.push_back(c0 + s); I.push_back(c0 + s + 1); }
    }
  }
  flush_geo();
}

void line(float x0, float y0, float x1, float y1, SDL_Color c, float t) {
  float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
  if (l < 0.01f) return;
  float nx = -dy / l * t * 0.5f, ny = dx / l * t * 0.5f;
  int a = vert(x0 + nx, y0 + ny, c), b = vert(x0 - nx, y0 - ny, c);
  int d = vert(x1 + nx, y1 + ny, c), e = vert(x1 - nx, y1 - ny, c);
  I.insert(I.end(), { a, b, d, b, e, d });
  flush_geo();
}

/* polyline as one strip */
void polyline(const float* xs, const float* ys, int n, SDL_Color c, float t) {
  if (n < 2) return;
  for (int i = 0; i < n; ++i) {
    int p = i > 0 ? i - 1 : i, q = i < n - 1 ? i + 1 : i;
    float dx = xs[q] - xs[p], dy = ys[q] - ys[p], l = sqrtf(dx * dx + dy * dy);
    if (l < 1e-4f) { dx = 1; dy = 0; l = 1; }
    float nx = -dy / l * t * 0.5f, ny = dx / l * t * 0.5f;
    vert(xs[i] + nx, ys[i] + ny, c); vert(xs[i] - nx, ys[i] - ny, c);
    if (i > 0) { int b = 2 * i; I.insert(I.end(), { b - 2, b - 1, b, b - 1, b + 1, b }); }
  }
  flush_geo();
}

/* filled area under a curve down to y = base */
void area(const float* xs, const float* ys, int n, float base, SDL_Color c) {
  for (int i = 0; i < n; ++i) {
    vert(xs[i], ys[i], c); vert(xs[i], base, alpha(c, 0));
    if (i > 0) { int b = 2 * i; I.insert(I.end(), { b - 2, b - 1, b, b - 1, b + 1, b }); }
  }
  flush_geo();
}

void disc(float cx, float cy, float r, SDL_Color c) {
  int c0 = vert(cx, cy, c);
  int seg = std::max(12, (int)(r * 0.8f));
  for (int s = 0; s <= seg; ++s) {
    float a = 2.0f * (float)M_PI * s / seg;
    vert(cx + cosf(a) * r, cy + sinf(a) * r, c);
    if (s > 0) { I.push_back(c0); I.push_back(c0 + s); I.push_back(c0 + s + 1); }
  }
  flush_geo();
}

/* page background: flat, or a sky gradient with soft glass bubbles (AERO) */
void background(void) {
  float W = (float)g_lay.W, H = (float)g_lay.H;
  if (TH.style != STYLE_GLOSS) { fill(0, 0, W, H, TH.bg); return; }
  int a = vert(0, 0, TH.bg), b = vert(W, 0, TH.bg), c = vert(W, H, TH.bg2), d = vert(0, H, TH.bg2);
  I.insert(I.end(), { a, b, c, a, c, d });
  flush_geo();
  const float B[5][3] = { { 0.12f, 0.80f, 0.10f }, { 0.85f, 0.25f, 0.16f }, { 0.62f, 0.88f, 0.07f },
                          { 0.32f, 0.18f, 0.05f }, { 0.95f, 0.70f, 0.09f } };
  for (auto& q : B) {
    float r = q[2] * std::max(W, H);
    disc(W * q[0], H * q[1], r, { 255, 255, 255, 28 });
    disc(W * q[0] - r * 0.3f, H * q[1] - r * 0.35f, r * 0.35f, { 255, 255, 255, 40 });
  }
}

/* arc from angle a0 to a1 (radians, 0 = right, clockwise on screen) */
void arc(float cx, float cy, float r, float a0, float a1, SDL_Color c, float t) {
  int seg = std::max(4, (int)(fabsf(a1 - a0) * r / 4.0f));
  for (int s = 0; s <= seg; ++s) {
    float a = a0 + (a1 - a0) * s / seg;
    vert(cx + cosf(a) * (r + t / 2), cy + sinf(a) * (r + t / 2), c);
    vert(cx + cosf(a) * (r - t / 2), cy + sinf(a) * (r - t / 2), c);
    if (s > 0) { int b = 2 * s; I.insert(I.end(), { b - 2, b - 1, b, b - 1, b + 1, b }); }
  }
  flush_geo();
}

/* ---- widgets ----------------------------------------------------------------------------------- */
static const float KA0 = (float)M_PI * 0.75f, KA1 = (float)M_PI * 2.25f;   /* 270 degree knob sweep */

/* knob in cell (x,y,w,h): ring, value arc, modulation arc, label above value */
void knob(float x, float y, float w, float h, const char* param, const char* label, bool sel, float mod) {
  int u = g_lay.u;
  if (sel) panel(x + 2, y + 2, w - 4, h - 4, TH.panel2, u * 0.4f);
  float lh = font_h(FT_SMALL), vh = font_h(FT_SMALL);
  float r = std::min(w * 0.30f, (h - lh - vh - u * 0.6f) * 0.5f);
  r = std::max(r, (float)u * 0.6f);
  float cx = x + w / 2, cy = y + u * 0.3f + r + 2;
  float v = synth_get(param);
  float t = std::max(0.0f, std::min(1.0f, param_to_unit(param, v)));
  float lo, hi, def;
  param_range(param, &lo, &hi, &def);
  bool bip = lo < 0 && hi > 0 && fabsf(lo + hi) < 1e-3f;
  float th = std::max(3.0f, u * 0.28f);
  arc(cx, cy, r, KA0, KA1, TH.panel2, th);
  float a = KA0 + (KA1 - KA0) * t;
  if (bip) { float m = (KA0 + KA1) / 2; arc(cx, cy, r, std::min(m, a), std::max(m, a), TH.acc, th); }
  else arc(cx, cy, r, KA0, a, TH.acc, th);
  if (mod != 0.0f) {   /* modulation amount, Vital-style ring just inside */
    float b = std::max(KA0, std::min(KA1, a + (KA1 - KA0) * mod));
    arc(cx, cy, r - th * 1.3f, std::min(a, b), std::max(a, b), TH.acc2, th * 0.6f);
  }
  disc(cx, cy, r - th * 1.9f, TH.panel);
  line(cx + cosf(a) * (r * 0.25f), cy + sinf(a) * (r * 0.25f), cx + cosf(a) * (r - th * 1.9f),
       cy + sinf(a) * (r - th * 1.9f), sel ? TH.acc3 : TH.text, std::max(2.0f, u * 0.14f));
  char b[48];
  param_text(param, v, b, sizeof b);
  float ty = cy + r + u * 0.25f;
  text_fit(FT_SMALL, cx, ty, sel ? TH.acc3 : TH.dim, label, w - 4, 1);
  text_fit(FT_SMALL, cx, ty + lh * 0.95f, TH.text, b, w - 4, 1);
}

/* selector / toggle cell: name + value in a pill (for indexed params: model, type, on/off) */
void chooser(float x, float y, float w, float h, const char* param, const char* label, bool sel) {
  int u = g_lay.u;
  if (sel) panel(x + 2, y + 2, w - 4, h - 4, TH.panel2, u * 0.4f);
  char b[48];
  float v = synth_get(param);
  float lo, hi, def;
  param_range(param, &lo, &hi, &def);
  bool toggle = lo == 0 && hi == 1 && param_indexed(param);
  float pw = w - u * 0.8f, ph = u * 1.6f, px = x + (w - pw) / 2, py = y + (h - ph) / 2 - font_h(FT_SMALL) * 0.4f;
  bool lit = toggle && v > 0.5f;
  panel(px - 1, py - 1, pw + 2, ph + 2, lit ? TH.acc : alpha(TH.dim, 90), ph / 2 + 1);
  panel(px, py, pw, ph, lit ? mix(TH.panel2, TH.acc, 0.25f) : TH.panel2, ph / 2);
  if (toggle) snprintf(b, sizeof b, "%s", v > 0.5f ? "ON" : "OFF");
  else param_text(param, v, b, sizeof b);
  text_fit(FT_SMALL, px + pw / 2, py + (ph - font_h(FT_SMALL)) / 2, toggle && v > 0.5f ? TH.acc : TH.text, b, pw - u * 0.4f, 1);
  text_fit(FT_SMALL, x + w / 2, py + ph + u * 0.2f, sel ? TH.acc3 : TH.dim, label, w - 4, 1);
}

/* horizontal value bar with label + value (lists, slim PLAY sliders) */
void hbar(float x, float y, float w, float h, const char* param, const char* label, bool sel) {
  int u = g_lay.u;
  if (sel) panel(x, y, w, h, TH.panel2, u * 0.3f);
  float v = synth_get(param), t = std::max(0.0f, std::min(1.0f, param_to_unit(param, v)));
  char b[48];
  param_text(param, v, b, sizeof b);
  float ty = y + (h - font_h(FT_SMALL)) / 2 - u * 0.15f;
  text_fit(FT_SMALL, x + u * 0.4f, ty, sel ? TH.acc3 : TH.text, label, w * 0.55f, 0);
  text_fit(FT_SMALL, x + w - u * 0.4f, ty, TH.acc, b, w * 0.4f, 2);
  float by = y + h - u * 0.45f, bw = w - u * 0.8f;
  fill(x + u * 0.4f, by, bw, std::max(2, u / 6), TH.panel2);
  fill(x + u * 0.4f, by, bw * t, std::max(2, u / 6), TH.acc);
}

/* vertical slider (PLAY style B2) */
void vslider(float x, float y, float w, float h, const char* param, const char* label, bool sel) {
  int u = g_lay.u;
  if (sel) panel(x, y, w, h, TH.panel2, u * 0.3f);
  float v = synth_get(param), t = std::max(0.0f, std::min(1.0f, param_to_unit(param, v)));
  float lh = font_h(FT_SMALL);
  float sy = y + u * 0.3f, sh = h - 2 * lh - u * 0.9f, sw = std::max(4.0f, u * 0.45f), sx = x + (w - sw) / 2;
  panel(sx, sy, sw, sh, TH.panel2, sw / 2);
  panel(sx, sy + sh * (1 - t), sw, sh * t, TH.acc, sw / 2);
  fill(sx - u * 0.3f, sy + sh * (1 - t) - 1.5f, sw + u * 0.6f, 3, sel ? TH.acc3 : TH.text);
  char b[48];
  param_text(param, v, b, sizeof b);
  text_fit(FT_SMALL, x + w / 2, sy + sh + u * 0.2f, sel ? TH.acc3 : TH.dim, label, w - 2, 1);
  text_fit(FT_SMALL, x + w / 2, sy + sh + u * 0.2f + lh * 0.95f, TH.text, b, w - 2, 1);
}

/* XY pad for a stick: grid, crosshair, dot, the X / Y targets from the mod matrix */
void xypad(float x, float y, float w, float h, int stick_x, const char* title) {
  int u = g_lay.u;
  panel(x, y, w, h, TH.panel, u * 0.5f);
  float ix = x + u * 0.5f, iy = y + u * 0.5f + font_h(FT_SMALL), iw = w - u, ih = h - u - font_h(FT_SMALL) * 2.2f;
  for (int k = 1; k < 4; ++k) {
    fill(ix + iw * k / 4, iy, 1, ih, alpha(TH.dim, 40));
    fill(ix, iy + ih * k / 4, iw, 1, alpha(TH.dim, 40));
  }
  frame(ix, iy, iw, ih, alpha(TH.dim, 90), 1);
  float sx = g_pad.stick[stick_x], sy = g_pad.stick[stick_x + 1];
  float px = ix + iw * (0.5f + 0.5f * sx), py = iy + ih * (0.5f + 0.5f * sy);
  line(px, iy, px, iy + ih, alpha(TH.acc2, 120), 1.5f);
  line(ix, py, ix + iw, py, alpha(TH.acc2, 120), 1.5f);
  disc(px, py, u * 0.6f, alpha(TH.acc2, 70));
  disc(px, py, u * 0.32f, TH.acc2);
  text(FT_SMALL, x + u * 0.5f, y + u * 0.3f, TH.acc2, title);
  /* targets */
  std::string tx = "-", ty = "-";
  ModRow r;
  for (int i = 0; mod_row(i, &r); ++i) {
    if (r.source == mod_source_key(stick_x)) tx = (tx == "-" ? "" : tx + ", ") + dest_label(r.dest.c_str());
    if (r.source == mod_source_key(stick_x + 1)) ty = (ty == "-" ? "" : ty + ", ") + dest_label(r.dest.c_str());
  }
  float ly = iy + ih + u * 0.25f;
  char b[160];
  snprintf(b, sizeof b, "X  %s", tx.c_str());
  text_fit(FT_SMALL, x + u * 0.5f, ly, TH.text, b, w - u, 0);
  snprintf(b, sizeof b, "Y  %s", ty.c_str());
  text_fit(FT_SMALL, x + u * 0.5f, ly + font_h(FT_SMALL) * 0.95f, TH.text, b, w - u, 0);
}

/* wavetable view: a few frames in perspective + the current frame on top */
void wave_view(float x, float y, float w, float h, int osc, float frame_pos) {
  int u = g_lay.u;
  panel(x, y, w, h, TH.panel, u * 0.5f);
  const int NP = 96;
  float xs[NP], ys[NP], wv[NP] = {};
  int frames = synth_frames(osc);
  float depth = frames > 1 ? std::min(w * 0.18f, h * 0.35f) : 0;
  float bx = x + u * 0.6f, bw = w - u * 1.2f - depth, bh = (h - u * 1.2f - depth) * 0.5f;
  float base = y + u * 0.6f + depth + bh;
  if (frames > 1) {
    const int NL = 10;
    for (int l = NL - 1; l >= 0; --l) {
      int f = (int)((float)l / (NL - 1) * (frames - 1));
      synth_wave(osc, f, wv, NP);
      float off = depth * (1.0f - (float)l / (NL - 1));
      for (int i = 0; i < NP; ++i) { xs[i] = bx + off + bw * i / (NP - 1); ys[i] = base - off - wv[i] * bh * 0.9f; }
      polyline(xs, ys, NP, alpha(TH.dim, 70), 1.2f);
    }
  }
  int f = (int)roundf(frame_pos);
  synth_wave(osc, f, wv, NP);
  float off = frames > 1 ? depth * (1.0f - frame_pos / std::max(1, frames - 1)) : 0;
  for (int i = 0; i < NP; ++i) { xs[i] = bx + off + bw * i / (NP - 1); ys[i] = base - off - wv[i] * bh * 0.9f; }
  area(xs, ys, NP, base - off, alpha(TH.acc, 60));
  polyline(xs, ys, NP, TH.acc, std::max(2.0f, u * 0.14f));
}

/* button chip for the hint bar: [A] text */
float chip(float x, float y, const char* btn, const char* txt, SDL_Color c) {
  int u = g_lay.u;
  float bw = std::max((float)u * 1.3f, text_w(FT_SMALL, btn) + u * 0.6f), bh = font_h(FT_SMALL) * 1.15f;
  panel(x, y, bw, bh, TH.panel2, bh / 2);
  text_c(FT_SMALL, x + bw / 2, y + bh * 0.06f, TH.text, btn);
  text(FT_SMALL, x + bw + u * 0.25f, y + bh * 0.06f, c, txt);
  return bw + u * 0.25f + text_w(FT_SMALL, txt) + u * 0.8f;
}
