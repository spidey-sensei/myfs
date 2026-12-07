#include "fs.h"
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>

static int disk_fd = -1;

int disk_open(const char *path) {
    disk_fd = open(path, O_RDWR);
    if (disk_fd == -1) {
        perror("Failed to open disk");
        return -1;
    }
    struct stat st;
    if (fstat(disk_fd, &st) == -1 || st.st_size != DISK_SIZE) {
        fprintf(stderr, "Invalid disk image size\n");
        close(disk_fd);
        disk_fd = -1;
        return -1;
    }
    return 0;
}

void disk_close(void) {
    if (disk_fd != -1) {
        close(disk_fd);
        disk_fd = -1;
    }
}

int disk_read_block(int block_number, void *buffer) {
    if (disk_fd == -1 ||
        block_number < 0 ||
        block_number >= TOTAL_BLOCKS) {
        return -1;
    }
    off_t offset = (off_t)block_number * BLOCK_SIZE;
    ssize_t bytes_read = 0;
    while (bytes_read < BLOCK_SIZE) {
        ssize_t result = pread(disk_fd, (char *)buffer + bytes_read, BLOCK_SIZE - bytes_read, offset + bytes_read);
        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("Block read failed");
            return -1;
        }
        if (result == 0) {
            fprintf(stderr, "Unexpected end of disk image\n");
            return -1;
        }
        bytes_read += result;
    }
    return 0;
}

int disk_write_block(int block_number, const void *buffer) {
    if (disk_fd == -1 || block_number < 0 || block_number >= TOTAL_BLOCKS) {
        return -1;
    }
    off_t offset = (off_t)block_number * BLOCK_SIZE;
    ssize_t bytes_written = 0;
    while (bytes_written < BLOCK_SIZE) {
        ssize_t result = pwrite(disk_fd, (const char *)buffer + bytes_written, BLOCK_SIZE - bytes_written, offset + bytes_written);
        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("Block write failed");
            return -1;
        }
        if (result == 0) {
            fprintf(stderr, "Block write made no progress\n");
            return -1;
        }
        bytes_written += result;
    }
    return 0;
}