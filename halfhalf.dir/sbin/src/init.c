#include <pthread.h>
#include <stddef.h>
#include <stdio.h>

#define NUM_WORKERS 16
#define HEAVY 4000000L
#define LIGHT 40000L

static void *worker(void *arg) {
    long is_heavy = (long)arg;
    long iters = is_heavy ? HEAVY : LIGHT;
    for (volatile long k = 0; k < iters; k++) {

    }
    return NULL;
}

int main(void) {
    pthread_t workers[NUM_WORKERS];

    for (long i = 0; i < NUM_WORKERS; i++) {
        long heavy = (i % 2 == 0); //interleave heavy and light
        if (pthread_create(&workers[i], worker, (void *)heavy) != 0) {
            puts("*** pthread_create failed");
            return 1;
        }
    }

    puts("*** spawned all workers");

    for (long i = 0; i < NUM_WORKERS; i++) {
        if (pthread_join(workers[i], NULL) != 0) {
            puts("*** pthread_join failed");
            return 1;
        }
    }

    puts("*** all workers finished");
    return 0;
}
