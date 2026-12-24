/* x86: procedures, jumps and calls. */
#include "jumps.h"
#include "x86_code.h"

/* The frame has its caller's EBP and the return address before the parameters. */
const int32_t target_first_argument = 8;

/* ---- A procedure ---- */

void target_start(uint32_t frame_size, uint32_t kept_count)
{
    jumps_start();
    x86_byte(0x55); /* push EBP */
    x86_move(EBP, ESP);
    x86_byte(0x81);
    x86_byte(0xEC); /* move ESP down */
    x86_word((int32_t)frame_size);
    for (uint32_t i = 0; i < kept_count; i++) {
        x86_byte(0x50 | x86_registers[target_work_registers + i]);
    }
}

void target_return(uint32_t frame_size, uint32_t kept_count)
{
    if (kept_count != 0) {
        target_set_stack(frame_size, kept_count);
    }
    for (uint32_t i = kept_count; i > 0; i--) {
        x86_byte(0x58 | x86_registers[target_work_registers + i - 1]);
    }
    x86_byte(0xC9); /* leave */
    x86_byte(0xC3); /* return */
}

void target_set_stack(uint32_t frame_size, uint32_t kept_count)
{
    const struct operand end = {
        .kind = IN_FRAME,
        .number = -(int32_t)(frame_size + (4 * kept_count)),
    };

    x86_byte(0x8D);
    x86_operand(ESP, &end);
}

void target_finish(void)
{
    for (uint32_t i = 0; i < jumps_count(); i++) {
        const struct jump *const jump = jumps_get(i);

        object_put_code(jump->at, jump->to - (jump->at + 4));
    }
}

/* ---- Jumps ---- */

void target_label(int32_t label)
{
    jumps_place(label, object_code_size());
}

static void put_distance(int32_t label)
{
    jumps_add(label, object_code_size());
    x86_word(0);
}

static uint32_t condition_number(enum condition condition)
{
    static const uint8_t numbers[] = {
        [IF_EQUAL] = 0x4,   [IF_NOT_EQUAL] = 0x5,   [IF_LESS] = 0xC,  [IF_NOT_LESS] = 0xD,
        [IF_GREATER] = 0xF, [IF_NOT_GREATER] = 0xE, [IF_BELOW] = 0x2, [IF_NOT_BELOW] = 0x3,
        [IF_ABOVE] = 0x7,   [IF_NOT_ABOVE] = 0x6,
    };

    return numbers[condition];
}

void target_jump(int32_t label)
{
    x86_byte(0xE9);
    put_distance(label);
}

void target_jump_if(enum condition condition, int32_t label)
{
    x86_byte(0x0F);
    x86_byte(0x80 | condition_number(condition));
    put_distance(label);
}

void target_set(enum condition condition, uint32_t to)
{
    const uint32_t reg = x86_registers[to];

    x86_byte(0x0F);
    x86_byte(0x90 | condition_number(condition));
    x86_byte(0xC0 | reg);
    x86_byte(0x0F); /* the other bytes are 0 */
    x86_byte(0xB6);
    x86_byte(0xC0 | reg << 3 | reg);
}

/* ---- Calls ---- */

static void move_stack(uint32_t part, uint32_t size)
{
    if (size != 0) {
        x86_byte(0x81);
        x86_byte(0xC0 | part << 3 | ESP);
        x86_word((int32_t)size);
    }
}

void target_make_room(uint32_t size)
{
    move_stack(5, size);
}

void target_drop_room(uint32_t size)
{
    move_stack(0, size);
}

void target_store_argument(uint32_t from, uint32_t offset)
{
    x86_byte(0x89);
    x86_stack_operand(x86_registers[from], (int32_t)offset);
}

void target_argument_address(uint32_t to, uint32_t offset)
{
    x86_byte(0x8D);
    x86_stack_operand(x86_registers[to], (int32_t)offset);
}

void target_call(uint32_t symbol)
{
    x86_byte(0xE8);
    object_add_change(SECTION_CODE, object_code_size(), symbol, CHANGE_CALL_X86);
    x86_word(0);
}

void target_call_register(uint32_t reg)
{
    x86_byte(0xFF);
    x86_byte(0xD0 | x86_registers[reg]);
}

void target_reserve(uint32_t reg)
{
    const struct operand size = {.kind = IN_REGISTER, .reg = reg};

    x86_byte(0x2B); /* take it from ESP */
    x86_operand(ESP, &size);
    x86_move(x86_registers[reg], ESP);
}

void target_leave(uint32_t reg, uint32_t symbol)
{
    x86_move(EBP, x86_registers[reg]);
    x86_byte(0xE9);
    object_add_change(SECTION_CODE, object_code_size(), symbol, CHANGE_CALL_X86);
    x86_word(0);
}

/* The instruction that copies many bytes has registers of its own. */
void target_copy(uint32_t to, uint32_t from, uint32_t size)
{
    x86_byte(0x50 | ESI);
    x86_byte(0x50 | EDI);
    x86_byte(0x50 | x86_registers[from]);
    x86_byte(0x50 | x86_registers[to]);
    x86_byte(0x58 | EDI);
    x86_byte(0x58 | ESI);
    x86_byte(0xB8 | ECX);
    x86_word((int32_t)(size / 4));
    x86_byte(0xF3);
    x86_byte(0xA5); /* words */
    if (size % 4 != 0) {
        x86_byte(0xB8 | ECX);
        x86_word((int32_t)(size % 4));
        x86_byte(0xF3);
        x86_byte(0xA4);
    }
    x86_byte(0x58 | EDI);
    x86_byte(0x58 | ESI);
}
