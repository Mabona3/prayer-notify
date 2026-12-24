#ifndef ARENA_H
#define ARENA_H

#include <stdint.h>

#define KB(n) ((uint64_t)(n) << 10)
#define MB(n) ((uint64_t)(n) << 20)
#define GB(n) ((uint64_t)(n) << 30)

#define ALIGN_UP_POW2(n, p) \
    (((uint64_t)(n) + ((uint64_t)(p) - 1)) & (~((uint64_t)(p) - 1)))

typedef struct Arena Arena;

typedef struct {
    Arena *arena;
    uintptr_t start_address;
    uint64_t size;
} ScratchArena;

/*
 * mmap the chunk and save it in an internal struct
 */
Arena *arena_create(uint32_t capacity);

/*
 * munmap the chunk and clean the internal struct
 */
void arena_destroy(Arena *arena);

/*
 * push into arena with default alignment
 */

void *arena_push_aligned(ScratchArena *scratch, uint64_t size);

/*
 * push into arena with user defined alignment
 */
void *arena_push(ScratchArena *scratch, uint64_t size, uint8_t align);

/*
 * Scratch Arena is used to create a stack like structure on the top on the
 * arena that could be popped at the end of the usage.
 */
void arena_scratch_push(Arena *arena, ScratchArena *scratch);

/*
 * Scratch Arena is used to create a stack like structure on the top on the
 * arena that could be popped at the end of the usage.
 */
void arena_scratch_pop(ScratchArena *scratch);

/*
 * set the scratch size to zero and the pos to the start of the arena pos.
 */
void arena_scratch_reset(ScratchArena *scratch);

#endif  // !ARENA_H
