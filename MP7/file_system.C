/*
     File        : file_system.C

     Author      : Riccardo Bettati
     Modified    : 2021/11/28

     Description : Implementation of simple File System class.
                   Has support for numerical file identifiers.
 */

/*--------------------------------------------------------------------------*/
/* DEFINES */
/*--------------------------------------------------------------------------*/

/*--------------------------------------------------------------------------*/
/* INCLUDES */
/*--------------------------------------------------------------------------*/

#include "assert.H"
#include "console.H"
#include "file_system.H"


FileSystem* Inode::fs;
/*--------------------------------------------------------------------------*/
/* CLASS Inode */
/*--------------------------------------------------------------------------*/

Inode::Inode() {
    id = -1; // mark inode as free, not written to the disk yet
    n_file_blocks = 0; // no blocks allocated yet
    index_block = 0; // no index block allocated yet, since 0 is reserved for the inode list, it can be used as an 'invalid' identifier
    index_list = nullptr; // no index list in memory yet
}

int Inode::read_inodes() {

    Console::puts("Loading inode list from disk ..\n");
    if (fs == nullptr) {
        Console::puts("ERR : No file system associated with this inode yet!\n");
        return -1; // not mounted
    }

    // Read inode(s) from disk
    if (fs->disk == nullptr) {
        Console::puts("ERR : No disk associated with this file system yet!\n");
        return -1; // not mounted
    }
    fs->disk->read(INODE_LIST_BLOCK, (unsigned char *) fs->inodes);
    //if (status != 0) {
    //    Console::puts("ERR : Failed to read inode list block\n");
    //    return -1;
    //}
    return 0;

}

int Inode::write_inodes() {

    Console::puts("Writing updated inode list back ..\n");
    if (fs == nullptr) {
        Console::puts("ERR : No file system associated with this inode yet!\n");
        return -1; // not mounted
    }

    if (fs->disk == nullptr) {
        Console::puts("ERR : No disk associated with this file system yet!\n");
        return -1; // not mounted
    }

    fs->disk->write(INODE_LIST_BLOCK, (unsigned char *) fs->inodes);
    //if (status != 0) {
    //    Console::puts("ERR : Failed to write inode list block\n");
    //    return -1;
    //}
    return 0;

}

/*--------------------------------------------------------------------------*/
/* CLASS FileSystem */
/*--------------------------------------------------------------------------*/

/*--------------------------------------------------------------------------*/
/* CONSTRUCTOR */
/*--------------------------------------------------------------------------*/

FileSystem::FileSystem() {
    Console::puts("In file system constructor.\n");

    Console::puts("MAX_INODES/FILES = "); Console::puti(MAX_INODES); Console::puts("\n");

    // init Inode list buffer on memory, filesystem object pointer not set yet since it will be done after the mount
    inodes = new Inode[MAX_INODES];

    Inode::fs = this;

    // init free block buffer on memory, null for now since actual size will depend on filesystem size
    free_blocks = nullptr;

}

FileSystem::~FileSystem() {
    Console::puts("Unmounting file system\n");
    /* Make sure that the inode list and the free list are saved. */
    disk->write(FREE_LIST_BLOCK, free_blocks);
    Inode::write_inodes();
}


/*--------------------------------------------------------------------------*/
/* FILE SYSTEM FUNCTIONS */
/*--------------------------------------------------------------------------*/

int FileSystem::GetFreeInode() {

    for(unsigned int i = 0; i < MAX_INODES; i++) { // ensures that we do not exceed the maximum number of inodes
        if(inodes[i].id == -1) {
            return i;
        }
    }
    return -1; // No free inode found
}

unsigned int FileSystem::GetFreeBlock() { // takes care of updating the free block list on disk

    for(unsigned int i = 0; i < SimpleDisk::BLOCK_SIZE; i++) { // assuming that only 1 block is used for the free block bitmap
        if(((free_blocks[i/8]>>(i%8)) & 1) == 1) {
            // Found a free block
            free_blocks[i/8] &= ~(1 << (i%8)); // mark block as used
            //update free block list on disk
            disk->write(FREE_LIST_BLOCK, free_blocks);
            return i;
        }
    }
    return 0; // No free block found
}

bool FileSystem::SetBlockFree(unsigned int _block) { // takes care of updating the free block list on disk

    if (_block >= SimpleDisk::BLOCK_SIZE*8) {
        Console::puts("ERR : Invalid block number\n");
        return false; // Invalid block number, cannot be greater than what's allowed by the bitmap
    }

    free_blocks[_block/8] |= (1 << (_block%8)); // mark block as free
    // update free block list on disk
    disk->write(FREE_LIST_BLOCK, free_blocks);
    return true;
}

bool FileSystem::Mount(SimpleDisk * _disk) {

    Console::puts("Mounting file system from disk\n");

    /* Here you read the inode list and the free list into memory */
    if (_disk == nullptr) {
        Console::puts("ERR : No disk associated with this file system yet!\n");
        return false;
    }

    disk = _disk;

    Console::puts("Reading inode list from disk\n");
    Inode::read_inodes();

    Console::puts("DEBUG print of read inode list\n");
    for (unsigned int i = 0; i < MAX_INODES; i++) {
        Console::puts("Inode ");
        Console::puti(i);
        Console::puts(" | File ID = ");
        Console::puti(inodes[i].id);
        Console::puts(" | Inode block = ");
        Console::puti(inodes[i].index_block);
        Console::puts("\n");
    }

    Console::puts("Reading free list from disk\n");
    // Read the free list
    _disk->read(FREE_LIST_BLOCK, free_blocks);

    Console::puts("DEBUG print of read free block bitmap\n");
    //int MAX_BLOCKS = size / SimpleDisk::BLOCK_SIZE; // each block is represented by 1 bit, so we can store 8 blocks in 1 byte
    for (unsigned int i = 0; i < SimpleDisk::BLOCK_SIZE; i++) {
        Console::puti((unsigned int)free_blocks[i]);
        Console::puts(" ");
    }
    Console::puts("\n");

    return true;
}

bool FileSystem::Format(SimpleDisk * _disk, unsigned int _size) { // static!
    Console::puts("Formatting disk\n");
    /* Here you populate the disk with an initialized (probably empty) inode list
       and a free list. Make sure that blocks used for the inodes and for the free list
       are marked as used, otherwise they may get overwritten. */

    Inode fresh_inodes[MAX_INODES];
    for (unsigned int i = 0; i < MAX_INODES; i++) {
        fresh_inodes[i].id = -1; // mark all inodes as free, not written to the disk yet
        fresh_inodes[i].index_block = 0;
        fresh_inodes[i].n_file_blocks = 0;
        fresh_inodes[i].index_list = nullptr;
    }

    Console::puts("Writing fresh inode list to disk\n");
    Console::puts("DEBUG print of fresh inode list\n");
    for (unsigned int i = 0; i < MAX_INODES; i++) {
        Console::puti((short)fresh_inodes[i].id);
        Console::puts("\n");
    }
    _disk->write(INODE_LIST_BLOCK, (unsigned char *) fresh_inodes);

    int MAX_BLOCKS = _size / SimpleDisk::BLOCK_SIZE; // each block is represented by 1 bit, so we can store 8 blocks in 1 byte
    unsigned char * fresh_free_blocks = new unsigned char[SimpleDisk::BLOCK_SIZE];
    for (unsigned int i = 0; i < MAX_BLOCKS/8; i++) {
        fresh_free_blocks[i] = 0xFF; // mark all blocks as free
    }
    short remain = MAX_BLOCKS % 8;
    if (remain != 0) {
        fresh_free_blocks[MAX_BLOCKS/8] = ((unsigned char) 0xFF) >> (8 - remain); // mark the last bits as free, if any
    }
    // .. except the first two, that contain the inode list and the free block list
    fresh_free_blocks[0] = 0xFC; // mark blocks 0 and 1 as used in bitmap

    Console::puts("Writing fresh free block bitmap to disk\n");
    Console::puts("DEBUG print of fresh free block bitmap\n");
    for (unsigned int i = 0; i < MAX_BLOCKS/8; i++) {
        Console::puti((unsigned char) fresh_free_blocks[i]);
        Console::puts(" ");
    }
    Console::puts("\n");
    
    _disk->write(FREE_LIST_BLOCK, fresh_free_blocks);

    return true;
}

Inode * FileSystem::LookupFile(int _file_id) {
    Console::puts("looking up file with id = "); Console::puti(_file_id); Console::puts("\n");
    /* Here you go through the inode list to find the file. */
    for (unsigned int i = 0; i < MAX_INODES; i++) {
        if (inodes[i].id == _file_id) {
            Console::puts("Found file with id = "); Console::puti(_file_id); Console::puts("\n");
            return &inodes[i];
        }
    }
    Console::puts("LOOKUP INFO: File not found!\n");
    return nullptr;
}

bool FileSystem::CreateFile(int _file_id) {
    Console::puts("Creating file with id: "); Console::puti(_file_id); Console::puts("\n");
    /* Here you check if the file exists already. If so, throw an error.
       Then get yourself a free inode and initialize all the data needed for the
       new file. After this function there will be a new file on disk. */
    if (LookupFile(_file_id) != nullptr) {
        Console::puts("ERR : File with id = "); Console::puti(_file_id); Console::puts(" already exists\n");
        return false;
    }

    int free_inode = GetFreeInode();
    Console::puts("Found free inode at index: "); Console::puti(free_inode); Console::puts("\n");
    if (free_inode == -1) {
        Console::puts("ERR : No free inode available, ran out of inode list space.\n");
        return false;
    }

    // re-write the fields of inode
    inodes[free_inode].id = _file_id;
    
    // not allocating any blocks until we write anything to it, so n_file_blocks and index_block remain 0
    inodes[free_inode].n_file_blocks = 0;
    inodes[free_inode].index_block = 0;

    Inode::write_inodes(); // update the inode list on disk

    Console::puts("File created successfully with id = "); Console::puti(_file_id); Console::puts("\n");
    return true;
}

bool FileSystem::DeleteFile(int _file_id) {
    Console::puts("deleting file with id:"); Console::puti(_file_id); Console::puts("\n");
    /* First, check if the file exists. If not, throw an error. 
       Then free all blocks that belong to the file and delete/invalidate 
       (depending on your implementation of the inode list) the inode. */
    Inode* inode = LookupFile(_file_id);
    if (inode == nullptr) {
        Console::puts("ERR : File with id = "); Console::puti(_file_id); Console::puts(" does not exist\n");
        return false;
    }

    // starting with freeing the data blocks and updating the index list of the file
    for (unsigned int i = 0; i < inode->n_file_blocks; i++) {
        if (!SetBlockFree(inode->index_list[i])) {
            Console::puts("ERR : Failed to free block "); Console::puti(inode->index_list[i]); Console::puts("\n");
        }
    }

    if (!SetBlockFree(inode->index_block)) {
        Console::puts("ERR : Failed to free block "); Console::puti(inode->index_block); Console::puts("\n");
    }

    // Invalidate the inode
    inode->id = -1;
    inode->n_file_blocks = 0;
    inode->index_block = 0;
    delete[] inode->index_list;
    inode->index_list = nullptr;

    // now that the inode is updated, write the updated inode list back
    if (Inode::write_inodes() != 0) {
        Console::puts("ERR : Failed to write inode list back after deletion\n");
    }

    Console::puts("File deleted successfully with id = "); Console::puti(_file_id); Console::puts("\n");
    return true;
}
