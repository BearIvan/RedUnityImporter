#include "RedUnityYamlParser.h"


FRedUnityYamlValue& FRedUnityYamlValue::operator[](const FString& Key)
{
	static FRedUnityYamlValue Empty;
	if (TSharedPtr<FRedUnityYamlValue>* Result = Object.Find(Key))
	{
		return *Result->Get();
	}
	return Empty;
}

const FRedUnityYamlValue& FRedUnityYamlValue::operator[](const FString& Key) const
{
	static FRedUnityYamlValue Empty;
	if (const TSharedPtr<FRedUnityYamlValue>* Result = Object.Find(Key))
	{
		return *Result->Get();
	}
	return Empty;
}

FRedUnityYamlValue& FRedUnityYamlValue::operator[](const TCHAR* Key)
{
	static FRedUnityYamlValue Empty;
	if (TSharedPtr<FRedUnityYamlValue>* Result = Object.Find(Key))
	{
		return *Result->Get();
	}
	return Empty;
}

const FRedUnityYamlValue& FRedUnityYamlValue::operator[](const TCHAR* Key) const
{
	static FRedUnityYamlValue Empty;
	if (const TSharedPtr<FRedUnityYamlValue>* Result = Object.Find(Key))
	{
		return *Result->Get();
	}
	return Empty;
}

FRedUnityYamlValue& FRedUnityYamlValue::operator[](int32 Index)
{
	static FRedUnityYamlValue Empty;
	return Array.IsValidIndex(Index) ? *Array[Index].Get() : Empty;
}

const FRedUnityYamlValue& FRedUnityYamlValue::operator[](int32 Index) const
{
	static FRedUnityYamlValue Empty;
	return Array.IsValidIndex(Index) ? *Array[Index].Get() : Empty;
}

int32 FRedUnityYamlValue::Num() const
{
	return Array.Num();
}

bool FRedUnityYamlValue::Has(const FString& Key) const
{
	return Object.Find(Key) != nullptr;
}

FRedUnityYamlValue::operator int64() const
{
	return FCString::Atoi64(*Scalar);
}

FRedUnityYamlValue::operator float() const
{
	return FCString::Atof(*Scalar);
}

FRedUnityYamlValue::operator double() const
{
	return FCString::Atod(*Scalar);
}

FRedUnityYamlValue::operator bool() const
{
	return bIsScalar || bIsObject || bIsArray;
}

FRedUnityYamlValue::operator TArray<uint8>() const
{
	if (!ensure(Scalar.Len() % 2 == 0))
	{
		return TArray<uint8>();
	}
	
	TArray<uint8> Bytes;
	Bytes.SetNumUninitialized(Scalar.Len() / 2);

	FString::ToHexBlob(
		Scalar,
		Bytes.GetData(),
		Bytes.Num());
	
	return MoveTemp(Bytes);
}

FRedUnityYamlValue::operator FGuid() const
{
	if (!ensure(Scalar.Len() == 32))
	{
		return FGuid();
	}

	FGuid Guid;
	FString::ToHexBlob(Scalar, reinterpret_cast<uint8*>(&Guid.A), sizeof(Guid));
	return Guid;
}


FRedUnityYamlParser::FRedUnityYamlParser()
{
}

FRedUnityYamlParser::~FRedUnityYamlParser()
{
}

bool FRedUnityYamlParser::Parse(const FString& FileName)
{
	FString FileText;
	if(!FFileHelper::LoadFileToString(FileText,*FileName))
	{
		return false;
	}
	
	ParseIntoYamlLogicalLines(FileText, Lines);
	LineIndex = 0;
	
	ParseObject(Root, 0);
	
	if (Lines.Num() !=  LineIndex)
	{
		UE_LOG(LogRedUnityImporter, Error, TEXT("Yaml file %s has %d lines, but only %d were parsed"), *FileName, Lines.Num(), LineIndex);
		return false;
	}
	
	return true;
}

bool FRedUnityYamlParser::ParseObject(FRedUnityYamlValue& OutObject, int32 OffsetIndex)
{
	auto  GetIndent = [](const FString& Line)
	{
		int32 Count = 0;
		while (Count < Line.Len() && Line[Count] == TEXT(' '))
		{
			Count++;
		}
		return Count;
	};
	
	OutObject.bIsObject = true;

	FRedUnityYamlValue Value;
	while (LineIndex < Lines.Num())
	{
		FString Line = Lines[LineIndex];

		if (Line.TrimStartAndEnd().IsEmpty())
		{
			LineIndex++;
			continue;
		}

		if (Line.StartsWith(TEXT("%YAML")) ||
			Line.StartsWith(TEXT("%TAG")))
		{
			LineIndex++;
			continue;
		}
		
		
		const int32 Indent = GetIndent(Line);

		if (Indent < OffsetIndex)
		{
			return true;
		}

		if (Indent > OffsetIndex)
		{
			return true;
		}
		
		if (Line.StartsWith(TEXT("---")))
		{
			static const FRegexPattern Pattern(
				TEXT(R"(^---\s+!u!(\d+)\s+&(-?\d+))"));

			FRegexMatcher Matcher(Pattern, Line);

			if (Matcher.FindNext())
			{
				Value.ClassId = FCString::Atoi(*Matcher.GetCaptureGroup(1));
				Value.FileId = FCString::Atoi64(*Matcher.GetCaptureGroup(2));
			}

			LineIndex++;
			continue;
		}
		

		Line = Line.Mid(Indent);

		int32 ColonIndex;
		if (!Line.FindChar(TEXT(':'), ColonIndex))
		{
			LineIndex++;
			continue;
		}

		FString Key = Line.Left(ColonIndex).TrimStartAndEnd();
		FString ValueText = Line.Mid(ColonIndex + 1).TrimStartAndEnd();

		LineIndex++;


		// key:
		//   nested...
		if (ValueText.IsEmpty())
		{
			if (LineIndex < Lines.Num())
			{
				FString NextLine = Lines[LineIndex].TrimStart();

				if (NextLine.StartsWith(TEXT("-")))
				{
					Value.bIsArray = true;

					
					FRedUnityYamlValue Item;
					while (LineIndex < Lines.Num())
					{
						FString ArrayLine = Lines[LineIndex];
						int32 ArrayIndent = GetIndent(ArrayLine);
						
						ArrayLine = ArrayLine.Mid(ArrayIndent).TrimStart();

						if (!ArrayLine.StartsWith(TEXT("-")))
						{
							break;
						}
						
						ArrayLine = ArrayLine.Mid(1);
						ArrayIndent = ArrayIndent + 1 + GetIndent(ArrayLine);;
						ArrayLine = ArrayLine.TrimStart();
						
						if (ArrayIndent < OffsetIndex + 2)
						{
							break;
						}
						
						if (ArrayLine.StartsWith(TEXT("{")))
						{
							ParseInlineValue(ArrayLine, Item);
						}
						else if (ArrayLine.StartsWith(TEXT("[")))
						{
							ParseInlineValue(ArrayLine, Item);
						}
						else
						{
							// - component: {fileID: 38154}
							int32 ItemColonIndex;
							if (ArrayLine.FindChar(TEXT(':'), ItemColonIndex))
							{
								Item.bIsObject = true;

								FString ItemKey =
									ArrayLine.Left(ItemColonIndex).TrimStartAndEnd();

								FString ItemValueText =
									ArrayLine.Mid(ItemColonIndex + 1).TrimStartAndEnd();

								FRedUnityYamlValue ItemValue;
								ParseInlineValue(ItemValueText, ItemValue);

								Item.Object.Add(ItemKey,   MakeShared<FRedUnityYamlValue>(MoveTemp(ItemValue)));
							}
							else
							{
								Item.bIsScalar = true;
								Item.Scalar = ArrayLine;
							}
						}
						
						LineIndex++;
						ParseObject(Item, OffsetIndex + 2);
						Value.Array.Add(MakeShared<FRedUnityYamlValue>(MoveTemp(Item)));
					}
				}
				else
				{
					ParseObject(Value, OffsetIndex + 2);
				}
			}
		}
		else
		{
			ParseInlineValue(ValueText, Value);
		}

		if (Value.FileId != INDEX_NONE)
		{
			Value.ClassName = Key;
			OutObject.ObjectByID.Add(Value.FileId, MakeShared<FRedUnityYamlValue>(MoveTemp(Value)));
		}
		else
		{
			OutObject.Object.Add(Key, MakeShared<FRedUnityYamlValue>(MoveTemp(Value)));
		}
	}

	return true;
}

bool FRedUnityYamlParser::ParseInlineValue(const FString& Text, FRedUnityYamlValue& OutValue)
{
	const FString Trimmed = Text.TrimStartAndEnd();

	// {fileID: 38154}
	if (Trimmed.StartsWith(TEXT("{")) && Trimmed.EndsWith(TEXT("}")))
	{
		OutValue.bIsObject = true;

		FString Inner = Trimmed.Mid(1, Trimmed.Len() - 2);

		TArray<FString> Pairs;
		Inner.ParseIntoArray(Pairs, TEXT(","), true);

		for (FString Pair : Pairs)
		{
			int32 ColonIndex;
			if (!Pair.FindChar(TEXT(':'), ColonIndex))
			{
				continue;
			}

			FString Key = Pair.Left(ColonIndex).TrimStartAndEnd();
			FString ValueText = Pair.Mid(ColonIndex + 1).TrimStartAndEnd();

			FRedUnityYamlValue Child;
			ParseInlineValue(ValueText, Child);

			OutValue.Object.Add(Key, MakeShared<FRedUnityYamlValue>(MoveTemp(Child)));
		}

		return true;
	}

	// [1, 2, 3]
	if (Trimmed.StartsWith(TEXT("[")) && Trimmed.EndsWith(TEXT("]")))
	{
		OutValue.bIsArray = true;

		FString Inner = Trimmed.Mid(1, Trimmed.Len() - 2);

		TArray<FString> Items;
		Inner.ParseIntoArray(Items, TEXT(","), true);

		for (FString ItemText : Items)
		{
			FRedUnityYamlValue Item;
			ParseInlineValue(ItemText, Item);
			OutValue.Array.Add(MakeShared<FRedUnityYamlValue>(MoveTemp(Item)));
		}

		return true;
	}

	OutValue.bIsScalar = true;
	OutValue.Scalar = Trimmed;
	return true;
}

void FRedUnityYamlParser::ParseIntoYamlLogicalLines(const FString& FileText, TArray<FString>& OutLines)
{
	OutLines.Reset();

	TArray<FString> RawLines;
	FileText.ParseIntoArrayLines(RawLines);

	FString CurrentLine;
	int32 BraceDepth = 0;
	int32 BracketDepth = 0;
	bool bInsideString = false;

	for (FString RawLine : RawLines)
	{
		FString Line = RawLine.TrimEnd();

		if (CurrentLine.IsEmpty())
		{
			CurrentLine = Line;
		}
		else
		{
			CurrentLine += TEXT(" ");
			CurrentLine += Line.TrimStart();
		}

		for (int32 i = 0; i < Line.Len(); ++i)
		{
			const TCHAR Ch = Line[i];

			if (Ch == TEXT('"'))
			{
				bInsideString = !bInsideString;
				continue;
			}

			if (bInsideString)
			{
				continue;
			}

			if (Ch == TEXT('{'))
			{
				BraceDepth++;
			}
			else if (Ch == TEXT('}'))
			{
				BraceDepth--;
			}
			else if (Ch == TEXT('['))
			{
				BracketDepth++;
			}
			else if (Ch == TEXT(']'))
			{
				BracketDepth--;
			}
		}

		if (BraceDepth <= 0 && BracketDepth <= 0 && !bInsideString)
		{
			OutLines.Add(CurrentLine);
			CurrentLine.Reset();

			BraceDepth = 0;
			BracketDepth = 0;
		}
	}

	if (!CurrentLine.IsEmpty())
	{
		OutLines.Add(CurrentLine);
	}
}
