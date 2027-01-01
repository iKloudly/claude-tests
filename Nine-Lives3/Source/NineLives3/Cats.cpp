#include "Cats.h"

const FCatKind CatKinds[6] = {
	{ TEXT("Biscuit"), TEXT("Orange tabby"), TEXT("One brain cell, nine lives, zero regrets. Fell off a fish truck and decided the city was his."),
		TEXT("Good at everything"), TEXT("Best at nothing"), TEXT("Zoomies"), TEXT("A wild burst of speed that never tires"), 1, 1, 1, 1, 1, 1, 14, 5 },
	{ TEXT("Duchess"), TEXT("Persian"), TEXT("Old money, new grudges. Her family lost everything at the poker table, and she intends to repossess it."),
		TEXT("Tougher, and calms a crowd"), TEXT("Slow climber"), TEXT("Hypnotic Purr"), TEXT("Calms everyone nearby, even the police"), .96f, .82f, 1.1f, .95f, 1, 1, 22, 6 },
	{ TEXT("Shadow"), TEXT("Black cat"), TEXT("You have crossed paths before. You just did not notice. That was the point."),
		TEXT("Hard to spot"), TEXT("Low health"), TEXT("Vanish"), TEXT("Melt into the dark for a few seconds"), 1.04f, 1.08f, .75f, 1, 1.7f, 1, 24, 6 },
	{ TEXT("Tank"), TEXT("Maine Coon"), TEXT("Bouncer, bodyguard, big softie. Sheds enough to knit a second, equally dangerous cat."),
		TEXT("Hits hard, shrugs it off"), TEXT("Easy to spot"), TEXT("Ground Pound"), TEXT("A shockwave that floors everything around you"), .92f, .9f, 1.5f, 1.4f, .7f, .95f, 12, .4f },
	{ TEXT("Miso"), TEXT("Siamese"), TEXT("Former getaway driver, current getaway driver. Has opinions, and will share all of them, loudly."),
		TEXT("Best behind the wheel"), TEXT("Soft claws"), TEXT("Yowl"), TEXT("A complaint so loud it stuns the street"), 1.02f, 1, .95f, .85f, 1, 1.25f, 16, .8f },
	{ TEXT("Pharaoh"), TEXT("Sphynx"), TEXT("Worshipped once. Would like that arrangement reinstated. Do not mention the sweater."),
		TEXT("Climbs like a rumour"), TEXT("Hates the rain"), TEXT("Wall Run"), TEXT("Sprint straight up any wall for free"), 1.05f, 1.25f, .85f, 1, 1.1f, 1, 14, 4.5f } };

const FGadgetKind GadgetKinds[4] = {
	{ TEXT("Slingshot"), TEXT("Quick, light and a little rude"), 30, .32f },
	{ TEXT("Hairball"), TEXT("Slow, heavy and deeply upsetting"), 8, .8f },
	{ TEXT("Yarn bomb"), TEXT("Bounces, then goes off. Stand back"), 4, 1.1f },
	{ TEXT("Laser pointer"), TEXT("Nobody can resist the red dot. Hold to aim"), 0, 0 } };

const FTreat Treats[] = {
	{ TEXT(""), TEXT(""), TEXT(""), 0 },
	{ TEXT("Iced americano. Never tired"), TEXT("Your paws won't get tired for a while"), TEXT("Iced americano"), 8 },
	{ TEXT("Matcha latte. Heals you up"), TEXT("You heal quickly, even in a fight"), TEXT("Matcha latte"), 10 },
	{ TEXT("Extra spicy tteokbokki. Hits harder"), TEXT("Your paws are on fire. So is your mouth"), TEXT("Spicy tteokbokki"), 12 } };

const TArray<FWear> Wears = {
	{ TEXT("Straw hat"), TEXT("HatStraw"), 0, 45 },
	{ TEXT("Red beret"), TEXT("HatBeret"), 0, 60 },
	{ TEXT("Birthday cone"), TEXT("HatParty"), 0, 30 },
	{ TEXT("Flower crown"), TEXT("HatFlowers"), 0, 90 },
	{ TEXT("A fish, worn as a hat"), TEXT("HatFish"), 0, 120 },
	{ TEXT("Top hat"), TEXT("HatTop"), 0, 180 },
	{ TEXT("Tiny crown"), TEXT("HatCrown"), 0, 400 },
	{ TEXT("Round glasses"), TEXT("GlassRound"), 1, 55 },
	{ TEXT("Sunglasses"), TEXT("GlassShade"), 1, 80 },
	{ TEXT("Striped scarf"), TEXT("NeckScarf"), 2, 50 },
	{ TEXT("Bow tie"), TEXT("NeckBow"), 2, 65 },
	{ TEXT("Big gold bell"), TEXT("NeckBell"), 2, 75 } };

const TArray<FPiece> Pieces = {
	{ TEXT("A cardboard box"), TEXT("CardBox"), 5, 975, 30, 0, 95, TEXT("Get in the box") },
	{ TEXT("Lettuce patch"), TEXT("RoofGarden"), 40, 120, 440, 0, 0, TEXT("") },
	{ TEXT("Fairy lights"), TEXT("RoofLights"), 80, 860, -330, 0, 0, TEXT("") },
	{ TEXT("Wooden deck, melon included"), TEXT("RoofDeck"), 90, 860, -330, 0, 190, TEXT("Lie down for an hour") },
	{ TEXT("Barbecue"), TEXT("RoofGrill"), 110, 640, -150, 0, 100, TEXT("Grill some fish") },
	{ TEXT("Record player"), TEXT("RoofRecord"), 130, 1015, -110, 0, 100, TEXT("Play or stop the record") },
	{ TEXT("Fish tank, for looking only"), TEXT("RoofTank"), 160, 440, 480, 0, 110, TEXT("Watch the fish") },
	{ TEXT("Telescope"), TEXT("RoofScope"), 180, 110, -480, 0, 110, TEXT("Look for something shiny") },
	{ TEXT("Cat tower"), TEXT("RoofTower"), 220, 980, 490, 0, 0, TEXT("") } };

const TArray<FCatch> Catches = {
	{ TEXT("Sardine"), TEXT("Not golden. Still delicious."), 26, 8, .20f, false },
	{ TEXT("Mackerel"), TEXT("Striped, like somebody we know."), 22, 12, .26f, false },
	{ TEXT("Pollock"), TEXT("Dried, frozen, stewed: a fish with a full career."), 16, 15, .28f, false },
	{ TEXT("Squid"), TEXT("It inked your paw. You have been signed."), 12, 22, .40f, true },
	{ TEXT("Flounder"), TEXT("Both eyes on one side. It saw you coming."), 10, 25, .32f, false },
	{ TEXT("Pufferfish"), TEXT("Round. Angry. Not for eating."), 8, 30, .44f, false },
	{ TEXT("An old boot"), TEXT("Size nine. The left one is still out there."), 8, 1, .10f, false },
	{ TEXT("Somebody's phone"), TEXT("Three percent battery. Forty-one missed calls from Mum."), 5, 40, .16f, false },
	{ TEXT("The Old Man of the Pier"), TEXT("Older than the pier. It winked, and you let it go."), 2.5f, 300, .62f, true } };

const TArray<FPage> Pages = {
	{ TEXT("Tokyo"), TEXT("Neon, at night. Try the arcade"), TEXT("Got lost in Shibuya. Found the arcade."), TEXT("Arcade"), 1700, 19, 29, TEXT(""), TEXT("") },
	{ TEXT("New York"), TEXT("A rooftop, with the city behind you"), TEXT("Top of the Rock. A rock, anyway."), TEXT(""), 0, 0, 24, TEXT(""), TEXT("") },
	{ TEXT("Cancun"), TEXT("The beach at midday, in sunglasses"), TEXT("Did nothing for five days. Would do it again."), TEXT("Beach"), 2600, 10, 16, TEXT("GlassShade"), TEXT("") },
	{ TEXT("Seoul"), TEXT("The market after dark, with Munji"), TEXT("Ate four dinners. Munji ate six."), TEXT("Market"), 2300, 18, 29, TEXT(""), TEXT("Munji") },
	{ TEXT("Paris"), TEXT("Outside a cafe, in a beret"), TEXT("Sat at one table for five hours. Tres chic."), TEXT("MilkBar"), 1500, 7, 19, TEXT("HatBeret"), TEXT("") },
	{ TEXT("Venice"), TEXT("The end of the pier at sunset, in a scarf"), TEXT("The boat was late. The sunset was not."), TEXT("Pier"), 1500, 17, 20.5f, TEXT("NeckScarf"), TEXT("") },
	{ TEXT("Honolulu"), TEXT("The beach in a flower crown"), TEXT("Said aloha to everybody. Even the seagull."), TEXT("Beach"), 2600, 6, 19, TEXT("HatFlowers"), TEXT("") },
	{ TEXT("London"), TEXT("Outside the bank, in a top hat"), TEXT("Kept calm. Carried on. Stole nothing, this time."), TEXT("Bank"), 2400, 6, 20, TEXT("HatTop"), TEXT("") },
	{ TEXT("Rome"), TEXT("The fountain, with Leo"), TEXT("Threw a coin in. Leo fished it out."), TEXT("Park"), 1900, 0, 24, TEXT(""), TEXT("Leo") },
	{ TEXT("Home"), TEXT("Olive's front door, with Munji"), TEXT("The best part of any trip."), TEXT("Home"), 1300, 0, 24, TEXT(""), TEXT("Munji") } };

const TArray<FCarPaint> CarPaints = {
	{ TEXT("Getaway red"), FLinearColor(1, .16f, .10f) },
	{ TEXT("Matcha green"), FLinearColor(.34f, .55f, .18f) },
	{ TEXT("Honey yellow"), FLinearColor(1, .62f, .08f) },
	{ TEXT("Night sea blue"), FLinearColor(.03f, .10f, .34f) },
	{ TEXT("Strawberry pink"), FLinearColor(1, .45f, .55f) },
	{ TEXT("Sky blue"), FLinearColor(.25f, .62f, .92f) },
	{ TEXT("Cream"), FLinearColor(.92f, .84f, .66f) },
	{ TEXT("Burnt rice black"), FLinearColor(.02f, .02f, .025f) } };

TArray<FKeyBind>& KeyBinds()
{
	static TArray<FKeyBind> Binds;
	if (!Binds.Num())
	{
		auto Add = [](const TCHAR* Action, const TCHAR* Label, FKey K) { Binds.Add({ FName(Action), Label, K, K }); };
		Add(TEXT("Forward"), TEXT("Move forward"), EKeys::W);
		Add(TEXT("Back"), TEXT("Move back"), EKeys::S);
		Add(TEXT("Left"), TEXT("Move left"), EKeys::A);
		Add(TEXT("Right"), TEXT("Move right"), EKeys::D);
		Add(TEXT("Jump"), TEXT("Jump, handbrake"), EKeys::SpaceBar);
		Add(TEXT("Sprint"), TEXT("Sprint"), EKeys::LeftShift);
		Add(TEXT("Sneak"), TEXT("Sneak, let go of wall"), EKeys::LeftControl);
		Add(TEXT("Claw"), TEXT("Claw, fire"), EKeys::LeftMouseButton);
		Add(TEXT("Aim"), TEXT("Aim gadget"), EKeys::RightMouseButton);
		Add(TEXT("Dodge"), TEXT("Dodge"), EKeys::C);
		Add(TEXT("Use"), TEXT("Use, talk, drive"), EKeys::E);
		Add(TEXT("Ability"), TEXT("Special ability"), EKeys::F);
		Add(TEXT("Gadget"), TEXT("Next gadget"), EKeys::Q);
		Add(TEXT("Meow"), TEXT("Meow, horn"), EKeys::V);
		Add(TEXT("Radio"), TEXT("Change radio station"), EKeys::R);
		Add(TEXT("Map"), TEXT("Map"), EKeys::M);
		Add(TEXT("Quests"), TEXT("Quest list"), EKeys::J);
		Add(TEXT("Bag"), TEXT("Bag"), EKeys::Tab);
		Add(TEXT("Photo"), TEXT("Take a photo"), EKeys::P);
		Add(TEXT("Hints"), TEXT("Show or hide controls"), EKeys::H);
	}
	return Binds;
}

FKey KeyFor(FName Action)
{
	for (const FKeyBind& B : KeyBinds())
	{
		if (B.Action == Action)
		{
			return B.Key;
		}
	}
	return EKeys::Invalid;
}

bool bPadLast = false;

FString KeyName(FName Action)
{
	static const TMap<FName, const TCHAR*> Pad = { { "Forward", TEXT("Left stick") }, { "Back", TEXT("Left stick") }, { "Left", TEXT("Left stick") }, { "Right", TEXT("Left stick") }, { "Jump", TEXT("A") }, { "Claw", TEXT("X") },
		{ "Dodge", TEXT("B") }, { "Use", TEXT("Y") }, { "Ability", TEXT("RB") }, { "Sneak", TEXT("LB") }, { "Sprint", TEXT("LS") }, { "Aim", TEXT("LT") }, { "Fire", TEXT("RT") }, { "Gadget", TEXT("\u2192") }, { "Meow", TEXT("\u2191") }, { "Radio", TEXT("\u2192") },
		{ "Hints", TEXT("\u2193") }, { "Quests", TEXT("\u2190") }, { "Map", TEXT("View") }, { "Bag", TEXT("RS") } };
	if (const TCHAR* const* Button = bPadLast ? Pad.Find(Action) : nullptr) { return *Button; }
	return KeyLabel(KeyFor(Action == "Fire" ? FName("Claw") : Action));
}

FString KeyLabel(const FKey& K)
{
	if (K == EKeys::LeftMouseButton) { return TEXT("Left click"); }
	if (K == EKeys::RightMouseButton) { return TEXT("Right click"); }
	if (K == EKeys::SpaceBar) { return TEXT("Space"); }
	if (K == EKeys::LeftShift) { return TEXT("Shift"); }
	if (K == EKeys::LeftControl) { return TEXT("Ctrl"); }
	return K.GetDisplayName().ToString();
}
