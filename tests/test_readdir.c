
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

    // Create two directories in root
    int projects = fs_create_directory(FS_ROOT_INODE, "projects");
    int documents = fs_create_directory(FS_ROOT_INODE, "documents");

    if (projects == -1 || documents == -1) {
        printf("Directory creation failed!\n");
        return 1;
    }

    // Create a file inside projects
    if (fs_create_file(projects, "notes.txt") == -1) {
        printf("File creation failed!\n");
        return 1;
    }

    // List root directory
    DirEntry entries[128];

    int count = fs_read_dir(FS_ROOT_INODE, entries, 128);

    if (count == -1) {
        printf("Root directory listing failed!\n");
        return 1;
    }

    printf("\nRoot directory contents:\n");

    for (int i = 0; i < count; i++) {
        printf("%s -> inode %u\n",
               entries[i].name,
               entries[i].inode_number);
    }

    // Verify root has ., .., projects and documents
    if (count != 4) {
        printf("Unexpected number of root entries!\n");
        return 1;
    }

    // List projects directory
    count = fs_read_dir(projects, entries, 128);

    if (count != 3) {
        printf("Unexpected number of projects entries!\n");
        return 1;
    }

    printf("\nProjects directory contents:\n");

    for (int i = 0; i < count; i++) {
        printf("%s -> inode %u\n",
               entries[i].name,
               entries[i].inode_number);
    }

    printf("\nTEST PASSED: Directory listing works!\n");

    disk_close();

    return 0;
}
