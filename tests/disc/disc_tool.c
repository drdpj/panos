/* Uses the filing systems in disc/ on a disc image, for adfs_test.py and fat_test.py. It is an
   ordinary program. usage: disc_tool IMAGE

   It reads commands, one on each line, with a tab between the parts. After each it writes the
   result. Numbers are hexadecimal.
     tree                              every file, with its details and a checksum
     get PATH FROM LENGTH              part of a file, in hexadecimal
     put PATH HOST LOAD EXEC ATTRIBUTES
     write PATH FROM HOST              a part of a file, from all of another
     set PATH LOAD EXEC ATTRIBUTES
     rm PATH    mkdir PATH    mv PATH PATH
     fail N                            the Nth write from now, and all after it, are lost */
#include "../../disc/adfs.h"
#include "../../disc/fat.h"
#include "image.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    LINE_SIZE = 4096,
    MOST_PARTS = 6,
    LARGEST_FILE = 8 * 1024 * 1024,
    PATH_SIZE = 1024,
};

/* ---- Commands ---- */

static struct volume *volume;
static uint8_t data[LARGEST_FILE];

static uint32_t checksum(uint32_t length)
{
    uint32_t sum = 0;

    for (uint32_t i = 0; i < length; i++) {
        sum = (sum * 31) + data[i];
    }
    return sum;
}

/* Writes the details of everything in a directory, and in those inside it. */
/* NOLINTNEXTLINE(misc-no-recursion) */
static result_t show_tree(const char *path)
{
    struct file file;
    result_t result = 1;

    for (uint32_t i = 0; result > 0; i++) {
        char inner[PATH_SIZE];

        result = volume->system->list(volume, path, i, &file);
        if (result <= 0) {
            break;
        }
        (void)snprintf(inner, sizeof inner, "%s.%s", path, file.name);
        uint32_t sum = 0;
        if (!file.is_directory) {
            result = volume->system->read(volume, inner, 0, file.length, data);
            sum = checksum(file.length);
        }
        printf("%s\t%c\t%x\t%x\t%x\t%x\t%x\n", inner, file.is_directory ? 'D' : 'F', file.load,
               file.execute, file.length, file.attributes, sum);
        if (file.is_directory) {
            result_t inside = show_tree(inner);
            result = inside < 0 ? inside : 1;
        } else if (result >= 0) {
            result = 1;
        }
    }
    return result;
}

static uint32_t number(const char *text)
{
    return text ? (uint32_t)strtoul(text, 0, 16) : 0;
}

static result_t get(char **part)
{
    uint32_t length = number(part[3]);
    result_t result = volume->system->read(volume, part[1], number(part[2]), length, data);

    for (uint32_t i = 0; result >= 0 && i < length; i++) {
        printf("%02x", data[i]);
    }
    printf("\n");
    return result;
}

/* Reads a whole file of this computer into "data". Returns its length. */
static uint32_t read_host(const char *name)
{
    FILE *host = fopen(name, "rb");

    if (!host) {
        (void)fprintf(stderr, "no such file: %s\n", name);
        exit(EXIT_FAILURE);
    }
    uint32_t length = (uint32_t)fread(data, 1, sizeof data, host);
    (void)fclose(host);
    return length;
}

static result_t write_part(char **part)
{
    uint32_t length = read_host(part[3]);

    return volume->system->write(volume, part[1], number(part[2]), length, data);
}

static result_t put(char **part)
{
    struct file file = {
        .load = number(part[3]),
        .execute = number(part[4]),
        .length = read_host(part[2]),
        .attributes = number(part[5]),
    };
    return volume->system->save(volume, part[1], &file, data);
}

static result_t set(char **part)
{
    struct file file = {
        .load = number(part[2]),
        .execute = number(part[3]),
        .attributes = number(part[4]),
    };

    return volume->system->set(volume, part[1], &file);
}

static result_t obey(char **part)
{
    const struct filing_system *system = volume->system;

    if (strcmp(part[0], "tree") == 0) {
        return show_tree("$");
    }
    if (strcmp(part[0], "get") == 0) {
        return get(part);
    }
    if (strcmp(part[0], "put") == 0) {
        return put(part);
    }
    if (strcmp(part[0], "write") == 0) {
        return write_part(part);
    }
    if (strcmp(part[0], "set") == 0) {
        return set(part);
    }
    if (strcmp(part[0], "rm") == 0) {
        return system->remove(volume, part[1]);
    }
    if (strcmp(part[0], "mkdir") == 0) {
        return system->make_directory(volume, part[1]);
    }
    if (strcmp(part[0], "mv") == 0) {
        return system->rename(volume, part[1], part[2]);
    }
    if (strcmp(part[0], "fail") == 0) {
        image_fail_after((long)number(part[1]));
        return 0;
    }
    (void)fprintf(stderr, "what is %s?\n", part[0]);
    exit(EXIT_FAILURE);
}

/* Divides a line at its tabs, and obeys it. */
static void obey_line(char *line)
{
    char *part[MOST_PARTS] = {"", "", "", "", "", ""};
    int count = 0;

    line[strcspn(line, "\r\n")] = 0;
    for (char *s = strtok(line, "\t"); s && count < MOST_PARTS; s = strtok(0, "\t")) {
        part[count] = s;
        count++;
    }
    result_t result = obey(part);
    printf("= %s%x\n", result < 0 ? "-" : "", (unsigned)(result < 0 ? -result : result));
}

int main(int count, char **arguments)
{
    static char line[LINE_SIZE];
    static struct adfs adfs;
    static struct fat fat;
    struct block_device device;

    if (count != 2 || !image_open(arguments[1], &device)) {
        (void)fprintf(stderr, "usage: disc_tool IMAGE\n");
        return EXIT_FAILURE;
    }
    volume = &adfs.volume;
    result_t result = adfs_open(&adfs, &device);
    if (result < 0) {
        volume = &fat.volume;
        result = fat_open(&fat, &device);
    }
    if (result < 0) {
        printf("not opened: -%x\n", (unsigned)-result);
        return EXIT_FAILURE;
    }
    while (fgets(line, sizeof line, stdin)) {
        obey_line(line);
    }
    return image_close() ? EXIT_SUCCESS : EXIT_FAILURE;
}
