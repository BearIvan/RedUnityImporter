#include "RedUnityObject.h"

#include "RedUnityAsset.h"
#include "RedUnityImporterSubsystem.h"
#include "RedUnityYamlParser.h"
#include "Importer/RedUnityImporter.h"
#include "Importer/RedUnityNativeImporter.h"
#include "Serialization/MemoryReader.h"


FRedUnityQuat::operator FQuat() const
{
	FMatrix Basis(
	FPlane(0, 0, 1, 0), // UE X = Unity Z
	FPlane(1, 0, 0, 0), // UE Y = Unity X
	FPlane(0, 1, 0, 0), // UE Z = Unity Y
	FPlane(0, 0, 0, 1)
	);

	const FMatrix UnityMatrix = FQuatRotationMatrix(FQuat(x,y,z,w));
	
	FMatrix UERot =
		Basis * UnityMatrix * Basis.Inverse();
	
	return UERot.ToQuat();
}


URedUnityObject* FRedUnityAssetReference::GetObject(URedUnityObject* From) const
{
	if (guid.IsValid())
	{
		if (URedUnityImporterSubsystem* OwnerSubsystem = From->GetTypedOuter<URedUnityImporterSubsystem>())
		{
			if (URedUnityImporter* RedUnityImporter = OwnerSubsystem->AssetsByGuid.FindRef(guid))
			{
				if (URedUnityAsset* Asset = RedUnityImporter->GetOrLoadAsset())
				{
					return Asset->GetObject(fileID);
				}
			}
		}
		
	}
	else
	{
		if (URedUnityAsset* Asset = From->GetTypedOuter<URedUnityAsset>())
		{
			return Asset->GetObject(fileID);
		}
	}
	return nullptr;
	
}

void URedUnityObject::YamlSerialize(const FRedUnityYamlValue& From)
{
	UClass* ThisClass = GetClass();
	YamlSerialize(ThisClass, this, From);
}

void URedUnityObject::YamlSerialize(UStruct* ThisType, void* InContainer, const FRedUnityYamlValue& From)
{
	URedUnityAsset* OwnerAsset = GetTypedOuter<URedUnityAsset>();
	URedUnityImporterSubsystem* OwnerSubsystem = GetTypedOuter<URedUnityImporterSubsystem>();
	const FString FileSourcePath = OwnerAsset ? OwnerAsset->FilePathName : TEXT("Unknown");

	auto GetOrLoadObject = [this, OwnerAsset, &OwnerSubsystem](const FRedUnityYamlValue& InObjectValue)->URedUnityObject*
	{
		if (OwnerAsset && InObjectValue.Has(TEXT("fileID")))
		{
			if (InObjectValue.Has(TEXT("guid")))
			{
				if (URedUnityImporter* RedUnityImporter = OwnerSubsystem->AssetsByGuid.FindRef(InObjectValue[TEXT("guid")]))
				{
					if (URedUnityAsset* Asset = RedUnityImporter->GetOrLoadAsset())
					{
						return Asset->GetObject(InObjectValue[TEXT("fileID")]);
					}
				}
				return nullptr;
			}
			return  OwnerAsset->Objects.FindRef(InObjectValue[TEXT("fileID")]);
		}
		
	
		return nullptr;
	};

	TFunction<void(FProperty*, const FRedUnityYamlValue&, void*,int32)> SetProperty = [this,&SetProperty,&FileSourcePath,&GetOrLoadObject](FProperty* Property, const FRedUnityYamlValue& PropertyValue, void* InContainer,int32 ArrayIndex = 0)
	{
		FString PropertyName = Property->GetName();

		auto CheckIsScalar = [&]()
		{
			if (!PropertyValue.bIsScalar)
			{
				UE_LOG(
					LogRedUnityImporter,
					Error,
					TEXT("Property %s (%s) in %s[%lld] expects a scalar YAML value, but got Object=%d Array=%d Scalar=%d"),
					*PropertyName,
					*Property->GetCPPType(),
					*FileSourcePath,
					FiledId,
					PropertyValue.bIsObject,
					PropertyValue.bIsArray,
					PropertyValue.bIsScalar);

				ensureMsgf(
					false,
					TEXT("Property %s (%s) in %s[%lld] expects a scalar YAML value"),
					*PropertyName,
					*Property->GetCPPType(),
					*FileSourcePath,
					FiledId);

				return false;
			}
			return true;
		};

		auto CheckIsObject = [&]()
		{
			if (!PropertyValue.bIsObject)
			{
				UE_LOG(
					LogRedUnityImporter,
					Error,
					TEXT("Property %s (%s) in %s[%lld] expects a scalar YAML value, but got Object=%d Array=%d Scalar=%d"),
					*PropertyName,
					*Property->GetCPPType(),
					*FileSourcePath,
					FiledId,
					PropertyValue.bIsObject,
					PropertyValue.bIsArray,
					PropertyValue.bIsScalar);

				ensureMsgf(
					false,
					TEXT("Property %s (%s) in %s[%lld] expects a object YAML value"),
					*PropertyName,
					*Property->GetCPPType(),
					*FileSourcePath,
					FiledId);

				return false;
			}
			return true;
		};


		if (FFloatProperty* FloatProperty = CastField<FFloatProperty>(Property))
		{
			if (CheckIsScalar())
			{
				FloatProperty->SetPropertyValue_InContainer(InContainer, PropertyValue,ArrayIndex);
			}
		}
		else if (FDoubleProperty* DoubleProperty = CastField<FDoubleProperty>(Property))
		{
			if (CheckIsScalar())
			{
				DoubleProperty->SetPropertyValue_InContainer(InContainer, PropertyValue,ArrayIndex);
			}
		}
		else if (FInt64Property* Int64Property = CastField<FInt64Property>(Property))
		{
			if (CheckIsScalar())
			{
				Int64Property->SetPropertyValue_InContainer(InContainer, PropertyValue,ArrayIndex);
			}
		}
		else if (FIntProperty* IntProperty = CastField<FIntProperty>(Property))
		{
			if (CheckIsScalar())
			{
				IntProperty->SetPropertyValue_InContainer(InContainer, (int64)PropertyValue,ArrayIndex);
			}
		}
		else if (FBoolProperty* BoolProperty = CastField<FBoolProperty>(Property))
		{
			if (CheckIsScalar())
			{
				BoolProperty->SetPropertyValue_InContainer(InContainer, static_cast<int64>(PropertyValue) != 0, ArrayIndex);
			}
		}

		else if (FStrProperty* StrProperty = CastField<FStrProperty>(Property))
		{
			if (CheckIsScalar())
			{
				StrProperty->SetPropertyValue_InContainer(InContainer, PropertyValue.Scalar,ArrayIndex);
			}
		}
		else if (FNameProperty* NameProperty = CastField<FNameProperty>(Property))
		{
			if (CheckIsScalar())
			{
				NameProperty->SetPropertyValue_InContainer(InContainer, *PropertyValue.Scalar,ArrayIndex);
			}
		}
		else if (FObjectProperty* ObjectProperty = CastField<FObjectProperty>(Property))
		{
			if (CheckIsObject())
			{
				ObjectProperty->SetPropertyValue_InContainer(InContainer, GetOrLoadObject(PropertyValue),ArrayIndex);
			}
		}
		else if (FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
		{
			FScriptArrayHelper ArrayHelper(ArrayProperty, Property->ContainerPtrToValuePtr<void>(InContainer,ArrayIndex));
			if (PropertyValue.bIsScalar && ArrayProperty->Inner->IsA<FByteProperty>())
			{
				TArray<uint8> Data = PropertyValue;
				ArrayHelper.EmptyAndAddValues(Data.Num());

				FMemory::Memcpy(
					ArrayHelper.GetRawPtr(),
					Data.GetData(),
					Data.Num());
			}
			else if (PropertyValue.bIsArray) 
			{
				ArrayHelper.EmptyAndAddValues(PropertyValue.Num());
			
				for (int32 PropertyArrayIndex = 0; PropertyArrayIndex < PropertyValue.Num(); ++PropertyArrayIndex)
				{
					SetProperty(ArrayProperty->Inner, PropertyValue[PropertyArrayIndex], ArrayHelper.GetRawPtr(PropertyArrayIndex), 0);
				}
			}
			else
			{
				UE_LOG(
					LogRedUnityImporter,
					Error,
					TEXT("Property %s (%s) in %s[%lld] expects YAML Array or scalar hex blob for TArray<uint8>, but got Object=%d Array=%d Scalar=%d"),
					*PropertyName,
					*Property->GetCPPType(),
					*FileSourcePath,
					FiledId,
					PropertyValue.bIsObject,
					PropertyValue.bIsArray,
					PropertyValue.bIsScalar);

				ensureMsgf(
					false,
					TEXT("Property %s (%s) expects YAML Array or scalar hex blob"),
					*PropertyName,
					*Property->GetCPPType());
			}
		}
		else if (FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			if(StructProperty->Struct->UseNativeSerialization())
			{
				TArray<uint8> Data = PropertyValue;
				UScriptStruct::ICppStructOps* TheCppStructOps = StructProperty->Struct->GetCppStructOps();
				FMemoryReader Ar(Data);
				TheCppStructOps->Serialize(Ar, StructProperty->ContainerPtrToValuePtr<void>(InContainer, ArrayIndex), nullptr, nullptr);
			}
			else
			{
				YamlSerialize(StructProperty->Struct,StructProperty->ContainerPtrToValuePtr<void>(InContainer,ArrayIndex),PropertyValue);
			}
		}
		else
		{
			UE_LOG(LogRedUnityImporter, Error, TEXT("Property %s has unimplemented type %s in %s[%lld]"), *PropertyName, *Property->GetCPPType(), *FileSourcePath, FiledId)
			ensureMsgf(false, TEXT("Property %s has unimplemented type %s in %s[%lld]"), *PropertyName, *Property->GetCPPType(), *FileSourcePath, FiledId);
		}
	};
	
	for (TFieldIterator<FProperty> It(ThisType); It; ++It)
	{
		FProperty* Property = *It;
		if (Property->HasMetaData(TEXT("Unity")))
		{
			FString PropertyName = Property->GetName();

			if (!From.Has(PropertyName))
			{
				continue;
			}

			const FRedUnityYamlValue& PropertyValue = From[PropertyName];
			
			SetProperty(Property, PropertyValue, InContainer , 0);
		}
	}
}

UObject* URedUnityObject::Import(URedUnityImporter* InImporter)
{
	unimplemented();
	return nullptr;
}

UObject* URedUnityObject::ResolveImportedObject()
{
	if (ImportedUEObject)
	{
		return ImportedUEObject;
	}

	URedUnityAsset* OwnerAsset = GetTypedOuter<URedUnityAsset>();
	URedUnityImporterSubsystem* ImporterSubsystem = GetTypedOuter<URedUnityImporterSubsystem>();
	if (!OwnerAsset || !ImporterSubsystem || !OwnerAsset->Guid.IsValid())
	{
		return nullptr;
	}

	if (URedUnityNativeImporter* Importer = Cast<URedUnityNativeImporter>(
		ImporterSubsystem->AssetsByGuid.FindRef(OwnerAsset->Guid)))
	{
		if (Importer->mainObjectFileID == FiledId)
		{
			ImportedUEObject = Importer->LoadOrImport();
		}
	}
	return ImportedUEObject;
}
