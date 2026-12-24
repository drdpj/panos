/* Working out trees. (trees.c)

   A tree is worked out in a work register, "to". Those before it have other parts of the same
   expression, and those after it are free. Real numbers have registers of their own, and "real" is
   the first that is free. */
#ifndef TREES_H
#define TREES_H

#include "native.h"
#include "target.h"

/* How large the frame is now. It grows if there aren't enough registers. */
extern uint32_t trees_frame_size;

void trees_work_out(const struct node *node, uint32_t to, uint32_t real);
void trees_work_out_real(const struct node *node, uint32_t to, uint32_t real);
void trees_compare(const struct node *a, const struct node *b, uint32_t to, uint32_t real);
/* Whether a tree is a number, or a word that can be used where it is. */
bool trees_operand(const struct node *node, struct operand *operand);
/* Finds what is at an address, perhaps with register "to". */
struct operand trees_place(const struct node *address, uint32_t to, uint32_t real);

#endif
