#include <stdio.h>
#include <stdint.h>

long cluster_to_byte(int, uint32_t, short, short); //returns the byte of the beggining of the int'th byte

uint32_t find_next_cluster(int, uint32_t, FILE*); //the current cluster, the data start byte, the file pointer

uint32_t new_cluster(uint32_t, uint32_t, FILE*); //allocates a new cluster returns the entry it wrote to

void list_dir(uint32_t, FILE*); //lists all the files in the directory

void str_upr(char*); //converts a string to its all uppercase version
