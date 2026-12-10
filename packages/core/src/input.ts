import type { Feature, InputActionDef, InputGroupDef, Issue } from './types.js';
import { asciiText } from './names.js';

/**
 * Enhanced Input für generierte Klassen. Bausteine beschreiben ihre Eingaben als Daten (`eingaben`,
 * `eingabeGruppen`). Daraus entstehen:
 *
 * - pro Input Action eine Soft-Referenz mit Standardpfad `/Game/BaseClassStudio/Input/<Kurzname>/IA_<Kurzname>_<Name>`,
 * - pro Gruppe ein Mapping Context mit Standardpfad und Priorität,
 * - ein Knopf „Create Input Assets“ (CallInEditor) und `bcs.<Kurzname>.CreateInput`, die fehlende Assets
 *   mit den Standardtasten anlegen und speichern. Vorhandene Assets bleiben unangetastet, eigene Tasten also auch,
 * - ein Ersatz zur Laufzeit: Fehlen die Assets, baut die Klasse dieselben Actions und Contexts im Speicher
 *   und warnt im Log. So läuft ein erster Test ohne Vorarbeit,
 * - `PushInput(PlayerController)`, `PopInput()`, `SetInputGroupActive(Gruppe, an)` und `LogInput()`.
 *
 * Die Tasten stehen damit nie in der Spiellogik, sondern nur als Standardbelegung der Assets.
 */

export interface InputModel {
  actions: InputActionDef[];
  groups: InputGroupDef[];
}

export function collectInput(active: Feature[], className: string, issues: Issue[]): InputModel | null {
  const actions: InputActionDef[] = [];
  const groups: InputGroupDef[] = [];
  for (const f of active) {
    for (const g of f.eingabeGruppen ?? []) {
      if (groups.some((x) => x.name === g.name)) {
        issues.push({ severity: 'error', code: 'input', className, featureId: f.id, message: `Eingabegruppe ${g.name} kommt doppelt vor.` });
        continue;
      }
      groups.push(g);
    }
    for (const a of f.eingaben ?? []) {
      if (actions.some((x) => x.name === a.name)) {
        issues.push({ severity: 'error', code: 'input', className, featureId: f.id, message: `Input Action ${a.name} kommt doppelt vor.` });
        continue;
      }
      actions.push(a);
    }
  }
  if (!actions.length && !groups.length) return null;
  return { actions, groups };
}

const VALUE_TYPE: Record<InputActionDef['typ'], string> = {
  bool: 'EInputActionValueType::Boolean',
  axis1d: 'EInputActionValueType::Axis1D',
  axis2d: 'EInputActionValueType::Axis2D',
};

function ctxProp(g: string): string {
  return `${g}InputContext`;
}

export interface InputSlots {
  includesH: string[];
  includesCpp: string[];
  forward: string[];
  publicProperties: string[];
  publicFunctions: string[];
  protectedProperties: string[];
  protectedFunctions: string[];
  ctor: string[];
  endPlay: string[];
  definitions: string[];
}

/** Code-Beiträge für eine Klasse mit Eingaben. `cls` ist die Base, `short` der Kurzname. */
export function renderInput(input: InputModel, cls: string, short: string, ownerName: string): InputSlots {
  const root = `/Game/BaseClassStudio/Input/${short}`;
  const iaName = (a: InputActionDef) => `IA_${short}_${a.name}`;
  const imcName = (g: InputGroupDef) => `IMC_${short}_${g.name}`;
  const path = (n: string) => `${root}/${n}.${n}`;

  const publicProperties: string[] = [];
  for (const g of input.groups) {
    publicProperties.push(
      `/** Mapping context of the input group ${g.name}. Default asset: ${path(imcName(g))}. Missing assets are created by Create Input Assets or replaced at runtime by built-in defaults. */\nUPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")\nTSoftObjectPtr<UInputMappingContext> ${ctxProp(g.name)};`,
      `/** Priority of the mapping context ${g.name}. Higher wins when two contexts use the same key. */\nUPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")\nint32 ${g.name}InputPriority = ${g.prioritaet};`,
    );
  }
  for (const a of input.actions) {
    publicProperties.push(
      `/** ${asciiText(a.label)}. Default asset: ${path(iaName(a))}. */\nUPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")\nTSoftObjectPtr<UInputAction> ${a.name}Action;`,
    );
  }

  const publicFunctions = [
    `/** Binds the input actions of this class for a local player and adds the mapping contexts that are active from the start. */\nUFUNCTION(BlueprintCallable, Category="Input")\nbool PushInput(APlayerController* Player);`,
    `/** Removes bindings and mapping contexts again. */\nUFUNCTION(BlueprintCallable, Category="Input")\nvoid PopInput();`,
    `/** Adds or removes the mapping context of one input group (${input.groups.map((g) => g.name).join(', ')}). */\nUFUNCTION(BlueprintCallable, Category="Input")\nvoid SetInputGroupActive(FName Group, bool bActive);`,
    `UFUNCTION(BlueprintPure, Category="Input")\nbool IsInputGroupActive(FName Group) const { return ActiveInputGroups.Contains(Group); }`,
    `UFUNCTION(BlueprintPure, Category="Input")\nAPlayerController* GetInputPlayer() const { return InputPlayer.Get(); }`,
    `/** Creates the missing input action and mapping context assets with the default keys below ${root} and saves them. Existing assets are kept. */\nUFUNCTION(CallInEditor, BlueprintCallable, Category="Input")\nvoid CreateInputAssets();`,
    `/** Writes the input state (assets or built-in defaults, active groups, player) to the output log. */\nUFUNCTION(BlueprintCallable, Category="Input")\nvoid LogInput() const;`,
  ];

  const protectedProperties = [
    'UPROPERTY(Transient)\nTObjectPtr<UEnhancedInputComponent> BcsInputComponent;',
    'TWeakObjectPtr<APlayerController> InputPlayer;',
    'TSet<FName> ActiveInputGroups;',
    'bool bInputLoaded = false;',
    'bool bInputFallback = false;',
    ...input.groups.map((g) => `UPROPERTY(Transient)\nTObjectPtr<UInputMappingContext> Loaded${g.name}Context;`),
    ...input.actions.map((a) => `UPROPERTY(Transient)\nTObjectPtr<UInputAction> Loaded${a.name}Action;`),
  ];

  const protectedFunctions = [
    'void LoadInputAssets();',
    'void BindInputActions(UEnhancedInputComponent* Input);',
    'UInputMappingContext* GetLoadedInputContext(FName Group, int32& OutPriority) const;',
    'void MapDefaultKeys(UInputMappingContext* Context, FName Group, const TMap<FName, UInputAction*>& Actions) const;',
    'static void AddDefaultKey(UInputMappingContext* Context, UInputAction* Action, const TCHAR* KeyName, bool bNegateX, bool bNegateY, bool bSwizzle);',
    'static UInputAction* CreateInputActionAsset(const TSoftObjectPtr<UInputAction>& Path, EInputActionValueType ValueType);',
    'static UInputMappingContext* CreateInputContextAsset(const TSoftObjectPtr<UInputMappingContext>& Path);',
    'static void SaveInputAsset(UObject* Asset);',
  ];

  const ctor = [
    ...input.groups.map((g) => `${ctxProp(g.name)} = TSoftObjectPtr<UInputMappingContext>(FSoftObjectPath(TEXT("${path(imcName(g))}")));`),
    ...input.actions.map((a) => `${a.name}Action = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("${path(iaName(a))}")));`),
  ];

  const defs: string[] = [];

  // ---- Laden mit Ersatz
  const loadActions = input.actions.map((a) =>
    `\tLoaded${a.name}Action = ${a.name}Action.LoadSynchronous();\n\tif (!Loaded${a.name}Action)\n\t{\n\t\tLoaded${a.name}Action = NewObject<UInputAction>(this, TEXT("${iaName(a)}_Default"));\n\t\tLoaded${a.name}Action->ValueType = ${VALUE_TYPE[a.typ]};\n\t\tbInputFallback = true;\n\t}\n`).join('');
  const mapAll = input.actions.map((a) => `\tActions.Add(TEXT("${a.name}"), Loaded${a.name}Action.Get());\n`).join('');
  const loadGroups = input.groups.map((g) =>
    `\tLoaded${g.name}Context = ${ctxProp(g.name)}.LoadSynchronous();\n\tif (!Loaded${g.name}Context)\n\t{\n\t\tLoaded${g.name}Context = NewObject<UInputMappingContext>(this, TEXT("${imcName(g)}_Default"));\n\t\tMapDefaultKeys(Loaded${g.name}Context, TEXT("${g.name}"), Actions);\n\t\tbInputFallback = true;\n\t}\n`).join('');
  defs.push(
    `void ${cls}::LoadInputAssets()\n{\n\tbInputLoaded = true;\n\tbInputFallback = false;\n${loadActions}\tTMap<FName, UInputAction*> Actions;\n${mapAll}${loadGroups}\tif (bInputFallback)\n\t{\n\t\tUE_LOG(LogTemp, Warning, TEXT("%s: input assets below ${root} are missing, using built-in default keys. Create them with Create Input Assets in the details panel or bcs.${short}.CreateInput."), *GetNameSafe(${ownerName}));\n\t}\n}`,
  );

  // ---- Bindungen
  const binds = input.actions.flatMap((a) => a.bindungen.map((b) =>
    `\tif (Loaded${a.name}Action)\n\t{\n\t\tInput->BindAction(Loaded${a.name}Action.Get(), ETriggerEvent::${b.ereignis}, this, &ThisClass::${b.funktion});\n\t}\n`)).join('');
  defs.push(`void ${cls}::BindInputActions(UEnhancedInputComponent* Input)\n{\n${binds}}`);

  // ---- Contexts
  const getCtx = input.groups.map((g) =>
    `\tif (Group == FName(TEXT("${g.name}")))\n\t{\n\t\tOutPriority = ${g.name}InputPriority;\n\t\treturn Loaded${g.name}Context.Get();\n\t}\n`).join('');
  defs.push(`UInputMappingContext* ${cls}::GetLoadedInputContext(FName Group, int32& OutPriority) const\n{\n\tOutPriority = 0;\n${getCtx}\treturn nullptr;\n}`);

  const mapKeys = input.groups.map((g) => {
    const lines = input.actions.filter((a) => a.gruppe === g.name).flatMap((a) => a.tasten.map((k) =>
      `\t\tif (UInputAction* const* Found = Actions.Find(TEXT("${a.name}")))\n\t\t{\n\t\t\tAddDefaultKey(Context, *Found, TEXT("${k.taste}"), ${k.negieren?.includes('X') ? 'true' : 'false'}, ${k.negieren?.includes('Y') ? 'true' : 'false'}, ${k.tauschen ? 'true' : 'false'});\n\t\t}\n`)).join('');
    return `\tif (Group == FName(TEXT("${g.name}")))\n\t{\n${lines}\t}\n`;
  }).join('');
  defs.push(`void ${cls}::MapDefaultKeys(UInputMappingContext* Context, FName Group, const TMap<FName, UInputAction*>& Actions) const\n{\n\tif (!Context)\n\t{\n\t\treturn;\n\t}\n${mapKeys}}`);

  defs.push(`void ${cls}::AddDefaultKey(UInputMappingContext* Context, UInputAction* Action, const TCHAR* KeyName, bool bNegateX, bool bNegateY, bool bSwizzle)
{
	if (!Context || !Action)
	{
		return;
	}
	FEnhancedActionKeyMapping& Mapping = Context->MapKey(Action, FKey(KeyName));
	if (bSwizzle)
	{
		UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Context);
		Swizzle->Order = EInputAxisSwizzle::YXZ;
		Mapping.Modifiers.Add(Swizzle);
	}
	if (bNegateX || bNegateY)
	{
		UInputModifierNegate* Negate = NewObject<UInputModifierNegate>(Context);
		Negate->bX = bNegateX;
		Negate->bY = bNegateY;
		Negate->bZ = false;
		Mapping.Modifiers.Add(Negate);
	}
}`);

  // ---- Push, Pop, Gruppen
  const startGroups = input.groups.filter((g) => g.beimStartAktiv).map((g) => `\tSetInputGroupActive(TEXT("${g.name}"), true);\n`).join('');
  defs.push(`bool ${cls}::PushInput(APlayerController* Player)
{
	if (!Player || !Player->IsLocalController())
	{
		return false;
	}
	if (InputPlayer.Get() == Player && BcsInputComponent)
	{
		return true;
	}
	PopInput();
	if (!bInputLoaded)
	{
		LoadInputAssets();
	}
	BcsInputComponent = NewObject<UEnhancedInputComponent>(Player, MakeUniqueObjectName(Player, UEnhancedInputComponent::StaticClass(), TEXT("BcsInput_${short}")));
	BcsInputComponent->RegisterComponent();
	BindInputActions(BcsInputComponent);
	Player->PushInputComponent(BcsInputComponent);
	InputPlayer = Player;
${startGroups}	return true;
}`);
  defs.push(`void ${cls}::PopInput()
{
	APlayerController* Player = InputPlayer.Get();
	for (const FName& Group : ActiveInputGroups.Array())
	{
		SetInputGroupActive(Group, false);
	}
	ActiveInputGroups.Reset();
	if (BcsInputComponent)
	{
		if (Player)
		{
			Player->PopInputComponent(BcsInputComponent);
		}
		if (IsValid(BcsInputComponent))
		{
			BcsInputComponent->DestroyComponent();
		}
	}
	BcsInputComponent = nullptr;
	InputPlayer = nullptr;
}`);
  defs.push(`void ${cls}::SetInputGroupActive(FName Group, bool bActive)
{
	if (bActive == ActiveInputGroups.Contains(Group))
	{
		return;
	}
	APlayerController* Player = InputPlayer.Get();
	ULocalPlayer* LocalPlayer = Player ? Player->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	int32 Priority = 0;
	UInputMappingContext* Context = GetLoadedInputContext(Group, Priority);
	if (bActive)
	{
		if (!Subsystem || !Context)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: cannot activate input group %s (no local player or no mapping context). Call PushInput first."), *GetNameSafe(${ownerName}), *Group.ToString());
			return;
		}
		Subsystem->AddMappingContext(Context, Priority);
		ActiveInputGroups.Add(Group);
	}
	else
	{
		if (Subsystem && Context)
		{
			Subsystem->RemoveMappingContext(Context);
		}
		ActiveInputGroups.Remove(Group);
	}
}`);

  // ---- Assets anlegen (nur Editor)
  const createActions = input.actions.map((a) => `\tActions.Add(TEXT("${a.name}"), CreateInputActionAsset(${a.name}Action, ${VALUE_TYPE[a.typ]}));\n`).join('');
  const createGroups = input.groups.map((g) =>
    `\tif (!${ctxProp(g.name)}.LoadSynchronous())\n\t{\n\t\tif (UInputMappingContext* Context = CreateInputContextAsset(${ctxProp(g.name)}))\n\t\t{\n\t\t\tMapDefaultKeys(Context, TEXT("${g.name}"), Actions);\n\t\t\tSaveInputAsset(Context);\n\t\t\t++Created;\n\t\t}\n\t}\n`).join('');
  defs.push(`void ${cls}::CreateInputAssets()
{
#if WITH_EDITOR
	int32 Created = 0;
	TMap<FName, UInputAction*> Actions;
${createActions}${createGroups}	UE_LOG(LogTemp, Display, TEXT("${short}: input assets below ${root} are ready (%d mapping context(s) created). Bindings stay editable in the assets."), Created);
	bInputLoaded = false;
#else
	UE_LOG(LogTemp, Warning, TEXT("${short}: input assets can only be created in the editor."));
#endif
}`);
  defs.push(`UInputAction* ${cls}::CreateInputActionAsset(const TSoftObjectPtr<UInputAction>& Path, EInputActionValueType ValueType)
{
	if (UInputAction* Existing = Path.LoadSynchronous())
	{
		return Existing;
	}
#if WITH_EDITOR
	const FSoftObjectPath ObjectPath = Path.ToSoftObjectPath();
	const FString PackageName = ObjectPath.GetLongPackageName();
	if (PackageName.IsEmpty())
	{
		return nullptr;
	}
	UPackage* Package = CreatePackage(*PackageName);
	UInputAction* Action = NewObject<UInputAction>(Package, FName(*ObjectPath.GetAssetName()), RF_Public | RF_Standalone | RF_Transactional);
	Action->ValueType = ValueType;
	SaveInputAsset(Action);
	return Action;
#else
	return nullptr;
#endif
}`);
  defs.push(`UInputMappingContext* ${cls}::CreateInputContextAsset(const TSoftObjectPtr<UInputMappingContext>& Path)
{
#if WITH_EDITOR
	const FSoftObjectPath ObjectPath = Path.ToSoftObjectPath();
	const FString PackageName = ObjectPath.GetLongPackageName();
	if (PackageName.IsEmpty())
	{
		return nullptr;
	}
	UPackage* Package = CreatePackage(*PackageName);
	return NewObject<UInputMappingContext>(Package, FName(*ObjectPath.GetAssetName()), RF_Public | RF_Standalone | RF_Transactional);
#else
	return nullptr;
#endif
}`);
  defs.push(`#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

void ${cls}::SaveInputAsset(UObject* Asset)
{
#if WITH_EDITOR
	if (!Asset)
	{
		return;
	}
	UPackage* Package = Asset->GetPackage();
	FAssetRegistryModule::AssetCreated(Asset);
	Package->MarkPackageDirty();
	const FString FileName = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	if (!UPackage::SavePackage(Package, Asset, *FileName, SaveArgs))
	{
		UE_LOG(LogTemp, Warning, TEXT("Could not save %s. Save it with File > Save All."), *Package->GetName());
	}
#endif
}`);

  // ---- Log und Konsole
  const logActions = input.actions.map((a) =>
    `\tUE_LOG(LogTemp, Display, TEXT("  action %-14s %s"), TEXT("${a.name}"), Loaded${a.name}Action ? *Loaded${a.name}Action->GetPathName() : *${a.name}Action.ToString());\n`).join('');
  const logGroups = input.groups.map((g) =>
    `\tUE_LOG(LogTemp, Display, TEXT("  group  %-14s priority %d, %s, %s"), TEXT("${g.name}"), ${g.name}InputPriority, ActiveInputGroups.Contains(FName(TEXT("${g.name}"))) ? TEXT("ACTIVE") : TEXT("inactive"), Loaded${g.name}Context ? *Loaded${g.name}Context->GetPathName() : *${ctxProp(g.name)}.ToString());\n`).join('');
  defs.push(`void ${cls}::LogInput() const
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogTemp, Display, TEXT("%s: input player %s, %s"), *GetNameSafe(${ownerName}), *GetNameSafe(InputPlayer.Get()), !bInputLoaded ? TEXT("not loaded yet") : (bInputFallback ? TEXT("BUILT-IN DEFAULT KEYS (assets missing)") : TEXT("assets")));
${logGroups}${logActions}#endif
}`);
  defs.push(`#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs G${short}InputCommand(
	TEXT("bcs.${short}.Input"),
	TEXT("bcs.${short}.Input [ActorFilter]: log input actions, mapping contexts and active groups of every ${short}."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
{
	const FString Filter = Args.Num() > 0 ? Args[0] : FString();
	for (TObjectIterator<${cls}> It; It; ++It)
	{
		if (It->IsTemplate() || It->GetWorld() != World)
		{
			continue;
		}
		const AActor* ItemActor = ${ownerName === 'this' ? '*It' : 'It->GetOwner()'};
		if (!Filter.IsEmpty() && (!ItemActor || !ItemActor->GetName().Contains(Filter)))
		{
			continue;
		}
		It->LogInput();
	}
}));

static FAutoConsoleCommandWithWorldAndArgs G${short}CreateInputCommand(
	TEXT("bcs.${short}.CreateInput"),
	TEXT("bcs.${short}.CreateInput: create the missing input assets of ${short} below ${root} (editor only)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
{
	if (${cls}* Defaults = GetMutableDefault<${cls}>())
	{
		Defaults->CreateInputAssets();
	}
}));
#endif`);

  return {
    includesH: ['InputActionValue.h'],
    includesCpp: [
      'EnhancedInputComponent.h', 'EnhancedInputSubsystems.h', 'InputAction.h', 'InputMappingContext.h', 'InputModifiers.h',
      'GameFramework/PlayerController.h', 'Engine/LocalPlayer.h', 'UObject/Package.h', 'UObject/UObjectGlobals.h', 'UObject/UObjectIterator.h', 'HAL/IConsoleManager.h',
    ],
    forward: ['UInputAction', 'UInputMappingContext', 'UEnhancedInputComponent', 'APlayerController'],
    publicProperties,
    publicFunctions,
    protectedProperties,
    protectedFunctions,
    ctor,
    endPlay: ['PopInput();'],
    definitions: defs,
  };
}
