// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Core/RedUnityObject.h"
#include "Engine/AssetUserData.h"
#include "RedUnityMesh.generated.h"

struct FMeshDescription;

struct FRedUnityDecodedVertex
{
	FVector3f Position = FVector3f::ZeroVector;
	FVector3f Normal = FVector3f::UpVector;
	FVector3f Tangent = FVector3f::ForwardVector;
	float BinormalSign = 1.0f;
	FLinearColor Color = FLinearColor::White;
	TArray<FVector2f> UVs;
};

USTRUCT()
struct FRedUnitySubMesh
{
	GENERATED_BODY()

	UPROPERTY(Transient, meta=(Unity))
	int32 firstByte = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 indexCount = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 topology = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 baseVertex = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 firstVertex = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 vertexCount = 0;
};

USTRUCT()
struct FRedUnityVertexChannel
{
	GENERATED_BODY()

	UPROPERTY(Transient, meta=(Unity))
	int32 stream = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 offset = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 format = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 dimension = 0;
	
	int32 GetChannelDimension () const { return dimension & 0x0F;}
};
	
USTRUCT()
struct FRedUnityVertexData
{
	GENERATED_BODY()

	UPROPERTY(Transient, meta=(Unity))
	int32 serializedVersion = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 m_VertexCount = 0;

	UPROPERTY(Transient, meta=(Unity))
	TArray<FRedUnityVertexChannel> m_Channels;

	UPROPERTY(Transient, meta=(Unity))
	int32 m_DataSize = 0;

	// hex string -> TArray<uint8>
	UPROPERTY(Transient, meta=(Unity))
	TArray<uint8> _typelessdata;
};

USTRUCT()
struct FRedUnityMeshLODGroupEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="RedUnity")
	FGuid SourceMeshGuid;

	UPROPERTY(EditAnywhere, Category="RedUnity")
	int64 SourceMeshFileID = INDEX_NONE;

	UPROPERTY(EditAnywhere, Category="RedUnity")
	int32 LODIndex = INDEX_NONE;

	UPROPERTY(EditAnywhere, Category="RedUnity")
	float ScreenRelativeHeight = 0.0f;

	UPROPERTY(EditAnywhere, Category="RedUnity")
	FTransform SourceToTargetTransform = FTransform::Identity;

	static bool AreTransformsIdentical(const FTransform& A, const FTransform& B)
	{
		return A.GetTranslation() == B.GetTranslation()
			&& A.GetRotation() == B.GetRotation()
			&& A.GetScale3D() == B.GetScale3D();
	}

	bool operator==(const FRedUnityMeshLODGroupEntry& Other) const
	{
		return SourceMeshGuid == Other.SourceMeshGuid
			&& SourceMeshFileID == Other.SourceMeshFileID
			&& LODIndex == Other.LODIndex
			&& ScreenRelativeHeight == Other.ScreenRelativeHeight
			&& AreTransformsIdentical(SourceToTargetTransform, Other.SourceToTargetTransform);
	}
};

FORCEINLINE uint32 GetRedUnityTransformHash(const FTransform& Transform)
{
	const FVector Translation = Transform.GetTranslation();
	const FQuat Rotation = Transform.GetRotation();
	const FVector Scale = Transform.GetScale3D();

	uint32 Hash = GetTypeHash(Translation.X);
	Hash = HashCombineFast(Hash, GetTypeHash(Translation.Y));
	Hash = HashCombineFast(Hash, GetTypeHash(Translation.Z));
	Hash = HashCombineFast(Hash, GetTypeHash(Rotation.X));
	Hash = HashCombineFast(Hash, GetTypeHash(Rotation.Y));
	Hash = HashCombineFast(Hash, GetTypeHash(Rotation.Z));
	Hash = HashCombineFast(Hash, GetTypeHash(Rotation.W));
	Hash = HashCombineFast(Hash, GetTypeHash(Scale.X));
	Hash = HashCombineFast(Hash, GetTypeHash(Scale.Y));
	Hash = HashCombineFast(Hash, GetTypeHash(Scale.Z));
	return Hash;
}

FORCEINLINE uint32 GetTypeHash(const FRedUnityMeshLODGroupEntry& Entry)
{
	uint32 Hash = GetTypeHash(Entry.SourceMeshGuid);
	Hash = HashCombineFast(Hash, GetTypeHash(Entry.SourceMeshFileID));
	Hash = HashCombineFast(Hash, GetTypeHash(Entry.LODIndex));
	Hash = HashCombineFast(Hash, GetTypeHash(Entry.ScreenRelativeHeight));
	Hash = HashCombineFast(Hash, GetRedUnityTransformHash(Entry.SourceToTargetTransform));
	return Hash;
}

UCLASS()
class REDUNITYIMPORTER_API URedUnityMeshLODGroupUserData : public UAssetUserData
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category="RedUnity")
	TArray<FRedUnityMeshLODGroupEntry> LODs;
};

USTRUCT()
struct FRedUnityMeshLODGroupImportData
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TArray<FRedUnityMeshLODGroupEntry> LODs;

	bool operator==(const FRedUnityMeshLODGroupImportData& Other) const
	{
		return LODs == Other.LODs;
	}
};

FORCEINLINE uint32 GetTypeHash(const FRedUnityMeshLODGroupImportData& ImportData)
{
	uint32 Hash = GetTypeHash(ImportData.LODs.Num());
	for (const FRedUnityMeshLODGroupEntry& LOD : ImportData.LODs)
	{
		Hash = HashCombineFast(Hash, GetTypeHash(LOD));
	}
	return Hash;
}

/**
 * 
 */
UCLASS(meta=(UnityClassId = 43))
class REDUNITYIMPORTER_API URedUnityMesh : public URedUnityObject
{
	GENERATED_BODY()

public:
	
	virtual UObject*		Import				(URedUnityImporter* InImporter) override;
			void			BuildStaticMeshLOD	(UStaticMesh* StaticMesh, int32 LODIndex);
			bool			AppendToMeshDescription(UStaticMesh* StaticMesh, FMeshDescription& MeshDescription, int32 LODIndex, int32 PartIndex, const FTransform& Transform);
private:
	
			void			DecodeUnityVertices	(TArray<FRedUnityDecodedVertex>& OutVertices);
public:
	UPROPERTY(Transient, meta=(Unity))
	int32 m_IndexFormat = 0;
	
	UPROPERTY(Transient, meta=(Unity))
	TArray<uint8> m_IndexBuffer;
	
	UPROPERTY(Transient, meta=(Unity))
	FRedUnityVertexData m_VertexData;
	
	UPROPERTY(Transient, meta=(Unity))
	TArray<FRedUnitySubMesh> m_SubMeshes;
};
