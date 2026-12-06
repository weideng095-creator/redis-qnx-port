/* Diagnostic probe v2: is the lzf_compress fault on QNX a stack-size
 * problem? lzf_compress() keeps a 128 KiB hash table (LZF_STATE) on the
 * stack. Call it from pthreads with explicitly sized stacks:
 *   8 MiB stack first (expected to survive if stack size is the issue),
 *   then 256 KiB stack (may die; markers printed before each call). */
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <stdlib.h>

unsigned int lzf_compress(const void *in_data, unsigned int in_len,
                          void *out_data, unsigned int out_len);

static void *worker(void *arg)
{
    static char in[256];
    static char out[256];
    unsigned int n;

    memset(in, 'a', sizeof(in));
    n = lzf_compress(in, 100, out, sizeof(out));
    printf("PROBE2: worker (stack=%s) lzf_compress returned %u\n",
           (const char *)arg, n);
    fflush(stdout);
    return NULL;
}

static void run_with_stack(size_t stacksize, const char *label)
{
    pthread_attr_t attr;
    pthread_t th;

    printf("PROBE2: calling lzf_compress on pthread with %s stack\n", label);
    fflush(stdout);
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, stacksize);
    if (pthread_create(&th, &attr, worker, (void *)label) != 0) {
        printf("PROBE2: pthread_create failed for %s\n", label);
        fflush(stdout);
        return;
    }
    pthread_join(th, NULL);
    pthread_attr_destroy(&attr);
    printf("PROBE2: %s stack call completed\n", label);
    fflush(stdout);
}

int main(void)
{
    run_with_stack(8 * 1024 * 1024, "8MiB");
    run_with_stack(256 * 1024, "256KiB");
    printf("PROBE2: all calls survived\n");
    return 0;
}
