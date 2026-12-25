# NINE LIVES: an open-world 3D cat crime-comedy

## Your role
You are the lead developer, designer, and technical artist. Build a playable,
polished third-person open-world game in which the player is a cat. Work in the
phases below. Run and test the game yourself after every phase. No placeholder
buttons, dead menu items, or "coming soon" features.

## Vision
Neon-soaked, sun-bleached Port Clawdia is run by rival animal gangs. You are a
stray with nothing but attitude. Climb from alley cat to kingpin through heists,
hustles, car chases, and property damage. The tone is satirical crime drama
played completely straight, except everyone is an animal.

Pillars:
1. Being a cat matters: climbing, pouncing, squeezing through gaps, and knocking
   things over are core mechanics, not cosmetics.
2. The city reacts: NPCs, traffic, and police respond believably to the player.
3. Always something to do: a distraction within 20 seconds in any direction.

All names, characters, brands, maps, music, and art must be original. Do not copy
Grand Theft Auto's assets, characters, logos, locations, or UI artwork.

## Technology
- TypeScript, Three.js, Rapier physics, and Vite. No Unity, Unreal, or Godot.
- Procedural geometry, textures, animation, and Web Audio sound. No external
  assets unless I approve them.
- Modular code: separate systems for input, physics, AI, missions, UI, audio,
  and saves. Keep tuning values and mission content in data files.
- Runs in desktop Chrome first. Package with Electron in the final phase.

## Art direction
- Stylized low-poly with strong silhouettes, not photorealism.
- Palette: coral, teal, hot pink, and warm gold; deep indigo at night.
- Dynamic sun and shadows, bloom, fog, wet-road reflections, and neon signs.
- Cats need real character: ear, tail, whisker, and eye movement; a smooth
  walk, trot, and sprint; squash and stretch on jumps and landings.

## Character selection
Show a rotating 3D preview, name, bio, and stat bars. Playable cats:

| Cat | Breed | Strength | Weakness | Special ability |
|---|---|---|---|---|
| Biscuit | Orange tabby | Balanced, lucky | No specialty | Zoomies: speed burst |
| Duchess | Persian | Charm, better prices | Slow climbing | Hypnotic Purr: calms NPCs |
| Shadow | Black cat | Stealth | Low health | Vanish: breaks line of sight |
| Tank | Maine Coon | Health, melee | Large, loud | Ground Pound: area knockback |
| Miso | Siamese | Driving | Weak melee | Yowl: stuns nearby enemies |
| Pharaoh | Sphynx | Climbing, agility | Weak in rain | Wall Run |

Allow customization of fur color, pattern, eye color, collar, hat, glasses, and
outfit. Customization must be visible in gameplay.

## Controls
Support keyboard/mouse and gamepad, with full rebinding.
- WASD move, mouse camera, Shift sprint, Space jump, Ctrl crouch
- E interact, F enter/exit vehicle, Q special ability
- Left click attack or fire, right click aim, Tab weapon wheel
- M map, P phone, V meow, Esc pause

Movement must feel responsive: include coyote time, jump buffering, acceleration
curves, and a camera that avoids clipping. Cats land on their feet, and fall
damage applies only from extreme heights.

## World
A continuous map with no loading screens, about 1.5 km x 1.5 km:
1. **Neon Strip**: beachfront, clubs, hotels, and a pier
2. **Downtown**: skyscrapers, a bank, and rooftop routes
3. **The Litterbox**: dense alleys, markets, and the starting area
4. **Catnip Heights**: mansions, pools, and guard dogs
5. **Fishbone Docks**: cranes, containers, and smugglers
6. **The Mangroves**: swamp, airboats, and hidden shacks

Include a 24-minute day/night cycle, clear/rain/storm/fog weather, working
traffic lights, and at least 10 enterable interiors, including a safehouse, shop,
garage, nightclub, and bank.

## Cat interactions
- Climb fences, trees, drainpipes, and balconies
- Knock objects off surfaces, with a cumulative damage counter
- Scratch furniture, hide in boxes, and squeeze through vents
- Nap to pass time and save
- Pounce on birds, rats, and laser dots
- Meow, hiss, or purr at NPCs to beg, intimidate, or charm
- Pickpocket, rob shops, pet dogs (risky), dance, and take selfies

## Vehicles
At least 8 distinct vehicles: compact, sports car, muscle car, van, motorcycle,
police car, speedboat, and airboat. Each has its own handling, mass, sound, and
damage model. Include carjacking, drifting, horns, original radio stations,
visible deformation, smoke, fire, explosions, repairs, and repainting.

## Combat
- Melee: claw combo, pounce, dodge, and stealth takedown
- Comic weapons: hairball launcher, yarn grenade, tuna bazooka, laser pointer
  (distracts enemies), dart pistol, and slingshot
- Soft lock-on, cover, hit reactions, ragdolls, and ammo
- Cartoon violence only, with no gore. Defeated characters see stars.
- On defeat, lose one of nine lives and respawn at the vet with a fee. Losing all
  nine costs more money and resets the counter; it never deletes the save.

## NPCs and police
- Animal pedestrians with daily routines, personalities, and spoken-style barks
- Reactions to danger: flee, film, fight back, or call the police
- Traffic that follows lanes, stops at lights, and avoids obstacles
- Three gangs with territories and reputation: the Alley Kings (cats), the
  Kennel (dogs), and the Trash Syndicate (raccoons)
- Five-paw wanted system: crimes need witnesses. It escalates from foot patrol to
  cars, roadblocks, SWAT dogs, and a helicopter. Escape by breaking line of
  sight, leaving the search area, changing outfits, or repainting the vehicle.

## Story and activities
Write an original three-act story with 12 main missions, clear motives, a
betrayal, and two endings. Vary the objectives: chase, stealth, heist, escort,
infiltration, boss fight, and escape. No two consecutive missions may share a
core objective. Include checkpoints, skippable cutscenes, and gold-medal goals.

Major set piece: a multi-stage bank heist with a choice of stealth or loud
approach, crew selection, preparation missions, and a getaway.

Side content: 10 side missions, street races, taxi work, deliveries, rooftop
parkour trials, fishing, a rhythm game, random street events, and 50 collectibles.

## Economy and progression
- Money from missions, robberies, activities, and owned businesses
- Purchasable safehouses, vehicles, outfits, weapons, and 5 businesses
- Skills that improve with use: agility, stealth, driving, combat, and charm
- Costs balanced so players always have an affordable next goal

## Interface and audio
- HUD: rotating minimap, health, stamina, nine lives, money, wanted paws, weapon,
  and objective. It fades when unused.
- Full map with waypoints and road-based GPS routing
- Phone with contacts, missions, camera, map, and a parody social feed
- Main menu, character select, pause, settings, saves, stats, and credits
- Procedural music that shifts between exploration, chase, and combat
- Positional effects for engines, weather, crowds, footsteps, purrs, and meows

## Accessibility and settings
Graphics presets, resolution scale, shadows, draw distance, FPS cap, field of
view, separate volume sliders, sensitivity, subtitles, colorblind modes, reduced
camera shake, hold/toggle options, and difficulty levels.

## Technical targets
- 60 FPS at 1080p on a mid-range gaming PC; 30+ FPS on integrated graphics at Low
- Initial load under 10 seconds
- Use chunk streaming, instancing, LODs, culling, object pooling, and simplified
  distant AI
- Three save slots, autosave, versioned saves, and corruption recovery
- No memory growth during a 30-minute session and no uncaught console errors

## Build phases
Finish and verify each phase before starting the next:
1. **Feel**: one cat, camera, climbing, and a small test block
2. **City**: streaming map, day/night, weather, and collision
3. **Life**: pedestrians, traffic, and vehicles
4. **Chaos**: combat, crime, and the wanted system
5. **Vertical slice**: all six cats, HUD, menus, saves, audio, and 3 missions
6. **Content**: full story, side activities, economy, and interiors
7. **Polish**: balance, optimization, accessibility, and bug fixing
8. **Release**: Electron build, achievements, cloud-save-ready files, Steamworks
   integration points, and a store-page draft

After each phase: play through it with automated browser input, inspect
screenshots, measure FPS, fix what you find, commit, and report what works, what
doesn't, and what comes next. Never claim something works without testing it.

If scope must be cut, reduce the amount of content before reducing the quality of
movement, driving, or city reactions.

## Definition of done
A new player can choose a cat, learn the controls without outside help, freely
explore, steal a car, trigger and escape a police chase, complete the story, save,
quit, and resume without a game-breaking bug.

Start with Phase 1. Give me a short technical plan first, then build it.

---

# Build log

Everything above this line is the original plan, unchanged. Everything below was added while building.

## Technical plan, as built

- **City**: one seeded generator lays out streets, buildings, interiors, props and roofs. It is cut into 13 x 13 chunks that swap between full and simple detail as you move.
- **Movement**: a custom character controller with its own box collision, so climbing, vaulting, pouncing and landing are tuned by hand. Rapier only handles loose props and knocked-out bodies.
- **Animals**: each one is sculpted from distance fields, turned into a mesh, skinned to a skeleton, and walked with inverse kinematics. Player cats get layered fur.
- **Feel**: the frame step is smoothed, the drawn pose is eased separately from the physics, and the camera follows with a constant lag, so uneven frames do not show up as judder.
- **Look**: 12 surface textures (brick, asphalt, plaster and so on) are baked on the graphics card at start-up. Windows show furnished rooms behind the glass. Shadows use one wide map for the city, refreshed now and then, and one sharp map around the player. On top come baked sky visibility, height fog, leaf-card trees, real grass blades, ambient occlusion, bloom, light shafts and film-style tone mapping.
- **Frame pipeline**: the scene is drawn at a resolution that adapts several times a second, then rebuilt to full size over several frames, which also removes jagged edges.
- **No stutter**: every shader is built and drawn once behind the loading screen and kept alive afterwards. City blocks load one at a time, with shared corners and packed colours. Distant trees use light versions.
- **Sound**: every effect, voice, engine and radio station is synthesised in Web Audio.
- **Progression**: levels, perks, gear, stashes, lookouts and bounties live in `src/systems/rpg.ts`, with their numbers in `src/data/rpg.ts`.
- **Content**: missions, vehicles, weapons, cats and dialogue live in `src/data`.

## Phase status

| Phase | Status |
|---|---|
| 1 Movement and camera | Done |
| 2 City, day and night, weather | Done |
| 3 Vehicles and traffic | Done, 10 vehicles |
| 4 Combat, police, gangs | Done |
| 5 Story | Done, 12 missions, both endings, quiet and loud heist |
| 6 Side content and economy | Done, 10 side jobs, 4 races, taxi, deliveries, 3 roof trials, fishing, rhythm, street events, 50 sardines, 5 businesses |
| 7 Interface, saves, accessibility | Done, redesigned with one icon set |
| Added: progression | Done, 25 levels, 16 perks, 4 gear slots in 5 rarities, 40 stashes, 8 lookouts with fast travel, 8 bounty bosses, gliding and a second jump |
| 8 Release | Partly done: see the open list |

## Measured

Intel UHD integrated graphics, Chromium, 1280 x 720, street level with traffic and crowds.

| Preset | Dry day, before | Dry day, now | Wet night, before | Wet night, now |
|---|---|---|---|---|
| Low | 47 fps | 60 fps | 45 fps | 50 fps |
| Medium | 41 fps | 51 fps | 37 fps | 41 fps |
| High | 33 fps | 46 fps | 25 fps | 35 fps |

"Before" is the first release and "now" is the rebuilt renderer. Now includes adaptive resolution, which on this chip mostly sits at its lowest setting. Repeat runs differ by about 5 fps.

Frame pacing while moving, Medium preset (`tools/t_hitch.mjs`):

| | Average, before | Average, now | Worst frame, before | Worst frame, now |
|---|---|---|---|---|
| Sprinting | 31 fps | 45 fps | 149 ms | 39 ms |
| Driving | 30 fps | 44 fps | 128 ms | 100 ms |
| Walking in rain | 35 fps | 41 fps | 89 ms | 84 ms |

Start-up takes about 10 seconds in a browser that has never opened the game. The download is about 1.1 MB compressed. The 60 fps goal is for mid-range graphics cards and has not been measured on one.

## How it was tested

- A bot played all 22 missions through the real mission engine. It teleports between objectives, so it proves the logic, not the travel or the difficulty.
- Climbing was simulated with held keys on 36 buildings and on the finale tower. 33 of the 36 succeed; the other three run out of stamina on awkward facades, the same three as in the first release.
- `tools/t_rpg.mjs` checks stashes, gear, levels, perks, lookouts, fast travel, gliding, bounties and upgrading an old save.
- Scripted browser runs covered driving, a four-paw chase, checkpoint retry, races, taxi, deliveries, trials, shops, map, phone, rebinding, saving, a corrupted save, knock-out, losing all nine lives, fishing and napping.
- A soak run of about four simulated minutes checked traffic flow and memory.
- The production build was started and checked. The Electron shell was checked in the first release and not again since the renderer changed.
- Firefox 132 was started without a graphics card: it boots, plays and logs no errors.

## Bugs found and fixed by testing

- The finale tower could not be climbed, because hanging on a wall never restored stamina.
- Awnings and ledges trapped a climbing cat. There is now a vault over them.
- A crash when a knocked-out body expired in the physics engine.
- One bad pixel could turn the whole screen black through bloom.
- Mission cars could spawn inside buildings.
- Fishing could neither be won nor left, because the pier's own prompt swallowed the key presses.
- Car wheels were never sent to the graphics card, so they did not follow the cars.
- Shaders were thrown away with the last pedestrian of a kind and rebuilt with the next one, which froze the game for up to a second.
- Changing the graphics preset rebuilt every shader.
- A thin bright line flickered along the horizon on shop windows, from a division by zero.

## Open

- No person has played it start to finish. Difficulty, mission timing and medal times need a human pass.
- Gamepad support is written but has not been tried with a real controller.
- Sound levels were measured, but nobody has listened to the mix.
- Tested in Chromium. Firefox has only had the short check above, and Safari is untested.
- On integrated graphics, Medium and High stay below 60 fps, and loading a new part of town can still cost a single slow frame.
- The bot sometimes gets spotted in mission 5 (stealth), so it passes on some runs and not on others.
- `npm run package` is set up but has not been run. Steamworks calls are marked in `desktop/main.cjs` and need an app id.
