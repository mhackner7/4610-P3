#pragma once

#include <stdint.h>
#include "fat32.h"
#include "lexer.h"

#define MAX_PATH_LEN 4096

typedef struct {
	fat32_fs fs;
	uint32_t cwd_cluster;
	char cwd_path[MAX_PATH_LEN]; /* "" at root, otherwise "/DIR1/DIR2" */
} shell_state;

/* Prints an error and returns 0 if tokens does not have exactly `expected` items. */
int check_args(tokenlist *tokens, size_t expected);

void shell_init(shell_state *state);

/* Runs one command line. Returns 1 if the shell should exit, 0 otherwise. */
int dispatch(shell_state *state, tokenlist *tokens);

void cmd_info(shell_state *state, tokenlist *tokens);
void cmd_ls(shell_state *state, tokenlist *tokens);
void cmd_cd(shell_state *state, tokenlist *tokens);
