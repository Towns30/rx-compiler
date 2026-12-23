# Fill in these five commands. See README-EN.md or README-ZH.md for details.

# Optional: build your compiler once before testing. Leave empty if prebuilt.
# {runtime} will be linked into every program.
# Write shared runtime assembly there if your IR/CODEGEN output references it.
BUILD = cmake -S . -B build -DBUILD_TESTING=OFF && \
    cmake --build build --target antlr4_static -j2 && \
    cmake --build build -j1 && \
    cp runtime/runtime.s {runtime}

# Required for semantic tests: exit 0 to accept {source}, 1 to reject it.
SEMANTIC = ./build/rx-compiler {source}

# Required for IR tests: write RV32 LLVM IR to {output} (.ll).
IR = ./build/rx-compiler {source} {output}

# Required for codegen/optimization tests: write RV32IM assembly to {output} (.s).
CODEGEN = ./build/rx-compiler {source} {output}

# Required alongside IR/CODEGEN: run the assembly with the BUILD runtime in REIMU.
RUN = xmake run -P vendor/REIMU reimu --memory=256M --stack=1M \
    -f {output},{runtime} -o {stdout} -p {profile} 1>&2

# Rust reference helper; remove once your commands no longer use it.
# v0 symbols avoid quoted section names that REIMU does not recognize.
REFERENCE_RUSTC = rustc \
    --edition=2021 \
    --target=riscv32im-unknown-none-elf \
    --crate-name=rx_test \
    -Awarnings -Aarithmetic_overflow \
    -C overflow-checks=off -C panic=abort -C symbol-mangling-version=v0 \
    --extern rx=target/reference/riscv32im-unknown-none-elf/release/librx.rlib \
    -L dependency=target/reference/riscv32im-unknown-none-elf/release/deps
