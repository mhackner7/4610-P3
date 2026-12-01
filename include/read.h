#pragma once

#include <stdint.h>
#include "commands.h"

#define MAX_OPEN_FILES 10

#define MODE_READ  0x1
#define MODE_WRITE 0x2

/* One slot in the open file table. */
typedef struct {
	int in_use;                 /* 1 if this slot holds an open file */
	char name[13];              /* file name as stored, e.g. "HELLO" */
	char path[MAX_PATH_LEN];    /* directory path when opened, "" at root */
	uint32_t dir_cluster;       /* cluster of the directory holding the file */
	int mode;                   /* MODE_READ and/or MODE_WRITE */
	uint32_t offset;            /* current position in the file, in bytes */
} open_file;

/* Returns the open file called name in directory dir_cluster, or NULL if it is not open.
 * Part 5/6 can use this to check "is this file open?" and to get its mode/offset. */
open_file *find_open_file(uint32_t dir_cluster, const char *name);

void cmd_open(shell_state *state, tokenlist *tokens);
void cmd_close(shell_state *state, tokenlist *tokens);
void cmd_lsof(shell_state *state, tokenlist *tokens);
void cmd_lseek(shell_state *state, tokenlist *tokens);
void cmd_read(shell_state *state, tokenlist *tokens);
