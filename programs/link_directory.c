/* Panos's procedures for directories. link.h explains these files. */
#include "link.h"
#include "../panos/file.h"
#include "running_private.h"

/* ---- Visitors ---- */

/* A program has a procedure of its own called for each file. The name may be out of its reach, so
   it gets a copy on its stack. "argument" is the address of the two words that the program gave:
   its procedure, and a number for that. */
static result_t visit(const char *name, uint32_t count, uintptr_t argument)
{
    const uint32_t *given = (const uint32_t *)argument;
    const uint32_t sp = running_cpu.sp;
    const uint32_t length = String_LengthC(name, count);
    const uint32_t arguments[] = {running_push_text(name, length), length, given[1]};
    const result_t result = (result_t)running_call(given[0], arguments, 3, LEVEL_PROCEDURE);

    running_cpu.sp = sp;
    return result;
}

static result_t visit_with_information(const char *name, uint32_t count,
                                       const struct directory_information *information,
                                       uintptr_t argument)
{
    const uint32_t *given = (const uint32_t *)argument;
    const uint32_t sp = running_cpu.sp;
    const uint32_t length = String_LengthC(name, count);
    const address_t copy = running_push(information, sizeof *information);
    const uint32_t arguments[] = {running_push_text(name, length), length, copy, given[1]};
    const result_t result = (result_t)running_call(given[0], arguments, 4, LEVEL_PROCEDURE);

    running_cpu.sp = sp;
    return result;
}

/* ---- File ---- */

VALUE(physical_file_name, File_PhysicalFileName(P(0), a[1], P(2), P(3), a[4], P(5), P(6), a[7]))
VALUE(x_physical_file_name, File_XPhysicalFileName(P(0), a[1], P(2), a[3], P(4), P(5), a[6]))
VALUE(set_working_directory, File_SetWorkingDirectory(P(0), a[1]))
ACTION(x_set_working_directory, File_XSetWorkingDirectory(P(0), a[1]))
VALUE(get_working_directory, File_GetWorkingDirectory(P(0), a[1], P(2)))
VALUE(x_get_working_directory, File_XGetWorkingDirectory(P(0), a[1]))
VALUE(physical_dir_read, File_PhysicalDirRead(P(0), a[1], visit, (uintptr_t)&a[2]))
VALUE(x_physical_dir_read, File_XPhysicalDirRead(P(0), a[1], visit, (uintptr_t)&a[2]))
VALUE(physical_dir_read_with_info,
      File_PhysicalDirReadWithInfo(P(0), a[1], visit_with_information, (uintptr_t)&a[2]))
VALUE(x_physical_dir_read_with_info,
      File_XPhysicalDirReadWithInfo(P(0), a[1], visit_with_information, (uintptr_t)&a[2]))
VALUE(init_dir_read, File_InitDirRead(P(0), P(1), a[2], a[3], a[4], P(5), a[6]))
VALUE(x_init_dir_read, File_XInitDirRead(P(0), P(1), a[2], a[3], a[4], P(5), a[6]))
VALUE(get_dir_entry, File_GetDirEntry(P(0), a[1], P(2), P(3), a[4], a[5]))
VALUE(x_get_dir_entry, File_XGetDirEntry(P(0), a[1], P(2), a[3], a[4]))
VALUE(end_dir_read, File_EndDirRead(a[0]))
ACTION(x_end_dir_read, File_XEndDirRead(a[0]))
VALUE(is_wild, File_IsWild(P(0), a[1]))
VALUE(file_replace, File_FileReplace(P(0), a[1], P(2), P(3), a[4], P(5), a[6], P(7), a[8]))
VALUE(x_file_replace, File_XFileReplace(P(0), a[1], P(2), a[3], P(4), a[5], P(6), a[7]))
VALUE(expand, File_Expand(P(0), a[1], visit, (uintptr_t)&a[2], a[4]))
VALUE(x_expand, File_XExpand(P(0), a[1], visit, (uintptr_t)&a[2], a[4]))
VALUE(expand_with_info,
      File_ExpandWithInfo(P(0), a[1], visit_with_information, (uintptr_t)&a[2], a[4]))
VALUE(x_expand_with_info,
      File_XExpandWithInfo(P(0), a[1], visit_with_information, (uintptr_t)&a[2], a[4]))
VALUE(create_directory, File_CreateDirectory(P(0), a[1]))
ACTION(x_create_directory, File_XCreateDirectory(P(0), a[1]))
VALUE(logon, File_Logon(P(0), a[1], P(2), a[3]))
ACTION(x_logon, File_XLogon(P(0), a[1], P(2), a[3]))
VALUE(logoff, File_Logoff(P(0), a[1], P(2), a[3]))
ACTION(x_logoff, File_XLogoff(P(0), a[1], P(2), a[3]))

static const struct link_procedure directory_procedures[] = {
    {"PhysicalFileName", {physical_file_name, 8}, {x_physical_file_name, 7}},
    {"SetWorkingDirectory", {set_working_directory, 2}, {x_set_working_directory, 2}},
    {"GetWorkingDirectory", {get_working_directory, 3}, {x_get_working_directory, 2}},
    {"PhysicalDirRead", {physical_dir_read, 4}, {x_physical_dir_read, 4}},
    {
        "PhysicalDirReadWithInfo",
        {physical_dir_read_with_info, 4},
        {x_physical_dir_read_with_info, 4},
    },
    {"InitDirRead", {init_dir_read, 7}, {x_init_dir_read, 7}},
    {"GetDirEntry", {get_dir_entry, 6}, {x_get_dir_entry, 5}},
    {"EndDirRead", {end_dir_read, 1}, {x_end_dir_read, 1}},
    {"IsWild", {is_wild, 2}, {is_wild, 2}},
    {"FileReplace", {file_replace, 9}, {x_file_replace, 8}},
    {"Expand", {expand, 5}, {x_expand, 5}},
    {"ExpandWithInfo", {expand_with_info, 5}, {x_expand_with_info, 5}},
    {"CreateDirectory", {create_directory, 2}, {x_create_directory, 2}},
    {"Logon", {logon, 4}, {x_logon, 4}},
    {"Logoff", {logoff, 4}, {x_logoff, 4}},
};

static const struct link_module modules[] = {
    LINK_MODULE("File", directory_procedures),
};

const struct link_file link_directory = LINK_FILE(modules);
