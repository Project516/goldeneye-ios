# goldeneye-ios

An iOS port of GoldenEye 007 (N64), built from the decompilation.

Builds come out of GitHub Actions as unsigned IPAs and get sideloaded with
SideStore. No Mac is involved anywhere in the process.

## Status

The iOS build is not confirmed playable yet.

The desktop build runs on Linux with GCC or Clang. The front end, levels and
audio come from upstream v0.7.0. The OpenGL ES 3.0 renderer that iOS uses also
runs on Linux with `--gl-version 3.0es`.

Still open on iOS: a device test of the current build, touch controls, and an
audio check. Converting the ROM's assets on the device is not supported, so the
converted files are copied in next to the ROM.

iOS cannot map any address below `0x100000000`, where the desktop port keeps
the N64's memory. The iOS build moves that memory to `0x300000000`. See
`docs/ios/memory-rebase.md`.

## You need your own ROM

No ROM data ships in this repository, in any build, or in any artifact. You
supply your own copy.

Required: GoldenEye 007 (USA), sha1
`abe01e4aeb033b6c0836819f549c791b26cfde83`.

On iOS the ROM goes into the app's Documents folder through the Files app. On
desktop it goes in `data/`.

## Building on Linux

```sh
sudo apt install build-essential cmake python3 libsdl2-dev zlib1g-dev libgl1-mesa-dev

mkdir -p data
cp /path/to/GoldenEye.z64 data/ge007.ntsc-final.z64
python3 tools_pc/d43_emit.py ntsc-final
python3 tools_pc/d69_emit.py ntsc-final
python3 tools_pc/d88_emit.py ntsc-final --regen

cmake -S . -B build-pc -DROMID=ntsc-final
cmake --build build-pc -j"$(nproc)"
./build-pc/ge007.x86_64
```

Pass `-level_09` to boot straight into a level instead of the front end.

If your `gcc` is a ccache shim, pass `-DCMAKE_C_COMPILER=/usr/bin/gcc` and
`-DCMAKE_CXX_COMPILER=/usr/bin/g++`. The build derives the host `string.h`
path from the compiler's directory and a shim sends it somewhere wrong.

## Relationship to upstream

This is a hard fork of
[jkdansereau/goldeneye-pc-port](https://github.com/jkdansereau/goldeneye-pc-port),
which is itself built on the [GoldenEye
decompilation](https://gitlab.com/kholdfuzion/goldeneye_src). Upstream
releases are imported as single commits, with the iOS changes on top.

## Licence

AGPL-3.0, in `LICENSE`.

Upstream's port layer was MIT licensed by James Dansereau. MIT permits
sublicensing, so the combined work is distributed under AGPL-3.0 with that
original notice preserved in `LICENSE.MIT`. See `NOTICE` for what each licence
covers, and for the parts covered by neither.
