#include "gui/animations.h"

float ease_in(float start, float target, float elapsed, float duration) {
    float t = elapsed / duration;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return start + (target - start) * (t * t * t);
}

float linear(float start, float target, float elapsed, float duration) {
    float t = elapsed / duration;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return start + (target - start) * t;
}

/* ----------- HELPERS ----------- */
void apply_effect(enum AnimationType type, float * out, float start, float target, float elapsed, float duration) {
    switch (type) {
        case ANIM_EASE_IN:
            *out = ease_in(start, target, elapsed, duration);
            // debug("f(start=%.2f, target=%.2f, elapsed=%.2f, duration=%.2f)=%.2f", start, target, elapsed, duration, *out);
            break;
        case ANIM_LINEAR:
            *out = linear(start, target, elapsed, duration);
            break;
        case ANIM_NO_ANIMATION:
        default:
            *out = start;
            return;
    }
}


void apply_color_animation(Animation * animation) {
    if (animation->completed) return;
    ColorAnimation* c = animation->data;
    float val;
    float duration = animation->duration;
    float elapsed = fminf(duration, animation->elapsed);
    
    if (elapsed >= duration) {
        animation->completed = true;
    }

    apply_effect(c->type.r, &val, c->start.r, c->target.r, elapsed, duration);
    c->current->r = (Uint8)val;

    apply_effect(c->type.g, &val, c->start.g, c->target.g, elapsed, duration);
    c->current->g = (Uint8)val;

    apply_effect(c->type.b, &val, c->start.b, c->target.b, elapsed, duration);
    c->current->b = (Uint8)val;

    apply_effect(c->type.a, &val, c->start.a, c->target.a, elapsed, duration);
    c->current->a = (Uint8)val;
}
void apply_rect_animation(Animation * animation) {
    if (animation->completed) return;
    RectAnimation* c = animation->data;
    float val;
    float duration = animation->duration;
    float elapsed = fminf(duration, animation->elapsed);
    
    if (elapsed >= duration) {
        animation->completed = true;
    }

    apply_effect(c->type.x, &val, c->start.x, c->target.x, elapsed, duration);
    c->current->x = (int)val;

    apply_effect(c->type.y, &val, c->start.y, c->target.y, elapsed, duration);
    c->current->y = (int)val;

    apply_effect(c->type.w, &val, c->start.w, c->target.w, elapsed, duration);
    c->current->w = (int)val;

    apply_effect(c->type.h, &val, c->start.h, c->target.h, elapsed, duration);
    c->current->h = (int)val;
}