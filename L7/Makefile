.PHONY: all

all:
	@mkdir -p build
	@flock build/.lock sh -c 'cmake -S . -B build -DLLVM_DIR="$$(llvm-config-17 --cmakedir)" && cmake --build build'
