#pragma once
#include <SDL2/SDL.h>
#include <stdbool.h>

typedef enum AnimationType { ANIM_NO_ANIMATION, ANIM_EASE_IN, ANIM_LINEAR } AnimationType;

typedef struct Animation {
    float elapsed;
    float duration;
    void (*exec)(struct Animation * data);
    void (*reset)(struct Animation * data);
    void * data;
    bool enabled;
    bool completed;
} Animation;

typedef struct ColorAnimation {
    SDL_Color start;
    SDL_Color target;
    SDL_Color * current;
    struct {
        enum AnimationType r;
        enum AnimationType g;
        enum AnimationType b;
        enum AnimationType a;
    } type;
} ColorAnimation;
typedef struct RectAnimation {
    SDL_Rect start;
    SDL_Rect target;
    SDL_Rect * current;
    struct {
        enum AnimationType x;
        enum AnimationType y;
        enum AnimationType w;
        enum AnimationType h;
    } type;
} RectAnimation;

typedef struct LineAnimation {
    struct {int x0,y0,x1,y1;} start;
    struct {int x0,y0,x1,y1;} target;
} LineAnimation;

void apply_color_animation(Animation * animation);

float linear(float start, float target, float elapsed, float duration);