/* The sizes of things. */
#include "names.h"

enum {
    WORD = 4,
};

uint32_t names_size_of(const struct shape *shape)
{
    switch (shape->type) {
    case TYPE_BYTE:
        return 1;
    case TYPE_SHORT:
        return 2;
    case TYPE_DOUBLE:
        return 8;
    case TYPE_SET:
        return 32;
    case TYPE_RECORD:
        return shape->format->size;
    default:
        return WORD;
    }
}

enum type names_type(uint32_t code)
{
    enum {
        CODE_BOOLEAN = 11,
        CODE_SET = 12,
    };

    if (code == CODE_BOOLEAN) {
        return TYPE_BYTE;
    }
    return code == CODE_SET ? TYPE_SET : (enum type)code;
}

struct shape names_shape(enum type type)
{
    struct shape shape = {.type = type};

    if (type != TYPE_RECORD) {
        shape.size = names_size_of(&shape);
    }
    return shape;
}

uint32_t names_align(uint32_t offset, const struct shape *shape)
{
    const uint32_t alignment =
        shape->size < WORD && shape->type != TYPE_RECORD ? shape->size : WORD;

    return (offset + alignment - 1) / alignment * alignment;
}
