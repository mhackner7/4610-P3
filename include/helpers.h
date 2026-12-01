#include <stdio.h>
#include <stdint.h>

uint32_t cluster_to_byte(int, uint32_t, short, short); //returns the byte of the beggining of the int'th byte

uint32_t find_next_cluster(int, uint32_t, FILE*); //the current cluster, the data start byte, the file pointer

void new_cluster(uint32_t, uint32_t, FILE*); //allocates a new cluster

void list_dir(uint32_t, FILE*); //lists all the files in the directory
