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
int write(char*, char*, FILE*, uint32_t); //first char* is the file we are writing too, second char* is the string we are writing, FILE* is to the file image,
					   // uint32_t is the first cluster of the current directory
					  //returns 0 for success, returns either of the errors defined above otherwise

int move(char*, char*, FILE*, uint32_t); //first char is argument 1 second char is argument 2, FILE* is the file pointer to the fat, uint32_t is the cluster number of the current directory
					 //returns 0 for success, returns file_doesnt_exist if argument 1 doesnt exist in the directory, returns is_file argument 2 is a file
					 // returns is opened if argument 1 is opened

void cmd_write(shell_state *state, tokenlist *tokens);
void cmd_move(shell_state *state, tokenlist *tokens);

