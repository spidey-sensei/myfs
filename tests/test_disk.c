#include "fs.h"

#include <stdio.h>
#include <string.h>

int main(void) {
    char write_buffer[BLOCK_SIZE] = {0};
    char read_buffer[BLOCK_SIZE] = {0};

    // Open our virtual disk
    if (disk_open("disk.img") != 0) {
        return 1;
    }

    // Put some data into the buffer
    strcpy(write_buffer, "Hello from my custom filesystem!");

    // Write to block 5
    if (disk_write_block(5, write_buffer) != 0) {
        disk_close();
        return 1;
    }

    printf("Data written successfully!\n");

    // Read block 5
    if (disk_read_block(5, read_buffer) != 0) {
        disk_close();
        return 1;
    }

    printf("Data read: %s\n", read_buffer);

    // Verify that the data matches
    if (strcmp(write_buffer, read_buffer) == 0) {
        printf("TEST PASSED: Data matches!\n");
    } else {
        printf("TEST FAILED: Data does not match!\n");
    }

    disk_close();

    return 0;
}