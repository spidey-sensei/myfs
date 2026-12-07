#include "fs.h"
#include <stdio.h>
#include <string.h>

int fs_format(void) {
    Superblock sb = {
        .magic = FS_MAGIC,
        .block_size = BLOCK_SIZE,
        .total_blocks = TOTAL_BLOCKS,
        .bitmap_start = BITMAP_START,
        .bitmap_blocks = BITMAP_BLOCKS,
        .inode_start = INODE_START,
        .inode_blocks = INODE_BLOCKS,
        .data_start = DATA_START
    };
    unsigned char bitmap[BLOCK_SIZE] = {0};
    for (int i = 0; i < DATA_START; i++) {
        bitmap[i / 8] |= (1u << (i % 8));
    }
    if (disk_write_block(BITMAP_START, bitmap) != 0) {
        return -1;
    }
    unsigned char empty_block[BLOCK_SIZE] = {0};
    for (int i = 0; i < INODE_BLOCKS; i++) {
        if (disk_write_block(INODE_START + i, empty_block) != 0) {
            return -1;
        }
    }
    unsigned char superblock_block[BLOCK_SIZE] = {0};
    memcpy(superblock_block, &sb, sizeof(Superblock));
    if (disk_write_block(0, superblock_block) != 0) {
        return -1;
    }
    printf("Filesystem formatted successfully!\n");
    return 0;
}

int fs_load_superblock(Superblock *sb) {
    if (sb == NULL) {
        return -1;
    }
    unsigned char buffer[BLOCK_SIZE];
    if (disk_read_block(0, buffer) != 0) {
        return -1;
    }
    memcpy(sb, buffer, sizeof(Superblock));
    if (sb->magic != FS_MAGIC) {
        fprintf(stderr, "Invalid filesystem magic number\n");
        return -1;
    }
    if (sb->block_size != BLOCK_SIZE ||
        sb->total_blocks != TOTAL_BLOCKS ||
        sb->bitmap_start != BITMAP_START ||
        sb->bitmap_blocks != BITMAP_BLOCKS ||
        sb->inode_start != INODE_START ||
        sb->inode_blocks != INODE_BLOCKS ||
        sb->data_start != DATA_START) {
        fprintf(stderr, "Invalid filesystem layout\n");
        return -1;
    }
    return 0;
}

int fs_allocate_block(void) {
    unsigned char bitmap[BLOCK_SIZE];
    if (disk_read_block(BITMAP_START, bitmap) != 0) {
        return -1;
    }
    for (int i = DATA_START; i < TOTAL_BLOCKS; i++) {
        int byte_index = i / 8;
        int bit_index = i % 8;
        if ((bitmap[byte_index] & (1u << bit_index)) == 0) {
            bitmap[byte_index] |= (1u << bit_index);
            if (disk_write_block(BITMAP_START, bitmap) != 0) {
                return -1;
            }
            return i;
        }
    }
    fprintf(stderr, "No free blocks available!\n");
    return -1;
}

int fs_free_block(int block_number) {
    if (block_number < DATA_START ||
        block_number >= TOTAL_BLOCKS) {
        fprintf(stderr, "Invalid block number to free!\n");
        return -1;
    }
    unsigned char bitmap[BLOCK_SIZE];
    if (disk_read_block(BITMAP_START, bitmap) != 0) {
        return -1;
    }
    int byte_index = block_number / 8;
    int bit_index = block_number % 8;
    if ((bitmap[byte_index] & (1u << bit_index)) == 0) {
        fprintf(stderr, "Block is already free!\n");
        return -1;
    }
    bitmap[byte_index] &= ~(1u << bit_index);
    if (disk_write_block(BITMAP_START, bitmap) != 0) {
        return -1;
    }
    return 0;
}

int fs_read_inode(int inode_number, Inode *inode) {
    if (inode == NULL ||
        inode_number < 0 ||
        inode_number >= MAX_INODES) {
        return -1;
    }
    int byte_offset = inode_number * INODE_SIZE;
    int block_number = INODE_START + (byte_offset / BLOCK_SIZE);
    int offset_in_block = byte_offset % BLOCK_SIZE;
    unsigned char buffer[BLOCK_SIZE];
    if (disk_read_block(block_number, buffer) != 0) {
        return -1;
    }
    memcpy(inode, buffer + offset_in_block, sizeof(Inode));
    return 0;
}

int fs_write_inode(int inode_number, const Inode *inode) {
    if (inode == NULL || inode_number < 0 || inode_number >= MAX_INODES || inode->inode_number != (uint32_t)inode_number) {
        return -1;
    }
    int byte_offset = inode_number * INODE_SIZE;
    int block_number = INODE_START + (byte_offset / BLOCK_SIZE);
    int offset_in_block = byte_offset % BLOCK_SIZE;
    unsigned char buffer[BLOCK_SIZE];
    if (disk_read_block(block_number, buffer) != 0) {
        return -1;
    }
    memcpy(buffer + offset_in_block, inode, sizeof(Inode));
    if (disk_write_block(block_number, buffer) != 0) {
        return -1;
    }
    return 0;
}

int fs_allocate_inode(uint32_t type) {
    if (type != FS_INODE_FILE && type != FS_INODE_DIR) {
        return -1;
    }
    for (int i = 0; i < MAX_INODES; i++) {
        Inode inode;
        if (fs_read_inode(i, &inode) != 0) {
            return -1;
        }
        if (inode.is_used == 0) {
            memset(&inode, 0, sizeof(Inode));
            inode.inode_number = i;
            inode.is_used = 1;
            inode.type = type;
            if (fs_write_inode(i, &inode) != 0) {
                return -1;
            }
            return i;
        }
    }
    fprintf(stderr, "No free inodes available!\n");
    return -1;
}

int fs_init_root(void) {
    int root = fs_allocate_inode(FS_INODE_DIR);
    if (root != FS_ROOT_INODE) {
        return -1;
    }
    int block = fs_allocate_block();
    if (block == -1) {
        return -1;
    }
    Inode inode;
    if (fs_read_inode(root, &inode) == -1) {
        return -1;
    }
    inode.size = 2 * sizeof(DirEntry);
    inode.direct_blocks[0] = block;
    if (fs_write_inode(root, &inode) == -1) {
        return -1;
    }
    DirEntry entries[BLOCK_SIZE / sizeof(DirEntry)] = {0};
    entries[0].inode_number = root;
    strcpy(entries[0].name, ".");
    entries[0].is_used = 1;
    entries[1].inode_number = root;
    strcpy(entries[1].name, "..");
    entries[1].is_used = 1;
    if (disk_write_block(block, entries) == -1) {
        return -1;
    }
    return 0;
}

int fs_add_dir_entry(
    int parent_inode,
    const char *name,
    uint32_t child_inode
) {
    if (name == NULL || name[0] == '\0' ||
        strlen(name) >= MAX_FILENAME) {
        return -1;
    }
    Inode parent;
    if (fs_read_inode(parent_inode, &parent) == -1)
        return -1;
    if (!parent.is_used || parent.type != FS_INODE_DIR)
        return -1;
    Inode child;
    if (fs_read_inode(child_inode, &child) == -1)
        return -1;
    if (!child.is_used)
        return -1;
    int block = parent.direct_blocks[0];
    if (block == 0)
        return -1;
    DirEntry entries[BLOCK_SIZE / sizeof(DirEntry)];
    if (disk_read_block(block, entries) == -1)
        return -1;
    int count = BLOCK_SIZE / sizeof(DirEntry);
    for (int i = 0; i < count; i++) {
        if (entries[i].is_used &&
            strcmp(entries[i].name, name) == 0) {
            return -1;
        }
        if (!entries[i].is_used) {
            entries[i].inode_number = child_inode;
            strcpy(entries[i].name, name);
            entries[i].is_used = 1;
            if (disk_write_block(block, entries) == -1)
                return -1;
            parent.size += sizeof(DirEntry);
            if (fs_write_inode(parent_inode, &parent) == -1)
                return -1;
            return 0;
        }
    }
    return -1;
}

int fs_lookup(int parent_inode, const char *name) {
    if (name == NULL)
        return -1;
    Inode parent;
    if (fs_read_inode(parent_inode, &parent) == -1)
        return -1;
    if (!parent.is_used || parent.type != FS_INODE_DIR)
        return -1;
    int block = parent.direct_blocks[0];
    if (block == 0)
        return -1;
    DirEntry entries[BLOCK_SIZE / sizeof(DirEntry)];
    if (disk_read_block(block, entries) == -1)
        return -1;
    int count = BLOCK_SIZE / sizeof(DirEntry);
    for (int i = 0; i < count; i++) {
        if (entries[i].is_used &&
            strcmp(entries[i].name, name) == 0) {
            return entries[i].inode_number;
        }
    }
    return -1;
}

ssize_t fs_write_file(
    int inode_number,
    const void *buffer,
    size_t size,
    uint32_t offset
) {
    if (buffer == NULL && size > 0)
        return -1;
    Inode inode;
    if (fs_read_inode(inode_number, &inode) == -1)
        return -1;
    if (!inode.is_used || inode.type != FS_INODE_FILE)
        return -1;
    if (offset > MAX_FILE_SIZE ||
        size > MAX_FILE_SIZE - offset)
        return -1;
    if (offset > inode.size)
        return -1;
    size_t written = 0;
    while (written < size) {
        uint32_t current_offset = offset + written;
        int block_index = current_offset / BLOCK_SIZE;
        int block_offset = current_offset % BLOCK_SIZE;
        size_t remaining = size - written;
        size_t available = BLOCK_SIZE - block_offset;
        size_t chunk = remaining < available
                     ? remaining : available;
        if (inode.direct_blocks[block_index] == 0) {
            int new_block = fs_allocate_block();
            if (new_block == -1)
                return written > 0 ? (ssize_t)written : -1;
            inode.direct_blocks[block_index] = new_block;
            if (fs_write_inode(inode_number, &inode) == -1)
                return written > 0 ? (ssize_t)written : -1;
        }
        int disk_block = inode.direct_blocks[block_index];
        char block_buffer[BLOCK_SIZE] = {0};
        if (disk_read_block(disk_block, block_buffer) == -1)
            return written > 0 ? (ssize_t)written : -1;
        memcpy(
            block_buffer + block_offset,
            (const char *)buffer + written,
            chunk
        );
        if (disk_write_block(disk_block, block_buffer) == -1)
            return written > 0 ? (ssize_t)written : -1;
        written += chunk;
    }
    if (offset + written > inode.size) {
        inode.size = offset + written;
        if (fs_write_inode(inode_number, &inode) == -1)
            return written > 0 ? (ssize_t)written : -1;
    }
    return (ssize_t)written;
}

int fs_truncate_file(int inode_number, uint32_t new_size) {
    Inode inode;
    if (fs_read_inode(inode_number, &inode) == -1)
        return -1;
    if (!inode.is_used || inode.type != FS_INODE_FILE)
        return -1;
    if (new_size > MAX_FILE_SIZE)
        return -1;
    if (new_size > inode.size) {
        char zero_buffer[BLOCK_SIZE] = {0};
        uint32_t remaining = new_size - inode.size;
        uint32_t offset = inode.size;
        while (remaining > 0) {
            size_t chunk = remaining < BLOCK_SIZE
                         ? remaining : BLOCK_SIZE;
            ssize_t written = fs_write_file(
                inode_number,
                zero_buffer,
                chunk,
                offset
            );
            if (written != (ssize_t)chunk)
                return -1;
            offset += chunk;
            remaining -= chunk;
        }
        return 0;
    }
    int blocks_needed =
        (new_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    if (new_size > 0 && new_size % BLOCK_SIZE != 0) {
        int block_index = new_size / BLOCK_SIZE;
        int disk_block = inode.direct_blocks[block_index];
        if (disk_block != 0) {
            char block_buffer[BLOCK_SIZE];
            if (disk_read_block(disk_block, block_buffer) == -1)
                return -1;
            memset(
                block_buffer + (new_size % BLOCK_SIZE),
                0,
                BLOCK_SIZE - (new_size % BLOCK_SIZE)
            );
            if (disk_write_block(disk_block, block_buffer) == -1)
                return -1;
        }
    }
    int blocks_to_free[DIRECT_BLOCKS];
    int free_count = 0;
    for (int i = blocks_needed; i < DIRECT_BLOCKS; i++) {
        if (inode.direct_blocks[i] != 0) {
            blocks_to_free[free_count++] = inode.direct_blocks[i];
            inode.direct_blocks[i] = 0;
        }
    }
    inode.size = new_size;
    if (fs_write_inode(inode_number, &inode) == -1)
        return -1;
    for (int i = 0; i < free_count; i++) {
        if (fs_free_block(blocks_to_free[i]) == -1)
            return -1;
    }
    return 0;
}

ssize_t fs_read_file(int inode_number,void *buffer,size_t size,uint32_t offset) {
    if (buffer == NULL && size > 0)
        return -1;
    Inode inode;
    if (fs_read_inode(inode_number, &inode) == -1)
        return -1;
    if (!inode.is_used || inode.type != FS_INODE_FILE)
        return -1;
    if (offset >= inode.size || size == 0)
        return 0;
    if (size > inode.size - offset)
        size = inode.size - offset;
    size_t bytes_read = 0;
    while (bytes_read < size) {
        uint32_t current_offset = offset + bytes_read;
        int block_index = current_offset / BLOCK_SIZE;
        int block_offset = current_offset % BLOCK_SIZE;
        size_t remaining = size - bytes_read;
        size_t available = BLOCK_SIZE - block_offset;
        size_t chunk = remaining < available ? remaining : available;
        int disk_block = inode.direct_blocks[block_index];
        if (disk_block == 0)
            return -1;
        char block_buffer[BLOCK_SIZE];
        if (disk_read_block(disk_block, block_buffer) == -1)
            return -1;
        memcpy((char *)buffer + bytes_read,block_buffer + block_offset,chunk);
        bytes_read += chunk;
    }
    return (ssize_t)bytes_read;
}

static int fs_update_dotdot(int dir_inode, int new_parent) {
    Inode dir;
    if (fs_read_inode(dir_inode, &dir) == -1)
        return -1;
    if (!dir.is_used || dir.type != FS_INODE_DIR ||
        dir.direct_blocks[0] == 0)
        return -1;
    DirEntry entries[BLOCK_SIZE / sizeof(DirEntry)];
    if (disk_read_block(dir.direct_blocks[0], entries) == -1)
        return -1;
    for (int i = 0; i < BLOCK_SIZE / sizeof(DirEntry); i++) {
        if (entries[i].is_used &&
            strcmp(entries[i].name, "..") == 0) {
            entries[i].inode_number = new_parent;
            return disk_write_block(dir.direct_blocks[0], entries);
        }
    }
    return -1;
}

int fs_rename_entry(int old_parent,
                    const char *old_name,
                    int new_parent,
                    const char *new_name) {
    if (old_name == NULL || new_name == NULL ||
        old_name[0] == '\0' || new_name[0] == '\0')
        return -1;
    if (strlen(old_name) >= MAX_FILENAME ||
        strlen(new_name) >= MAX_FILENAME)
        return -1;
    if (strcmp(old_name, ".") == 0 ||
        strcmp(old_name, "..") == 0 ||
        strcmp(new_name, ".") == 0 ||
        strcmp(new_name, "..") == 0)
        return -1;
    if (strchr(old_name, '/') || strchr(new_name, '/'))
        return -1;
    Inode old_dir;
    Inode new_dir;
    if (fs_read_inode(old_parent, &old_dir) == -1 ||
        fs_read_inode(new_parent, &new_dir) == -1)
        return -1;
    if (!old_dir.is_used || old_dir.type != FS_INODE_DIR ||
        !new_dir.is_used || new_dir.type != FS_INODE_DIR)
        return -1;
    int source_inode = fs_lookup(old_parent, old_name);
    if (source_inode == -1 || source_inode == FS_ROOT_INODE)
        return -1;
    if (old_parent == new_parent &&
        strcmp(old_name, new_name) == 0)
        return 0;
    if (fs_lookup(new_parent, new_name) != -1)
        return -1;
    Inode source;
    if (fs_read_inode(source_inode, &source) == -1)
        return -1;
    if (!source.is_used)
        return -1;
    if (source.type == FS_INODE_DIR) {
        if (fs_lookup(source_inode, "..") != old_parent)
            return -1;
        if (old_parent != new_parent) {
            int ancestor = new_parent;
            int reached_root = 0;
            for (int i = 0; i < MAX_INODES; i++) {
                if (ancestor == source_inode)
                    return -1;
                if (ancestor == FS_ROOT_INODE) {
                    reached_root = 1;
                    break;
                }
                ancestor = fs_lookup(ancestor, "..");
                if (ancestor == -1)
                    return -1;
            }
            if (!reached_root)
                return -1;
        }
    }
    if (old_parent == new_parent) {
        DirEntry entries[BLOCK_SIZE / sizeof(DirEntry)];
        if (disk_read_block(old_dir.direct_blocks[0], entries) == -1)
            return -1;
        for (int i = 0; i < BLOCK_SIZE / sizeof(DirEntry); i++) {
            if (entries[i].is_used &&
                strcmp(entries[i].name, old_name) == 0) {
                memset(entries[i].name, 0, MAX_FILENAME);
                strcpy(entries[i].name, new_name);
                return disk_write_block(
                    old_dir.direct_blocks[0],
                    entries
                );
            }
        }
        return -1;
    }
    if (fs_add_dir_entry(
            new_parent,
            new_name,
            (uint32_t)source_inode) == -1)
        return -1;
    if (source.type == FS_INODE_DIR) {
        if (fs_update_dotdot(source_inode, new_parent) == -1) {
            fs_remove_dir_entry(new_parent, new_name);
            return -1;
        }
    }
    if (fs_remove_dir_entry(old_parent, old_name) == -1) {
        if (source.type == FS_INODE_DIR)
            fs_update_dotdot(source_inode, old_parent);
        fs_remove_dir_entry(new_parent, new_name);
        return -1;
    }
    return 0;
}

int fs_free_inode(int inode_number) {
    Inode inode;
    if (fs_read_inode(inode_number, &inode) == -1)
        return -1;
    if (!inode.is_used)
        return -1;
    if (inode_number == FS_ROOT_INODE)
        return -1;
    for (int i = 0; i < DIRECT_BLOCKS; i++) {
        if (inode.direct_blocks[i] != 0) {
            if (fs_free_block(inode.direct_blocks[i]) == -1)
                return -1;
        }
    }
    memset(&inode, 0, sizeof(Inode));
    inode.inode_number = inode_number;
    return fs_write_inode(inode_number, &inode);
}

int fs_remove_dir_entry(int parent_inode, const char *name) {
    if (name == NULL || name[0] == '\0')
        return -1;
    if (strcmp(name, ".") == 0 ||
        strcmp(name, "..") == 0)
        return -1;
    Inode parent;
    if (fs_read_inode(parent_inode, &parent) == -1)
        return -1;
    if (!parent.is_used || parent.type != FS_INODE_DIR)
        return -1;
    int block = parent.direct_blocks[0];
    if (block == 0)
        return -1;
    DirEntry entries[BLOCK_SIZE / sizeof(DirEntry)];
    if (disk_read_block(block, entries) == -1)
        return -1;
    int count = BLOCK_SIZE / sizeof(DirEntry);
    for (int i = 0; i < count; i++) {
        if (entries[i].is_used &&
            strcmp(entries[i].name, name) == 0) {
            entries[i].is_used = 0;
            if (disk_write_block(block, entries) == -1)
                return -1;
            parent.size -= sizeof(DirEntry);
            return fs_write_inode(parent_inode, &parent);
        }
    }
    return -1;
}

int fs_delete_file(int parent_inode, const char *name) {
    int inode_number = fs_lookup(parent_inode, name);
    if (inode_number == -1)
        return -1;
    Inode inode;
    if (fs_read_inode(inode_number, &inode) == -1)
        return -1;
    if (inode.type != FS_INODE_FILE)
        return -1;
    if (fs_remove_dir_entry(parent_inode, name) == -1)
        return -1;
    if (fs_free_inode(inode_number) == -1)
        return -1;
    return 0;
}

int fs_resolve_path(const char *path) {
    if (path == NULL || path[0] != '/')
        return -1;
    if (strcmp(path, "/") == 0)
        return FS_ROOT_INODE;
    char path_copy[1024];
    if (strlen(path) >= sizeof(path_copy))
        return -1;
    strcpy(path_copy, path);
    int current_inode = FS_ROOT_INODE;
    char *saveptr;
    char *component = strtok_r(path_copy, "/", &saveptr);
    while (component != NULL) {
        Inode current;
        if (fs_read_inode(current_inode, &current) == -1)
            return -1;
        if (!current.is_used ||
            current.type != FS_INODE_DIR)
            return -1;
        int next_inode = fs_lookup(current_inode, component);
        if (next_inode == -1)
            return -1;
        current_inode = next_inode;
        component = strtok_r(NULL, "/", &saveptr);
    }
    return current_inode;
}

int fs_create_directory(int parent_inode, const char *name) {
    if (name == NULL || name[0] == '\0')
        return -1;
    if (strlen(name) >= MAX_FILENAME)
        return -1;
    if (strcmp(name, ".") == 0 ||
        strcmp(name, "..") == 0)
        return -1;
    Inode parent;
    if (fs_read_inode(parent_inode, &parent) == -1)
        return -1;
    if (!parent.is_used || parent.type != FS_INODE_DIR)
        return -1;
    if (fs_lookup(parent_inode, name) != -1)
        return -1;
    int new_inode_number = fs_allocate_inode(FS_INODE_DIR);
    if (new_inode_number == -1)
        return -1;
    int data_block = fs_allocate_block();
    if (data_block == -1) {
        fs_free_inode(new_inode_number);
        return -1;
    }
    Inode new_inode;
    if (fs_read_inode(new_inode_number, &new_inode) == -1) {
        fs_free_block(data_block);
        fs_free_inode(new_inode_number);
        return -1;
    }
    new_inode.size = 2 * sizeof(DirEntry);
    new_inode.direct_blocks[0] = data_block;
    if (fs_write_inode(new_inode_number, &new_inode) == -1) {
        fs_free_block(data_block);
        fs_free_inode(new_inode_number);
        return -1;
    }
    DirEntry entries[BLOCK_SIZE / sizeof(DirEntry)] = {0};
    entries[0].inode_number = new_inode_number;
    strcpy(entries[0].name, ".");
    entries[0].is_used = 1;
    entries[1].inode_number = parent_inode;
    strcpy(entries[1].name, "..");
    entries[1].is_used = 1;
    if (disk_write_block(data_block, entries) == -1) {
        fs_free_inode(new_inode_number);
        return -1;
    }
    if (fs_add_dir_entry(parent_inode, name, new_inode_number) == -1) {
        fs_free_inode(new_inode_number);
        return -1;
    }
    return new_inode_number;
}

int fs_delete_directory(int parent_inode, const char *name) {
    if (name == NULL || name[0] == '\0') {
        return -1;
    }
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        return -1;
    }
    int inode_number = fs_lookup(parent_inode, name);
    if (inode_number == -1 || inode_number == FS_ROOT_INODE) {
        return -1;
    }
    Inode parent;
    if (fs_read_inode(parent_inode, &parent) == -1) {
        return -1;
    }
    if (!parent.is_used || parent.type != FS_INODE_DIR) {
        return -1;
    }
    Inode dir;
    if (fs_read_inode(inode_number, &dir) == -1) {
        return -1;
    }
    if (!dir.is_used || dir.type != FS_INODE_DIR) {
        return -1;
    }
    if (dir.direct_blocks[0] == 0) {
        return -1;
    }
    DirEntry entries[BLOCK_SIZE / sizeof(DirEntry)];
    if (disk_read_block(dir.direct_blocks[0], entries) == -1) {
        return -1;
    }
    int found_dot = 0;
    int found_dotdot = 0;
    for (int i = 0; i < BLOCK_SIZE / sizeof(DirEntry); i++) {
        if (!entries[i].is_used) {
            continue;
        }
        if (strcmp(entries[i].name, ".") == 0 &&
            entries[i].inode_number == (uint32_t)inode_number) {
            found_dot = 1;
        }
        else if (strcmp(entries[i].name, "..") == 0 &&
                 entries[i].inode_number == (uint32_t)parent_inode) {
            found_dotdot = 1;
        }
        else {
            return -1;
        }
    }
    if (!found_dot || !found_dotdot) {
        return -1;
    }
    if (fs_remove_dir_entry(parent_inode, name) == -1) {
        return -1;
    }
    if (fs_free_inode(inode_number) == -1) {
        return -1;
    }
    return 0;
}

int fs_create_file(int parent_inode, const char *name) {
    if (name == NULL || name[0] == '\0') {
        return -1;
    }
    if (strlen(name) >= MAX_FILENAME) {
        return -1;
    }
    if (strchr(name, '/') != NULL) {
        return -1;
    }
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        return -1;
    }
    Inode parent;
    if (fs_read_inode(parent_inode, &parent) == -1) {
        return -1;
    }
    if (!parent.is_used || parent.type != FS_INODE_DIR) {
        return -1;
    }
    if (fs_lookup(parent_inode, name) != -1) {
        return -1;
    }
    int new_inode_number = fs_allocate_inode(FS_INODE_FILE);
    if (new_inode_number == -1) {
        return -1;
    }
    if (fs_add_dir_entry(parent_inode, name, new_inode_number) == -1) {
        fs_free_inode(new_inode_number);
        return -1;
    }
    return new_inode_number;
}

int fs_read_dir(int inode_number, DirEntry *entries, size_t max_entries) {
    if (entries == NULL || max_entries == 0) {
        return -1;
    }
    Inode dir;
    if (fs_read_inode(inode_number, &dir) == -1) {
        return -1;
    }
    if (!dir.is_used || dir.type != FS_INODE_DIR) {
        return -1;
    }
    if (dir.direct_blocks[0] == 0) {
        return -1;
    }
    DirEntry disk_entries[BLOCK_SIZE / sizeof(DirEntry)];
    if (disk_read_block(dir.direct_blocks[0], disk_entries) == -1) {
        return -1;
    }
    int count = 0;
    for (int i = 0; i < BLOCK_SIZE / sizeof(DirEntry); i++) {
        if (disk_entries[i].is_used) {
            if ((size_t)count >= max_entries) {
                break;
            }
            entries[count] = disk_entries[i];
            count++;
        }
    }
    return count;
}
