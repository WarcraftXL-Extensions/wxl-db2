<div align="center">

<img src="assets/banner.svg" alt="wxl-db2" width="100%">

[![License](https://img.shields.io/badge/license-GPLv3-d49a45?style=flat-square&labelColor=0a0a0a)](LICENSE)
![Client](https://img.shields.io/badge/client-3.3.5a%20·%2012340-c9ccd1?style=flat-square&labelColor=0a0a0a)
[![SDK](https://img.shields.io/badge/SDK-1.2-d49a45?style=flat-square&labelColor=0a0a0a)](https://github.com/WarcraftXL/wxl-sdk)

</div>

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
