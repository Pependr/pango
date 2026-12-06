#!/bin/sh

set -eux

cc -o pagesize pagesize.c
cc -Wall -Wextra -o visc visc.c -DARENA_PAGE_SIZE=$(./pagesize)

