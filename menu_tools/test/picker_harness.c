/* Runs the real picker.c on a desktop (software renderer) with a scripted button sequence,
   saving screenshots.  Build: see menu_tools/test/run_picker_test.sh */
#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../../hl2_nx/source/config.h"
Config config = { .gamedir = "hl2", .lang = "english" };
int screen_width, screen_height;
int read_config(const char *f) { (void)f; return 0; }
int write_config(const char *f) { (void)f; return 0; }
void jcmouse_pump(SDL_Window *w) { (void)w; }
void jcmouse_track(const SDL_Event *e) { (void)e; }
void jcmouse_draw_sdl(SDL_Window *w, SDL_Renderer *r) { (void)w; (void)r; }

static Uint32 t_start;
typedef struct { float t; int button; const char *shot; } Step;
static Step steps[] = {
  { 1.5f, -1, "s01_hl2_initial" },
  { 3.0f, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, NULL },
  { 4.2f, -1, "s02_ep1_selected_oldbg" },      /* highlight moved, HL2 background must still be playing */
  { 6.6f, -1, "s03_ep1_fading" },
  { 8.5f, -1, "s04_ep1_newbg_thumb" },
  { 9.0f, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, NULL },
  { 9.1f, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, NULL },
  { 9.2f, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, NULL },
  { 11.5f, -1, "s05_tf2_oldbg" },
  { 15.0f, -1, "s06_tf2_newbg" },
  { 15.2f, SDL_CONTROLLER_BUTTON_B, NULL },
  { 20.0f, -2, NULL },
};
static int next_step;
static void harness_present(SDL_Renderer *ren) {
  SDL_RenderPresent(ren);
  float t = (SDL_GetTicks() - t_start) / 1000.0f;
  while (next_step < (int)(sizeof(steps) / sizeof(*steps)) && t >= steps[next_step].t) {
    Step *s = &steps[next_step++];
    if (s->shot) {
      int w, h; SDL_GetRendererOutputSize(ren, &w, &h);
      SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
      SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, sf->pixels, sf->pitch);
      char name[128]; snprintf(name, sizeof name, "/shots/%s.bmp", s->shot);
      SDL_SaveBMP(sf, name); SDL_FreeSurface(sf);
      printf("t=%.2f shot %s\n", t, s->shot);
    } else if (s->button == -2) {
      SDL_Event q = { .type = SDL_QUIT }; SDL_PushEvent(&q);
    } else {
      SDL_Event e; memset(&e, 0, sizeof e);
      e.type = SDL_CONTROLLERBUTTONDOWN; e.cbutton.button = s->button; SDL_PushEvent(&e);
      printf("t=%.2f button %d\n", t, s->button);
    }
  }
}
#define SDL_RenderPresent harness_present_hook
#define harness_present_hook(r) harness_present(r)
#include "../../hl2_nx/source/picker.c"
#undef SDL_RenderPresent
int main(void) {
  t_start = SDL_GetTicks();
  int r = picker_run();
  printf("picker_run returned %d after %u ms\n", r, SDL_GetTicks() - t_start);
  return 0;
}
