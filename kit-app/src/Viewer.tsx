import { useEffect, useRef } from 'react';
import * as THREE from 'three';
import { OrbitControls } from 'three/examples/jsm/controls/OrbitControls.js';
import { buildGroup, disposeGroup, frameOf, makeStage, type Loaded, type PlacedPart } from './scene.js';

interface Stage {
  renderer: THREE.WebGLRenderer;
  scene: THREE.Scene;
  sun: THREE.DirectionalLight;
  camera: THREE.PerspectiveCamera;
  controls: OrbitControls;
  ground: THREE.Group;
  group: THREE.Group | null;
  marks: THREE.Group;
  draw(): void;
}

/**
 * Große Ansicht zum Drehen. Ein Klick auf ein Teil wählt sein Modul.
 * `frame`: Ändert es sich, rückt die Kamera das Ganze ins Bild. Sonst bleibt sie, wo sie ist.
 */
export function Viewer({ kit, parts, selected, frame, floor, water = false, version, onPick }: { kit: Loaded | null; parts: PlacedPart[]; selected: string | null; frame: string; /** Einzelne Module zeigt sie ohne Boden: Ein Sockel liegt ganz darunter. */ floor: boolean; /** Der Boden ist Wasser. */ water?: boolean; version: number; onPick: (module: string | null) => void }) {
  const holder = useRef<HTMLDivElement>(null);
  const stage = useRef<Stage | null>(null);
  const framed = useRef('');
  const framedKind = useRef('');
  const pick = useRef(onPick);
  pick.current = onPick;

  useEffect(() => {
    const element = holder.current!;
    const renderer = new THREE.WebGLRenderer({ antialias: true });
    renderer.toneMapping = THREE.NeutralToneMapping;
    renderer.shadowMap.enabled = true;
    renderer.shadowMap.type = THREE.PCFShadowMap;
    renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
    element.append(renderer.domElement);
    const { scene, sun } = makeStage(renderer, true);
    scene.background = new THREE.Color(0x1b2028);
    scene.fog = new THREE.Fog(0x1b2028, 100, 400);
    const camera = new THREE.PerspectiveCamera(35, 1, 0.1, 2000);
    const controls = new OrbitControls(camera, renderer.domElement);
    controls.enableDamping = false;
    const plane = new THREE.Mesh(new THREE.CircleGeometry(1000, 64), new THREE.MeshStandardMaterial({ color: 0x3a4048, roughness: 1 }));
    plane.rotation.x = -Math.PI / 2;
    plane.receiveShadow = true;
    const grid = new THREE.GridHelper(200, 200, 0x4d5663, 0x424a55);
    grid.position.y = 0.01;
    (grid.material as THREE.Material).transparent = true;
    (grid.material as THREE.Material).opacity = 0.35;
    const ground = new THREE.Group();
    ground.add(plane, grid);
    const marks = new THREE.Group();
    scene.add(ground, marks);
    // Nur zeichnen, wenn sich etwas ändert: Die App läuft neben Unreal und Blender
    let wanted = 0;
    const draw = () => {
      wanted ||= requestAnimationFrame(() => {
        wanted = 0;
        renderer.render(scene, camera);
      });
    };
    controls.addEventListener('change', draw);
    const resize = new ResizeObserver(() => {
      const { clientWidth, clientHeight } = element;
      if (!clientWidth || !clientHeight) return;
      renderer.setSize(clientWidth, clientHeight);
      camera.aspect = clientWidth / clientHeight;
      camera.updateProjectionMatrix();
      draw();
    });
    resize.observe(element);
    // Klick, nicht Drehen
    let down: [number, number] | null = null;
    const press = (e: PointerEvent) => { down = e.button === 0 ? [e.clientX, e.clientY] : null; };
    const release = (e: PointerEvent) => {
      if (!down || Math.hypot(e.clientX - down[0], e.clientY - down[1]) > 4) return;
      const box = renderer.domElement.getBoundingClientRect();
      const ray = new THREE.Raycaster();
      ray.setFromCamera(new THREE.Vector2(((e.clientX - box.left) / box.width) * 2 - 1, 1 - ((e.clientY - box.top) / box.height) * 2), camera);
      const hit = stage.current?.group && ray.intersectObjects(stage.current.group.children, false)[0];
      pick.current(hit ? (hit.object.userData.module as string) : null);
    };
    renderer.domElement.addEventListener('pointerdown', press);
    renderer.domElement.addEventListener('pointerup', release);
    stage.current = { renderer, scene, sun, camera, controls, ground, group: null, marks, draw };
    framed.current = '';
    framedKind.current = '';
    return () => {
      cancelAnimationFrame(wanted);
      resize.disconnect();
      controls.dispose();
      if (stage.current?.group) disposeGroup(stage.current.group);
      stage.current = null;
      renderer.dispose();
      renderer.domElement.remove();
    };
  }, []);

  useEffect(() => {
    const now = stage.current;
    if (!now) return;
    if (now.group) {
      now.scene.remove(now.group);
      disposeGroup(now.group);
      now.group = null;
    }
    now.ground.visible = floor;
    ((now.ground.children[0] as THREE.Mesh).material as THREE.MeshStandardMaterial).color.setHex(water ? 0x1f4258 : 0x3a4048);
    now.controls.maxPolarAngle = floor ? Math.PI * 0.5 : Math.PI;
    if (kit && parts.length) {
      now.group = buildGroup(kit, parts);
      now.scene.add(now.group);
      const { center, radius } = frameOf(now.group, floor);
      now.sun.position.copy(center).add(new THREE.Vector3(-0.55, 0.8, 0.65).multiplyScalar(radius * 3));
      now.sun.target.position.copy(center);
      Object.assign(now.sun.shadow.camera, { left: -radius * 1.3, right: radius * 1.3, top: radius * 1.3, bottom: -radius * 1.3, near: radius * 0.5, far: radius * 6 });
      now.sun.shadow.camera.updateProjectionMatrix();
      if (framed.current !== frame) {
        framed.current = frame;
        const far = (radius * 1.1) / Math.sin((now.camera.fov * Math.PI) / 360) / Math.min(1, now.camera.aspect || 1);
        // Dieselbe Ansicht in neuer Größe: Die Kamera bleibt auf ihrer Seite und rückt nur so weit weg wie nötig
        const kind = frame.split('|')[0]!;
        const side = framedKind.current === kind ? now.camera.position.clone().sub(now.controls.target).normalize() : new THREE.Vector3(-0.52, 0.3, 0.8).normalize();
        framedKind.current = kind;
        now.controls.target.copy(center);
        now.camera.position.copy(center).addScaledVector(side, far);
        now.camera.near = Math.max(far / 200, 0.02);
        now.camera.far = far * 40 + 100;
        now.camera.updateProjectionMatrix();
        Object.assign(now.scene.fog!, { near: far * 3, far: far * 9 });
        now.controls.maxDistance = far * 6;
        now.controls.update();
      }
    }
    now.draw();
  }, [kit, parts, frame, floor, water]);

  useEffect(() => stage.current?.draw(), [version]);

  // Das gewählte Modul leuchtet überall, wo es verbaut ist
  useEffect(() => {
    const now = stage.current;
    if (!now) return;
    now.marks.clear();
    for (const mesh of now.group?.children ?? []) {
      if (!(mesh instanceof THREE.InstancedMesh) || mesh.userData.module !== selected) continue;
      const mark = new THREE.InstancedMesh(mesh.geometry, new THREE.MeshBasicMaterial({ color: 0x4f9cff, transparent: true, opacity: 0.38, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 }), mesh.count);
      mark.instanceMatrix = mesh.instanceMatrix;
      now.marks.add(mark);
    }
    now.draw();
  }, [selected, kit, parts]);

  return <div ref={holder} className="viewer" />;
}
