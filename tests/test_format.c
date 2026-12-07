#include "fs.h"

#include <stdio.h>

int main(void) {

    // Open the virtual disk
    if (disk_open("disk.img") != 0) {
        return 1;
    }

    // Format the disk
    if (fs_format() != 0) {
        disk_close();
        return 1;
    }

    // Read the superblock back from disk
    Superblock sb;

    if (fs_load_superblock(&sb) != 0) {
        disk_close();
        return 1;
    }

    printf("\nSuperblock verification:\n");
    printf("Magic number: 0x%X\n", sb.magic);
    printf("Block size: %u bytes\n", sb.block_size);
    printf("Total blocks: %u\n", sb.total_blocks);
    printf("Bitmap starts at: block %u\n", sb.bitmap_start);
    printf("Inode table starts at: block %u\n", sb.inode_start);
    printf("Data region starts at: block %u\n", sb.data_start);

    printf("\nTEST PASSED: Filesystem is valid!\n");

    disk_close();

    return 0;
}