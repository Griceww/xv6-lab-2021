// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"

void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};

char* kmemname[NCPU] = 
{
  "kmem0",
  "kmem1",
  "kmem2",
  "kmem3",
  "kmem4",
  "kmem5",
  "kmem6",
  "kmem7"
};

struct {
  struct spinlock lock[NCPU];
  struct run *freelist[NCPU];
} kmem;

int
getcpuid()
{
  push_off();
  int id = cpuid();
  pop_off();
  return id;
}

void
kinit()
{
  for (int i = 0; i < NCPU; ++i) {
    initlock(&kmem.lock[i], kmemname[i]);
  }
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE)
    kfree(p);
}

int pageidtocpuid(uint64 id)
{
  id %= (NCPU);
  return id < NCPU ? id : 0;
}

void kfreeforcpu(struct run *r, int id)
{
  acquire(&kmem.lock[id]);
  r->next = kmem.freelist[id];
  kmem.freelist[id] = r;
  release(&kmem.lock[id]);
}

// Free the page of physical memory pointed at by v,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  struct run *r;

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;
  
  kfreeforcpu(r, pageidtocpuid(((uint64)pa - PGROUNDUP((uint64)end))  / PGSIZE));

}

struct run* kallocforcpu(int id) {
  struct run *r;
  for (int i = 0; i < NCPU; ++i, id = (id + 1) & (NCPU - 1)) {
    acquire(&kmem.lock[id]);
    r = kmem.freelist[id];
    if(r)
      kmem.freelist[id] = r->next;
    release(&kmem.lock[id]);
    if (r) {
      return r;
    }
  }
  return r;
}
// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  r = kallocforcpu(getcpuid());

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}
