/**
 * Zugriff auf Bausätze. In der Desktop-Hülle liegt die Bibliothek im Unreal-Projekt (src-tauri/src/library.rs), im Browser nur im
 * Speicher: zum Ausprobieren und für Tests, ohne Blender und Unreal.
 */
import { freeName, parseKit, type KitFiles, type KitText, type Variant } from './kitFile.js';

export const isDesktop = typeof window !== 'undefined' && '__TAURI_INTERNALS__' in window;

/** `same`: Unreal hat diesen Stand. `different`: hier hat sich seitdem etwas geändert. */
export type UnrealState = 'same' | 'different' | 'missing';
export interface Entry {
  /** Ordnername. `Houses/<Kennung>` für ein eigenes Modell statt eines echten Hauses, `BUILTIN:<Region>` für eingebaute Teile, `BUILTIN:Houses/<Kennung>` für bekannte echte Gebäude, `Materials/<Name>` für ein Material. */
  id: string;
  kind: 'kit' | 'house' | 'builtin' | 'known' | 'material';
  text: string;
  variants: Variant[];
  unreal: UnrealState;
  /** Ändert sich mit den Modulen und Texturen, nicht mit den Einstellungen. */
  stamp: string;
  /** Millisekunden seit 1970, 0 für eingebaute Teile. */
  changed: number;
}
export interface HouseWish {
  wide: number;
  deep: number;
  floors: number;
  kind: string;
  seed: number;
}
/** Ein Modul, das es im Bausatz noch nicht gibt. `like`: eine Kopie dieses Moduls, leer: ein Kasten in passender Größe. */
export interface NewModule {
  slot: string;
  name: string;
  like: string;
}
export interface Project {
  dir: string;
  name: string;
}

export interface Backend {
  /** Projekt vom Start, aus dem letzten Mal oder aus update-tool. */
  startProject(): Promise<string | null>;
  openProject(path: string): Promise<Project>;
  list(project: string): Promise<Entry[]>;
  modules(project: string, id: string): Promise<ArrayBuffer>;
  /** Adresse eines Bildes. */
  texture(project: string, id: string, name: string): Promise<string>;
  saveKit(project: string, id: string, text: string): Promise<void>;
  /** Tauscht Einstellungen und Module zusammen aus. Der alte Stand kommt in den Papierkorb der Bibliothek. */
  saveModules(project: string, id: string, files: KitFiles): Promise<void>;
  saveVariants(project: string, id: string, variants: Variant[]): Promise<void>;
  /** Kopiert einen Bausatz mit allem. Liefert den neuen Namen. */
  copy(project: string, id: string, name: string): Promise<string>;
  /** Legt den Bausatz in den Papierkorb der Bibliothek. */
  remove(project: string, id: string): Promise<void>;
  toUnreal(project: string, id: string): Promise<void>;
  /** Legt ein Material ohne Bilder an. Liefert seinen Namen. */
  createMaterial(project: string, name: string, text: string): Promise<string>;
  saveMaterial(project: string, id: string, text: string): Promise<void>;
  saveTexture(project: string, id: string, name: string, data: Uint8Array): Promise<void>;
  /** Öffnet den Bausatz in Blender. Liefert einen Satz, was passiert ist. */
  openBlender(project: string, id: string, select: string[], add: NewModule | null, house: HouseWish, blender: string): Promise<string>;
  /** Öffnet ein bekanntes echtes Gebäude mit Vorlage und Rohbau in Blender. */
  openHouse(project: string, id: string, blender: string): Promise<string>;
}
/** `BUILTIN:Houses/HH_1` wird zu `Houses/HH_1`, so heißt das eigene Modell dafür. */
export const ownHouseId = (id: string) => id.replace(/^BUILTIN:/, '');

let builtins: Promise<Entry[]> | null = null;
/** Die Teile, aus denen das Spiel ohne eigenen Bausatz baut. Sie kommen mit der App. */
export function listBuiltins(): Promise<Entry[]> {
  builtins ??= (async () => {
    const names = (await (await fetch('/builtin/index.json')).json()) as string[];
    return Promise.all(names.map(async (name): Promise<Entry> => {
      const known = name.startsWith('Houses/');
      const text = await (await fetch(`/builtin/${name}/${known ? 'house' : 'kit'}.json`)).text();
      return { id: `BUILTIN:${name}`, kind: known ? 'known' : 'builtin', text, variants: [], unreal: 'same', stamp: 'builtin', changed: 0 };
    }));
  })();
  return builtins;
}
export const builtinModules = async (id: string): Promise<ArrayBuffer> => (await fetch(`/builtin/${id.slice(8)}/modules.bin`)).arrayBuffer();

async function call<T>(command: string, args: Record<string, unknown> | Uint8Array = {}, headers?: Record<string, string>): Promise<T> {
  const { invoke } = await import('@tauri-apps/api/core');
  try {
    return await invoke<T>(command, args, headers && { headers });
  } catch (e) {
    throw e instanceof Error ? e : new Error(typeof e === 'string' ? e : JSON.stringify(e));
  }
}

const desktop: Backend = {
  startProject: () => call('start_project'),
  openProject: (path) => call('open_project', { path }),
  list: (project) => call('library_list', { project }),
  modules: (project, id) => (id.startsWith('BUILTIN:') ? builtinModules(id) : call('library_modules', { project, id })),
  texture: async (project, id, name) => URL.createObjectURL(new Blob([await call<ArrayBuffer>('library_texture', { project, id, name })], { type: 'image/png' })),
  saveKit: (project, id, text) => call('library_save_kit', { project, id, text }),
  saveModules(project, id, { text, modules }) {
    const head = new TextEncoder().encode(JSON.stringify(text, null, 1));
    const body = new Uint8Array(4 + head.length + modules.byteLength);
    new DataView(body.buffer).setUint32(0, head.length, true);
    body.set(head, 4);
    body.set(new Uint8Array(modules), 4 + head.length);
    return call('library_save_modules', body, { 'bcs-project': encodeURIComponent(project), 'bcs-id': encodeURIComponent(id) });
  },
  saveVariants: (project, id, variants) => call('library_save_variants', { project, id, variants }),
  async copy(project, id, name) {
    if (!id.startsWith('BUILTIN:')) return call('library_copy', { project, id, name });
    const entry = (await listBuiltins()).find((known) => known.id === id)!;
    return call('library_create', { project, name, text: entry.text, modules: Array.from(new Uint8Array(await builtinModules(id))) });
  },
  remove: (project, id) => call('library_remove', { project, id }),
  toUnreal: (project, id) => call('library_to_unreal', { project, id }),
  createMaterial: (project, name, text) => call('material_create', { project, name, text }),
  saveMaterial: (project, id, text) => call('material_save', { project, id, text }),
  saveTexture: (project, id, name, data) => call('material_texture', data, { 'bcs-project': encodeURIComponent(project), 'bcs-id': encodeURIComponent(id), 'bcs-name': encodeURIComponent(name) }),
  openBlender: (project, id, select, add, house, blender) => call('blender_open', { project, id, select, add, house, blender: blender || null }),
  openHouse: async (project, id, blender) => call('blender_open_house', { project, id: ownHouseId(id).slice('Houses/'.length), template: await (await fetch(`/builtin/${ownHouseId(id)}/template.json`)).text(), blender: blender || null }),
};

/** Nur im Speicher. */
export function memoryBackend(): Backend {
  const kits = new Map<string, Entry & { data: ArrayBuffer; sent: string }>();
  const pictures = new Map<string, Blob>();
  const get = (id: string) => {
    const kit = kits.get(id);
    if (!kit) throw new Error(`${id} gibt es nicht.`);
    return kit;
  };
  const state = (kit: Entry & { sent: string }): UnrealState => (!kit.sent ? 'missing' : kit.sent === kit.text + kit.stamp ? 'same' : 'different');
  const desktopOnly = () => Promise.reject(new Error('Das geht nur in der Desktop-App.'));
  return {
    startProject: async () => 'Vorschau',
    openProject: async (path) => ({ dir: path, name: 'Vorschau im Browser' }),
    list: async () => [...kits.values()].map((kit) => ({ id: kit.id, kind: kit.kind, text: kit.text, variants: kit.variants, stamp: kit.stamp, changed: kit.changed, unreal: state(kit) })),
    modules: async (_project, id) => (id.startsWith('BUILTIN:') ? builtinModules(id) : get(id).data),
    texture: async (_project, id, name) => URL.createObjectURL(pictures.get(`${id}/${name}`)!),
    async createMaterial(_project, name, text) {
      const free = freeName(name, [...kits.keys()].map((id) => id.replace(/^Materials\//, '')));
      const id = `Materials/${free}`;
      kits.set(id, { id, kind: 'material', text, variants: [], stamp: '0', changed: Date.now(), unreal: 'missing', sent: '', data: new ArrayBuffer(0) });
      return free;
    },
    async saveMaterial(_project, id, text) {
      Object.assign(get(id), { text, changed: Date.now() });
    },
    async saveTexture(_project, id, name, data) {
      pictures.set(`${id}/${name}`, new Blob([data.slice()], { type: 'image/png' }));
      get(id).stamp = String(Number(get(id).stamp) + 1);
    },
    async saveKit(_project, id, text) {
      Object.assign(get(id), { text, changed: Date.now() });
    },
    async saveModules(_project, id, { text, modules }) {
      Object.assign(get(id), { text: JSON.stringify(text), data: modules, stamp: `m${Date.now()}`, changed: Date.now() });
    },
    async saveVariants(_project, id, variants) {
      get(id).variants = variants;
    },
    async copy(_project, id, name) {
      const from = id.startsWith('BUILTIN:') ? (await listBuiltins()).find((known) => known.id === id)! : get(id);
      const free = freeName(name, kits.keys());
      const text: KitText = { ...parseKit(from.text), name: free };
      kits.set(free, { ...from, id: free, kind: 'kit', text: JSON.stringify(text), variants: [...from.variants], changed: Date.now(), sent: '', data: await this.modules('', id) });
      return free;
    },
    async remove(_project, id) {
      kits.delete(id);
    },
    async toUnreal(_project, id) {
      const kit = get(id);
      kit.sent = kit.text + kit.stamp;
    },
    openBlender: desktopOnly,
    openHouse: desktopOnly,
  };
}

export const backend: Backend = isDesktop ? desktop : memoryBackend();
