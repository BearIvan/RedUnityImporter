#include "Udon/RedUdonDataTypes.h"

FString URedUdonDataToken::MakeKey() const
{
	switch (Type)
	{
	case ERedUdonDataTokenType::String: return TEXT("S:") + String;
	case ERedUdonDataTokenType::Int32: return FString::Printf(TEXT("I:%d"), Int32);
	case ERedUdonDataTokenType::Float: return FString::Printf(TEXT("F:%g"), Float);
	case ERedUdonDataTokenType::Dictionary: return FString::Printf(TEXT("D:%p"), Dictionary.Get());
	default: return TEXT("N:");
	}
}
