SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -c

.PHONY: all lli run test

IR ?= fibonacci.ll
ARGS ?= 3

all:
	cmake -S . -B build -DLLVM_DIR="$$(llvm-config-17 --cmakedir)"
	cmake --build build

lli: all
lli run:
	@opt-17 -load-pass-plugin=build/skeleton/SkeletonPass.so -passes='default<O0>,verify' "$(IR)" -o - | \
	    lli-17 --extra-archive=build/libl7_profile_runtime.a - $(ARGS)

test: all
	turnt --diff tests/*.t
