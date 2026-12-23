#pragma once
/**
 * Namen der Member, die Unreals Basisklassen mitbringen, auch der geschützten und privaten. Nur die Namen, die Typen sind egal.
 *
 * Eine lokale Variable oder ein Parameter gleichen Namens verdeckt sie. MSVC bricht dann mit C4458 ab, clang auf dem Mac
 * meldet nichts. Die Stub-Klassen erben von diesen Strukturen, darum meldet g++ mit -Wshadow dasselbe schon in
 * "pnpm check:cpp". scripts/lib/engine-names.mjs liest die Liste auch, um Properties mit vergebenem Namen zu finden.
 *
 * Fehlt ein Name, hier ergänzen. Quelle: Epics API-Referenz der Klasse, Tabelle "Variables".
 */
namespace BcsEngineNames
{
/** UActorComponent */
struct UActorComponentNames
{
	char AssetUserData, ComponentTags, CreationMethod, MarkedForEndOfFrameUpdateState, OnComponentActivated, OnComponentDeactivated, OwnerPrivate,
		UCSModifiedProperties, UCSSerializationIndex, WorldPrivate, bAllowConcurrentTick, bAllowReregistration, bAsyncPhysicsTickEnabled, bAutoActivate,
		bAutoRegister, bCanEverAffectNavigation, bEditableWhenInherited, bHasBeenCreated, bHasBeenInitialized, bHasBegunPlay, bIsActive, bIsBeingDestroyed,
		bIsEditorOnly, bIsVisualizationComponent, bNavigationRelevant, bNeedsUCSSerializationIndexEvaluted, bNetAddressable, bNeverNeedsRenderUpdate,
		bPhysicsStateCreated, bRegistered, bRenderDynamicDataDirty, bRenderStateCreated, bRenderStateDirty, bRenderStateRecreating, bRenderTransformDirty,
		bReplicateUsingRegisteredSubObjectList, bReplicates, bRoutedPostRename, bTickInEditor, bWantsInitializeComponent;
};

/** USceneComponent */
struct USceneComponentNames
{
	char AttachChildren, AttachParent, AttachSocketName, Bounds, CachedLevelCollection, ClientAttachedChildren, ComponentToWorld, ComponentVelocity,
		DetailMode, IsRootComponentChanged, Mobility, NetOldAttachParent, NetOldAttachSocketName, PhysicsVolume, PhysicsVolumeChangedDelegate,
		RelativeLocation, RelativeRotation, RelativeRotationCache, RelativeScale3D, ScopedMovementStack, TransformUpdated, WorldRotationCache,
		bAbsoluteLocation, bAbsoluteRotation, bAbsoluteScale, bBoundsChangeTriggersStreamingDataRebuild, bComponentToWorldUpdated,
		bComputeBoundsOnceForGame, bComputeFastLocalBounds, bComputedBoundsOnceForGame, bHiddenEdTemporary, bHiddenInGame, bIsNotRenderAttachmentRoot,
		bNetUpdateAttachment, bNetUpdateTransform, bShouldBeAttached, bShouldSnapLocationWhenAttached, bShouldSnapRotationWhenAttached,
		bShouldSnapScaleWhenAttached, bShouldUpdatePhysicsVolume, bSkipUpdateOverlaps, bUseAttachParentBound, bVisible, bVisualizeComponent;
};

/** AActor */
struct AActorNames
{
	char ActorGuid, ActorInstanceGuid, AttachmentReplication, AutoReceiveInput, BlueprintCreatedComponents, Children, ContentBundleGuid, CreationTime,
		CustomTimeDilation, DataLayerAssets, DataLayers, DefaultUpdateOverlapsMethodDuringLevelStreaming, ExternalDataLayerAsset, GroupActor, HLODLayer,
		InitialLifeSpan, InputComponent, InputPriority, InstanceComponents, Instigator, Layers, MinNetUpdateFrequency, NetCullDistanceSquared, NetDormancy,
		NetDriverName, NetPriority, NetTag, NetUpdateFrequency, OnActorBeginOverlap, OnActorEndOverlap, OnActorHit, OnBeginCursorOver, OnClicked,
		OnDestroyed, OnEndCursorOver, OnEndPlay, OnInputTouchBegin, OnInputTouchEnd, OnInputTouchEnter, OnInputTouchLeave, OnReleased, OwnedComponents,
		Owner, ParentComponent, PhysicsReplicationMode, PivotOffset, PrimaryActorTick, RayTracingGroupId, RemoteRole, ReplicatedComponents,
		ReplicatedMovement, Role, RootComponent, RuntimeGrid, SpawnCollisionHandlingMethod, SpriteScale, Tags, TimerHandle_LifeSpanExpired,
		UpdateOverlapsMethodDuringLevelStreaming, bActorEnableCollision, bActorInitialized, bActorIsBeingDestroyed, bActorSeamlessTraveled,
		bAllowReceiveTickEventOnDedicatedServer, bAllowTickBeforeBeginPlay, bAlwaysRelevant, bAsyncPhysicsTickEnabled, bAutoDestroyWhenFinished,
		bBlockInput, bCallPreReplication, bCanBeDamaged, bCanBeInCluster, bCollideWhenPlacing, bEnableAutoLODGeneration, bExchangedRoles,
		bFindCameraComponentWhenViewTarget, bGenerateOverlapEventsDuringLevelStreaming, bHidden, bIgnoresOriginShifting, bIsEditorOnlyActor,
		bIsMainWorldOnly, bNetCheckedInitialPhysicsState, bNetLoadOnClient, bNetStartup, bNetTemporary, bNetUseOwnerRelevancy, bOnlyRelevantToOwner,
		bRelevantForLevelBounds, bRelevantForNetworkReplays, bReplayRewindable, bReplicateMovement, bReplicateUsingRegisteredSubObjectList, bReplicates,
		bRunningUserConstructionScript, bTearOff, bTickFunctionsRegistered;
};

/** APawn */
struct APawnNames
{
	char AIControllerClass, AllowedYawError, AutoPossessAI, AutoPossessPlayer, BaseEyeHeight, ControlInputVector, Controller, LastControlInputVector,
		LastHitBy, OverrideInputComponentClass, PlayerState, PreviousController, ReceiveControllerChangedDelegate, ReceiveRestartedDelegate,
		RemoteViewPitch, bCanAffectNavigationGeneration, bInputEnabled, bProcessingOutsideWorldBounds, bUseControllerRotationPitch,
		bUseControllerRotationRoll, bUseControllerRotationYaw;
};

/** ACharacter */
struct ACharacterNames
{
	char ArrowComponent, BaseRotationOffset, BaseTranslationOffset, BasedMovement, CapsuleComponent, CharacterMovement, CrouchedEyeHeight,
		JumpCurrentCount, JumpCurrentCountPreJump, JumpForceTimeRemaining, JumpKeyHoldTime, JumpMaxCount, JumpMaxHoldTime, LandedDelegate, Mesh,
		MovementModeChangedDelegate, OnCharacterMovementUpdated, OnReachedJumpApex, ProxyJumpForceStartedTime, RepRootMotion, ReplicatedBasedMovement,
		ReplicatedMovementMode, RootMotionRepMoves, SavedRootMotion, bClientCheckEncroachmentOnNetUpdate, bClientUpdating, bClientWasFalling,
		bInBaseReplication, bIsCrouched, bPressedJump, bProxyIsJumpForceApplied, bServerMoveIgnoreRootMotion, bSimGravityDisabled, bWasJumping;
};

/** UWidget */
struct UWidgetNames
{
	char AccessibleBehavior, AccessibleSummaryBehavior, AccessibleSummaryText, AccessibleSummaryTextDelegate, AccessibleText, AccessibleTextDelegate,
		AccessibleWidgetData, CategoryName, Clipping, Cursor, DesignWrapperWidget, DesignerFlags, DisplayLabel, EnabledFieldNotifications,
		FlowDirectionPreference, MyGCWidget, MyWidget, NativeBindings, Navigation, PixelSnapping, RenderOpacity, RenderTransform, RenderTransformPivot,
		Slot, ToolTipText, ToolTipTextDelegate, ToolTipWidget, ToolTipWidgetDelegate, Visibility, VisibilityDelegate, WidgetGeneratedBy,
		WidgetGeneratedByClass, bCanChildrenBeAccessible, bCreatedByConstructionScript, bExpandedInDesigner, bHiddenInDesigner, bIsEnabled,
		bIsEnabledDelegate, bIsVariable, bIsVolatile, bLockedInDesigner, bOverrideAccessibleDefaults, bOverride_Cursor, bRoutedSynchronizeProperties,
		bWrappedByComponent;
};

/** UUserWidget */
struct UUserWidgetNames
{
	char ActiveAnimations, ActiveSequencePlayers, AnimationTickManager, CachedWorld, ColorAndOpacity, ColorAndOpacityDelegate, DesignSizeMode,
		DesignTimeSize, DesiredFocusWidget, Extensions, ForegroundColor, ForegroundColorDelegate, InputComponent, MinimumDesiredSize, NamedSlotBindings,
		OnAnimationFinishedPlayingEvent, OnAnimationStartedPlayingEvent, OnNativeDestruct, OnNativeVisibilityChanged, OnVisibilityChanged, Padding,
		PaletteCategory, PlayerContext, PreviewBackground, Priority, QueuedWidgetAnimationTransitions, StoppedSequencePlayers, TickFrequency, WidgetTree,
		bAreExtensionsConstructed, bAreExtensionsPreConstructed, bAutomaticallyRegisterInputOnConstruction, bHasScriptImplementedPaint,
		bHasScriptImplementedTick, bInitialized, bIsFocusable, bIsTickingAnimations, bStopAction, bStoppingAllAnimations, bSupportsKeyboardFocus;
};

/** SWidget */
struct SWidgetNames
{
	char Clipping, CullingBoundsExtension, Cursor, DesiredSize, FastPathProxyHandle, MetaData, ParentWidgetPtr, PersistentState,
		PrepassLayoutScaleMultiplier, RenderOpacity, Tag, bCanHaveChildren, bCanSupportFocus, bForceVolatile, bIsHovered, bNeedsPrepass,
		bToolTipForceFieldEnabled;
};
}
