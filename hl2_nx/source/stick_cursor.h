/* stick_cursor.h -- left stick as a mouse pointer in the game's menus (Switch 2)
 *
 * While the engine shows its own menus (main menu, pause menu, options...) the
 * left stick moves the pointer and A clicks, so the touch screen is not needed.
 * In play the stick is left alone.
 *
 * This software may be modified and distributed under the terms
 * of the MIT license.  See the LICENSE file for details.
 */

#ifndef __STICK_CURSOR_H__
#define __STICK_CURSOR_H__

#include <SDL2/SDL.h>

// Call for every SDL event the engine is about to see. Returns 1 if the event
// was used here (left stick motion, and the A button while the pointer is in
// use) and must not reach the engine.
int stick_cursor_event(const SDL_Event *ev);

// Call regularly (at least once per frame) with the engine's window.
void stick_cursor_pump(SDL_Window *window);

// 1 while the pointer should be drawn because the stick is driving it.
int stick_cursor_visible(void);

#endif
