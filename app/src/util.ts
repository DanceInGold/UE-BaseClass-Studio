export function download(filename: string, data: string | Uint8Array, mime = 'application/octet-stream'): void {
  const blob = new Blob([typeof data === 'string' ? data : new Uint8Array(data)], { type: mime });
  const url = URL.createObjectURL(blob);
  const a = document.createElement('a');
  a.href = url;
  a.download = filename;
  document.body.appendChild(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

export async function readJsonFiles(files: FileList | null): Promise<{ name: string; data: unknown }[]> {
  const out: { name: string; data: unknown }[] = [];
  for (const file of Array.from(files ?? [])) {
    const text = await file.text();
    out.push({ name: file.name, data: JSON.parse(text) });
  }
  return out;
}

export async function copyText(text: string): Promise<boolean> {
  try {
    await navigator.clipboard.writeText(text);
    return true;
  } catch {
    return false;
  }
}
