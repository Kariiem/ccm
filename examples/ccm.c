#define CCM_IMPLEMENTATION
#include "../ccm.h"

#define ignore(v) ((void)(v))
typedef bool (*build_callable)(ccm_spec *);

void usage(c8 const* program)
{
    fprintf(stderr, "usage: %s build|clean\n", program);
    exit(1);
}

int main(s32 argc, c8 **argv)
{
    ccm_bootstrap(argc, argv);
    ccm_spec b = {
        .compiler = "cc",
        .output_flag = "-o",
        .arena = ccm_arena_init(CCM_ARENA_DEFAULT_CAP),
        .common_opts = ccm_str8_array("-Wall",
                                      "-Wextra",
                                      "-g3",
                                      "-fsanitize=undefined,address,bounds"),
        .j = 3,
    };

    c8 *program = ccm_shift_args(&argc, &argv);
    build_callable bb = NULL;
    if (argc < 1) {
        usage(program);
    } else {
        if (strcmp(argv[0], "build") == 0) bb = ccm_spec_build;
        else if (strcmp(argv[0], "clean") == 0) bb = ccm_spec_clean;
        else usage(program);
    }

    /* the compiler does not create output directories */
    if (mkdir("bin", 0755) == -1 && errno != EEXIST) {
        ccm_panic("mkdir bin: %s", strerror(errno));
    }

    ccm_target hello = {
        .name = "./hello",
        .sources = ccm_str8_array("./hello.c"),
    };

    ccm_target hello2 = {
        .name = "./hello2",
        .sources = ccm_str8_array("./hello2.c"),
    };


    ccm_target triangle = {
        .name = "./bin/triangle",
        .sources = ccm_str8_array("./src/triangle.c", "./lib/geometry.o"),
        .watch = ccm_str8_array("./lib/geometry.h"),
    };

    ccm_target obj2c = {
        .name = "./utils/obj2c",
        .sources = ccm_str8_array("./utils/obj2c.c"),
    };

    ccm_target geometry = {
        .name = "./lib/geometry.o",
        .sources = ccm_str8_array("./lib/geometry.c"),
        .watch = ccm_str8_array("./lib/geometry.h"),
        .pre_opts = ccm_str8_array("-c"),
    };

    ccm_target z_buffer = {
        .name = "./bin/z-buffer",
        .sources = ccm_str8_array("./src/z-buffer.c", "./lib/geometry.o"),
        .watch = ccm_str8_array("./lib/geometry.h"),
        .deps = ccm_deps_array(&geometry),
    };

    /* NOTE: assigned after every target is declared, since they point forward.
     * hello2 -> triangle and triangle -> z_buffer don't share code, they exist to
     * exercise the scheduler. Every edge also propagates rebuilds (ccm has no
     * order-only edges), so touching lib/geometry.h rebuilds hello2 too. */
    hello2.deps = ccm_deps_array(&triangle, &hello);
    triangle.deps = ccm_deps_array(&z_buffer, &geometry);

    b.deps = ccm_deps_array(&hello, &hello2,
                            &obj2c,
                            &geometry, &z_buffer,
                            &triangle);

    bool ok = bb ? bb(&b) : true;

    ccm_arena_deinit(&b.arena);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
