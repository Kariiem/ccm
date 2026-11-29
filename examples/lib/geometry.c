#include "geometry.h"

float edge(vec3 a, vec3 b, vec3 p)
{
    return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
}

int barycentric(vec3 a, vec3 b, vec3 c, vec3 p, float w[3])
{
    float area = edge(a, b, c);
    if (area == 0) return 0;
    w[0] = edge(b, c, p) / area;
    w[1] = edge(c, a, p) / area;
    w[2] = edge(a, b, p) / area;
    return w[0] >= 0 && w[1] >= 0 && w[2] >= 0;
}
