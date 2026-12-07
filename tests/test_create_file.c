#include <stdio.h>
#include <string.h>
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

    // Create a directory
    int dir = fs_create_directory(FS_ROOT_INODE, "documents");

    if (dir == -1) {
        printf("Directory creation failed!\n");
        return 1;
    }

    // Create a file inside it
    int file = fs_create_file(dir, "notes.txt");

    if (file == -1) {
        printf("File creation failed!\n");
        return 1;
    }

    printf("Created file with inode: %d\n", file);

    // Verify directory lookup
    int found = fs_lookup(dir, "notes.txt");

    if (found != file) {
        printf("File lookup failed!\n");
        return 1;
    }

    // Verify path resolution
    int resolved = fs_resolve_path("/documents/notes.txt");

    if (resolved != file) {
        printf("Path resolution failed!\n");
        return 1;
    }

    // Verify inode information
    Inode inode;

    if (fs_read_inode(file, &inode) == -1) {
        printf("Inode read failed!\n");
        return 1;
    }

    if (inode.type != FS_INODE_FILE || inode.size != 0) {
        printf("Invalid file inode!\n");
        return 1;
    }

    // Duplicate filenames must be rejected
    if (fs_create_file(dir, "notes.txt") != -1) {
        printf("Duplicate file creation was allowed!\n");
        return 1;
    }

    printf("File lookup and path resolution successful!\n");
    printf("Duplicate filename correctly rejected!\n");
    printf("TEST PASSED: File creation works!\n");

    disk_close();

    return 0;
}