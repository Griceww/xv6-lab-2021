// Buffer cache.
//
// The buffer cache is a linked list of buf structures holding
// cached copies of disk block contents.  Caching disk blocks
// in memory reduces the number of disk reads and also provides
// a synchronization point for disk blocks used by multiple processes.
//
// Interface:
// * To get a buffer for a particular disk block, call bread.
// * After changing buffer data, call bwrite to write it to disk.
// * When done with the buffer, call brelse.
// * Do not use the buffer after calling brelse.
// * Only one process at a time can use a buffer,
//     so do not keep them longer than necessary.


#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "riscv.h"
#include "defs.h"
#include "fs.h"
#include "buf.h"

#define NBCK 13

char* name[13] = 
{
  "bcache0",
  "bcache1",
  "bcache2",
  "bcache3",
  "bcache4",
  "bcache5",
  "bcache6",
  "bcache7",
  "bcache8",
  "bcache9",
  "bcache10",
  "bcache11",
  "bcache12"
};

struct {
  struct spinlock evict_lock;
  struct buf buf[NBUF];
  struct {
    struct spinlock lock;
    struct buf head;
  }buckets[NBCK];
} bcache;

void
binit(void)
{
  initlock(&bcache.evict_lock, "evict");
  int idx = 0;
  for (int i = 0; i < NBCK; ++i) {
    initlock(&bcache.buckets[i].lock, name[i]);
    struct buf* b = &bcache.buckets[i].head;
    b->next = b;
    b->prev = b;
    for (int j = 0; j < NBUF / NBCK + (i < NBUF % NBCK); ++j) {
      if (idx >= NBUF) {
        break;
      }
      printf("(%d,%d)\n", i, idx);
      bcache.buf[idx].bucketid = i;
      bcache.buf[idx].prev = b;
      bcache.buf[idx].next = b->next;
      b->next->prev = &bcache.buf[idx];
      b->next = &bcache.buf[idx];
      ++idx;
    }
  }
  for (int i = 0; i < NBUF; ++i) {
    initsleeplock(&bcache.buf[i].lock, "buffer");
  }
}

uint hashid(uint dev, uint blockno) {
  return (dev * 133 + blockno) % NBCK;
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
static struct buf*
bget(uint dev, uint blockno)
{
  
  uint id = hashid(dev, blockno);
  acquire(&bcache.buckets[id].lock);
  struct buf *b;

  // Is the block already cached?
  for (b = bcache.buckets[id].head.next; b != &bcache.buckets[id].head; b = b->next) {
    if (b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      b->timestap = ticks;
      release(&bcache.buckets[id].lock);
      acquiresleep(&b->lock);
      return b;
    }
  }
  
  release(&bcache.buckets[id].lock);

  acquire(&bcache.evict_lock);
  acquire(&bcache.buckets[id].lock);

  for (b = bcache.buckets[id].head.next; b != &bcache.buckets[id].head; b = b->next) {
    if (b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      b->timestap = ticks;
      release(&bcache.buckets[id].lock);
      release(&bcache.evict_lock);
      acquiresleep(&b->lock);
      return b;
    }
  }

  uint mintime = 0xffffffff;
  struct buf *a;
  a = 0;

  for (b = bcache.buckets[id].head.next; b != &bcache.buckets[id].head; b = b->next) {
    if (b->refcnt == 0 && (a == 0 || mintime > b->timestap)) {
      mintime = b->timestap;
      a = b;
    }
  }
  
  if (a != 0) {
    a->dev = dev;
    a->blockno = blockno;
    a->valid = 0;
    a->refcnt = 1;
    a->timestap = ticks;
    release(&bcache.buckets[id].lock);
    release(&bcache.evict_lock);
    acquiresleep(&a->lock);
    return a;
  }

  // release(&bcache.buckets[id].lock);
  // int ex_id = 0;

  for (int i = 0; i < NBCK; ++i) {
    if (i == id) {
      continue;
    }
    acquire(&bcache.buckets[i].lock);
    for (b = bcache.buckets[i].head.next; b != &bcache.buckets[i].head; b = b->next) {
      if (b->refcnt == 0 && (a == 0 || (mintime > b->timestap))) {
        a = b;
        mintime = b->timestap;
      }
    }
    if (a) {
      a->prev->next = a->next;
      a->next->prev = a->prev;
      a->next = bcache.buckets[id].head.next;
      a->prev = &bcache.buckets[id].head;
      bcache.buckets[id].head.next->prev = a;
      bcache.buckets[id].head.next = a;

      a->bucketid = id;
      a->dev = dev;
      a->blockno = blockno;
      a->valid = 0;
      a->refcnt = 1;
      a->timestap = ticks;
      release(&bcache.buckets[i].lock);
      release(&bcache.buckets[id].lock);
      release(&bcache.evict_lock);
      acquiresleep(&a->lock);
      return a;
    }
    release(&bcache.buckets[i].lock);
    // release(&bcache.buckets[id].lock);
  }
  panic("bget: no buffers");
}

// Return a locked buf with the contents of the indicated block.
struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if(!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

// Release a locked buffer.
void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");
  
  releasesleep(&b->lock);

  int id = b->bucketid;
  acquire(&bcache.buckets[id].lock);
  b->refcnt--;
  b->timestap = ticks;
  release(&bcache.buckets[id].lock);
}

void
bpin(struct buf *b) {
  int id = b->bucketid;
  acquire(&bcache.buckets[id].lock);
  b->refcnt++;
  release(&bcache.buckets[id].lock);
}

void
bunpin(struct buf *b) {
  int id = b->bucketid;
  acquire(&bcache.buckets[id].lock);
  b->refcnt--;
  release(&bcache.buckets[id].lock);
}