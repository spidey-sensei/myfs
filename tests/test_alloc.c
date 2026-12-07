#include "fs.h"

#include <stdio.h>

int main(void) {

    if (disk_open("disk.img") != 0) {
        return 1;
    }

    // Verify that the disk is formatted
    Superblock sb;

    if (fs_load_superblock(&sb) != 0) {
        disk_close();
        return 1;
    }

    // Allocate two blocks
    int block1 = fs_allocate_block();
    int block2 = fs_allocate_block();

    printf("Allocated block: %d\n", block1);
    printf("Allocated block: %d\n", block2);

    if (block1 != DATA_START || block2 != DATA_START + 1) {
        printf("TEST FAILED: Unexpected allocation\n");
        disk_close();
        return 1;
    }

    // Free the first block
    if (fs_free_block(block1) != 0) {
        disk_close();
        return 1;
    }

    printf("Freed block: %d\n", block1);

    // Allocate again
    int block3 = fs_allocate_block();

    printf("Allocated block again: %d\n", block3);

    if (block3 != block1) {
        printf("TEST FAILED: Freed block was not reused\n");
        disk_close();
        return 1;
    }

    printf("\nTEST PASSED: Block allocation works!\n");

    disk_close();

    return 0;
}