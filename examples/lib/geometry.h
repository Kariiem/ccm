#ifndef GEOMETRY_H
#define GEOMETRY_H

typedef struct { float x, y, z; } vec3;

/* twice the signed area of (a, b, p): which side of a->b the point p is on */
float edge(vec3 a, vec3 b, vec3 p);

/* barycentric weights of p (in x/y) inside abc; returns 0 when p is outside */
int barycentric(vec3 a, vec3 b, vec3 c, vec3 p, float w[3]);

#endif /* GEOMETRY_H */
