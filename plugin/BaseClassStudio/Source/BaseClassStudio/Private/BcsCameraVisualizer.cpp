#include "BcsCameraVisualizer.h"

#include "Components/ActorComponent.h"
#include "Components/SceneComponent.h"
#include "Editor.h"
#include "EditorViewportClient.h"
#include "ScopedTransaction.h"
#include "SceneManagement.h"
#include "UObject/UnrealType.h"

/** Hit Proxy fuer den Blickkegel: ein Klick darauf waehlt die Kamera zum Bearbeiten. */
struct HBcsCameraVisProxy : public HComponentVisProxy
{
	DECLARE_HIT_PROXY();

	explicit HBcsCameraVisProxy(const UActorComponent* InComponent)
		: HComponentVisProxy(InComponent, HPP_Wireframe)
	{
	}
};

IMPLEMENT_HIT_PROXY(HBcsCameraVisProxy, HComponentVisProxy);

FBcsCameraVisualizer::FCameraFields FBcsCameraVisualizer::FindCameraFields(const UClass* Class)
{
	FCameraFields Fields;
	if (!Class)
	{
		return Fields;
	}
	UFunction* GetTransform = Class->FindFunctionByName(TEXT("GetCameraTransform"));
	FStructProperty* Offset = FindFProperty<FStructProperty>(Class, TEXT("CameraOffset"));
	// Genau die Form aus dem Baustein: Funktion ohne Parameter mit FTransform als Rueckgabe, Offset als FTransform
	const FStructProperty* Return = GetTransform ? CastField<FStructProperty>(GetTransform->GetReturnProperty()) : nullptr;
	if (!Return || Return->Struct != TBaseStructure<FTransform>::Get() || GetTransform->ParmsSize != Return->GetSize()
		|| !Offset || Offset->Struct != TBaseStructure<FTransform>::Get())
	{
		return Fields;
	}
	Fields.GetTransform = GetTransform;
	Fields.Offset = Offset;
	Fields.FieldOfView = CastField<FFloatProperty>(Class->FindPropertyByName(TEXT("CameraFieldOfView")));
	Fields.AspectRatio = CastField<FFloatProperty>(Class->FindPropertyByName(TEXT("CameraAspectRatio")));
	Fields.Enabled = CastField<FBoolProperty>(Class->FindPropertyByName(TEXT("bCameraEnabled")));
	return Fields;
}

bool FBcsCameraVisualizer::ReadCameraTransform(const UActorComponent* Component, const FCameraFields& Fields, FTransform& OutTransform)
{
	if (!Component || !Fields.IsValid() || Component->IsTemplate())
	{
		return false;
	}
	// BlueprintPure und const: aendert nichts an der Komponente
	FTransform Result;
	const_cast<UActorComponent*>(Component)->ProcessEvent(Fields.GetTransform, &Result);
	OutTransform = Result;
	return true;
}

void FBcsCameraVisualizer::DrawVisualization(const UActorComponent* Component, const FSceneView* View, FPrimitiveDrawInterface* PDI)
{
	const FCameraFields Fields = FindCameraFields(Component ? Component->GetClass() : nullptr);
	FTransform Camera;
	if (!PDI || !ReadCameraTransform(Component, Fields, Camera))
	{
		return;
	}

	const float FieldOfView = Fields.FieldOfView ? *Fields.FieldOfView->ContainerPtrToValuePtr<float>(Component) : 60.f;
	const float AspectRatio = Fields.AspectRatio ? FMath::Max(*Fields.AspectRatio->ContainerPtrToValuePtr<float>(Component), 0.1f) : 1.7778f;
	const bool bEnabled = !Fields.Enabled || CastField<FBoolProperty>(Fields.Enabled)->GetPropertyValue_InContainer(Component);
	const bool bEdited = EditedPath.IsValid() && EditedPath.GetComponent() == Component;
	const FLinearColor Color = bEdited ? FLinearColor(1.f, 0.8f, 0.1f) : (bEnabled ? FLinearColor(0.2f, 0.9f, 1.f) : FLinearColor(0.4f, 0.4f, 0.4f));

	// Blickkegel 100 cm lang, X ist die Blickrichtung, Y rechts, Z oben
	const float Length = 100.f;
	const float HalfWidth = Length * FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(FieldOfView, 5.f, 170.f) * 0.5f));
	const float HalfHeight = HalfWidth / AspectRatio;
	const FVector Origin = Camera.GetLocation();
	const FVector Corners[4] = {
		Camera.TransformPositionNoScale(FVector(Length, -HalfWidth, HalfHeight)),
		Camera.TransformPositionNoScale(FVector(Length, HalfWidth, HalfHeight)),
		Camera.TransformPositionNoScale(FVector(Length, HalfWidth, -HalfHeight)),
		Camera.TransformPositionNoScale(FVector(Length, -HalfWidth, -HalfHeight)),
	};

	PDI->SetHitProxy(new HBcsCameraVisProxy(Component));
	for (int32 Index = 0; Index < 4; ++Index)
	{
		PDI->DrawLine(Origin, Corners[Index], Color, SDPG_Foreground, 1.f);
		PDI->DrawLine(Corners[Index], Corners[(Index + 1) % 4], Color, SDPG_Foreground, 1.f);
	}
	// Kleines Dreieck oben zeigt, wo im Bild oben ist
	const FVector TopLeft = Camera.TransformPositionNoScale(FVector(Length, -HalfWidth * 0.3f, HalfHeight * 1.1f));
	const FVector TopRight = Camera.TransformPositionNoScale(FVector(Length, HalfWidth * 0.3f, HalfHeight * 1.1f));
	const FVector TopTip = Camera.TransformPositionNoScale(FVector(Length, 0.f, HalfHeight * 1.4f));
	PDI->DrawLine(TopLeft, TopTip, Color, SDPG_Foreground, 1.f);
	PDI->DrawLine(TopTip, TopRight, Color, SDPG_Foreground, 1.f);
	PDI->DrawPoint(Origin, Color, 8.f, SDPG_Foreground);
	PDI->SetHitProxy(nullptr);
}

bool FBcsCameraVisualizer::VisProxyHandleClick(FEditorViewportClient* InViewportClient, HComponentVisProxy* VisProxy, const FViewportClick& Click)
{
	if (!VisProxy || !VisProxy->Component.IsValid() || !VisProxy->IsA(HBcsCameraVisProxy::StaticGetType()))
	{
		return false;
	}
	EditedPath = FComponentPropertyPath(VisProxy->Component.Get());
	return EditedPath.IsValid();
}

bool FBcsCameraVisualizer::GetWidgetLocation(const FEditorViewportClient* ViewportClient, FVector& OutLocation) const
{
	const UActorComponent* Component = GetEditedComponent();
	FTransform Camera;
	if (!ReadCameraTransform(Component, FindCameraFields(Component ? Component->GetClass() : nullptr), Camera))
	{
		return false;
	}
	OutLocation = Camera.GetLocation();
	return true;
}

bool FBcsCameraVisualizer::GetCustomInputCoordinateSystem(const FEditorViewportClient* ViewportClient, FMatrix& OutMatrix) const
{
	const UActorComponent* Component = GetEditedComponent();
	FTransform Camera;
	if (!ViewportClient || ViewportClient->GetWidgetCoordSystemSpace() != COORD_Local
		|| !ReadCameraTransform(Component, FindCameraFields(Component ? Component->GetClass() : nullptr), Camera))
	{
		return false;
	}
	// Im lokalen Modus zeigt der Gizmo entlang der Kamera: X Blickrichtung
	OutMatrix = FRotationMatrix::Make(Camera.GetRotation());
	return true;
}

bool FBcsCameraVisualizer::HandleInputDelta(FEditorViewportClient* ViewportClient, FViewport* Viewport, FVector& DeltaTranslate, FRotator& DeltaRotate, FVector& DeltaScale)
{
	UActorComponent* Component = GetEditedComponent();
	const FCameraFields Fields = FindCameraFields(Component ? Component->GetClass() : nullptr);
	FTransform Camera;
	if (!ReadCameraTransform(Component, Fields, Camera))
	{
		return false;
	}
	if (DeltaTranslate.IsZero() && DeltaRotate.IsZero())
	{
		return true;
	}

	// Kamera = CameraOffset * Socket. Der Socket bleibt, daraus den neuen Offset rechnen
	FTransform& Offset = *Fields.Offset->ContainerPtrToValuePtr<FTransform>(Component);
	const FTransform Socket = Offset.Inverse() * Camera;
	FTransform Moved = Camera;
	Moved.AddToTranslation(DeltaTranslate);
	Moved.SetRotation((DeltaRotate.Quaternion() * Camera.GetRotation()).GetNormalized());

	Component->Modify();
	FTransform NewOffset = Moved.GetRelativeTransform(Socket);
	NewOffset.SetScale3D(Offset.GetScale3D());
	Offset = NewOffset;
	// Gibt die Aenderung im Blueprint-Editor auch an die Vorlage weiter und markiert das Paket als geaendert
	NotifyPropertyModified(Component, Fields.Offset);
	GEditor->RedrawLevelEditingViewports(true);
	return true;
}

void FBcsCameraVisualizer::TrackingStarted(FEditorViewportClient* InViewportClient)
{
	// Ein Zug mit der Maus ist ein Schritt fuer Rueckgaengig
	if (GetEditedComponent())
	{
		Transaction = MakeUnique<FScopedTransaction>(NSLOCTEXT("BaseClassStudio", "MoveCameraOffset", "Kamera ausrichten"));
	}
}

void FBcsCameraVisualizer::TrackingStopped(FEditorViewportClient* InViewportClient, bool bInDidMove)
{
	if (Transaction.IsValid() && !bInDidMove)
	{
		Transaction->Cancel();
	}
	Transaction.Reset();
}

void FBcsCameraVisualizer::EndEditing()
{
	Transaction.Reset();
	EditedPath.Reset();
}

UActorComponent* FBcsCameraVisualizer::GetEditedComponent() const
{
	return Cast<UActorComponent>(EditedPath.GetComponent());
}
