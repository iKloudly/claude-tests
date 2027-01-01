#include "Tongue.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	struct FPattern
	{
		TArray<FString> Parts; // The fixed text around each gap
		FString Out;
	};

	/** English lines that differ only in case are different lines. */
	struct FCased : TDefaultMapKeyFuncs<FString, FString, false>
	{
		static bool Matches(const FString& A, const FString& B) { return A.Equals(B, ESearchCase::CaseSensitive); }
		static uint32 GetKeyHash(const FString& K) { return FCrc::StrCrc32(*K); }
	};
	using FLines = TMap<FString, FString, FDefaultSetAllocator, FCased>;

	ETongue Now = ETongue::English;
	FLines Exact, Seen;
	TArray<FPattern> Patterns;
	TSet<FString> Lost;

	/** Adds every pair of "en" and "ko", however deep. */
	void Gather(const TSharedPtr<FJsonValue>& V)
	{
		if (V->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& W : V->AsArray()) { Gather(W); }
		}
		else if (V->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			FString En, Ko;
			if (O->TryGetStringField(TEXT("en"), En) && O->TryGetStringField(TEXT("ko"), Ko))
			{
				Exact.Add(En, Ko);
				return;
			}
			for (const auto& [Key, W] : O->Values) { Gather(W); }
		}
	}

	void Load()
	{
		if (Exact.Num())
		{
			return;
		}
		FString Text;
		TSharedPtr<FJsonObject> Data;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/ko.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data))
		{
			UE_LOG(LogTemp, Error, TEXT("NL3 cannot read ko.json"));
			return;
		}
		for (const TCHAR* Group : { TEXT("names"), TEXT("exact") })
		{
			for (const auto& [Key, Value] : Data->GetObjectField(Group)->Values)
			{
				Exact.Add(FString(Key), Value->AsString());
			}
		}
		// These keep both languages side by side
		for (const TCHAR* File : { TEXT("Data/quests.json"), TEXT("Data/neighbours.json"), TEXT("Data/chatter.json") })
		{
			TSharedPtr<FJsonValue> Pairs;
			if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / File)) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Pairs))
			{
				Gather(Pairs);
			}
		}
		for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("patterns")))
		{
			FString Rest = V->AsArray()[0]->AsString();
			FPattern P;
			P.Out = V->AsArray()[1]->AsString();
			for (int32 i = 0;; ++i)
			{
				const FString Gap = FString::Printf(TEXT("{%d}"), i);
				FString Left, Right;
				if (!Rest.Split(Gap, &Left, &Right))
				{
					break;
				}
				P.Parts.Add(Left);
				Rest = Right;
			}
			P.Parts.Add(Rest);
			Patterns.Add(MoveTemp(P));
		}
	}

	/** Fits a line to a pattern and collects what stands in its gaps. */
	bool Fit(const FString& T, const FPattern& P, TArray<FString>& Gaps)
	{
		const FString& Tail = P.Parts.Last();
		const FString& Head = P.Parts[0];
		// Unreal says that no text starts or ends with an empty string
		if ((!Head.IsEmpty() && !T.StartsWith(Head, ESearchCase::CaseSensitive)) || (!Tail.IsEmpty() && !T.EndsWith(Tail, ESearchCase::CaseSensitive)))
		{
			return false;
		}
		int32 At = Head.Len();
		const int32 End = T.Len() - Tail.Len();
		for (int32 i = 1; i < P.Parts.Num(); ++i)
		{
			const int32 Next = i == P.Parts.Num() - 1 ? End : T.Find(P.Parts[i], ESearchCase::CaseSensitive, ESearchDir::FromStart, At);
			if (Next == INDEX_NONE || Next <= At || Next > End)
			{
				return false;
			}
			Gaps.Add(T.Mid(At, Next - At));
			At = Next + P.Parts[i].Len();
		}
		return true;
	}
}

void Tongue::Choose(ETongue Wanted)
{
	Now = Wanted;
	if (IsKorean())
	{
		Load();
	}
}

bool Tongue::IsKorean()
{
	return Now == ETongue::Korean;
}

bool Tongue::HasHangul(const FString& T)
{
	for (const TCHAR C : T)
	{
		if ((C >= 0xAC00 && C <= 0xD7A3) || (C >= 0x3130 && C <= 0x318F))
		{
			return true;
		}
	}
	return false;
}

const TSet<FString>& Tongue::Missing()
{
	return Lost;
}

FString Tongue::Tr(const FString& English)
{
	if (!IsKorean() || English.IsEmpty() || HasHangul(English))
	{
		return English;
	}
	if (const FString* Line = Exact.Find(English))
	{
		return *Line;
	}
	if (const FString* Line = Seen.Find(English))
	{
		return *Line;
	}
	FString Out = English;
	bool bFound = false;
	for (const FPattern& P : Patterns)
	{
		TArray<FString> Gaps;
		if (Fit(English, P, Gaps))
		{
			Out = P.Out;
			for (int32 i = 0; i < Gaps.Num(); ++i)
			{
				Out.ReplaceInline(*FString::Printf(TEXT("{%d}"), i), *Tr(Gaps[i]), ESearchCase::CaseSensitive);
			}
			bFound = true;
			break;
		}
	}
	// Two lower-case letters in a row mean words, rather than a key, a number or a map letter
	if (!bFound)
	{
		for (int32 i = 1; i < English.Len(); ++i)
		{
			if (FChar::IsLower(English[i]) && FChar::IsLower(English[i - 1]) && !Lost.Contains(English))
			{
				Lost.Add(English);
				UE_LOG(LogTemp, Display, TEXT("NL3TEST no Korean for: %s"), *English);
				break;
			}
		}
	}
	if (Seen.Num() > 3000) // Timers make a new line every frame
	{
		Seen.Reset();
	}
	Seen.Add(English, Out);
	return Out;
}
