import { expect, test } from 'vitest'
import { seabedAt } from './landMaps'

test('Schnitt durch den Hafen: das Becken ist so tief wie eingestellt und läuft im Meer aus', () => {
  expect(seabedAt(12, 12)).toBe(12)
  expect(seabedAt(12, 0)).toBeLessThan(2)
  // Wo das Meer von selbst tiefer ist, ändert das Becken nichts
  expect(seabedAt(400, 12)).toBe(seabedAt(400, 0))
})
