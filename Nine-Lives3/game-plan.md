# Nine Lives 3: The Crown Sardine

A third-person cat crime comedy for Windows, built in Unreal Engine 5.9. It takes the best of `Nine-Lives` and `Nine-Lives2` and shares no code with either.

**Status: the demo is built and can be finished by both routes.** See "Progress" at the end for what was tested and what was not.

## The demo in one paragraph

You are a stray who fell off a fish truck into the Litterbox, the last free quarter of Port Clawdia. Your landlady Olive has lost two things: the solid gold Crown Sardine, and the deed to the alley. Both ended up in the same bank. In 30 to 45 minutes you learn to climb, fight, steal and drive, make friends you should not trust, and rob First Fidelity Fur.

## What it takes from each game

| From Nine Lives | From Nine Lives 2 | New |
|---|---|---|
| Climbing, pouncing, vaulting, landing on your feet | Short loop: learn a move, use it, get chased, get paid | One dense district instead of a wide map |
| Six cats, each with a special ability | Sunset poster look for menus and chapter cards | Lumen lighting, wet neon nights, physics destruction |
| Witness-based five-paw wanted system | Fight over the alley's deed | Staged cutscenes with cameras |
| Olive, Rocco, Mabel, Bit, Wrench, Sabine | Final choice over who gets the alley | One mission arc written for a demo |

## Scope

One continuous district, about 400 x 400 m, with a rooftop route across it:

- **The Litterbox**: alleys, market, Olive's safehouse, Milk Bar, Wrench's garage
- **Neon Strip**: seafront road, arcade, pier
- **Bank Square**: First Fidelity Fur, the tallest climb, the heist

Interiors: safehouse, Milk Bar, garage, bank lobby and vault.

### Missions

| # | Mission | Core objective | Teaches |
|---|---|---|---|
| 1 | Landing On Your Feet | Climb | Movement, climbing, knocking things over |
| 2 | Dog Day Afternoon | Fight | Claws, dodge, slingshot |
| 3 | Hot Wheels | Steal and escape | Driving, wanted system |
| 4 | Quiet Paws | Stealth | Crouching, hiding in boxes, takedowns |
| 5 | Casing the Joint | Choose | Quiet or loud plan, crew, rooftop photo |
| 6 | Withdrawal Symptoms | Heist and getaway | Everything; then the choice over the deed |

Side content: one street race, one rooftop trial, milk rounds, 20 hidden sardines.

### Systems

- Movement: coyote time, jump buffering, climb with stamina, vault, pounce, dodge, sneak
- Cats: Biscuit, Duchess, Shadow, Tank, Miso, Pharaoh, with different stats and abilities
- Weapons: claws, slingshot, hairball launcher, yarn grenade, laser pointer
- Vehicles: compact, muscle car, van, police car
- City: pedestrians who flee or report crimes, lane-following traffic, police with sight and search
- Time of day and weather
- HUD, minimap, map, pause, settings, three save slots, subtitles, rebinding, gamepad

## Left out of the demo

The other four neighbourhoods, boats, motorcycles, owned businesses, gang reputation, radio stations, fishing and the rhythm game.

## Technical approach

- C++ for systems, with no Blueprints. Missions, cats, vehicles and weapons are data.
- The world is built by C++ when the game starts. Models are generated in Blender from code, so everything can be rebuilt from source.
- Built, tested and packaged from the command line.
- Development PC: RTX 4060 Laptop, 16 GB of memory. Epic recommends 32 GB, so builds limit how many compile jobs run at once.
- Target: 60 fps at 1080p on that PC. In the 0.2.0 photo tour, 18 views ran at 60 to 96 fps at 1600 x 900. The slowest is the neon strip at night. 1080p has not been measured.

## Assets

Free assets are approved. Every one is recorded in `ASSETS.md` with its source, author and licence before it is committed.

- Accept: CC0, CC BY with credit, and Epic-licensed content whose terms allow it in a shipped game.
- Reject: non-commercial, no-derivatives, unclear licences, and anything using real brands or characters.
- This repository's remote is on GitHub. Assets whose licence forbids sharing the source files stay out of git, and the README says how to fetch them.
- Large binaries need Git LFS or a download step, decided before the first asset commit.

## Build order

Each phase is run and checked before the next begins.

1. **Feel**: project compiles and packages; one cat, camera and climbing in a test block
2. **District**: streets, rooftops, lighting, weather
3. **Life**: pedestrians, traffic, driving
4. **Trouble**: combat, crime, police
5. **Story**: six missions, cutscenes, both heist plans, both endings
6. **Shell**: menus, saves, settings, audio, gamepad
7. **Release check**: packaged build played start to finish, performance measured, bugs fixed

## Done means

The packaged game starts on Windows without the Unreal Editor. A new player can choose a cat, finish all six missions, reach either ending, save, quit and resume. Automated tests cover mission logic and saves. People still need to judge feel, difficulty, sound and controller support.

## Progress

All seven phases are built.

- **Animals:** 13 original animals on one skeleton, with 23 shared animations blended in C++.
- **District:** streets, shops, a market, a park, the seafront and pier, rooftop routes, five interiors, a day and night cycle, rain and 182 street lamps.
- **Life:** residents who stroll, react, flee and report crimes, lane-following traffic, and cars to drive, borrow and wreck.
- **Trouble:** claws, dodges and pounces, four gadgets, gangs, and police who search the last place they saw you. During the first mission the police stop at two paws.
- **Story:** six missions with staged scenes, filmed by a camera that looks for an angle showing whole characters with nothing in the way, a quiet and a loud heist, and two endings.
- **Shell:** menus, three save slots, settings, key changes, a list of controls that H shows or hides, gamepad, map, shop, street race, milk round, rooftop trial, 20 golden sardines, music and sound.

### New in 0.2.0

- **Art overhaul**, all free: animals with layered fur and more expressive faces, leafy trees, palms, grass, flowers and ivy, richer buildings, shop windows and interiors, a proper bank lobby and vault, rounder cars, soft smoke, sharper surfaces and warmer light. The animals and city are still generated by the scripts in `tools`.
- **Korean**, chosen under Language in Settings. It covers menus, subtitles, missions and controls. It is a rewrite in the voice of modern Korean online communities, not a literal translation. Its slang was researched in December 2026 and will date. Shop signs stay in English.
- **Scene cameras** that look for an angle showing whole characters with nothing in the way.
- **A list of controls** that H shows or hides.
- **Fixed:** two overlapping cars could stand on each other and climb into the sky, which could happen at the start of the street race. Scenes no longer begin with the cat pressed against a crate or among the dogs it has just knocked out.

### Planned for 0.3.0

- **Munji (먼지) and Leo (레오)**, two new cats who turn up all through the game and can be talked to. One is the main story character the player meets most often, and the other a helper who appears with alerts and tips, or they share both jobs. This means reworking the story, not only adding two models.
- **Munji** (she): a long-haired blue-grey cat with a white ruff and paws, a plumed tail, yellow-green eyes and a lopsided white muzzle. Needs longer fur than the present cats have.
- **Leo** (he): a sturdy brown tabby with black stripes and broken spots, a ringed tail, pale green eyes and an unimpressed stare.

### What was tested

A test bot played the whole story by each route with real key and mouse events, from the pier to the credits. Both runs used the packaged game, in Korean, and no line on the way was missing its translation. The bot finds its own way on foot, up walls and by car, and knows where everything is, so its 10 to 13 minutes is far shorter than a first play.

The other five self-tests in the README that check results also pass on the same code, with no failures. They cover movement, menus with keyboard, mouse and simulated gamepad, changing a key, the shop, gadgets, the race, the milk round, the rooftop trial, residents, traffic, police and the logic of both routes. The photographs were checked by eye.

Playing it this way found problems that the scripted tests had missed, all fixed: the cat could climb the invisible barrier at the edge of the map, a first mission could reach five paws, the slingshot lesson could run short of things to break, and the final fight was far harder than anything before it. In 0.2.0 it also found the climbing cars listed above. Its early 0.2.0 runs failed several more times through its own bad driving and key handling, which is fixed in the bot.

### What was not tested

- No person has judged the difficulty, the driving or the sound. Only the movement has been approved by a player.
- Gamepad input was simulated. No real controller has been used.
- No fluent speaker has read the Korean.
- It has only run on the development PC.
- The build steps in the README have not been followed on a second computer.

### Known issue

The packaged game exits with code 777003. Unreal's crash-watching thread fails in the last moments of closing, after the log has closed and everything is saved. No message appears and Windows records no crash. The cause has not been found.
