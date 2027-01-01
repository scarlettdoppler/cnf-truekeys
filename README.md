# cnf-truekeys

Mod for [cnf-loader](https://github.com/scarlettdoppler/cnf-loader) that starts [truekeys](https://github.com/FiveNine/truekeys) under cnf.

Fork of [nevardasilva/cnf-truekeys](https://github.com/nevardasilva/cnf-truekeys), which does the same as a replacement `avrt.dll`. As a mod it can be used together with other mods.

## Install

1. Install [cnf-loader](https://github.com/scarlettdoppler/cnf-loader).
2. Install truekeys in the game folder.
3. Download `truekeys-cnf.dll` from the [releases](https://github.com/scarlettdoppler/cnf-truekeys/releases) and put it in `bin\mods`.

To use the mouse in cnf's own menu, set `overlay_key = F11` in `truekeys.ini` in the game folder: F11 then also frees the cursor.

`truekeys.ini` and its bindings editor work as usual. To uninstall, delete `truekeys-cnf.dll`. To start once without it, set the environment variable `CNF_NO_TRUEKEYS=1`.

[VISE](https://github.com/letilav0/VISE) 1.2.6 turns off its own keyboard and mouse plugin in cnf by itself. If it was turned on in `bin\plugins\vise-mnk.ini`, replace that file with [this one](bin/plugins/vise-mnk.ini).

## Which one do I need?

truekeys itself is always installed in the game folder. cnf does not start it from there, one of these does:

| | |
| --- | --- |
| Only truekeys, no other mods | truekeys' own `avrt.dll` (in its releases since 0.7.0) in `bin` |
| truekeys with other mods | cnf-loader, and truekeys' `avrt.dll` dropped on its mod manager |
| The same, with this mod | cnf-loader, and `truekeys-cnf.dll` in `bin\mods`. Also for truekeys before 0.7.0 |

cnf loads only one `avrt.dll`, and both cnf-loader and truekeys have that name. In `bin\mods` truekeys' file works as a mod. Use it or `truekeys-cnf.dll`, not both.

## Troubleshooting

`bin\mods\truekeys-cnf.log` shows what happened.

| Log | Meaning |
| --- | --- |
| no file | the mod was not loaded, see `bin\mods.log` |
| `truekeys is not installed in the game's folder` | install truekeys in the folder the log names |
| `the DLL in the game folder is not truekeys` | install truekeys again |
| `the game's exe is not build 1.0.2.1` | unsupported game version |
| `truekeys started` | it is running, further problems are in truekeys' own log (`log = on` in `truekeys.ini`) |

## How it works

truekeys is installed as `amd_fidelityfx_loader_xbox.dll` in the game folder. cnf implements that library itself and never loads the file.

1. The mod waits until cnf has mapped the game, by hooking `VirtualProtect` in `cnf.exe`.
2. It puts a jump on the game's entry point.
3. When the entry point is reached, it loads truekeys, passes it the address of the game, restores the entry point and continues.

All changes are in memory. Tested with cnf `ee424ca0e9` and truekeys 0.7.1.

## Build

Requires mingw-w64.

```
sh build.sh
```

The output is `bin/mods/truekeys-cnf.dll`.

## Verify

Releases are built by [GitHub Actions](.github/workflows/release.yml) from the source in this repository.

```
gh attestation verify truekeys-cnf.dll -R scarlettdoppler/cnf-truekeys
```

## Credits

[nevardasilva](https://github.com/nevardasilva/cnf-truekeys) wrote the original, [FiveNine and contributors](https://github.com/FiveNine/truekeys) wrote truekeys.
