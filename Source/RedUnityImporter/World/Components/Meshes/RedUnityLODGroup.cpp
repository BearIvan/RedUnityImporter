#include "RedUnityLODGroup.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Core/RedUnityAsset.h"
#include "Core/RedUnityImporterSubsystem.h"
#include "Importer/RedUnityImporter.h"
#include "MeshDescription.h"
#include "RedUnityMeshFilter.h"
#include "RedUnityMeshRenderer.h"
#include "Resources/RedUnityMesh.h"
#include "StaticMeshAttributes.h"
#include "World/RedUnityGameObject.h"
#include "World/Components/RedUnityTransform.h"

namespace
{
struct FLODMeshPart
{
	URedUnityMeshFilter* MeshFilter = nullptr;
	URedUnityMeshRenderer* MeshRenderer = nullptr;
};

FString GetLODGroupPackageName(URedUnityImporter* Importer)
{
	FString ObjectName = Importer->GetObjectName();
	if (!ObjectName.RemoveFromEnd(TEXT("_lod0"), ESearchCase::IgnoreCase))
	{
		ObjectName += TEXT("_LODGroup");
	}

	return FPaths::GetPath(Importer->GetPackagePath()) / ObjectName;
}

FString GetLODGroupPackageName(URedUnityImporter* Importer, const FRedUnityMeshLODGroupImportData& ImportData)
{
	const FString BasePackageName = GetLODGroupPackageName(Importer);
	return BasePackageName + FString::Printf(TEXT("_%08x"), GetTypeHash(ImportData));
}

FString GetLODGroupPackageName(URedUnityImporter* Importer, const FRedUnityMeshLODGroupImportData& ImportData, int32 DuplicateIndex)
{
	const FString PackageName = GetLODGroupPackageName(Importer, ImportData);
	return DuplicateIndex > 0
		? PackageName + FString::Printf(TEXT("_%d"), DuplicateIndex)
		: PackageName;
}

FString GetObjectPathFromPackageName(const FString& PackageName)
{
	return PackageName + TEXT(".") + FPaths::GetBaseFilename(PackageName);
}

bool HasMatchingLODGroupUserData(UStaticMesh* StaticMesh, const FRedUnityMeshLODGroupImportData& ImportData)
{
	if (!StaticMesh)
	{
		return false;
	}

	if (URedUnityMeshLODGroupUserData* UserData = Cast<URedUnityMeshLODGroupUserData>(
		StaticMesh->GetAssetUserDataOfClass(URedUnityMeshLODGroupUserData::StaticClass())))
	{
		return UserData->LODs == ImportData.LODs;
	}

	return false;
}

FTransform GetGameObjectWorldTransform(const URedUnityGameObject* GameObject)
{
	const URedUnityTransform* Transform = GameObject ? GameObject->FindComponentByClass<URedUnityTransform>() : nullptr;
	if (!Transform)
	{
		return FTransform::Identity;
	}

	FTransform WorldTransform = Transform->GetTransform();
	for (const URedUnityTransform* ParentTransform = Transform->m_Father; ParentTransform; ParentTransform = ParentTransform->m_Father)
	{
		WorldTransform = WorldTransform * ParentTransform->GetTransform();
	}

	return WorldTransform;
}

bool AppendStaticMeshLOD(UStaticMesh* SourceStaticMesh, UStaticMesh* TargetStaticMesh, FMeshDescription& TargetMeshDescription, int32 TargetLODIndex, int32 PartIndex, const FTransform& SourceToTargetTransform)
{
	if (!SourceStaticMesh || !TargetStaticMesh)
	{
		return false;
	}

	const FMeshDescription* SourceMeshDescription = SourceStaticMesh->GetMeshDescription(0);
	if (!SourceMeshDescription)
	{
		return false;
	}

	FStaticMeshConstAttributes SourceAttributes(*SourceMeshDescription);
	FStaticMeshAttributes TargetAttributes(TargetMeshDescription);
	TargetAttributes.Register();

	TVertexAttributesConstRef<FVector3f> SourceVertexPositions = SourceAttributes.GetVertexPositions();
	TVertexAttributesRef<FVector3f> TargetVertexPositions = TargetAttributes.GetVertexPositions();

	TPolygonGroupAttributesConstRef<FName> SourcePolygonGroupMaterialSlotNames = SourceAttributes.GetPolygonGroupMaterialSlotNames();
	TPolygonGroupAttributesRef<FName> TargetPolygonGroupMaterialSlotNames = TargetAttributes.GetPolygonGroupMaterialSlotNames();

	TVertexInstanceAttributesConstRef<FVector3f> SourceVertexInstanceNormals = SourceAttributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector3f> TargetVertexInstanceNormals = TargetAttributes.GetVertexInstanceNormals();

	TVertexInstanceAttributesConstRef<FVector3f> SourceVertexInstanceTangents = SourceAttributes.GetVertexInstanceTangents();
	TVertexInstanceAttributesRef<FVector3f> TargetVertexInstanceTangents = TargetAttributes.GetVertexInstanceTangents();

	TVertexInstanceAttributesConstRef<float> SourceVertexInstanceBinormalSigns = SourceAttributes.GetVertexInstanceBinormalSigns();
	TVertexInstanceAttributesRef<float> TargetVertexInstanceBinormalSigns = TargetAttributes.GetVertexInstanceBinormalSigns();

	TVertexInstanceAttributesConstRef<FVector2f> SourceVertexInstanceUVs = SourceAttributes.GetVertexInstanceUVs();
	TVertexInstanceAttributesRef<FVector2f> TargetVertexInstanceUVs = TargetAttributes.GetVertexInstanceUVs();
	TargetVertexInstanceUVs.SetNumChannels(FMath::Max(TargetVertexInstanceUVs.GetNumChannels(), SourceVertexInstanceUVs.GetNumChannels()));

	TVertexInstanceAttributesConstRef<FVector4f> SourceVertexInstanceColors = SourceAttributes.GetVertexInstanceColors();
	TVertexInstanceAttributesRef<FVector4f> TargetVertexInstanceColors = TargetAttributes.GetVertexInstanceColors();

	TMap<FVertexID, FVertexID> VertexMap;
	for (const FVertexID SourceVertexID : SourceMeshDescription->Vertices().GetElementIDs())
	{
		const FVertexID TargetVertexID = TargetMeshDescription.CreateVertex();
		VertexMap.Add(SourceVertexID, TargetVertexID);
		TargetVertexPositions[TargetVertexID] = FVector3f(SourceToTargetTransform.TransformPosition(FVector(SourceVertexPositions[SourceVertexID])));
	}

	TMap<FPolygonGroupID, FPolygonGroupID> PolygonGroupMap;
	for (const FPolygonGroupID SourcePolygonGroupID : SourceMeshDescription->PolygonGroups().GetElementIDs())
	{
		const FPolygonGroupID TargetPolygonGroupID = TargetMeshDescription.CreatePolygonGroup();
		PolygonGroupMap.Add(SourcePolygonGroupID, TargetPolygonGroupID);

		const FName SourceSlotName = SourcePolygonGroupMaterialSlotNames[SourcePolygonGroupID];
		const FName TargetSlotName = *FString::Printf(TEXT("lod_%d_part_%d_%s"), TargetLODIndex, PartIndex, *SourceSlotName.ToString());
		TargetPolygonGroupMaterialSlotNames[TargetPolygonGroupID] = TargetSlotName;

		TargetStaticMesh->GetStaticMaterials().Add(FStaticMaterial(nullptr, TargetSlotName, TargetSlotName));
	}

	for (const FPolygonID SourcePolygonID : SourceMeshDescription->Polygons().GetElementIDs())
	{
		TArray<FVertexInstanceID> TargetVertexInstanceIDs;

		for (const FVertexInstanceID SourceVertexInstanceID : SourceMeshDescription->GetPolygonVertexInstances(SourcePolygonID))
		{
			const FVertexID SourceVertexID = SourceMeshDescription->GetVertexInstanceVertex(SourceVertexInstanceID);
			const FVertexID* TargetVertexID = VertexMap.Find(SourceVertexID);
			if (!TargetVertexID)
			{
				continue;
			}

			const FVertexInstanceID TargetVertexInstanceID = TargetMeshDescription.CreateVertexInstance(*TargetVertexID);
			TargetVertexInstanceIDs.Add(TargetVertexInstanceID);

			TargetVertexInstanceNormals[TargetVertexInstanceID] =
				FVector3f(SourceToTargetTransform.TransformVectorNoScale(FVector(SourceVertexInstanceNormals[SourceVertexInstanceID])).GetSafeNormal());
			TargetVertexInstanceTangents[TargetVertexInstanceID] =
				FVector3f(SourceToTargetTransform.TransformVectorNoScale(FVector(SourceVertexInstanceTangents[SourceVertexInstanceID])).GetSafeNormal());
			TargetVertexInstanceBinormalSigns[TargetVertexInstanceID] = SourceVertexInstanceBinormalSigns[SourceVertexInstanceID];
			TargetVertexInstanceColors[TargetVertexInstanceID] = SourceVertexInstanceColors[SourceVertexInstanceID];

			for (int32 UVIndex = 0; UVIndex < SourceVertexInstanceUVs.GetNumChannels(); ++UVIndex)
			{
				TargetVertexInstanceUVs.Set(TargetVertexInstanceID, UVIndex, SourceVertexInstanceUVs.Get(SourceVertexInstanceID, UVIndex));
			}
		}

		const FPolygonGroupID SourcePolygonGroupID = SourceMeshDescription->GetPolygonPolygonGroup(SourcePolygonID);
		const FPolygonGroupID* TargetPolygonGroupID = PolygonGroupMap.Find(SourcePolygonGroupID);
		if (TargetPolygonGroupID && TargetVertexInstanceIDs.Num() >= 3)
		{
			TargetMeshDescription.CreatePolygon(*TargetPolygonGroupID, TargetVertexInstanceIDs);
		}
	}

	if (SourceStaticMesh->GetNumSourceModels() > 0)
	{
		TargetStaticMesh->GetSourceModel(TargetLODIndex).BuildSettings =
			SourceStaticMesh->GetSourceModel(0).BuildSettings;
	}

	return true;
}

URedUnityMesh* FindUnityMeshSource(URedUnityImporterSubsystem* ImporterSubsystem, const FRedUnityAssetReference& Reference)
{
	if (!ImporterSubsystem)
	{
		return nullptr;
	}

	URedUnityImporter* Importer = ImporterSubsystem->AssetsByGuid.FindRef(Reference.guid);
	if (!Importer)
	{
		return nullptr;
	}

	URedUnityAsset* Asset = Importer->GetOrLoadAsset();
	return Asset ? Asset->GetObject<URedUnityMesh>(Reference.fileID) : nullptr;
}
}

void URedUnityLODGroup::ImportComponent(AActor* Parent)
{
	if (m_LODs.Num() == 0)
	{
		return;
	}

	TArray<TArray<FLODMeshPart>> LODMeshParts;
	LODMeshParts.SetNum(m_LODs.Num());

	for (int32 LODIndex = 0; LODIndex < m_LODs.Num(); ++LODIndex)
	{
		for (const FRedUnityLODRenderer& Renderer : m_LODs[LODIndex].renderers)
		{
			if (!Renderer.renderer || !Renderer.renderer->m_GameObject)
			{
				continue;
			}

			URedUnityMeshFilter* MeshFilter = Renderer.renderer->m_GameObject->FindComponentByClass<URedUnityMeshFilter>();
			if (!MeshFilter)
			{
				continue;
			}

			FLODMeshPart& MeshPart = LODMeshParts[LODIndex].AddDefaulted_GetRef();
			MeshPart.MeshFilter = MeshFilter;
			MeshPart.MeshRenderer = Renderer.renderer;

			if (LODIndex > 0 || LODMeshParts[LODIndex].Num() > 1)
			{
				Renderer.renderer->bSkip = true;
			}
		}
	}

	if (!LODMeshParts.IsValidIndex(0) || LODMeshParts[0].Num() == 0 || !LODMeshParts[0][0].MeshFilter)
	{
		return;
	}

	URedUnityImporterSubsystem* ImporterSubsystem = GetTypedOuter<URedUnityImporterSubsystem>();
	if (!ImporterSubsystem)
	{
		return;
	}

	URedUnityImporter* MainLODImporter = ImporterSubsystem->AssetsByGuid.FindRef(LODMeshParts[0][0].MeshFilter->m_Mesh.guid);
	if (!MainLODImporter)
	{
		return;
	}

	const FTransform TargetWorldTransform = GetGameObjectWorldTransform(
		LODMeshParts[0][0].MeshRenderer ? LODMeshParts[0][0].MeshRenderer->m_GameObject : nullptr);

	FRedUnityMeshLODGroupImportData LODGroupImportData;
	for (int32 LODIndex = 0; LODIndex < LODMeshParts.Num(); ++LODIndex)
	{
		for (const FLODMeshPart& MeshPart : LODMeshParts[LODIndex])
		{
			if (!MeshPart.MeshFilter)
			{
				continue;
			}

			const FTransform SourceWorldTransform = GetGameObjectWorldTransform(
				MeshPart.MeshRenderer ? MeshPart.MeshRenderer->m_GameObject : nullptr);

			FRedUnityMeshLODGroupEntry& LODEntry = LODGroupImportData.LODs.AddDefaulted_GetRef();
			LODEntry.LODIndex = LODIndex;
			LODEntry.SourceMeshGuid = MeshPart.MeshFilter->m_Mesh.guid;
			LODEntry.SourceMeshFileID = MeshPart.MeshFilter->m_Mesh.fileID;
			LODEntry.ScreenRelativeHeight = m_LODs[LODIndex].screenRelativeHeight;
			LODEntry.SourceToTargetTransform = SourceWorldTransform.GetRelativeTransform(TargetWorldTransform);
		}
	}

	FString PackageName;
	for (int32 DuplicateIndex = 0; ; ++DuplicateIndex)
	{
		PackageName = GetLODGroupPackageName(MainLODImporter, LODGroupImportData, DuplicateIndex);
		const FString ObjectPath = GetObjectPathFromPackageName(PackageName);
		UStaticMesh* ExistingMesh = LoadObject<UStaticMesh>(nullptr, *ObjectPath,nullptr,LOAD_NoWarn);
		if (!ExistingMesh)
		{
			break;
		}

		if (HasMatchingLODGroupUserData(ExistingMesh, LODGroupImportData))
		{
			LODMeshParts[0][0].MeshFilter->SetOverrideMesh(ExistingMesh);
			return;
		}

		UE_LOG(
			LogRedUnityImporter,
			Warning,
			TEXT("LODGroup mesh %s exists, but has different RedUnity LODGroup data. Trying another asset name."),
			*ObjectPath);
	}

	UPackage* AssetPackage = CreatePackage(*PackageName);
	UStaticMesh* LODGroupMesh = NewObject<UStaticMesh>(AssetPackage, *FPaths::GetBaseFilename(PackageName), RF_Public | RF_Standalone);
	if (!ensure(LODGroupMesh))
	{
		return;
	}

	LODGroupMesh->PreEditChange(nullptr);
	FAssetRegistryModule::AssetCreated(LODGroupMesh);
	LODGroupMesh->SetAutoComputeLODScreenSize(false);

	for (int32 LODIndex = 0; LODIndex < LODMeshParts.Num(); ++LODIndex)
	{
		const TArray<FLODMeshPart>& MeshParts = LODMeshParts[LODIndex];
		if (MeshParts.Num() == 0)
		{
			continue;
		}

		while (LODGroupMesh->GetNumSourceModels() <= LODIndex)
		{
			LODGroupMesh->AddSourceModel();
		}

		FMeshDescription* TargetMeshDescription = LODGroupMesh->CreateMeshDescription(LODIndex);
		if (!TargetMeshDescription)
		{
			continue;
		}

		bool bBuiltLOD = false;
		for (int32 PartIndex = 0; PartIndex < MeshParts.Num(); ++PartIndex)
		{
			URedUnityMeshFilter* MeshFilter = MeshParts[PartIndex].MeshFilter;
			if (!MeshFilter)
			{
				continue;
			}

			const FTransform SourceWorldTransform = GetGameObjectWorldTransform(
				MeshParts[PartIndex].MeshRenderer ? MeshParts[PartIndex].MeshRenderer->m_GameObject : nullptr);
			const FTransform SourceToTargetTransform = SourceWorldTransform.GetRelativeTransform(TargetWorldTransform);

			if (URedUnityMesh* UnityMesh = FindUnityMeshSource(ImporterSubsystem, MeshFilter->m_Mesh))
			{
				bBuiltLOD |= UnityMesh->AppendToMeshDescription(LODGroupMesh, *TargetMeshDescription, LODIndex, PartIndex, SourceToTargetTransform);
			}
			else if (UStaticMesh* SourceStaticMesh = MeshFilter->GetMesh())
			{
				bBuiltLOD |= AppendStaticMeshLOD(SourceStaticMesh, LODGroupMesh, *TargetMeshDescription, LODIndex, PartIndex, SourceToTargetTransform);
			}
		}

		if (bBuiltLOD)
		{
			LODGroupMesh->CommitMeshDescription(LODIndex);
			LODGroupMesh->GetSourceModel(LODIndex).ScreenSize.Default =
				m_LODs[LODIndex].screenRelativeHeight;
		}
	}

	LODGroupMesh->CreateBodySetup();

	URedUnityMeshLODGroupUserData* UserData = NewObject<URedUnityMeshLODGroupUserData>(LODGroupMesh);
	UserData->LODs = LODGroupImportData.LODs;
	LODGroupMesh->AddAssetUserData(UserData);

	LODGroupMesh->Build();
	LODGroupMesh->PostEditChange();
	LODGroupMesh->Modify();

	LODMeshParts[0][0].MeshFilter->SetOverrideMesh(LODGroupMesh);
}
