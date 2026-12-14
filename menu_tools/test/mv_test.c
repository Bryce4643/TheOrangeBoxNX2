#include "../../hl2_nx/source/menu_video.c"
int main(int argc, char **argv) {
  SDL_Init(SDL_INIT_VIDEO);
  SDL_Window *w = SDL_CreateWindow("t", 0, 0, 640, 360, 0);
  SDL_Renderer *r = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
  MenuVideo *mv = menu_video_create(r);
  for (int round = 0; round < 3; round++) {
    const char *f = argv[1 + round % (argc - 1)];
    Uint32 t0 = SDL_GetTicks();
    menu_video_play(mv, f);
    int first = -1, frames = 0, last = -1;
    while (SDL_GetTicks() - t0 < 4000) {
      SDL_Texture *t = menu_video_texture(mv);
      if (t && first < 0) first = SDL_GetTicks() - t0;
      pthread_mutex_lock(&mv->mu); int s = mv->serial; pthread_mutex_unlock(&mv->mu);
      if (s != last) { last = s; frames++; }
      SDL_Delay(2);
    }
    printf("%s: first frame after %d ms, %d distinct frames in 4s (%dx%d)\n", f, first, frames, mv->w, mv->h);
    Uint32 ts = SDL_GetTicks(); menu_video_stop(mv); printf("  stop took %u ms, texture after stop: %p\n", SDL_GetTicks() - ts, (void*)menu_video_texture(mv));
  }
  menu_video_destroy(mv); return 0;
}
