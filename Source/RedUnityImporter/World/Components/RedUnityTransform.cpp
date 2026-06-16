#include "RedUnityTransform.h"

#include "Chaos/PBDRigidClusteringAlgo.h"
#include "Chaos/PBDSuspensionConstraintData.h"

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
	
	return UnityMatrix.ToQuat();
}


FTransform URedUnityTransform::GetTransform() const
{
	return FTransform(m_LocalRotation,(FVector)m_LocalPosition*100.f, m_LocalScale);;
}
