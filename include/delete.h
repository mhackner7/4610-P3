#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "commands.h"
#include "read.h"

#define FILE_DOESNT_EXIST -1
#define IS_DIRECTORY -2
#define IS_FILE -5
#define FILE_IS_CLOSED -3
#define FILE_IS_OPENED -6
#define NOT_A_STRING -4
#define DIR_NOT_EMPTY -7

int rm(char*, uint32_t, FILE*, bool); //first argument is the file name you are deleting, next number is the current directory cluster, FILE* is the file pointer, the boolean should be true if 
				      // you are trying to delete a file, it should be false if you are deleting a directory, the rest of the call is the same 

void cmd_rm(shell_state *state, tokenlist *tokens);
void cmd_rmdir(shell_state *state, tokenlist *tokens);

//the following functions are helper functions used by rm and rmdir
void free_cluster(uint32_t, uint32_t, FILE*); //entry in fat to start, fat start byte, file pointer
void write_fat(char*, uint32_t, uint32_t, FILE*); //what to write, entry in fat to write to, fat start byte, file pointer
