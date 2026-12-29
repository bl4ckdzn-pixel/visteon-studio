#ifndef JETTA_VIEWPORT23_H
#define JETTA_VIEWPORT23_H
#include <stdint.h>

// In the virtual client use only whole 800x480 pages. A page flip
// invalidates the touch session and all snapshots of the old page.
struct viewport23 {
    uint32_t width, height, virtual_width, virtual_height, x, y;
    uint32_t bpp, stride, bytes;
    unsigned long address;
    int rgb888;
};

static int viewport_ok23(const struct viewport23 *v) {
    return v && v->width==800 && v->height==480 && !v->x &&
           (v->y==0 || v->y==480) && v->y+480<=v->virtual_height &&
           v->bpp==32 && v->rgb888 && v->stride==3200 &&
           v->virtual_width==800 && v->virtual_height>=480 &&
           v->virtual_height<=v->bytes/v->stride;
}

static int same_memory23(const struct viewport23 *mapped,const struct viewport23 *current) {
    return viewport_ok23(mapped) && viewport_ok23(current) &&
           current->virtual_height==mapped->virtual_height &&
           current->address==mapped->address && current->bytes==mapped->bytes;
}
static int viewport_same23(const struct viewport23 *mapped,const struct viewport23 *current) {
    return same_memory23(mapped,current) && current->y==mapped->y;
}

static uint32_t mapping_bytes23(const struct viewport23 *v) {
    if (!viewport_ok23(v)) return 0;
    return v->stride * (v->virtual_height>=960 ? 960u : 480u);
}

static uint32_t *page_pixels23(uint32_t *base,const struct viewport23 *mapped,
                               const struct viewport23 *current) {
    if (!base || !same_memory23(mapped,current)) return 0;
    return base + current->y * (current->stride / sizeof *base);
}
#endif
