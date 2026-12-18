#pragma once
#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "ApexBakeCommandlet.generated.h"

UCLASS()
class UApexBakeCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    UApexBakeCommandlet();
    virtual int32 Main(const FString& Params) override;
};
