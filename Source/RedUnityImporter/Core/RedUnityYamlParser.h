#pragma once

/**
 * 
 */

struct FRedUnityYamlValue
{
	int64											ClassId = INDEX_NONE; 
	int64											FileId  = INDEX_NONE; 
	FString											ClassName;
	
	TArray<TSharedPtr<FRedUnityYamlValue>>			Array;
	TMap<FString, TSharedPtr<FRedUnityYamlValue>>	Object;
	TMap<int64, TSharedPtr<FRedUnityYamlValue>>		ObjectByID;
	FString											Scalar;
	
	
	FRedUnityYamlValue&								operator[]		(const FString& Key);
	const FRedUnityYamlValue&						operator[]		(const FString& Key) const;
	FRedUnityYamlValue&								operator[]		(const TCHAR* Key);
	const FRedUnityYamlValue&						operator[]		(const TCHAR* Key) const;
	FRedUnityYamlValue&								operator[]		(int32 Index);
	const FRedUnityYamlValue&						operator[]		(int32 Index) const;
	int32											Num				() const;
	bool											Has				(const FString& Key) const;	
	
													operator int64	() const;
													operator float	() const;
													operator double	() const;
													operator bool	() const;
	operator										TArray<uint8>	() const;
	operator										FGuid			() const;
	
	bool											bIsScalar = false;
	bool											bIsArray = false;
	bool											bIsObject = false;
};

class REDUNITYIMPORTER_API FRedUnityYamlParser
{
public:
							FRedUnityYamlParser		();
							~FRedUnityYamlParser		();
		bool				Parse						(const FString& FileName);
	
	FRedUnityYamlValue	Root;
private:
	bool					ParseObject					(FRedUnityYamlValue& Object,int32 OffsetIndex = 0);
	bool					ParseInlineValue			(const FString& Text, FRedUnityYamlValue& OutValue);
	void					ParseIntoYamlLogicalLines	(const FString& FileText, TArray<FString>& OutLines);
	TArray<FString> 		Lines;
	int32					LineIndex = INDEX_NONE;
};
