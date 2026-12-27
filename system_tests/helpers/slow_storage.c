/*
 * slow_storage.c - for LD_PRELOAD. Makes file operations slow, as on a network file system.
 *
 * SLOW_DIR    only for paths that start with this
 * SLOW_STEP   the operation: directory, rename, open, write or close
 * SLOW_MS     the delay
 * SLOW_COUNT  only for the first operations. 0 or not set: for all of them
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#define REAL(name) ((__typeof__(&name))dlsym(RTLD_NEXT, #name))
#define MAX_FILES 64

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static FILE* files[MAX_FILES]; /* the open files below SLOW_DIR */
static int delays;

static int is_slow(const char* path) {
    const char* dir = getenv("SLOW_DIR");
    return dir != NULL && strncmp(path, dir, strlen(dir)) == 0;
}

static void delay(const char* step) {
    const char* slow_step = getenv("SLOW_STEP");
    const char* ms = getenv("SLOW_MS");
    const char* count = getenv("SLOW_COUNT");
    if (slow_step == NULL || ms == NULL || strcmp(step, slow_step) != 0) {
        return;
    }
    pthread_mutex_lock(&mutex);
    int number = ++delays;
    pthread_mutex_unlock(&mutex);
    if (count != NULL && atoi(count) > 0 && number > atoi(count)) {
        return;
    }
    struct timespec t = {atol(ms) / 1000, atol(ms) % 1000 * 1000000L};
    nanosleep(&t, NULL);
}

/* Replaces old with new in the list. Returns 0 if old is not there. */
static int replace_file(FILE* old, FILE* new) {
    int found = 0;
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < MAX_FILES && !found; i++) {
        if (files[i] == old) {
            files[i] = new;
            found = 1;
        }
    }
    pthread_mutex_unlock(&mutex);
    return found;
}

int stat(const char* path, struct stat* st) {
    if (is_slow(path)) {
        delay("directory");
    }
    return REAL(stat)(path, st);
}

int stat64(const char* path, struct stat64* st) {
    if (is_slow(path)) {
        delay("directory");
    }
    return REAL(stat64)(path, st);
}

int rename(const char* from, const char* to) {
    if (is_slow(from)) {
        delay("rename");
    }
    return REAL(rename)(from, to);
}

FILE* fopen(const char* path, const char* mode) {
    int slow = is_slow(path);
    if (slow) {
        delay("open");
    }
    FILE* f = REAL(fopen)(path, mode);
    if (slow && f != NULL) {
        replace_file(NULL, f);
    }
    return f;
}

/* The name in a build with 64-bit file offsets */
FILE* fopen64(const char* path, const char* mode) {
    return fopen(path, mode);
}

size_t fwrite(const void* data, size_t size, size_t count, FILE* f) {
    if (replace_file(f, f)) {
        delay("write");
    }
    return REAL(fwrite)(data, size, count, f);
}

int fclose(FILE* f) {
    if (replace_file(f, NULL)) {
        delay("close");
    }
    return REAL(fclose)(f);
}
