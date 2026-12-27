/** Kleine Stadt im Aufbau des Landesbetriebs, zum Prüfen ohne die echten Daten. Längen in Metern, [Ost, Nord, Höhe]. */
const ring = (points) => `<gml:LinearRing><gml:posList srsDimension="3">${[...points, points[0]].map((p) => p.map((v) => v.toFixed(3)).join(' ')).join(' ')}</gml:posList></gml:LinearRing>`;
const surface = (kind, [outer, ...holes]) => `<bldg:boundedBy><bldg:${kind}Surface gml:id="s"><bldg:lod2MultiSurface><gml:MultiSurface><gml:surfaceMember><gml:Polygon><gml:exterior>${ring(outer)}</gml:exterior>${holes.map((h) => `<gml:interior>${ring(h)}</gml:interior>`).join('')}</gml:Polygon></gml:surfaceMember></gml:MultiSurface></bldg:lod2MultiSurface></bldg:${kind}Surface></bldg:boundedBy>`;

export const building = (id, { name, use = '31001_1010', roofType = 1000, storeys = 2, roof, walls, ground }) => `<core:cityObjectMember>\r\n<bldg:Building gml:id="${id}">${name ? `<gml:name>${name}</gml:name>` : ''}<bldg:function>${use}</bldg:function><bldg:roofType>${roofType}</bldg:roofType><bldg:measuredHeight uom="urn:adv:uom:m">1</bldg:measuredHeight><bldg:storeysAboveGround>${storeys}</bldg:storeysAboveGround>${roof.map((r) => surface('Roof', r)).join('')}${walls.map((w) => surface('Wall', [w])).join('')}${surface('Ground', ground)}</bldg:Building>\r\n</core:cityObjectMember>`;

const [E, N, Z] = [565000, 5934000, 8];
const at = (x, y, z) => [E + x, N + y, Z + z];
/** Wände um einen Ring, gegen den Uhrzeigersinn, alle gleich hoch. */
const around = (points, height) => points.map((a, i) => { const b = points[(i + 1) % points.length]; return [at(...a, 0), at(...b, 0), at(...b, height), at(...a, height)]; });
const flat = (points, z) => points.map((p) => at(...p, z));

/** Satteldach, First von West nach Ost, 12 × 9 m, Traufe 7 m, First 11 m. Traufen auf 2 mm ungenau wie in der Vorlage. */
export const gable = (id, x, y, more = {}) => building(id, {
  roofType: 3100, ...more,
  roof: [
    [[at(x, y, 7.002), at(x + 12, y, 7), at(x + 12, y + 4.5, 11), at(x, y + 4.5, 11)]],
    [[at(x + 12, y + 9, 7), at(x, y + 9, 7), at(x, y + 4.5, 11), at(x + 12, y + 4.5, 11)]],
  ],
  walls: [
    [at(x, y, 0), at(x + 12, y, 0), at(x + 12, y, 7), at(x, y, 7)],
    [at(x + 12, y, 0), at(x + 12, y + 9, 0), at(x + 12, y + 9, 7), at(x + 12, y + 4.5, 11), at(x + 12, y, 7)],
    [at(x + 12, y + 9, 0), at(x, y + 9, 0), at(x, y + 9, 7), at(x + 12, y + 9, 7)],
    [at(x, y + 9, 0), at(x, y, 0), at(x, y, 7), at(x, y + 4.5, 11), at(x, y + 9, 7)],
  ],
  ground: [flat([[x, y], [x, y + 9], [x + 12, y + 9], [x + 12, y]], 0)],
});

/** Flachdach um einen Innenhof. */
export const court = (id, x, y, more = {}) => {
  const outer = [[x, y], [x + 40, y], [x + 40, y + 30], [x, y + 30]], inner = [[x + 12, y + 10], [x + 12, y + 20], [x + 28, y + 20], [x + 28, y + 10]];
  return building(id, { use: '31001_2020', storeys: 5, ...more, roof: [[flat(outer, 18), flat(inner, 18)]], walls: [...around(outer, 18), ...around(inner, 18)], ground: [flat([...outer].reverse(), 0), flat([...inner].reverse(), 0)] });
};

/** Hoher und niedriger Teil nebeneinander, dazwischen eine Stufe. */
export const step = (id, x, y, more = {}) => building(id, {
  use: '31001_2143', storeys: 1, ...more,
  roof: [[flat([[x, y], [x + 20, y], [x + 20, y + 15], [x, y + 15]], 12)], [flat([[x + 20, y], [x + 35, y], [x + 35, y + 15], [x + 20, y + 15]], 5)]],
  walls: [
    [at(x, y, 0), at(x + 35, y, 0), at(x + 35, y, 5), at(x + 20, y, 5), at(x + 20, y, 12), at(x, y, 12)],
    [at(x + 35, y, 0), at(x + 35, y + 15, 0), at(x + 35, y + 15, 5), at(x + 35, y, 5)],
    [at(x + 35, y + 15, 0), at(x, y + 15, 0), at(x, y + 15, 12), at(x + 20, y + 15, 12), at(x + 20, y + 15, 5), at(x + 35, y + 15, 5)],
    [at(x, y + 15, 0), at(x, y, 0), at(x, y, 12), at(x, y + 15, 12)],
    [at(x + 20, y, 5), at(x + 20, y + 15, 5), at(x + 20, y + 15, 12), at(x + 20, y, 12)],
  ],
  ground: [flat([[x, y], [x, y + 15], [x + 35, y + 15], [x + 35, y]], 0)],
});

export const city = (...members) => `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\r\n<core:CityModel xmlns:bldg="b" xmlns:gml="g" xmlns:core="c">\r\n<gml:name>LoD2_32_565_5934_1_HH</gml:name>\r\n${members.join('\r\n')}\r\n</core:CityModel>`;
