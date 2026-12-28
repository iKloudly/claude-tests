# Games repo: instructions for coding agents

Each top-level folder is one self-contained game with its own dependencies and docs. `Nine-Lives` and `Nine-Lives2` are browser games with their own `package.json`. `Nine-Lives3` is a Windows game built in Unreal Engine. More games will be added over time. There is no root package and no shared code, so run every command from inside the game's folder.

`AGENTS.md` is the one copy of these instructions. Codex reads it directly, and `CLAUDE.md` imports it for Claude Code. Edit this file, not `CLAUDE.md`.

## Games

| Folder | What it is | Play | Dev port |
|---|---|---|---|
| `Nine-Lives` | 3D open-world cat crime comedy. TypeScript, Three.js, Rapier, Vite | `npm install`, then `npm run dev` | 5173 |
| `Nine-Lives2` | A separate take on the same idea, not a sequel or newer version of the code. TypeScript, Three.js, esbuild, one offline HTML file | Open `index.html` | 5174 (optional server) |
| `Nine-Lives3` | Windows demo that combines the best of both: one open district, six missions, two endings. C++, Unreal Engine 5.9 | Download the zip from GitHub Releases, or build it. See its `README.md` | None |

The games share a theme but no code. Change only the game you were asked about.

## Keep the docs current

**Every change to a game includes its doc updates, in the same commit.** Do this without being asked. A change is not finished while its docs describe the old behaviour.

Check each of these, and update the ones the change affects:

| If you changed | Update |
|---|---|
| Install, start or build steps, port, Node version, controls, saving, supported browsers | The game's `README.md` |
| Features, content, scope, test results, known gaps | The game's `game-plan.md`, and `README.md` if players would notice |
| Anything the store text promises or describes | The game's `store-page.md` |
| Folder layout, test commands | The game's `README.md`, and this file if it is mentioned here |
| Added, renamed or removed a game, or changed its stack, start command or port | The Games table in this file |

- Run the commands you document. Never write that something works unless you tested it, and say what was not tested.
- Correct or remove outdated text instead of adding a note beside it.
- If a change needs no doc update, such as a refactor with no visible effect, say so in your summary.

## Working on Nine-Lives

- `npm run typecheck` checks types. `npm run build` checks types and builds to `dist/`, which is not committed.
- Browser tests are in `tools/`. Run `npx playwright install chromium` once and keep `npm run dev` running, then use for example `node tools/bot.mjs m1 s1` (plays missions) or `node tools/t_ui.mjs`. Run the ones that cover what you changed.
- `tools/t_prod.mjs` tests the production build instead. It needs `npm run build`, then `npm run preview` running on port 4173.
- The mission bot teleports between objectives. It proves mission logic, not travel or difficulty.
- In `game-plan.md`, everything above the "Build log" heading is the owner's original plan. Leave it unchanged and update the build log below it.
- Missions, vehicles, weapons, cats and dialogue are data in `src/data`. Prefer adding content there over special cases in systems.

## Working on Nine-Lives2

- **`index.html` in the game's root is generated and committed**, because it is what people open to play. Never edit it by hand. Edit `src/` or `audio/`, run `npm run build`, and commit the new `index.html` with the source.
- `npm test` runs all four browser tests. Run `npx playwright install chromium` once first, and `npm run build` before testing.
- The game must keep working offline from a `file://` address, with everything inside that one file.

## Working on Nine-Lives3

The design, scope and build order are in `Nine-Lives3/game-plan.md`.

### What is installed on the development PC

Checked on 2026-12-25. Do not reinstall any of this. On another computer, install the "Needed" rows first.

| Tool | Version | Needed | Notes |
|---|---|---|---|
| Unreal Engine | 5.9.0, with engine source and templates | Yes | Installed through the Epic Games Launcher, which needs the owner's Epic account. Automatic updates were left off. No Starter Content, debug symbols or mobile and Linux platforms |
| Visual Studio Build Tools 2022 | 17.14, compiler 14.44.35230 | Yes | C++ workload. Unreal 5.9 refuses 14.44 builds older than 14.44.35211 |
| Windows SDK | 10.0.26100 and 10.0.22621 | Yes | Unreal picks 26100 |
| Blender | 4.5.10 LTS | For making models | `C:\Program Files\Blender Foundation\Blender 4.5\blender.exe`, not on PATH. Runs scripts with `-b --python` |
| Git LFS | 3.7.1, Windows Git only | For large assets | Not set up in this repo yet. WSL's Git has no working LFS |
| FFmpeg | On the Windows PATH | For audio and video | |
| Node.js, Python | 22.19, 3.13.7 (Windows) | No | Unreal has its own Python 3.13 |

Not installed: a .NET SDK (Unreal's own tools work without it) and the full Visual Studio editor. Visual Studio Build Tools 2019 is present but its install is incomplete. This project does not use it.

Hardware: Ryzen 5 7535HS (6 cores), 16 GB of memory, RTX 4060 Laptop, one 447 GB drive. Epic recommends 32 GB of memory, so close other large programs before building and do not run two Unreal jobs at once.

### Commands

Run these in Windows PowerShell from the `Nine-Lives3` folder. The first two lines set variables that the rest use.

```powershell
$UE = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds').'5.9'
$Project = "$PWD\NineLives3.uproject"

# Compile the editor version
& "$UE\Engine\Build\BatchFiles\Build.bat" NineLives3Editor Win64 Development "-Project=$Project" -WaitMutex

# Run a Python script inside the editor, without a window
& "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $Project -run=pythonscript "-script=C:/full/path/script.py" -unattended -nosplash -AllowCommandletRendering

# Package the game to Releases\Windows\NineLives3.exe
& "$UE\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$Project" -noP4 -platform=Win64 `
  -clientconfig=Development -build -cook -stage -pak -archive "-archivedirectory=$PWD\Releases" -unattended
```

For the public download, package with `-clientconfig=Shipping -prereqs -nodebuginfo` into `Releases\Public`, start it once, then zip the contents of its `Windows` folder without any `Saved` folder. The compiler leaves the Windows user name in paths inside the Shipping `.exe`, so replace it with a word of the same length first, and test that copy. Publish the zip as a GitHub Release, never in Git: GitHub refuses files over 100 MB. Only publish when the owner asks.

A small change compiles in about a minute. Packaging takes about 5. `README.md` has the commands that rebuild the models, textures and sounds.

### What is ready

There are no Blueprints and no map asset. C++ builds the world on Unreal's empty Entry map. Everything is in `Source/NineLives3`:

| File | What it does |
|---|---|
| `Animal`, `PlayerCat` | Shared character and animation blending. The player: movement, climbing, fighting, abilities, gadgets, camera |
| `Cats` | Data: the six cats, gadgets, key bindings |
| `City` | Places the district from `Content/Data/district.json`. Sky, weather, lamps, particles |
| `Town`, `Folk`, `Car` | Crime, police and routes. Residents and enemies. Cars and traffic. All three are declared in `Town.h` |
| `Story` | The six missions as data, scenes, the vault lock, both endings |
| `NLGame` | Menus, saving, shop, side activities, music, and most self-tests |
| `NLHud`, `NLSound` | All on-screen drawing, sound helpers |
| `Tongue` | Translates text as it is drawn, from `Content/Data/ko.json` |
| `PlayTest` | The `-NLPlay` self-test, which plays with real input events |
| `StoryBot` | `-NLPlay -Story`: finds its own way through all six missions with real input events |

In `tools`, `make_*.py` run in Blender and `import_*.py` run in the Unreal Editor, for animals, city and audio. `fetch_textures.py` downloads the surface textures. Imports skip files that have not changed, and `-force` imports them all.

Self-tests are listed in `Nine-Lives3/README.md`. Run them on the packaged `.exe`, or on `UnrealEditor.exe` with the project and `-game`, adding `-windowed -RenderOffscreen`. Read the `NL3TEST` lines in the log, and **always look at the pictures in `Saved/Shots` too**: passing tests have missed invisible text, cameras inside characters and unlit rooms.

### Things to know

- **Run Windows tools, not WSL ones, on files under `/mnt/c`.** WSL's Node.js 18 returned corrupted data from asynchronous reads there, which broke `npm install` and Vite for `Nine-Lives`. Start the browser games with Windows Node too.
- `-nullrhi` cannot compile materials. For scripts that create them, use `-AllowCommandletRendering` instead.
- In editor Python, looping over a struct array such as `mesh.materials` gives copies. Build a new list and set it back.
- The importer drops `UCX_` collision without a warning. `make_city.py` writes collision boxes to `hulls.json` instead, and `import_city.py` applies them. After moving things in the layout only, run `make_city.py` with `--data` and skip the import.
- Line traces find nothing in `StartPlay`, because the buildings' collision is not ready. Work out roof positions later.
- Canvas text needs a `UFont` object as well as the Slate font, or it silently draws nothing.
- Everything on screen is written in English in the code and translated only when `NLHud` draws it. **When you add or change a line, add its Korean to `ko.json` too.** Lines with a number or name in them go under `patterns`. The Korean is a funny rewrite in the voice of current Korean online communities, not a literal translation. Run a self-test with `-Korean` and look for `no Korean for` in the log.
- Fur is layers of skin cut into hairs (`grow` in `make_animals.py`). Vertex alpha is the layer's height. Each animal has two simpler versions for distance, and only the skin casts a shadow.
- Importing a distance version of an animal adds a second, empty set of material slots. Set the materials after it, or the animal turns grey.
- Importing all animals takes roughly half an hour, and the city about 10 minutes. Set `NL3_ONLY=Biscuit,Dog` to import only some animals.
- Do not name a header after an engine one, such as `Hud.h` or `Sound.h`.
- Models must be exported from Blender in centimetres with faces pointing outwards. `make_animals.py` stops if a model is inside out.
- Output from an editor Python script goes to `Saved/Logs/NineLives3.log`, on lines starting with `LogPython`.
- `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/` and `Releases/` are generated and ignored by Git. So are `Content/Animals/`, `Content/City/` and `Content/Audio/`, which the scripts in `tools` rebuild. The owner chose this for the animals.
- Free assets are approved by the owner. Record the source, author and licence of each one in `Nine-Lives3/ASSETS.md` before committing it. The licence rules are in the game plan.
- Quaternius, Poly Haven, ambientCG, OpenGameArt and Poly Pizza can be reached from scripts. Kenney refuses automated requests, so ask the owner to download from there by hand.

## Adding a new game

1. Create a new top-level folder with its own `.gitignore`, and for a browser game its own `package.json` and `package-lock.json`. Do not import from another game's folder.
2. For a browser game, pick a dev port no other game uses, so games can run side by side.
3. Write a `README.md` that starts with a "Start and play" section: what to install, the exact commands, the address or file to open, how to stop it, then controls and how saving works. Assume the reader has just cloned the repo on a new computer.
4. Add a `game-plan.md` with the design, what is built, what was tested and what is still open.
5. Add the game to the Games table above.
6. Clone the repo into a temporary folder and follow the new README from the top to prove that it works.

## Repo rules

- Do not commit `node_modules`, build output (except `Nine-Lives2/index.html`), test screenshots, passwords or keys.
- Keep personal details such as real names, work email addresses and local file paths out of files and commits. Check `git config user.email` before the first commit on a new computer.
- Names, characters, art and brands in the games must be original.
