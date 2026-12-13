# Cross-compile BamboUI for Windows (x86_64) from a Linux host.
#
#   cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw64.cmake \
#       -DBAMBOO_DAWN_ROOT=$PWD/third_party/dawn-win
#
# Produces bamboo.dll (+ import lib) for consumers on Windows while the
# host build (build/) keeps producing libbamboo.so untouched.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++)
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)
set(CMAKE_ASM_COMPILER x86_64-w64-mingw32-gcc)

# Dawn (prebuilt Windows) is imported through its CMake config package.
set(CMAKE_FIND_ROOT_PATH /usr/x86_64-w64-mingw32)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE BOTH)

# NOTE: no -static-libstdc++ here: vcpkg mingw objects reference the
# libstdc++ DLL imports, and mixing both archives duplicates symbols.
# Deploy libstdc++-6.dll + libgcc_s_seh-1.dll next to bamboo.dll instead
# (static runtime can return once every input is built static-consistent).
