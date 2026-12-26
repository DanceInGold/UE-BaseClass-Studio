// Place minus Origin without losing the last meter: the engine hands large places over as a tile and a rest.
// In: Place (world position, LWCPlace is the exact one), Tile, Rest (both of Origin). Out: cm from Origin
return LWCToFloat(LWCSubtract(LWCPlace, MakeLWCVector3(Tile, Rest)));
