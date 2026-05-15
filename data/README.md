# Sample data

Files in `samples/` are loaded into the simulator's sensory band on startup
(if found) and stream byte-by-byte through the input pipeline. Any binary
file works; the encoding maps `value/255` to a sensory neuron's activation.

`seed.txt` is bundled and chosen for internal repetition — recognizable
n-gram structure that the Hebbian dynamics can lock onto.
