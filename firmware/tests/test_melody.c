#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../main/melody.h"

int main(int argc, char **argv)
{
    enum { CAPACITY = 16000 * 8 };
    int16_t *a = calloc(CAPACITY * 2, sizeof(*a));
    int16_t *b = calloc(CAPACITY * 2, sizeof(*b));
    assert(a && b);
    lume_melody_t first = {0}, second = {0};
    size_t n = lume_melody_render(&first, a, CAPACITY), m = 0;
    while (m < CAPACITY) {
        size_t chunk = lume_melody_render(&second, b + 2*m, 137 < CAPACITY-m ? 137 : CAPACITY-m);
        if (!chunk) break;
        m += chunk;
    }
    assert(n == m && n > 16000 * 4 && n < CAPACITY);
    assert(memcmp(a, b, n * 2 * sizeof(*a)) == 0);
    int peak = 0;
    for (size_t i = 0; i < n; ++i) {
        assert(a[2*i] == a[2*i+1]);
        int v = abs(a[2*i]);
        if (v > peak) peak = v;
    }
    assert(peak > 28000 && peak <= 30000);
    assert(a[0] == 0 && a[2*(n-1)] == 0);
    if (argc == 2) {
        FILE *out = fopen(argv[1], "wb");
        assert(out);
        for (size_t i = 0; i < n * 2; ++i) {
            uint16_t v = (uint16_t)a[i];
            unsigned char bytes[2] = {(unsigned char)(v & 255), (unsigned char)(v >> 8)};
            assert(fwrite(bytes, 1, 2, out) == 2);
        }
        assert(fclose(out) == 0);
    }
    printf("Melodia OK, quadros=%zu pico=%d\n", n, peak);
    free(a);
    free(b);
    return 0;
}
