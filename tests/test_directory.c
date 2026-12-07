#include "fs.h"
#include <stdio.h>

int main(void) {

    if (disk_open("disk.img") == -1)
        return 1;

    // Always start with a fresh filesystem
    if (fs_format() == -1)
        return 1;

    if (fs_init_root() == -1) {
        printf("Root initialization failed!\n");
        return 1;
    }

    printf("Root directory initialized!\n");

    // Create a file inode
    int file_inode = fs_allocate_inode(FS_INODE_FILE);

    if (file_inode == -1) {
        printf("File inode allocation failed!\n");
        return 1;
    }

    printf("Created file inode: %d\n", file_inode);

    // Add the filename to the root directory
    if (fs_add_dir_entry(
            FS_ROOT_INODE,
            "notes.txt",
            file_inode) == -1) {
        printf("Directory entry creation failed!\n");
        return 1;
    }

    printf("Added notes.txt to root directory!\n");

    // Search for the file
    int found = fs_lookup(FS_ROOT_INODE, "notes.txt");

    printf("Lookup result: inode %d\n", found);

    if (found != file_inode) {
        printf("TEST FAILED!\n");
        return 1;
    }

    printf("\nTEST PASSED: Directory operations work!\n");

    disk_close();

    return 0;
}