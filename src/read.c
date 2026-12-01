#include "read.h"
#include "dir.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The open file table: up to 10 files can be open at once. */
static open_file open_files[MAX_OPEN_FILES];

/* Case-insensitive name compare, so "hello" matches "HELLO". */
static int same_name(const char *a, const char *b) {
	while (*a && *b) {
		if (toupper((unsigned char)*a) != toupper((unsigned char)*b))
			return 0;
		a++;
		b++;
	}
	return *a == *b;
}

open_file *find_open_file(uint32_t dir_cluster, const char *name) {
	for (int i = 0; i < MAX_OPEN_FILES; i++) {
		if (open_files[i].in_use && open_files[i].dir_cluster == dir_cluster &&
		    same_name(open_files[i].name, name))
			return &open_files[i];
	}
	return NULL;
}

/* Turns "-r", "-w", "-rw", "-wr" into a mode. Returns 0 for anything else. */
static int parse_mode(const char *flag) {
	if (strcmp(flag, "-r") == 0)
		return MODE_READ;
	if (strcmp(flag, "-w") == 0)
		return MODE_WRITE;
	if (strcmp(flag, "-rw") == 0 || strcmp(flag, "-wr") == 0)
		return MODE_READ | MODE_WRITE;
	return 0;
}

static const char *mode_string(int mode) {
	if (mode == (MODE_READ | MODE_WRITE))
		return "-rw";
	return mode == MODE_READ ? "-r" : "-w";
}

/* Finds a regular file (not a directory) in the current directory.
 * Returns 1 if found, otherwise prints an error and returns 0. */
static int find_regular_file(shell_state *state, const char *cmd, const char *name,
			     dir_entry *out) {
	int found = dir_find(&state->fs, state->cwd_cluster, name, out);
	if (found < 0)
		return 0;
	if (found == 0) {
		fprintf(stderr, "Error: %s: '%s' does not exist\n", cmd, name);
		return 0;
	}
	if (is_dir(out)) {
		fprintf(stderr, "Error: %s: '%s' is a directory\n", cmd, name);
		return 0;
	}
	return 1;
}

/* ---------- open ---------- */

void cmd_open(shell_state *state, tokenlist *tokens) {
	if (!check_args(tokens, 3))
		return;

	const char *name = tokens->items[1];
	int mode = parse_mode(tokens->items[2]);
	if (mode == 0) {
		fprintf(stderr, "Error: open: invalid mode '%s' (use -r, -w, -rw or -wr)\n",
			tokens->items[2]);
		return;
	}

	dir_entry entry;
	if (!find_regular_file(state, "open", name, &entry))
		return;
	if (find_open_file(state->cwd_cluster, entry.name) != NULL) {
		fprintf(stderr, "Error: open: '%s' is already open\n", name);
		return;
	}

	/* Use the lowest free slot in the table. */
	for (int i = 0; i < MAX_OPEN_FILES; i++) {
		if (!open_files[i].in_use) {
			open_file *f = &open_files[i];
			f->in_use = 1;
			strcpy(f->name, entry.name);
			strcpy(f->path, state->cwd_path);
			f->dir_cluster = state->cwd_cluster;
			f->mode = mode;
			f->offset = 0;
			return;
		}
	}
	fprintf(stderr, "Error: open: too many open files (max %d)\n", MAX_OPEN_FILES);
}

/* ---------- close ---------- */

void cmd_close(shell_state *state, tokenlist *tokens) {
	if (!check_args(tokens, 2))
		return;

	const char *name = tokens->items[1];
	dir_entry entry;
	if (!find_regular_file(state, "close", name, &entry))
		return;

	open_file *f = find_open_file(state->cwd_cluster, entry.name);
	if (f == NULL) {
		fprintf(stderr, "Error: close: '%s' is not open\n", name);
		return;
	}
	memset(f, 0, sizeof(*f)); /* frees the slot; other files keep their index */
}

/* ---------- lsof ---------- */

void cmd_lsof(shell_state *state, tokenlist *tokens) {
	if (!check_args(tokens, 1))
		return;

	int any = 0;
	for (int i = 0; i < MAX_OPEN_FILES; i++) {
		open_file *f = &open_files[i];
		if (!f->in_use)
			continue;
		if (!any)
			printf("%-6s %-12s %-5s %-10s %s\n",
			       "INDEX", "NAME", "MODE", "OFFSET", "PATH");
		any = 1;
		printf("%-6d %-12s %-5s %-10u %s%s/%s\n", i, f->name, mode_string(f->mode),
		       f->offset, state->fs.name, f->path, f->name);
	}
	if (!any)
		printf("No files are currently open.\n");
}

/* Looks up an open file for lseek/read. Prints an error and returns NULL on failure.
 * On success, *entry holds the file's current directory entry (fresh size/cluster). */
static open_file *get_open(shell_state *state, const char *cmd, const char *name,
			   dir_entry *entry) {
	if (!find_regular_file(state, cmd, name, entry))
		return NULL;
	open_file *f = find_open_file(state->cwd_cluster, entry->name);
	if (f == NULL)
		fprintf(stderr, "Error: %s: '%s' is not open\n", cmd, name);
	return f;
}

/* Parses a non-negative whole number. Returns 1 on success. */
static int parse_number(const char *text, uint32_t *out) {
	if (*text == '\0')
		return 0;
	for (const char *p = text; *p; p++) {
		if (!isdigit((unsigned char)*p))
			return 0;
	}
	unsigned long value = strtoul(text, NULL, 10);
	if (value > UINT32_MAX)
		return 0;
	*out = (uint32_t)value;
	return 1;
}

/* ---------- lseek ---------- */

void cmd_lseek(shell_state *state, tokenlist *tokens) {
	if (!check_args(tokens, 3))
		return;

	dir_entry entry;
	open_file *f = get_open(state, "lseek", tokens->items[1], &entry);
	if (f == NULL)
		return;

	uint32_t offset;
	if (!parse_number(tokens->items[2], &offset)) {
		fprintf(stderr, "Error: lseek: '%s' is not a valid offset\n", tokens->items[2]);
		return;
	}
	if (offset > entry.size) {
		fprintf(stderr, "Error: lseek: offset %u is past the end of the file (size %u)\n",
			offset, entry.size);
		return;
	}
	f->offset = offset;
}

/* ---------- read ---------- */

void cmd_read(shell_state *state, tokenlist *tokens) {
	if (!check_args(tokens, 3))
		return;

	fat32_fs *fs = &state->fs;
	dir_entry entry;
	open_file *f = get_open(state, "read", tokens->items[1], &entry);
	if (f == NULL)
		return;
	if (!(f->mode & MODE_READ)) {
		fprintf(stderr, "Error: read: '%s' is not open for reading\n", tokens->items[1]);
		return;
	}

	uint32_t size;
	if (!parse_number(tokens->items[2], &size)) {
		fprintf(stderr, "Error: read: '%s' is not a valid size\n", tokens->items[2]);
		return;
	}

	/* Don't read past the end of the file. */
	if (f->offset >= entry.size)
		size = 0;
	else if (size > entry.size - f->offset)
		size = entry.size - f->offset;
	if (size == 0) {
		printf("\n");
		return;
	}

	/* Step 1: skip whole clusters until we reach the cluster holding the offset. */
	uint32_t cluster = entry.first_cluster;
	uint32_t skip = f->offset / fs->cluster_size;
	for (uint32_t i = 0; i < skip; i++) {
		if (!fat_get(fs, cluster, &cluster))
			return;
	}

	/* Step 2: read piece by piece, following the cluster chain through the FAT. */
	uint8_t *buf = malloc(fs->cluster_size);
	if (buf == NULL) {
		fprintf(stderr, "Error: out of memory\n");
		return;
	}
	uint32_t pos_in_cluster = f->offset % fs->cluster_size;
	uint32_t left = size;
	while (left > 0) {
		if (!cluster_is_valid(fs, cluster)) {
			fprintf(stderr, "Error: read: corrupt cluster chain\n");
			break;
		}
		uint32_t chunk = fs->cluster_size - pos_in_cluster;
		if (chunk > left)
			chunk = left;
		if (!read_bytes(fs, cluster_offset(fs, cluster) + pos_in_cluster, buf, chunk))
			break;
		fwrite(buf, 1, chunk, stdout);

		left -= chunk;
		f->offset += chunk;
		pos_in_cluster = 0; /* every cluster after the first is read from its start */
		if (left > 0 && !fat_get(fs, cluster, &cluster))
			break;
	}
	printf("\n");
	free(buf);
}
