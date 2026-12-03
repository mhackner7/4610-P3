#include "helpers.h"
#include <ctype.h>

void str_upr(char* s)
	{
	int i = 0;
	while (s[i] != '\0')
		{
		if (isalpha(s[i]))
			s[i] = toupper(s[i]);
		i++;
		}
	}

void list_dir(uint32_t dir, FILE* fptr)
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
        short sectors_per_cluster;
        fread(&sectors_per_cluster, 1,1,fptr); //read 1 byte once

        uint32_t data_start = bytes_per_sector* (reserved_sector_count + (num_fats*sectors_per_fat));

        uint32_t fat_start = reserved_sector_count * bytes_per_sector;

        uint32_t bytes_per_cluster = sectors_per_cluster * bytes_per_sector;

        uint32_t curCluster = dir;
        fseek(fptr, cluster_to_byte(curCluster, data_start, sectors_per_cluster, bytes_per_cluster), SEEK_SET);
        
        char name[12];
        name[0] = 'a';
        int fileCount = 0;
        while (name[0] != '\0' && curCluster < 0x0FFFFFF8)
                {
                if (fileCount >= bytes_per_cluster/32) //we need to look for the rest of the directory entries elsewhere
                        {
                        curCluster = find_next_cluster(curCluster, fat_start, fptr);
                        fseek(fptr, cluster_to_byte(curCluster, data_start, sectors_per_cluster, bytes_per_sector), SEEK_SET); //jump to next cluster
                        fileCount = 0;
                        }
                fread(name, 1, 12, fptr); //read the first byte of each entry
                fseek(fptr, 20, SEEK_CUR); //move 31 bytes ahead
                fileCount++;
                char attr = name[11];
                name[11] = '\0';
                if (name[0] != '\0' && (unsigned char)name[0] != 0xE5 && attr != (char)15)
                        printf("%s\n",name);

                }

        }


uint32_t find_next_cluster(int cur, uint32_t fs, FILE* fptr)
        {
	long startPoint = ftell(fptr);
        uint32_t x;
        fseek(fptr,fs + (4*cur) ,SEEK_SET); //seek to the cur'th entry of the ffat
        fread(&x, 4, 1, fptr); //read it
        return x;
	fseek(fptr,startPoint,SEEK_SET); //restore start point
        }

uint32_t new_cluster(uint32_t startClus,uint32_t fs, FILE* fptr) //allocates 1 new cluster for a file with starting cluster startClus 
        {
	long startPoint = ftell(fptr);
        uint32_t last = -1;
        uint32_t cur = startClus;
        while (cur >= 2 &&cur < 0x0FFFFFF8) //while the next fat entry is valid
                {
                last = cur;
                cur = find_next_cluster(cur, fs, fptr);
                }
        //last is the entry in the fat which points to the end of file one
        //now lets find an empty fat entry
        uint32_t i = 2;
        while (find_next_cluster(i++,fs,fptr) != 0) //read the various fat entries untill they are 0
                { }
        i--; //i is now the fat entry which is all zeros
        if (last != -1) //if we are allocating to a new file
		{
		fseek(fptr,fs + (last*4), SEEK_SET); //file pointer is now pointing at the entry that shows 0xFFFF...
	        fwrite(&i, 4, 1, fptr); //fat[last] = i write 4 bytes once from i to that fat
		}
        fseek(fptr, fs + (4*i), SEEK_SET); //file pointer point to the free slot 
        uint32_t freeNum = 0x0FFFFFFF; //represents a free cluster
        fwrite(&freeNum, 4, 1, fptr); //writes the end marker where the free cluster was
	fseek(fptr,startPoint, SEEK_SET); //restore fptr
	return i;
        }
long cluster_to_byte(int x, uint32_t ds, short bps , short spc)
        {
	return ds + ((x-2) * spc * bps);

        }


