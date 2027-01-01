# Enhancement kit

Reusable prompt keywords for building this game with Claude Opus 5.6, collected on 2026-12-30. Pick a few for each task and paste them with the frame from "How to use it".

## What the research showed

- **There is no official keyword list.** Anthropic's guides for Opus 5.6 do not mention keywords. The lists online are what other people put in their prompts, mostly for browser games made with Opus 5.5.
- **Opus 5.6 keeps visual work simple unless it is asked for more.** Anthropic's own guide suggests adding a plain line such as "Make visuals look better." ([Anthropic, Opus 5.6 guide](https://platform.claude.com/docs/en/build-with-claude/prompt-engineering/prompting-claude-opus-5-6))
- **A keyword works when it names a technique and says where and how much.** "Rim light on the cats at dusk, thin and warm" gives something to build and check. "Realistic" does not.
- **Useful habits from the other guides,** which are opinions and not measurements: numbers over adjectives, describe the finish line, name the look you do *not* want, and make it look at its own pictures and fix what looks fake ([2600th field guide](https://2600th.github.io/game-with-ai-starter-pack/opus-5-5-creative-prompting-guide.html), [Kreelux](https://kreelux.com/resources/claude-opus-5-6-made-this)).

## How to use it

```text
Goal: <what a player should see or feel, in one sentence>
Where: <place, character or moment in the game>
Techniques: <3 to 6 keywords from this kit, each with where and how strong>
Look: warm, high-end animated film. Not: Roblox, Minecraft, plastic toys, flat colours, realistic fur.
Limits: Unreal Engine 5.9, free assets only, 60 fps at 1600x900 on an RTX 4060 Laptop, cat models and movement stay as they are.
Check: take pictures from the player's camera by day, dusk, night and rain. List everything that looks cheap, fix it, and repeat up to three times. Show me before and after.
Done when: <something you can see or count>
```

## Graphics: the first 12

All of these are in the game since 0.3.0. `game-plan.md` says where each one is used.

Procedural noise, normal map, texture map, PBR material, HDRI sky, soft shadows, planar reflection, subsurface scattering, particles, volumetric light, motion blur, colour grade.

## Graphics: 20 more

"Common" means that the word turned up in the prompts and projects found online. The others were chosen for this game's engine and look.

| # | Keyword | What it does | In the game now | Say it like this |
|---|---|---|---|---|
| 13 | Ambient occlusion (common) | Darkens corners and gaps, so things sit in the world | Yes, with Lumen | "Soft ambient occlusion where props meet the ground and under awnings" |
| 14 | Contact shadows | Thin, sharp shadow right under paws and small props | Sun and street lamps | "Contact shadows under paws, cups and pots so that nothing floats" |
| 15 | Global illumination | Light bounces and carries colour | Yes, Lumen | "Bounce light: the red awning tints the pavement below it" |
| 16 | Rim light (common) | Bright edge that lifts a character off the background | In scenes | "Thin warm rim light on the cats in scenes and at dusk" |
| 17 | Key, fill and back light | Film lighting for faces | Key and back light in scenes | "Light every conversation with a soft key, a cool fill and a back light" |
| 18 | Bloom (common) | Glow around bright things | Yes | "Bloom only on lamps, neon and magic, never on white walls" |
| 19 | Depth of field (common) | Blurs what is not important | Photo mode and close-ups | "Shallow depth of field in conversations, off while playing" |
| 20 | Filmic tone mapping | Keeps detail in bright and dark areas | Engine default | "Filmic tone curve, soft highlights, no crushed blacks at night" |
| 21 | Aerial perspective (common) | Far things turn paler and bluer | Yes, two layers of haze | "Aerial perspective in three layers: street, skyline, hills" |
| 22 | MegaLights | Many small lamps that all cast shadows | No. It needs hardware ray tracing and is still experimental in 5.9 | "Shadows from every street lamp and shop window at night" |
| 23 | Interior mapping | Rooms behind windows without building them | Yes | "Interior mapping with ten different rooms, some with a cat in them" |
| 24 | Decals | Posters, stains, leaves and paw prints on top of surfaces | Posters, chalk and paw prints, as thin models | "Decals for posters, chalk, paw prints and drips, never two alike in view" |
| 25 | Detail normal and triplanar mapping | Fine surface detail up close, without stretching | Detail normals within four metres. No triplanar | "Detail normals on walls and roads within three metres of the camera" |
| 26 | Wet surface and puddle ripples | Streets that shine and ripple in the rain | Yes | "Puddles in the low spots, with ripples and neon in them" |
| 27 | Dynamic wind | Leaves, awnings and flags move together | Leaves sway near the camera only, and light runs over all leaves and awnings | "One wind for trees, awnings, bunting and washing, stronger before rain" |
| 28 | Fresnel sheen | Soft light at the edge of cloth and fur | Yes, on fur | "Velvet sheen on cushions and awnings" |
| 29 | Eye catchlights | A small bright spot that makes eyes look alive | Partly | "Two catchlights in every eye and pupils that widen in the dark" |
| 30 | Bevelled edges | No knife-sharp corners, so edges catch light | Buildings, not every prop | "Bevel every edge a player can stand next to" |
| 31 | Silhouette and value test | Shapes stay readable in black and white | No | "Squint test: the player reads first, then the goal, then the street" |
| 32 | Set dressing and environmental storytelling | Props that show who lives there | Partly | "Each doorway tells one small joke about its owner" |

## Action scenes

| Keyword | What it does | Say it like this |
|---|---|---|
| Hit stop | Everything freezes for a moment on contact | "Hit stop: 3 frames for a light hit, 8 for a critical, 14 for the last blow" |
| Impact frame | One or two frames in two flat colours | "Two-tone impact frame on the last blow only" |
| Smear frame | The paw stretches along its path | "One-frame smear on the claws" |
| Focus lines | Lines that point at the hit | "Focus lines around the edge of the screen on criticals" |
| Slash trail | A drawn arc behind the claws | "Inked slash trail, thick to thin, gone in 0.2 s" |
| Afterimage | Coloured copies left by a dodge | "Three fading afterimages on a perfect dodge" |
| Speed ramp | Slow, then fast, instead of only slow | "Speed ramp: 0.15x for 0.25 s, then snap back" |
| Perfect dodge window | The world slows after a well-timed dodge | "Perfect dodge slows the enemy, not the player, for 1 s" |
| Crash zoom, whip pan, tilted camera | Anime camera moves | "Crash zoom to the face, whip pan to the target, 12-degree tilt" |
| Anticipation and follow-through | A wind-up before and a settle after | "Readable wind-up on every enemy attack" |
| Telegraph | Shows what is about to happen | "A glint and a sound 0.4 s before a heavy attack" |
| Launch and juggle | Enemies fly and can be hit again | "The third hit launches, one air hit allowed" |
| Finisher | A staged last blow | "Three finishers, chosen by where the enemy stands" |
| Hand-drawn sound words | Comic lettering in the world | "퍽, 냥, 휙 in brush lettering at the hit point" |
| Trauma shake | Shake that adds up and dies away | "Trauma-based shake, on its own layer, never over 0.3 s" |
| Layered impact sound | Click, body and low thump together | "Three layers for each hit, and never the same one twice" |

**Safety:** never more than three flashes in a second, and a "Reduce flashes" setting. Fast full-screen flashes can trigger seizures ([anime-impact notes](https://github.com/Jasbenben/anime-impact)). Action camera stays optional.

## Bodies, seats and touch

| Keyword | Say it like this |
|---|---|
| Compound collision | "Head, chest and hips each push away from walls. No part of a character may enter an object" |
| Depenetration | "Two characters that overlap slide apart within 0.3 s, without a jump" |
| Seat socket and pelvis alignment | "Hips on the seat cushion, measured in centimetres, for all six cats" |
| Two-bone IK | "Front paws on the wheel, following it as it turns. Back paws on the floor" |
| Secondary motion | "Lean into corners, ears and tail follow late, a bounce over kerbs" |
| Foot IK and look-at | "Paws meet stairs and kerbs. Heads turn to whoever is talking" |

## Driving

Speed-sensitive steering, countersteer assist, corner braking assist, grip and slide curve, coyote kerb (forgiving kerbs), look-ahead camera, damage states (smoke, sparks, limp), recovery prompt.

Say it like this: "Forgiving arcade handling: a new player can drive three blocks without a crash. Speed-sensitive steering, light braking when turning hard, and countersteer assist, each with a strength setting."

## Sound and music

| Keyword | Say it like this |
|---|---|
| Round robin with pitch variation | "At least eight takes for each voice, never the same twice in a row, pitch within 6 percent" |
| Voice bank by character | "Every named cat has their own voice: pitch, length and mood" |
| Barks by mood | "Greeting, question, annoyed, scared, happy, asleep" |
| Horizontal resequencing | "Change the piece at the end of a bar, by place, hour and weather" |
| Vertical layering | "Drums join during a chase, strings at night" |
| Diegetic music | "Music from the bard, the record shop and car radios, with distance" |
| Ducking | "Music drops under dialogue and comes back slowly" |

## Menus and text

Information scent (say what a thing does before it is bought), item card with picture, effect, duration and where it goes, before and after numbers, confirmation with a sound and a line from the shopkeeper, dialogue log, balanced line breaks at phrase ends, readable backdrop behind every text.

## Sources

[Anthropic: prompting best practices](https://platform.claude.com/docs/en/build-with-claude/prompt-engineering/claude-prompting-best-practices), [Anthropic: Opus 5.6](https://platform.claude.com/docs/en/build-with-claude/prompt-engineering/prompting-claude-opus-5-6), [2600th field guide](https://2600th.github.io/game-with-ai-starter-pack/opus-5-5-creative-prompting-guide.html), [Kreelux](https://kreelux.com/resources/claude-opus-5-6-made-this), [omo.space game prompts](https://omo.space/blog-opus-5-5-game-prompts), [63 example prompts](https://github.com/TripoGrowthLab/awesome-opus-5-5-prompts), [impact frames for games](https://particlefx.studio/guides/anime-impact-frame), [Unreal 5.9 rendering](https://irendering.net/unreal-engine-5-9-rendering/), [steering by speed](https://gamedeveloper.com/design/implementing-racing-games-an-intro-to-different-approaches-and-their-game-design-trade-offs), [adaptive music](https://www.gamedeveloper.com/game-platforms/hybrid-horizontal-vertical-structure-for-game-music-composers-from-spyder-to-sackboy-gdc-2021-), [W3C Korean text layout](https://www.w3.org/TR/klreq/). Frame counts and other numbers in the tables are starting values for this game, not from these sources.
