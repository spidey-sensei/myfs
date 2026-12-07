#include "fs.h"

#include <stdio.h>

int main(void) {

    if (disk_open("disk.img") != 0) {
        return 1;
    }

    // Check that our filesystem is formatted
    Superblock sb;

    if (fs_load_superblock(&sb) != 0) {
        disk_close();
        return 1;
    }

    // Allocate an inode for a file
    int inode_number = fs_allocate_inode(FS_INODE_FILE);

    if (inode_number < 0) {
        disk_close();
        return 1;
    }

    printf("Allocated inode: %d\n", inode_number);

    // Allocate two data blocks for this file
    int block1 = fs_allocate_block();
    int block2 = fs_allocate_block();

    if (block1 < 0 || block2 < 0) {
        disk_close();
        return 1;
    }

    // Read the inode
    Inode inode;

    if (fs_read_inode(inode_number, &inode) != 0) {
        disk_close();
        return 1;
    }

    // Update its metadata
    inode.size = 2 * BLOCK_SIZE;
    inode.direct_blocks[0] = block1;
    inode.direct_blocks[1] = block2;

    // Save the inode
    if (fs_write_inode(inode_number, &inode) != 0) {
        disk_close();
        return 1;
    }

    // Read it again to verify persistence
    Inode verify;

    if (fs_read_inode(inode_number, &verify) != 0) {
        disk_close();
        return 1;
    }

    printf("\nInode information:\n");
    printf("Inode number: %u\n", verify.inode_number);
    printf("File size: %u bytes\n", verify.size);
    printf("First data block: %u\n", verify.direct_blocks[0]);
    printf("Second data block: %u\n", verify.direct_blocks[1]);

    if (verify.is_used == 1 &&
        verify.size == 2 * BLOCK_SIZE &&
        verify.direct_blocks[0] == (uint32_t)block1 &&
        verify.direct_blocks[1] == (uint32_t)block2) {

        printf("\nTEST PASSED: Inode operations work!\n");

    } else {
        printf("\nTEST FAILED!\n");
        disk_close();
        return 1;
    }

    disk_close();

    return 0;
}