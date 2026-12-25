# Games repo: instructions for coding agents

Each top-level folder is one self-contained browser game with its own `package.json`, dependencies and docs. More games will be added over time. There is no root package and no shared code, so run every command from inside the game's folder.

`AGENTS.md` is the one copy of these instructions. Codex reads it directly, and `CLAUDE.md` imports it for Claude Code. Edit this file, not `CLAUDE.md`.

## Games

| Folder | What it is | Play | Dev port |
|---|---|---|---|
| `Nine-Lives` | 3D open-world cat crime comedy. TypeScript, Three.js, Rapier, Vite | `npm install`, then `npm run dev` | 5173 |
| `Nine-Lives2` | A separate take on the same idea, not a sequel or newer version of the code. TypeScript, Three.js, esbuild, one offline HTML file | Open `index.html` | 5174 (optional server) |

The two games share a theme but no code. Change only the game you were asked about.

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

## Adding a new game

1. Create a new top-level folder with its own `package.json`, `package-lock.json` and `.gitignore`. Do not import from another game's folder.
2. Pick a dev port no other game uses, so games can run side by side.
3. Write a `README.md` that starts with a "Start and play" section: what to install, the exact commands, the address or file to open, how to stop it, then controls and how saving works. Assume the reader has just cloned the repo on a new computer.
4. Add a `game-plan.md` with the design, what is built, what was tested and what is still open.
5. Add the game to the Games table above.
6. Clone the repo into a temporary folder and follow the new README from the top to prove that it works.

## Repo rules

- Do not commit `node_modules`, build output (except `Nine-Lives2/index.html`), test screenshots, passwords or keys.
- Keep personal details such as real names, work email addresses and local file paths out of files and commits. Check `git config user.email` before the first commit on a new computer.
- Names, characters, art and brands in the games must be original.
