// Everything that is bought, carried or ridden: the shops and who minds them, the bag, parcels and bus stops.
#include "Cats.h"
#include "City.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NLGame.h"
#include "NLSound.h"
#include "PlayerCat.h"
#include "Story.h"
#include "Town.h"

const TArray<FGood> Goods = {
	{ TEXT("Iced americano"), TEXT("Your paws never tire. Run and climb as much as you like"), TEXT("3 minutes, one treat at a time"), 8, 0, ETreat::Coffee, 180, 0 },
	{ TEXT("Matcha latte"), TEXT("Gives back 9 health a second, even in the middle of a fight"), TEXT("3 minutes, one treat at a time"), 10, 1, ETreat::Matcha, 180, 0 },
	{ TEXT("Spicy tteokbokki"), TEXT("Every claw hits 35% harder. Your mouth pays for it"), TEXT("3 minutes, one treat at a time"), 12, 2, ETreat::Tteokbokki, 180, 0 },
	{ TEXT("Pint of milk"), TEXT("Fills your health right up"), TEXT("Works at once"), 15, 3, ETreat::None, 0, 999 },
	{ TEXT("Strawberry milk"), TEXT("Gives back 40 health"), TEXT("Works at once"), 6, 4, ETreat::None, 0, 40 },
	{ TEXT("Canned coffee"), TEXT("Your paws never tire, for a little while"), TEXT("1 minute, one treat at a time"), 4, 5, ETreat::Coffee, 60, 0 },
	{ TEXT("Tuna rice ball"), TEXT("Gives back 60 health"), TEXT("Works at once"), 8, 6, ETreat::None, 0, 60 },
	{ TEXT("Fish cake skewer"), TEXT("Gives back 40 health"), TEXT("Works at once"), 6, 7, ETreat::None, 0, 40 },
	{ TEXT("Fish sausage"), TEXT("Gives back 25 health"), TEXT("Works at once"), 4, 8, ETreat::None, 0, 25 },
	{ TEXT("Candy"), TEXT("Gives back 10 health"), TEXT("Works at once"), 2, 9, ETreat::None, 0, 10 },
	{ TEXT("Mystery can"), TEXT("No label. Usually something good"), TEXT("Nobody knows"), 3, 10, ETreat::None, 0, 0 } };

const TArray<FUpgrade> Upgrades = {
	{ TEXT("Claws"), TEXT("Sharper claws"), TEXT("Every claw hits 25% harder"), 180, 17 },
	{ TEXT("Heavy"), TEXT("Heavy paws"), TEXT("Your third hit throws them higher, and stops a boss in the middle of a swing"), 240, 18 },
	{ TEXT("Quick"), TEXT("Quick feet"), TEXT("Half as much time again for a perfect dodge, and a shorter wait before the next one"), 220, 19 },
	{ TEXT("Collar"), TEXT("Padded collar"), TEXT("Every knock takes 25% less health"), 200, 20 },
	{ TEXT("Snack"), TEXT("Pocket snacks"), TEXT("Gives back 12 health for everybody you knock out"), 160, 21 },
	{ TEXT("Band"), TEXT("Thicker rubber band"), TEXT("You shoot faster, and marbles hit 40% harder"), 150, 22 },
	{ TEXT("Fuse"), TEXT("Bigger bang"), TEXT("Yarn bombs reach 40% further"), 200, 23 },
	{ TEXT("Pouch"), TEXT("Bigger pouch"), TEXT("Every refill you buy holds half as much again"), 120, 24 } };

const TArray<FOutfit> Outfits = {
	{ TEXT("Five hours in a cafe"), TEXT("Beret, round glasses and a scarf. Orders one coffee"), { TEXT("HatBeret"), TEXT("GlassRound"), TEXT("NeckScarf") } },
	{ TEXT("On holiday, do not call"), TEXT("Straw hat, sunglasses and a bell, so they hear you relaxing"), { TEXT("HatStraw"), TEXT("GlassShade"), TEXT("NeckBell") } },
	{ TEXT("Gentleman thief"), TEXT("Top hat, round glasses and a bow tie. Leaves a thank-you card"), { TEXT("HatTop"), TEXT("GlassRound"), TEXT("NeckBow") } },
	{ TEXT("It's my party"), TEXT("Birthday cone, sunglasses and a bow tie. Works on any day"), { TEXT("HatParty"), TEXT("GlassShade"), TEXT("NeckBow") } },
	{ TEXT("Wedding guest"), TEXT("Flower crown, round glasses and a bow tie. Here for the buffet"), { TEXT("HatFlowers"), TEXT("GlassRound"), TEXT("NeckBow") } },
	{ TEXT("Catch of the day"), TEXT("Fish, sunglasses and a scarf. Smells as it looks"), { TEXT("HatFish"), TEXT("GlassShade"), TEXT("NeckScarf") } },
	{ TEXT("Minor royalty"), TEXT("Crown, sunglasses and a gold bell. Ninth in line for something"), { TEXT("HatCrown"), TEXT("GlassShade"), TEXT("NeckBell") } } };

const TArray<FPiece> RoomPieces = {
	{ TEXT("Woven rug"), TEXT("Rug1"), 35, 470, -230, 12, 0, TEXT("") },
	{ TEXT("Gumball machine"), TEXT("Gumball"), 70, 330, 528, -90, 105, TEXT("Turn the handle") },
	{ TEXT("Your own arcade cabinet"), TEXT("Cabinet2"), 260, 742, 520, -90, 105, TEXT("Play for free") } };

namespace
{
	enum EKind { Hello, Bought, Poor, Dressed };

	struct FKeeper
	{
		EScreen Screen;
		const TCHAR *Name, *Species;
		FLinearColor Tint;
		TArray<const TCHAR*> Lines[4];
	};

	const FKeeper* KeeperOf(EScreen S)
	{
		static const TArray<FKeeper> All = {
			{ EScreen::Shop, TEXT("Mabel"), nullptr, FLinearColor::White, {
				{ TEXT("You touch it, you buy it."), TEXT("Out of marbles again? I can always tell.") },
				{ TEXT("Good choice. No refunds."), TEXT("A receipt? What's a receipt?") },
				{ TEXT("No credit. The last one still owes me.") },
				{ TEXT("Nice outfit. You're not planning to rob anybody in that, are you?") } } },
			{ EScreen::Cafe, TEXT("Mabel"), nullptr, FLinearColor::White, {
				{ TEXT("Drinking in or running off with it?"), TEXT("Take it with you if you like. It'll be cold, but so is the world.") },
				{ TEXT("There. Drink it slowly. You won't, but I said it."), TEXT("That one's my favourite too. I say that about all of them.") },
				{ TEXT("Tap water's free, love. So is sitting down.") },
				{ TEXT("Look at you. Got a date? Sit by the window, then.") } } },
			{ EScreen::Wardrobe, TEXT("Mochi"), nullptr, FLinearColor::White, {
				{ TEXT("Trying things on is free! Taking them off is the hard part."), TEXT("Look in the mirror. No, at yourself, not the price.") },
				{ TEXT("Oh wow, it was made for you. I've got goosebumps."), TEXT("Where are you wearing that? Take me with you.") },
				{ TEXT("I'll keep it aside for you! Three days! Four!") },
				{ TEXT("Who came up with that look? You? Are you a genius?") } } },
			{ EScreen::Smith, TEXT("Rivet"), TEXT("Raccoon"), FLinearColor(.80f, .62f, .50f), {
				{ TEXT("Show me your claws. ...When did you last sharpen those?"), TEXT("Don't talk to me, the iron's hot. No, go on, talk.") },
				{ TEXT("Give it three days to settle in. And not on the sofa."), TEXT("Good. From now on, be careful with doors.") },
				{ TEXT("Iron isn't free. Neither am I.") },
				{ TEXT("Fine clothes. Shame about the claws.") } } },
			{ EScreen::Music, TEXT("Wax"), TEXT("Dog"), FLinearColor(.62f, .50f, .72f), {
				{ TEXT("Shh. This is the good bit."), TEXT("New music? Back crate. The newest one is older than me.") },
				{ TEXT("Start with the B-side. Nobody knows about it."), TEXT("Lovely. Wash your paws before you touch it.") },
				{ TEXT("Listening's free. Stand right there.") },
				{ TEXT("Dressed like that? Jazz. It has to be jazz.") } } },
			{ EScreen::Furniture, TEXT("Cushion"), TEXT("TownCat"), FLinearColor(.86f, .74f, .92f), {
				{ TEXT("Welcome... yaaawn. Sit anywhere. I'm going to."), TEXT("You don't buy a chair. You meet one.") },
				{ TEXT("It's on its way to Olive's. I arranged it lying down."), TEXT("Good taste. Now go home and lie on it.") },
				{ TEXT("Save up slowly. The chair won't walk off. It's a chair.") },
				{ TEXT("Did you match that to the sofa on purpose? No? Even better.") } } },
			{ EScreen::Night, TEXT("Chestnut"), TEXT("Mouse"), FLinearColor(.58f, .40f, .30f), {
				{ TEXT("Psst, over here. What I have tonight is gone tomorrow."), TEXT("Where did I get it? That part's not for sale.") },
				{ TEXT("Pleasure doing business. We never met."), TEXT("Good eye. Now put it away, quick.") },
				{ TEXT("Ha, good one. ...Oh. You mean it. Come back tomorrow. It'll be gone, mind.") },
				{ TEXT("You stand out in that. Professionally, I find that uncomfortable.") } } } };
		return All.FindByPredicate([S](const FKeeper& K) { return K.Screen == S; });
	}

	/** Where the stalls stand, measured from a place in town. Front is the way the model faces. */
	struct FStand
	{
		EScreen Screen;
		const TCHAR *Mesh, *Place;
		float X, Y, Front, KeepX, KeepY, KeepZ; // Where its keeper stands, from the middle of the stall. A counter is taller than they are, so most stand on something
		const TCHAR *Prompt, *Letter;
		EIcon Icon;
		FLinearColor Colour;
	};
	const FStand AllStands[] = {
		{ EScreen::Smith, TEXT("SmithStall"), TEXT("Market"), -1100, 500, 0, -45, -55, 45, TEXT("Rivet's smithy"), TEXT("S"), EIcon::Wrench, FLinearColor(.95f, .36f, .16f) },
		{ EScreen::Furniture, TEXT("FurnitureStall"), TEXT("Market"), -1500, 1680, -90, 40, 30, 0, TEXT("Cushion's furniture"), TEXT("U"), EIcon::Sofa, FLinearColor(.55f, .42f, .85f) },
		{ EScreen::Music, TEXT("RecordStall"), TEXT("Park"), 1100, -1100, 147, -45, -48, 38, TEXT("Wax's records"), TEXT("L"), EIcon::Note, FLinearColor(.25f, .55f, .90f) },
		{ EScreen::Night, TEXT("NightStall"), TEXT("Beach"), -460, -380, -90, -45, 0, 62, TEXT("The night market"), TEXT("N"), EIcon::Moon, FLinearColor(.30f, .26f, .62f) },
		{ EScreen::Play, TEXT("NightStall"), TEXT("Beach"), -60, -380, -90, 0, 0, 0, TEXT(""), TEXT(""), EIcon::Moon, FLinearColor::White }, // These two only keep it company
		{ EScreen::Play, TEXT("NightStall"), TEXT("Beach"), -860, -380, -90, 0, 0, 0, TEXT(""), TEXT(""), EIcon::Moon, FLinearColor::White } };

	const TCHAR* const AmmoNames[] = { TEXT("Marbles"), TEXT("Hairballs"), TEXT("Yarn bombs") };
	const TCHAR* const AmmoHelp[] = { TEXT("Ammunition for the slingshot. One shot, one marble"), TEXT("Heavy and slow. One of these and most dogs sit down"), TEXT("Throw it, then get out of the way") };
	const int32 AmmoPrice[] = { 25, 60, 120 }, GadgetPrice[] = { 0, 220, 380, 300 };

	UStaticMesh* Model(const FString& Name, const TCHAR* Or = nullptr)
	{
		for (const TCHAR* Folder : { TEXT("Kit"), TEXT("Rooms") })
		{
			if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/City/%s/SM_%s.SM_%s"), Folder, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet)) { return M; }
		}
		return Or ? ACity::Kit(Or) : nullptr;
	}

	AStaticMeshActor* Stand(UWorld* World, UStaticMesh* M, FVector At, float Yaw, bool bSolid)
	{
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, At + FVector(0, 0, 120), At - FVector(0, 0, 400), ECC_WorldStatic)) { At.Z = Hit.ImpactPoint.Z; }
		AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(At, FRotator(0, Yaw, 0));
		A->SetMobility(EComponentMobility::Movable);
		A->GetStaticMeshComponent()->SetStaticMesh(M);
		A->GetStaticMeshComponent()->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
		return A;
	}

	const FWear* WearOf(const FString& Mesh) { return Wears.FindByPredicate([&](const FWear& W) { return Mesh == W.Mesh; }); }
}

bool ANLGame::HasCards() const
{
	return Screen == EScreen::Shop || Screen == EScreen::Cafe || Screen == EScreen::Wardrobe || Screen == EScreen::Roof || Screen == EScreen::Smith || Screen == EScreen::Music || Screen == EScreen::Furniture || Screen == EScreen::Night || Screen == EScreen::Bag;
}

// ------------------------------------------------------------- buying and eating

void ANLGame::Say(int32 Kind)
{
	const FKeeper* K = KeeperOf(Screen);
	Keeper = K ? K->Name : TEXT("");
	RemarkAge = 0;
	if (!K)
	{
		Remark.Reset();
		return;
	}
	if (Kind == Hello && FMath::FRand() < .4f && Save->Worn.ContainsByPredicate([](const FString& W) { return !W.IsEmpty(); })) { Kind = Dressed; }
	const TArray<const TCHAR*>& L = K->Lines[Kind];
	const FString Was = Remark;
	const int32 i = FMath::RandHelper(L.Num());
	Remark = Was == L[i] ? L[(i + 1) % L.Num()] : L[i];
	NLSound::Say(this, K->Name, Kind == Poor ? TEXT("Annoyed") : Kind == Bought ? TEXT("Happy") : TEXT("Greet"), .4f);
}

void ANLGame::Pay(int32 Cost, TFunction<void()> Give)
{
	if (Save->Money < Cost)
	{
		NLSound::Play(this, "Bad", .5f);
		Say(Poor);
		return;
	}
	Save->Money -= Cost;
	Say(Bought);
	Give();
	NLSound::Play(this, "Coin", .7f);
	SaveGame();
	const int32 P = Pick;
	BuildMenu();
	Pick = FMath::Min(P, Items.Num() - 1);
}

void ANLGame::Eat(const FString& Id)
{
	const FGood* G = Goods.FindByPredicate([&](const FGood& Q) { return Id == Q.Name; });
	if (!G)
	{
		return;
	}
	ETreat Treat = G->Treat;
	float Seconds = G->Seconds, Heal = G->Heal;
	FString Told;
	if (Id == TEXT("Mystery can"))
	{
		const int32 Luck = FMath::RandHelper(5);
		Treat = Luck < 3 ? ETreat(Luck + 1) : ETreat::None;
		Seconds = 90;
		Heal = Luck == 3 ? 60 : 0;
		Told = Luck == 0 ? TEXT("Coffee, in a can of beans. You feel fast") : Luck == 1 ? TEXT("Something green. It heals you, so do not ask") : Luck == 2 ? TEXT("HOT. Very hot. Your paws feel dangerous") : Luck == 3 ? TEXT("Tuna! A whole tin of tuna! +60 health") : TEXT("Buttons. It was a can of buttons");
	}
	else
	{
		Told = Treat == ETreat::Coffee ? FString(TEXT("Your paws won't get tired for a while")) : Treat == ETreat::Matcha ? FString(TEXT("You heal quickly, even in a fight")) : Treat == ETreat::Tteokbokki ? FString(TEXT("Your paws are on fire. So is your mouth"))
			: Heal > 500 ? FString(TEXT("Good as new")) : FString::Printf(TEXT("+%d health"), FMath::RoundToInt(FMath::Min(Heal, Cat->MaxHealth - Cat->Health)));
	}
	if (Treat != ETreat::None)
	{
		Cat->Treat = Treat;
		Cat->TreatTime = Seconds;
	}
	Cat->Health = FMath::Min(Cat->MaxHealth, Cat->Health + Heal);
	NLSound::Play(this, "Click", .5f, 1.4f);
	Pop(Told);
	if (Screen == EScreen::Bag) // The game stands still behind the bag, so say it there
	{
		Keeper.Reset();
		Remark = Told;
		RemarkAge = 0;
	}
}

// ------------------------------------------------------------- what is on the shelves

void ANLGame::StockShop()
{
	auto Card = [this](const FString& Name, int32 Pic, EIcon Icon, const FString& Help, const FString& Lasts, const FString& Goes) -> FMenuItem&
	{
		FMenuItem& M = Items.AddDefaulted_GetRef();
		M.Label = Name;
		M.Pic = Pic;
		M.Icon = Icon;
		M.Help = Help;
		M.Lasts = Lasts;
		M.Goes = Goes;
		return M;
	};
	auto Sell = [this](FMenuItem& M, int32 Cost, const FString& Word, TFunction<void()> Give)
	{
		M.Price = Cost;
		M.Value = FString::Printf(TEXT("$%d"), Cost);
		M.bDim = Save->Money < Cost;
		M.Do1 = Word;
		M.Act = [this, Cost, Give] { Pay(Cost, Give); };
	};
	auto Again = [this] // After a change that costs nothing
	{
		NLSound::Play(this, "Pick", .6f);
		SaveGame();
		const int32 P = Pick;
		BuildMenu();
		Pick = FMath::Min(P, Items.Num() - 1);
	};
	const FString ToBag = TEXT("In the bag, or eaten on the spot"), BagIt = TEXT("Put it in the bag"), EatIt = TEXT("Eat it now"), Ever = TEXT("For good");
	auto Food = [&](const TCHAR* Name, int32 Price)
	{
		const FGood* G = Goods.FindByPredicate([Name](const FGood& Q) { return FCString::Strcmp(Q.Name, Name) == 0; });
		const FString Id = Name;
		FMenuItem& M = Card(Id, G->Pic, EIcon::Cup, G->Help, G->Lasts, ToBag);
		M.Own = Count(Id);
		Sell(M, Price > 0 ? Price : G->Price, BagIt, [this, Id] { Give(Id, 1); });
		M.Do2 = EatIt;
		M.Act2 = [this, Id, Cost = M.Price] { Pay(Cost, [this, Id] { Eat(Id); }); };
	};
	auto Ammo = [&](int32 i, float Off)
	{
		const int32 N = GadgetKinds[i].Pack * (Has(TEXT("Pouch")) ? 3 : 2) / 2;
		FMenuItem& M = Card(FString::Printf(TEXT("%s, %d"), AmmoNames[i], N), 12 + i, EIcon::Yarn, AmmoHelp[i], TEXT("Until you use them up"), TEXT("In the bag"));
		M.Own = Cat->Ammo[i];
		if (Cat->bHas[i]) { Sell(M, FMath::RoundToInt(AmmoPrice[i] * Off), BagIt, [this, i, N] { Cat->Ammo[i] += N; }); return; }
		M.bDim = true;
		M.Value = TEXT("Locked");
		M.Help = i == 0 ? TEXT("For a slingshot, and you have none yet. Mabel does") : i == 1 ? TEXT("For the hairball launcher, and you have none yet. Mabel does") : TEXT("For throwing, once Mabel has shown you how");
	};
	auto Clothes = [&](const FWear& W, float Off)
	{
		const FString Mesh = W.Mesh;
		const EIcon Kinds[] = { EIcon::Hanger, EIcon::Eye, EIcon::Present };
		const TCHAR* Where[] = { TEXT("On your head at once"), TEXT("On your nose at once"), TEXT("Round your neck at once") }, *Part[] = { TEXT("Goes on your head"), TEXT("Goes on your nose"), TEXT("Goes round your neck") };
		FMenuItem& M = Card(W.Name, -1, Kinds[W.Slot], TEXT("People will talk. Change whenever you like, here or in the bag"), Ever, Save->Closet.Contains(Mesh) ? Part[W.Slot] : Where[W.Slot]);
		M.Try = Save->Worn;
		M.Try.SetNum(3);
		M.Try[W.Slot] = Mesh;
		if (!Save->Closet.Contains(Mesh))
		{
			Sell(M, FMath::RoundToInt(W.Price * Off), TEXT("Buy it and put it on"), [this, Mesh, Slot = W.Slot] { Save->Closet.Add(Mesh); Save->Worn.SetNum(3); Save->Worn[Slot] = Mesh; Cat->Dress(Save->Worn); });
			return;
		}
		const bool bOn = Save->Worn.IsValidIndex(W.Slot) && Save->Worn[W.Slot] == Mesh;
		M.Value = bOn ? TEXT("Wearing it") : TEXT("Yours");
		M.Do1 = bOn ? TEXT("Take it off") : TEXT("Put it on");
		M.Act = [this, Mesh, bOn, Again, Slot = W.Slot]
		{
			Save->Worn.SetNum(3);
			Save->Worn[Slot] = bOn ? FString() : Mesh;
			Cat->Dress(Save->Worn);
			Again();
		};
	};
	auto Furniture = [&](const FPiece& P, bool bRoom, float Off)
	{
		const FString Mesh = P.Mesh;
		FMenuItem& M = Card(P.Name, -1, EIcon::Sofa, FString(), Ever, bRoom ? TEXT("In your room at Olive's") : TEXT("On the roof at Olive's"));
		if (bRoom) { M.Help = Mesh == TEXT("Rug1") ? TEXT("Soft, warm and exactly one cat too small") : Mesh == TEXT("Gumball") ? TEXT("One free sweet a day, if you turn the handle nicely") : TEXT("Sardine Drop at home, and no more coins"); }
		if (Save->Roof.Contains(Mesh)) { M.Value = TEXT("Yours"); M.bDim = true; }
		else { Sell(M, FMath::RoundToInt(P.Price * Off), TEXT("Buy it"), [this, Mesh] { Save->Roof.Add(Mesh); Furnish(); FurnishRoom(); }); }
	};
	auto Life = [&](int32 Price)
	{
		FMenuItem& M = Card(TEXT("One spare life"), 27, EIcon::Heart, TEXT("You can carry nine. Try not to need this"), TEXT("Until you lose it"), TEXT("With your other lives, at once"));
		M.Own = Save->Lives;
		if (Save->Lives < 9) { Sell(M, Price, TEXT("Buy it"), [this] { Save->Lives = FMath::Min(9, Save->Lives + 1); }); }
		else { M.bDim = true; M.Value = TEXT("All nine"); }
	};
	switch (Screen)
	{
	case EScreen::Shop:
		for (int32 i = 0; i < 4; ++i)
		{
			if (Cat->bHas[i])
			{
				if (GadgetKinds[i].Pack) { Ammo(i, 1); }
				continue;
			}
			FMenuItem& M = Card(GadgetKinds[i].Name, i == 0 ? 15 : i == 3 ? 16 : 12 + i, EIcon::Slingshot, GadgetKinds[i].Help, Ever, TEXT("On your belt, ready to use"));
			Sell(M, GadgetPrice[i], TEXT("Buy it"), [this, i] { Cat->bHas[i] = true; Cat->Gadget = i; Cat->Ammo[i] += GadgetKinds[i].Pack; });
		}
		Food(TEXT("Pint of milk"), 0);
		Food(TEXT("Canned coffee"), 0);
		Food(TEXT("Fish sausage"), 0);
		Life(200);
		break;
	case EScreen::Cafe:
		for (const TCHAR* F : { TEXT("Iced americano"), TEXT("Matcha latte"), TEXT("Spicy tteokbokki"), TEXT("Strawberry milk"), TEXT("Tuna rice ball") }) { Food(F, 0); }
		for (int32 i = 0; i < 3; ++i) { Ammo(i, 1); }
		break;
	case EScreen::Wardrobe:
		for (const FWear& W : Wears) { Clothes(W, 1); }
		for (const FOutfit& O : Outfits)
		{
			TArray<FString> All;
			int32 Cost = 0;
			for (const TCHAR* W : O.Wear)
			{
				All.Add(W);
				Cost += Save->Closet.Contains(W) ? 0 : WearOf(W)->Price;
			}
			Cost = Cost * 4 / 5;
			FMenuItem& M = Card(O.Name, -1, EIcon::Star, O.Help, Ever, TEXT("The whole outfit, on at once"));
			M.Try = All;
			auto On = [this, All] { for (const FString& W : All) { Save->Closet.AddUnique(W); } Save->Worn = All; Cat->Dress(All); };
			if (Cost) { Sell(M, Cost, TEXT("Buy the set and put it on"), On); continue; }
			const bool bOn = Save->Worn == All;
			M.Value = bOn ? TEXT("Wearing it") : TEXT("Yours");
			M.Do1 = bOn ? TEXT("Take it off") : TEXT("Put it on");
			M.Act = [this, On, bOn, Again]
			{
				if (bOn) { Save->Worn.Init(FString(), 3); Cat->Dress(Save->Worn); }
				else { On(); }
				Again();
			};
		}
		break;
	case EScreen::Roof:
	case EScreen::Furniture:
		for (const FPiece& P : Pieces) { Furniture(P, false, 1); }
		for (const FPiece& P : RoomPieces) { Furniture(P, true, 1); }
		break;
	case EScreen::Smith:
		for (const FUpgrade& U : Upgrades)
		{
			const FString Id = U.Id;
			FMenuItem& M = Card(U.Name, U.Pic, EIcon::Wrench, U.Help, Ever, TEXT("Fitted on the spot"));
			if (Has(U.Id)) { M.Value = TEXT("Fitted"); M.bDim = true; }
			else { Sell(M, U.Price, TEXT("Have it fitted"), [this, Id] { Save->Upgrades.Add(Id); }); }
		}
		break;
	case EScreen::Music:
		for (const FRecord& R : Records)
		{
			const FString Id = R.Id;
			FMenuItem& M = Card(R.Name, 25, EIcon::Note, R.Help, Ever, Save->Roof.Contains(TEXT("RoofRecord")) ? TEXT("On the record player on your roof") : TEXT("For a record player. Cushion sells them"));
			M.Do2 = TEXT("Listen for a moment");
			M.Act2 = [this, Id] { PlayRecord(Id); Listening = 12; };
			if (!Save->Records.Contains(Id))
			{
				Sell(M, R.Price, TEXT("Buy it"), [this, Id] { Save->Records.AddUnique(Id); Save->Playing = Id; });
				continue;
			}
			const bool bOn = Save->Playing == Id;
			M.Value = bOn ? TEXT("On the player") : TEXT("Yours");
			M.Do1 = bOn ? TEXT("Take it off the player") : TEXT("Put it on the player");
			M.Act = [this, Id, bOn, Again] { Save->Playing = bOn ? FString() : Id; Again(); };
		}
		break;
	case EScreen::Night:
	{
		// Tonight's luck is the same however often you look
		FRandomStream Luck(Today() * 7919 + 13);
		Food(TEXT("Mystery can"), 0);
		const TCHAR* Bites[] = { TEXT("Fish cake skewer"), TEXT("Tuna rice ball"), TEXT("Strawberry milk"), TEXT("Spicy tteokbokki"), TEXT("Fish sausage") };
		const int32 Bite = Luck.RandHelper(5);
		for (int32 i = 0; i < 2; ++i)
		{
			const TCHAR* F = Bites[(Bite + i * 2) % 5];
			Food(F, FMath::Max(1, Goods.FindByPredicate([F](const FGood& Q) { return FCString::Strcmp(Q.Name, F) == 0; })->Price * 3 / 5));
		}
		Ammo(Luck.RandHelper(3), .5f);
		Clothes(Wears[Luck.RandHelper(Wears.Num())], .6f);
		Furniture(Pieces[Luck.RandHelper(Pieces.Num())], false, .7f);
		if (Luck.FRand() < .5f) { Life(140); }
		break;
	}
	case EScreen::Bag:
		for (const auto& [Id, N] : Save->Items)
		{
			const FGood* G = Goods.FindByPredicate([&Id](const FGood& Q) { return Id == Q.Name; });
			FMenuItem& M = Card(Id, G ? G->Pic : Id == TEXT("Sheet music") ? 11 : 28, EIcon::Present, G ? G->Help : TEXT("Not for eating. Somebody will be glad of it"), G ? G->Lasts : TEXT("Until you give it away"), FString());
			M.Value = FString::Printf(TEXT("x%d"), N);
			M.Own = N;
			if (G)
			{
				M.Do1 = EatIt;
				M.Act = [this, Id, Again] { if (Take(Id, 1)) { Eat(Id); Again(); } };
			}
		}
		for (int32 i = 0; i < 4; ++i)
		{
			if (!Cat->bHas[i]) { continue; }
			const bool bOn = Cat->Gadget == i;
			FMenuItem& M = Card(GadgetKinds[i].Name, i == 0 ? 15 : i == 3 ? 16 : 12 + i, EIcon::Slingshot, GadgetKinds[i].Help, GadgetKinds[i].Pack ? TEXT("Until you use them up") : TEXT("For good"), FString());
			M.Value = GadgetKinds[i].Pack ? FString::Printf(TEXT("x%d"), Cat->Ammo[i]) : FString();
			M.Own = GadgetKinds[i].Pack ? Cat->Ammo[i] : -1;
			M.Do1 = bOn ? TEXT("In your paws") : TEXT("Take it in your paws");
			M.Act = [this, i, Again] { Cat->Gadget = i; Again(); };
		}
		for (const auto& [Fish, N] : Save->Bag)
		{
			const FCatch* C = Catches.FindByPredicate([&Fish](const FCatch& Q) { return Fish == Q.Name; });
			FMenuItem& M = Card(Fish, 26, EIcon::Fish, C ? C->Help : TEXT(""), TEXT("Works at once"), FString());
			M.Value = FString::Printf(TEXT("x%d"), N);
			M.Own = N;
			if (C && Fish != TEXT("An old boot") && Fish != TEXT("Somebody's phone") && Fish != TEXT("Pufferfish"))
			{
				M.Do1 = TEXT("Eat it now, +20 health");
				M.Act = [this, Fish, Again]
				{
					if (int32* Left = Save->Bag.Find(Fish); Left && --*Left <= 0) { Save->Bag.Remove(Fish); }
					Cat->Health = FMath::Min(Cat->MaxHealth, Cat->Health + 20);
					Remark = TEXT("Fresh. Very fresh. It may have winked");
					RemarkAge = 0;
					Again();
				};
			}
			else { M.Lasts = TEXT("Until you give it away"); }
		}
		for (const FWear& W : Wears) { if (Save->Closet.Contains(W.Mesh)) { Clothes(W, 1); } }
		for (const FUpgrade& U : Upgrades)
		{
			if (Has(U.Id)) { Card(U.Name, U.Pic, EIcon::Wrench, U.Help, Ever, FString()).Value = TEXT("Fitted"); }
		}
		if (Items.IsEmpty()) { Card(TEXT("Nothing in here but fluff"), 28, EIcon::Present, TEXT("Food, ammunition, fish and clothes turn up here once you have some"), FString(), FString()); }
		break;
	default:
		break;
	}
	FMenuItem& M = Items.AddDefaulted_GetRef();
	M.Label = Screen == EScreen::Bag ? TEXT("Close the bag") : TEXT("Leave");
	M.Icon = EIcon::Leave;
	M.Act = [this] { Open(EScreen::Play); };
}

// ------------------------------------------------------------- out in the town

void ANLGame::AddShops()
{
	auto Free = [this] { return !Story->InMission() && !InRun() && Save->Mission > 0; };
	auto Dark = [this] { return City->Night() > .45f; };
	if (Stands.IsEmpty())
	{
		for (const FStand& Q : AllStands)
		{
			const FVector At = City->Place(Q.Place).Pos + FVector(Q.X, Q.Y, 0);
			AStaticMeshActor* A = Stand(GetWorld(), Model(Q.Mesh, TEXT("Stall")), At, Q.Front, true);
			Stands.Add(A);
			AFolk* F = nullptr;
			if (const FKeeper* K = Q.Screen == EScreen::Play ? nullptr : KeeperOf(Q.Screen))
			{
				F = Town->AddFolk(K->Species, ESide::Friend, A->GetActorTransform().TransformPosition(FVector(Q.KeepX, Q.KeepY, 48)), Q.Front, K->Name);
				F->SetTint(K->Tint);
				F->bKeep = true;
				if (Q.KeepZ > 0)
				{
					F->GetCharacterMovement()->SetComponentTickEnabled(false);
					F->SetActorLocation(A->GetActorTransform().TransformPosition(FVector(Q.KeepX, Q.KeepY, 48 + Q.KeepZ)), false, nullptr, ETeleportType::TeleportPhysics);
				}
			}
			Keepers.Add(F);
		}
		const float Facing = City->Place("DecoPink").Yaw;
		if (UStaticMesh* M = Model(TEXT("Mirror"))) { Stands.Add(Stand(GetWorld(), M, Story->Inside("DecoPink", -240, 345), Facing + 20, true)); }
		if (UStaticMesh* M = Model(TEXT("Parcel")))
		{
			for (int32 i = 0; i < 3; ++i) // A small pile outside the office that sends them
			{
				AStaticMeshActor* A = Stand(GetWorld(), M, Story->Inside("OfficeB", -230, i == 1 ? -262 : -300), City->Place("OfficeB").Yaw + i * 13 - 9, true);
				if (i == 2) { A->AddActorWorldOffset(FVector(0, 0, 28)); }
				Stands.Add(A);
			}
		}
	}
	for (int32 i = 0; i < UE_ARRAY_COUNT(AllStands); ++i)
	{
		const FStand& Q = AllStands[i];
		if (Q.Screen == EScreen::Play) { continue; }
		const FVector At = Stands[i]->GetActorTransform().TransformPosition(FVector(150, 0, 55));
		Spots.Add({ At, 170, Q.Prompt, Q.Letter, Q.Colour, [this, S = Q.Screen] { Open(S); }, [this, Dark, bNight = Q.Screen == EScreen::Night] { return !InRun() && Save->Mission > 0 && Town->Paws() == 0 && (!bNight || Dark()); }, Q.Icon });
	}
	FurnishRoom();
	for (const FPiece& P : RoomPieces)
	{
		if (!P.Prompt[0]) { continue; }
		const FString Mesh = P.Mesh;
		Spots.Add({ Story->Inside("Home", P.In, P.Side - 70), P.Reach, P.Prompt, FString(), FLinearColor(1, .45f, .62f), [this, Mesh]
		{
			if (Mesh != TEXT("Gumball")) { StartArcade(); return; }
			if (GumDay == Today()) { Pop(TEXT("Empty. It fills up again tomorrow, nobody knows how")); return; }
			GumDay = Today();
			Give(TEXT("Candy"), 1);
			NLSound::Play(this, "Click", .8f);
			Pop(TEXT("One sweet, for the bag"));
		}, [this, Free, Mesh] { return Free() && Save->Roof.Contains(Mesh); } });
	}
	Spots.Add({ Story->Inside("OfficeB", -330, -280), 190, TEXT("Parcel round"), TEXT("P"), FLinearColor(.72f, .48f, .25f), [this] { StartParcels(); }, [this, Free] { return Free() && Town->Paws() == 0; }, EIcon::Present });
	// The stops stand where the town plan put them
	BusStops.Reset();
	static const TCHAR* const Names[][2] = { { TEXT("Home"), TEXT("Olive's street") }, { TEXT("Market"), TEXT("Market stop") }, { TEXT("Bank"), TEXT("Bank square") }, { TEXT("Park"), TEXT("Park gate") }, { TEXT("Arcade"), TEXT("Seafront") } };
	TArray<UInstancedStaticMeshComponent*> Sets;
	City->GetComponents(Sets);
	for (const UInstancedStaticMeshComponent* Set : Sets)
	{
		if (!Set->GetStaticMesh() || Set->GetStaticMesh()->GetName() != TEXT("SM_BusStop")) { continue; }
		for (int32 i = 0; i < Set->GetInstanceCount(); ++i)
		{
			FTransform T;
			Set->GetInstanceTransform(i, T, true);
			FString Name = TEXT("East side");
			float Near = 4600;
			for (const auto& N : Names)
			{
				const float D = FVector::Dist2D(City->Place(N[0]).Pos, T.GetLocation());
				if (D < Near && !BusStops.ContainsByPredicate([&N](const FStop& S) { return S.Name == N[1]; })) { Near = D; Name = N[1]; }
			}
			BusStops.Add({ Name, T.GetLocation(), float(T.Rotator().Yaw) });
		}
	}
	for (int32 i = 0; i < BusStops.Num(); ++i)
	{
		const FStop& B = BusStops[i];
		Spots.Add({ B.At + FRotator(0, B.Yaw, 0).Vector() * 60 + FVector(0, 0, 55), 170, TEXT("Take the bus"), FString(), FLinearColor(.16f, .85f, .75f), [this, i] { StopAt = i; Open(EScreen::Stops); },
			[this, Free, Name = B.Name] { return Free() && Town->Paws() == 0 && Save->Stops.Contains(Name) && Save->Stops.Num() > 1; } });
	}
}

void ANLGame::FurnishRoom()
{
	for (AActor* A : RoomThings) { if (A) { A->Destroy(); } }
	RoomThings.Reset();
	const float Facing = City->Place("Home").Yaw;
	for (const FPiece& P : RoomPieces)
	{
		UStaticMesh* M = Save->Roof.Contains(P.Mesh) ? Model(P.Mesh) : nullptr;
		if (M) { RoomThings.Add(Stand(GetWorld(), M, Story->Inside("Home", P.In, P.Side), Facing + P.Yaw, FString(P.Mesh) != TEXT("Rug1"))); }
	}
}

/** The night market packs up by day, bus stops are noticed, and parcels are looked after. */
void ANLGame::TickShops(float Dt)
{
	const bool bDark = City->Night() > .45f;
	for (int32 i = 0; i < UE_ARRAY_COUNT(AllStands) && i < Stands.Num(); ++i)
	{
		if (FString(AllStands[i].Mesh) != TEXT("NightStall") || Stands[i]->IsHidden() != bDark) { continue; }
		for (AActor* A : { Stands[i].Get(), static_cast<AActor*>(Keepers[i].Get()) })
		{
			if (IsValid(A)) { A->SetActorHiddenInGame(!bDark); A->SetActorEnableCollision(bDark); }
		}
	}
	for (const FStop& B : BusStops)
	{
		if (Save->Mission > 0 && !Save->Stops.Contains(B.Name) && FVector::Dist(B.At, Cat->Spot()) < 480)
		{
			Save->Stops.Add(B.Name);
			Pop(Save->Stops.Num() > 1 ? TEXT("Another bus stop found. The bus goes there now") : TEXT("A bus stop. Find a second one and you can ride between them"));
			NLSound::Play(this, "Coin", .4f, 1.3f);
			SaveGame();
		}
	}
	if (Parcels.IsEmpty())
	{
		return;
	}
	if (!InRun() || ParcelAt >= Parcels.Num())
	{
		Parcels.Reset();
		if (Parcel) { Parcel->Destroy(); Parcel = nullptr; }
		return;
	}
	const int32 Kind = Parcels[ParcelAt];
	ParcelTime += Dt;
	const float Fall = -Cat->GetVelocity().Z;
	const bool bLanded = FallSpeed > 900 && Fall < 100;
	FallSpeed = Cat->IsClimbing() ? 0 : FMath::Max(Fall, FMath::Abs(Fall) < 100 ? 0 : FallSpeed * .9f);
	if (bParcelFine && ((Kind == 0 && (bLanded || Cat->HurtTime < .1f)) || (Kind == 1 && ParcelTime > ParcelLimit) || (Kind == 2 && Cat->Car)))
	{
		bParcelFine = false;
		Pop(Kind == 0 ? TEXT("Something in the parcel went crack") : Kind == 1 ? TEXT("The parcel has gone cold") : TEXT("The parcel has stopped purring. It hates cars"));
		NLSound::Play(this, "Bad", .4f);
	}
	if (RunAt <= ParcelAt)
	{
		return;
	}
	// Handed over
	static const TCHAR* const Glad[] = { TEXT("In one piece! Here, keep the change."), TEXT("Still warm! You're faster than the post. The post is a snail."), TEXT("It's purring! Don't tell anybody what's in there.") };
	static const TCHAR* const Sad[] = { TEXT("It rattles. It didn't use to rattle."), TEXT("Cold stew. Well. Cold stew is a kind of soup."), TEXT("Why does it look at me like that? What did you do?") };
	if (AFolk* F = Takers[ParcelAt].Get()) { F->Say(bParcelFine ? Glad[Kind] : Sad[Kind], 4); }
	Tips += bParcelFine ? 20 : 0;
	bParcelFine = true;
	ParcelTime = 0;
	if (++ParcelAt < Parcels.Num())
	{
		ParcelLimit = 12 + FVector::Dist2D(RunGates[ParcelAt], Cat->Spot()) / 330;
		Pop(Parcels[ParcelAt] == 0 ? TEXT("Next: FRAGILE. No long falls and no fights") : Parcels[ParcelAt] == 1 ? TEXT("Next: HOT. Take the short way") : TEXT("Next: it is purring. On foot, please. It hates cars"));
		PopTime = 4.5f;
	}
}

void ANLGame::StartParcels()
{
	TArray<AFolk*> Who;
	for (const TCHAR* Name : { TEXT("Tofu"), TEXT("Hotteok"), TEXT("Potato"), TEXT("Beanie"), TEXT("Mochi"), TEXT("Barley"), TEXT("Tuna"), TEXT("Sundae") })
	{
		AFolk* F = Story->Cast(Name);
		if (IsValid(F) && !F->IsHidden() && FVector::Dist2D(F->GetActorLocation(), Cat->Spot()) > 1800) { Who.Add(F); }
	}
	if (Who.Num() < 3)
	{
		Pop(TEXT("Nobody is expecting anything just now"));
		return;
	}
	TArray<FVector> Gates;
	FVector P = Cat->Spot();
	float Far = 0;
	Takers.Reset();
	for (int32 i = 0; i < 3; ++i)
	{
		const int32 k = FMath::RandHelper(Who.Num());
		const FVector N = Who[k]->GetActorLocation() + Who[k]->GetActorForwardVector() * 110;
		Far += FMath::Abs(N.X - P.X) + FMath::Abs(N.Y - P.Y);
		Gates.Add(N);
		Takers.Add(Who[k]);
		P = N;
		Who.RemoveAt(k);
	}
	StartRun(TEXT("Parcel round"), Gates, 40 + Far / 330, false, 240, [this](bool bWon, float)
	{
		const int32 Paid = RunAt * 25 + Tips;
		if (Paid > 0)
		{
			Save->Deliveries += RunAt;
			Earn(Paid);
			Banner(bWon ? TEXT("All delivered") : TEXT("Out of time"), FString::Printf(TEXT("Tips included   +$%d"), Paid));
		}
	});
	Parcels = { 0, 1, 2 };
	Parcels.Swap(0, FMath::RandHelper(3));
	ParcelAt = Tips = 0;
	ParcelTime = FallSpeed = 0;
	bParcelFine = true;
	ParcelLimit = 12 + FVector::Dist2D(Gates[0], Cat->Spot()) / 330;
	Pop(Parcels[0] == 0 ? TEXT("First: FRAGILE. No long falls and no fights") : Parcels[0] == 1 ? TEXT("First: HOT. Take the short way") : TEXT("First: it is purring. On foot, please. It hates cars"));
	PopTime = 5;
	if (UStaticMesh* M = Model(TEXT("Parcel"))) // Carried on the back, tied with a bow
	{
		Parcel = Stand(GetWorld(), M, Cat->GetActorLocation(), 0, false);
		Parcel->AttachToActor(Cat, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		Parcel->SetActorRelativeLocation(FVector(-8, 0, 14));
		Parcel->SetActorScale3D(FVector(.62f));
	}
}
