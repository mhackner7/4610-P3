#include "dir.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Turns the 11-byte space-padded 8.3 name into "NAME" or "NAME.EXT". */
static void decode_name(const uint8_t raw[11], char out[13]) {
	int n = 0;
	int base_len = 8;
	while (base_len > 0 && raw[base_len - 1] == ' ')
		base_len--;
	for (int i = 0; i < base_len; i++)
		out[n++] = (char)raw[i];
	/* 0x05 in the first byte stands for a real 0xE5 character. */
	if (n > 0 && (uint8_t)out[0] == 0x05)
		out[0] = (char)0xE5;

	int ext_len = 3;
	while (ext_len > 0 && raw[8 + ext_len - 1] == ' ')
		ext_len--;
	if (ext_len > 0) {
		out[n++] = '.';
		for (int i = 0; i < ext_len; i++)
			out[n++] = (char)raw[8 + i];
	}
	out[n] = '\0';
}

static void decode_entry(const DIR_raw *raw, uint64_t offset, dir_entry *out) {
	decode_name(raw->DIR_Name, out->name);
	out->attr = raw->DIR_Attr;
	out->first_cluster = ((uint32_t)raw->DIR_FstClusHI << 16) | raw->DIR_FstClusLO;
	out->size = raw->DIR_FileSize;
	out->offset = offset;
	out->raw = *raw;
}

int dir_iterate(fat32_fs *fs, uint32_t dir_cluster, dir_callback cb, void *ctx) {
	uint8_t *buf = malloc(fs->cluster_size);
	if (buf == NULL) {
		fprintf(stderr, "Error: out of memory\n");
		return -1;
	}

	uint32_t cluster = dir_cluster;
	uint32_t steps = 0;
	int result = 0;

	while (1) {
		if (!cluster_is_valid(fs, cluster) || steps++ > fs->total_clusters) {
			fprintf(stderr, "Error: corrupt directory cluster chain (cluster %u)\n", cluster);
			result = -1;
			break;
		}

		uint64_t base = cluster_offset(fs, cluster);
		if (!read_bytes(fs, base, buf, fs->cluster_size)) {
			result = -1;
			break;
		}

		int done = 0;
		for (uint32_t off = 0; off < fs->cluster_size; off += DIR_ENTRY_SIZE) {
			DIR_raw raw;
			memcpy(&raw, buf + off, sizeof(raw));

			if (raw.DIR_Name[0] == DIR_ENTRY_END) {
				done = 1;
				break;
			}
			if (raw.DIR_Name[0] == DIR_ENTRY_FREE)
				continue;
			if ((raw.DIR_Attr & ATTR_LONG_NAME) == ATTR_LONG_NAME)
				continue;
			if (raw.DIR_Attr & ATTR_VOLUME_ID)
				continue;

			dir_entry entry;
			decode_entry(&raw, base + off, &entry);
			if (cb(&entry, ctx)) {
				result = 1;
				done = 1;
				break;
			}
		}
		if (done)
			break;

		uint32_t next;
		if (!fat_get(fs, cluster, &next)) {
			result = -1;
			break;
		}
		if (fat_is_eoc(next))
			break;
		cluster = next;
	}

	free(buf);
	return result;
}

static int names_equal(const char *a, const char *b) {
	while (*a && *b) {
		if (toupper((unsigned char)*a) != toupper((unsigned char)*b))
			return 0;
		a++;
		b++;
	}
	return *a == *b;
}

typedef struct {
	const char *name;
	dir_entry *out;
} find_ctx;

static int find_cb(const dir_entry *entry, void *ctx) {
	find_ctx *f = ctx;
	if (names_equal(entry->name, f->name)) {
		*f->out = *entry;
		return 1;
	}
	return 0;
}

int dir_find(fat32_fs *fs, uint32_t dir_cluster, const char *name, dir_entry *out) {
	find_ctx f = { name, out };
	return dir_iterate(fs, dir_cluster, find_cb, &f);
}

int is_dir(const dir_entry *entry) {
	return (entry->attr & ATTR_DIRECTORY) != 0;
}
