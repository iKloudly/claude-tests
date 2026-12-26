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
- Target: 60 fps at 1080p on that PC. The finished district averages 66 to 70 fps at 1600 x 900. 1080p has not been measured.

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
- **Story:** six missions with staged scenes, a quiet and a loud heist, and two endings.
- **Shell:** menus, three save slots, settings, key changes, gamepad, map, shop, street race, milk round, rooftop trial, 20 golden sardines, music and sound.

### What was tested

A test bot played the whole story by each route with real key and mouse events, from the pier to the credits. The quiet run used the packaged game. The bot finds its own way on foot, up walls and by car, and knows where everything is, so its 10 to 13 minutes is far shorter than a first play.

The other five self-tests in the README that check results also pass on the same code, with no failures. They cover movement, menus with keyboard, mouse and simulated gamepad, changing a key, the shop, gadgets, the race, the milk round, the rooftop trial, residents, traffic, police and the logic of both routes. The photographs were checked by eye.

Playing it this way found problems that the scripted tests had missed, all fixed: the cat could climb the invisible barrier at the edge of the map, a first mission could reach five paws, the slingshot lesson could run short of things to break, and the final fight was far harder than anything before it.

### What was not tested

- No person has judged the difficulty, the driving or the sound. Only the movement has been approved by a player.
- Gamepad input was simulated. No real controller has been used.
- It has only run on the development PC.
- The build steps in the README have not been followed on a second computer.

### Known issue

The packaged game exits with code 777003. Unreal's crash-watching thread fails in the last moments of closing, after the log has closed and everything is saved. No message appears and Windows records no crash. The cause has not been found.
