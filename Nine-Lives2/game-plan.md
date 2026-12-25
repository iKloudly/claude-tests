# Nine Lives — Port Clawdia

A desktop browser crime comedy. Open index.html on its own. No network, game engine installation, launcher or runtime package manager required.

## Design
- Keep the loop short. Pick a cat, learn a move, steal a ride, get seen, escape, take a job and spend the proceeds.
- Draw a custom sunset poster, then let players meet the cast in 3D. Carry the inks, sunset colors, stripes, signs and palm silhouettes into the world.
- Build a dense island with six neighborhoods. Keep landmark roofs reachable. Prefer short distances and readable streets over empty mileage.
- Tell a three-act story about the sale of the city's last free alley. Give the bank crew a choice of routes and let the player decide the fate of the deed. Free roam continues after the credits.

## Delivery
Use TypeScript, bundled Three.js, custom kinematic movement and collisions, local audio and browser storage. Build with npm ci and npm run build. The generated classic script runs from a file URL. Test in Chromium through Playwright. Target the browser first. No Steam SDK, distribution service or native wrapper is required.

## Browser scope

The playable area is roughly 400 by 300 meters. Six zones share a road grid. Twelve storefronts use walk-in alcoves and context menus. The story uses illustrated menus, dialogue cards, checkpoint objectives and a timing challenge in the vault. Its two decisions affect the getaway and the epilogue. Street jobs mix taxi and courier work. The race and rooftop course are time trials.

The simulation uses instanced static geometry, distance culling, contact shadows and weather-dependent road highlights. Vehicles share an arcade model with separate tuning. Boats can also travel over land. Police use witnesses, sight checks, search timers, patrol dogs, pursuit vehicles and a visual helicopter. Saves keep the player and campaign state, with a prior snapshot for recovery. Achievement progress comes from local statistics.

The browser edition leaves out a native client, online services, a large streamed map, detailed interior levels, full gang diplomacy, cinematic cutscenes, rigid-body destruction, separate radio stations, and full controller remapping. The score is one original looping track. Release qualification still needs real GPU benchmarks, hardware controller tests and broader human playtesting.
