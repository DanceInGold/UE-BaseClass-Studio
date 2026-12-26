// Written by scripts/living-world/settings.mjs from Resources/settings. Do not edit
#pragma once

#include "BcsLivingSystem.h"

namespace BcsLivingSettings
{
	inline constexpr FSetting Sea[] = {
		{ TEXT("WaveScale"), TEXT("Wellenh\u00F6he"), TEXT(""), false, 0.0, 3.0, true,
			TEXT("Macht alle Wellen h\u00F6her oder flacher. Wie viel Wind weht, bestimmt weiter das Wetter."),
			TEXT("Wie stark dein Schiff schaukelt; Boote am Kai, Delfine und Wal; Die Schaumspur zerrei\u00DFt bei hohen Wellen schneller"),
			TEXT("Bug- und Heckwelle (Schiff im Wasser); Wind, Regen und Wolken (Wetter)"),
			TEXT("Reached"), 0.97, false, TEXT("Der Wert wirkt hier schw\u00E4cher, weil Wellen ab einer bestimmten Steilheit nicht weiter wachsen.") },
		{ TEXT("FoamAmount"), TEXT("Schaumkronen und Brandung"), TEXT(""), false, 0.0, 1.0, true,
			TEXT("Wie viel Wei\u00DF auf den Wellen und am Strand liegt. Bei 1 so viel, wie der Wind in Wirklichkeit macht."),
			TEXT("Nur das Bild des Wassers"),
			TEXT("Schaum am Rumpf und hinter dem Heck (Schiff im Wasser); H\u00F6he der Wellen und Auftrieb"),
			TEXT("Wind"), 4.0, false, TEXT("Bei so wenig Wind gibt es keine Schaumkronen. Der Wert ist dann nur am Strand zu sehen.") },
		{ TEXT("bWindFromWeather"), TEXT("Wind vom Wetter"), TEXT(""), true, 0.0, 1.0, false,
			TEXT("An: Der Wind des Wetters macht die Wellen. Aus: Es gelten die zwei Werte darunter, so l\u00E4uft das Meer auch ohne Wetter."),
			TEXT("H\u00F6he und Richtung der Wellen"),
			TEXT("Wolken, Regen und der Wind f\u00FCr alles andere"),
			nullptr, 0.0, false, nullptr },
		{ TEXT("OwnWindSpeed"), TEXT("Eigener Wind"), TEXT("m/s"), false, 0.0, 30.0, false,
			TEXT("Windst\u00E4rke nur f\u00FCr das Meer. 3 ist fast ruhig, 8 eine frische Brise, 25 Sturm."),
			TEXT("H\u00F6he und L\u00E4nge der Wellen; Schaumkronen; Wie rau die kleinen Wellen sind"),
			TEXT("Wolken, Regen und der Wind f\u00FCr alles andere"),
			TEXT("bWindFromWeather"), 0.5, true, TEXT("Wirkt nicht, solange \u201EWind vom Wetter\u201C an ist.") },
		{ TEXT("OwnWindFrom"), TEXT("Eigene Windrichtung"), TEXT("\u00B0"), false, 0.0, 360.0, false,
			TEXT("Woher der Wind f\u00FCr das Meer kommt: 0 Norden, 90 Osten, 180 S\u00FCden, 270 Westen."),
			TEXT("Wohin die Wellen laufen; Welche K\u00FCste Schutz gibt"),
			TEXT("Die D\u00FCnung, sie kommt von weit her aus eigener Richtung"),
			TEXT("bWindFromWeather"), 0.5, true, TEXT("Wirkt nicht, solange \u201EWind vom Wetter\u201C an ist.") },
	};
}
