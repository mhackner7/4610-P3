#include "update.h"
#include "helpers.h"
#include <stdlib.h>
#include <string.h>

void cmd_write(shell_state *state, tokenlist *tokens)
	{
        if (!check_args(tokens, 3)) //check arguments
                return;
        uint32_t dir_clus = state->cwd_cluster; //cluster of current directory
        FILE* fptr = state->fs.img; //file ptr
	str_upr(tokens->items[1]);
	printf("h");
	int x = write(tokens->items[1], tokens->items[2], fptr, dir_clus);
	if (x == FILE_IS_CLOSED)
		fprintf(stderr,"Error: %s is not open for writing\n", tokens->items[1]);
	else if (x == FILE_DOESNT_EXIST)
		fprintf(stderr,"Error: %s wasnt found\n", tokens->items[1]);
	else if (x == IS_DIRECTORY)
		fprintf(stderr,"Error: %s is a directory\n", tokens->items[1]);
	}
void cmd_move(shell_state *state, tokenlist *tokens)
	{
        if (!check_args(tokens, 3)) //check arguments
                return;
	str_upr(tokens->items[1]);
	str_upr(tokens->items[2]);
        uint32_t dir_clus = state->cwd_cluster; //cluster of current directory
        FILE* fptr = state->fs.img; //file ptr
	int x = move(tokens->items[1], tokens->items[2], fptr, dir_clus);
	if (x == FILE_DOESNT_EXIST)
		fprintf(stderr,"Error: %s wasnt found\n",tokens->items[1]); 	
	else if (x == IS_FILE)
		fprintf(stderr,"Error: %s is a file\n",tokens->items[2]); 	
	else if (x == FILE_IS_OPENED)
		fprintf(stderr,"Error: %s must be closed\n",tokens->items[1]); 	
	}
int move(char* arg1, char* arg2, FILE* fptr, uint32_t dir_cluster)
	{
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

	uint32_t dir_offset = cluster_to_byte(dir_cluster, data_start,bytes_per_sector,sectors_per_cluster);

	uint32_t fat_start = reserved_sector_count * bytes_per_sector;

	uint32_t bytes_per_cluster = sectors_per_cluster * bytes_per_sector;

	fseek(fptr, dir_offset, SEEK_SET); //jump to the beginning of the directory
	
	char to[32];
	char from[32]; //entires for the files we are moving to and from
	long toOffset = -1;
	long fromOffset = -1;
	bool foundTo, foundFrom;
	foundTo = foundFrom = false;
	char name[12]; //will read names to compare with parameters
	int fileCount = 0;
	uint32_t curCluster = dir_cluster;
	do
		{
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
		if (strcmp(name, arg1) == 0) //found argument 1
			{
			fseek(fptr, -12, SEEK_CUR);//go back to beggining of entry
			fromOffset = ftell(fptr); //save the current position
			fread(from, 1, 32, fptr); //read the whole entry into from
			fseek(fptr,-20, SEEK_CUR); //we expect to be on byte 12 now
			foundFrom = true;
			}
		if (strcmp(name, arg2) == 0) //found argument 2
			{
			fseek(fptr, -12, SEEK_CUR);//go back to beggining of entry
			toOffset = ftell(fptr); //save the current position
			fread(to, 1, 32, fptr); //read the whole entry into from
			fseek(fptr,-20, SEEK_CUR); //we expect to be on byte 12 now
			foundTo = true;
			}
		}
		fseek(fptr, 20, SEEK_CUR); //advane to next entry
		fileCount++;
		} while(curCluster < 0x0FFFFFF8 && (name[0] != '\0'));
	if (!foundFrom) //first argument must exist
		{
		return FILE_DOESNT_EXIST;
		}	
	
	if (from[11] != (char)16 && find_open_file(dir_cluster,arg1) != NULL) //if file is closed and is a file
		return FILE_IS_OPENED;

	if (!foundTo) //destination doesnt exist, rename first argument entry to arg 2
		{
		fseek(fptr, fromOffset, SEEK_SET); //jump to first argument entry
		fwrite(arg2, 1, strlen(arg2), fptr); //write the second arguemnt to the entry
		char c = ' ';
		for (int i = 0; i < 11- strlen(arg2); i++)
			fwrite(&c, 1, 1, fptr); //space pad
		return 0;
		}
	//arg1 and arg2 exists
	if (to[11] != (char)16) //if arg2 is a file
		return IS_FILE;
	//arg1 and arg2 exists and arg2 is a directory
	fseek(fptr,fromOffset,SEEK_SET); //jump to beggining of the file we are moving
	unsigned char deleted = 0xE5;
	fwrite(&deleted, 1,1,fptr); //make the file deleted
	short loBits;
	fseek(fptr, toOffset + 26, SEEK_SET); //read the cluster number of the destination directory
	fread(&loBits, 2 ,1, fptr);
	uint32_t toClus;
	fseek(fptr, -8, SEEK_CUR);
	fread(&toClus, 2, 1, fptr);
	//toClus is now just the highbits
	toClus = toClus << 16;
	toClus += loBits;
	if (toClus == 0) //.. directories to the root have cluster 0, that should go to root
		toClus = root_cluster;
	fseek(fptr, cluster_to_byte(toClus, data_start, sectors_per_cluster, bytes_per_sector), SEEK_SET); //jump to the destination directory
	char firstByte = 'a';
	fileCount = 0;
	curCluster = toClus;
	uint32_t lastCluster;
	while (firstByte != '\0' && (unsigned char)firstByte != 0xE5 && curCluster < 0x0FFFFFF8)
		{
		if (fileCount != 0)
			fseek(fptr, 31, SEEK_CUR); //move 31 bytes ahead
		if (fileCount >= bytes_per_cluster/32) //we need to look for the rest of the directory entries elsewhere
			{
			lastCluster = curCluster;
			curCluster = find_next_cluster(curCluster, fat_start, fptr);
			fseek(fptr, cluster_to_byte(curCluster, data_start, sectors_per_cluster, bytes_per_sector), SEEK_SET); //jump to next cluster
			fileCount = 0;
			}
		fread(&firstByte, 1, 1, fptr); //read the first byte of each entry
		fileCount++;
		}
	if (curCluster >= 0x0FFFFFF8) //if last available spot was the last one in its cluster, we need to allocate a new cluster
		{
	uint32_t bytes_per_fat = sectors_per_fat * bytes_per_sector;
		for (int k = 0; k < num_fats; k++)
			new_cluster(toClus,fat_start + (bytes_per_fat * k),fptr); //allocate a new cluster to the one we are in, same for each fat copy
		curCluster = lastCluster;// cur cluster is now the one before the end of chain marker
		curCluster = find_next_cluster(curCluster, fat_start, fptr); //cur Cluster is now the newly allocated cluster
		fseek(fptr, cluster_to_byte(curCluster, data_start, sectors_per_cluster,bytes_per_sector), SEEK_SET); //seek to beggining of this new cluster
		}
	else
		fseek(fptr, -1, SEEK_CUR); //we are 1 byte behing
	fwrite(from, 1, 32, fptr); //write the whole entry into the free spot;
	return 0;
	}

int write(char* filename, char* string, FILE* fptr, uint32_t dir_cluster)
	{
// im gonna use these values a lot so i dont want to re-read them for 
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
short sectors_per_cluster;
char spc;
fread(&spc, 1,1,fptr); //read 1 byte once
sectors_per_cluster = (short)spc;

uint32_t data_start = bytes_per_sector* (reserved_sector_count + (num_fats*sectors_per_fat));

uint32_t dir_offset = cluster_to_byte(dir_cluster, data_start,bytes_per_sector,sectors_per_cluster);

uint32_t fat_start = reserved_sector_count * bytes_per_sector;

uint32_t bytes_per_cluster = sectors_per_cluster * bytes_per_sector;

char attr; //the attribute byte
int x = 0;
uint32_t curCluster = dir_cluster;
	fseek(fptr, dir_offset, SEEK_SET);
	char name[11]; //the name of a file is 11 bytes including null terminator

	do 	{ 
		if (x >= bytes_per_cluster/32)
			{			
			curCluster = find_next_cluster(curCluster, fat_start, fptr); //update the cluster we are looking at to the next one 
			uint32_t newByte = cluster_to_byte(curCluster, data_start, bytes_per_cluster, sectors_per_cluster); //seek to the beggining of that new cluster
			fseek(fptr, newByte, SEEK_SET);
			x = 0; //reset counter
			}	
		name[0] = '\0';	
		fread(name,1, 11, fptr);
		if (name[0] == '\0') //if the first byte is zero
			{
			return FILE_DOESNT_EXIST; //end of directory couldnt find file
			}
		fread(&attr, 1,1,fptr);
		if (attr != (char)15 && (unsigned char)name[0] != 0xE5 ) //if its a long file, skip, or a deleted file
			{
			int x = 0;
			while (x < 11 && name[x] != ' ') //the names are space padded, so i will replace the first space with a null terminator so we can compare with string			
				x++;
			name[x] = '\0'; //null terminate 
			}
		else
			{
			name[0] = '\0';
			}
		fseek(fptr,20,SEEK_CUR); //move it 20 bytes ahead, we read 12 32-12 = 20
		x++; //counter to check if we need to move to next cluster
		} while ((strcmp(name, filename) != 0));
	if (attr == (char)16) //sixten is 0x10 which means its a directory
		{
		return IS_DIRECTORY;
		}
	open_file* fileInfo = find_open_file(dir_cluster,filename);
	if (fileInfo == NULL || (fileInfo != NULL && (fileInfo->mode != MODE_WRITE && fileInfo->mode != (MODE_WRITE+MODE_READ))) ) //it is not open for writing
		return FILE_IS_CLOSED;
	uint32_t fileOffset = fileInfo->offset; //get the file offset
	short FsClusLo; //lo bits of the first cluster to the file we are trying to write to
	fseek(fptr, -6, SEEK_CUR);
	fread(&FsClusLo, 2, 1, fptr); //read the lo order bits
	short FsClusHi;
	fseek(fptr, -8, SEEK_CUR);
	fread(&FsClusHi, 2,1,fptr);
	FsClusHi = FsClusHi << 16; //move it back 2 bytes
	uint32_t fileClus = (uint32_t)FsClusHi + FsClusLo; //should be the first cluster of the file we are trying to write to
	uint32_t bytes_per_fat = sectors_per_fat * bytes_per_sector;
	
	if (fileClus == 0) //this is a brand new file, lets allocate it an empty cluster
		{
		uint32_t i;
		for (int k = 0; k < num_fats; k++) //do for each fat
			i = new_cluster(fileClus,fat_start + (bytes_per_fat * k),fptr);
		short newLoBit = (short)(i & 0x0000FFFF ); //extract the lower 2 bytes
		short newHiBit = (short)(i & 0xFFFF0000); //extract the high 2 bytes
		fseek(fptr, -2, SEEK_CUR); //move it to high bits section
		fwrite(&newHiBit,2,1,fptr); //write those 2 bytes
		fseek(fptr, 4, SEEK_CUR); //move it to low bits section
		fwrite(&newLoBit,2,1,fptr); //write those 2 bytes
		fileClus = i; //update fileClus
		fseek(fptr,-6,SEEK_CUR); //move pointer back to where it started
		}
	uint32_t fileSize;
	fseek(fptr, 6, SEEK_CUR); //its at ofset 22, move it to 28 for the size
	fread(&fileSize, 4,1,fptr); //read 4 bytes for the size
	uint32_t fileClusterCount = (fileSize + bytes_per_cluster - 1) / bytes_per_cluster; //how many allocated clusters the file currently has
	uint32_t newClusterCount = fileClusterCount; //how many alloicated clusters the file will need
	uint32_t charsToWrite = strlen(string);
	uint32_t newSize = charsToWrite + fileOffset; //make this a variable so we can use it in fwrite
	if (fileOffset + charsToWrite > fileSize)
		{
		newClusterCount = (fileOffset + charsToWrite + bytes_per_cluster - 1) / bytes_per_cluster;
		fseek(fptr,-4,SEEK_CUR); //at byte 32 rn, go back 4
		fwrite(&newSize,4,1,fptr); //change that size
		}
	fseek(fptr, fileOffset,SEEK_CUR); //jump to the offset point in the file

	if (newClusterCount > fileClusterCount) //we need to allocate new clusters in the fat
		{
		for (int i = 0; i < newClusterCount - fileClusterCount; i++) //we need to make some ammount of new clusters
			{
			for (int k = 0; k < num_fats; k++)
				{
				new_cluster(fileClus,fat_start + (bytes_per_fat * k),fptr); //new cluster for each fat
				}
			}
		}
	int howMany = fileOffset / bytes_per_cluster; //which cluster in the chain the file pointer starts at
	curCluster = fileClus;
	for (int i = 0; i < howMany; i++)
		curCluster = find_next_cluster(curCluster, fat_start,fptr); //go to the cluster the file offset is on
	uint32_t charsWritten = 0; //ammount of chars written thus far
	int i = 0;
	while (charsWritten < charsToWrite)
		{
		if (i == 0)
			fseek(fptr, cluster_to_byte(curCluster, data_start, bytes_per_sector, sectors_per_cluster) + (fileOffset % bytes_per_cluster) , SEEK_SET); //set fptr to start of cluster at the file pointer
		else
			fseek(fptr, cluster_to_byte(curCluster, data_start, bytes_per_sector, sectors_per_cluster), SEEK_SET); //set fptr to start of cluster
		if ((i != 0 && charsToWrite - charsWritten > bytes_per_cluster) || (i == 0 && (fileOffset % bytes_per_cluster) + charsToWrite - charsWritten > bytes_per_cluster)) //if we are gonna write into the next cluster 
			{
			if (i == 0)
				{
				fwrite(string + charsWritten, sizeof(char), bytes_per_cluster - (fileOffset % bytes_per_cluster), fptr); //write ammount of bytes left till end of cluster
				charsWritten += bytes_per_cluster - (fileOffset % bytes_per_cluster);
				}
			else
				{
				fwrite(string + charsWritten, sizeof(char), bytes_per_cluster, fptr);				
				charsWritten += bytes_per_cluster;
				}
			}
		else
			{
			fwrite(string + charsWritten, sizeof(char), charsToWrite - charsWritten, fptr); 
			charsWritten += charsToWrite - charsWritten;
			}	
		curCluster = find_next_cluster(curCluster, fat_start,fptr); //go to the next cluster
		i++;
		}
	fileInfo->offset = fileOffset + charsToWrite; //update the offset
	return 0; 
	}


