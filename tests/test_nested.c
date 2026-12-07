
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

    // 1. Create nested directories
    int projects = fs_create_directory(FS_ROOT_INODE, "projects");
    if (projects == -1) {
        printf("Projects creation failed!\n");
        return 1;
    }

    int documents = fs_create_directory(projects, "documents");
    if (documents == -1) {
        printf("Documents creation failed!\n");
        return 1;
    }

    // 2. Create a file inside documents
    int file = fs_create_file(documents, "notes.txt");
    if (file == -1) {
        printf("File creation failed!\n");
        return 1;
    }

    // 3. Write content
    const char *message = "My custom filesystem works!";
    size_t length = strlen(message);

    if (fs_write_file(file, message, length, 0) == -1) {
        printf("File write failed!\n");
        return 1;
    }

    // 4. Read content
    char buffer[100] = {0};

    if (fs_read_file(file, buffer, length, 0) == -1) {
        printf("File read failed!\n");
        return 1;
    }

    if (memcmp(message, buffer, length) != 0) {
        printf("Content mismatch!\n");
        return 1;
    }

    printf("File content: %s\n", buffer);

    // 5. Verify path resolution
    int resolved = fs_resolve_path("/projects/documents/notes.txt");

    if (resolved != file) {
        printf("Nested path resolution failed!\n");
        return 1;
    }

    printf("Nested path resolution successful!\n");

    // 6. A non-empty directory must not be deleted
    if (fs_delete_directory(projects, "documents") != -1) {
        printf("ERROR: Deleted a non-empty directory!\n");
        return 1;
    }

    printf("Non-empty directory correctly protected!\n");

    // 7. Delete the file
    if (fs_delete_file(documents, "notes.txt") == -1) {
        printf("File deletion failed!\n");
        return 1;
    }

    // 8. Delete the now-empty directories
    if (fs_delete_directory(projects, "documents") == -1) {
        printf("Documents deletion failed!\n");
        return 1;
    }

    if (fs_delete_directory(FS_ROOT_INODE, "projects") == -1) {
        printf("Projects deletion failed!\n");
        return 1;
    }

    printf("Nested file and directory deletion successful!\n");
    printf("TEST PASSED: Complete nested filesystem workflow!\n");

    disk_close();
    return 0;
}
