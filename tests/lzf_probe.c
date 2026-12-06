/* Diagnostic probe: call Redis's lzf_compress() standalone on QNX to
 * check whether the function itself kills the process (SIGDOOM seen in
 * the redis-server saver paths) or whether the server context matters.
 * Links against the lzf_c.o object from the Redis build tree. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

unsigned int lzf_compress(const void *in_data, unsigned int in_len,
                          void *out_data, unsigned int out_len);

int main(int argc, char **argv)
{
    static char in[256];
    static char out[256];
    unsigned int n;

    memset(in, 'a', sizeof(in));
    printf("PROBE: calling lzf_compress(in_len=100)\n");
    fflush(stdout);
    n = lzf_compress(in, 100, out, sizeof(out));
    printf("PROBE: lzf_compress returned %u\n", n);
    fflush(stdout);
    printf("PROBE: survived\n");
    return 0;
}
