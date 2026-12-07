#include <stdio.h>
#include "fs.h"

int main() {

    if (disk_open("disk.img") == -1) {
        printf("Disk open failed!\n");
        return 1;
    }

    if (fs_format() == -1 || fs_init_root() == -1) {
        printf("Filesystem initialization failed!\n");
        return 1;
    }

    // Create a parent directory
    int parent = fs_create_directory(FS_ROOT_INODE, "projects");

    if (parent == -1) {
        printf("Parent directory creation failed!\n");
        return 1;
    }

    // Create a child directory inside it
    int child = fs_create_directory(parent, "documents");

    if (child == -1) {
        printf("Child directory creation failed!\n");
        return 1;
    }

    // Parent must not be deletable while it contains a child
    if (fs_delete_directory(FS_ROOT_INODE, "projects") != -1) {
        printf("ERROR: Deleted a non-empty directory!\n");
        return 1;
    }

    printf("Non-empty directory correctly protected!\n");

    // Delete the empty child first
    if (fs_delete_directory(parent, "documents") == -1) {
        printf("Child directory deletion failed!\n");
        return 1;
    }

    // Now the parent is empty, so delete it
    if (fs_delete_directory(FS_ROOT_INODE, "projects") == -1) {
        printf("Parent directory deletion failed!\n");
        return 1;
    }

    // Verify it no longer exists
    if (fs_lookup(FS_ROOT_INODE, "projects") != -1) {
        printf("ERROR: Directory still exists!\n");
        return 1;
    }

    printf("Empty directory deleted successfully!\n");
    printf("TEST PASSED: Directory deletion works!\n");

    disk_close();

    return 0;
}