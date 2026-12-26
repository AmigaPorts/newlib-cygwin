/* aligned_alloc() on top of the amiga allocator in mallocr.cpp; replaces
   stdlib/aligned_alloc.c, which calls dlmalloc's _memalign_r().  */
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>

/* The end of a block's MemMap::Node, in front of the data.  An allocated
   block's LEAF is null, unless the data was moved up to an aligned address:
   then it's the address of the block's real node, for free().  */
struct node_end {
	void *leaf;
	size_t size;	/* from the start of the node to the end of the data */
};

#define NODE_SIZE (4 * sizeof(void *))

void * aligned_alloc (size_t align, size_t sz) {
	size_t total;
	char *p, *aligned;

	if (align == 0 || (align & (align - 1)) != 0) {
		errno = EINVAL;
		return NULL;
	}

	/* Any block's address is a multiple of 4.  */
	if (align <= 4) {
		return malloc(sz);
	}

	/* Room for a second node_end, and for up to ALIGN - 4 bytes from its
	   end to the next multiple of ALIGN.  */
	if (__builtin_add_overflow(sz, align + sizeof(struct node_end) - 4, &total)) {
		errno = ENOMEM;
		return NULL;
	}
	p = malloc(total);
	if (!p || ((uintptr_t)p & (align - 1)) == 0) {
		return p;
	}

	aligned = (char *)(((uintptr_t)p + sizeof(struct node_end) + align - 1) & -align);
	((struct node_end *)aligned)[-1] = (struct node_end) {
		.leaf = p - NODE_SIZE,
		.size = ((struct node_end *)p)[-1].size - (aligned - p),
	};
	return aligned;
}
