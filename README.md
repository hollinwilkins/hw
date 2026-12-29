# hw

[Single-header](https://github.com/nothings/stb/blob/master/docs/stb_howto.txt), permissively-licensed libraries for C/C++.

These libraries were built to support [Scriblz](https://codeberg.org/scriblz/scriblz), but are useful on there own for other projects.

Memory management is core to all of these libraries. The user must pass in buffers to the libraries to use after determining the appropriate
size. Some libraries have optional integration with [hw_mems.h](./hw_mems.h) and support memory management via a `mems_allocator`.

## Libraries

- [animz.h](./animz.h) - animations: tweens in data-oriented pools with easing, graphs of them (parallel, sequence, delay) and, with coroz.h, animations awaited from coroutines. Tests in [tests/](./tests)
- [coroz.h](./coroz.h) - coroutine (fiber) scheduling on [minicoro](https://github.com/edubart/minicoro), vendored in [dependencies/minicoro](./dependencies/minicoro): add it to the include path. Tests in [tests/](./tests)
- [hw_ds.h](./hw_ds.h) - hash map, array list, chunk list, and summary B-tree (persistent, a summary in every node: prefix sums and monotonic searches in O(log n)) generic types
- [hw_gutil.h](./hw_gutil.h) - graphics utility functions for WebGPU, GLFW3, and HDR color management
- [layz.h](./layz.h) - layout of a user-owned tree of UI nodes (an intrusive list), in the manner of clay: fit, grow, fixed and percent sizing, padding, gaps, alignment, measured content (wrapping text), clips and scrolling, floating nodes; bounds out, drawing left to the caller. Tests in [tests/](./tests)
- [hw_maxrect.h](./hw_maxrect.h) - [Maxrect](https://eatplayhate.me/2013/09/17/adventures-in-engine-construction-rectangle-packing/) packing algorithm and multi atlas
- [hw_otf.h](./hw_otf.h) - TrueType/OpenType font tables: glyph outlines, boxes, advances, cmap and names, with variable fonts (fvar, avar, gvar, HVAR)
- [hw_mems.h](./hw_mems.h) - bump allocator, system allocator, and abstract allocator types
- [hw_simd.h](./hw_simd.h) - abstraction over SSE, NEON, WASM SIMD, and fallback to scalar math operations: float and u32 lanes, and a fast 4-lane hash (hwsimd_hash32)
- [slugz.h](./slugz.h) - CPU side of [Slug](https://sluglibrary.com/) (Eric Lengyel): packs quadratic curves and bands for GPU rendering
- [windz.h](./windz.h) - CPU side of [Windfoil](https://github.com/texel-org/windfoil-algorithm): splits curves into xy-monotone quadratic pieces and files them into row bands for box-filtered GPU coverage
- [ropez.h](./ropez.h) - a rope for editing text, after xi-editor's [rope science](https://xi-editor.io/docs/rope_science_00.html): a persistent B-tree of UTF-8 chunks with cached measures (bytes, UTF-16, code points, lines), O(log n) edits and conversions, cursors, deltas (apply, invert, compose, map, transform), spans kept in step with edits, and (ROPEZ_ENGINE) xi's engine: revisions, edits against old revisions rebased onto the head, undo groups, garbage collection. Tests in [tests/](./tests)
- [scripz.h](./scripz.h) - text layout: font loading, shaping (via [kb_text_shape.h](https://github.com/JimmyLefevre/kb)), variable fonts and outlines (via [hw_otf.h](./hw_otf.h)), line breaking and flow; rendering is left to the caller. kb_text_shape.h is vendored in [dependencies/kb](./dependencies/kb): add it to the include path.
- [spritez.h](./spritez.h) - sprite atlases: sprites (trimmed, pivots, nine-slice insets) and animations built in code or from [Aseprite](https://www.aseprite.org/)'s JSON export, nine-slices as pieces (tiled, stretched or rounded), and playback on animz.h (forward, reverse, ping-pong, repeats); drawing left to the caller. Tests in [tests/](./tests)
- [hw_strbuf.h](./hw_strbuf.h) - basic string buffer
- [koi.h](./koi.h) - [Koi](https://github.com/hollinwilkins/koicc): C for GPUs (WebGPU, Vulkan, Metal, OpenGL ES 2.0 and the CPU), copied from koicc. Programs built without `koicc` also compile [koi/koi.c](./koi/koi.c) ([koi/koi.m](./koi/koi.m) on macOS with Metal), with this directory on the include path
