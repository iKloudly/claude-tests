import { places, Point } from './map'
import { Profile } from './profile'
export type Goal = Point & { text: string; kind: string; y?: number }
const at = (x: number, z: number, text: string, kind = 'use', y = 0): Goal => ({ x, z, text, kind, y })
const spot = (i: number, text: string, kind = 'use') => at(places[i].x, places[i].z, text, kind)
export const stories = [
  [
    'A fishy offer',
    'Dot • Alley Queen',
    'Tuna Trust just bought our alley. At dawn they break ground on a parking lot. Find my bookie at the Salty Paw. He owes me a favor and half a mackerel.',
    [at(-6, 57, 'Meet Dot outside Alley HQ', 'reach'), spot(1, 'Collect the fish-wrapped tip')],
  ],
  [
    'Fragile evidence',
    'Finn • Bookie',
    'The eviction order is hidden in a crate out front. Break it open before the Kennel picks it up.',
    [at(30, 56, 'Smash the marked crate', 'smash'), at(37, 56, 'Grab the court order')],
  ],
  [
    'Borrowed wheels',
    'Dot • Alley Queen',
    'A court order with no signature. Get a car to Koi Motors. My mechanic can trace the ink. Please leave him at least three wheels.',
    [at(43, 69, 'Take a vehicle with F', 'car'), at(-72, 49, 'Drive to Koi Motors', 'drive')],
  ],
  [
    'Paper trail',
    'Koi • Mechanic',
    'Press ink. The raccoons own every printer in town. A van just left for the hills. Beat it there before they shred the records.',
    [
      at(-96, 0, 'Pass the first gate', 'reach'),
      at(-96, -96, 'Beat the shredder', 'reach'),
      spot(8, 'Read the print ledger'),
    ],
  ],
  [
    'Above the law',
    'Dot • Alley Queen',
    'The bank chairman paid for the forgery. There’s a dish on our roof. Climb up and patch me into his calls.',
    [at(-24, 72, 'Hold jump against the HQ wall to climb', 'use', 5)],
  ],
  [
    'Bad reception',
    'Chairman Barks • Intercept',
    'Hello, Kennel? A cat is listening in. Bring the big net. And stop charging me for the little nets.',
    [at(-18, 55, 'Defeat the Kennel enforcers', 'fight')],
  ],
  [
    'The inside job',
    'Finn • Bookie',
    'The real deed is still in the bank. We need a crew. Meet me at the Velvet Room. Bring cash. Actually, bring the whole wallet.',
    [spot(4, 'Choose a partner', 'crew'), spot(10, 'Rig the radio relay')],
  ],
  [
    'Counterfeit collar',
    'Dot • Alley Queen',
    'One last errand. The dockmaster wears a security tag. Keep low through the yard, then lift the spare from his desk.',
    [
      at(144, -48, 'Reach the freight yard', 'reach'),
      at(159, -40, 'Crouch to slip past security', 'sneak'),
      spot(7, 'Steal the key collar'),
    ],
  ],
  [
    'Tuna Trust',
    'Finn • Bookie',
    'The vault gets audited in five minutes. We can walk in wearing the collar or go through the front in a blaze of yarn.',
    [
      at(24, -48, 'Choose a bank entrance', 'plan'),
      spot(3, 'Enter the bank'),
      at(24, -31, 'Crack the vault', 'vault'),
    ],
  ],
  [
    'Nine lives left',
    'Dot • Alley Queen',
    'Finn sold us out. Those are real sirens. Lose the patrol, then meet under the old neon sign. Keep the deed dry.',
    [at(24, -48, 'Lose the police', 'escape'), spot(2, 'Deliver the deed to Dot')],
  ],
  [
    'A dog’s dinner',
    'Finn • Bookie',
    'Fine, I sold you out. Barks has my brother in a kennel. Take him down and I’ll testify. You can even keep the mackerel.',
    [at(-96, 96, 'Defeat Chairman Barks and his guards', 'boss'), spot(9, 'Free the witness')],
  ],
  [
    'Title dispute',
    'Dot • Alley Queen',
    'Our alley is safe. The whole block is in your name. Give it to the tenants, or put your face on the money. Either way, it’s your town now.',
    [spot(0, 'Decide the fate of the alley', 'end')],
  ],
] as const
export const finales = [
  '',
  'You signed the alley over to its tenants. By morning, every window held a bowl of milk. Even Finn left one.',
  'You crowned yourself landlord. Rent is now one sardine a week. The tenants have already formed a union.',
]
export const jobs = [
  ['Night fare', 4, 2],
  ['Hot lunch', 2, 8],
  ['The last ferry', 7, 9],
  ['Lost collar', 6, 4],
  ['Dead air', 10, 1],
  ['Express mail', 8, 0],
  ['Sick day', 1, 6],
  ['Smoked salmon', 9, 7],
  ['The auditioner', 5, 10],
  ['Spare parts', 0, 5],
] as const
export const circuit = [
  at(0, 96, 'South gate', 'drive'),
  at(144, 96, 'Beach boulevard', 'drive'),
  at(144, -96, 'Warehouse bend', 'drive'),
  at(-96, -96, 'Heights hairpin', 'drive'),
  at(-96, 96, 'Mangrove pass', 'drive'),
  at(0, 96, 'Finish line', 'drive'),
]
export const trial = [
  at(24, 72, 'Salty Paw roof', 'reach', -1),
  at(24, 24, 'Market roof', 'reach', -1),
  at(-24, 24, 'Vet roof', 'reach', -1),
]
export function goal(p: Profile): Goal | undefined {
  const g: Goal | undefined = stories[p.mission]?.[3][p.step]
  if (!g) return
  if (g.kind === 'car') return { ...g, text: 'Take a vehicle' }
  if (p.mission === 8 && p.step === 1)
    return p.approach === 1
      ? { ...g, text: 'Crouch inside Tuna Trust', kind: 'sneak' }
      : { ...g, kind: 'fight', text: 'Defeat the bank guards' }
  return g
}
export function errand(id: number, step: number): Goal | undefined {
  if (id < 0) return
  if (id === 10) return circuit[step]
  if (id === 11) return trial[step]
  if (id === 12 && !step) return at(202, 96, 'Cast from the east beach', 'fish')
  if (id === 12 || step >= 2) return
  const taxi = id % 3 === 0
  return spot(
    jobs[id][step ? 2 : 1],
    step
      ? taxi
        ? 'Drive the passenger here'
        : 'Hand over the parcel'
      : taxi
        ? 'Collect passenger in a car'
        : 'Pick up the parcel',
    taxi ? 'taxi' : 'use',
  )
}
export const guns = ['Claws', 'Hairball', 'Yarn bomb', 'Tuna rocket', 'Laser', 'Dart', 'Slingshot']
export const costs = [0, 0, 120, 400, 160, 240, 85]
export const perks = ['Agility', 'Stealth', 'Driving', 'Combat', 'Charm']
