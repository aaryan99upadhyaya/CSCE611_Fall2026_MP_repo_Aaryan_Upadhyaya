/*
     File        : file.C

     Author      : Riccardo Bettati
     Modified    : 2021/11/28

     Description : Implementation of simple File class, with support for
                   sequential read/write operations.
*/

/*--------------------------------------------------------------------------*/
/* DEFINES */
/*--------------------------------------------------------------------------*/

/* -- (none) -- */

/*--------------------------------------------------------------------------*/
/* INCLUDES */
/*--------------------------------------------------------------------------*/

#include "assert.H"
#include "console.H"
#include "file.H"

/*--------------------------------------------------------------------------*/
/* CONSTRUCTOR/DESTRUCTOR */
/*--------------------------------------------------------------------------*/

File::File(FileSystem *_fs, int _id) {

    Console::puts("Opening file with id "); Console::puti(_id); Console::puts("\n");
    /* Make sure that you read the inode from disk into memory. */
    fs = _fs;
    inode = fs->LookupFile(_id);
    if (inode == nullptr) {
        Console::puts("FILE ERR : Failed to read file from disk, it does not exist\n");
    }

    current_position = 0; // set current position to start of the block cache array
    curr_block = 0; // set current block index in index list to 0, since we are at the start of the file

}

File::~File() {
    Console::puts("Closing file.\n");
    /* Make sure that you write any cached data to disk. */
    /* Also make sure that the inode in the inode list is updated. */

    if(inode != nullptr) {
        if (inode->n_file_blocks > 0) {
            fs->disk->write(inode->index_list[curr_block], block_cache); // update current data block on disk
            fs->disk->write(inode->index_block, (unsigned char *) inode->index_list); // update index block on disk
            Inode::write_inodes(); // assuming that n_file_blocks has been updated by the write function
        }
    } else {
        Console::puts("FILE CLOSE ERR : Failed to write file to disk, inode does not exist\n");
    }

}

/*--------------------------------------------------------------------------*/
/* FILE FUNCTIONS */
/*--------------------------------------------------------------------------*/

int File::Read(unsigned int _n, char *_buf) {
    Console::puts("Reading from file\n");
    char ch;
    int char_count=0;
    fs->disk->read(inode->index_list[curr_block], block_cache);
    Console::puts("Reading from disk block "); Console::puti(inode->index_list[curr_block]); Console::puts("\n");
    do {
        ch = block_cache[current_position++];
        if(ch != '\0') {
            *_buf++ = ch;
            char_count++;
        }
        if(current_position == SimpleDisk::BLOCK_SIZE && curr_block < inode->n_file_blocks - 1) { // check if we're not at the last block
            current_position = 0; // reset to the start of next block
            curr_block++; // move to the next block
            fs->disk->read(inode->index_list[curr_block], block_cache); // read next block from the disk
            Console::puts("Reading from disk block "); Console::puti(inode->index_list[curr_block]); Console::puts("\n");
        }
    } while (ch != '\0' && --_n > 0);
    return char_count;
}

int File::Write(unsigned int _n, char *_buf) { // my implementation appends to the existing content whenever a new
                                                     // file is opened and write is called
    Console::puts("Writing to file with ID "); Console::puti(inode->id); Console::puts("\n");

    // if we are writing to a freshly created file, index_block==0
    if(inode->index_block == 0) {
        // allocate an index block and 1 data block
        inode->index_block = fs->GetFreeBlock();
        Console::puts("Allocated index list block: "); Console::puti(inode->index_block); Console::puts(" for file with ID: "); Console::puti(inode->id); Console::puts("\n");
        inode->index_list = new unsigned int[SimpleDisk::BLOCK_SIZE/sizeof(unsigned int)];
        inode->index_list[curr_block] = fs->GetFreeBlock();
        Console::puts("Allocated data block: "); Console::puti(inode->index_list[curr_block]); Console::puts(" for file with ID: "); Console::puti(inode->id); Console::puts("\n");
        inode->n_file_blocks++;

        // write a EOF marker at the start of the data block for future reads/writes
        // fs->disk->write(inode->index_list[0], (unsigned char *) "\0");

        // update the index block for this inode on disk
        fs->disk->write(inode->index_block, (unsigned char *) inode->index_list);
        // update the inode list on disk
        Inode::write_inodes();
    } else {
        // If we are not writing to a freshly created file, we need to read the last written block and find the position of EOF
        fs->disk->read(inode->index_list[inode->n_file_blocks - 1], block_cache);
        current_position = 0;
        char ch;
        while (!EoF()) {
            current_position++;
        }
        // now current_position is at the EOF marker, from where we will start writing again
    }

    unsigned int count_char = 0;
    do {

        if(_n==0) {
            block_cache[current_position++] = '\0'; // should not be counted
        } else {
            block_cache[current_position++] = *_buf++;
            count_char++;
        }

        if(current_position == SimpleDisk::BLOCK_SIZE) {
            // write back current block first before allocating new block
            fs->disk->write(inode->index_list[curr_block], block_cache);
            current_position = 0; // reset to the start of next block
            curr_block++; // move to the next block
            if(curr_block == inode->n_file_blocks) { // check if we're extending or overwriting
                inode->n_file_blocks++;
                inode->index_list[curr_block] = fs->GetFreeBlock(); // allocate new block on disk
                if(inode->index_list[curr_block] == -1) {
                    Console::puts("FILE WRITE ERR : Failed to allocate new disk block, aborting.. \n");
                    return -1;
                }
                // update the index list on disk for this inode
                fs->disk->write(inode->index_block, (unsigned char *) inode->index_list);
            } else {
                // overwriting an existing block, no need to allocate a new block
                fs->disk->read(inode->index_list[curr_block], block_cache); // read next block from the disk
            }

        }

    } while (_n-- > 0);

    // check if there was an overwrite and the number of blocks should be reduced
    if(curr_block < inode->n_file_blocks-1) {
        // set the unused blocks free
        for(int i = curr_block+1; i < inode->n_file_blocks; i++) {
            fs->SetBlockFree(inode->index_list[i]);
        }
        inode->n_file_blocks = curr_block+1;
    }
    Inode::write_inodes();

    return count_char;
}

void File::Reset() {
    Console::puts("Resetting file with ID: "); Console::puti(inode->id); Console::puts("\n");
    current_position = 0;
    curr_block = 0;
    fs->disk->read(inode->index_list[curr_block], block_cache);
}

bool File::EoF() {
    //Console::puts("checking for EoF\n");
    return block_cache[current_position] == '\0' ? true : false;
}
