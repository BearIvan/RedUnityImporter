#include "RedUnityPrefabInstance.h"

#include "Core/RedUnityAsset.h"
#include "RedUnityWorld.h"
#include "Components/RedUnityTransform.h"

void URedUnityPrefabInstance::UnPrefab(URedUnityObject* WorldOrPrefab)
{
	if (URedUnityAsset* Asset = WorldOrPrefab->GetTypedOuter<URedUnityAsset>())
	{
		TArray<URedUnityPrefabInstance*> PrefabInstances;
		for (const TPair<int64, URedUnityObject*>& Pair : Asset->Objects)
		{
			if (URedUnityPrefabInstance* PrefabInstance = Cast<URedUnityPrefabInstance>(Pair.Value))
			{
				PrefabInstances.Add(PrefabInstance);
			}
			else if (Pair.Value && Pair.Value->m_PrefabInstance)
			{
				Pair.Value->m_PrefabInstance->ObjectsToReplace.AddUnique(Pair.Value);
			}
		}
		TMap<UObject*, UObject*> OwnerObjectRemap;
		for (URedUnityPrefabInstance* PrefabInstance : PrefabInstances)
		{
			PrefabInstance->UnPrefab(WorldOrPrefab,OwnerObjectRemap);
		}
		PostUnPrefab(WorldOrPrefab,OwnerObjectRemap);
	}
	
}

void URedUnityPrefabInstance::UnPrefab(URedUnityObject* WorldOrPrefab,TMap<UObject*, UObject*>& OwnerObjectRemap)
{
	if (!WorldOrPrefab || !m_SourcePrefab)
	{
		return;
	}
	
	if (bUnPrefabed)
	{
		return;
	}

	URedUnityAsset* WorldAsset = WorldOrPrefab->GetTypedOuter<URedUnityAsset>();
	URedUnityAsset* SourceAsset = m_SourcePrefab->GetTypedOuter<URedUnityAsset>();
	
	if (!ensure(WorldAsset) || !ensure(SourceAsset))
	{
		return;
	}

	UnPrefab(m_SourcePrefab);
	
	TMap<UObject*, UObject*> ObjectRemap;
	TArray<URedUnityObject*> ClonedObjects;
	TArray<URedUnityObject*> SourceObjectsToDuplicate;
	URedUnityPrefab* SourcePrefab = m_SourcePrefab;

	for (const TPair<int64, URedUnityObject*>& Pair : SourceAsset->Objects)
	{
		if (Pair.Value && Pair.Value != SourcePrefab)
		{
			SourceObjectsToDuplicate.Add(Pair.Value);
		}
	}

	auto GetOuterDepth = [SourceAsset](URedUnityObject* Object)
	{
		int32 Depth = 0;
		for (URedUnityObject* Outer = Cast<URedUnityObject>(Object ? Object->GetOuter() : nullptr);
			Outer && SourceAsset->Objects.FindRef(Outer->FiledId) == Outer;
			Outer = Cast<URedUnityObject>(Outer->GetOuter()))
		{
			++Depth;
		}
		return Depth;
	};

	SourceObjectsToDuplicate.Sort([&GetOuterDepth](const URedUnityObject& Left, const URedUnityObject& Right)
	{
		return GetOuterDepth(const_cast<URedUnityObject*>(&Left)) < GetOuterDepth(const_cast<URedUnityObject*>(&Right));
	});

	for (URedUnityObject* SourceObject : SourceObjectsToDuplicate)
	{
		URedUnityObject* ClonedObject = NewObject<URedUnityObject>( WorldAsset,SourceObject->GetClass(),NAME_None,RF_Transactional,SourceObject);
		ClonedObject->FiledId = WorldAsset->AllocateFileId();
		ClonedObject->m_CorrespondingSourceObject = nullptr;
		ClonedObject->m_PrefabInstance = nullptr;
		ClonedObject->m_PrefabAsset = FRedUnityAssetReference();
		WorldAsset->Objects.Add(ClonedObject->FiledId, ClonedObject);
		ObjectRemap.Add(SourceObject, ClonedObject);
		ClonedObjects.Add(ClonedObject);
	}

	
	;
	for (URedUnityObject* ObjectToReplace :ObjectsToReplace)
	{
		if (ObjectToReplace->m_CorrespondingSourceObject)
		{
			if (UObject* const* ClonedObject = ObjectRemap.Find(ObjectToReplace->m_CorrespondingSourceObject))
			{
				OwnerObjectRemap.Add(ObjectToReplace, *ClonedObject);
			}
		}
	}

	{
		TSet<UObject*> VisitedObjects;
		TFunction<void(UObject*)> RemapObjectReferencesRecursive = [&ObjectRemap, &VisitedObjects, &RemapObjectReferencesRecursive](UObject* Object)
		{
			if (!Object || VisitedObjects.Contains(Object))
			{
				return;
			}

			VisitedObjects.Add(Object);

			TFunction<void(FProperty*, void*)> RemapProperty;
			RemapProperty = [&ObjectRemap, &RemapProperty, &RemapObjectReferencesRecursive](FProperty* Property, void* ValuePtr)
			{
				if (FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(Property))
				{
					if (UObject* ReferencedObject = ObjectProperty->GetObjectPropertyValue(ValuePtr))
					{
						if (UObject* const* RemappedObject = ObjectRemap.Find(ReferencedObject))
						{
							ReferencedObject = *RemappedObject;
							ObjectProperty->SetObjectPropertyValue(ValuePtr, ReferencedObject);
						}

						if (ObjectRemap.Contains(ReferencedObject))
						{
							RemapObjectReferencesRecursive(ReferencedObject);
						}
					}
				}
				else if (FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
				{
					FScriptArrayHelper ArrayHelper(ArrayProperty, ValuePtr);
					for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
					{
						RemapProperty(ArrayProperty->Inner, ArrayHelper.GetRawPtr(Index));
					}
				}
				else if (FStructProperty* StructProperty = CastField<FStructProperty>(Property))
				{
					for (TFieldIterator<FProperty> It(StructProperty->Struct); It; ++It)
					{
						FProperty* InnerProperty = *It;
						RemapProperty(InnerProperty, InnerProperty->ContainerPtrToValuePtr<void>(ValuePtr));
					}
				}
			};

			for (TFieldIterator<FProperty> It(Object->GetClass()); It; ++It)
			{
				FProperty* Property = *It;
				RemapProperty(Property, Property->ContainerPtrToValuePtr<void>(Object));
			}
		};

		for (URedUnityObject* ClonedObject : ClonedObjects)
		{
			RemapObjectReferencesRecursive(ClonedObject);
		}
	}

	auto RemapObjectValue = [&ObjectRemap](UObject* Object)
	{
		if (UObject* const* RemappedObject = ObjectRemap.Find(Object))
		{
			return *RemappedObject;
		}
		return Object;
	};

	auto SetModificationValue = [this, &RemapObjectValue](
		FProperty* Property,
		void* ValuePtr,
		const FRedUnityPrefabPropertyModification& Modification)
	{
		if (FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(Property))
		{
			ObjectProperty->SetObjectPropertyValue(ValuePtr, RemapObjectValue(Modification.objectReference.GetObject(this)));
			return true;
		}
		if (FFloatProperty* FloatProperty = CastField<FFloatProperty>(Property))
		{
			FloatProperty->SetFloatingPointPropertyValue(ValuePtr, FCString::Atof(*Modification.value));
			return true;
		}
		if (FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			if (StructProperty->Struct == StaticStruct<FRedUnityAssetReference>())
			{
				*static_cast<FRedUnityAssetReference*>(ValuePtr) = Modification.objectReference;
				return true;
			}
			return false;
		}
		if (FDoubleProperty* DoubleProperty = CastField<FDoubleProperty>(Property))
		{
			DoubleProperty->SetFloatingPointPropertyValue(ValuePtr, FCString::Atod(*Modification.value));
			return true;
		}
		if (FIntProperty* IntProperty = CastField<FIntProperty>(Property))
		{
			IntProperty->SetPropertyValue(ValuePtr, FCString::Atoi(*Modification.value));
			return true;
		}
		if (FInt64Property* Int64Property = CastField<FInt64Property>(Property))
		{
			Int64Property->SetPropertyValue(ValuePtr, FCString::Atoi64(*Modification.value));
			return true;
		}
		if (FStrProperty* StrProperty = CastField<FStrProperty>(Property))
		{
			StrProperty->SetPropertyValue(ValuePtr, Modification.value);
			return true;
		}
		if (FNameProperty* NameProperty = CastField<FNameProperty>(Property))
		{
			NameProperty->SetPropertyValue(ValuePtr, FName(*Modification.value));
			return true;
		}
		if (FBoolProperty* BoolProperty = CastField<FBoolProperty>(Property))
		{
			BoolProperty->SetPropertyValue(ValuePtr, Modification.value != TEXT("0"));
			return true;
		}

		return false;
	};

	TFunction<bool(UStruct*, void*, const TArray<FString>&, int32, const FRedUnityPrefabPropertyModification&)> ApplyModificationPath = [&ApplyModificationPath, &SetModificationValue](
		UStruct* Type,
		void* Container,
		const TArray<FString>& Path,
		int32 PathIndex,
		const FRedUnityPrefabPropertyModification& Modification)
	{
		if (!Type || !Container || !Path.IsValidIndex(PathIndex))
		{
			return false;
		}

		FProperty* Property = Type->FindPropertyByName(FName(*Path[PathIndex]));
		if (!Property)
		{
			return false;
		}

		void* ValuePtr = Property->ContainerPtrToValuePtr<void>(Container);
		if (PathIndex == Path.Num() - 1)
		{
			return SetModificationValue(Property, ValuePtr, Modification);
		}

		if (FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			return ApplyModificationPath(
				StructProperty->Struct,
				ValuePtr,
				Path,
				PathIndex + 1,
				Modification);
		}

		return false;
	};
	
	for (const FRedUnityPrefabPropertyModification& Modification : m_Modification.m_Modifications)
	{
		URedUnityObject* TargetObject = Cast<URedUnityObject>(ObjectRemap.FindRef(Modification.target));
		if (!TargetObject)
		{
			continue;
		}
	
		TArray<FString> Path;
		Modification.propertyPath.ParseIntoArray(Path, TEXT("."), true);
		ApplyModificationPath(TargetObject->GetClass(),
			TargetObject,
			Path,
			0,
			Modification);
	}

	bUnPrefabed = true;
	
}

void URedUnityPrefabInstance::PostUnPrefab(URedUnityObject* WorldOrPrefab, const TMap<UObject*, UObject*>& OwnerObjectRemap)
{
	URedUnityAsset* WorldAsset = WorldOrPrefab->GetTypedOuter<URedUnityAsset>();
	
	for (const TPair<int64, URedUnityObject*>& Pair : WorldAsset->Objects)
	{
		if (URedUnityObject* WorldObject = Pair.Value)
		{
			if (!OwnerObjectRemap.Contains(WorldObject))
			{
				TFunction<void(FProperty*, void*)> RemapProperty = [&RemapProperty, &OwnerObjectRemap](FProperty* Property, void* ValuePtr)
				{
					if (FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(Property))
					{
						if (UObject* Object = ObjectProperty->GetObjectPropertyValue(ValuePtr))
						{
							if (UObject* const* RemappedObject = OwnerObjectRemap.Find(Object))
							{
								ObjectProperty->SetObjectPropertyValue(ValuePtr, *RemappedObject);
							}
						}
					}
					else if (FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
					{
						FScriptArrayHelper ArrayHelper(ArrayProperty, ValuePtr);
						for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
						{
							RemapProperty(ArrayProperty->Inner, ArrayHelper.GetRawPtr(Index));
						}
					}
					else if (FStructProperty* StructProperty = CastField<FStructProperty>(Property))
					{
						for (TFieldIterator<FProperty> It(StructProperty->Struct); It; ++It)
						{
							FProperty* InnerProperty = *It;
							RemapProperty(InnerProperty, InnerProperty->ContainerPtrToValuePtr<void>(ValuePtr));
						}
					}
				};

				for (TFieldIterator<FProperty> It(WorldObject->GetClass()); It; ++It)
				{
					FProperty* Property = *It;
					RemapProperty(Property, Property->ContainerPtrToValuePtr<void>(WorldObject));
				}
				
			}
		}
	}
	
	if (URedUnityWorld* World = Cast<URedUnityWorld>(WorldOrPrefab))
	{
		for (auto& [Key,Value] : OwnerObjectRemap)
		{
			URedUnityObject* UnityObjectKey = CastChecked<URedUnityObject>(Key);
			URedUnityObject* UnityObjectValue = CastChecked<URedUnityObject>(Value);
			if (World->m_Roots.Remove(UnityObjectKey) != INDEX_NONE)
			{		
				World->m_Roots.Add(UnityObjectValue);
			}
		}
	}
}
