import type { ParamDef, ParamValue } from '@bcs/core';

export function ParamField({ def, value, onChange, tags, id }: {
  def: ParamDef;
  value: ParamValue;
  onChange: (v: ParamValue) => void;
  tags: string[];
  id: string;
}) {
  const label = (
    <label htmlFor={id}>
      {def.label}
      {def.einheit && <span className="unit"> ({def.einheit})</span>}
    </label>
  );
  switch (def.typ) {
    case 'float':
    case 'int':
      return (
        <div className="field">
          {label}
          <input
            id={id}
            type="number"
            step={def.typ === 'int' ? 1 : 'any'}
            min={def.min}
            max={def.max}
            value={typeof value === 'number' ? value : Number(value)}
            onChange={(e) => {
              const n = e.target.valueAsNumber;
              if (Number.isFinite(n)) onChange(def.typ === 'int' ? Math.round(n) : n);
            }}
          />
        </div>
      );
    case 'bool':
      return (
        <div className="field field-check">
          <input id={id} type="checkbox" checked={value === true} onChange={(e) => onChange(e.target.checked)} />
          {label}
        </div>
      );
    case 'enum':
      return (
        <div className="field">
          {label}
          <select id={id} value={String(value)} onChange={(e) => onChange(e.target.value)}>
            {def.optionen?.map((o) => <option key={o.wert} value={o.wert}>{o.label}</option>)}
          </select>
        </div>
      );
    case 'tag':
      return (
        <div className="field">
          {label}
          <input id={id} list={`${id}-tags`} value={String(value)} spellCheck={false} onChange={(e) => onChange(e.target.value)} />
          <datalist id={`${id}-tags`}>{tags.map((t) => <option key={t} value={t} />)}</datalist>
          {tags.length > 0 && !tags.includes(String(value)) && (
            <span className="field-warn">Tag kommt im Workspace nicht vor, die Suche fände nichts.</span>
          )}
        </div>
      );
    default:
      return (
        <div className="field">
          {label}
          <input id={id} value={String(value)} onChange={(e) => onChange(e.target.value)} />
        </div>
      );
  }
}
