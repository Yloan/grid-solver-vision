#include "gui/button.h"
#include "gui/constants.h"
#include "gui/fonts.h"
#include <stdio.h>
#include <stdlib.h>

int button_init(Button * button, SDL_Renderer * renderer, const Palette * palette,
                char * label, SDL_Rect dimensions, void (*on_click)(void)) {
    button->visible = true;
    button->enabled = true;
    button->palette = palette;
    button->color = palette->c600;
    button->dimensions = dimensions;
    button->on_click = on_click;

    struct ColorAnimation * btn_color_anims = malloc(sizeof(struct ColorAnimation) * 2);
    if (!btn_color_anims) {
        perror("malloc");
        exit(1);
    }
    struct ColorAnimation * colour_in = btn_color_anims;
    struct ColorAnimation * colour_out = btn_color_anims + 1;

    colour_in->current = &button->color;
    colour_out->current = &button->color;

    colour_in->type.r = ANIM_EASE_IN;
    colour_in->type.g = ANIM_EASE_IN;
    colour_in->type.b = ANIM_EASE_IN;
    colour_in->type.a = ANIM_NO_ANIMATION;

    colour_out->type.r = ANIM_EASE_IN;
    colour_out->type.g = ANIM_EASE_IN;
    colour_out->type.b = ANIM_EASE_IN;
    colour_out->type.a = ANIM_NO_ANIMATION;

    button->animations.color_in.data = colour_in;
    button->animations.color_in.exec = apply_color_animation;
    button->animations.color_in.duration = 200;

    button->animations.color_out.data = colour_out;
    button->animations.color_out.exec = apply_color_animation;
    button->animations.color_out.duration = 150;

    button->text.color = WHITE_COLOR;

    create_text(renderer, &button->text.rendered, label, &button->text.pos, font_registry.inter_16, &button->text.color);

    button->text.pos.x = button->dimensions.x + (button->dimensions.w - button->text.pos.w) / 2;
    button->text.pos.y = button->dimensions.y + (button->dimensions.h - button->text.pos.h) / 2;

    return EXIT_SUCCESS;
}

void button_destroy(Button * button) {
    if (button->text.rendered.texture) {
        SDL_DestroyTexture(button->text.rendered.texture);
        button->text.rendered.texture = NULL;
    }
    free(button->animations.color_in.data);
    button->animations.color_in.data = NULL;
    button->animations.color_out.data = NULL;
}

void button_hover(Button * button, hover_states state) {
    if (state == HOVER_ENTER) {
        if (!button->animations.color_in.enabled) {
            button->animations.color_in.enabled = true;
            button->animations.color_in.completed = false;
            button->animations.color_in.elapsed = 0;

            button->animations.color_out.enabled = false;

            ((ColorAnimation *)button->animations.color_in.data)->start = button->color;
            ((ColorAnimation *)button->animations.color_in.data)->target = button->palette->c700;
        }
    } else {
        if (!button->animations.color_out.enabled) {
            if (button->animations.color_in.enabled) {
                button->animations.color_out.enabled = true;
                button->animations.color_out.completed = false;
                button->animations.color_out.elapsed = 0;

                button->animations.color_in.enabled = false;

                ((ColorAnimation *)button->animations.color_out.data)->start = button->color;
                ((ColorAnimation *)button->animations.color_out.data)->target = button->palette->c600;
            }
        }
    }
}

void button_tick(Button * button, float delta) {
    button->animations.color_in.elapsed += delta;
    button->animations.color_out.elapsed += delta;
}

void button_render_label(SDL_Renderer * renderer, Button * button, Text * label, SDL_Rect * label_pos) {
    if (!button->visible) return;

    if (button->animations.color_in.enabled)
        button->animations.color_in.exec(&button->animations.color_in);
    if (button->animations.color_out.enabled)
        button->animations.color_out.exec(&button->animations.color_out);

    SDL_Color color = button->enabled ? button->color : button->palette->c400;
    render_rect(renderer, color, &button->dimensions, true);
    render_text(renderer, label, label_pos, button->text.color);
}

void button_render(SDL_Renderer * renderer, Button * button) {
    button_render_label(renderer, button, &button->text.rendered, &button->text.pos);
}

bool buttons_hover(Button * const * buttons, size_t count, int x, int y) {
    SDL_Cursor * cursor = cursors_default;
    bool over = false;

    for (size_t i = 0; i < count; i++) {
        Button * button = buttons[i];
        button_hover(button, button_contains(button, x, y) ? HOVER_ENTER : HOVER_LEAVE);

        if (button->visible && coords_in(&button->dimensions, x, y)) {
            cursor = button->enabled ? cursor_pointer : cursor_blocked;
            over = true;
        }
    }
    SDL_SetCursor(cursor);
    return over;
}

bool buttons_handle_event(Button * const * buttons, size_t count, SDL_Event * event) {
    if (event->type == SDL_MOUSEMOTION) {
        return buttons_hover(buttons, count, event->motion.x, event->motion.y);
    }

    if (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_LEAVE) {
        for (size_t i = 0; i < count; i++) button_hover(buttons[i], HOVER_LEAVE);
        SDL_SetCursor(cursors_default);
        return false;
    }

    if (event->type == SDL_MOUSEBUTTONUP && event->button.button == SDL_BUTTON_LEFT) {
        for (size_t i = 0; i < count; i++) {
            Button * button = buttons[i];
            if (!button->visible || !coords_in(&button->dimensions, event->button.x, event->button.y)) continue;
            if (button->enabled && button->on_click) button->on_click();
            return true;
        }
    }
    return false;
}

void buttons_tick(Button * const * buttons, size_t count, float delta) {
    for (size_t i = 0; i < count; i++) button_tick(buttons[i], delta);
}
