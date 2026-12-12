#pragma once

#include "CoreMinimal.h"
#include "ComponentVisualizer.h"
#include "ScopedTransaction.h"

class FStructProperty;
class UFunction;

/**
 * Viewport-Gizmo fuer Kameras aus dem Baustein "Kamera fuer Terminal" (cam).
 *
 * Gilt fuer jede Scene Component, die eine UFUNCTION GetCameraTransform und eine FTransform-Eigenschaft
 * CameraOffset hat, also jede generierte Klasse mit IBcsCameraSource. Das Plugin kennt die generierten
 * Klassen nicht und findet beides ueber Reflection. Zeichnet den Blickkegel, ein Klick darauf zeigt den
 * Gizmo an der Kamera. Verschieben und Drehen aendert CameraOffset relativ zum Socket.
 */
class FBcsCameraVisualizer : public FComponentVisualizer
{
public:
	/** Kurz fuer die Pruefung, ob eine Klasse eine Kamera hat. Leer, wenn nicht. */
	struct FCameraFields
	{
		UFunction* GetTransform = nullptr;
		FStructProperty* Offset = nullptr;
		const FProperty* FieldOfView = nullptr;
		const FProperty* AspectRatio = nullptr;
		const FProperty* Enabled = nullptr;

		bool IsValid() const { return GetTransform && Offset; }
	};

	static FCameraFields FindCameraFields(const UClass* Class);

	virtual void DrawVisualization(const UActorComponent* Component, const FSceneView* View, FPrimitiveDrawInterface* PDI) override;
	virtual bool VisProxyHandleClick(FEditorViewportClient* InViewportClient, HComponentVisProxy* VisProxy, const FViewportClick& Click) override;
	virtual bool GetWidgetLocation(const FEditorViewportClient* ViewportClient, FVector& OutLocation) const override;
	virtual bool GetCustomInputCoordinateSystem(const FEditorViewportClient* ViewportClient, FMatrix& OutMatrix) const override;
	virtual bool HandleInputDelta(FEditorViewportClient* ViewportClient, FViewport* Viewport, FVector& DeltaTranslate, FRotator& DeltaRotate, FVector& DeltaScale) override;
	virtual void TrackingStarted(FEditorViewportClient* InViewportClient) override;
	virtual void TrackingStopped(FEditorViewportClient* InViewportClient, bool bInDidMove) override;
	virtual void EndEditing() override;
	virtual UActorComponent* GetEditedComponent() const override;

private:
	/** Weltlage der Kamera ueber GetCameraTransform der Komponente. */
	static bool ReadCameraTransform(const UActorComponent* Component, const FCameraFields& Fields, FTransform& OutTransform);

	/** Die Komponente, deren Kamera gerade bearbeitet wird. Ueber den Pfad, damit es auch nach einem Neuaufbau des Blueprints passt. */
	FComponentPropertyPath EditedPath;

	/** Laeuft, solange die Maus den Gizmo zieht. */
	TUniquePtr<FScopedTransaction> Transaction;
};
