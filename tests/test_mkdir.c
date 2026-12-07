#include "fs.h"
#include <stdio.h>

int main(void) {

    if (disk_open("disk.img") == -1)
        return 1;

    if (fs_format() == -1)
        return 1;

    if (fs_init_root() == -1)
        return 1;

    // Create a directory inside root.
    int projects = fs_create_directory(
        FS_ROOT_INODE,
        "projects"
    );

    if (projects == -1) {
        printf("Directory creation failed!\n");
        disk_close();
        return 1;
    }

    printf("Created directory with inode: %d\n", projects);

    // Verify that root contains the directory.
    int result = fs_lookup(FS_ROOT_INODE, "projects");

    if (result != projects) {
        printf("Directory lookup failed!\n");
        disk_close();
        return 1;
    }

    // Verify path resolution.
    result = fs_resolve_path("/projects");

    if (result != projects) {
        printf("Path resolution failed!\n");
        disk_close();
        return 1;
    }

    printf("TEST PASSED: Directory creation works!\n");

    disk_close();

    return 0;
}