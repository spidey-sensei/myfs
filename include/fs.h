#ifndef FS_H
#define FS_H

#include <stdint.h>
#include <sys/types.h>
#include <stddef.h>

#define BLOCK_SIZE 4096
#define DISK_SIZE (16 * 1024 * 1024)
#define TOTAL_BLOCKS (DISK_SIZE / BLOCK_SIZE)

#define FS_MAGIC 0x1234ABCD

#define BITMAP_START 1
#define BITMAP_BLOCKS 1

#define INODE_START 2
#define INODE_BLOCKS 16

#define DATA_START (INODE_START + INODE_BLOCKS)
#define INODE_SIZE 64
#define MAX_INODES ((INODE_BLOCKS * BLOCK_SIZE) / INODE_SIZE)

#define FS_INODE_FILE 1
#define FS_INODE_DIR  2

#define DIRECT_BLOCKS 10

#define MAX_FILE_SIZE (DIRECT_BLOCKS * BLOCK_SIZE)
#define MAX_FILENAME 24
#define FS_ROOT_INODE 0

typedef struct {
    uint32_t inode_number;
    char name[MAX_FILENAME];
    uint32_t is_used;
} DirEntry;

typedef struct {
    uint32_t magic;
    uint32_t block_size;
    uint32_t total_blocks;

    uint32_t bitmap_start;
    uint32_t bitmap_blocks;

    uint32_t inode_start;
    uint32_t inode_blocks;

    uint32_t data_start;
} Superblock;

typedef struct {
    uint32_t inode_number;
    uint32_t size;
    uint32_t is_used;
    uint32_t type;

    uint32_t direct_blocks[DIRECT_BLOCKS];

    uint32_t reserved[2];
} Inode;

/* Disk operations */
int disk_open(const char *path);
void disk_close(void);

int disk_read_block(int block_number, void *buffer);
int disk_write_block(int block_number, const void *buffer);

/* Filesystem operations */
int fs_format(void);
int fs_load_superblock(Superblock *sb);

/* Block allocation operations */
int fs_allocate_block(void);
int fs_free_block(int block_number);

/* Inode operations */
int fs_read_inode(int inode_number, Inode *inode);
int fs_write_inode(int inode_number, const Inode *inode);
int fs_allocate_inode(uint32_t type);

int fs_init_root(void);
int fs_add_dir_entry(int parent_inode,const char *name,uint32_t child_inode);
int fs_lookup(int parent_inode,const char *name);
int fs_rename_entry(int old_parent,const char *old_name,int new_parent,const char *new_name);

ssize_t fs_write_file(int inode_number,const void *buffer,size_t size,uint32_t offset);
ssize_t fs_read_file(int inode_number,void *buffer,size_t size,uint32_t offset);
int fs_truncate_file(int inode_number, uint32_t new_size);

int fs_free_inode(int inode_number);
int fs_remove_dir_entry(int parent_inode, const char *name);
int fs_delete_file(int parent_inode, const char *name);

int fs_resolve_path(const char *path);
int fs_create_directory(int parent_inode, const char *name);
int fs_delete_directory(int parent_inode, const char *name);

int fs_create_file(int parent_inode, const char *name);
int fs_read_dir(int inode_number, DirEntry *entries, size_t max_entries);

#endif

