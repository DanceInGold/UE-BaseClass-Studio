#pragma once
#include "GameFramework/Actor.h"
class APawn;
class AController : public AActor
{
public:
	FRotator GetControlRotation() const { return FRotator(); }
	virtual void SetControlRotation(const FRotator&) {}
	bool IsMoveInputIgnored() const { return false; }
	bool IsLookInputIgnored() const { return false; }
	virtual void SetIgnoreMoveInput(bool bNewMoveInput) {}
	virtual void SetIgnoreLookInput(bool bNewLookInput) {}
	/** Wie in UE 5.8: liefert eine Referenz auf TObjectPtr. Ein ?: mit APawn* auf der anderen Seite ist mehrdeutig. */
	const TObjectPtr<APawn>& GetPawn() const { return Pawn; }
	template <class T> T* GetPawn() const { return nullptr; }
protected:
	TObjectPtr<APawn> Pawn;
public:
	bool IsLocalController() const { return true; }
};
