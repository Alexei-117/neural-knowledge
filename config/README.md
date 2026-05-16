# `sim_config.json` reference

Every field is **optional**. If you omit one, the value from
[`include/neural_knowledge/sim_config.hpp`](../include/neural_knowledge/sim_config.hpp)
is used. You can also point the app at a different file:

```powershell
neural_knowledge.exe --config C:\path\to\my-experiment.json
```

The file is hot-swappable: edit, restart the `.exe`, and you'll get the new
values. No re-compile.

---

## Topology

How big the world is and how many residents it has.

| Field | Type | Typical | Min | Max | What it does |
|---|---|---|---|---|---|
| `grid_width`  | uint32 | 100–300 | 1   | RAM-bound | Cells per row in the arena. |
| `grid_height` | uint32 | 100–300 | 1   | RAM-bound | Rows in the arena. |
| `target_active_neurons` | uint32 | 1k–10k | 0 | `grid_width × grid_height` | How many neurons exist at startup. |
| `max_connections` | uint16 | 4–16 | 0 | 32 (hard cap from `kMaxConnHard`) | Max **outgoing** edges per neuron. |
| `neighbor_radius` | uint16 | 1–3 | 1 | `min(grid_w, grid_h)/2` (practically: 5) | Chebyshev radius used by `attemptConnect` to find candidate peers. |

**Effects:**
- `grid_*`: each slot allocates ~540 bytes (`sizeof(Neuron)` + slot header).
  A 1000×1000 grid is ~540 MB of RAM just for the slot table; constructor
  becomes slow and `forEachLive` is cache-hostile. 100×100 ≈ 5 MB.
- `target_active_neurons` close to `arena_capacity` (no headroom) breaks
  the **birth** rule (no empty adjacent cells) and starves **movement**
  (nowhere to move to). For lively dynamics keep `target` ≤ 20% of capacity.
- `max_connections` directly drives compute: every tick costs
  `O(N × max_connections)`. Doubling it doubles per-tick CPU.
- `neighbor_radius=1` = 8 candidate cells. `=2` = 24. `=3` = 48. Larger
  radii make the topology less "local" — connections jump over empty
  cells. Combined with low density this is how you get global hubs.

---

## Connection dynamics

How edges are born, strengthen, decay, and die.

| Field | Type | Typical | Min | Max | What it does |
|---|---|---|---|---|---|
| `initial_strength`     | float | 0.1   | 0+    | 1   | Strength of every newly minted edge. |
| `hebbian_eta`          | float | 0.02  | 0     | ~0.5 | Per-tick reinforcement when both endpoints fire: `Δs = eta · a_i · a_j`. |
| `hebbian_decay`        | float | 0.001 | 0     | `hebbian_eta` | Per-tick decay when **not** co-firing. |
| `fire_threshold`       | float | 0.30  | 0     | 1   | Activation level at which a neuron counts as "firing" for Hebbian updates. |
| `strength_prune_eps`   | float | 0.001 | 0     | `initial_strength` | Edges with strength ≤ this are removed each tick. |

**Effects:**
- `initial_strength` too low (e.g. 0.005) and the edge dies to `prune_eps`
  before co-firing can strengthen it; you'll see edges form and immediately
  vanish.
- `initial_strength = 1.0` and edges are born already saturated; Hebbian
  dynamics have nowhere to push them.
- `hebbian_eta` controls *speed of lock-in*. With `eta=0.02` an edge
  climbs 0.1→1.0 over ~50 sustained co-fires. With `eta=0.2` (your
  current JSON) it locks in in ~5 ticks — fast but "all-or-nothing".
- `hebbian_decay` > average reinforcement means **no edge survives long
  enough to form structure**. As a rule of thumb keep
  `decay < eta × p(co-fire)`. If you set it to 0 you get monotonic growth
  (edges only ever strengthen) — useful for debugging but unrealistic.
- `fire_threshold = 0` makes every neuron always "firing" → every edge
  reinforces every tick regardless of activity. The graph saturates.
  `= 1` means nothing ever fires; no learning happens.
- `strength_prune_eps > initial_strength` is a bug: edges are pruned the
  same tick they're created. Keep `prune_eps ≪ initial_strength`.

---

## Excitation

How signal flows along edges.

| Field | Type | Typical | Min | Max | What it does |
|---|---|---|---|---|---|
| `propagation_gain` | float | 0.6  | 0 | ~1.5 | Multiplier on signal passed from i to j: `j.next += gain · i.activation · strength`. |
| `activation_decay` | float | 0.90 | 0 | 1    | Passive leak; each tick: `j.next += i.activation × decay`. |

**Effects:**
- `propagation_gain` too low → signal dies out before it can co-activate
  distant neurons → no learning of long-range structure.
- `propagation_gain` near 1 with `activation_decay` near 1 → activation
  builds up forever → every neuron saturates to 1.0 → Hebbian fires for
  every pair → graph saturates and dynamics collapse.
- `activation_decay = 0` → neurons forget previous tick instantly → only
  the input "now" matters → very short-term memory.
- `activation_decay = 1` → neurons never forget → activations accumulate
  unboundedly (only the [0,1] clamp prevents explosion); usually too sticky.

---

## Plasticity timers

When neurons die, and how often we check for isolation.

| Field | Type | Typical | Min | Max | What it does |
|---|---|---|---|---|---|
| `isolation_tick_threshold`  | uint16 | 200 | 1 | 65535 | Ticks a neuron must remain "isolated" before it dies. |
| `starvation_tick_threshold` | uint16 | 150 | 1 | 65535 | Ticks a neuron can have **zero** connections before it dies. |
| `isolation_component_max`   | uint16 | 4   | 1 | 16    | What counts as "isolated": reachable BFS component ≤ this. |
| `isolation_bfs_period`      | uint16 | 32  | 1 | 1024  | Run the (expensive) isolation BFS every N ticks. |
| `isolation_bfs_sample`      | uint16 | 64  | 1 | N     | Number of neurons checked per BFS pass (random sample). |
| `isolation_bfs_max_depth`   | uint16 | 4   | 1 | 16    | BFS depth limit when counting reachable nodes. |

**Effects:**
- Lower thresholds → more aggressive culling, smaller stable population,
  faster turnover.
- Higher thresholds → networks accumulate dead-weight neurons but can
  recover from temporary disconnection.
- `isolation_component_max = 1` means only literally-disconnected nodes
  count as isolated; `= 8` includes small clusters too.
- `bfs_period = 1` runs the check every tick (expensive at large N).
  `= 256` runs it rarely — drifting isolates may live hundreds of ticks
  past when they "should" die.
- `bfs_sample` controls coverage. With `period=32` and `sample=64` you
  examine ~2 neurons/tick on average. Higher = faster detection.

---

## Movement and birth

How the population reorganizes spatially and grows.

| Field | Type | Typical | Min | Max | What it does |
|---|---|---|---|---|---|
| `movement_base_rate` | float  | 0.05 | 0 | 1 | Base probability of moving per tick (then scaled by `1 - conn/max`). |
| `movement_max_step`  | uint16 | 3    | 1 | radius-bound | Chebyshev radius of the move target. |
| `birth_probability`  | float  | 0.25 | 0 | 1 | Chance a saturated neuron spawns a child in a given tick. |
| `birth_radius`       | uint16 | 1    | 1 | radius-bound | Chebyshev radius searched for an empty slot to host the child. |

**Effects:**
- `movement_base_rate = 0` → static neurons; only edges change.
- `movement_base_rate = 1` → neurons move every tick (clipped down by the
  `1 - conn/max` factor, so well-connected neurons still drift slowly).
- `movement_max_step` larger → neurons "teleport" several cells per
  movement → spatial structure mixes faster.
- `birth_probability = 0` → no population growth, ever. Useful as a
  control to study a fixed-N regime.
- `birth_probability = 1` + `birth_radius` large → explosive growth, can
  quickly fill the arena.

---

## Input pipeline

How external bytes feed into the network.

| Field | Type | Typical | Min | Max | What it does |
|---|---|---|---|---|---|
| `sensory_band_size`    | uint32 | 64–512 | 1 | `arena_capacity` | First N slots reserved as "sensory" neurons; they receive byte stream activation and are exempt from death/movement. |
| `input_bytes_per_tick` | uint32 | 32–128 | 0 | unbounded | Bytes pulled from the input ring per tick. |

---

## Output pipeline

The output band mirrors the sensory band but at the **end** of the arena.
Each output neuron is immortal and maps to a fixed character:

```
character = output_char_offset + (slot - output_start)
```

When an output neuron's activation crosses `output_fire_threshold` (and
its cooldown has elapsed), it emits its character into a scrolling line
buffer that the UI displays as text.

| Field | Type | Typical | Min | Max | What it does |
|---|---|---|---|---|---|
| `output_band_size`      | uint32 | 95     | 0 | `arena_capacity - sensory_band_size` | Number of output neurons. 0 disables the output pipe. 95 covers printable ASCII when paired with `output_char_offset=32`. |
| `output_fire_threshold` | float  | 0.4–0.7 | 0 | 1 | Activation level at which an output neuron emits its character. Lower → more chatty output. |
| `output_cooldown_ticks` | uint16 | 8–30   | 0 | 65535 | Ticks after emission before the same output neuron can emit again. Prevents single-character spam from a stuck-on neuron. |
| `output_char_offset`    | uint16 | 32     | 32 | 127 | Base ASCII code. Slot offset 0 → this character. Defaults to space; for digits-only output set to `48` and `output_band_size=10`. |
| `output_line_width`     | uint32 | 64–80  | 1 | unbounded | Characters per line before wrapping. |
| `output_max_lines`      | uint32 | 8      | 1 | unbounded | Maximum lines kept in the scrolling buffer. New lines push the oldest out. |

**How to interpret the output:** the network learns to associate input
patterns with output neurons through Hebbian co-firing. Coherent output
text requires the dynamics to be tuned for *selective* firing — every
output neuron firing every tick produces noise. If output looks like
random gibberish at high density, raise `output_fire_threshold` or shift
the dynamics toward `stable` or `frugal` profile values.

---

## Profiles

Five preset configs live in [`config/profiles/`](profiles/). Switch with
`--profile <name>`:

```powershell
neural_knowledge.exe --profile dense
```

| Profile | Character |
|---|---|
| `default`  | Balanced. 25% occupancy, edges form and fade gracefully. |
| `dense`    | Many connections, persistent hubs, fast lock-in. 50% occupancy. |
| `frugal`   | Sparse, high-decay, short-lived structures. Good when "dense" feels frozen. |
| `chaotic`  | High movement and decay. Watch the population drift. |
| `stable`   | Slow learning, long lifespans. Best for thousands-of-ticks emergence experiments. |

The default JSON `config/sim_config.json` (loaded when no `--profile` or
`--config` is given) is your free-form scratch file.

**Effects:**
- Larger `sensory_band_size` → wider sensory surface → more diverse input
  patterns can be encoded simultaneously. But these slots are immortal
  and occupy permanent capacity.
- `input_bytes_per_tick = 0` → no input flows in; whatever's in the ring
  just sits there. Useful for "stop feeding, watch dynamics settle".
- `input_bytes_per_tick > sensory_band_size` is allowed and intentional:
  multiple bytes hit the same slot in one tick (collisions resolve via
  `max`, so the brightest pixel wins).

---

## Threading and determinism

| Field | Type | Typical | Min | Max | What it does |
|---|---|---|---|---|---|
| `worker_threads` | uint32 | 4     | 0 | hw-cores | Reserved for future parallel-for inside ticks. Currently the sim is single-threaded inside each tick (separate worker thread vs UI). |
| `seed`           | uint64 | any   | 0 | UINT64_MAX | RNG seed. Same seed + same input + `deterministic=true` produces byte-identical runs. |
| `deterministic`  | bool   | true  | — | — | Gates the determinism guarantee. Currently always honored. |

---

## Connection semantics

Connections are directed in storage (each `Connection` lives in the
source neuron's `connections[]` array) but the **total-degree budget is
strict**: for every live neuron,

```
connection_count + indegree <= max_connections
```

So the number of edges visibly touching any dot — whether as source or
target — is capped at `max_connections`. The renderer colors each neuron
by `(connection_count + indegree) / max_connections`, so brightness now
matches "how full is this neuron's degree budget?"

### Knock-on consequences

- **Birth no longer gives the child a back-edge.** A saturated parent
  has no headroom for a new incoming edge; the child is born empty and
  must earn its first connection through normal `attemptConnect` on a
  subsequent tick.
- **Starvation requires zero edges in *either* direction.** A neuron
  that's only a target (`indegree > 0`, `connection_count == 0`) is
  still considered "alive" and doesn't accrue starvation ticks.
- **Movement bias uses total degree.** Saturated neurons (in any
  combination of in/out) stay put; neurons with budget headroom drift
  more.

If you want the previous, looser semantic ("`max_connections` caps
outgoing only"), the change is local to `plasticity.cpp` — replace
`atDegreeCap` with `n.connection_count >= cfg.max_connections` in
`attemptConnect` and `birthPass`.
