// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Core/RedUnityObject.h"
#include "RedUnityMesh.generated.h"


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

/**
 * 
 */
UCLASS(meta=(UnityClassId = 43))
class REDUNITYIMPORTER_API URedUnityMesh : public URedUnityObject
{
	GENERATED_BODY()

public:
	
	virtual UObject* Import				(URedUnityImporter* InImporter) override;
private:
	
			void	DecodeUnityVertices	(TArray<FRedUnityDecodedVertex>& OutVertices);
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
