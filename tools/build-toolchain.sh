#!/bin/sh
# Build binutils 2.42 and GCC 8.5.0, the last GCC series with ARMv2, on macOS.
# Usage: build-toolchain.sh WORKDIR [PREFIX]
set -e
work=$1
prefix=${2:-$HOME/src/armv2-gcc}
gnu=https://ftp.gnu.org/gnu
[ -n "$work" ] || { echo "usage: $0 WORKDIR [PREFIX]"; exit 1; }
mkdir -p "$work/b-bin" "$work/b-gcc"
work=$(cd "$work" && pwd)
cd "$work"
for u in binutils/binutils-2.42.tar.xz gcc/gcc-8.5.0/gcc-8.5.0.tar.xz \
         gmp/gmp-6.3.0.tar.xz mpfr/mpfr-4.2.1.tar.xz mpc/mpc-1.3.1.tar.gz; do
  curl -fsSLO "$gnu/$u"
  tar xf "$(basename "$u")"
done
for l in gmp-6.3.0 mpfr-4.2.1 mpc-1.3.1; do
  ln -sfn "../$l" "gcc-8.5.0/${l%%-*}"
done
# libc++ headers must come before GCC's own ctype macros.
sed -i '' 's/^#include "safe-ctype.h"/#ifdef __cplusplus\
#include <locale>\
#include <map>\
#include <string>\
#include <vector>\
#endif\
&/' gcc-8.5.0/gcc/system.h
# GCC 8 has no Apple silicon host support; the default hooks are enough.
sed -i '' 's/out_host_hook_obj=host-darwin.o/out_host_hook_obj=host-default.o/' \
  gcc-8.5.0/gcc/config.host
(cd b-bin
 ../binutils-2.42/configure --target=arm-none-eabi --prefix="$prefix" \
   --disable-nls --disable-gdb --disable-werror --with-system-zlib --disable-gprofng
 make -j8 MAKEINFO=true all-gas all-ld all-binutils
 make MAKEINFO=true install-gas install-ld install-binutils)
cd b-gcc
CFLAGS="-O1 -std=gnu11 -Wno-implicit-function-declaration -Wno-int-conversion"
CXXFLAGS="-O1 -std=gnu++14 -w"
export CFLAGS CXXFLAGS
../gcc-8.5.0/configure --target=arm-none-eabi --prefix="$prefix" \
  --enable-languages=c --disable-nls --disable-multilib --disable-libssp \
  --disable-libquadmath --without-headers --with-system-zlib \
  --disable-bootstrap --disable-lto --disable-plugin
make -j8 MAKEINFO=true all-gcc
make MAKEINFO=true install-gcc
