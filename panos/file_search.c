/* File: finding the files of a directory as programs see them. From Panos 1.40, module 21.

   On an Acorn disc, "Hello-mod" is kept as "_mod.Hello". So to list "$.Src", this also looks in
   "$.Src._mod" and the others like it, and puts the extensions back. The files are kept in the heap
   and sorted. Then a program can get each by its number.

   Not here: how DFS discs keep extensions. See file.c. */
#include "file_private.h"
#include "list.h"

enum {
    SMALL_FOUND_FILE = 4, /* a struct found_file with only the name */
};

/* While a directory is being read, the files are in a list. */
struct link {
    address_t next;
    address_t file;
};

/* What the procedures that visit each file need. */
struct search {
    char path[PATH_COUNT]; /* the directory */
    char unused_1[2];
    char extension[FILE_NAME_COUNT]; /* "-mod" if only those are wanted, or "_mod" */
    char unused_2;
    address_t directory;
    uint32_t with_information;
    uint32_t without_extensions;
    address_t files; /* a list of struct link */
};

/* ---- Collecting the files ---- */

/* Adds a file to the list. Acorn: 05E51 */
static result_t add(struct search *search, const char *name, uint32_t count,
                    const struct directory_information *information)
{
    struct directory *directory = AT(search->directory);
    address_t link_address;
    address_t file_address;

    Storage_Allocate(&link_address, sizeof(struct link));
    struct link *link = AT(link_address);
    Storage_Allocate(&file_address,
                     search->with_information ? sizeof(struct found_file) : SMALL_FOUND_FILE);
    link->file = file_address;
    struct found_file *file = AT(file_address);
    file->name = ADDRESS_OF(String_CopyCS(name, count));
    if (search->with_information) {
        file->file = information->file;
        file->date = information->date;
        file->kind = information->is_directory + 1;
    }
    List_AddFirst(&search->files, link_address);
    directory->count++;
    return 0;
}

/* Visits the files of a directory for an extension, such as "_mod". Acorn: 05DF0 */
static result_t visit_extension(const char *name, uint32_t count,
                                const struct directory_information *information, uintptr_t argument)
{
    struct search *search = (struct search *)argument;
    char whole[FILE_NAME_COUNT];
    uint32_t length = String_LengthC(name, count);

    String_ConcatCC(name, count, search->extension, sizeof search->extension, whole, sizeof whole);
    whole[length] = '-';
    return add(search, whole, sizeof whole, information);
}

/* Visits the files of the directory itself. When it finds a directory for an extension, looks in
   that too. Acorn: 05D09 */
static result_t visit_all(const char *name, uint32_t count,
                          const struct directory_information *information, uintptr_t argument)
{
    struct search *search = (struct search *)argument;
    char path[FULL_NAME_COUNT];

    if (name[0] != '_') {
        return add(search, name, count, information);
    }
    if (search->without_extensions) {
        return 0;
    }
    String_CopyCC(name, count, search->extension, sizeof search->extension);
    File_Join(search->path, sizeof search->path, search->extension, sizeof search->extension, path,
              sizeof path);
    return File_VisitPhysical(path, sizeof path, visit_extension, argument);
}

/* Visits the files of a device that keeps names as they are. Those without the extension that is
   wanted are passed over.
   FAULT: capitals matter here, but nowhere else in names. So "*-txt" doesn't find "README-TXT".
   Acorn: 05D82 */
static result_t visit_plain(const char *name, uint32_t count,
                            const struct directory_information *information, uintptr_t argument)
{
    struct search *search = (struct search *)argument;
    uint32_t length = String_LengthC(name, count);
    uint32_t wanted = String_LengthC(search->extension, sizeof search->extension);

    if (wanted != 0) {
        if (length <= wanted) {
            return 0;
        }
        for (uint32_t i = 0; i < wanted; i++) {
            if (name[length - wanted + i] != search->extension[i]) {
                return 0;
            }
        }
    }
    return add(search, name, count, information);
}

/* ---- Reading a directory ---- */

/* If a filter ends with an extension that has no '*' or '?', copies that, with its '-'. */
static bool get_extension(const char *filter, uint32_t count, char *extension)
{
    uint32_t length = String_LengthC(filter, count);

    extension[0] = 0;
    for (uint32_t i = length; i > 0; i--) {
        char c = filter[i - 1];

        if (c == '?' || c == '*' || c == '.') {
            return false;
        }
        if (c == '-') {
            uint32_t size = length - i + 1; /* with the '-' */

            if (size == 1 || size > EXTENSION_COUNT) {
                return false;
            }
            String_ExtractCC(filter, count, i - 1, length, extension, EXTENSION_COUNT);
            return true;
        }
    }
    return false;
}

/* Does a device keep extensions in directories of their own? */
static bool has_extension_directories(char *device)
{
    struct device_type type = {.flags = 0};

    String_ConcatCC(device, DEVICE_PART_COUNT, ":", 2, device, DEVICE_PART_COUNT);
    (void)IO_FullDeviceType(&type, device, DEVICE_PART_COUNT);
    return type.rest[0] != 0 && !file_has_other_names;
}

/* Finds the files with one extension. If there is no directory for it, there are none. */
static result_t find_extension(struct search *search)
{
    char path[PATH_COUNT];

    search->extension[0] = '_';
    File_Join(search->path, sizeof search->path, search->extension, sizeof search->extension, path,
              sizeof path);
    result_t result = File_VisitPhysical(path, sizeof path, visit_extension, (uintptr_t)search);
    if (handler_event_waiting == 0 && result < 0 &&
        File_Kind(path, sizeof path) == FILE_IS_MISSING) {
        return 0;
    }
    return result;
}

/* Gives back the record of a file, and sets its address to NIL. */
void File_DisposeFound(address_t *address)
{
    char *name = AT(((const struct found_file *)AT(*address))->name);

    String_Dispose(&name);
    Storage_Deallocate(address);
}

/* Gives back everything, after an error. */
static void give_back(address_t files, address_t directory)
{
    while (files != NIL) {
        address_t address = files;
        struct link *link = AT(address);

        files = link->next;
        File_DisposeFound(&link->file);
        Storage_Deallocate(&address);
    }
    Storage_Deallocate(&directory);
}

/* Is the name of one file before that of another? Capitals don't matter. Acorn: 05F85 */
static bool is_before(address_t a, address_t b)
{
    const struct found_file *first = AT(a);
    const struct found_file *second = AT(b);

    return String_CompareSS(AT(first->name), AT(second->name), false) == STRING_LESS;
}

/* Moves the files from the list to an array, and sorts them. */
static void make_array(struct directory *directory, address_t files)
{
    if (directory->count == 0) {
        return;
    }
    Storage_Allocate(&directory->files, directory->count * (uint32_t)sizeof(address_t));
    address_t *array = AT(directory->files);
    for (uint32_t i = 0; i < directory->count; i++) {
        address_t address = files;
        const struct link *link = AT(address);

        array[i] = link->file;
        files = link->next;
        Storage_Deallocate(&address);
    }
    Sort_Items(array, directory->count, is_before);
}

/* Does the search, and puts the files in search->files. */
static result_t find_files(struct search *search, bool extension_directories, bool one_extension)
{
    if (!extension_directories) {
        return File_VisitPhysical(search->path, sizeof search->path, visit_plain,
                                  (uintptr_t)search);
    }
    if (one_extension) {
        return find_extension(search);
    }
    return File_VisitPhysical(search->path, sizeof search->path, visit_all, (uintptr_t)search);
}

/* Reads a directory, and sets *handle. Returns how many files there are. If the filter ends with an
   extension, only files with that are found, but the rest of the filter isn't looked at.
   FAULT: this doesn't check that there is room in the heap for what it keeps. Acorn: 05617 */
result_t File_ReadDirectory(address_t *handle, const char *name, uint32_t count,
                            uint32_t with_information, uint32_t without_extensions,
                            const char *filter, uint32_t filter_count, bool logical)
{
    char device[DEVICE_PART_COUNT];
    char path[PATH_COUNT];
    char extension[EXTENSION_COUNT];
    uint32_t length;
    address_t search_address;

    if (File_Kind(name, count) != FILE_IS_DIRECTORY) {
        return File_NameError(FILE_NO_DIRECTORY, name, count);
    }
    result_t result = File_FullName(device, sizeof device, &length, path, sizeof path, &length,
                                    name, count, logical);
    if (result < 0) {
        return result;
    }
    bool one_extension = get_extension(filter, filter_count, extension);
    bool extension_directories = has_extension_directories(device);

    Storage_Allocate(handle, sizeof(struct directory));
    struct directory *directory = AT(*handle);
    directory->magic = MAGIC_OPEN_DIRECTORY;
    directory->with_information = with_information;
    directory->count = 0;

    Storage_Allocate(&search_address, sizeof(struct search));
    struct search *search = AT(search_address);
    String_CopyCC(name, count, search->path, sizeof search->path);
    search->directory = *handle;
    search->with_information = with_information;
    search->without_extensions = without_extensions;
    search->files = NIL;
    String_CopyCC(extension, sizeof extension, search->extension, sizeof search->extension);
    result = find_files(search, extension_directories, one_extension);
    address_t files = search->files;
    Storage_Deallocate(&search_address);
    if (result < 0) {
        give_back(files, *handle);
        *handle = NIL;
        return result;
    }
    make_array(directory, files);
    return (result_t)directory->count;
}
