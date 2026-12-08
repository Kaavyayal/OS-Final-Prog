#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <unistd.h>

#define NUM_HEAVY 160
#define BURSTS 4000L
#define SPIN_PER_BURST 100L

static volatile int done = 0;

static void *heavy(void *arg) {
    (void)arg;
    while (!done) {
       //never yields
    }
    return NULL;
}

static void *light(void *arg) {
    (void)arg;
    for (long i = 0; i < BURSTS; i++) {
        for (volatile long k = 0; k < SPIN_PER_BURST; k++) {}
        sched_yield();
    }
    done = 1;
    return NULL;
}

int main(void) {
    pthread_t tid;

    for (long i = 0; i < NUM_HEAVY; i++) {
        if (pthread_create(&tid, heavy, NULL) != 0) {
            puts("*** pthread_create heavy failed");
            return 1;
        }
    }
    if (pthread_create(&tid, light, NULL) != 0) {
        puts("*** pthread_create light failed");
        return 1;
    }

    puts("*** spawned heavies and the light");

    while (!done) {
        sched_yield();
    }

    puts("*** light finished all its bursts");
    return 0;
}
