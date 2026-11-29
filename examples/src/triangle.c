/* rasterizes one triangle to the terminal */
#include <stdio.h>
#include "../lib/geometry.h"

#define W 40
#define H 20

int main(void)
{
    vec3 a = {2, 18, 0}, b = {38, 18, 0}, c = {20, 1, 0};
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            float w[3];
            vec3 p = {x + 0.5f, y + 0.5f, 0};
            putchar(barycentric(a, b, c, p, w) ? '#' : '.');
        }
        putchar('\n');
    }
    return 0;
}
