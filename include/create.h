#pragma once

#include <stdint.h>
#include "commands.h"
#include "dir.h"
#include "fat32.h"

/* ---------- shared helpers (Part 3, also useful for Part 5) ---------- */

/* Writes len bytes at an absolute image offset. Returns 1 on success. */
int write_bytes(fat32_fs *fs, uint64_t offset, const void *buf, size_t len);

/* Sets the FAT entry for a cluster in every FAT copy. Returns 1 on success. */
int fat_set(fat32_fs *fs, uint32_t cluster, uint32_t value);

/* Returns the first free cluster number, or 0 if the image is full. */
uint32_t fat_find_free(fat32_fs *fs);

/* Fills a whole cluster with zero bytes. Returns 1 on success. */
int zero_cluster(fat32_fs *fs, uint32_t cluster);

/* Turns "name" into the 11-byte space-padded upper-case form ("NAME       ").
 * Returns 1 if the name is a legal short name, 0 otherwise. */
int make_short_name(const char *name, uint8_t out[11]);

/* Writes a 32-byte entry into the first free slot of a directory,
 * growing the directory by one cluster if it is full. Returns 1 on success. */
int dir_add_entry(fat32_fs *fs, uint32_t dir_cluster, const DIR_raw *entry);

/* ---------- commands ---------- */

void cmd_mkdir(shell_state *state, tokenlist *tokens);
void cmd_creat(shell_state *state, tokenlist *tokens);
