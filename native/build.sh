#!/bin/sh
# Rebuilds the WebAssembly parts and the bundled assembler. Needs: pip install ziglang
Z="python3 -m ziglang"
$Z cc -target wasm32-wasi -mexec-model=reactor -O3 -msimd128 -ffast-math -o ../core/enc.wasm enc.c -Wl,--export-dynamic
$Z cc -target wasm32-wasi -mexec-model=reactor -O3 -msimd128 -ffast-math -w -o ../core/enc32.wasm enc32.c -Wl,--export-dynamic
$Z cc -target wasm32-wasi -mexec-model=reactor -O3 -w -mcpu=generic+exception_handling+bulk_memory -mllvm -wasm-enable-sjlj -mllvm -wasm-use-legacy-eh=true -o ../core/emu.wasm emu_api.c mars.c sjlj.s emu/unity.c -I emu/source -I emu -I . -Wl,--export-dynamic -lsetjmp
$Z cc -target wasm32-wasi -mexec-model=reactor -O3 -w -Wl,-s -o ../core/opll.wasm opll.c
$Z cc -target wasm32-wasi -mexec-model=reactor -O3 -w -DSCD_WATCH -mcpu=generic+exception_handling+bulk_memory -mllvm -wasm-enable-sjlj -mllvm -wasm-use-legacy-eh=true -Wl,-z,stack-size=1048576 -o ../core/watch.wasm watch.c mars.c sjlj.s emu/unity.c -I emu/source -I emu -I . -Wl,--export-dynamic -lsetjmp
