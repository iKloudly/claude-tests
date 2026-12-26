@AGENTS.md

The instructions for this repo are in `AGENTS.md`, imported above. Edit them there so Claude Code and Codex stay in step.

Most important rule: whenever you change a game, update its `README.md` and any other affected docs in the same commit, without being asked.

## Prepared for Nine-Lives3

These are installed and working on the development PC, so do not reinstall them:

- Unreal Engine 5.9.0
- Visual Studio Build Tools 2022 (C++), with Windows SDK 10.0.26100
- Blender 4.5 LTS, Git LFS and FFmpeg

The Unreal project in `Nine-Lives3` is a playable demo. It compiles, rebuilds its own models and sounds with Blender, has self-tests and packages to an `.exe`. Versions, commands, limits and known problems are in "Working on Nine-Lives3" in `AGENTS.md`. Update both files when this setup changes.
