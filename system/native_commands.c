/* The prompt's commands for native code. prompt.c lists them.

   "native" has Acorn's C and Pascal compilers use the back end here instead of their own, and
   "link" the linker here. Then they are used in the same way as before, and make native programs.
 */
#include "../hardware/hardware.h"
#include "../native/icode.h"
#include "../native/run.h"
#include "../panos/decode_arg.h"
#include "../panos/file.h"
#include "../panos/program.h"
#include "../panos/utils.h"
#include "prompt.h"

enum {
    LONGEST_NAME = 164,
    MOST_FILES_TO_LINK = 64,
};

/* ---- Files ---- */

/* Loads a whole file. It must be given back. */
static address_t load(const char *name, uint32_t *length)
{
    struct file_information information;
    struct time_stamp date;

    (void)File_XGetFileInformation(&information, &date, name, LONGEST_NAME);
    *length = information.length;
    const address_t address = Store_XAllocate((int32_t)information.length + 1);
    File_XLoadFile(name, LONGEST_NAME, information.length, address);
    return address;
}

static void save_object(const char *name)
{
    const uint32_t length = object_file_size();
    const address_t address = Store_XAllocate((int32_t)length);

    object_write(AT(address));
    File_XSaveFile(name, LONGEST_NAME, length, address);
    (void)Store_Deallocate(address);
}

/* ---- Arguments ---- */

static uint32_t count_of(const char *name, address_t arguments)
{
    return DecodeArg_XGetNumberOfValues(name, String_LengthS(name), arguments);
}

static void get(char *value, const char *name, uint32_t index, address_t arguments)
{
    value[0] = 0;
    if (index <= count_of(name, arguments)) {
        const uint32_t length = DecodeArg_XGetStringArg(value, LONGEST_NAME - 1, name,
                                                        String_LengthS(name), index, arguments);

        value[length] = 0;
    }
}

_Noreturn static void fail(void)
{
    Program_Stop(-1);
    hardware_stop();
}

/* ---- The back end ---- */

/* The keywords are those of Acorn's, as its compilers give them. */
void command_back_end(const char *argument)
{
    static const char keys[] = "ICODE/=1 OPTIONS/=1/I MODULE/=1 AOF/=1 HANDLER/=1 LANG/=1/I";
    const address_t arguments =
        DecodeArg_XDecodeInit(keys, sizeof keys, argument, String_LengthS(argument) + 1);
    char input[LONGEST_NAME];
    char output[LONGEST_NAME];
    char module[LONGEST_NAME];
    uint32_t length = 0;

    get(input, "ICODE", 1, arguments);
    get(output, "AOF", 1, arguments);
    get(module, "MODULE", 1, arguments);
    const address_t code = load(input, &length);
    if (!native_compile(AT(code), length)) {
        prompt_put(module);
        prompt_put(", line ");
        prompt_put_number(icode_line(), 10);
        prompt_put(": ");
        prompt_put(native_failure());
        prompt_put("\n");
        fail();
    }
    save_object(output);
}

/* ---- The linker ---- */

static void link_file(const char *given)
{
    char name[LONGEST_NAME];
    uint32_t length = 0;

    Utils_AddExtension(given, String_LengthS(given), "-aof", name, sizeof name);
    const address_t file = load(name, &length);
    link_add(AT(file), length);
}

/* "hello-aof" becomes "hello". */
static void remove_extension(char *name)
{
    const uint32_t length = String_LengthS(name);

    if (length > 4 && String_EqualNoCaseCC(name + length - 4, 4, "-aof", 4)) {
        name[length - 4] = 0;
    }
}

/* Libraries can be given, as for Acorn's, but native programs find theirs in Panos. */
void command_link(const char *argument)
{
    static const char keys[] = "Object/?/E-aof Library/? Image/K HELP/S MAP/K Biglink/S";
    const address_t arguments =
        DecodeArg_XDecodeInit(keys, sizeof keys, argument, String_LengthS(argument) + 1);
    char name[LONGEST_NAME];
    char image[LONGEST_NAME];
    const uint32_t count = count_of("Object", arguments);

    if (count == 0) {
        prompt_put("link needs the names of some files\n");
        fail();
    }
    link_start();
    for (uint32_t i = 1; i <= count && i <= MOST_FILES_TO_LINK; i++) {
        get(name, "Object", i, arguments);
        link_file(name);
    }
    if (!link_finish()) {
        prompt_put("link: ");
        if (link_name()) {
            prompt_put(link_name());
            prompt_put(": ");
        }
        prompt_put(native_failure());
        prompt_put("\n");
        fail();
    }
    get(image, "Image", 1, arguments);
    if (!image[0]) {
        get(image, "Object", 1, arguments);
        remove_extension(image);
    }
    Utils_AddExtension(image, String_LengthS(image), "-rif", name, sizeof name);
    save_object(name);
}

/* ---- Choosing ---- */

static void set(const char *name, const char *value)
{
    GlobalString_XSetGlobalString(name, String_LengthS(name), value, String_LengthS(value));
}

void command_native(const char *argument)
{
    static const char alias[] = "Alias$link";
    const uint32_t length = String_LengthS(argument);
    const bool is_off = length >= 3 && String_EqualNoCaseCC(argument + length - 3, 3, "off", 3);

    if (is_off) {
        set("LL$be", "PanosLib:LLbe-rif");
        (void)GlobalString_DeleteGlobalString(alias, sizeof alias - 1);
        prompt_put("cc, pascal and link make 32016 programs\n");
    } else {
        set("LL$be", "pc:backend-rif");
        set(alias, "pc:nlink");
        prompt_put("cc, pascal and link make native programs\n");
    }
}
