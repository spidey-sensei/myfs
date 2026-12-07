
#include <stdio.h>
#include <string.h>
#include "fs.h"

int main() {

    if (disk_open("disk.img") == -1) {
        printf("Disk open failed!\n");
        return 1;
    }

    int inode = fs_resolve_path("/projects/notes.txt");

    if (inode == -1) {
        printf("File not found!\n");
        disk_close();
        return 1;
    }

    const char *message =
        "Hello from my custom filesystem!";

    ssize_t written = fs_write_file(
        inode,
        message,
        strlen(message),
        0
    );

    if (written != (ssize_t)strlen(message)) {
        printf("File write failed!\n");
        disk_close();
        return 1;
    }

    printf("File contents written successfully!\n");

    disk_close();
    return 0;
}
