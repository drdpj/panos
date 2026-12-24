/* Procedures that are inside others, as Pascal has. Each of those is given the address of the frame
   of the one outside it, its link, and that has the link of the next. The main program's variables
   need no link: any that another procedure uses get a place that is always the same. */
#include "build.h"
#include "object.h"

/* Follows the links from this procedure to the frame of another that it is inside. */
struct node *build_frame_of(const struct procedure *owner)
{
    const struct procedure *at = build_procedure();
    struct node *frame = tree_address(at->frame, 0);

    if (owner->is_program && at != owner) {
        if (owner->main_frame->place == PLACE_NOWHERE) {
            names_move_to_data(owner->main_frame);
        }
        return build_load(owner->main_frame);
    }
    while (at != owner) {
        if (!at->outside || !at->link) {
            native_fail("the I-code uses the frame of a procedure that this isn't inside");
            return frame;
        }
        frame =
            at == build_procedure()
                ? build_load(at->link)
                : tree_load(TYPE_WORD, tree_binary(OP_ADD, frame, tree_number(at->link->offset)));
        at = at->outside;
    }
    return frame;
}

struct node *build_address_of(struct entity *entity)
{
    const struct procedure *const owner = entity->owner;

    if (entity->place != PLACE_FRAME || !owner || owner == build_procedure()) {
        return tree_address(entity, 0);
    }
    if (owner->is_program) {
        names_move_to_data(entity);
        return tree_address(entity, 0);
    }
    entity->has_address = true;
    return tree_binary(OP_ADD, build_frame_of(owner), tree_number(entity->offset));
}

struct node *build_link_for(struct entity *procedure)
{
    if (procedure->is_parameter) { /* it was given with the address */
        return tree_load(TYPE_WORD,
                         tree_binary(OP_ADD, build_address_of(procedure), tree_number(4)));
    }
    if (!procedure->owner || procedure->owner->is_program) {
        return 0;
    }
    return build_frame_of(procedure->owner);
}

/* Goes to a label in a procedure outside this one. */
void build_leave(struct entity *label)
{
    struct node *const frame = build_frame_of(label->owner);

    if (!label->is_jumped_into) {
        label->is_jumped_into = true;
        label->symbol = object_symbol(0, 0);
        label->owner->can_be_resumed = true;
    }
    struct statement *const statement = build_statement(DO_LEAVE);
    statement->a = frame;
    statement->entity = label;
}
