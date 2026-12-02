# PS2 Street Crime

An original low-poly 3D open-world crime-game prototype for the PlayStation 2.

This is native PS2 homebrew built with PS2SDK and gsKit. It does not need a commercial game ROM, copyrighted GTA assets, or a PC game engine.

## Current prototype

- Perspective-projected 3D city blockout with roads, sidewalks and buildings.
- Third-person on-foot character and a drivable car.
- Arcade vehicle acceleration, braking and steering.
- Enter/exit vehicle interaction.
- A simple first objective and wanted-state prototype.
- PAL/NTSC mode detection through gsKit.

This is an early playable foundation, not a finished open-world game. The next development milestones are proper depth-buffered 3D rendering, collision geometry, traffic/pedestrians, mission scripting, audio, and a larger streamed district.

## Controls

| Button | Action |
|---|---|
| D-pad Up / Down | Walk or accelerate / brake |
| D-pad Left / Right | Turn |
| Cross | Enter nearby car |
| Circle | Exit car |
| Start | Begin the first objective |

## Build

GitHub Actions builds STREETCRIME.ELF using the official ps2dev/ps2dev toolchain container whenever main is updated, and on manual workflow dispatch.

1. Open the Actions tab.
2. Select **Build PS2 Street Crime**.
3. Run the workflow (or wait for a push build).
4. Download the **ps2-street-crime-elf** artifact.

The ELF can be tested in PCSX2 or launched on a real PS2 using a suitable homebrew loader. Hardware compatibility still needs testing.

## Local build

With PS2SDK and gsKit installed and PS2DEV, PS2SDK, and GSKIT configured:

    make

## License

Game code: MIT. PS2SDK and gsKit remain under their respective upstream licenses.


Build note: the CI container installs `make` and `file` before compiling because the upstream runtime image ships without those host utilities.
