import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { findTakenNames, readEngineNames } from '../lib/engine-names.mjs';

const stubs = join(dirname(fileURLToPath(import.meta.url)), '..', '..', 'tests', 'cpp-stubs');
const names = readEngineNames(join(stubs, 'EngineNames.h'));
const header = (base, member) => [{ path: 'TestBase.h', content: `UCLASS()\nclass TEST_API UTestBase : public ${base}\n{\n\tGENERATED_BODY()\npublic:\n\tUPROPERTY()\n\t${member}\n};\n` }];

test('kennt Namen, die schon einmal einen Windows-Build gestoppt haben', () => {
  assert.ok(names.get('UWidget').has('Cursor'));
  assert.ok(names.get('UWidget').has('Slot'));
  assert.ok(names.get('UUserWidget').has('Padding'));
});

test('jede Stub-Klasse erbt ihre Namen, damit -Wshadow sie meldet', () => {
  const homes = {
    UActorComponent: 'Components/ActorComponent.h', USceneComponent: 'Components/SceneComponent.h',
    AActor: 'GameFramework/Actor.h', APawn: 'GameFramework/Pawn.h', ACharacter: 'GameFramework/Character.h',
    UWidget: 'Blueprint/UserWidget.h', UUserWidget: 'Blueprint/UserWidget.h', SWidget: 'Widgets/SLeafWidget.h',
  };
  assert.deepEqual([...names.keys()].sort(), Object.keys(homes).sort());
  for (const [cls, file] of Object.entries(homes)) {
    const text = readFileSync(join(stubs, ...file.split('/')), 'utf8');
    assert.match(text, new RegExp(`class ${cls}\\b[^\\n]*BcsEngineNames::${cls}Names`), `${file}: ${cls} erbt BcsEngineNames::${cls}Names nicht`);
  }
});

test('findet Properties mit vergebenem Namen, auch aus der Klasse darüber', () => {
  assert.equal(findTakenNames(header('UUserWidget', 'float Cursor = 1.f;'), names)[0].owner, 'UWidget');
  assert.equal(findTakenNames(header('ACharacter', 'TObjectPtr<AActor> Owner;'), names)[0].owner, 'AActor');
  assert.equal(findTakenNames(header('USceneComponent', 'uint8 bVisible : 1;'), names).length, 1);
  assert.deepEqual(findTakenNames(header('AActor', 'float Cursor = 1.f;'), names), []);
  assert.deepEqual(findTakenNames(header('UUserWidget', 'void SetCursor(float Cursor);'), names), []);
});
