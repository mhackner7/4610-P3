#include "create.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- shared helpers ---------- */

int write_bytes(fat32_fs *fs, uint64_t offset, const void *buf, size_t len) {
	if (fseek(fs->img, (long)offset, SEEK_SET) != 0) {
		fprintf(stderr, "Error: seek to offset %llu failed\n", (unsigned long long)offset);
		return 0;
	}
	if (fwrite(buf, 1, len, fs->img) != len) {
		fprintf(stderr, "Error: write of %zu bytes at offset %llu failed\n",
			len, (unsigned long long)offset);
		return 0;
	}
	fflush(fs->img); /* make sure the change really lands in the image */
	return 1;
}

int fat_set(fat32_fs *fs, uint32_t cluster, uint32_t value) {
	uint64_t fat_bytes = (uint64_t)fs->bpb.BPB_FATSz32 * fs->bpb.BPB_BytsPerSec;

	/* The image has more than one FAT (usually 2). Every copy must match. */
	for (uint32_t i = 0; i < fs->bpb.BPB_NumFATs; i++) {
		uint64_t pos = fs->fat_offset + i * fat_bytes + (uint64_t)cluster * 4;
		uint32_t old;
		if (!read_bytes(fs, pos, &old, sizeof(old)))
			return 0;
		/* The top 4 bits are reserved: keep them, replace the low 28 bits. */
		uint32_t entry = (old & ~FAT_ENTRY_MASK) | (value & FAT_ENTRY_MASK);
		if (!write_bytes(fs, pos, &entry, sizeof(entry)))
			return 0;
	}
	return 1;
}

uint32_t fat_find_free(fat32_fs *fs) {
	/* Clusters 0 and 1 are reserved, so real clusters start at 2. */
	for (uint32_t c = 2; c < fs->total_clusters + 2; c++) {
		uint32_t value;
		if (!fat_get(fs, c, &value))
			return 0;
		if (value == 0)
			return c;
	}
	return 0;
}

int zero_cluster(fat32_fs *fs, uint32_t cluster) {
	uint8_t *zeros = calloc(1, fs->cluster_size);
	if (zeros == NULL) {
		fprintf(stderr, "Error: out of memory\n");
		return 0;
	}
	int ok = write_bytes(fs, cluster_offset(fs, cluster), zeros, fs->cluster_size);
	free(zeros);
	return ok;
}

/* Characters that the FAT spec does not allow in a short name. */
static int bad_name_char(unsigned char c) {
	return c < 0x20 || strchr("\"*+,./:;<=>?[\\]|", c) != NULL;
}

int make_short_name(const char *name, uint8_t out[11]) {
	memset(out, ' ', 11);

	const char *dot = strrchr(name, '.');
	size_t base_len = dot ? (size_t)(dot - name) : strlen(name);
	size_t ext_len = dot ? strlen(dot + 1) : 0;

	if (base_len == 0 || base_len > 8 || ext_len > 3)
		return 0;

	for (size_t i = 0; i < base_len; i++) {
		if (bad_name_char((unsigned char)name[i]) || name[i] == ' ')
			return 0;
		out[i] = (uint8_t)toupper((unsigned char)name[i]);
	}
	for (size_t i = 0; i < ext_len; i++) {
		if (bad_name_char((unsigned char)dot[1 + i]) || dot[1 + i] == ' ')
			return 0;
		out[8 + i] = (uint8_t)toupper((unsigned char)dot[1 + i]);
	}
	return 1;
}

int dir_add_entry(fat32_fs *fs, uint32_t dir_cluster, const DIR_raw *entry) {
	uint32_t cluster = dir_cluster;
	uint32_t steps = 0;

	/* Walk the directory's cluster chain looking for an unused 32-byte slot. */
	while (1) {
		if (!cluster_is_valid(fs, cluster) || steps++ > fs->total_clusters) {
			fprintf(stderr, "Error: corrupt directory cluster chain\n");
			return 0;
		}

		uint64_t base = cluster_offset(fs, cluster);
		for (uint32_t off = 0; off < fs->cluster_size; off += DIR_ENTRY_SIZE) {
			uint8_t first;
			if (!read_bytes(fs, base + off, &first, 1))
				return 0;
			/* 0x00 = never used, 0xE5 = deleted. Either one can be reused. */
			if (first == DIR_ENTRY_END || first == DIR_ENTRY_FREE)
				return write_bytes(fs, base + off, entry, sizeof(*entry));
		}

		uint32_t next;
		if (!fat_get(fs, cluster, &next))
			return 0;
		if (fat_is_eoc(next))
			break; /* last cluster of the directory, and it is full */
		cluster = next;
	}

	/* Directory is full: grab a new cluster and link it to the end of the chain. */
	uint32_t fresh = fat_find_free(fs);
	if (fresh == 0) {
		fprintf(stderr, "Error: no free clusters left in the image\n");
		return 0;
	}
	if (!zero_cluster(fs, fresh) || !fat_set(fs, fresh, FAT_ENTRY_MASK) ||
	    !fat_set(fs, cluster, fresh))
		return 0;
	return write_bytes(fs, cluster_offset(fs, fresh), entry, sizeof(*entry));
}

/* Builds a directory entry in memory with the given name bytes, attribute and cluster. */
static void build_entry(DIR_raw *e, const uint8_t name[11], uint8_t attr, uint32_t cluster) {
	memset(e, 0, sizeof(*e));
	memcpy(e->DIR_Name, name, 11);
	e->DIR_Attr = attr;
	e->DIR_FstClusHI = (uint16_t)(cluster >> 16);
	e->DIR_FstClusLO = (uint16_t)(cluster & 0xFFFF);
	e->DIR_FileSize = 0;
}

/* Shared checks for mkdir and creat. Fills short_name and returns 1 if the name can be
 * created in the current directory, otherwise prints an error and returns 0. */
static int check_new_name(shell_state *state, const char *cmd, const char *name,
			  uint8_t short_name[11]) {
	if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0 ||
	    !make_short_name(name, short_name)) {
		fprintf(stderr, "Error: %s: '%s' is not a valid name\n", cmd, name);
		return 0;
	}

	dir_entry existing;
	int found = dir_find(&state->fs, state->cwd_cluster, name, &existing);
	if (found < 0)
		return 0;
	if (found == 1) {
		fprintf(stderr, "Error: %s: a file or directory named '%s' already exists\n",
			cmd, name);
		return 0;
	}
	return 1;
}

/* ---------- mkdir ---------- */

void cmd_mkdir(shell_state *state, tokenlist *tokens) {
	if (!check_args(tokens, 2))
		return;

	fat32_fs *fs = &state->fs;
	const char *name = tokens->items[1];
	uint8_t short_name[11];
	if (!check_new_name(state, "mkdir", name, short_name))
		return;

	/* 1. Get a free cluster for the new directory and mark it end-of-chain. */
	uint32_t new_cluster = fat_find_free(fs);
	if (new_cluster == 0) {
		fprintf(stderr, "Error: mkdir: no free clusters left in the image\n");
		return;
	}
	if (!fat_set(fs, new_cluster, FAT_ENTRY_MASK) || !zero_cluster(fs, new_cluster))
		return;

	/* 2. Write "." (points to itself) and ".." (points to the parent) into it.
	 *    If the parent is the root directory, ".." must hold cluster 0. */
	uint32_t parent = state->cwd_cluster;
	if (parent == fs->bpb.BPB_RootClus)
		parent = 0;

	uint8_t dot_name[11], dotdot_name[11];
	memset(dot_name, ' ', 11);
	memset(dotdot_name, ' ', 11);
	dot_name[0] = '.';
	dotdot_name[0] = '.';
	dotdot_name[1] = '.';

	DIR_raw dots[2];
	build_entry(&dots[0], dot_name, ATTR_DIRECTORY, new_cluster);
	build_entry(&dots[1], dotdot_name, ATTR_DIRECTORY, parent);
	if (!write_bytes(fs, cluster_offset(fs, new_cluster), dots, sizeof(dots)))
		return;

	/* 3. Add the new directory's entry to the current directory. */
	DIR_raw entry;
	build_entry(&entry, short_name, ATTR_DIRECTORY, new_cluster);
	if (!dir_add_entry(fs, state->cwd_cluster, &entry))
		fat_set(fs, new_cluster, 0); /* undo: give the cluster back */
}

/* ---------- creat ---------- */

void cmd_creat(shell_state *state, tokenlist *tokens) {
	if (!check_args(tokens, 2))
		return;

	const char *name = tokens->items[1];
	uint8_t short_name[11];
	if (!check_new_name(state, "creat", name, short_name))
		return;

	/* An empty file has size 0 and first cluster 0; clusters come later with write. */
	DIR_raw entry;
	build_entry(&entry, short_name, ATTR_ARCHIVE, 0);
	dir_add_entry(&state->fs, state->cwd_cluster, &entry);
}
