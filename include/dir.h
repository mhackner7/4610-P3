#pragma once

#include <stdint.h>
#include "fat32.h"

#define ATTR_READ_ONLY 0x01
#define ATTR_HIDDEN    0x02
#define ATTR_SYSTEM    0x04
#define ATTR_VOLUME_ID 0x08
#define ATTR_DIRECTORY 0x10
#define ATTR_ARCHIVE   0x20
#define ATTR_LONG_NAME 0x0F

#define DIR_ENTRY_SIZE 32
#define DIR_ENTRY_FREE 0xE5 /* first name byte of a deleted entry */
#define DIR_ENTRY_END  0x00 /* first name byte of the end marker */

/* On-disk 32-byte directory entry. */
typedef struct __attribute__((packed)) {
	uint8_t  DIR_Name[11];
	uint8_t  DIR_Attr;
	uint8_t  DIR_NTRes;
	uint8_t  DIR_CrtTimeTenth;
	uint16_t DIR_CrtTime;
	uint16_t DIR_CrtDate;
	uint16_t DIR_LstAccDate;
	uint16_t DIR_FstClusHI;
	uint16_t DIR_WrtTime;
	uint16_t DIR_WrtDate;
	uint16_t DIR_FstClusLO;
	uint32_t DIR_FileSize;
} DIR_raw;

/* Decoded view of a directory entry. */
typedef struct {
	char name[13];          /* "NAME" or "NAME.EXT", NUL-terminated */
	uint8_t attr;
	uint32_t first_cluster;
	uint32_t size;
	uint64_t offset;        /* absolute byte offset of the 32-byte record in the image */
	DIR_raw raw;
} dir_entry;

/* Callback for dir_iterate. Return nonzero to stop iterating. */
typedef int (*dir_callback)(const dir_entry *entry, void *ctx);

/* Calls cb for every live short-name entry in the directory starting at dir_cluster.
 * Returns -1 on error, 1 if the callback stopped early, 0 otherwise. */
int dir_iterate(fat32_fs *fs, uint32_t dir_cluster, dir_callback cb, void *ctx);

/* Looks up name (case-insensitive) in the directory. Returns 1 if found, 0 if not, -1 on error. */
int dir_find(fat32_fs *fs, uint32_t dir_cluster, const char *name, dir_entry *out);

int is_dir(const dir_entry *entry);
