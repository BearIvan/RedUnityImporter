#include "RedUnityMesh.h"

#include "StaticMeshAttributes.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Importer/RedUnityImporter.h"


UObject* URedUnityMesh::Import(URedUnityImporter* InImporter)
{
	FString PackagePath = InImporter->GetPackagePath();
	FString ObjectName = InImporter->GetObjectName();

	UPackage* AssetPackage = CreatePackage(*PackagePath);
	UStaticMesh* StaticMesh = NewObject<UStaticMesh>(AssetPackage, *ObjectName, RF_Public | RF_Standalone);

	if (!ensure(StaticMesh))
	{
		return nullptr;
	}

	StaticMesh->PreEditChange(nullptr);
	FAssetRegistryModule::AssetCreated(StaticMesh);

	{
		BuildStaticMeshLOD(StaticMesh, 0);
	}

	StaticMesh->CreateBodySetup();

	StaticMesh->Build();
	StaticMesh->PostEditChange();
	StaticMesh->Modify();

	return StaticMesh;
}




void URedUnityMesh::BuildStaticMeshLOD(UStaticMesh* StaticMesh, int32 LODIndex)
{
	if (!StaticMesh)
	{
		return;
	}

	while (StaticMesh->GetNumSourceModels() <= LODIndex)
	{
		StaticMesh->AddSourceModel();
	}

	FMeshDescription* MeshDescription = StaticMesh->CreateMeshDescription(LODIndex);
	if (!MeshDescription)
	{
		return;
	}

	if (!AppendToMeshDescription(StaticMesh, *MeshDescription, LODIndex, 0, FTransform::Identity))
	{
		return;
	}

	StaticMesh->CommitMeshDescription(LODIndex);

	FStaticMeshSourceModel& SourceModel = StaticMesh->GetSourceModel(LODIndex);
	SourceModel.BuildSettings.bRecomputeNormals = false;
	SourceModel.BuildSettings.bRecomputeTangents = false;
	SourceModel.BuildSettings.bGenerateLightmapUVs = true;
	SourceModel.BuildSettings.SrcLightmapIndex = 0;
	SourceModel.BuildSettings.DstLightmapIndex = 1;
	SourceModel.BuildSettings.MinLightmapResolution = 128;
}

bool URedUnityMesh::AppendToMeshDescription(UStaticMesh* StaticMesh, FMeshDescription& MeshDescription, int32 LODIndex, int32 PartIndex, const FTransform& Transform)
{
	auto GetUnityIndexSize = [this]
	{
		return m_IndexFormat == 1 ? sizeof(uint32) : sizeof(uint16);
	};

	auto ReadUnityIndex = [this](int32 ByteOffset)->uint32
	{
		if (m_IndexFormat == 1)
		{
			uint32 Index = 0;
			FMemory::Memcpy(&Index, m_IndexBuffer.GetData() + ByteOffset, sizeof(uint32));
			return Index;
		}

		uint16 Index = 0;
		FMemory::Memcpy(&Index, m_IndexBuffer.GetData() + ByteOffset, sizeof(uint16));
		return Index;
	};

	FStaticMeshAttributes StaticMeshAttributes(MeshDescription);
	StaticMeshAttributes.Register();

	TVertexAttributesRef<FVector3f> VertexPositions =
		StaticMeshAttributes.GetVertexPositions();

	TEdgeAttributesRef<bool> EdgeHardnesses =
		StaticMeshAttributes.GetEdgeHardnesses();

	TPolygonGroupAttributesRef<FName> PolygonGroupMaterialSlotNames =
		StaticMeshAttributes.GetPolygonGroupMaterialSlotNames();

	TVertexInstanceAttributesRef<FVector3f> VertexInstanceNormals =
		StaticMeshAttributes.GetVertexInstanceNormals();

	TVertexInstanceAttributesRef<FVector3f> VertexInstanceTangents =
		StaticMeshAttributes.GetVertexInstanceTangents();

	TVertexInstanceAttributesRef<float> VertexInstanceBinormalSigns =
		StaticMeshAttributes.GetVertexInstanceBinormalSigns();

	TVertexInstanceAttributesRef<FVector2f> VertexInstanceUVs =
		StaticMeshAttributes.GetVertexInstanceUVs();

	TVertexInstanceAttributesRef<FVector4f> VertexInstanceColors =
		StaticMeshAttributes.GetVertexInstanceColors();

	TArray<FRedUnityDecodedVertex> Vertices;
	DecodeUnityVertices(Vertices);

	int32 NumUVChannels = 1;
	for (const FRedUnityDecodedVertex& Vertex : Vertices)
	{
		NumUVChannels = FMath::Max(NumUVChannels, Vertex.UVs.Num());
	}

	VertexInstanceUVs.SetNumChannels(NumUVChannels);

	TArray<FVertexID> VertexIDs;
	VertexIDs.SetNum(Vertices.Num());

	for (int32 VertexIndex = 0; VertexIndex < Vertices.Num(); ++VertexIndex)
	{
		const FVertexID VertexID = MeshDescription.CreateVertex();
		VertexIDs[VertexIndex] = VertexID;
		VertexPositions[VertexID] = FVector3f(Transform.TransformPosition(FVector(Vertices[VertexIndex].Position)));
	}

	TArray<FStaticMaterial> Materials;

	for (int32 SubMeshIndex = 0; SubMeshIndex < m_SubMeshes.Num(); ++SubMeshIndex)
	{
		const FRedUnitySubMesh& SubMesh = m_SubMeshes[SubMeshIndex];

		if (SubMesh.topology != 0)
		{
			UE_LOG(
				LogRedUnityImporter,
				Warning,
				TEXT("Unity mesh topology %d is not supported. Only triangle topology is supported."),
				SubMesh.topology);

			continue;
		}

		const FPolygonGroupID PolygonGroupID =
			MeshDescription.CreatePolygonGroup();

		const FName MaterialSlotName =
			*FString::Printf(TEXT("lod_%d_part_%d_mat_%d"), LODIndex, PartIndex, SubMeshIndex);

		PolygonGroupMaterialSlotNames[PolygonGroupID] = MaterialSlotName;

		Materials.Add(FStaticMaterial(
			nullptr,
			MaterialSlotName,
			MaterialSlotName));

		const int32 TriangleCount = SubMesh.indexCount / 3;

		for (int32 TriangleIndex = 0; TriangleIndex < TriangleCount; ++TriangleIndex)
		{
			TArray<FVertexInstanceID> VertexInstanceIDs;
			VertexInstanceIDs.SetNum(3);

			for (int32 CornerIndex = 0; CornerIndex < 3; ++CornerIndex)
			{
				int32 FixCornerIndex[] = {0,2,1};
				int32 UeCornerIndex = FixCornerIndex[CornerIndex];
				
				const int32 IndexSize = GetUnityIndexSize();

				const int32 IndexOffset =
					SubMesh.firstByte +
					(TriangleIndex * 3 + UeCornerIndex) * IndexSize;

				const uint32 UnityVertexIndex = ReadUnityIndex(IndexOffset) + SubMesh.baseVertex;

				if (IndexOffset + IndexSize > m_IndexBuffer.Num())
				{
					UE_LOG(
						LogRedUnityImporter,
						Error,
						TEXT("Index buffer overflow in mesh %s. Offset=%d Size=%d BufferSize=%d"),
						*GetName(),
						IndexOffset,
						IndexSize,
						m_IndexBuffer.Num());

					continue;
				}
				
				if (!Vertices.IsValidIndex(UnityVertexIndex))
				{
					UE_LOG(
						LogRedUnityImporter,
						Error,
						TEXT("Invalid Unity vertex index %u in mesh %s"),
						UnityVertexIndex,
						*GetName());

					continue;
				}

				const FVertexID VertexID = VertexIDs[UnityVertexIndex];
				const FVertexInstanceID VertexInstanceID =
					MeshDescription.CreateVertexInstance(VertexID);

				VertexInstanceIDs[CornerIndex] = VertexInstanceID;

				const FRedUnityDecodedVertex& V = Vertices[UnityVertexIndex];

				VertexInstanceNormals[VertexInstanceID] =
					FVector3f(Transform.TransformVectorNoScale(FVector(V.Normal)).GetSafeNormal());
				VertexInstanceTangents[VertexInstanceID] =
					FVector3f(Transform.TransformVectorNoScale(FVector(V.Tangent)).GetSafeNormal());
				VertexInstanceBinormalSigns[VertexInstanceID] = V.BinormalSign;
				VertexInstanceColors[VertexInstanceID] = FVector4f(V.Color);

				for (int32 UVIndex = 0; UVIndex < NumUVChannels; ++UVIndex)
				{
					const FVector2f UV =
						V.UVs.IsValidIndex(UVIndex)
						? V.UVs[UVIndex]
						: FVector2f::ZeroVector;

					VertexInstanceUVs.Set(VertexInstanceID, UVIndex, UV);
				}
			}

			TArray<FEdgeID> NewEdgeIDs;
			const FPolygonID PolygonID =
				MeshDescription.CreatePolygon(
					PolygonGroupID,
					VertexInstanceIDs,
					&NewEdgeIDs);

			for (const FEdgeID& EdgeID : NewEdgeIDs)
			{
				EdgeHardnesses[EdgeID] = true;
			}
		}
	}

	if (StaticMesh)
	{
		StaticMesh->GetStaticMaterials().Append(Materials);
		if (StaticMesh->GetNumSourceModels() > LODIndex)
		{
			FStaticMeshSourceModel& SourceModel = StaticMesh->GetSourceModel(LODIndex);
			SourceModel.BuildSettings.bRecomputeNormals = false;
			SourceModel.BuildSettings.bRecomputeTangents = false;
			SourceModel.BuildSettings.bGenerateLightmapUVs = true;
			SourceModel.BuildSettings.SrcLightmapIndex = 0;
			SourceModel.BuildSettings.DstLightmapIndex = 1;
			SourceModel.BuildSettings.MinLightmapResolution = 128;
		}
	}

	return true;
}

void URedUnityMesh::DecodeUnityVertices(TArray<FRedUnityDecodedVertex>& OutVertices)
{
	const int32 VertexCount = m_VertexData.m_VertexCount;

	auto GetFormatSize = [](int32 Format)
	{
		switch (Format)
		{
		case 0: return 4; // Float32
		case 1: return 2; // Float16
		case 2: return 1; // UNorm8 / Color8
		default: return 4;
		}
	};

	auto ReadFloat16 = [](const uint8* Ptr)
	{
		FFloat16 Half;
		FMemory::Memcpy(&Half, Ptr, sizeof(FFloat16));
		return Half.GetFloat();
	};

	auto  ReadChannelComponent = [ReadFloat16](const uint8* Ptr, int32 Format)
	{
		switch (Format)
		{
		case 0:
			{
				float V;
				FMemory::Memcpy(&V, Ptr, sizeof(float));
				return V;
			}

		case 1:
			return ReadFloat16(Ptr);

		case 2:
			return float(*Ptr) / 255.0f;

		default:
			return 0.0f;
		}
	};
	
	
	auto CalculateVertexStride= [GetFormatSize](const FRedUnityVertexData& VertexData)
	{
		int32 Stride = 0;

		for (const FRedUnityVertexChannel& Channel : VertexData.m_Channels)
		{
			const int32 Dimension = Channel.GetChannelDimension();
			if (Dimension <= 0)
			{
				continue;
			}

			const int32 ChannelSize = GetFormatSize(Channel.format) * Dimension;
			Stride = FMath::Max(Stride, Channel.offset + ChannelSize);
		}

		return Stride;
	};
	
	const int32 VertexStride = CalculateVertexStride(m_VertexData);

	OutVertices.SetNum(VertexCount);

	// Unity channel order:
	// 0 Position
	// 1 Normal
	// 2 Tangent
	// 3 Color
	// 4 UV0
	// 5 UV1
	// ...

	for (int32 VertexIndex = 0; VertexIndex < VertexCount; ++VertexIndex)
	{
		const uint8* VertexPtr =
			m_VertexData._typelessdata.GetData() + VertexIndex * VertexStride;

		FRedUnityDecodedVertex& OutVertex = OutVertices[VertexIndex];
		int32 UVIndex = 0;

		for (int32 ChannelIndex = 0; ChannelIndex < m_VertexData.m_Channels.Num(); ++ChannelIndex)
		{
			const FRedUnityVertexChannel& Channel = m_VertexData.m_Channels[ChannelIndex];
			const int32 Dimension = Channel.GetChannelDimension();

			if (Dimension <= 0)
			{
				continue;
			}

			const uint8* ChannelPtr = VertexPtr + Channel.offset;
			const int32 ComponentSize = GetFormatSize(Channel.format);

			auto Read = [&](int32 ComponentIndex) -> float
			{
				return ReadChannelComponent(ChannelPtr + ComponentIndex * ComponentSize, Channel.format);
			};

			switch (ChannelIndex)
			{
			case 0: // Position
				{
					FVector3f UnityPosition(Read(2), Read(0), Read(1));
					OutVertex.Position = UnityPosition * 100.f;
					break;
				}

			case 1: // Normal
				{
					FVector3f UnityNormal(Read(2), Read(0), Read(1));
					OutVertex.Normal = UnityNormal.GetSafeNormal();
					break;
				}

			case 2: // Tangent, w = binormal sign
				{
					FVector3f UnityTangent(Read(2), Read(0), Read(1));
					OutVertex.Tangent = UnityTangent.GetSafeNormal();

					if (Dimension >= 4)
					{
						OutVertex.BinormalSign = Read(3) < 0.0f ? -1.0f : 1.0f;
					}

					break;
				}

			case 3: // Color
				{
					const float R = Dimension > 0 ? Read(0) : 1.0f;
					const float G = Dimension > 1 ? Read(1) : 1.0f;
					const float B = Dimension > 2 ? Read(2) : 1.0f;
					const float A = Dimension > 3 ? Read(3) : 1.0f;

					OutVertex.Color = FLinearColor(R, G, B, A);
					break;
				}

			default: // UV0+
				{
					{
						OutVertex.UVs.SetNum(FMath::Max(OutVertex.UVs.Num(), UVIndex + 1));

						const float U = Dimension > 0 ? Read(0) : 0.0f;
						const float V = Dimension > 1 ? Read(1) : 0.0f;

						OutVertex.UVs[UVIndex] = FVector2f(U, V);
						UVIndex++;
					}
					if (Dimension > 2)
					{
						OutVertex.UVs.SetNum(FMath::Max(OutVertex.UVs.Num(), UVIndex + 1));
						const float U = Dimension > 2 ? Read(2) : 0.0f;
						const float V = Dimension > 3 ? Read(3) : 0.0f;
						OutVertex.UVs[UVIndex] = FVector2f(U, V);
						UVIndex++;
					}
					break;
				}
			}
		}
	}
}
