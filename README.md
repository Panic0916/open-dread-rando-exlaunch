# kaiHEN (Switch 2) port

This branch (`kaihen-switch2`) runs open-dread-rando-exlaunch on a Nintendo Switch 2
with [kaiHEN](https://github.com/ouncebrew/kaihen) 20261201 or newer, tested with
Metroid Dread 2.1.0 and the Metroid Bread Archipelago world.

kaiHEN keeps the game's signed `main.npdm`, so the game may not call the syscalls
exlaunch normally uses to write code (`svcMapProcessMemory`, and the IPC trick for
its own process handle needs `svcCreateSession`). kaiHEN's RO service (`ldr:ro`)
offers `WriteCode` (command 65018), which writes into the caller's own static code.

Changes from upstream:

- `source/lib/util/sys/kaihen_ro.cpp/.hpp` (new): opens `ldr:ro` through the game
  SDK's `nn::sm` (the game already holds the process's `sm:` connection), attaches
  the process (65019) and sends `WriteCode`.
- `source/lib/util/sys/rw_pages.cpp`: `RwPages` keeps a private copy of its range;
  `Flush()` and the destructor send the changed bytes with `WriteCode`.
  Hooks and the JIT pools work as before.
- `source/lib/patch/patcher_impl.hpp`: the whole-module patcher is not set up
  (it would copy ~20 MB; open-dread-rando does not use `exl::patch`).
- `source/program/offsets.cpp`, `main.cpp`: the game version comes from `main`'s
  GNU build ID instead of the display version. Launchers such as NX2 BreRun run
  Dread in place of another installed game (the donor), and the display version is
  then the donor's: a 2.1.0 game was given 1.0.0 hook offsets and crashed at boot.
  The `GameVersion` Lua global uses the same detection.

Install `subsdk9` to `sdmc:/kaihen/contents/010093801237C000/exefs/subsdk9`, without a
`main.npdm` (kaiHEN ignores one that differs from the game's). Patch the randomizer
in pkg mode (`mod_category: "pkg"`), since this setup does not rely on loose-file
replacement. This branch only works on kaiHEN; use upstream for Atmosphere and Ryujinx.

Build as upstream does (devkitA64, `make`), for example in the `devkitpro/devkita64` image.

Credits for this port: [randovania/open-dread-rando-exlaunch](https://github.com/randovania/open-dread-rando-exlaunch)
and its contributors (everything below), [shadowninja108's exlaunch](https://github.com/shadowninja108/exlaunch),
[ouncebrew's kaiHEN](https://github.com/ouncebrew/kaihen) (the RO commands this port uses, modelled on its
`attach` module), and [Olmectron](https://github.com/Olmectron) / [byizmysh](https://github.com/byizmysh/nx2-brerun)
for nx2-flow and NX2 BreRun. Made for [Metroid Bread](https://github.com/Panic0916/metroid-dread-apworld),
based on [Dummydud3's world](https://github.com/Dummydud3/metroid-dread-apworld). Unofficial; not affiliated
with Nintendo, MercurySteam or the projects above.

Use of AI: this port was written with Claude, Anthropic's AI assistant, working with Panic0916, and tested
on a real Switch 2 (game card and NX2 BreRun) before release.

# Dread Remote Lua
A further modification of Dread depackager, that makes the game listen to a socket, running any lua code sent to it.

# Original readme 
# dread depackager
A modification for Metroid: Dread allowing redirection of files from within pkg files to loose files in RomFS.

# usage
dread deapackager expects a json file called "replacements.json" to be placed into the root of the RomFS directory for your mod, and the subsdk9 and main.npdm files in the exefs directory.

replacements.json can have two structures, and it will be automatically detected.

format 1 example:
```json
{
	"replacements" :
	[
		"file1/path/within/pkg",
		"file2/path/within/pkg"
	]
}
```

with format 1, `file1/path/within/pkg` will be directed to `rom:/file1/path/within/pkg` when the game tries to open it from within a pkg, and instead will open it from the same path within RomFS.

format 2 example:
```json
{
	"replacements" :
	[
		{ "file1/path/within/pkg" : "rom:/mymod/file1" },
		{ "file2/path/within/pkg" : "rom:/mymod/file2" }
	]
}
```

with format 2, the RomFS path is arbitrarily defined for any pkg file path, allowing for more flexible organization of the reaplced files in the finished mod

# How it works
Dread depackager uses the filepaths listed in replacements.json to selectively replace paths in the game's path to crc conversion code. 
All file paths first pass through this function, and by hooking it and replacing the string, it can selectively redirect file paths into romfs

dread depackager uses a few libraries:
 - exlaunch, a code injection framework for switch executables. Its original readme can be found below 
 - cJSON, a json parsing library written in C. Dread depackager uses a slightly modified version of this library.

# Original exlaunch readme 
## exlaunch
A framework for injecting C/C++ code into Nintendo Switch applications/applet/sysmodules.

## Note
This project is a work in progress. If you have issues, reach out to Shadów#1337 on Discord.

## Credit
- Atmosphère: A great reference and guide.
- oss-rtld: Included for (pending) interop with rtld in applications (License [here](https://github.com/shadowninja108/exlaunch/blob/main/source/lib/reloc/rtld/LICENSE.txt)).
