/* What the files of ADFS share. */
#ifndef ADFS_PRIVATE_H
#define ADFS_PRIVATE_H

#include "adfs.h"

enum {
    ADFS_ROOT = 2,       /* its first sector */
    ADFS_FIRST_DATA = 7, /* the first sector after the root */
    ADFS_NAME_LENGTH = 10,
};

/* A file in a directory. */
struct adfs_entry {
    char name[ADFS_NAME_LENGTH + 1];
    uint32_t load;
    uint32_t execute;
    uint32_t length;
    uint32_t sector;
    uint32_t attributes;
    bool is_directory;
    uint8_t sequence; /* the directory's sequence number when the file was put in it */
};

/* adfs.c */
bool adfs_is_on_disc(const struct adfs *adfs, const struct adfs_entry *entry);

/* adfs_map.c */
uint32_t adfs_sectors(uint32_t bytes);
result_t adfs_map_read(struct adfs *adfs);
bool adfs_map_write(struct adfs *adfs);
uint32_t adfs_map_first_free(const struct adfs *adfs);
bool adfs_map_allocate(struct adfs *adfs, uint32_t sectors, uint32_t *start);
bool adfs_map_allocate_longest(struct adfs *adfs, uint32_t sectors, uint32_t *start);
bool adfs_map_extend(struct adfs *adfs, uint32_t start, uint32_t sectors);
result_t adfs_map_release(struct adfs *adfs, uint32_t start, uint32_t sectors);

/* adfs_directory.c. These work on the directory that is in memory. */
result_t adfs_directory_read(struct adfs *adfs, uint32_t sector);
bool adfs_directory_write(struct adfs *adfs);
void adfs_directory_clear(struct adfs *adfs, uint32_t sector, const char *name, uint32_t parent);
void adfs_directory_changed(struct adfs *adfs);
uint8_t adfs_directory_sequence(const struct adfs *adfs);
void adfs_directory_set_name(struct adfs *adfs, const char *name, uint32_t parent);
uint32_t adfs_directory_count(const struct adfs *adfs);
void adfs_directory_get(const struct adfs *adfs, uint32_t index, struct adfs_entry *entry);
bool adfs_directory_find(const struct adfs *adfs, const char *name, uint32_t *index);
result_t adfs_directory_insert(struct adfs *adfs, const struct adfs_entry *entry);
void adfs_directory_remove(struct adfs *adfs, uint32_t index);

/* adfs_path.c. They leave in memory the directory that the last part of the path is in. */
result_t adfs_path_parent(struct adfs *adfs, const char *path, char *name);
result_t adfs_path_find(struct adfs *adfs, const char *path, struct adfs_entry *entry);

/* adfs_change.c */
result_t adfs_save(struct volume *volume, const char *path, const struct file *file,
                   const void *data);
result_t adfs_set(struct volume *volume, const char *path, const struct file *file);
result_t adfs_remove(struct volume *volume, const char *path);
result_t adfs_make_directory(struct volume *volume, const char *path);

/* adfs_write.c */
result_t adfs_write(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                    const void *data);

/* adfs_rename.c */
result_t adfs_rename(struct volume *volume, const char *from, const char *to);

#endif
