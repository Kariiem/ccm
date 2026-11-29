/* obj2c: prints the vertices and triangle faces of a Wavefront .obj file as C
 * arrays. Only "v x y z" and "f a b c" lines are read (no "a/b/c" face forms). */
#include <stdio.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s <file.obj>\n", argv[0]);
        return 1;
    }
    FILE *f = fopen(argv[1], "r");
    if (f == NULL) {
        perror(argv[1]);
        return 1;
    }

    char line[256];
    puts("float vertices[][3] = {");
    while (fgets(line, sizeof line, f)) {
        float x, y, z;
        if (sscanf(line, "v %f %f %f", &x, &y, &z) == 3) {
            printf("    {%g, %g, %g},\n", x, y, z);
        }
    }
    puts("};");

    rewind(f);
    puts("int faces[][3] = {");
    while (fgets(line, sizeof line, f)) {
        int a, b, c;
        if (sscanf(line, "f %d %d %d", &a, &b, &c) == 3) {
            printf("    {%d, %d, %d},\n", a - 1, b - 1, c - 1);   /* .obj is 1-based */
        }
    }
    puts("};");

    fclose(f);
    return 0;
}
