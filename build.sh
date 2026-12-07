#!/bin/sh

set -eux

cc -o pagesize pagesize.c

cc \
-Wall -Wextra \
-o visc visc.c \
-DASSEMBLER_PAGE_SIZE=$(./pagesize) \
-DDEBUG -ggdb3
