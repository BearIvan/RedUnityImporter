#include "RedUnityMeshCollider.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Core/RedUnityImporterSubsystem.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "World/RedUnityGameObject.h"

void URedUnityMeshCollider::ImportComponent(AActor* Parent)
{
	if (!Parent || !m_GameObject)
	{
		return;
	}

	UStaticMesh* StaticMesh = GetCollisionMesh(GetMesh());
	if (!StaticMesh)
	{
		return;
	}

	const bool bCollisionGeometryReady =
		m_Convex != 0 ? ConfigureConvexCollision(StaticMesh) : ConfigureTriangleCollision(StaticMesh);
	if (!bCollisionGeometryReady)
	{
		return;
	}

	const FName ComponentName = MakeUniqueObjectName(
		Parent,
		UStaticMeshComponent::StaticClass(),
		TEXT("MeshCollider"));
	ImportedComponent = NewObject<UStaticMeshComponent>(Parent, ComponentName, RF_Transactional);
	SetImportedObject(ImportedComponent);

	ImportedComponent->SetStaticMesh(StaticMesh);
	ImportedComponent->SetVisibility(false, true);
	ImportedComponent->SetHiddenInGame(true);
	ImportedComponent->SetCastShadow(false);
	ImportedComponent->SetGenerateOverlapEvents(m_IsTrigger != 0);
	ImportedComponent->SetCollisionObjectType(ECC_WorldStatic);
	ImportedComponent->SetCollisionResponseToAllChannels(m_IsTrigger != 0 ? ECR_Overlap : ECR_Block);
	ImportedComponent->SetCanEverAffectNavigation(m_IsTrigger == 0 && m_GameObject->IsNavigationStatic());

	const bool bCollisionEnabled = m_Enabled != 0 && m_GameObject->IsActiveInHierarchy();
	ImportedComponent->SetCollisionEnabled(
		bCollisionEnabled
			? (m_IsTrigger != 0 ? ECollisionEnabled::QueryOnly : ECollisionEnabled::QueryAndPhysics)
			: ECollisionEnabled::NoCollision);

	if (USceneComponent* RootComponent = Parent->GetRootComponent())
	{
		ImportedComponent->SetupAttachment(RootComponent);
	}
	else
	{
		Parent->SetRootComponent(ImportedComponent);
	}

	Parent->AddInstanceComponent(ImportedComponent);
	ImportedComponent->RegisterComponent();
}

bool URedUnityMeshCollider::ConfigureConvexCollision(UStaticMesh* StaticMesh) const
{
	if (!StaticMesh)
	{
		return false;
	}

	const FMeshDescription* MeshDescription = StaticMesh->GetMeshDescription(0);
	if (!MeshDescription || MeshDescription->Vertices().Num() == 0)
	{
		return false;
	}

	StaticMesh->CreateBodySetup();
	UBodySetup* BodySetup = StaticMesh->GetBodySetup();
	if (!BodySetup)
	{
		return false;
	}

	if (BodySetup->CollisionTraceFlag == CTF_UseSimpleAndComplex && BodySetup->AggGeom.ConvexElems.Num() > 0)
	{
		return true;
	}

	FStaticMeshConstAttributes Attributes(*MeshDescription);
	const TVertexAttributesConstRef<FVector3f> VertexPositions = Attributes.GetVertexPositions();
	FKConvexElem ConvexElement;
	ConvexElement.VertexData.Reserve(MeshDescription->Vertices().Num());
	for (const FVertexID VertexID : MeshDescription->Vertices().GetElementIDs())
	{
		ConvexElement.VertexData.Add(FVector(VertexPositions[VertexID]));
	}
	ConvexElement.UpdateElemBox();

	BodySetup->Modify();
	BodySetup->AggGeom.ConvexElems.Reset();
	BodySetup->AggGeom.ConvexElems.Add(MoveTemp(ConvexElement));
	BodySetup->CollisionTraceFlag = CTF_UseSimpleAndComplex;
	BodySetup->InvalidatePhysicsData();
	BodySetup->CreatePhysicsMeshes();
	StaticMesh->MarkPackageDirty();
	return true;
}

bool URedUnityMeshCollider::ConfigureTriangleCollision(UStaticMesh* StaticMesh) const
{
	if (!StaticMesh)
	{
		return false;
	}

	StaticMesh->CreateBodySetup();
	UBodySetup* BodySetup = StaticMesh->GetBodySetup();
	if (!BodySetup)
	{
		return false;
	}

	if (BodySetup->CollisionTraceFlag != CTF_UseComplexAsSimple)
	{
		BodySetup->Modify();
		BodySetup->CollisionTraceFlag = CTF_UseComplexAsSimple;
		BodySetup->InvalidatePhysicsData();
		BodySetup->CreatePhysicsMeshes();
		StaticMesh->MarkPackageDirty();
	}
	return true;
}

UStaticMesh* URedUnityMeshCollider::GetCollisionMesh(UStaticMesh* SourceMesh) const
{
	if (!SourceMesh)
	{
		return nullptr;
	}

	const UBodySetup* BodySetup = SourceMesh->GetBodySetup();
	const bool bModeConflict = BodySetup &&
		(m_Convex != 0
			? BodySetup->CollisionTraceFlag == CTF_UseComplexAsSimple
			: BodySetup->CollisionTraceFlag == CTF_UseSimpleAndComplex && BodySetup->AggGeom.ConvexElems.Num() > 0);
	if (!bModeConflict)
	{
		return SourceMesh;
	}

	const FString Suffix = m_Convex != 0 ? TEXT("_UnityConvexCollision") : TEXT("_UnityComplexCollision");
	const FName CollisionMeshName = *FString::Printf(TEXT("%s%s"), *SourceMesh->GetName(), *Suffix);
	if (UStaticMesh* ExistingCollisionMesh = FindObjectFast<UStaticMesh>(SourceMesh->GetOuter(), CollisionMeshName))
	{
		return ExistingCollisionMesh;
	}

	UStaticMesh* CollisionMesh = DuplicateObject<UStaticMesh>(SourceMesh, SourceMesh->GetOuter(), CollisionMeshName);
	if (!CollisionMesh)
	{
		return nullptr;
	}

	CollisionMesh->SetFlags(RF_Public | RF_Standalone | RF_Transactional);
	FAssetRegistryModule::AssetCreated(CollisionMesh);
	CollisionMesh->MarkPackageDirty();
	return CollisionMesh;
}

UStaticMesh* URedUnityMeshCollider::GetMesh() const
{
	if (!m_Mesh)
	{
		return nullptr;
	}

	if (URedUnityImporterSubsystem* ImporterSubsystem = GetTypedOuter<URedUnityImporterSubsystem>())
	{
		return Cast<UStaticMesh>(ImporterSubsystem->LoadOrImport(m_Mesh));
	}
	return nullptr;
}
