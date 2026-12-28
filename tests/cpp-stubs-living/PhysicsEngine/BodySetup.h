#pragma once
#include "CoreMinimal.h"

enum ECollisionTraceFlag : int { CTF_UseDefault, CTF_UseSimpleAndComplex, CTF_UseSimpleAsComplex, CTF_UseComplexAsSimple };

struct FKBoxElem
{
	FKBoxElem(float InX, float InY, float InZ) : X(InX), Y(InY), Z(InZ) {}
	FVector Center;
	FRotator Rotation;
	float X;
	float Y;
	float Z;
};

struct FKAggregateGeom
{
	TArray<FKBoxElem> BoxElems;
};

class UBodySetup : public UObject
{
public:
	static UClass* StaticClass() { return nullptr; }
	FKAggregateGeom AggGeom;
	ECollisionTraceFlag CollisionTraceFlag = CTF_UseDefault;
	uint8 bNeverNeedsCookedCollisionData : 1 = 0;
};
