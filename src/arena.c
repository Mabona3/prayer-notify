#include "arena.h"

#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define _DEFAULT_SOURCE
#include <sys/mman.h>


#ifndef MAP_ANONYMOUS
#ifdef MAP_ANON
#define MAP_ANONYMOUS MAP_ANON
#else
#error "No anonymous mmap flag available on this platform"
#endif
#endif

#include "logger.h"

struct Arena {
    void *data;
    uintptr_t pos;
};

static Arena arena;

int arena_create(void)
{
    arena.data = mmap(NULL, MB(512), PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (arena.data == MAP_FAILED) {
        log_msg(LOGLEVEL_ERROR, "mmap() failed %s", strerror(errno));
        return EXIT_FAILURE;
    }
    arena.pos = (uintptr_t)arena.data;
    return EXIT_SUCCESS;
}

void arena_destroy(void)
{
    if (munmap(arena.data, MB(512)))
        log_msg(LOGLEVEL_ERROR, "munmap() failed\n");
}

void arena_scratch_push(ScratchArena *scratch)
{
    assert(scratch != NULL);
    *scratch = (ScratchArena){
        .arena = &arena,
        .start_address = arena.pos,
        .size = 0,
    };
}

void arena_scratch_pop(ScratchArena *scratch)
{
    log_msg(LOGLEVEL_DEBUG, "Removing %ld",
            scratch->arena->pos - scratch->start_address);
    scratch->arena->pos = scratch->start_address;
}

void *arena_push(ScratchArena *scratch, uint64_t size)
{
    uint64_t newSize = ALIGN_UP_POW2(size, 0x10);
    // TODO: reallocate more memory if the failed
    if ((uintptr_t)scratch->arena->data + MB(512) <
        (uintptr_t)scratch->start_address + scratch->size + newSize) {
        return NULL;
    }
    log_msg(LOGLEVEL_DEBUG, "Adding new %ld", newSize);

    void *data = (void *)(scratch->start_address + scratch->size);
    scratch->size += newSize;
    scratch->arena->pos += newSize;
    return data;
}
