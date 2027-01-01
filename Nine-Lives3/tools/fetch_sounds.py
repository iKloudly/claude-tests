"""Downloads the animal and background recordings that make_voices.py cuts up. Usage: python fetch_sounds.py [folder]

Everything is CC0 or public domain, as stated on each item's own page:
    archive.org   https://archive.org/details/<item>   The USC film school's tapes (collection usc-sound-effect-archive),
                  Nicholas Judy's "Designer's Choice" collection, and one cat owner's upload
    Wikimedia Commons   https://commons.wikimedia.org/wiki/File:<file>
Each file is checked against its SHA-256, so a changed or cut-off download stops the script.
"""
import hashlib
import json
import os
import sys
import time
import urllib.parse
import urllib.request

RED, GOLD, SSE, TDC = "Red_Library_Animals_Dogs", "GOLD_TAPE_12_Animals", "SSE_Library_ANIMALS", "Designers-Choice-Collection-Animals"
PHONE = "ANIMALS/CAT DOMESTIC/ANMLCat-Samsung Galaxy Smartphone, "
ARCHIVE = {  # Our name: the item, the file in it
    "DogRising": (RED, "R01-11-Dog Barking Increasing Intensity.wav"),
    "DogWhimper": (RED, "R01-13-Dog Whimpering.wav"),
    "DogLowWhine": (RED, "R01-16-Low Bark and Whine.wav"),
    "DogFerocious": (RED, "R01-17-Ferocious Barks and Growls.wav"),
    "DogPant": (RED, "R01-19-Dog Panting.wav"),
    "DogVerySmall": (RED, "R01-20-Very Small Dog Barking.wav"),
    "DogPlay": (RED, "R01-50-Dog Playing.wav"),
    "DogLarge": (RED, "R01-52-Large Dog Barking.wav"),
    "DogMedium": (RED, "R01-53-Medium-Sized Dog Barking.wav"),
    "DogSingle": (RED, "R01-62-Single Dog Barks.wav"),
    "DogSnarl": (RED, "R01-63-Dog Snarling and Attacking.wav"),
    "DogPuppy": (RED, "R01-74-Puppy Barking and Howling.wav"),
    "DogGrowl": (RED, "R11-45-Growling Dog.wav"),
    "DogMedium2": (RED, "R29-50-Medium Dog Barks.wav"),
    "DogLarge2": (RED, "R29-51-Large Dog Barks.wav"),
    "DogSmall": (RED, "R29-52-Small Dog Barks.wav"),
    "DogTiny": (RED, "R29-57-Tiny Dog Barks.wav"),
    "DogHowl": (GOLD, "G12-13-Dog Howling.wav"),
    "DogWhineBark": (SSE, "DOG/ANMLDog_Dog whines & barks_CS_USC.wav"),
    "DogWhineSnarl": (SSE, "DOG/ANMLDog_Dog whines; whimpers; snarls_CS_USC.wav"),
    "CatMeows": (GOLD, "G12-36-Cat Meows.wav"),
    "CatGrowl": (GOLD, "G12-37-Cat Growl.wav"),
    "CatGrowls": (GOLD, "G12-38-Cat Growls.wav"),
    "CatAlley": (SSE, "CAT DOMESTIC/ANMLCat_Alley cat scuffles; yells; hits cans_CS_USC.wav"),
    "CatFight": (SSE, "CAT DOMESTIC/ANMLCat_Vicious alley cat fight_CS_USC.wav"),
    "CatSad": (TDC, PHONE + "CU_Sad Meows_The Designer's Choice_GNRL1.wav"),
    "CatYawn": (TDC, PHONE + "CU_Yawn_Nicholas Judy_TDC.wav"),
    "CatHiss": (TDC, "ANIMALS/CAT DOMESTIC/ANMLCat-Blue Snowball Microphone, CU_Hiss_Nicholas Judy_TDC.wav"),
    "CatJorge": ("JorgeTheCatMeowing", "Untitled3.mp3"),
    "MonkeySmall": ("Red_Library_Animals_Misc", "R02-02-Small Monkey.wav"),
    "Crickets": ("Red_Library_Animals_Misc", "R01-42-Night Time Crickets.wav"),
    "Gull": ("Red_Library_Animals_Birds", "R01-71-Close up Seagull.wav"),
    "GullsBeach": ("Red_Library_Animals_Birds", "R04-46-Seagulls at Beach.wav"),
    "SurfQuiet": ("GOLD_TAPE_53_54_Water", "G53-01-Quiet Surf.wav"),
    "Fountain": ("SSE_Library_WATER", "FOUNTAIN/WATRFoun_Water fountain; decorative; courtyard_CS_USC.wav"),
    "RainRoof2": ("Red_Library_Nature_Rain", "R22-26-Interior with Rain on Roof.wav"),
    "RainStreet": ("Designers-Choice-Collection-Rain", "RAIN/GENERAL/RAIN-Samsung Galaxy Smartphone, CU_Raining_Nicholas Judy_TDC.wav"),
    "Cafe": ("SSE_Library_AMBIENCE", "RESTAURANT & BAR/AMBRest_Cafe ambience; good walla_CS_USC.wav"),
}
COMMONS = {  # Our name: the file on Wikimedia Commons, and its path there
    "CatImpatient": ("GettingOutImpatient.ogg", "c/c0"),
    "CatPlead": ("Meow of a pleading cat.oga", "6/6b"),
    "CatTalk": ("NoTrip.ogg", "d/d1"),
    "CatSiamese": ("Meow of a Siamese cat - freemaster2.wav", "8/81"),
    "PurrBertie": ("Purring cat bertie.ogg", "6/69"),
    "PurrMysid": ("Purring cat.oga", "d/db"),
    "PurrWhiskers": ("Whiskers' purr edit.ogg", "7/72"),
}
SUMS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sounds.sha256.json")

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if any(a.startswith("-") for a in sys.argv[1:]):
    sys.exit(__doc__)
out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "Intermediate", "SoundSources")
os.makedirs(out, exist_ok=True)


def get(url):
    for wait in (5, 20, 60, 0):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "NineLivesSoundFetch/1.0 (open source game build script)"}), timeout=180) as reply:
                return reply.read()
        except OSError as problem:
            if not wait:
                raise
            print("waiting:", problem)
            time.sleep(wait)


sums = json.load(open(SUMS)) if os.path.exists(SUMS) else {}
jobs = {k: (os.path.splitext(f)[1], f"https://archive.org/download/{item}/{urllib.parse.quote(f)}") for k, (item, f) in ARCHIVE.items()}
jobs |= {k: (os.path.splitext(f)[1], f"https://upload.wikimedia.org/wikipedia/commons/{at}/{urllib.parse.quote(f.replace(' ', '_'))}") for k, (f, at) in COMMONS.items()}
for name, (ext, url) in jobs.items():
    path = os.path.join(out, name + ext)
    if not os.path.exists(path):
        data = get(url)
        have = hashlib.sha256(data).hexdigest()
        if sums.get(name, have) != have:
            sys.exit(f"{name} is not the file this script was written for: {url}")
        if name not in sums:
            print("new checksum", name, have)
            sums[name] = have
            json.dump(sums, open(SUMS, "w"), indent=1, sort_keys=True)
        with open(path, "wb") as f:
            f.write(data)
        print(name, len(data) // 1000, "kB", flush=True)
        time.sleep(1)
print("recordings ready in", out)
