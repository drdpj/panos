/* Filling a triangle: a row at a time, from the lowest corner up. */
#include "io_graphics.h"

/* A side of the triangle, on the way up. This is how the BBC Micro goes along it, so that the same
   dots are drawn. */
struct edge {
    int16_t x;    /* on the row that is being drawn */
    int16_t step; /* to the left, or to the right */
    int16_t across;
    int16_t up;
    int16_t error;
};

static struct edge edge_between(struct point low, struct point high)
{
    const int16_t across = (int16_t)(high.x - low.x);
    const int16_t up = (int16_t)(high.y - low.y);
    const struct edge edge = {
        .x = low.x,
        .step = across < 0 ? -1 : 1,
        .across = across < 0 ? (int16_t)-across : across,
        .up = up,
        .error = (int16_t)(up / 2),
    };

    return edge;
}

static void go_up(struct edge *edge)
{
    edge->error = (int16_t)(edge->error - edge->across);
    while (edge->error < 0) {
        edge->x = (int16_t)(edge->x + edge->step);
        edge->error = (int16_t)(edge->error + edge->up);
    }
}

static void draw_row(const struct edge *a, const struct edge *b, int16_t y, struct pen pen)
{
    if (a->x < b->x) {
        dot_draw_row(a->x, b->x, y, pen);
    } else {
        dot_draw_row(b->x, a->x, y, pen);
    }
}

/* Puts two corners in order. */
static void sort(struct point *low, struct point *high)
{
    if (low->y >= high->y) {
        const struct point old = *low;

        *low = *high;
        *high = old;
    }
}

void triangle_draw(struct point a, struct point b, struct point c, struct pen pen)
{
    sort(&a, &b);
    sort(&b, &c);
    sort(&a, &b);

    struct edge whole = edge_between(a, c);
    struct edge part = edge_between(a, b);
    int16_t y = a.y;
    for (; y != b.y; y++) {
        draw_row(&whole, &part, y, pen);
        go_up(&part);
        go_up(&whole);
    }
    part = edge_between(b, c);
    for (; y != c.y; y++) {
        draw_row(&whole, &part, y, pen);
        go_up(&part);
        go_up(&whole);
    }
    draw_row(&whole, &part, y, pen);
}
