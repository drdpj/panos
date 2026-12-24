/* 32-bit ARM: procedures, jumps and calls. */
#include "arm_code.h"
#include "jumps.h"

/* The frame has its caller's R11 and the return address before the parameters. */
const int32_t target_first_argument = 8;

/* ---- A procedure ---- */

/* The registers that are kept, as bits. There must be an even number of them, so that the stack is
   a multiple of 8. */
static uint32_t kept_bits(uint32_t kept_count)
{
    const uint32_t even = (kept_count + 1) / 2 * 2;

    return ((1u << even) - 1) << target_work_registers;
}

void target_start(uint32_t frame_size, uint32_t kept_count)
{
    jumps_start();
    arm_code(ARM_ALWAYS | 0x092D0000 | 1u << ARM_FRAME | 1u << ARM_LINK);
    arm_code(ARM_ALWAYS | 0x01A00000 | ARM_FRAME << 12 | ARM_STACK);
    arm_add_number(ARM_STACK, ARM_STACK, -(int32_t)frame_size);
    if (kept_count != 0) {
        arm_code(ARM_ALWAYS | 0x092D0000 | kept_bits(kept_count));
    }
}

void target_set_stack(uint32_t frame_size, uint32_t kept_count)
{
    const uint32_t size = frame_size + (4 * ((kept_count + 1) / 2 * 2));

    arm_add_number(ARM_STACK, ARM_FRAME, -(int32_t)size);
}

void target_return(uint32_t frame_size, uint32_t kept_count)
{
    if (kept_count != 0) {
        target_set_stack(frame_size, kept_count);
        arm_code(ARM_ALWAYS | 0x08BD0000 | kept_bits(kept_count));
    }
    arm_code(ARM_ALWAYS | 0x01A00000 | ARM_STACK << 12 | ARM_FRAME);
    arm_code(ARM_ALWAYS | 0x08BD0000 | 1u << ARM_FRAME | 1u << ARM_PC);
}

/* A jump has its distance in words, from two instructions further. */
void target_finish(void)
{
    arm_put_numbers(false);
    for (uint32_t i = 0; i < jumps_count(); i++) {
        const struct jump *const jump = jumps_get(i);
        const uint32_t distance = (jump->to - (jump->at + 8)) >> 2 & 0xFFFFFF;

        object_put_code(jump->at, object_get_code(jump->at) | distance);
    }
}

/* ---- Jumps ---- */

static uint32_t condition_bits(enum condition condition)
{
    static const uint8_t numbers[] = {
        [IF_EQUAL] = 0x0,   [IF_NOT_EQUAL] = 0x1,   [IF_LESS] = 0xB,  [IF_NOT_LESS] = 0xA,
        [IF_GREATER] = 0xC, [IF_NOT_GREATER] = 0xD, [IF_BELOW] = 0x3, [IF_NOT_BELOW] = 0x2,
        [IF_ABOVE] = 0x8,   [IF_NOT_ABOVE] = 0x9,
    };

    return (uint32_t)numbers[condition] << 28;
}

void target_label(int32_t label)
{
    jumps_place(label, object_code_size());
}

/* Numbers may be put before the instruction, so its place is only known after it. */
void target_jump(int32_t label)
{
    arm_code(ARM_ALWAYS | 0x0A000000);
    jumps_add(label, object_code_size() - 4);
}

void target_jump_if(enum condition condition, int32_t label)
{
    arm_code(condition_bits(condition) | 0x0A000000);
    jumps_add(label, object_code_size() - 4);
}

void target_set(enum condition condition, uint32_t to)
{
    arm_code(ARM_ALWAYS | 0x03A00000 | to << 12);
    arm_code(condition_bits(condition) | 0x03A00001 | to << 12);
}

/* ---- Calls ---- */

static int32_t rounded(uint32_t size)
{
    return (int32_t)((size + 7) / 8 * 8);
}

void target_make_room(uint32_t size)
{
    arm_add_number(ARM_STACK, ARM_STACK, -rounded(size));
}

void target_drop_room(uint32_t size)
{
    arm_add_number(ARM_STACK, ARM_STACK, rounded(size));
}

void target_store_argument(uint32_t from, uint32_t offset)
{
    if (offset < 4096) {
        arm_code(ARM_ALWAYS | 0x05800000 | ARM_STACK << 16 | from << 12 | offset);
    } else {
        arm_add_number(ARM_SCRATCH, ARM_STACK, (int32_t)offset);
        arm_code(ARM_ALWAYS | 0x05800000 | ARM_SCRATCH << 16 | from << 12);
    }
}

void target_argument_address(uint32_t to, uint32_t offset)
{
    arm_code(ARM_ALWAYS | 0x00400000 | ARM_STACK << 16 | to << 12 | ARM_BASE);
    arm_add_number(to, to, (int32_t)offset);
}

void target_call(uint32_t symbol)
{
    arm_code(ARM_ALWAYS | 0x0B000000);
    object_add_change(SECTION_CODE, object_code_size() - 4, symbol, CHANGE_CALL_ARM);
}

void target_call_register(uint32_t reg)
{
    arm_code(ARM_ALWAYS | 0x00800000 | ARM_BASE << 16 | ARM_SCRATCH << 12 | reg);
    arm_code(ARM_ALWAYS | 0x012FFF30 | ARM_SCRATCH);
}

void target_reserve(uint32_t reg)
{
    arm_code(ARM_ALWAYS | 0x00400000 | ARM_STACK << 16 | ARM_STACK << 12 | reg);
    arm_code(ARM_ALWAYS | 0x00400000 | ARM_STACK << 16 | reg << 12 | ARM_BASE);
}

void target_leave(uint32_t reg, uint32_t symbol)
{
    arm_code(ARM_ALWAYS | 0x00800000 | ARM_BASE << 16 | ARM_FRAME << 12 | reg);
    arm_code(ARM_ALWAYS | 0x0A000000);
    object_add_change(SECTION_CODE, object_code_size() - 4, symbol, CHANGE_CALL_ARM);
}

/* Copies some units of 4 bytes or 1, with a loop. Both registers move on. */
static void copy_units(uint32_t to, uint32_t from, uint32_t count, uint32_t size)
{
    const uint32_t one_byte = size == 1 ? 1u << 22 : 0;

    if (count == 0) {
        return;
    }
    arm_number(ARM_SCRATCH, (int32_t)count);
    arm_put_numbers(true); /* so that they don't come inside the loop */
    arm_code(ARM_ALWAYS | 0x04900000 | one_byte | from << 16 | ARM_LINK << 12 | size);
    arm_code(ARM_ALWAYS | 0x04800000 | one_byte | to << 16 | ARM_LINK << 12 | size);
    arm_code(ARM_ALWAYS | 0x02500001 | ARM_SCRATCH << 16 | ARM_SCRATCH << 12);
    arm_code(0x1A000000 | (uint32_t)(-5 & 0xFFFFFF)); /* back to the first, if it isn't 0 */
}

void target_copy(uint32_t to, uint32_t from, uint32_t size)
{
    arm_code(ARM_ALWAYS | 0x00800000 | ARM_BASE << 16 | to << 12 | to);
    arm_code(ARM_ALWAYS | 0x00800000 | ARM_BASE << 16 | from << 12 | from);
    copy_units(to, from, size / 4, 4);
    copy_units(to, from, size % 4, 1);
}
