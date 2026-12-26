#!/bin/bash
CFLAGS="$2 -da -I ../libti99/"
../build/gcc-14.2.0/build/gcc/cc1 $CFLAGS -o gcc14.s  $1
#> gcc14.log
