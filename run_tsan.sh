#!/usr/bin/env bash
# TSan checks.

trap 'make -s clean' EXIT

make -s tsan || exit 1

./ex01-tsan --mutex 4 20000
./ex01-tsan --spinlock 4 20000
./ex01-tsan --local 4 20000
./ex02-tsan 4 4 1 500
./ex02-tsan 3 3 2 100 50 50
./ex03-tsan 4 6 2000
./ex04a-tsan --block 4 500
./ex04a-tsan --block 4 100 --uneven
./ex04a-tsan --spin 4 500
./ex04a-tsan --spin 4 100 --uneven
./ex04b-tsan --block 34 34 10 4
./ex04b-tsan --spin 34 34 10 4
