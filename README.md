# ccm

A header-only build system for C, configured in C. A build script (`ccm.c`)
includes `ccm.h`, declares targets and their dependencies, and runs them as
parallel jobs, rebuilding only what changed. See `examples/ccm.c`.

    cd examples
    cc -o ccm ccm.c      # once; afterwards ./ccm rebuilds itself
    ./ccm build
    ./ccm clean

Tests: `tests/run.sh`.

## Design

ccm is modeled on the Zig build system:

- the build description is a program in the project's own language (`ccm.c`,
  like `build.zig`);
- the build is a graph of targets with dependencies, run by a scheduler that
  skips work that is already up to date;
- the build program is itself a cached build product: `ccm_bootstrap`
  recompiles `./ccm` when `ccm.c` or `ccm.h` changes and re-executes it, much
  as Zig compiles `build.zig` into a cached build runner.

It differs from Zig in two deliberate ways.

### Targets are not generic steps (yet)

A Zig step can run anything. A ccm target is always one compiler invocation:

    compiler common_opts pre_opts -o name sources post_opts

Arbitrary commands (archiving, code generation, copying files) are not
supported yet.

### Dependencies are static

Zig adds edges at run time (`step.dependOn(...)`). In ccm a target's
dependencies are a fixed array, written as a compound literal when the target
is defined:

```c
ccm_target geometry = { .name = "./lib/geometry.o", /* ... */ };
ccm_target z_buffer = {
    .name = "./bin/z-buffer",
    .deps = ccm_deps_array(&geometry),
};
```

Nothing is added to a target after its definition, and describing the graph
allocates nothing. The shape of the build can be read directly from the
script.

Because C requires a variable to be declared before its address is taken, an
edge can only be written inside an initializer when it points at a target
declared earlier. A forward edge has to be assigned on a separate line once
both targets exist:

```c
ccm_target hello2   = { .name = "./hello2",       /* ... */ };
ccm_target triangle = { .name = "./bin/triangle", /* ... */ };

hello2.deps = ccm_deps_array(&triangle);   /* forward edge */
```

Every dependency cycle needs at least one such line, so these late assignments
mark where a cycle could be. Not every one is a cycle; `hello2.deps` above
isn't. Cycles that do get written are still caught before anything runs: the
topological sort reports `cycle detected: <target>`.

## Rebuild rules

A target is rebuilt when:

- one of its dependencies is rebuilt (every edge propagates rebuilds; there
  are no order-only edges);
- its output is missing;
- one of its `sources`, its `watch` files or its dependencies' outputs is
  newer than its output;
- its compile command differs from the one recorded in `.ccm_cache` at its
  last successful build (flags, sources or compiler changed).

After a failed job no new jobs start. Running jobs finish, targets that were
not built are listed, and `ccm_spec_build` returns false.

## Future work

### Header dependency tracking (`-MMD`)

Headers are not discovered (see "Rebuild rules"): if `foo.c`
includes `foo.h`, editing `foo.h` does not rebuild `foo` unless `foo.h` is
listed in `watch` by hand.

GCC and Clang can report this themselves. `-MMD -MF foo.d` makes the compiler
write, as a side effect of compiling, a make-style file listing every header
the translation unit actually included:

    foo: foo.c foo.h util.h

The plan:

- add `-MMD -MF <output>.d` to every compile command;
- in `ccm_target_needs_rebuild`, read `<output>.d` (joining `\` line
  continuations and unescaping `\ ` in paths) and compare each listed file's
  mtime with the output, like `watch`;
- treat a missing or unreadable `.d` file as dirty, since the header list is
  unknown;
- `ccm clean` removes the `.d` files too.

`-MMD` leaves out system headers, which keeps the number of `stat` calls per
target small; `-MD` would include them. The `.d` file is written by the
compile that produced the output, so it always describes the build that is on
disk.
