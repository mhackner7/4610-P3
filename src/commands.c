#include "commands.h"
#include "dir.h"
#include "create.h"
#include "read.h"
#include "update.h"
#include "delete.h"

#include <stdio.h>
#include <string.h>

void shell_init(shell_state *state) {
	state->cwd_cluster = state->fs.bpb.BPB_RootClus;
	state->cwd_path[0] = '\0';
}

int check_args(tokenlist *tokens, size_t expected) {
	if (tokens->size != expected) {
		fprintf(stderr, "Error: %s: incorrect number of arguments (expected %zu, got %zu)\n",
			tokens->items[0], expected - 1, tokens->size - 1);
		return 0;
	}
	return 1;
}

/* ---------- info ---------- */

void cmd_info(shell_state *state, tokenlist *tokens) {
	if (!check_args(tokens, 1))
		return;

	const fat32_fs *fs = &state->fs;
	printf("Root cluster: %u\n", fs->bpb.BPB_RootClus);
	printf("Bytes per sector: %u\n", fs->bpb.BPB_BytsPerSec);
	printf("Sectors per cluster: %u\n", fs->bpb.BPB_SecPerClus);
	printf("Total clusters in data region: %u\n", fs->total_clusters);
	printf("Entries in one FAT: %u\n", fs->fat_entries);
	printf("Size of image (bytes): %llu\n", (unsigned long long)fs->image_size);
}

/* ---------- ls ---------- */

static int print_entry_cb(const dir_entry *entry, void *ctx) {
	(void)ctx;
	printf("%s\n", entry->name);
	return 0;
}

void cmd_ls(shell_state *state, tokenlist *tokens) {
	if (!check_args(tokens, 1))
		return;
	dir_iterate(&state->fs, state->cwd_cluster, print_entry_cb, NULL);
}

/* ---------- cd ---------- */

static int at_root(const shell_state *state) {
	return state->cwd_cluster == state->fs.bpb.BPB_RootClus;
}

static void cd_parent(shell_state *state) {
	if (at_root(state))
		return; /* the root is its own parent */

	dir_entry parent;
	int found = dir_find(&state->fs, state->cwd_cluster, "..", &parent);
	if (found < 0)
		return;
	if (found == 0) {
		fprintf(stderr, "Error: cd: current directory has no '..' entry\n");
		return;
	}

	/* A '..' cluster of 0 means the parent is the root directory. */
	uint32_t target = parent.first_cluster ? parent.first_cluster : state->fs.bpb.BPB_RootClus;
	if (!cluster_is_valid(&state->fs, target)) {
		fprintf(stderr, "Error: cd: '..' points to invalid cluster %u\n", target);
		return;
	}

	state->cwd_cluster = target;
	char *slash = strrchr(state->cwd_path, '/');
	if (slash != NULL)
		*slash = '\0';
	if (target == state->fs.bpb.BPB_RootClus)
		state->cwd_path[0] = '\0';
}

void cmd_cd(shell_state *state, tokenlist *tokens) {
	if (!check_args(tokens, 2))
		return;

	const char *name = tokens->items[1];
	if (strcmp(name, ".") == 0)
		return;
	if (strcmp(name, "..") == 0) {
		cd_parent(state);
		return;
	}

	dir_entry entry;
	int found = dir_find(&state->fs, state->cwd_cluster, name, &entry);
	if (found < 0)
		return;
	if (found == 0) {
		fprintf(stderr, "Error: cd: '%s' does not exist\n", name);
		return;
	}
	if (!is_dir(&entry)) {
		fprintf(stderr, "Error: cd: '%s' is not a directory\n", name);
		return;
	}
	if (!cluster_is_valid(&state->fs, entry.first_cluster)) {
		fprintf(stderr, "Error: cd: '%s' points to invalid cluster %u\n", name, entry.first_cluster);
		return;
	}

	size_t len = strlen(state->cwd_path);
	if (len + 1 + strlen(entry.name) + 1 > MAX_PATH_LEN) {
		fprintf(stderr, "Error: cd: path too long\n");
		return;
	}
	state->cwd_cluster = entry.first_cluster;
	state->cwd_path[len] = '/';
	strcpy(state->cwd_path + len + 1, entry.name);
}

/* ---------- dispatch ---------- */

typedef struct {
	const char *name;
	void (*fn)(shell_state *, tokenlist *);
} command;

static const command commands[] = {
	{ "info", cmd_info },
	{ "ls",   cmd_ls },
	{ "cd",   cmd_cd },
	{ "mkdir", cmd_mkdir },
	{ "creat", cmd_creat },
	{ "open",  cmd_open },
	{ "close", cmd_close },
	{ "lsof",  cmd_lsof },
	{ "lseek", cmd_lseek },
	{ "read",  cmd_read },
	{ "rm", cmd_rm },
	{ "rmdir", cmd_rmdir },
	{ "mv", cmd_move },
	{ "write", cmd_write},
};

int dispatch(shell_state *state, tokenlist *tokens) {
	if (tokens->size == 0)
		return 0;

	const char *name = tokens->items[0];
	if (strcmp(name, "exit") == 0) {
		if (!check_args(tokens, 1))
			return 0;
		return 1;
	}

	for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
		if (strcmp(name, commands[i].name) == 0) {
			commands[i].fn(state, tokens);
			return 0;
		}
	}
	fprintf(stderr, "Error: unknown command '%s'\n", name);
	return 0;
}
