#include "Cats.h"

const FCatKind CatKinds[6] = {
	{ TEXT("Biscuit"), TEXT("Orange tabby"), TEXT("One brain cell, nine lives, zero regrets. Fell off a fish truck and decided the city was his."),
		TEXT("Good at everything"), TEXT("Best at nothing"), TEXT("Zoomies"), TEXT("A wild burst of speed that never tires"), 1, 1, 1, 1, 1, 1, 14, 5, 1 },
	{ TEXT("Duchess"), TEXT("Persian"), TEXT("Old money, new grudges. Her family lost everything at the poker table, and she intends to repossess it."),
		TEXT("Tougher, and calms a crowd"), TEXT("Slow climber"), TEXT("Hypnotic Purr"), TEXT("Calms everyone nearby, even the police"), .96f, .82f, 1.1f, .95f, 1, 1, 22, 6, 1.15f },
	{ TEXT("Shadow"), TEXT("Black cat"), TEXT("You have crossed paths before. You just did not notice. That was the point."),
		TEXT("Hard to spot"), TEXT("Low health"), TEXT("Vanish"), TEXT("Melt into the dark for a few seconds"), 1.04f, 1.08f, .75f, 1, 1.7f, 1, 24, 6, .92f },
	{ TEXT("Tank"), TEXT("Maine Coon"), TEXT("Bouncer, bodyguard, big softie. Sheds enough to knit a second, equally dangerous cat."),
		TEXT("Hits hard, shrugs it off"), TEXT("Easy to spot"), TEXT("Ground Pound"), TEXT("A shockwave that floors everything around you"), .92f, .9f, 1.5f, 1.4f, .7f, .95f, 12, .4f, .72f },
	{ TEXT("Miso"), TEXT("Siamese"), TEXT("Former getaway driver, current getaway driver. Has opinions, and will share all of them, loudly."),
		TEXT("Best behind the wheel"), TEXT("Soft claws"), TEXT("Yowl"), TEXT("A complaint so loud it stuns the street"), 1.02f, 1, .95f, .85f, 1, 1.25f, 16, .8f, 1.3f },
	{ TEXT("Pharaoh"), TEXT("Sphynx"), TEXT("Worshipped once. Would like that arrangement reinstated. Do not mention the sweater."),
		TEXT("Climbs like a rumour"), TEXT("Hates the rain"), TEXT("Wall Run"), TEXT("Sprint straight up any wall for free"), 1.05f, 1.25f, .85f, 1, 1.1f, 1, 14, 4.5f, 1.08f } };

const FGadgetKind GadgetKinds[4] = {
	{ TEXT("Slingshot"), TEXT("Quick, light and a little rude"), 30, .32f },
	{ TEXT("Hairball"), TEXT("Slow, heavy and deeply upsetting"), 8, .8f },
	{ TEXT("Yarn bomb"), TEXT("Bounces, then goes off. Stand back"), 4, 1.1f },
	{ TEXT("Laser pointer"), TEXT("Nobody can resist the red dot. Hold to aim"), 0, 0 } };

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
		Add(TEXT("Map"), TEXT("Map"), EKeys::M);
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

FString KeyName(FName Action)
{
	const FKey K = KeyFor(Action);
	if (K == EKeys::LeftMouseButton) { return TEXT("Left click"); }
	if (K == EKeys::RightMouseButton) { return TEXT("Right click"); }
	if (K == EKeys::SpaceBar) { return TEXT("Space"); }
	if (K == EKeys::LeftShift) { return TEXT("Shift"); }
	if (K == EKeys::LeftControl) { return TEXT("Ctrl"); }
	return K.GetDisplayName().ToString();
}
