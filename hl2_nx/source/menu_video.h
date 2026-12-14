/* menu_video.h -- looping video + audio playback for the launcher menu (ffmpeg)
 *
 * Decodes on a worker thread, paced by the stream's timestamps, and hands the
 * newest YUV420 frame to the SDL render thread, which uploads it to a texture.
 *
 * This software may be modified and distributed under the terms
 * of the MIT license.  See the LICENSE file for details.
 */

#ifndef __MENU_VIDEO_H__
#define __MENU_VIDEO_H__

#include <SDL2/SDL.h>

typedef struct MenuVideo MenuVideo;

MenuVideo *menu_video_create(SDL_Renderer *ren);
void menu_video_destroy(MenuVideo *mv);

// Start looping `path` (replaces whatever was playing). Returns immediately;
// opening and decoding happen on the worker thread.
void menu_video_play(MenuVideo *mv, const char *path);
void menu_video_stop(MenuVideo *mv);

// Audio level of this video, 0..1. Changes glide over a fraction of a second.
void menu_video_set_volume(MenuVideo *mv, float volume);

// Uploads the newest decoded frame (if any) and returns the texture, or NULL
// until the first frame of the current video has been decoded.
SDL_Texture *menu_video_texture(MenuVideo *mv);

#endif
