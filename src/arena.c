#include "arena.h"

#include <assert.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>

#ifndef MAP_ANONYMOUS
#ifdef MAP_ANON
#define MAP_ANONYMOUS MAP_ANON
#endif
#endif

#ifndef MAP_ANONYMOUS
#include <fcntl.h>
#include <unistd.h>
#endif  // #ifndef MAP_ANONYMOUS

#include "logger.h"

struct Arena {
    uintptr_t pos;
    uint32_t capacity;
    void *data;
};

Arena *arena_create(uint32_t capacity)
{
    uint32_t cap = capacity + sizeof(Arena);
#ifdef MAP_ANONYMOUS
    Arena *arena = (Arena *)mmap(NULL, cap, PROT_READ | PROT_WRITE,
                                 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
#else
    int fd = open("/dev/zero", O_RDWR);
    if (fd == -1) {
        log_msg(LOGLEVEL_ERROR, "failed to open /dev/zero: %s",
                strerror(errno));
        return NULL;
    }
    Arena *arena = mmap(NULL, cap, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);

    close(fd);
#endif

    if (arena == MAP_FAILED) {
        log_msg(LOGLEVEL_ERROR, "mmap() failed %s", strerror(errno));
        return NULL;
    }

    arena->data = (unsigned char *)arena + sizeof(*arena);
    arena->pos = (uintptr_t)arena->data;
    arena->capacity = cap;
    return arena;
}

void arena_destroy(Arena *arena)
{
    if (munmap(arena, arena->capacity + offsetof(Arena, data)))
        log_msg(LOGLEVEL_ERROR, "munmap() failed\n");
}

void arena_scratch_push(Arena *arena, ScratchArena *scratch)
{
    assert(scratch != NULL);
    *scratch = (ScratchArena){
        .arena = arena,
        .start_address = arena->pos,
        .size = 0,
    };
}

void arena_scratch_pop(ScratchArena *scratch)
{
    log_msg(LOGLEVEL_DEBUG, "Removing %ld",
            scratch->arena->pos - scratch->start_address);
    scratch->arena->pos = scratch->start_address;
}

void *arena_push_aligned(ScratchArena *scratch, uint64_t size)
{
    return arena_push(scratch, size, 0x10);
}

void *arena_push(ScratchArena *scratch, uint64_t size, uint8_t align)
{
    assert(scratch && scratch->arena);

    Arena *arena = scratch->arena;

    uintptr_t start = ALIGN_UP_POW2(arena->pos, (uintptr_t)align);
    uintptr_t end = (uintptr_t)arena->data + arena->capacity;

    if (start > end || size > end - start) return NULL;

    arena->pos = start + size;
    scratch->size = arena->pos - scratch->start_address;
    return (void *)start;
}

void arena_scratch_reset(ScratchArena *scratch)
{
    log_msg(LOGLEVEL_DEBUG, "Resetting%ld",
            scratch->arena->pos - scratch->start_address);
    scratch->arena->pos = scratch->start_address;
    scratch->size = 0;
}
