/* AArch64: procedures, jumps and calls. */
#include "a64_code.h"
#include "jumps.h"

/* The frame has its caller's X29 and the return address before the parameters. */
const int32_t target_first_argument = 16;

enum {
    KEPT_SIZE = 8, /* of each register that is kept */
};

/* The stack must always be a multiple of 16. */
static int32_t rounded(uint32_t size)
{
    return (int32_t)((size + 15) / 16 * 16);
}

/* ---- A procedure ---- */

/* Where a kept register is: just above the end of the stack. */
static uint32_t kept_place(uint32_t number)
{
    return number << 10 | A64_STACK << 5 | a64_registers[target_work_registers + number];
}

void target_start(uint32_t frame_size, uint32_t kept_count)
{
    jumps_start();
    a64_code(0xA9BF7BFD); /* put X29 and X30 on the stack */
    a64_code(0x910003FD); /* X29 is the stack's address */
    a64_add_number(A64_STACK, A64_STACK,
                   -(int32_t)(frame_size + (uint32_t)rounded(KEPT_SIZE * kept_count)));
    for (uint32_t i = 0; i < kept_count; i++) {
        a64_code(0xF9000000 | kept_place(i));
    }
}

void target_set_stack(uint32_t frame_size, uint32_t kept_count)
{
    a64_add_number(A64_STACK, A64_FRAME,
                   -(int32_t)(frame_size + (uint32_t)rounded(KEPT_SIZE * kept_count)));
}

void target_return(uint32_t frame_size, uint32_t kept_count)
{
    (void)frame_size;
    for (uint32_t i = 0; i < kept_count; i++) {
        a64_code(0xF9400000 | kept_place(i));
    }
    a64_code(0x910003BF); /* the stack's address is X29 */
    a64_code(0xA8C17BFD); /* take X29 and X30 */
    a64_code(0xD65F03C0); /* return */
}

/* A jump has its distance in words. If it has a condition, there are only 19 bits for that, and
   they are in another place. */
void target_finish(void)
{
    const uint32_t kind = 0xFF000000;
    const uint32_t with_condition = 0x54000000;

    for (uint32_t i = 0; i < jumps_count(); i++) {
        const struct jump *const jump = jumps_get(i);
        const uint32_t distance = (jump->to - jump->at) >> 2;
        const uint32_t code = object_get_code(jump->at);

        object_put_code(jump->at, (code & kind) == with_condition ? code | (distance & 0x7FFFF) << 5
                                                                  : code | (distance & 0x3FFFFFF));
    }
}

/* ---- Jumps ---- */

static uint32_t condition_number(enum condition condition)
{
    static const uint8_t numbers[] = {
        [IF_EQUAL] = 0x0,   [IF_NOT_EQUAL] = 0x1,   [IF_LESS] = 0xB,  [IF_NOT_LESS] = 0xA,
        [IF_GREATER] = 0xC, [IF_NOT_GREATER] = 0xD, [IF_BELOW] = 0x3, [IF_NOT_BELOW] = 0x2,
        [IF_ABOVE] = 0x8,   [IF_NOT_ABOVE] = 0x9,
    };

    return numbers[condition];
}

void target_label(int32_t label)
{
    jumps_place(label, object_code_size());
}

void target_jump(int32_t label)
{
    jumps_add(label, object_code_size());
    a64_code(0x14000000);
}

void target_jump_if(enum condition condition, int32_t label)
{
    jumps_add(label, object_code_size());
    a64_code(0x54000000 | condition_number(condition));
}

void target_set(enum condition condition, uint32_t to)
{
    a64_code(0x1A9F07E0 | (condition_number(condition) ^ 1) << 12 | a64_registers[to]);
}

/* ---- Calls ---- */

void target_make_room(uint32_t size)
{
    if (size != 0) {
        a64_add_number(A64_STACK, A64_STACK, -rounded(size));
    }
}

void target_drop_room(uint32_t size)
{
    if (size != 0) {
        a64_add_number(A64_STACK, A64_STACK, rounded(size));
    }
}

void target_store_argument(uint32_t from, uint32_t offset)
{
    a64_code(0xB9000000 | offset / 4 << 10 | A64_STACK << 5 | a64_registers[from]);
}

void target_argument_address(uint32_t to, uint32_t offset)
{
    a64_add_number(A64_SCRATCH, A64_STACK, (int32_t)offset);
    a64_code(0x4B000000 | A64_BASE << 16 | A64_SCRATCH << 5 | a64_registers[to]);
}

void target_call(uint32_t symbol)
{
    object_add_change(SECTION_CODE, object_code_size(), symbol, CHANGE_CALL_A64);
    a64_code(0x94000000);
}

void target_call_register(uint32_t reg)
{
    a64_code(0x8B204000 | (uint32_t)a64_registers[reg] << 16 | A64_BASE << 5 | A64_SCRATCH);
    a64_code(0xD63F0000 | A64_SCRATCH << 5);
}

void target_reserve(uint32_t reg)
{
    const uint32_t number = a64_registers[reg];

    a64_code(0xCB206000 | number << 16 | A64_STACK << 5 | A64_STACK);
    a64_add_number(A64_SCRATCH, A64_STACK, 0);
    a64_code(0x4B000000 | A64_BASE << 16 | A64_SCRATCH << 5 | number);
}

void target_leave(uint32_t reg, uint32_t symbol)
{
    a64_code(0x8B204000 | (uint32_t)a64_registers[reg] << 16 | A64_BASE << 5 | A64_FRAME);
    object_add_change(SECTION_CODE, object_code_size(), symbol, CHANGE_CALL_A64);
    a64_code(0x14000000);
}

/* Copies some units of 4 bytes or 1, with a loop. Both registers move on. */
static void copy_units(uint32_t to, uint32_t from, uint32_t count, uint32_t size)
{
    const uint32_t load = size == 1 ? 0x38400400 : 0xB8400400;
    const uint32_t store = size == 1 ? 0x38000400 : 0xB8000400;

    if (count == 0) {
        return;
    }
    a64_number(A64_SCRATCH, (int32_t)count);
    a64_code(load | size << 12 | from << 5 | A64_SECOND);
    a64_code(store | size << 12 | to << 5 | A64_SECOND);
    a64_code(0x71000400 | A64_SCRATCH << 5 | A64_SCRATCH);
    a64_code(0x54FFFFA1); /* back to the first, if it isn't 0 */
}

void target_copy(uint32_t to, uint32_t from, uint32_t size)
{
    const uint32_t to_reg = a64_registers[to];
    const uint32_t from_reg = a64_registers[from];

    a64_code(0x8B204000 | to_reg << 16 | A64_BASE << 5 | to_reg);
    a64_code(0x8B204000 | from_reg << 16 | A64_BASE << 5 | from_reg);
    copy_units(to_reg, from_reg, size / 4, 4);
    copy_units(to_reg, from_reg, size % 4, 1);
}
