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
static int g_release_pending;  // A was let go early; the release is sent once MIN_HOLD_MS passed
static Uint32 g_last_ms;
static float g_frac_x, g_frac_y;

static int ui_active(void) {
  return config.stick_cursor && g_window && game_ui_visible();
}

#define FINGER_ID 0x5C1C   // ours: lets stick_cursor_event tell it from a real touch

// The click is sent as a tap at the arrow, the same input as the touch screen:
// that is what the game's menus (the load/save lists especially) already handle.
static void send_tap(int down) {
  int x = 0, y = 0, w = 1, h = 1;
  SDL_Event e;
  SDL_GetMouseState(&x, &y);
  SDL_GetWindowSize(g_window, &w, &h);
  SDL_zero(e);
  e.type = down ? SDL_FINGERDOWN : SDL_FINGERUP;
  e.tfinger.timestamp = SDL_GetTicks();
  e.tfinger.touchId = SDL_GetNumTouchDevices() > 0 ? SDL_GetTouchDevice(0) : 1;
  e.tfinger.fingerId = FINGER_ID;
  e.tfinger.x = (float)x / (float)(w > 0 ? w : 1);
  e.tfinger.y = (float)y / (float)(h > 0 ? h : 1);
  e.tfinger.pressure = down ? 1.0f : 0.0f;
  SDL_PushEvent(&e);
}

static void release_click(void) {
  if (g_click_held && g_window)
    send_tap(0);
  g_click_held = 0;
  g_release_pending = 0;
}

int stick_cursor_visible(void) {
  return g_visible && g_in_menu;
}

int stick_cursor_event(const SDL_Event *ev) {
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

  case SDL_CONTROLLERBUTTONDOWN:
  case SDL_CONTROLLERBUTTONUP:
    // Switch A is SDL's "B"
    if (ev->cbutton.button == SDL_CONTROLLER_BUTTON_B) {
      if (ev->type == SDL_CONTROLLERBUTTONDOWN) {
        if (g_visible && g_in_menu && ui_active()) {
          const Uint32 now = SDL_GetTicks();
          if (!g_click_held && now - g_last_click_ms >= DEBOUNCE_MS) {
            g_click_held = 1;
            g_release_pending = 0;
            g_click_down_ms = g_last_click_ms = now;
            send_tap(1);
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
    }
    break;

  case SDL_FINGERDOWN:
    if (ev->tfinger.fingerId != FINGER_ID)
      g_visible = 0;   // a real touch: hide the pointer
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
