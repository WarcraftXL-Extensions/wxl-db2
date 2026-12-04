# wxl-db2

A WarcraftXL client extension that reads the data tables (`.db2` files) of newer clients and serves them to the client and to other extensions.

```sh
cmake -S . -B build -A Win32 -DCMAKE_PREFIX_PATH=<sdk prefix>
cmake --build build --config Release
ctest --test-dir build -C Release
```

From Linux, with llvm-mingw and wine:

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=<sdk prefix> \
      -DCMAKE_TOOLCHAIN_FILE=<sdk prefix>/lib/cmake/WarcraftXL/toolchain/mingw-i686.cmake
cmake --build build && ctest --test-dir build
```

Documentation: wxl_docs/extensions/wxl-db2
