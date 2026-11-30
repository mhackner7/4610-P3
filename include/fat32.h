#pragma once

#include <stdint.h>
#include <stdio.h>

/* FAT32 boot sector / BIOS Parameter Block, bytes 0-89 of the image. */
typedef struct __attribute__((packed)) {
	uint8_t  BS_jmpBoot[3];
	uint8_t  BS_OEMName[8];
	uint16_t BPB_BytsPerSec;
	uint8_t  BPB_SecPerClus;
	uint16_t BPB_RsvdSecCnt;
	uint8_t  BPB_NumFATs;
	uint16_t BPB_RootEntCnt;
	uint16_t BPB_TotSec16;
	uint8_t  BPB_Media;
	uint16_t BPB_FATSz16;
	uint16_t BPB_SecPerTrk;
	uint16_t BPB_NumHeads;
	uint32_t BPB_HiddSec;
	uint32_t BPB_TotSec32;
	uint32_t BPB_FATSz32;
	uint16_t BPB_ExtFlags;
	uint16_t BPB_FSVer;
	uint32_t BPB_RootClus;
	uint16_t BPB_FSInfo;
	uint16_t BPB_BkBootSec;
	uint8_t  BPB_Reserved[12];
	uint8_t  BS_DrvNum;
	uint8_t  BS_Reserved1;
	uint8_t  BS_BootSig;
	uint32_t BS_VolID;
	uint8_t  BS_VolLab[11];
	uint8_t  BS_FilSysType[8];
} BPB;

#define FAT_ENTRY_MASK 0x0FFFFFFF
#define FAT_EOC_MIN    0x0FFFFFF8

typedef struct {
	FILE *img;
	const char *name;        /* basename of the image path (points into argv) */
	BPB bpb;

	uint32_t total_sectors;
	uint32_t cluster_size;   /* bytes per cluster */
	uint64_t fat_offset;     /* byte offset of FAT #1 */
	uint64_t data_offset;    /* byte offset of cluster 2 */
	uint32_t total_clusters; /* clusters in the data region */
	uint32_t fat_entries;    /* entries in one FAT */
	uint64_t image_size;     /* bytes */
} fat32_fs;

/* Opens and validates the image. Prints an error and returns 0 on failure, 1 on success. */
int fat32_mount(const char *path, fat32_fs *fs);
void fat32_unmount(fat32_fs *fs);

uint64_t cluster_offset(const fat32_fs *fs, uint32_t cluster);
int cluster_is_valid(const fat32_fs *fs, uint32_t cluster);

/* Reads the FAT entry for a cluster into *value (masked to 28 bits). Returns 1 on success. */
int fat_get(fat32_fs *fs, uint32_t cluster, uint32_t *value);
int fat_is_eoc(uint32_t value);

/* Reads len bytes at an absolute image offset. Returns 1 on success. */
int read_bytes(fat32_fs *fs, uint64_t offset, void *buf, size_t len);
