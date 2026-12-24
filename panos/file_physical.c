/* File: reading a directory as the disc has it. From Panos 1.40, module 21. */
#include "file_private.h"

/* What is done with a file in a directory. The visitors are given the length of the name, without
   the zero byte after it. Module 29 did that in the original. Acorn: 0B8EF, 0B93C, 0B988 */
typedef result_t (*listed_visitor_t)(const struct listed_file *file, const void *context);

/* A caller's procedure and its argument. */
struct plain_visit {
    file_visitor_t visitor;
    uintptr_t argument;
};

struct information_visit {
    file_information_visitor_t visitor;
    uintptr_t argument;
};

/* Gets the list of files from the driver, and visits each. After an error the rest aren't visited,
   but the list still has to be given back. Returns how many were visited, or the error.
   FAULT: if an event has to be dealt with, this ends at once, and the rest of the list is never
   given back. Acorn: 04E30, 04ECA */
static result_t visit_all(const char *name, uint32_t count, bool logical, listed_visitor_t visit,
                          const void *context)
{
    address_t next = NIL;
    result_t result = File_CallDriver(DRIVER_LIST, name, count, &next, logical);
    result_t visited = 0;

    while (next != NIL) {
        const struct listed_file *file = AT(next);
        address_t address = next;

        if (handler_event_waiting != 0) {
            return handler_event_error;
        }
        if (result >= 0) {
            result = visit(file, context);
            if (result >= 0) {
                visited++;
            }
        }
        next = file->next;
        Storage_Deallocate(&address);
    }
    return result < 0 ? result : visited;
}

static result_t visit_plain(const struct listed_file *file, const void *context)
{
    const struct plain_visit *visit = context;

    return visit->visitor(file->name, String_LengthC(file->name, sizeof file->name),
                          visit->argument);
}

static result_t visit_with_information(const struct listed_file *file, const void *context)
{
    const struct information_visit *visit = context;
    const struct directory_information information = {
        .is_directory = file->is_directory,
        .file = {file->load, file->execute, file->length, file->attributes},
        .date = {file->date[0], file->date[1]},
    };

    return visit->visitor(file->name, String_LengthC(file->name, sizeof file->name), &information,
                          visit->argument);
}

/* Acorn: 04ECA */
result_t File_PhysicalDirRead(const char *name, uint32_t count, file_visitor_t visitor,
                              uintptr_t argument)
{
    const struct plain_visit visit = {visitor, argument};

    return visit_all(name, count, true, visit_plain, &visit);
}

/* Acorn: 04F9F */
result_t File_PhysicalDirReadWithInfo(const char *name, uint32_t count,
                                      file_information_visitor_t visitor, uintptr_t argument)
{
    const struct information_visit visit = {visitor, argument};

    return visit_all(name, count, true, visit_with_information, &visit);
}

/* For File itself. The name is as the disc has it. Acorn: 04FB6 */
result_t File_VisitPhysical(const char *name, uint32_t count, file_information_visitor_t visitor,
                            uintptr_t argument)
{
    const struct information_visit visit = {visitor, argument};

    return visit_all(name, count, false, visit_with_information, &visit);
}
