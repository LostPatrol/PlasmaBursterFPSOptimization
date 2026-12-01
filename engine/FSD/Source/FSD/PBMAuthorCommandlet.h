// Declares the headless authoring entry point and the stock effect field used by K2.
#pragma once

#include "Commandlets/Commandlet.h"
#include "Components/ActorComponent.h"
#include "Particles/ParticleSystem.h"
#include "PBMAuthorCommandlet.generated.h"

// Editor reflection fixture for the exact /Script/FSD.ScaledEffect path.
USTRUCT(BlueprintType)
struct FScaledEffect
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "Effect")
    UParticleSystem* ParticleSystem = nullptr;

    UPROPERTY(BlueprintReadWrite, Category = "Effect")
    float Scale = 1.f;
};

// Only the stock presentation field is referenced by the cooked library.
UCLASS()
class UProjectileExplosion : public UActorComponent
{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadWrite, Category = "Effect")
    FScaledEffect ExplosionEffect;
};

UCLASS()
class UPBMAuthorCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    // Generates the owned Blueprint and widget assets.
    virtual int32 Main(const FString& Params) override;
};
