#pragma once

#include "Engine/DataAsset.h"
#include "PackList.generated.h"

/**
 * Names the models from the Fab packs that the town uses. The game finds them by the paths in Content/Data, which the packager
 * cannot see. tools/list_packs.py fills this in, and being in Content/City it is always packaged, together with all that it names.
 */
UCLASS(BlueprintType)
class UPackList : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Packs") TArray<TSoftObjectPtr<UObject>> Used;
};
