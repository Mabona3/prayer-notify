#include "arena.h"

#include <stdint.h>

#include "test.h"

void test_arena(void)
{
    Arena *a = arena_create(KB(4));
    CHECK(a != NULL, "arena_create returns a valid arena");
    if (a == NULL) return;

    ScratchArena scratch;
    arena_scratch_push(a, &scratch);
    CHECK(scratch.arena == a, "scratch arena points back to the arena");
    CHECK(scratch.size == 0, "scratch starts empty");

    void *p1 = arena_push_aligned(&scratch, 10);
    CHECK(p1 != NULL, "arena_push_aligned succeeds");
    CHECK(((uintptr_t)p1 % 16) == 0, "default alignment is 16");
    CHECK(scratch.size >= 10, "scratch size grows after push");

    void *p2 = arena_push(&scratch, 7, 8);
    CHECK(p2 != NULL, "arena_push with custom alignment succeeds");
    CHECK(((uintptr_t)p2 % 8) == 0, "custom alignment is respected");
    CHECK((uintptr_t)p2 >= (uintptr_t)p1 + 10,
          "second push does not overlap the first");

    ScratchArena inner;
    arena_scratch_push(a, &inner);
    void *p3 = arena_push_aligned(&inner, 32);
    CHECK(p3 != NULL, "nested scratch push succeeds");
    CHECK((uintptr_t)p3 >= (uintptr_t)p2 + 7,
          "nested scratch starts after the parent allocation");
    arena_scratch_pop(&inner);

    void *p_after_pop = arena_push(&scratch, 7, 1);
    CHECK(p_after_pop == (void *)((char *)p2 + 7),
          "popping nested scratch rewinds to the parent position");
    arena_scratch_pop(&scratch);

    arena_scratch_push(a, &scratch);
    void *p_reset = arena_push_aligned(&scratch, 10);
    CHECK(p_reset == p1, "scratch push starts at the arena start again");
    arena_scratch_reset(&scratch);
    CHECK(scratch.size == 0, "scratch reset zeroes the size");
    void *p_again = arena_push_aligned(&scratch, 10);
    CHECK(p_again == p1, "scratch reset rewinds the arena position");
    arena_scratch_pop(&scratch);

    CHECK(arena_push_aligned(&scratch, KB(5)) == NULL,
          "too large allocation returns NULL");

    arena_destroy(a);
}
