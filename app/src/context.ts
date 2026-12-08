import { createContext, useContext } from 'react';
import type { Catalog, ClassSpec, FeatureChange, GenerateResult, Issue, Project, Workspace } from '@bcs/core';
import type { Action } from './state';

export interface StudioContext {
  catalog: Catalog;
  project: Project;
  workspace: Workspace | null;
  result: GenerateResult;
  index: number;
  spec: ClassSpec | undefined;
  classIssues: Issue[];
  dispatch: (a: Action) => void;
  /** Klasse ersetzen, Regel-Änderungen als Hinweis zeigen. */
  update: (spec: ClassSpec, changes?: FeatureChange[]) => void;
}

export const Ctx = createContext<StudioContext | null>(null);

export function useStudio(): StudioContext {
  const c = useContext(Ctx);
  if (!c) throw new Error('StudioContext fehlt');
  return c;
}
