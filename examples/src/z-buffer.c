/* two overlapping triangles, resolved per pixel with a depth buffer */
#include <stdio.h>
#include "../lib/geometry.h"

#define W 48
#define H 20

typedef struct { vec3 v[3]; char glyph; } tri;

int main(void)
{
    tri tris[] = {
        { { {2, 2, 1}, {40, 6, 1}, {10, 18, 1} }, 'A' },   /* flat, at depth 1 */
        { { {8, 17, 0}, {46, 15, 2}, {30, 1, 2} }, 'B' },  /* tilted: in front of A on the left */
    };
    float depth[H][W];
    char  color[H][W];

    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            depth[y][x] = 1e9f;
            color[y][x] = '.';
        }
    }

    for (unsigned t = 0; t < sizeof tris / sizeof tris[0]; ++t) {
        vec3 const *v = tris[t].v;
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                float w[3];
                vec3 p = {x + 0.5f, y + 0.5f, 0};
                if (!barycentric(v[0], v[1], v[2], p, w)) continue;
                float z = w[0] * v[0].z + w[1] * v[1].z + w[2] * v[2].z;
                if (z < depth[y][x]) {
                    depth[y][x] = z;
                    color[y][x] = tris[t].glyph;
                }
            }
        }
    }

    for (int y = 0; y < H; ++y) {
        fwrite(color[y], 1, W, stdout);
        putchar('\n');
    }
    return 0;
}
