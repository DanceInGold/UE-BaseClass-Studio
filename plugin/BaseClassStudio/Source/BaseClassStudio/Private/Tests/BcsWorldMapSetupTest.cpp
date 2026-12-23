#include "BcsWorldMapSetup.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

/** Zeilen, wie scripts/world-map.mjs sie mit --json schreibt. Format: scripts/lib/map-events.mjs. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBcsWorldMapEventsTest, "BaseClassStudio.WorldMap.Events", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBcsWorldMapEventsTest::RunTest(const FString& Parameters)
{
	const TSharedRef<FBcsWorldMapSetup> Setup = MakeShared<FBcsWorldMapSetup>();
	Setup->ReadLine(TEXT("(node:1) Warning: kein JSON"));
	TestFalse(TEXT("Fremde Zeilen sind kein Zustand"), Setup->GetStatus().IsSet());

	Setup->ReadLine(TEXT("{\"type\":\"status\",\"groups\":[{\"id\":\"world\",\"name\":\"Weltweit\",\"kind\":\"one\",\"options\":[{\"id\":\"grob\",\"name\":\"Grob\",\"description\":\"\",\"sizeMb\":4,\"memoryGb\":0,\"needs\":[]},")
		TEXT("{\"id\":\"osm-world\",\"name\":\"Genau\",\"description\":\"\",\"sizeMb\":930,\"memoryGb\":8,\"needs\":[\"osm\"]}]}],\"sources\":[{\"id\":\"osm\",\"name\":\"OSM\",\"downloadMb\":930,\"present\":true}],")
		TEXT("\"installed\":{\"name\":\"\\u00c4rmelkanal\",\"sizeMb\":12.5,\"selection\":[\"grob\"],\"attribution\":\"\"},\"cache\":{\"dir\":\"/x\",\"sizeMb\":3},\"memoryGb\":32}"));
	if (!TestTrue(TEXT("Zustand gelesen"), Setup->GetStatus().IsSet()))
	{
		return false;
	}
	const FBcsMapStatus& Status = Setup->GetStatus().GetValue();
	TestEqual(TEXT("Gruppen"), Status.Groups.Num(), 1);
	TestTrue(TEXT("Nur eine waehlbar"), Status.Groups[0].bSingle);
	TestEqual(TEXT("Optionen"), Status.Groups[0].Options.Num(), 2);
	TestEqual(TEXT("Rohdaten"), Status.Groups[0].Options[1].Needs.Num(), 1);
	TestTrue(TEXT("Rohdaten da"), Status.Sources[0].bPresent);
	TestEqual(TEXT("Umlaut"), Status.InstalledName, FString(TEXT("\u00c4rmelkanal")));
	TestEqual(TEXT("Auswahl"), Status.InstalledSelection.Num(), 1);

	Setup->ReadLine(TEXT("{\"type\":\"progress\",\"done\":25,\"total\":100,\"unit\":\"bytes\"}"));
	TestEqual(TEXT("Fortschritt"), Setup->GetProgress().Get(0.0f), 0.25f);
	Setup->ReadLine(TEXT("{\"type\":\"step\",\"index\":2,\"count\":3,\"text\":\"Karte bauen\"}"));
	TestFalse(TEXT("Neuer Schritt, Fortschritt unbekannt"), Setup->GetProgress().IsSet());

	Setup->ReadLine(TEXT("{\"type\":\"done\",\"text\":\"fertig\"}"));
	TestFalse(TEXT("Fertig ist kein Fehler"), Setup->HasError());
	return true;
}

#endif
