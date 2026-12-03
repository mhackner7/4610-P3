#include "delete.h"
#include "helpers.h"
#include <string.h>

void cmd_rm(shell_state *state, tokenlist *tokens)
	{
	if (!check_args(tokens, 2)) //check arguments
		return;
	str_upr(tokens->items[1]);
	uint32_t dir_clus = state->cwd_cluster; //cluster of current directory
	FILE* fptr = state->fs.img; //file ptr
	int x = rm(tokens->items[1],dir_clus,fptr,true);
	if (x == FILE_IS_OPENED)
		fprintf(stderr, "Error: %s is opened\n",tokens->items[1]);
	else if (x == FILE_DOESNT_EXIST)
		fprintf(stderr, "Error: %s wasnt found\n",tokens->items[1]);
	else if (x == IS_DIRECTORY)
		fprintf(stderr, "Error: %s is a directory, use rmdir instead\n",tokens->items[1]);
	}
void cmd_rmdir(shell_state *state, tokenlist *tokens)
	{
	if (!check_args(tokens, 2)) //check arguments
		return;
	str_upr(tokens->items[1]);
	uint32_t dir_clus = state->cwd_cluster; //cluster of current directory
	FILE* fptr = state->fs.img; //file ptr
	int x = rm(tokens->items[1],dir_clus,fptr,false);
	if (x == DIR_NOT_EMPTY)
		fprintf(stderr, "Error: %s is not empty\n",tokens->items[1]);
	else if (x == FILE_DOESNT_EXIST)
		fprintf(stderr, "Error: %s wasnt found\n",tokens->items[1]);
	else if (x == IS_FILE)
		fprintf(stderr, "Error: %s is a file, use rm instead\n",tokens->items[1]);
	}
void free_cluster(uint32_t entry, uint32_t fs, FILE* fptr)
	{
	long startPoint = ftell(fptr);
	char* freeEntry = "\0\0\0\0"; //4 empty bytes
	uint32_t curEntry = find_next_cluster(entry, fs, fptr);
	uint32_t lastEntry = entry;
	write_fat(freeEntry,lastEntry,fs,fptr); //do it once
	while (curEntry < 0x0FFFFFF8)
		{
		lastEntry = curEntry;
		curEntry = find_next_cluster(curEntry, fs, fptr);
		write_fat(freeEntry, lastEntry, fs, fptr); //delete the one before the current one
		}
	//curentry is >0x0FFFFFF8
	fseek(fptr, startPoint, SEEK_SET); //restore file pointer
	}
void write_fat(char* toWrite, uint32_t entry, uint32_t fs, FILE* fptr)
	{
	long startPoint = ftell(fptr);
	fseek(fptr, fs + (entry*4), SEEK_SET); // jump to the entry in the fat that we wanna write to
	fwrite(toWrite, 4,1,fptr); //write 4 bytes from toWrite into the entry
	fseek(fptr, startPoint, SEEK_SET); //restore file pointer
	}
int rm(char* filename, uint32_t dir_cluster, FILE* fptr, bool isFile)
{
	//read some important data
        fseek(fptr, 44, SEEK_SET); //seek to root cluster
        uint32_t root_cluster;
        fread(&root_cluster,4,1,fptr);  

        fseek(fptr, 11, SEEK_SET); //11th byte should be the bytes per sector
        short bytes_per_sector;
        fread(&bytes_per_sector, 2, 1, fptr); //read into bps, 2 bytes once, in the file fptr

        fseek(fptr,14 ,SEEK_SET); //14th byte should be the number of by reserved sectors
        short reserved_sector_count;
        fread(&reserved_sector_count,2,1,fptr);

        fseek(fptr, 16, SEEK_SET); //num of fats should be at byte 16
        char c;
        fread(&c,1, 1, fptr); //read one byte once
        short num_fats = (short)c; //number of fats will be in a short so we can do math with it

        fseek(fptr,36 ,SEEK_SET); //sectors per fat shoud be 36th byte
        uint32_t sectors_per_fat;
        fread(&sectors_per_fat, 4,1,fptr); //read 4 bytes once

        fseek(fptr,13,SEEK_SET);
        char spc;
	short sectors_per_cluster;
        fread(&spc, 1,1,fptr); //read 1 byte once
	sectors_per_cluster = (short)spc;

        uint32_t data_start = bytes_per_sector* (reserved_sector_count + (num_fats*sectors_per_fat));

        uint32_t fat_start = reserved_sector_count * bytes_per_sector;

        uint32_t bytes_per_cluster = sectors_per_cluster * bytes_per_sector;

	fseek(fptr, cluster_to_byte(dir_cluster, data_start, sectors_per_cluster,bytes_per_sector), SEEK_SET); //jump to beggining of directory
	int fileCount = 0;
	uint32_t curCluster = dir_cluster;
	char name[12];
        do
                {
		name[0] = '\0'; //clear name to re-read
                if (fileCount >= bytes_per_cluster/32) //we need to look for the rest of the directory entries elsewhere
                        {
                        curCluster = find_next_cluster(curCluster, fat_start, fptr);
                        fseek(fptr, cluster_to_byte(curCluster, data_start, sectors_per_cluster, bytes_per_sector), SEEK_SET); //jump to next cluster
                        fileCount = 0;
                        }
                fread(name, 1, 12, fptr);
                char attr = name[11]; //attribute
                name[11] = '\0'; //null terminate
		
                if (!(attr == 0x0F || (unsigned char)name[0] == 0xE5)) //if its a longname entry or a deleted file, ignore
                        {
                int x = 0;
                while (x < 11 && name[x] != ' ')
                        {x++;}
                name[x] = '\0'; //for the sake of comparision, get rid of the space padding
                //name is now accurate
                }
                fseek(fptr, 20, SEEK_CUR); //advane to next entry
                fileCount++;
                } while(curCluster < 0x0FFFFFF8 && (name[0] != '\0') && (strcmp(name,filename) != 0));
	fseek(fptr, -32, SEEK_CUR); //make up for it advancing before leaving loop
	
	if (strcmp(name,filename) != 0) //we are at the end of directory, couldnt find file
		{
		return FILE_DOESNT_EXIST;
		}
	//file exists
	long entryPoint = ftell(fptr);
	fseek(fptr, 11, SEEK_CUR);
	char attr;
	fread(&attr, 1,1, fptr); //read the attribute byte
	if (attr == 16 && isFile) //is a directory
		return IS_DIRECTORY;
	else if (attr != 16 && !isFile)
		return IS_FILE;

	if (isFile && find_open_file(dir_cluster, filename) != NULL) //check if its opened
		return FILE_IS_OPENED;

	fseek(fptr,14,SEEK_CUR); //go to lo bits cluster
	short loBits;
	fread(&loBits, 2,1,fptr);
	fseek(fptr,-8,SEEK_CUR); //go to hi bits
	uint32_t fileClus;
	fread(&fileClus,2,1,fptr);
	fileClus = fileClus << 16;
	fileClus += loBits;
	//if its a directory, check if its empty
	if (!isFile)
		{
		int newFileCount = 0;
		uint32_t newCurCluster;
		fseek(fptr, cluster_to_byte(fileClus, data_start, sectors_per_cluster, bytes_per_sector)+64, SEEK_SET); //jump inside the directory, to the third entry
		char firstByte = 'a';
	        do 	//we have to check that a directory only has deleted entries, or none at all
	                {
	                if (newFileCount >= bytes_per_cluster/32) //we need to look for the rest of the directory entries elsewhere
	                        {
	                        newCurCluster = find_next_cluster(curCluster, fat_start, fptr);
	                        fseek(fptr, cluster_to_byte(newCurCluster, data_start, sectors_per_cluster, bytes_per_sector), SEEK_SET); //jump to next cluster
	                        newFileCount = 0;
	                        }
	                fread(&firstByte, 1, 1, fptr);
          
               		fseek(fptr, 10, SEEK_CUR); //advane to attributee
			char atr;
			fread(&atr, 1,1,fptr);
			if (atr != 0x0F) //ignore if its a longname entry
				{
				if (firstByte != 0xE5 && firstByte != '\0') //if a file exists and its not long name and not deleted, this directory is not empty
					return DIR_NOT_EMPTY;
				}
			fseek(fptr, 20,SEEK_CUR); //advance to next entry
               		newFileCount++;
                	} while(newCurCluster < 0x0FFFFFF8 && (firstByte != '\0'));
		//we good
		}
	uint32_t bytes_per_fat = sectors_per_fat * bytes_per_sector;
	if (fileClus != 0) //if file has clusters allocated
	{
		for (int k = 0; k < num_fats; k++)
			free_cluster(fileClus, fat_start + (bytes_per_fat * k),fptr); //do for each fat	
	}
	//fat is clear
	fseek(fptr, entryPoint+32, SEEK_SET); //jump to next entry

	unsigned char emptyChar; //what to mark deleted entry
	unsigned char checkChar;
	if (fileCount == 16)// too look for file after this one, we must check in the next cluster for this directory
		{
		if (find_next_cluster(curCluster, fat_start, fptr) >= 0x0FFFFFF8) //this is the last file in the directory
			checkChar = '\0';
		else //there is more after this file, this is not the last file in the directory
			checkChar = 'a'; 
		}
	else
		fread(&checkChar, 1,1,fptr); //read the first byte of the next entry
	fseek(fptr,entryPoint,SEEK_SET); //go back to beggining of entry file
	if (checkChar == '\0')
		emptyChar = '\0'; //mark the file end of directory instead of empty
	else
		emptyChar = 0xE5; //mark file deleted if it was not the last entry
	fwrite(&emptyChar,1,1,fptr);
return 0;
}
