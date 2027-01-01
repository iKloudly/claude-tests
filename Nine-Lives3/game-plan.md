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

### New in 0.3.0

It was not released on its own. 0.4.0 contains all of it.

- **Munji (먼지) and Leo (레오)**, two new cats who are in every chapter. Munji (she) is a long-haired blue-grey cat with a white ruff and paws and a lopsided white muzzle. She meets the player on the pier, tags along through the town and never stops talking. Leo (he) is a sturdy brown tabby with a ringed tail and an unimpressed stare. He naps around the district and warns the player over the radio. Both can be petted.
- **A new story of nine chapters.** Three are new: the Dust Bunny Detective Agency, Catnapped and The Longest Winter. The other six are rewritten around the two cats. Saves from before 0.3.0 cannot be continued, so everyone starts the new story from the beginning.
- **Korean rewritten** after a player found many lines stiff. The aim is what people would really say, with little slang, and ability names that say what they do.
- **Attacks in the air:** one pounce for each jump or fall. Repeated attacks used to keep the cat floating.
- **Fight and crash moments:** critical hits, a guaranteed critical after a perfect dodge, and a short slow-motion close-up for some of them, for the end of a fight and for hard crashes. They ease in and out, are kept apart so they stay rare, and can be turned off in Settings.
- **Street objects break.** The player's car and police cars can run over lamps, benches, hydrants, mailboxes, fences, parasols, planters, vending machines, stalls and dumpsters. Each one costs some speed and car health, a broken lamp goes dark and a broken hydrant sprays. They come back later, once nobody is near. Buildings, trees and palms still stand firm.
- **A new town.** 156 houses are put together from wall, window, roof and shop pieces, each with its own paint, height and roof, in place of a few repeated boxes. There are cobbles, paving, hedges, flower beds, market goods, boats and a harbour. The bank has a portico and clock tower. The rooms at Olive's, the milk bar, the bank, the garage and the arcade are new too. Free Fab packs add shopfronts, fire escapes, rooftop machinery, a kitchen and traffic. They stay out of this public repo.
- **The player's car** is a round-nosed roadster with chrome, cream seats and a folded roof. It stays open so that the cat can be seen driving.
- **New menus and screens**, with new fonts, icons and portraits.
- **Street life:** gulls that fly up, smoking chimneys, cats asleep on benches and shoppers with bags.
- **Light and materials.** What each technique does in the game:

| Technique | Where it is used |
|---|---|
| Procedural noise | Shadows of drifting clouds, wear and stains, wind in the leaves, how petals and fireflies wander |
| Normal, texture and roughness maps | Every wall, roof, road and floor |
| PBR materials | All surfaces, with clear coat on cars, rust on metal and water on wet streets |
| HDRI sky | Clouds from three photos, lit by the clock. The sky light takes its colour from them |
| Soft shadows | Sun, moon and lamps have a size, so shadows blur with distance |
| Planar reflection | The sea at the pier and beach mirrors the town. Off on the lowest graphics setting |
| Subsurface scattering | Marble, leaves, hedges, awnings and cloth |
| Particles | Rain and its rings, dust, smoke, spray, petals by day and fireflies by night |
| Volumetric light | Sun between the houses, halos round street lamps |
| Motion blur | Light on foot, stronger at speed, capped, and can be turned off |
| Colour grade | Its own look for every hour of the day, and five styles in photo mode |

- **Quest list and twenty side quests**, most of them small stories about the neighbours. Matcha and Latte's own story runs through eight of them, and they turn up in four more, up to a concert on the beach.
- **Clothes** that show on the cat: seven hats, two pairs of glasses and three things for the neck, fitted to all six cats. Mochi sells them from a rack, and trying one on is free.
- **Taxi shifts** in the player's car, with three passengers each.
- **Olive's roof to furnish, fishing, an arcade cabinet, street events and pickpocketing.** The roof, fishing, the cabinet, the purse thief, the stranger, Munji's race and pickpocketing pass their self-tests.
- **A travel album** with ten staged holidays that shows the player's own photos, **presents** for the neighbours, and evening spots for four of them. All of them pass their self-tests.
- **Eight more neighbours** to talk to, who become friends over time.
- **Cafe, workshop, photo mode and gentle mode.** Three treats with a short boost each. Eight car colours, three engine and three body upgrades.

### Things to do in town

Everything here is built, except that the letter still waits for its words. The aim is a cosy town with a lot to do and people worth talking to, as well as the crime. The list:

1. **Quest list and side quests.** One key opens a list of the story mission, open side quests and finished ones, and picks which one the marker follows. Side quests come from residents and are small stories with their own talk, not only errands. Munji and Leo have several of their own.
2. **Residents to talk to.** Named neighbours with daily habits, new things to say as the story moves on, and friendship that grows with talks, gifts and favours.
3. **Shops you walk into.** A clothes shop with hats, collars, glasses and scarves that show on the cat, a cafe whose food gives a short boost, and Wrench's garage for paint and engine upgrades.
4. **A home to decorate.** Furniture and toys for the player's room at Olive's, bought or won from quests. Munji and Leo use them.
5. **Repeatable jobs.** Taxi fares, parcel deliveries and small thefts, with pay that grows.
6. **Small games.** A playable cabinet in the arcade, and fishing on the pier.
7. **A livelier street.** Residents who sit at cafes, shop and react to what the player wears or drives, and chance events such as a purse thief to chase.

8. **A travel album.** Quests that send the player to find or stage holiday photos of faraway cities and beaches, which fill an album.
9. **A street concert** that a neighbour's songs build up to.
10. **Photo mode,** to pose with Munji, Leo and the neighbours and save the picture.
11. **A letter** to find after the last of Matcha and Latte's quests. Its words are still missing.
12. **A gentle setting** with easier fights, for players who are there for the story.

**Length:** 5 to 6 hours for a player who does most things. A rough budget: 2 hours for the story, 2 for about twenty side quests, and 1 to 2 for shops, jobs, small games and exploring. This has to come from new scenes and places, not from longer walks or repeated errands, and it has to be measured with a person playing.

**Order of work:** compile and test what is written, Olive's street in the new look, quest list and first side quests, shops and neighbours, the rest of the town, then the remaining activities. There is a playable build after each step.

The side quests are in `Content/Data/quests.json`, in both languages.

New dialogue is written in Korean first and then in English, so that the Korean reads as speech and not as a translation.

### 0.4.0: the town answers back

Asked for by the owner after playing 0.3.0. The keywords and prompts for each part are in [enhancement-kit.md](enhancement-kit.md).

**Status:** every part below is built except these:

- the letter, which waits for its words
- a check with a real gamepad
- MegaLights from the kit, which needs hardware ray tracing and is still experimental
- "A town that reacts" beyond what residents say, such as discounts for friends

What was tested is listed under "What was tested" below. The text describes the plan, so "today" means 0.3.0.

**1. Nothing passes through anything.** Cause: a cat's collision is one upright capsule, 27 cm around the middle, so the head and tail stick out of it. Munji and Leo ignore other characters completely.
- Head, chest and hips each keep out of walls, doors, props, cars and other characters, also when turning on the spot and against a wall.
- Cats step aside for each other and slide apart when they overlap. Munji and Leo give way, so that they never block a doorway.
- Every solid prop gets a collision shape that matches its outline. A test walks into each kind from eight sides.
- The camera fades whatever comes between it and the player.
- *Done when* no part of a character enters another object in that test, and climbing and movement still pass and feel the same.

**2. Text that reads well.** Cause: a line breaks wherever it runs out of room.
- Breaks prefer the end of a sentence, then a comma, then a phrase. No line starts with a leftover word, and lines have similar lengths. A line in the data can also set its own break.
- All dialogue, bubbles, goals and tips are checked in both languages.
- The goal keeps a dark panel behind it. On a bright roof it could not be read.

**3. Everybody talks, and some remember.**
- **E works on every cat, dog, mouse and raccoon** near you. Each kind of passer-by has greetings, gossip and complaints that fit the hour, the weather, your clothes, your car and the story so far. About 200 new lines, Korean first.
- **Things to use:** vending machines, fountain, benches, bins, doorbells, record player, telescope, public phone, piano, notice board, street food, cat flap. Each has a small result, and some have a rare one.
- **Small kindnesses that come back later:**

| Who | What you can do | What may come of it |
|---|---|---|
| Tin (깡통), who begs by the bank | Give coins or food on three different days | Joins the final fight with friends from the alley |
| Fiddle (띵까), a street musician | Tip, ask for a song, bring lost sheet music | Plays outside the bank and draws a guard away |
| The voice in the vending machine | Keep feeding it coins | A mouse lives in it and shows you a way in |
| A rookie police dog | Bring coffee on a night shift | Looks the other way, once |
| A lost kitten | Walk it home | Its family hides you during a chase |
| Pip, who fishes at night | Share a catch | Saves you if you fall in the sea during chapter eight |

- They are never announced. A page in the album shows the ones you found.

**4. Graphics.** The 20 new techniques in the kit, those with the most visible gain first: rim and scene lighting, contact shadows, decals, bevelled props, detail up close, aerial perspective, wind. Each is measured, and the game stays at 60 fps.
- The vending machine and other plain props are rebuilt to match the town.
- Petals and fireflies no longer turn into large blobs right in front of the camera.

**5. Voices.** Today there are three meows, one purr and two barks, all generated.
- At least 25 cat and 12 dog sounds, sorted by mood: greeting, question, annoyed, scared, happy, sleepy, plus chirps, trills, hisses, growls, whines and pants. Each named character has a voice of their own.
- Real recordings where the licence is CC0. OpenGameArt has some for cats and dogs, but it refuses automated downloads, so the owner would have to fetch those by hand. The rest is generated. Each one goes into `ASSETS.md`.

**6. Fights like an anime.**
- Hit stop, slash trails, smears, focus lines, afterimages, brush lettering and speed ramps. Impact frames only for the last blow.
- Three-hit combos with a launch, a real perfect dodge, readable enemy wind-ups and three finishers.
- The final fight is less punishing. It left the test bot with 3 and 20 of 110 health.
- Never more than three flashes in a second, a "Reduce flashes" setting, and Action camera stays optional.

**7. Back in conversations.** Q, the right mouse button or B on a gamepad goes back one line. L opens everything said in the scene. A click only moves on once the line has been fully shown.

**8. Shops worth visiting.**
- Each item has a card: picture, what it does, how long, how many you own, and where it goes. Food says "eaten now" and shows its timer. Gadgets go into the bag.
- **A bag** (Tab) with food to eat later, ammunition, fish, presents and clothes.
- **Mabel and the café** sell marbles, hairballs and refills. Today only one shop does.
- **New:** a claw and gadget smith with upgrades, a clothes shop with a mirror and full outfits, a music stall, a furniture shop and a night market that changes daily.
- Shopkeepers comment on what you buy, wear and can't afford.

**9. Music that follows you.** About 14 pieces instead of 5: day and night in each quarter, rain, dawn, café, arcade, beach, driving, two for fights and one for the final. Changes happen at the end of a bar, drums join in a chase, and car radios have stations. Generated or CC0.

**10. Sitting in the car properly.** Cause: every cat is placed at one fixed height with one pose, and nothing ties the hips to the seat or the paws to the wheel.
- Hips on the cushion for all six cats, front paws on the wheel as it turns, leaning in corners, ears and tail in the wind. Munji and Leo ride along.

**11. Easier driving.** Today the top speed is 85 km/h, or 106 with a boost, on streets 10 m wide.
- Top speed about 60, or 75 with a boost, softer acceleration, sharper steering at low speed, light braking in hard turns and help with catching slides. A setting offers Easy, Normal and Sporty.
- Streets 13 to 14 m wide and rounder corners. This moves every block, so it comes first, before anything is placed in the town.
- **Damage you can follow:** smoke, then a warning at a third of the health. When the car breaks down, Wrench calls, the map shows where to go, and there are two choices: walk to the garage for a free one, or pay to have it brought to you.

**Also recommended**
- **Neighbours who look different.** Several share one model. Their own markings, builds and accessories, shown to the owner as pictures first.
- **Parcel deliveries,** left over from 0.3.0.
- **The letter,** when its words are ready.
- **Quick travel** by bus stop, once a stop has been found.
- **Autosave sign,** and a short "where was I" when a save is loaded.
- **A town that reacts:** residents greet you by what you have done, and shops give friends a discount.
- **Controller check** with a real gamepad.

**Order of work**

| Step | What | Why then |
|---|---|---|
| 1 | Wider streets, driving, car seat, breakdown help | Moves the whole town |
| 2 | Collision for all characters and props | Everything placed later relies on it |
| 3 | Line breaks, back button, log, item cards, bag | Quick, and noticed in every minute of play |
| 4 | Talking to everyone, things to use, kindnesses | The largest part, mostly writing |
| 5 | Fights | |
| 6 | Voices and music | |
| 7 | Graphics, props, neighbours' looks | On the final layout |
| 8 | New shops, parcels, bus stops | |
| 9 | One test round and packaging | |

There is a playable build after steps 3, 5 and 9.

### Planned for after 0.4.0: a bigger map

Three new areas, one at a time, each with its own residents, side quests and shops.

### What was tested

**0.2.0:** a test bot played the whole story by both routes in the packaged game, in Korean, with real key and mouse events. All other self-tests passed on the same code.

**0.3.0:** the packaged game passes these, with no failures and no graphics crash:

- The test bot played the whole story by the loud route in English with real key and mouse events, from the pier to the credits, in 15 minutes. It was knocked out once.
- By the quiet route in Korean it played from the end of chapter 5 to the credits. Chapters 1 to 4 passed in an earlier development version.
- The scripted story by the quiet route and all 20 side quests, both in Korean, with a camera check of every shot.
- The town, driving and police, the photo tour (18 views at 62 to 96 fps at 1600 x 900), and movement without the models from Fab.

The menus in both languages, the jobs, shops and small games passed in the development version.

The bot found three faults in the game, all fixed: the sea wall closed off the entrance to the pier, the cat hung below stepped roofs until it fell, and police cars could see a cat on the garage roof through the open garage below.

**0.4.0.** The packaged game starts, and passes the town and driving test (52 fps on average) and the photo tour: 18 views at 47 to 72 fps at 1600 x 900, slower than the 62 to 96 of 0.3.0. In the development version:

- The town, wider streets, driving and police: no failures, 57 fps on average.
- All features with real key and mouse events, 135 checks: talking to residents, 16 kinds of things to use, the hidden encounters, shops, bag, bus, parcels, collision, the six cats in the car, fights, voices and music. Two failed at first. One was the test bot losing at the arcade cabinet. The other was a fault in the game: the cat got stuck below a gable that juts out over the wall. It now climbs around it.
- The test bot played the whole story by the quiet route in Korean with real key and mouse events, in 18 minutes and without being knocked out.
- All 20 side quests can be finished. The camera check flags 2 of 272 shots: a flower pot and a lamp post stand in front of somebody who can still be seen.
- The final fight leaves the test bot with 42 to 60 of 110 health. In 0.3.0 it was 3 and 20.

### What was not tested

- No person has judged the driving, the fights or the sound of 0.4.0.
- The loud route has not been played since 0.3.0. Neither have the menus been photographed again after the last changes to fights and sound.
- The smith's upgrades, "Reduce flashes" and the action camera being off have only been checked in the code.
- Gamepad input was simulated. No real controller has been used.
- No fluent speaker has read the new Korean.
- It has only run on the development PC.
- The build steps in the README have not been followed on a second computer.

### Known issue

The packaged game exits with code 777003. Unreal's crash-watching thread fails in the last moments of closing, after the log has closed and everything is saved. No message appears and Windows records no crash. The cause has not been found.
