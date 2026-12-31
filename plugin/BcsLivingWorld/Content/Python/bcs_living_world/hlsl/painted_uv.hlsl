// Info.x: 1 where the coordinates count in metres, 0 where they are those of the model, see paint.py. Part.y: 0 dark inside, 1 in the open
Shade = Part.y;
return Info.x > 0.5 ? Uv / max(Size, 0.01) : Uv;
