#pragma once

#include "CoreMinimal.h"

/** Cells of Content/Data/UI/shapes.png, in the order tools/make_ui.py draws them. The first five are what panels are cut from. */
enum class EIcon : uint8
{
	Disc, Ring, Glow, Fade, Vignette, Paw, Heart, Coin,
	Fish, Pin, Star, Bolt, Clock, Map, List, Camera,
	Book, Gear, Play, Leave, Next, Back, Tick, Lock,
	Cup, Hanger, Wrench, House, Radio, Note, Screen, Globe,
	Slingshot, Hairball, Yarn, Laser, Car, Question, Exclaim, Flag,
	Moon, Sun, ClickLeft, ClickRight, Arrow, Sofa, Present, Friends,
	Speaker, Eye, Pad, Shield, None
};

/** The colours of the interface: a harbour town at dusk. */
namespace Hue
{
	inline FLinearColor Of(uint32 Hex, float A = 1)
	{
		FLinearColor C = FLinearColor::FromSRGBColor(FColor(Hex >> 16 & 255, Hex >> 8 & 255, Hex & 255));
		C.A = A;
		return C;
	}
	inline FLinearColor Dim(FLinearColor C, float A)
	{
		C.A = A;
		return C;
	}
	inline const FLinearColor Ink = Of(0x1C1526), Deep = Of(0x100B18), Cream = Of(0xFFF3DF), Paper = Of(0xFBEBD0), Gold = Of(0xF9BC45), Coral = Of(0xEF5F47),
		Teal = Of(0x2E9E95), Mint = Of(0x83D6BF), Pink = Of(0xF58BA5), Leaf = Of(0x86C25F), Script = Of(0x2A1F33), White = Of(0xFFFFFF);
}
