#include "fs.h"
#include <stdio.h>
#include <string.h>

int main(void) {

    if (disk_open("disk.img") == -1)
        return 1;

    // Start with a clean filesystem.
    if (fs_format() == -1)
        return 1;

    // Create root directory.
    if (fs_init_root() == -1)
        return 1;

    // Allocate an inode for our file.
    int file_inode = fs_allocate_inode(FS_INODE_FILE);

    if (file_inode == -1)
        return 1;

    // Add filename to root directory.
    if (fs_add_dir_entry(
            FS_ROOT_INODE,
            "notes.txt",
            file_inode) == -1)
        return 1;

    printf("Created notes.txt\n");

    // Content we want to store.
    const char *message =
        "Hello! This is my first custom filesystem.";

    size_t message_size = strlen(message);

    // Write content into the file.
    ssize_t written = fs_write_file(
        file_inode,
        message,
        message_size,
        0
    );

    if (written != (ssize_t)message_size) {
        printf("Write failed!\n");
        return 1;
    }

    printf("Written %zd bytes successfully!\n", written);

    // Read the content back.
    char read_buffer[100] = {0};

    ssize_t bytes_read = fs_read_file(
        file_inode,
        read_buffer,
        sizeof(read_buffer) - 1,
        0
    );

    if (bytes_read != (ssize_t)message_size) {
        printf("Read failed!\n");
        return 1;
    }

    printf("Read from file: %s\n", read_buffer);

    // Verify that the content matches.
    if (memcmp(message, read_buffer, message_size) != 0) {
        printf("TEST FAILED: Data does not match!\n");
        return 1;
    }

    printf("\nTEST PASSED: File read/write works!\n");

    disk_close();

    return 0;
}