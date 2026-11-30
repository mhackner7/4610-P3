#include "fat32.h"

#include <errno.h>
#include <string.h>

static const char *path_basename(const char *path) {
	const char *slash = strrchr(path, '/');
	return slash ? slash + 1 : path;
}

static int is_power_of_two(uint32_t x) {
	return x != 0 && (x & (x - 1)) == 0;
}

int read_bytes(fat32_fs *fs, uint64_t offset, void *buf, size_t len) {
	if (fseek(fs->img, (long)offset, SEEK_SET) != 0) {
		fprintf(stderr, "Error: seek to offset %llu failed\n", (unsigned long long)offset);
		return 0;
	}
	if (fread(buf, 1, len, fs->img) != len) {
		fprintf(stderr, "Error: read of %zu bytes at offset %llu failed\n",
			len, (unsigned long long)offset);
		return 0;
	}
	return 1;
}

/* Checks that the boot sector describes a FAT32 volume we can safely navigate. */
static int validate_bpb(const fat32_fs *fs, const uint8_t sig[2]) {
	const BPB *b = &fs->bpb;

	if (sig[0] != 0x55 || sig[1] != 0xAA) {
		fprintf(stderr, "Error: missing boot sector signature (0x55AA); not a FAT image\n");
		return 0;
	}
	if (!is_power_of_two(b->BPB_BytsPerSec) || b->BPB_BytsPerSec < 512 || b->BPB_BytsPerSec > 4096) {
		fprintf(stderr, "Error: invalid bytes per sector (%u)\n", b->BPB_BytsPerSec);
		return 0;
	}
	if (!is_power_of_two(b->BPB_SecPerClus)) {
		fprintf(stderr, "Error: invalid sectors per cluster (%u)\n", b->BPB_SecPerClus);
		return 0;
	}
	if (b->BPB_NumFATs == 0 || b->BPB_RsvdSecCnt == 0) {
		fprintf(stderr, "Error: invalid FAT count or reserved sector count\n");
		return 0;
	}
	if (b->BPB_FATSz16 != 0 || b->BPB_FATSz32 == 0 || b->BPB_RootEntCnt != 0) {
		fprintf(stderr, "Error: image is not FAT32 (looks like FAT12/FAT16)\n");
		return 0;
	}
	if (fs->total_sectors <= (uint32_t)b->BPB_RsvdSecCnt + b->BPB_NumFATs * b->BPB_FATSz32) {
		fprintf(stderr, "Error: boot sector sizes are inconsistent\n");
		return 0;
	}
	if (!cluster_is_valid(fs, b->BPB_RootClus)) {
		fprintf(stderr, "Error: invalid root cluster (%u)\n", b->BPB_RootClus);
		return 0;
	}
	if (fs->image_size < fs->data_offset) {
		fprintf(stderr, "Error: image is smaller than its boot sector claims\n");
		return 0;
	}
	return 1;
}

int fat32_mount(const char *path, fat32_fs *fs) {
	memset(fs, 0, sizeof(*fs));
	fs->name = path_basename(path);

	fs->img = fopen(path, "r+b");
	if (fs->img == NULL) {
		fprintf(stderr, "Error: cannot open image '%s': %s\n", path, strerror(errno));
		return 0;
	}

	if (fseek(fs->img, 0, SEEK_END) != 0) {
		fprintf(stderr, "Error: cannot determine size of '%s'\n", path);
		fat32_unmount(fs);
		return 0;
	}
	long end = ftell(fs->img);
	if (end < 512) {
		fprintf(stderr, "Error: '%s' is too small to be a FAT32 image\n", path);
		fat32_unmount(fs);
		return 0;
	}
	fs->image_size = (uint64_t)end;

	uint8_t sig[2];
	if (!read_bytes(fs, 0, &fs->bpb, sizeof(BPB)) || !read_bytes(fs, 510, sig, 2)) {
		fat32_unmount(fs);
		return 0;
	}

	const BPB *b = &fs->bpb;
	fs->total_sectors = b->BPB_TotSec32 ? b->BPB_TotSec32 : b->BPB_TotSec16;
	fs->cluster_size = (uint32_t)b->BPB_BytsPerSec * b->BPB_SecPerClus;
	fs->fat_offset = (uint64_t)b->BPB_RsvdSecCnt * b->BPB_BytsPerSec;

	uint32_t data_start = b->BPB_RsvdSecCnt + b->BPB_NumFATs * b->BPB_FATSz32;
	fs->data_offset = (uint64_t)data_start * b->BPB_BytsPerSec;
	if (b->BPB_SecPerClus != 0 && fs->total_sectors > data_start)
		fs->total_clusters = (fs->total_sectors - data_start) / b->BPB_SecPerClus;
	if (b->BPB_BytsPerSec != 0)
		fs->fat_entries = (uint32_t)((uint64_t)b->BPB_FATSz32 * b->BPB_BytsPerSec / 4);

	if (!validate_bpb(fs, sig)) {
		fat32_unmount(fs);
		return 0;
	}
	return 1;
}

void fat32_unmount(fat32_fs *fs) {
	if (fs->img != NULL) {
		fclose(fs->img);
		fs->img = NULL;
	}
}

int cluster_is_valid(const fat32_fs *fs, uint32_t cluster) {
	return cluster >= 2 && cluster < fs->total_clusters + 2;
}

uint64_t cluster_offset(const fat32_fs *fs, uint32_t cluster) {
	return fs->data_offset + (uint64_t)(cluster - 2) * fs->cluster_size;
}

int fat_get(fat32_fs *fs, uint32_t cluster, uint32_t *value) {
	uint32_t raw;
	if (!read_bytes(fs, fs->fat_offset + (uint64_t)cluster * 4, &raw, sizeof(raw)))
		return 0;
	*value = raw & FAT_ENTRY_MASK;
	return 1;
}

int fat_is_eoc(uint32_t value) {
	return value >= FAT_EOC_MIN;
}
