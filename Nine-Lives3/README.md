# Nine Lives 3: The Crown Sardine

A Windows cat crime comedy built in Unreal Engine 5.9. You are a stray who fell off a fish truck, and an alderman with a demolition permit has stolen the deed to your landlady's alley. Six missions, one open district, two ways to rob the bank and two endings.

This is a demo. [game-plan.md](game-plan.md) lists what is built, what was tested and what is not.

## Start and play

You need 64-bit Windows 10 or 11 and a DirectX 12 graphics card. You do not need Unreal Engine.

1. Download `NineLives3-Windows.zip` from the [release page](https://github.com/iKloudly/claude-tests/releases/tag/nine-lives-3-v0.2.0).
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
2. The models, textures and sounds are not stored in Git. If `Content\Animals`, `Content\City` or `Content\Audio` is missing, build them. This needs an internet connection for the textures, and Python for the first line:
   ```powershell
   python tools\fetch_textures.py
   & $Blender -b --python tools\make_animals.py -- "$PWD\Intermediate\Art" --export
   & $Blender -b --python tools\make_city.py -- "$PWD\Intermediate\City" "$PWD\Content\Data"
   & $Blender -b --python tools\make_audio.py -- "$PWD\Intermediate"
   & "$UE\Engine\Build\BatchFiles\Build.bat" NineLives3Editor Win64 Development "-Project=$Project" -WaitMutex
   foreach ($Part in 'animals', 'city', 'audio') {
     & "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $Project -run=pythonscript "-script=$PWD\tools\import_$Part.py" -unattended -nosplash -AllowCommandletRendering
   }
   ```
3. Package the game, which took about 5 minutes:
   ```powershell
   & "$UE\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$Project" -noP4 -platform=Win64 `
     -clientconfig=Development -build -cook -stage -pak -archive "-archivedirectory=$PWD\Releases" -unattended
   ```
4. Open `Releases\Windows\NineLives3.exe`.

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
| Use, talk, get in or out of a car | E | Y |
| Special ability | F | Right shoulder |
| Meow, or sound the horn | V | D-pad up |
| Drive | W and S, A and D to steer, Space for the handbrake | Triggers, left stick, A |
| Show or hide the list of controls | H | D-pad down |
| Map, pause | M, Esc | View, Menu |
| Skip a scene | Esc | Menu |

## What there is to do

- **Story:** follow the marker. A blue `!` means somebody wants to talk.
- **Olive's Rooms:** change cat, or nap until dawn or dusk. Each of the six cats has its own strengths and ability.
- **Milk Bar:** milk rounds, and Mabel's shop once the first two missions are done.
- **Garage:** a street race, once you own a car.
- **Olive's roof:** a rooftop trial.
- **Everywhere:** 20 golden sardines, cars to borrow, things to break, and police who come if somebody sees you do it. Break their line of sight to lose them.

## Saving

There are three save slots. The game saves after each mission, purchase, nap, sardine, side job and lost life, and when you leave to the title. A mission that is not finished starts again from its beginning. The downloaded game keeps saves in `%LOCALAPPDATA%\NineLives3\Saved\SaveGames`. A Development build that you package yourself keeps them in `Releases\Windows\NineLives3\Saved\SaveGames`, so deleting `Releases` deletes them.

## Self-tests

Add one of these to the packaged `.exe`, or to `UnrealEditor.exe` with the project and `-game`. Each one plays by itself, writes `NL3TEST` lines to the log and quits. None of them touches your saves or settings.

| Flag | What it covers |
|---|---|
| `-NLTest` | Walking, going indoors, climbing Olive's building, running the roofs |
| `-NLPlay` | Real key, mouse and gamepad events: menus, moving, changing a key, the shop, climbing the bank, the race, the milk round, the rooftop trial. `-Only=race` runs the steps whose name contains that word |
| `-NLPlay -Story` | Plays the story from the pier to the credits with real key events, on foot and by car. Add `-Loud` for the other route, or `-From=3` to start at the third mission. Takes up to 25 minutes |
| `-NLTown` | Residents, traffic, driving, fighting, police, abilities, menus |
| `-NLStory` | All six missions by the quiet route, with a picture of every line of every scene and a check that nobody is cut off or hidden. Add `-Loud` for the other route and ending. It jumps between objectives, so it proves the logic and not the difficulty |
| `-NLTour` | Photographs of 18 views, with the frame rate at each. `-Only=t16,t18` takes only those |

Add `-Korean` to any of them to run it in Korean. Lines without a translation are logged as `no Korean for`.
