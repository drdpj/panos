/* Panos's procedures for files. link.h explains these files. */
#include "link.h"
#include "../panos/bbc.h"
#include "../panos/file.h"

/* ---- Loading and saving ---- */

static result_t load(const char *name, uint32_t count, uint32_t length, address_t address)
{
    const result_t result = BBC_FindAddress(&address, length, name, count);

    return result < 0 ? result : File_LoadFile(name, count, length, address);
}

static result_t save(const char *name, uint32_t count, uint32_t length, address_t address)
{
    const result_t result = BBC_FindAddress(&address, length, name, count);

    return result < 0 ? result : File_SaveFile(name, count, length, address);
}

/* For the versions that signal their errors. */
static void signal_error(result_t result)
{
    enum {
        ARGUMENTS = 4,
    };

    if (result < 0) {
        Handler_SystemSignal(result, ARGUMENTS);
    }
}

/* ---- File ---- */

VALUE(get_date_stamp, File_GetDateStamp(P(0), P(1), a[2]))
ACTION(x_get_date_stamp, File_XGetDateStamp(P(0), P(1), a[2]))
VALUE(set_date_stamp, File_SetDateStamp(P(0), a[1], P(2)))
ACTION(x_set_date_stamp, File_XSetDateStamp(P(0), a[1], P(2)))
VALUE(touch, File_Touch(P(0), a[1]))
ACTION(x_touch, File_XTouch(P(0), a[1]))
VALUE(rename_file, File_RenameFile(P(0), a[1], P(2), a[3]))
ACTION(x_rename_file, File_XRenameFile(P(0), a[1], P(2), a[3]))
VALUE(delete_file, File_DeleteFile(P(0), a[1]))
ACTION(x_delete_file, File_XDeleteFile(P(0), a[1]))
VALUE(load_file, load(P(0), a[1], a[2], a[3]))
ACTION(x_load_file, signal_error(load(P(0), a[1], a[2], a[3])))
VALUE(save_file, save(P(0), a[1], a[2], a[3]))
ACTION(x_save_file, signal_error(save(P(0), a[1], a[2], a[3])))
VALUE(store_file_address, File_StoreFileAddress(P(0), P(1), P(2), a[3]))
VALUE(x_store_file_address, File_XStoreFileAddress(P(0), P(1), a[2]))
VALUE(get_file_information, File_GetFileInformation(P(0), P(1), P(2), a[3]))
VALUE(x_get_file_information, File_XGetFileInformation(P(0), P(1), P(2), a[3]))
VALUE(set_file_information, File_SetFileInformation(P(0), a[1], P(2), P(3)))
VALUE(x_set_file_information, File_XSetFileInformation(P(0), a[1], P(2), P(3)))
VALUE(create_file, File_CreateFile(P(0), a[1], a[2]))
ACTION(x_create_file, File_XCreateFile(P(0), a[1], a[2]))

static const struct link_procedure file_procedures[] = {
    {"GetDateStamp", {get_date_stamp, 3}, {x_get_date_stamp, 3}},
    {"SetDateStamp", {set_date_stamp, 3}, {x_set_date_stamp, 3}},
    {"Touch", {touch, 2}, {x_touch, 2}},
    {"RenameFile", {rename_file, 4}, {x_rename_file, 4}},
    {"DeleteFile", {delete_file, 2}, {x_delete_file, 2}},
    {"LoadFile", {load_file, 4}, {x_load_file, 4}},
    {"SaveFile", {save_file, 4}, {x_save_file, 4}},
    {"StoreFileAddress", {store_file_address, 4}, {x_store_file_address, 3}},
    {"GetFileInformation", {get_file_information, 4}, {x_get_file_information, 4}},
    {"SetFileInformation", {set_file_information, 4}, {x_set_file_information, 4}},
    {"CreateFile", {create_file, 3}, {x_create_file, 3}},
};

static const struct link_module modules[] = {
    LINK_MODULE("File", file_procedures),
};

const struct link_file link_file = LINK_FILE(modules);
