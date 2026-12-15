#include "SDL2/SDL_ttf.h"
#include "gui/constants.h"
#include "gui/fonts.h"
#define FONT_LOC "src/gui/assets/Inter.ttf"

FontRegistry font_registry = {0};

int load_font(TTF_Font ** font, char * path, int logical_size, int scale) {
    // info("loading font: %s", path);
    *font = TTF_OpenFont(path, (int)(scale * logical_size));
    // TTF_ExitOn(*font, NULL, "open_font");
    return EXIT_SUCCESS;
}

TTF_Font * open_inter(int logical_size) {
    return TTF_OpenFont(FONT_LOC, (int)(RENDER_SCALE * logical_size));
}

int init_fonts(void) {
    load_font(&font_registry.inter_16, FONT_LOC, 16, RENDER_SCALE);
    return 0;
}