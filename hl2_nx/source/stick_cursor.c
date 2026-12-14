/* stick_cursor.c -- left stick as a mouse pointer in the game's menus (Switch 2)
 *
 * This software may be modified and distributed under the terms
 * of the MIT license.  See the LICENSE file for details.
 */

#ifdef __SWITCH2__

#include <math.h>

#include "config.h"
#include "game_patches.h"
#include "stick_cursor.h"

// SDL's mouse input entry points (SDL_mouse_c.h, SDL 2.28)
int SDL_SendMouseMotion(SDL_Window *window, Uint32 mouseID, int relative, int x, int y);
int SDL_SendMouseButton(SDL_Window *window, Uint32 mouseID, Uint8 state, Uint8 button);

#define DEADZONE      0.18f   // fraction of full stick travel that is ignored
#define SPEED_PER_SEC 0.62f   // window widths per second at full tilt
#define MAX_DT_MS     50
#define MIN_HOLD_MS   80      // shortest click sent to the menus
#define DEBOUNCE_MS   150     // ignore a second A press this soon after the first

static SDL_Window *g_window;
static float g_lx, g_ly;       // left stick, -1..1
static int g_visible;          // the stick is driving the pointer
static int g_in_menu;          // the engine showed its menus last time we looked
static int g_click_held;       // A is down and sent as a left click
static Uint32 g_click_down_ms; // when the click was sent
static Uint32 g_last_click_ms; // when the previous click was sent
static int g_joy_a_swallowed;  // the raw joystick copy of the A press was dropped
static int g_release_pending;  // A was let go early; the release is sent once MIN_HOLD_MS passed
static Uint32 g_last_ms;
static float g_frac_x, g_frac_y;

static int ui_active(void) {
  return config.stick_cursor && g_window && game_ui_visible();
}

#include <stdio.h>
#include <stdarg.h>

// Small trace of the A button handling, so a misbehaving menu can be diagnosed
// (sd:/switch/hl2_nx/stick_cursor.log, stops growing after ~48 KB).
static void trace(const char *fmt, ...) {
  static FILE *f;
  static int bytes;
  if (bytes > 48000) return;
  if (!f && !(f = fopen("stick_cursor.log", "a"))) { bytes = 1 << 30; return; }
  va_list ap; va_start(ap, fmt);
  bytes += fprintf(f, "[%u] ", (unsigned)SDL_GetTicks());
  bytes += vfprintf(f, fmt, ap);
  bytes += fprintf(f, "\n");
  va_end(ap);
  fflush(f);
}

static void release_click(void) {
  if (g_click_held && g_window)
    SDL_SendMouseButton(g_window, 0, SDL_RELEASED, SDL_BUTTON_LEFT);
  g_click_held = 0;
  g_release_pending = 0;
}

int stick_cursor_visible(void) {
  return g_visible && g_in_menu;
}

int stick_cursor_event(const SDL_Event *ev) {
  // everything except motion is traced while the game's menus are up: finds inputs that reach the menus besides the click
  switch (ev->type) {
  case SDL_KEYDOWN: case SDL_KEYUP:
    trace("key %s sym=%d", ev->type == SDL_KEYDOWN ? "down" : "up", (int)ev->key.keysym.sym); break;
  case SDL_JOYBUTTONDOWN: case SDL_JOYBUTTONUP:
    trace("joybutton %d %s", ev->jbutton.button, ev->type == SDL_JOYBUTTONDOWN ? "down" : "up"); break;
  case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
    int w = 0, h = 0; if (g_window) SDL_GetWindowSize(g_window, &w, &h);
    trace("mouse button %d %s at %d,%d (win %dx%d) clicks=%d which=%u", ev->button.button,
          ev->type == SDL_MOUSEBUTTONDOWN ? "down" : "up", ev->button.x, ev->button.y, w, h,
          ev->button.clicks, (unsigned)ev->button.which); break; }
  case SDL_FINGERDOWN: case SDL_FINGERUP:
    trace("finger %s %.3f,%.3f", ev->type == SDL_FINGERDOWN ? "down" : "up", ev->tfinger.x, ev->tfinger.y); break;
  default: break;
  }
  switch (ev->type) {
  case SDL_CONTROLLERAXISMOTION:
    if (ev->caxis.axis == SDL_CONTROLLER_AXIS_LEFTX || ev->caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) {
      const float v = (float)ev->caxis.value / 32767.0f;
      if (ev->caxis.axis == SDL_CONTROLLER_AXIS_LEFTX)
        g_lx = v;
      else
        g_ly = v;
      // the menus get the pointer instead of stick navigation
      return g_in_menu && ui_active();
    }
    break;

  // SDL also reports every controller button as a plain joystick button, and the engine
  // reads those too: Switch A is joystick button 0 and would reach the menus as "back".
  case SDL_JOYBUTTONDOWN:
    if (ev->jbutton.button == 0 && g_visible && g_in_menu && ui_active()) {
      g_joy_a_swallowed = 1;
      return 1;
    }
    break;
  case SDL_JOYBUTTONUP:
    if (ev->jbutton.button == 0 && g_joy_a_swallowed) {
      g_joy_a_swallowed = 0;
      return 1;
    }
    break;

  case SDL_CONTROLLERBUTTONDOWN:
  case SDL_CONTROLLERBUTTONUP:
    trace("btn %d %s vis=%d menu=%d ui=%d held=%d relmouse=%d", ev->cbutton.button,
          ev->type == SDL_CONTROLLERBUTTONDOWN ? "down" : "up", g_visible, g_in_menu, ui_active(),
          g_click_held, SDL_GetRelativeMouseMode());
    // Switch A is SDL's "B"
    if (ev->cbutton.button == SDL_CONTROLLER_BUTTON_B) {
      if (ev->type == SDL_CONTROLLERBUTTONDOWN) {
        if (g_visible && g_in_menu && ui_active()) {
          const Uint32 now = SDL_GetTicks();
          if (!g_click_held && now - g_last_click_ms >= DEBOUNCE_MS) {
            g_click_held = 1;
            g_release_pending = 0;
            g_click_down_ms = g_last_click_ms = now;
            {
              int x = 0, y = 0;
              SDL_GetMouseState(&x, &y);
              if (!SDL_GetRelativeMouseMode())
                SDL_SendMouseMotion(g_window, 0, 0, x, y);
            }
            SDL_SendMouseButton(g_window, 0, SDL_PRESSED, SDL_BUTTON_LEFT);
          }
          return 1;   // the engine must not also see this as the controller's B/cancel button
        }
      } else if (g_click_held) {
        if (SDL_GetTicks() - g_click_down_ms >= MIN_HOLD_MS)
          release_click();
        else
          g_release_pending = 1;   // sent from stick_cursor_pump
        return 1;
      }
    } else if (ev->type == SDL_CONTROLLERBUTTONDOWN &&
               ev->cbutton.button >= SDL_CONTROLLER_BUTTON_DPAD_UP &&
               ev->cbutton.button <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT) {
      g_visible = 0; // back to D-pad navigation
      trace("dpad pressed: pointer off");
    }
    break;

  case SDL_FINGERDOWN:
    g_visible = 0;
    break;
  }
  return 0;
}

void stick_cursor_pump(SDL_Window *window) {
  if (window)
    g_window = window;
  const Uint32 now = SDL_GetTicks();
  Uint32 dt = now - g_last_ms;
  g_last_ms = now;
  if (dt > MAX_DT_MS)
    dt = MAX_DT_MS;

  if (g_release_pending && now - g_click_down_ms >= MIN_HOLD_MS)
    release_click();

  if (!ui_active()) {
    release_click();
    if (g_in_menu || g_visible)
      trace("reset: game UI no longer visible");
    g_in_menu = 0;
    g_visible = 0;
    g_frac_x = g_frac_y = 0.0f;
    return;
  }
  g_in_menu = 1;

  // radial dead zone, then a curve that is gentle near the centre
  float mag = sqrtf(g_lx * g_lx + g_ly * g_ly);
  if (mag <= DEADZONE)
    return;
  g_visible = 1;
  float scaled = (mag - DEADZONE) / (1.0f - DEADZONE);
  if (scaled > 1.0f)
    scaled = 1.0f;
  const float speed = scaled * scaled * 0.5f + scaled * 0.5f; // blend of linear and quadratic
  int ww = 0, wh = 0;
  SDL_GetWindowSize(g_window, &ww, &wh);
  if (ww <= 0 || wh <= 0)
    return;
  const float pixels = speed * SPEED_PER_SEC * (float)ww * (float)dt / 1000.0f;
  g_frac_x += pixels * (g_lx / mag);
  g_frac_y += pixels * (g_ly / mag);
  const int dx = (int)g_frac_x, dy = (int)g_frac_y;
  if (!dx && !dy)
    return;
  g_frac_x -= (float)dx;
  g_frac_y -= (float)dy;

  if (SDL_GetRelativeMouseMode()) {
    // mouse look is on (pause menu over the game): the menus follow SDL's tracked position
    SDL_SendMouseMotion(g_window, 0, 1, dx, dy);
  } else {
    int x = 0, y = 0;
    SDL_GetMouseState(&x, &y);
    x += dx;
    y += dy;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > ww - 1) x = ww - 1;
    if (y > wh - 1) y = wh - 1;
    SDL_SendMouseMotion(g_window, 0, 0, x, y);
  }
}

#endif
