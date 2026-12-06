# Repo for CSCE611 Machine Problems - Aaryan Upadhyaya (UIN:633002888)

## MP2 - Frame Manager

Files changed :
- MP2/cont_frame_pool.C
- MP2/cont_frame_pool.H

Tests done:
- Basic - Kernel pool implementation
- Multiple pools implemented

## MP3 - Page Table Management

Files changed :
- MP3/page_table.C
- MP3/page_table.H
- MP3/cont_frame_pool.C
- MP3/cont_frame_pool.H

Tests done:
- Basic - Set up pools, set up page table, turn paging on, access 256K continuous memory entries in logical address space
- Test page directory updates : In the read-write test, set the address jumps in test loop to 4 MB and check if a new page directory entry is added everytime.

## MP4 - Virtual memory management

Files changed :
- MP4/page_table.H
- MP4/page_table.C
- MP4/vm_pool.H
- MP4/vm_pool.C
- MP4/console.H
- MP4/console.C - for debugging, the Console::putui function can print 32 characters now
- MP4/utils.H
- MP4/utils.C - support functions for console.C

Tests done:
- Recursive page table lookup
- Virtual memory pools implemented

## MP5 - Kernel-level thread scheduling

Files changed :
- scheduler.H
- scheduler.C
- threads.H
- threads.C
- eoq_timer.H
- eoq_timer.C
- makefile - added command-line options to enable different tests
- kernel.C - added macros to compile features selectively

Tests done:
- FIFO scheduling without pre-emption
- Pre-emption by a timer
- Cleaning terminating functions
- Round-robin scheduling through pre-emption

## MP6 - Primitive Disk Device Driver

Files changed :
- scheduler.H
- scheduler.C
- threads.H
- threads.C
- nonblocking disk.H
- nonblocking disk.C
- makefile - added command-line options to enable different tests.
- kernel.C - updated a thread function to do reads and writes.

Tests done:
- Non-blocking disk driver with 1 thread
- Multiple threads accesing the disk - no race conditions

## MP7 - Vanilla File System

Files changed :
- file.H
- file.C
- file system.H
- file system.H
- utils.H - enable printing of negative integers for debugging.
- utils.C
- kernel.C - added lare file tests and a macro to run them.

Tests done:
- Reading and Writing small files that fit in a disk block
- Large file test - span multiple disk blocks