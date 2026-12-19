# hw

[Single-header](https://github.com/nothings/stb/blob/master/docs/stb_howto.txt), permissively-licensed libraries for C/C++.

These libraries were built to support [Scriblz](https://codeberg.org/scriblz/scriblz), but are useful on there own for other projects.

Memory management is core to all of these libraries. The user must pass in buffers to the libraries to use after determining the appropriate
size. Some libraries have optional integration with [hw_mems.h](./hw_mems.h) and support memory management via a `mems_allocator`.

## Libraries

- [hw_ds.h](./hw_ds.h) - hash map, array list, and chunk list generic types
- [hw_gutil.h](./hw_gutil.h) - graphics utility functions for WebGPU, GLFW3, and HDR color management
- [hw_maxrect.h](./hw_maxrect.h) - [Maxrect](https://eatplayhate.me/2013/09/17/adventures-in-engine-construction-rectangle-packing/) packing algorithm and multi atlas
- [hw_mems.h](./hw_mems.h) - bump allocator, system allocator, and abstract allocator types
- [hw_simd.h](./hw_simd.h) - abstraction over SSE, NEON, WASM SIMD, and fallback to scalar math operations
- [slugz.h](./slugz.h) - CPU side of [Slug](https://sluglibrary.com/) (Eric Lengyel): packs quadratic curves and bands for GPU rendering
- [hw_strbuf.h](./hw_strbuf.h) - basic string buffer
