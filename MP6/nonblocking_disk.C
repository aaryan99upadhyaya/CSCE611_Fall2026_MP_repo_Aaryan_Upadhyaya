/*
     File        : nonblocking_disk.c

     Author      : 
     Modified    : 

     Description : 

*/

/*--------------------------------------------------------------------------*/
/* DEFINES */
/*--------------------------------------------------------------------------*/

    /* -- (none) -- */

/*--------------------------------------------------------------------------*/
/* INCLUDES */
/*--------------------------------------------------------------------------*/

#include "assert.H"
#include "utils.H"
#include "console.H"
#include "thread.H"
#include "scheduler.H"
#include "system.H"
#include "nonblocking_disk.H"

/*--------------------------------------------------------------------------*/
/* CONSTRUCTOR */
/*--------------------------------------------------------------------------*/

NonBlockingDisk::NonBlockingDisk(unsigned int _size) 
  : size(_size) {
    busy_queue_head = nullptr;
    busy_queue_tail = nullptr;
}

/*--------------------------------------------------------------------------*/
/* DISK CONFIGURATION */
/*--------------------------------------------------------------------------*/

unsigned int NonBlockingDisk::NaiveSize() {
	return size;
}

void NonBlockingDisk::enqueue_busy_thread(int thread_id) {

   Thread * curr_th = Thread::CurrentThread();
   curr_th->SetState(ThreadState::BLOCKED);

   BusyThreadQueueNode* newNode = new BusyThreadQueueNode();
   newNode->thread_id = thread_id;
   newNode->next = nullptr;
   if (busy_queue_head == nullptr) {
       busy_queue_head = newNode;
       busy_queue_tail = newNode;
   } else {
       busy_queue_tail->next = newNode;
       busy_queue_tail = newNode;
   }

}

int NonBlockingDisk::dequeue_busy_thread() {

   if (busy_queue_head == nullptr) {
       return -1;  // No busy threads to dequeue
   }

   BusyThreadQueueNode* temp = busy_queue_head;
   busy_queue_head = busy_queue_head->next;

   int thread_id = temp->thread_id;
   delete temp;

   if (busy_queue_head == nullptr) {
       busy_queue_tail = nullptr;
   }

   Thread *curr_th = Thread::CurrentThread();
   curr_th->SetState(ThreadState::RUNNING);

   return thread_id;

}

/*--------------------------------------------------------------------------*/
/* READ/WRITE FUNCTIONS */
/*--------------------------------------------------------------------------*/

void NonBlockingDisk::read(unsigned long _block_no, unsigned char* _buf) {
	/* Reads 512 Bytes in the given block of the given disk drive and copies them
	   to the given buffer. No error check! */

  // enqueuing the thread to ensure no other threads access the disk
  enqueue_busy_thread(Thread::CurrentThread()->ThreadId());
	Console::puts("Thread "); Console::puti(Thread::CurrentThread()->ThreadId()); Console::puts(" sending a read command for block "); Console::puti(_block_no); Console::puts("\n");

	ide_ata_issue_command(DISK_OPERATION::READ, _block_no);

  Console::puts("Thread "); Console::puti(Thread::CurrentThread()->ThreadId()); Console::puts(" successfully sent a read command for block "); Console::puti(_block_no); Console::puts("\n");

	assert(ide_polling(true) == 0); // Polling
	unsigned short tmpw;
	for (int i = 0; i < 256; i++) {
		tmpw = Machine::inportw(0x1F0);
		_buf[i * 2] = (unsigned char)tmpw;
		_buf[i * 2 + 1] = (unsigned char)(tmpw >> 8);
	}

  Console::puts("Thread "); Console::puti(Thread::CurrentThread()->ThreadId()); Console::puts(" done reading from disk's block "); Console::puti(_block_no); Console::puts("\n");
  // dequeueing the thread to allow other threads to access the disk
  dequeue_busy_thread();

}

void NonBlockingDisk::write(unsigned long _block_no, unsigned char* _buf) {
	/* Writes 512 Bytes from the buffer to the given block on the given disk drive. */

  // enqueuing the thread to ensure no other threads access the disk
  enqueue_busy_thread(Thread::CurrentThread()->ThreadId());
	Console::puts("Thread "); Console::puti(Thread::CurrentThread()->ThreadId()); Console::puts(" sending a write command for block "); Console::puti(_block_no); Console::puts("\n");
	ide_ata_issue_command(DISK_OPERATION::WRITE, _block_no);
	Console::puts("Thread "); Console::puti(Thread::CurrentThread()->ThreadId()); Console::puts(" successfully sent a write command for block "); Console::puti(_block_no); Console::puts("\n");

	assert(ide_polling(false) == 0); // Polling.

	Console::puts("Thread "); Console::puti(Thread::CurrentThread()->ThreadId()); Console::puts(" writing to disk's block "); Console::puti(_block_no); Console::puts("\n");
	unsigned short tmpw;
	for (int i = 0; i < 256; i++) {
		tmpw = _buf[2 * i] | (_buf[2 * i + 1] << 8);
		Machine::outportw(0x1F0, tmpw);
	}

	ide_write_register(ATA_REG_COMMAND, ATA_CMD_CACHE_FLUSH);

	assert(ide_polling(false) == 0); // Polling.
	Console::puts("Thread "); Console::puti(Thread::CurrentThread()->ThreadId()); Console::puts(" done writing to disk's block "); Console::puti(_block_no); Console::puts("\n");
  // dequeueing the thread to allow other threads to access the disk
  dequeue_busy_thread();
}
/*--------------------------------------------------------------------------*/
/* CODE TO DELAY READ/WRITES UNTIL DISK IS READY */
/*--------------------------------------------------------------------------*/

bool NonBlockingDisk::is_busy()
{
	return (get_status() & ATA_STATUS_BSY);
}

void NonBlockingDisk::wait_while_busy() {

  Thread * curr_th = Thread::CurrentThread();

  // check if current thread has reached the head of the queue and busy status is 0:
  // false : just yield the CPU and dispatch to the next thread in the Scheduler
  // true : allow the thread to proceed

  while(is_busy() || curr_th->ThreadId() != busy_queue_head->thread_id) { // just switch threads, don't move ahead
    Console::puts("Disk is busy or thread is not at head of disk access queue. Currently in Thread "); Console::puti(curr_th->ThreadId());
    Console::puts("\nSwitching threads...\n");
    System::SCHEDULER->resume(curr_th);
    System::SCHEDULER->yield();
  }

  // if we reach here, it means the disk is not busy and the current
  // thread is at the head of the queue
  // we can allow it to proceed with the disk operation
  curr_th->SetState(ThreadState::RUNNING);
}

/*--------------------------------------------------------------------------*/
/* PRIVATE OPERATIONS (BETTER NOT TOUCH THESE!) */
/*--------------------------------------------------------------------------*/

unsigned char NonBlockingDisk::ide_read_register(unsigned char reg)
{
	unsigned char result;
	if (reg < 0x08)
		result = Machine::inportb(0x1F0 + reg - 0x00);
	else if (reg < 0x0C)
		result = Machine::inportb(0x1F0 + reg - 0x06);
	else if (reg < 0x0E)
		result = Machine::inportb(0x3F6 + reg - 0x0A);
	else if (reg < 0x16)
		result = Machine::inportb(0x00 + reg - 0x0E);
	//Console::puts("<R>"); Console::puti(result);
	return result;
}

void NonBlockingDisk::ide_write_register(unsigned char reg, unsigned char data)
{
	if (reg < 0x08)
		Machine::outportb(0x1F0 + reg - 0x00, data);
	else if (reg < 0x0C)
		Machine::outportb(0x1F0 + reg - 0x06, data);
	else if (reg < 0x0E)
		Machine::outportb(0x3F6 + reg - 0x0A, data);
	else if (reg < 0x16)
		Machine::outportb(0x00 + reg - 0x0E, data);
	//Console::puts("<W>");
}

unsigned char NonBlockingDisk::get_status()
{
	unsigned char status = Machine::inportb(0x1F7);
	//Console::puts(".");
	//Console::puti(status);
	return status;
}

unsigned char NonBlockingDisk::ide_polling(bool advanced_check)
{
	// (I) Delay 400 nanosecond for BSY to be set:
	// -------------------------------------------------
	for (int i = 0; i < 4; i++)
		ide_read_register(ATA_REG_ALTSTATUS); // Reading the Alternate Status port wastes 100ns; loop four times.

	// (II) Wait for BSY to be cleared:
	// -------------------------------------------------
	wait_while_busy();
	// Wait for BSY to be zero.

	if (advanced_check) {
		unsigned char state = get_status(); // Read Status Register.

		// (III) Check For Errors:
		// -------------------------------------------------
		if (state & ATA_STATUS_ERR) {
			Console::puts("DISK ERROR code 2 : Error? \n");
			return 2; // Error.
		}

		// (IV) Check If Device fault:
		// -------------------------------------------------
		if (state & ATA_STATUS_DF) {
			Console::puts("DISK ERROR code 1 : Device fault \n");
			return 1; // Device Fault.
		}

		// (V) Check DRQ:
		// -------------------------------------------------
		// BSY = 0; DF = 0; ERR = 0 so we should check for DRQ now.
		if ((state & ATA_STATUS_DRQ) == 0) {
			Console::puts("DISK ERROR code 3 : DRQ not set \n");
			return 3; // DRQ should be set
		}
	}
	return 0; // No Error.
}

void NonBlockingDisk::ide_ata_issue_command(DISK_OPERATION _operation, unsigned int _block_no)
{
	// Wait if the drive is busy;

	wait_while_busy();
	// Wait for BSY to be zero.

	Machine::outportb(0x1F2, 0x01); /* send sector count to port 0X1F2 */
	Machine::outportb(0x1F3, (unsigned char)_block_no);
	Machine::outportb(0x1F4, (unsigned char)(_block_no >> 8));
	Machine::outportb(0x1F5, (unsigned char)(_block_no >> 16));
	Machine::outportb(0x1F6, ((unsigned char)(_block_no >> 24) & 0x0F) | 0xE0 | (0 << 4));

	// Select the command and send it;

	Machine::outportb(0x1F7, (_operation == DISK_OPERATION::READ) ? 0x20 : 0x30); 
	// READ with retry (0x20) or WRITE with retry (0x30)
}
