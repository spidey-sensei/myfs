#define FUSE_USE_VERSION 26

#include <fuse.h>
#include <stdio.h>

int main(void) {
    printf("FUSE version: %d\n", fuse_version());
    printf("FUSE headers and library are working!\n");
    return 0;
}