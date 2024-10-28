#!/bin/bash
set -e
echo "compile warns stage"

pwd

cd src/
make clean
make "CFLAGS+=-I/usr/include/libnl3 -Werror -Wall -DCONTROLLER_SYNC_DYNAMIC_CNTLR_CONFIG -DEASYMESH_VERSION=2 -Wno-deprecated-declarations"
make clean
make "CFLAGS+=-I/usr/include/libnl3 -Werror -Wall -DCONTROLLER_SYNC_DYNAMIC_CNTLR_CONFIG -DEASYMESH_VERSION=4 -DUSE_LIBDPP -Wno-deprecated-declarations"
make clean
make "CFLAGS+=-I/usr/include/libnl3 -Werror -Wall -DCONTROLLER_SYNC_DYNAMIC_CNTLR_CONFIG -DEASYMESH_VERSION=6 -DUSE_LIBDPP -Wno-deprecated-declarations"
