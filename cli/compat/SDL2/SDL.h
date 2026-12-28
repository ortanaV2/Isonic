/* schematic_io.c includes platform_win32.h, which names SDL_Window but nothing
   else from SDL. This stands in for it, so that isonic-cli builds without SDL. */
#ifndef ISONIC_CLI_COMPAT_SDL_H
#define ISONIC_CLI_COMPAT_SDL_H
typedef struct SDL_Window SDL_Window;
#endif
