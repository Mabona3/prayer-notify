#include <unistd.h>
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <time.h>

#include "bench.h"

#define BENCH_TARGET_SECONDS 0.05
#define BENCH_MAX_ITERATIONS 100000000ULL
#define BENCH_SAMPLES        3

void bench_remove_temp_dir(void)
{
    rmdir("/tmp/prayer-notify");
    return;
}

int bench_ensure_temp_dir(void)
{
    const char *path = "/tmp/prayer-notify";
    if (mkdir(path, 0755) != 0 && errno != EEXIST) return -1;

    struct stat st;
    return (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) ? 0 : -1;
}

static double now_seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static double run_iterations(void (*fn)(void), uint64_t iterations)
{
    double start = now_seconds();
    for (uint64_t i = 0; i < iterations; ++i) fn();
    return now_seconds() - start;
}

void bench_run(const char *name, void (*fn)(void))
{
    fn();  // warm up caches and one-time state

    uint64_t iterations = 1;
    double elapsed = 0.0;

    for (;;) {
        elapsed = run_iterations(fn, iterations);
        if (elapsed >= BENCH_TARGET_SECONDS ||
            iterations >= BENCH_MAX_ITERATIONS) {
            break;
        }

        double scale = elapsed > 0.0 ? BENCH_TARGET_SECONDS / elapsed : 2.0;
        uint64_t next = (uint64_t)((double)iterations * scale);
        if (next <= iterations) next = iterations * 2;
        if (next > BENCH_MAX_ITERATIONS) next = BENCH_MAX_ITERATIONS;
        iterations = next;
    }

    double best = elapsed;
    for (int sample = 0; sample < BENCH_SAMPLES; ++sample) {
        double current = run_iterations(fn, iterations);
        if (current < best) best = current;
    }

    double ns_per_op = best * 1e9 / (double)iterations;
    double mega_ops_per_sec = ns_per_op > 0.0 ? 1e3 / ns_per_op : 0.0;

    printf("%-44s %12llu %12.1f ns %10.2f Mops/s\n", name,
           (unsigned long long)iterations, ns_per_op, mega_ops_per_sec);
    fflush(stdout);
    bench_remove_temp_dir();
}
