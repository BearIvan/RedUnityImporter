#pragma once

#include "CoreMinimal.h"
#include "Udon/RedUdonObject.h"
#include "RedUdonDataTypes.generated.h"

class URedUdonDataDictionary;

UENUM()
enum class ERedUdonDataTokenType : uint8
{
	Null,
	String,
	Int32,
	Float,
	Dictionary
};

UCLASS(BlueprintType, EditInlineNew, DefaultToInstanced)
class REDUNITYGAME_API URedUdonDataToken : public URedUdonObject
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Udon|Data") ERedUdonDataTokenType Type = ERedUdonDataTokenType::Null;
	UPROPERTY(EditAnywhere, Category = "Udon|Data") FString String;
	UPROPERTY(EditAnywhere, Category = "Udon|Data") int32 Int32 = 0;
	UPROPERTY(EditAnywhere, Category = "Udon|Data") float Float = 0.0f;
	UPROPERTY(EditAnywhere, Instanced, Category = "Udon|Data") TObjectPtr<URedUdonDataDictionary> Dictionary;

	FString MakeKey() const;
};

UCLASS(BlueprintType, EditInlineNew, DefaultToInstanced)
class REDUNITYGAME_API URedUdonDataList : public URedUdonObject
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Instanced, Category = "Udon|Data") TArray<TObjectPtr<URedUdonDataToken>> Items;
};

UCLASS(BlueprintType, EditInlineNew, DefaultToInstanced)
class REDUNITYGAME_API URedUdonDataDictionary : public URedUdonObject
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Instanced, Category = "Udon|Data") TMap<FString, TObjectPtr<URedUdonDataToken>> Values;
	UPROPERTY(EditAnywhere, Instanced, Category = "Udon|Data") TMap<FString, TObjectPtr<URedUdonDataToken>> Keys;
};
