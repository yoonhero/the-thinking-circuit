#pragma once
#include <SDL3/SDL.h>
extern Uint64 film_time;
#define SDL_GetTicksNS() (film_time)
#define SDL_GetTicks() (film_time/1000000ULL)
