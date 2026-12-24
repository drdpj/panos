/* Chooses which variables are kept in registers. Each has one for the statements from its first use
   to its last, and those with other statements can have the same. */
#include "native.h"
#include "target.h"

enum {
    MOST_LOOPS = 1024,
    MOST_LABELS = 16384,
    MOST_WEIGHT = 4096,
    MOST_CHOICES = 512, /* the others stay in memory */
};

void target_add_local(struct procedure *procedure, struct entity *entity)
{
    entity->next_local = procedure->locals;
    procedure->locals = entity;
}

/* ---- Uses ---- */

static int32_t number; /* of the statement */
static uint32_t weight;

static void use(struct entity *entity)
{
    if (entity->uses == 0) {
        entity->first_use = number;
    }
    entity->last_use = number;
    entity->uses += weight;
}

/* Whether this is where a whole variable in the frame is. */
static bool is_variable(const struct node *address, enum type type)
{
    const struct entity *const entity = address->entity;

    return address->op == OP_ADDRESS && entity->place == PLACE_FRAME && address->value == 0 &&
           type == entity->shape.type && !entity->is_array && !entity->is_procedure &&
           (type == TYPE_WORD ||
            (entity->is_in_range && (type == TYPE_BYTE || type == TYPE_SHORT)));
}

static void visit_leaf(const struct node *node)
{
    if (node->op == OP_ADDRESS && node->entity->place == PLACE_FRAME) {
        node->entity->has_address = true;
    }
}

/* Goes through a tree. The left side is done with a loop, so only the right one goes deeper.
   NOLINTNEXTLINE(misc-no-recursion): trees are no deeper than the program's expressions */
static void visit(const struct node *node)
{
    while (node) {
        if (node->op == OP_LOAD && is_variable(node->a, node->type)) {
            use(node->a->entity);
            return;
        }
        visit_leaf(node);
        if (node->b) {
            visit(node->b);
        }
        node = node->a;
    }
}

static void visit_statement(const struct statement *statement)
{
    if (statement->kind == DO_STORE && is_variable(statement->a, statement->type)) {
        use(statement->a->entity);
    } else if (statement->kind != DO_CALL || !statement->entity) {
        visit(statement->a);
    }
    visit(statement->b);
    for (const struct argument *a = statement->arguments; a; a = a->next) {
        visit(a->value);
    }
    if (statement->result) {
        use(statement->result);
    }
}

/* ---- Loops ---- */

/* The statements from a label to a jump back to it. */
struct loop {
    int32_t first;
    int32_t last;
};

static struct loop loops[MOST_LOOPS];
static uint32_t loop_count;
static int32_t label_places[MOST_LABELS];

static void find_loops(const struct procedure *procedure)
{
    int32_t at = 0;

    loop_count = 0;
    for (const struct statement *s = procedure->first; s; s = s->next) {
        if (s->kind == DO_LABEL && s->value < MOST_LABELS) {
            label_places[s->value] = at;
        }
        at++;
    }
    at = 0;
    for (const struct statement *s = procedure->first; s; s = s->next) {
        if ((s->kind == DO_JUMP || s->kind == DO_JUMP_IF) && s->value < MOST_LABELS &&
            label_places[s->value] <= at) {
            if (loop_count == MOST_LOOPS) {
                native_fail("a procedure has too many loops");
                return;
            }
            loops[loop_count] = (struct loop){label_places[s->value], at};
            loop_count++;
        }
        at++;
    }
}

/* A variable in several loops, one inside the other, counts for more. */
static uint32_t weight_at(int32_t at)
{
    uint32_t result = 1;

    for (uint32_t i = 0; i < loop_count; i++) {
        if (loops[i].first <= at && at <= loops[i].last && result < MOST_WEIGHT) {
            result *= 4;
        }
    }
    return result;
}

/* A variable that is used in a loop must keep its register for all of it. That can bring it into
   another loop, so this goes on until nothing changes. */
static void extend(struct entity *entity)
{
    bool has_changed = true;

    while (has_changed) {
        has_changed = false;
        for (uint32_t i = 0; i < loop_count; i++) {
            const struct loop *const loop = &loops[i];

            if (entity->first_use > loop->last || entity->last_use < loop->first) {
                continue;
            }
            if (entity->first_use > loop->first) {
                entity->first_use = loop->first;
                has_changed = true;
            }
            if (entity->last_use < loop->last) {
                entity->last_use = loop->last;
                has_changed = true;
            }
        }
    }
}

/* ---- Choosing ---- */

static struct entity *chosen[MOST_CHOICES];
static uint32_t chosen_count;

static bool is_free(int32_t reg, const struct entity *entity)
{
    for (uint32_t i = 0; i < chosen_count; i++) {
        if (chosen[i]->home == reg && chosen[i]->first_use <= entity->last_use &&
            entity->first_use <= chosen[i]->last_use) {
            return false;
        }
    }
    return true;
}

static struct entity *find_busiest(const struct procedure *procedure)
{
    struct entity *busiest = 0;

    for (struct entity *e = procedure->locals; e; e = e->next_local) {
        if (e->uses != 0 && !e->has_address && e->home < 0 &&
            (!busiest || e->uses > busiest->uses)) {
            busiest = e;
        }
    }
    return busiest;
}

/* Notes where every variable is used. */
static void find_uses(struct procedure *procedure)
{
    number = 0;
    for (const struct statement *s = procedure->first; s; s = s->next) {
        weight = weight_at(number);
        visit_statement(s);
        number++;
    }
    for (struct entity *e = procedure->locals; e; e = e->next_local) {
        if (e->offset >= target_first_argument) {
            e->first_use = 0; /* it is loaded at the start */
        }
        if (e->uses != 0 && !e->is_brief) {
            extend(e);
        }
    }
}

uint32_t variables_choose(struct procedure *procedure, uint32_t first_register, uint32_t count)
{
    uint32_t used = 0;

    find_loops(procedure);
    find_uses(procedure);
    chosen_count = 0;
    while (chosen_count < MOST_CHOICES) {
        struct entity *const entity = find_busiest(procedure);

        if (!entity) {
            break;
        }
        for (uint32_t i = 0; i < count && entity->home < 0; i++) {
            if (is_free((int32_t)(first_register + i), entity)) {
                entity->home = (int32_t)(first_register + i);
                used = i + 1 > used ? i + 1 : used;
            }
        }
        if (entity->home < 0) {
            entity->uses = 0; /* it stays in memory */
        }
        chosen[chosen_count] = entity;
        chosen_count++;
    }
    return used;
}
