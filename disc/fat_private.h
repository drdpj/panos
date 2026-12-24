/* What the files of FAT share. */
#ifndef FAT_PRIVATE_H
#define FAT_PRIVATE_H

#include "fat.h"

enum {
    FIRST_CLUSTER = 2,
    SLOT_SIZE = 32, /* bytes in each part of a directory */
    SHORT_NAME_SIZE = 11,
};

static const uint32_t FAT_UNKNOWN = 0xFFFFFFFFu;

/* What fat_table_next gives after the last cluster of a file. */
static const uint32_t FAT_END = 0xFFFFFFFFu;

/* Attributes, as they are on the disc. */
enum {
    FAT_READ_ONLY = 0x01,
    FAT_LABEL = 0x08, /* the name of the disc, and not a file */
    FAT_DIRECTORY = 0x10,
    FAT_ARCHIVE = 0x20,
    FAT_LONG_NAME = 0x0F, /* a part of a long name */
};

/* Where things are in a slot that has a file. */
enum {
    SLOT_ATTRIBUTES = 11,
    SLOT_SMALL_LETTERS = 12,
    SLOT_CREATED_TIME = 14,
    SLOT_CREATED_DATE = 16,
    SLOT_USED_DATE = 18,
    SLOT_CLUSTER_HIGH = 20,
    SLOT_TIME = 22,
    SLOT_DATE = 24,
    SLOT_CLUSTER = 26,
    SLOT_LENGTH = 28,
};

/* A directory, and the last place that was used in it. */
struct fat_directory {
    uint32_t first;   /* its first cluster, or 0 for a root that isn't in clusters */
    uint32_t cluster; /* the cluster of the last place, */
    uint32_t number;  /* and how many come before it in the directory */
};

/* A file in a directory. */
struct fat_entry {
    char name[LONGEST_FILE_NAME + 1];
    uint8_t slot[SLOT_SIZE]; /* as it is on the disc */
    uint32_t first_slot;     /* where its long name begins */
    uint32_t last_slot;      /* where it is itself */
};

/* fat.c */
extern const struct filing_system fat_system;

/* fat_table.c */
result_t fat_table_next(struct fat *fat, uint32_t cluster, uint32_t *next);
result_t fat_table_allocate(struct fat *fat, uint32_t count, uint32_t *first);
result_t fat_table_append(struct fat *fat, uint32_t last, uint32_t new_first);
result_t fat_table_release(struct fat *fat, uint32_t first);
bool fat_table_flush(struct fat *fat);
void fat_table_forget(struct fat *fat);
uint32_t fat_cluster_sector(const struct fat *fat, uint32_t cluster);

/* fat_slot.c */
void fat_directory_start(struct fat_directory *directory, uint32_t first);
result_t fat_slot_read(struct fat *fat, struct fat_directory *directory, uint32_t index,
                       uint8_t *slot);
result_t fat_slot_write(struct fat *fat, struct fat_directory *directory, uint32_t index,
                        const uint8_t *slot);
result_t fat_directory_extend(struct fat *fat, struct fat_directory *directory);
result_t fat_cluster_clear(struct fat *fat, uint32_t cluster);
uint32_t fat_slot_cluster(const uint8_t *slot);
void fat_slot_set_cluster(uint8_t *slot, uint32_t cluster);
bool fat_slot_is_directory(const uint8_t *slot);
bool fat_slot_is_locked(const struct fat *fat, const uint8_t *slot);

/* fat_name.c */
uint8_t fat_short_check(const uint8_t *short_name);
void fat_short_to_name(const uint8_t *slot, char *name);
bool fat_name_to_short(const char *name, uint8_t *short_name);
void fat_make_short(const char *name, uint32_t number, uint8_t *short_name);
bool fat_long_get(const uint8_t *slot, char *name);
void fat_long_put(uint8_t *slot, const char *name, uint32_t length, uint32_t part, uint8_t check);
uint32_t fat_long_parts(uint32_t length);
bool fat_names_same(const char *a, const char *b);

/* fat_entry.c */
result_t fat_entry_next(struct fat *fat, struct fat_directory *directory, uint32_t from,
                        struct fat_entry *entry);
result_t fat_entry_find(struct fat *fat, struct fat_directory *directory, const char *name,
                        struct fat_entry *entry);
result_t fat_entry_insert(struct fat *fat, struct fat_directory *directory, const char *name,
                          uint8_t *slot);
result_t fat_entry_remove(struct fat *fat, struct fat_directory *directory,
                          const struct fat_entry *entry);

/* fat_path.c */
result_t fat_path_parent(struct fat *fat, const char *path, struct fat_directory *directory,
                         char *name);
result_t fat_path_find(struct fat *fat, const char *path, struct fat_directory *directory,
                       struct fat_entry *entry);

/* fat_date.c */
void fat_date_get(const uint8_t *slot, struct file *file);
void fat_date_put(uint8_t *slot, const struct file *file);

/* fat_write.c */
result_t fat_clusters_write(struct fat *fat, uint32_t cluster, uint32_t from, uint32_t length,
                            const uint8_t *data);
result_t fat_write(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                   const void *data);

/* fat_change.c, fat_rename.c */
result_t fat_save(struct volume *volume, const char *path, const struct file *file,
                  const void *data);
result_t fat_set(struct volume *volume, const char *path, const struct file *file);
result_t fat_remove(struct volume *volume, const char *path);
result_t fat_make_directory(struct volume *volume, const char *path);
result_t fat_rename(struct volume *volume, const char *from, const char *to);

#endif
