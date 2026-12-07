#include "fs.h"
#include <stdio.h>

int main(void) {

    if (disk_open("disk.img") == -1)
        return 1;

    if (fs_format() == -1)
        return 1;

    if (fs_init_root() == -1)
        return 1;

    // Create a file inode.
    int file_inode = fs_allocate_inode(FS_INODE_FILE);

    if (file_inode == -1)
        return 1;

    // Add the file to the root directory.
    if (fs_add_dir_entry(
            FS_ROOT_INODE,
            "notes.txt",
            file_inode) == -1)
        return 1;

    // Resolve the file path.
    int result = fs_resolve_path("/notes.txt");

    printf("Resolved inode: %d\n", result);

    if (result != file_inode) {
        printf("TEST FAILED!\n");
        return 1;
    }

    // Test the root path.
    result = fs_resolve_path("/");

    if (result != FS_ROOT_INODE) {
        printf("Root path resolution failed!\n");
        return 1;
    }

    // Test a path that does not exist.
    result = fs_resolve_path("/missing.txt");

    if (result != -1) {
        printf("Missing path test failed!\n");
        return 1;
    }

    printf("\nTEST PASSED: Path resolution works!\n");

    disk_close();

    return 0;
}