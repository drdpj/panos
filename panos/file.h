/* File: files and directories. The names of the procedures are Acorn's.

   A file's name can begin with a device, such as "adfs:$.Src.Hello-mod". Without one, it is in the
   directory that File_SetWorkingDirectory chose. What follows the '-' is its extension, of up to 4
   characters. On an Acorn disc the file is kept as "$.Src._mod.Hello", so that the extension
   doesn't take room in the name. */
#ifndef FILE_H
#define FILE_H

#include "panos.h"
#include "time_and_date.h"

/* What a file can be. */
enum {
    FILE_IS_MISSING = 0,
    FILE_IS_FILE = 1,
    FILE_IS_DIRECTORY = 2,
};

struct file_information {
    address_t load;
    address_t execute;
    uint32_t length;
    uint32_t attributes; /* those of the BBC Micro's OSFILE */
};

/* What is told about a file in a directory. */
struct directory_information {
    uint32_t is_directory;
    struct file_information file;
    struct time_stamp date; /* 0 if it has none */
};

/* These are called for each file in turn. "argument" is what the caller gave: a
   number or a pointer. If one returns an
   error, the rest of the files are passed over. */
typedef result_t (*file_visitor_t)(const char *name, uint32_t count, uintptr_t argument);
typedef result_t (*file_information_visitor_t)(const char *name, uint32_t count,
                                               const struct directory_information *information,
                                               uintptr_t argument);

/* Set this if discs have files with names that aren't Panos's. Then any name is good, and no
   extension is kept in a directory of its own. The name is ours. Acorn: +10 in module 21's
   variables, where 0 means this */
extern bool file_has_other_names;

/* Files. (file.c) */
result_t File_Logon(const char *device, uint32_t count, const char *user, uint32_t user_count);
result_t File_Logoff(const char *device, uint32_t count, const char *user, uint32_t user_count);
result_t File_SetWorkingDirectory(const char *name, uint32_t count);
result_t File_GetWorkingDirectory(char *name, uint32_t count, uint32_t *length);
result_t File_CreateFile(const char *name, uint32_t count, uint32_t length);
result_t File_CreateDirectory(const char *name, uint32_t count);
result_t File_DeleteFile(const char *name, uint32_t count);
result_t File_RenameFile(const char *old_name, uint32_t old_count, const char *new_name,
                         uint32_t new_count);
result_t File_LoadFile(const char *name, uint32_t count, uint32_t length, address_t address);
result_t File_SaveFile(const char *name, uint32_t count, uint32_t length, address_t address);
result_t File_GetFileInformation(struct file_information *information, struct time_stamp *date,
                                 const char *name, uint32_t count);
result_t File_SetFileInformation(const char *name, uint32_t count,
                                 const struct file_information *information,
                                 const struct time_stamp *date);
result_t File_SetDateStamp(const char *name, uint32_t count, const struct time_stamp *date);
result_t File_GetDateStamp(struct time_stamp *date, const char *name, uint32_t count);
result_t File_Touch(const char *name, uint32_t count);
result_t File_StoreFileAddress(address_t *address, uint32_t *length, const char *name,
                               uint32_t count);

/* Names. (file_name.c, file_replace.c) */
result_t File_PhysicalFileName(char *device, uint32_t device_count, uint32_t *device_length,
                               char *path, uint32_t path_count, uint32_t *path_length,
                               const char *name, uint32_t count);
bool File_IsWild(const char *name, uint32_t count);
result_t File_FileReplace(char *text, uint32_t count, uint32_t *length, const char *old,
                          uint32_t old_count, const char *name, uint32_t name_count,
                          const char *new, uint32_t new_count);

/* Directories. (file_physical.c, file_directory.c, file_expand.c) */
result_t File_PhysicalDirRead(const char *name, uint32_t count, file_visitor_t visitor,
                              uintptr_t argument);
result_t File_PhysicalDirReadWithInfo(const char *name, uint32_t count,
                                      file_information_visitor_t visitor, uintptr_t argument);
result_t File_InitDirRead(address_t *handle, const char *name, uint32_t count,
                          uint32_t with_information, uint32_t without_extensions,
                          const char *extension, uint32_t extension_count);
result_t File_GetDirEntry(char *name, uint32_t count, uint32_t *length,
                          struct directory_information *information, uint32_t index,
                          address_t handle);
result_t File_EndDirRead(address_t handle);
result_t File_Expand(const char *name, uint32_t count, file_visitor_t visitor, uintptr_t argument,
                     uint32_t without_extensions);
result_t File_ExpandWithInfo(const char *name, uint32_t count, file_information_visitor_t visitor,
                             uintptr_t argument, uint32_t without_extensions);

/* The same, but an error is signalled and not returned. Those that lack the "length" return it,
   and File_XStoreFileAddress returns the address.
   (file_signal.c) */
void File_XLogon(const char *device, uint32_t count, const char *user, uint32_t user_count);
void File_XLogoff(const char *device, uint32_t count, const char *user, uint32_t user_count);
void File_XSetWorkingDirectory(const char *name, uint32_t count);
uint32_t File_XGetWorkingDirectory(char *name, uint32_t count);
void File_XCreateFile(const char *name, uint32_t count, uint32_t length);
void File_XCreateDirectory(const char *name, uint32_t count);
void File_XDeleteFile(const char *name, uint32_t count);
void File_XRenameFile(const char *old_name, uint32_t old_count, const char *new_name,
                      uint32_t new_count);
void File_XLoadFile(const char *name, uint32_t count, uint32_t length, address_t address);
void File_XSaveFile(const char *name, uint32_t count, uint32_t length, address_t address);
uint32_t File_XGetFileInformation(struct file_information *information, struct time_stamp *date,
                                  const char *name, uint32_t count);
uint32_t File_XSetFileInformation(const char *name, uint32_t count,
                                  const struct file_information *information,
                                  const struct time_stamp *date);
void File_XSetDateStamp(const char *name, uint32_t count, const struct time_stamp *date);
void File_XGetDateStamp(struct time_stamp *date, const char *name, uint32_t count);
void File_XTouch(const char *name, uint32_t count);
uint32_t File_XPhysicalDirRead(const char *name, uint32_t count, file_visitor_t visitor,
                               uintptr_t argument);
uint32_t File_XPhysicalDirReadWithInfo(const char *name, uint32_t count,
                                       file_information_visitor_t visitor, uintptr_t argument);
uint32_t File_XPhysicalFileName(char *device, uint32_t device_count, char *path,
                                uint32_t path_count, uint32_t *path_length, const char *name,
                                uint32_t count);
address_t File_XStoreFileAddress(uint32_t *length, const char *name, uint32_t count);
uint32_t File_XInitDirRead(address_t *handle, const char *name, uint32_t count,
                           uint32_t with_information, uint32_t without_extensions,
                           const char *extension, uint32_t extension_count);
uint32_t File_XGetDirEntry(char *name, uint32_t count, struct directory_information *information,
                           uint32_t index, address_t handle);
void File_XEndDirRead(address_t handle);
uint32_t File_XExpand(const char *name, uint32_t count, file_visitor_t visitor, uintptr_t argument,
                      uint32_t without_extensions);
uint32_t File_XExpandWithInfo(const char *name, uint32_t count, file_information_visitor_t visitor,
                              uintptr_t argument, uint32_t without_extensions);
uint32_t File_XFileReplace(char *text, uint32_t count, const char *old, uint32_t old_count,
                           const char *name, uint32_t name_count, const char *new,
                           uint32_t new_count);

/* Checks that a string could be the name of a file. "logical" is false for a name that is as the
   disc has it, with '_' and not '-'. The name is ours. (file_name.c) */
result_t File_CheckName(char *name, uint32_t count, bool logical);

#endif
