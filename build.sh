#!/bin/sh

set -eux

cc -o pagesize pagesize.c

cc \
-Wall -Wextra -Wno-unused-value \
-o pango pango.c \
-DASSEMBLER_PAGE_SIZE=$(./pagesize) \
-DDEBUG -ggdb3
