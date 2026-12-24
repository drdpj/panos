/* Where variables are: in the frame of a procedure, or always at the same place. */
#include "names_private.h"
#include "object.h"
#include "target.h"

struct entity *names_new_entity(enum place place)
{
    struct entity *const entity = native_allocate(sizeof *entity);

    entity->place = place;
    entity->home = -1;
    return entity;
}

/* The frame grows down, and the parameters are above it. */
void names_place_local(struct procedure *procedure, struct entity *entity, uint32_t size,
                       bool is_parameter)
{
    entity->place = PLACE_FRAME;
    entity->owner = procedure;
    if (is_parameter) {
        entity->offset = target_first_argument + (int32_t)procedure->argument_size;
        procedure->argument_size += (size + WORD - 1) / WORD * WORD;
    } else {
        procedure->frame_size += (size + WORD - 1) / WORD * WORD;
        entity->offset = -(int32_t)procedure->frame_size;
    }
    target_add_local(procedure, entity);
}

struct entity *names_new_parameter(struct procedure *procedure)
{
    struct entity *const entity = names_new_entity(PLACE_FRAME);

    entity->shape = names_shape(TYPE_WORD);
    names_place_local(procedure, entity, WORD, true);
    return entity;
}

void names_move_to_data(struct entity *entity)
{
    entity->place = PLACE_DATA;
    entity->symbol = object_symbol(0, 0);
    object_define(entity->symbol, SECTION_ZERO, object_reserve_zeros(entity->shape.size));
}

struct entity *names_new_local(struct procedure *procedure, enum type type)
{
    struct entity *const entity = names_new_entity(PLACE_FRAME);

    entity->shape = names_shape(type);
    entity->is_brief = true;
    names_place_local(procedure, entity, entity->shape.size, false);
    return entity;
}
