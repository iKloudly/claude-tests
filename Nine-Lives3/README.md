# Nine Lives 3: The Crown Sardine

A Windows cat crime comedy built in Unreal Engine 5.9. You are a stray who fell off a fish truck, and an alderman with a demolition permit has stolen the deed to your landlady's alley. Munji, who never stops talking, and Leo, who rarely starts, help you get it back. Nine chapters, side quests, one open district, two ways to rob the bank and two endings.

This is a demo. [game-plan.md](game-plan.md) lists what is built, what was tested and what is not.

## Start and play

You need 64-bit Windows 10 or 11 and a DirectX 12 graphics card. You do not need Unreal Engine. There is no Mac or Linux version.

1. Download `NineLives3-Windows.zip` from the [release page](https://github.com/iKloudly/claude-tests/releases/tag/nine-lives-3-v0.4.0).
2. Right-click the zip, choose **Extract All**, and open the extracted folder. Do not run the game from inside the zip.
3. Double-click `NineLives3.exe`. Keep it with the files beside it, because the game needs them.
4. Choose **Play**, pick a slot and a cat, and follow the yellow marker.

The game is not code-signed, so Windows may say "Windows protected your PC". Choose **More info**, then **Run anyway**. The first start can take a while.

To stop, press Esc and choose **Save and leave to title**, then **Quit**.

It has only been run on one PC: a Ryzen 5 7535HS with an RTX 4060 Laptop and 16 GB of memory. If it runs slowly on yours, lower **Graphics** in **Settings**.

## Build it yourself

This is for developers. You need Windows, about 60 GB of free space, and:

- Unreal Engine 5.9, installed from the Epic Games Launcher with a free Epic account
- Visual Studio Build Tools 2022 (17.14 or newer) with the C++ workload and the Windows 11 SDK
- Blender 4.5

1. Open PowerShell in this folder and set these, which the other steps use:
   ```powershell
   $UE = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds').'5.9'
   $Project = "$PWD\NineLives3.uproject"
   $Blender = "C:\Program Files\Blender Foundation\Blender 4.5\blender.exe"
   ```
2. The models, textures and sounds are not stored in Git. If `Content\Animals`, `Content\City` or `Content\Audio` is missing, build them. This needs an internet connection for the textures and sounds (about 250 MB), and Python and FFmpeg for the first two lines:
   ```powershell
   python tools\fetch_textures.py
   python tools\fetch_sounds.py
   & $Blender -b --python tools\make_animals.py -- "$PWD\Intermediate\Art" --export
   & $Blender -b --python tools\make_textures.py -- "$PWD\Intermediate\Textures"
   & $Blender -b --python tools\make_city.py -- "$PWD\Intermediate\City" "$PWD\Content\Data"
   & $Blender -b --python tools\make_room_models.py -- "$PWD\Intermediate\Rooms\out" "$PWD\Content\Data"
   python tools\make_room_art.py
   & $Blender -b --python tools\make_audio.py -- "$PWD\Intermediate"
   & "$UE\Engine\Build\BatchFiles\Build.bat" NineLives3Editor Win64 Development "-Project=$Project" -WaitMutex
   foreach ($Part in 'animals', 'fx', 'city', 'rooms', 'sky', 'audio') {
     & "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $Project -run=pythonscript "-script=$PWD\tools\import_$Part.py" -unattended -nosplash -AllowCommandletRendering
   }
   ```
3. Optional: the detailed shopfronts, fire escapes, rooftop machinery, kitchen and cars come from free packs on [Fab](https://www.fab.com) that this repo may not contain. Without them the game uses its own plainer models. To use them, add the packs listed in [ASSETS.md](ASSETS.md) to a project, copy their folders into `Content`, and run the same command as in step 2 with `fit_packs.py`, then `list_packs.py`. The second one tells the packager which models are used, so run it again whenever `dress.json`, `scatter.json` or `rooms.json` changes.
4. Package the game, which took about 5 minutes:
   ```powershell
   & "$UE\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$Project" -noP4 -platform=Win64 `
     -clientconfig=Development -build -cook -stage -pak -archive "-archivedirectory=$PWD\Releases" -unattended
   ```
5. Open `Releases\Windows\NineLives3.exe`.

Opening `NineLives3.uproject` starts the Unreal Editor instead, with a black, empty level. That is normal, because the game builds its world when it starts. Press the green Play button (Alt+P) to play it there. To play, always open the `.exe` inside `Releases\Windows`.

These steps have not been tried on a second computer.

## Controls

To play in Korean, choose **Settings > Language** and press the right arrow. It changes menus, subtitles, missions and controls. Shop signs stay in English.

Keyboard controls can be changed in **Settings > Controls**. The gamepad layout is fixed.

| Action | Keyboard and mouse | Gamepad |
|---|---|---|
| Move, look | WASD, mouse | Sticks |
| Sprint | Shift | Left stick click |
| Sneak, or let go of a wall | Ctrl | Left shoulder |
| Jump | Space | A |
| Climb | Jump at a wall and hold W | Jump at a wall and push forward |
| Leap off a wall | Space | A |
| Claw. Pounce at speed | Left click | X |
| Dodge | C | B |
| Aim, then fire a gadget | Right click, then left click | Left trigger, then right trigger |
| Next gadget, or pick one | Q or mouse wheel, 1 to 4 | D-pad right |
| Use, talk, get in or out of a car. Works on everyone | E | Y |
| In a conversation: finish the line, then go on | Left click or E | A |
| In a conversation: back one line | Q or right click | B |
| In a conversation: everything said so far | L | View |
| Bag | Tab | Right stick click |
| In a shop: buy for the bag, or use it now | Enter, F | A, X |
| Change the radio, in a car | R | D-pad right |
| Special ability | F | Right shoulder |
| Meow, or sound the horn | V | D-pad up |
| Drive | W and S, A and D to steer, Space for the handbrake | Triggers, left stick, A |
| Show or hide the list of controls | H | D-pad down |
| Quest list | J | D-pad left |
| Take a photo | P, then click. F changes the colour style, Esc finishes | From the pause menu, then A. X changes the colour style |
| Map, pause | M, Esc | View, Menu |
| Skip a scene | Esc | Menu |

## What there is to do

- **Story:** follow the marker. A blue `!` means somebody wants to talk.
- **Side quests:** a `?` marks a neighbour who needs something. The quest list shows them all, and lets you choose what the marker follows.
- **Munji and Leo:** Munji walks with you, and Leo gives advice by radio. You can pet them both.
- **Talk to anyone:** press E near any cat, dog, mouse or raccoon. What they say depends on the hour, the weather, your clothes and what you did lately.
- **Use things:** vending machines, benches, bins, doorbells, phones, the fountain, the pier telescope and more.
- **Shops:** every item says what it does, how long it lasts and where it goes. Besides Mabel's, the cafe and the clothes rack there is a claw and gadget smith and a furniture stall on the market, a music stall in the park, and a night market on the beach after dark.
- **Bag:** food for later, ammunition, fish and presents.
- **Parcels:** a delivery round from the office on the corner.
- **Bus stops:** six of them, with free rides between the ones you have found.
- **Clothes:** Mochi's clothes rack outside the pink hotel sells hats, glasses, scarves and more. Everything shows on the cat, and passers-by have opinions.
- **Neighbours:** eight cats with their own spots in town. Talk to them often enough and they become friends. After a chat you can give them something you fished up, and each has a favourite. Some of them go out in the evening.
- **Olive's Rooms:** change cat, or nap until dawn or dusk. Each of the six cats has its own strengths and ability.
- **Milk Bar:** milk rounds, Mabel's shop once the first two missions are done, and a cafe whose coffee, matcha latte and tteokbokki each help for three minutes.
- **Garage:** once you own a car, a street race, a taxi shift with three talkative passengers, eight colours of paint, and a faster engine or tougher body.
- **Driving help**, in **Settings**: Easy, Normal or Sporty. A damaged car smokes and warns you. When it breaks down, Wrench phones and offers to bring it, or you fetch it at the garage.
- **Reduce flashes**, in **Settings**, for fights and lightning.
- **Gentle mode**, in **Settings**: fights hurt less and timers run longer.
- **Travel album**, in the pause menu: ten holidays to stage around town. Take a photo in the right place, at the right time and in the right hat, and it goes in the album.
- **Photo styles:** warm film, old print, black and white, winter and neon, in photo mode.
- **Motion blur**, camera shake and the action camera can each be turned off in **Settings**.
- **Photos** are saved in `Documents\Nine Lives 3 Photos`.
- **Olive's roof:** yours to furnish, up the stairs inside. Nine things to buy, such as a deck, a barbecue, a record player and a telescope that points at the nearest golden sardine. Lie down on the deck and Munji and Leo join you. The rooftop trial starts up here too.
- **The pier:** fishing. Press E when something bites, then hold and let go of E to stay with the fish. There are nine things to catch, one of them very old and only out at night. Sell them at the market or give them away.
- **Nine Bit Arcade:** Sardine Drop, a cabinet that pays out tickets.
- **Street events:** a purse thief to chase, a stranger short of a bus fare, and Munji wanting a race.
- **Pockets:** sneak up behind a passer-by and press E. If somebody sees you, it is a crime.
- **Everywhere:** 20 golden sardines, cars to borrow, things to break, and police who come if somebody sees you do it. Break their line of sight to lose them.

## Saving

There are three save slots. The game saves after each mission, purchase, nap, sardine, side job and lost life, and when you leave to the title. A mission that is not finished starts again from its beginning. Version 0.3.0 has a new story and starts with empty slots. Saves from older versions stay on disk but are not used. The downloaded game keeps saves in `%LOCALAPPDATA%\NineLives3\Saved\SaveGames`. A Development build that you package yourself keeps them in `Releases\Windows\NineLives3\Saved\SaveGames`, so deleting `Releases` deletes them.

## Self-tests

Add one of these to the packaged `.exe`, or to `UnrealEditor.exe` with the project and `-game`. Each one plays by itself, writes `NL3TEST` lines to the log and quits. None of them touches your saves or settings.

| Flag | What it covers |
|---|---|
| `-NLTest` | Walking, going indoors, climbing Olive's building, running the roofs |
| `-NLPlay` | Real key, mouse and gamepad events: menus, moving, changing a key, the shop, the cafe, the workshop, the clothes rack, photo mode, climbing the bank, the race, a taxi shift, the milk round, the rooftop trial, the furnished roof, fishing, the arcade cabinet, the travel album, a present for a neighbour, a purse thief. `-Only=race` runs the steps whose name contains that word |
| `-NLPlay -Only=talk:` | Talks to residents, uses one of every thing in town and plays the hidden encounters. Likewise `goods:` for shops, bag, bus and parcels, `bodies:` for collision, `seat:` for the six cats in the car, `fight:` for fights and `sound:` for voices and music |
| `-NLPlay -Story` | Plays the story from the pier to the credits with real key events, on foot and by car. Add `-Loud` for the other route, or `-From=3` to start at the third mission. Takes up to 35 minutes |
| `-NLQuests` | Every side quest, with a picture of every line and the same camera check as `-NLStory` |
| `-NLTown` | Residents, traffic, driving, fighting, police, abilities, menus, and pictures of all six cats dressed up |
| `-NLStory` | All nine missions by the quiet route, with a picture of every line of every scene and a check that nobody is cut off or hidden. Add `-Loud` for the other route and ending. It jumps between objectives, so it proves the logic and not the difficulty |
| `-NLMenus` | Opens every menu and screen in both languages, photographs them and checks that no text runs off the edge |
| `-NLFaces` | Takes the small portraits of all animals again. It replaces the files in `Content/Data/Faces`. `-Who=Tofu,Tuna` takes only those |
| `-NLTour` | Photographs of 18 views, with the frame rate at each. `-Only=t16,t18` takes only those. `-NLPlain` leaves out the models from Fab, to compare. `-Look=file.txt` photographs your own views, one per line: name, camera x y z, target x y z, hour, rain from 0 to 1 |

Add `-Korean` to any of them to run it in Korean. Lines without a translation are logged as `no Korean for`.
