#define FUSE_USE_VERSION 26
#include <fuse.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/statvfs.h>
#include "fs.h"

static int myfs_getattr(const char *path, struct stat *st) {
    memset(st, 0, sizeof(struct stat));
    int inode_number = fs_resolve_path(path);
    if (inode_number == -1) {
        return -ENOENT;
    }
    Inode inode;
    if (fs_read_inode(inode_number, &inode) == -1) {
        return -ENOENT;
    }
    if (!inode.is_used) {
        return -ENOENT;
    }
    st->st_ino = inode_number;
    st->st_size = inode.size;
    st->st_uid = getuid();
    st->st_gid = getgid();
    st->st_blksize = BLOCK_SIZE;
    st->st_blocks = (inode.size + 511) / 512;
    if (inode.type == FS_INODE_DIR) {
        st->st_mode = S_IFDIR | 0755;
        st->st_nlink = 2;
    } else if (inode.type == FS_INODE_FILE) {
        st->st_mode = S_IFREG | 0644;
        st->st_nlink = 1;
    } else {
        return -ENOENT;
    }
    return 0;
}

static int myfs_readdir(const char *path, void *buffer, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fi) {
    (void)offset;
    (void)fi;
    int inode_number = fs_resolve_path(path);
    if (inode_number == -1) {
        return -ENOENT;
    }
    DirEntry entries[BLOCK_SIZE / sizeof(DirEntry)];
    int count = fs_read_dir(
        inode_number,
        entries,
        BLOCK_SIZE / sizeof(DirEntry)
    );
    if (count == -1) {
        return -ENOENT;
    }
    for (int i = 0; i < count; i++) {
        if (filler(buffer, entries[i].name, NULL, 0) != 0) {
            break;
        }
    }
    return 0;
}

static int myfs_read(const char *path, char *buffer, size_t size, off_t offset, struct fuse_file_info *fi) {
    (void)fi;
    if (offset < 0) {
        return -EINVAL;
    }
    if ((uint64_t)offset > UINT32_MAX) {
        return 0;
    }
    int inode_number = fs_resolve_path(path);
    if (inode_number == -1) {
        return -ENOENT;
    }
    ssize_t bytes_read = fs_read_file(inode_number, buffer, size, (uint32_t)offset);
    if (bytes_read == -1) {
        return -EIO;
    }
    return (int)bytes_read;
}

static int myfs_write(const char *path, const char *buffer, size_t size, off_t offset, struct fuse_file_info *fi) {
    (void)fi;
    if (offset < 0)
        return -EINVAL;

    // Reject writes that exceed our filesystem's maximum file size.
    if ((uint64_t)offset > MAX_FILE_SIZE ||
        size > MAX_FILE_SIZE - (uint32_t)offset)
        return -EFBIG;

    // Find the inode corresponding to this path.
    int inode_number = fs_resolve_path(path);

    if (inode_number == -1)
        return -ENOENT;

    // Perform the actual write using our filesystem implementation.
    ssize_t bytes_written = fs_write_file(
        inode_number,
        buffer,
        size,
        (uint32_t)offset
    );
    if (bytes_written == -1)
        return -EIO;

    return (int)bytes_written;
}

static int myfs_truncate(const char *path, off_t size) {
    if (size < 0)
        return -EINVAL;
    if ((uint64_t)size > MAX_FILE_SIZE)
        return -EFBIG;
    int inode_number = fs_resolve_path(path);
    if (inode_number == -1)
        return -ENOENT;
    if (fs_truncate_file(inode_number, (uint32_t)size) == -1)
        return -EIO;
    return 0;
}

static int myfs_get_parent(const char *path, int *parent_inode, char name[MAX_FILENAME]) {
    if (path == NULL || parent_inode == NULL || name == NULL)
        return -EINVAL;
    char *copy = strdup(path);
    if (copy == NULL)
        return -ENOMEM;
    size_t len = strlen(copy);
    while (len > 1 && copy[len - 1] == '/') {
        copy[--len] = '\0';
    }
    if (strcmp(copy, "/") == 0) {
        free(copy);
        return -EINVAL;
    }
    char *last_slash = strrchr(copy, '/');
    if (last_slash == NULL || last_slash[1] == '\0') {
        free(copy);
        return -EINVAL;
    }
    char *child_name = last_slash + 1;
    if (strcmp(child_name, ".") == 0 || strcmp(child_name, "..") == 0) {
        free(copy);
        return -EINVAL;
    }
    if (strlen(child_name) >= MAX_FILENAME) {
        free(copy);
        return -ENAMETOOLONG;
    }
    strcpy(name, child_name);
    if (last_slash == copy) {
        last_slash[1] = '\0';   // Parent is "/".
    } else {
        *last_slash = '\0';
    }
    *parent_inode = fs_resolve_path(copy);
    free(copy);
    if (*parent_inode == -1)
        return -ENOENT;
    return 0;
}

static int myfs_mkdir(const char *path, mode_t mode) {
    (void)mode;
    int parent_inode;
    char name[MAX_FILENAME];
    int result = myfs_get_parent(path, &parent_inode, name);
    if (result != 0)
        return result;
    Inode parent;
    if (fs_read_inode(parent_inode, &parent) == -1)
        return -EIO;
    if (!parent.is_used || parent.type != FS_INODE_DIR)
        return -ENOTDIR;
    if (fs_lookup(parent_inode, name) != -1)
        return -EEXIST;
    if (fs_create_directory(parent_inode, name) == -1)
        return -EIO;
    return 0;
}


static int myfs_rmdir(const char *path) {
    int parent_inode;
    char name[MAX_FILENAME];

    int result = myfs_get_parent(path, &parent_inode, name);

    if (result != 0)
        return result;

    int inode_number = fs_lookup(parent_inode, name);

    if (inode_number == -1)
        return -ENOENT;

    Inode dir;

    if (fs_read_inode(inode_number, &dir) == -1)
        return -EIO;

    if (!dir.is_used || dir.type != FS_INODE_DIR)
        return -ENOTDIR;

    DirEntry entries[BLOCK_SIZE / sizeof(DirEntry)];

    int count = fs_read_dir(inode_number, entries, BLOCK_SIZE / sizeof(DirEntry));

    if (count == -1)
        return -EIO;

    // A valid empty directory contains only "." and "..".
    if (count > 2)
        return -ENOTEMPTY;

    if (fs_delete_directory(parent_inode, name) == -1)
        return -EIO;

    return 0;
}

static int myfs_create(const char *path, mode_t mode, struct fuse_file_info *fi) {
    (void)mode;
    (void)fi;
    int parent_inode;
    char name[MAX_FILENAME];
    int result = myfs_get_parent(path, &parent_inode, name);
    if (result != 0)
        return result;
    Inode parent;
    if (fs_read_inode(parent_inode, &parent) == -1)
        return -EIO;
    if (!parent.is_used || parent.type != FS_INODE_DIR)
        return -ENOTDIR;
    if (fs_lookup(parent_inode, name) != -1)
        return -EEXIST;
    if (fs_create_file(parent_inode, name) == -1)
        return -EIO;
    return 0;
}


static int myfs_unlink(const char *path) {
    int parent_inode;
    char name[MAX_FILENAME];
    int result = myfs_get_parent(path, &parent_inode, name);
    if (result != 0)
        return result;
    int inode_number = fs_lookup(parent_inode, name);
    if (inode_number == -1)
        return -ENOENT;
    Inode inode;
    if (fs_read_inode(inode_number, &inode) == -1)
        return -EIO;
    if (!inode.is_used)
        return -ENOENT;
    if (inode.type == FS_INODE_DIR)
        return -EISDIR;
    if (fs_delete_file(parent_inode, name) == -1)
        return -EIO;
    return 0;
}


static int myfs_rename(const char *from, const char *to) {
    if (strcmp(from, to) == 0)
        return 0;
    int old_parent;
    int new_parent;
    char old_name[MAX_FILENAME];
    char new_name[MAX_FILENAME];
    int result = myfs_get_parent(
        from, &old_parent, old_name
    );
    if (result != 0)
        return result;
    result = myfs_get_parent(
        to, &new_parent, new_name
    );
    if (result != 0)
        return result;

    Inode parent;

    if (fs_read_inode(new_parent, &parent) == -1)
        return -EIO;
    if (!parent.is_used || parent.type != FS_INODE_DIR)
        return -ENOTDIR;
    if (fs_lookup(old_parent, old_name) == -1)
        return -ENOENT;
    // This version does not replace existing destinations.
    if (fs_lookup(new_parent, new_name) != -1)
        return -EEXIST;
    if (fs_rename_entry(old_parent, old_name, new_parent, new_name) == -1)
        return -EIO;
    return 0;
}
static int myfs_statfs(const char *path, struct statvfs *st) {
    (void)path;
    memset(st, 0, sizeof(struct statvfs));
    unsigned char bitmap[BLOCK_SIZE];
    if (disk_read_block(BITMAP_START, bitmap) == -1)
        return -EIO;
    unsigned long free_blocks = 0;
    for (int i = DATA_START; i < TOTAL_BLOCKS; i++) {
        int byte_index = i / 8;
        int bit_index = i % 8;
        if ((bitmap[byte_index] & (1u << bit_index)) == 0)
            free_blocks++;
    }
    unsigned long free_inodes = 0;
    for (int i = 0; i < MAX_INODES; i++) {
        Inode inode;
        if (fs_read_inode(i, &inode) == -1)
            return -EIO;
        if (!inode.is_used)
            free_inodes++;
    }

    st->f_bsize = BLOCK_SIZE;
    st->f_frsize = BLOCK_SIZE;

    // Only data-region blocks are available for file data.
    st->f_blocks = TOTAL_BLOCKS - DATA_START;
    st->f_bfree = free_blocks;
    st->f_bavail = free_blocks;

    st->f_files = MAX_INODES;
    st->f_ffree = free_inodes;
    st->f_favail = free_inodes;

    st->f_namemax = MAX_FILENAME - 1;

    return 0;
}
static struct fuse_operations myfs_operations = {
    .getattr = myfs_getattr,
    .readdir = myfs_readdir,
    .read = myfs_read,
    .write = myfs_write,
    .create = myfs_create,
    .truncate = myfs_truncate,
    .mkdir    = myfs_mkdir,
    .rmdir    = myfs_rmdir,
    .unlink = myfs_unlink,
    .rename   = myfs_rename,
    .statfs   = myfs_statfs,
};

int main(int argc, char *argv[]) {
    // Open the existing virtual disk
    if (disk_open("disk.img") == -1) {
        fprintf(stderr, "Could not open disk.img\n");
        return 1;
    }
    // Verify that the disk contains a formatted filesystem
    Superblock sb;
    if (fs_load_superblock(&sb) == -1) {
        fprintf(stderr, "Invalid filesystem. Format it first.\n");
        disk_close();
        return 1;
    }
    // Verify that the root inode exists
    Inode root;
    if (fs_read_inode(FS_ROOT_INODE, &root) == -1 ||
        !root.is_used ||
        root.type != FS_INODE_DIR) {

        fprintf(stderr, "Root directory is invalid.\n");
        disk_close();
        return 1;
    }
    printf("Filesystem loaded successfully!\n");

    // Start FUSE
    int result = fuse_main(
        argc,
        argv,
        &myfs_operations,
        NULL
    );

    // Close disk when FUSE exits
    disk_close();
    return result;
}
