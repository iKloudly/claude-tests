# Nine Lives • Port Clawdia

Open **index.html** directly in desktop Chrome or Edge with hardware acceleration enabled. You can copy just this file to another computer. It contains the game, Three.js, the art and the soundtrack. No server, network or installation is needed to play.

Choose a cat, change its look with **Style**, then select **Hit the streets**. Follow the gold marker to the first meeting, then walk to the Salty Paw on the other side of the street. Shops open on the north side of their blocks. Walk up to the counter and press **E**.

## Controls

| Default | Action |
| --- | --- |
| WASD | Walk, accelerate, brake and steer |
| Drag with left mouse or use arrows | Turn camera |
| Left click | Attack and capture mouse for free look |
| Right mouse | Aim |
| Shift, Ctrl, R | Sprint, crouch, dodge |
| Space | Jump, hold while walking into a wall to climb, or drift in a vehicle |
| E, F | Interact, enter or leave a vehicle |
| Q, V | Special ability, meow |
| Tab | Change weapon |
| M | Open map and click to set a pink waypoint |
| P | Open phone for jobs, venues, directions, photos and equipment |
| Esc | Release mouse, pause or go back |

The pause menu includes a field guide, wardrobe, settings and **Return home** for recovery. Press Esc again if the browser consumes the first press to unlock your mouse. Use Settings → Controls for keyboard and mouse bindings. Standard gamepads have basic support. Keyboard and mouse are recommended.

## Saving

Three local slots save story checkpoints, collectibles, appearance, inventory and character progress. The game also saves every 12 seconds and on pause. Continue uses the same browser profile and file location. Moving the file, clearing browser storage or using private browsing can prevent access to saves. Traffic, active pursuits, unfinished side jobs and individual parked cars reset on reload.

## Rebuilding and testing

For contributors in WSL Bash, run these commands from Nine-Lives2 with Node and npm installed.

```sh
npm ci
npm run build
npx playwright install chromium
npm test
```

The release test copies the HTML into an isolated directory and uses an offline Chromium context. The other tests bundle a separate instrumented page. They advance simulation time without waiting for real time. The opening test moves normally. The campaign test places the player near goals, exercises interactions and checks both outcomes. The long simulation is a gameplay check, not a 30-minute GPU benchmark.

Art, game logic and text are original to this edition. Three.js is distributed under its MIT license, included in the HTML. Music and effects were generated with OpenAI Sound and converted to MP3. This is a browser edition without Steam integration.
