# Level 3 — Compact Encodings

Branch `level-3-compact-encodings`. Built **2026-12-26**.

Level 2 stored the cube the way you picture it. Level 3 stores it the way a CPU likes it. There are two new models behind the same `RubiksCube` interface: a flat array where every move is a table, and a **bitboard** where a face is one 64-bit number and turning it is a bit rotation. All three models can now be compared and hashed, which the BFS in Level 4 needs. The first real benchmarks show what each encoding buys.

---

## 1. The big picture

```
                    RubiksCube  «interface»
        ┌───────────────────┼──────────────────────┐
 RubiksCube3dArray   RubiksCube1dArray      RubiksCubeBitboard
 faces_[6][3][3]     stickers_[54]          faces_[6] of uint64_t
 a move is CODE      a move is a TABLE      a move is ROTATE + MASK
 the reference       five 4-cycles          the one solvers will use
        └───────────────────┼──────────────────────┘
              operator==  ·  hash()  ·  std::hash
                            │
            sticker_hash.hpp  →  mix64 (split_mix64.hpp)
```

| | 3D array | 1D array | Bitboard |
|---|---|---|---|
| Sticker data | 54 bytes | 54 bytes | **48 bytes** |
| Expand a node, per move | 6.79 ns | 6.00 ns | **2.49 ns** |
| Hash | 53.5 ns | 51.4 ns | **1.27 ns** |

All the results are in [BENCHMARKS.md](../BENCHMARKS.md).

## 2. `RubiksCube1dArray`: a move is data

Sticker (face, row, col) lives at `face * 9 + row * 3 + col`, the same order as a facelet string. Once a sticker has a single number, a face turn can be written as a table instead of code.

A clockwise turn moves 20 stickers (8 on the face, 12 around it) in **five cycles of four**. For U:

```
corners of U:   0 → 2 → 8 → 6 → 0
edges of U:     1 → 5 → 7 → 3 → 1
side strips:   18 → 36 → 45 → 9 → 18      (F → L → B → R, first sticker of each top row)
               19 → 37 → 46 → 10 → 19
               20 → 38 → 47 → 11 → 20
```

One loop applies any move:

```cpp
const auto turns = quarterTurns(move);
for (const Cycle& cycle : kCycles[toIndex(face(move))]) {
    const std::array<Color, 4> old{ /* the four stickers */ };
    for (std::size_t k = 0; k < 4; ++k) {
        stickers_[cycle[(k + turns) % 4]] = old[k];
    }
}
```

- **U2 and U' are free.** `turns` quarter turns move each sticker `turns` places along its cycle. The 3D array does U' as three U turns.
- **`kCycles` is built at compile time** by a `constexpr` lambda from `kSideStrips`, which lists only the 12 side stickers of each face. The two cycles on the face itself follow the same pattern for all six, so they aren't typed out.
- The `2 - i` reversals from Level 2 are still here, as strips listed in descending order (`{51, 48, 45}`).

## 3. `RubiksCubeBitboard`: a move is a rotation

### 3.1 The layout

Each face is one `std::uint64_t`. It holds the 8 outer stickers, one byte each, **clockwise from the top-left corner**:

```
0 1 2        byte:   7    6    5    4    3    2    1    0
7 . 3        uint64: left bl   bot  br   right tr  top  tl
6 5 4
```

The centre isn't stored. Face turns never move it, so it's always `solvedColor(face)`. That's how 9 stickers fit in 8 bytes.

### 3.2 Turning the face itself

A clockwise turn sends the top-left corner (0) to the top-right (2), the top edge (1) to the right edge (3), and so on: every sticker moves two places around the ring. Two places are 16 bits:

```cpp
own = std::rotl(own, 16 * Turns);
```

`std::rotl` (C++20, `<bit>`) rotates left, and the bits that fall off the top come back at the bottom. That's exactly what 6 → 0 and 7 → 1 need.

### 3.3 Moving the sides

Every side of a face is three bytes in a row on the ring: top starts at 0, right at 2, bottom at 4, left at 6 (it wraps round: 6, 7, 0). To move one side onto another:

```cpp
mask   = rotl(0xFFFFFF, to.start * 8);                  // the three bytes to replace
moved  = rotl(old,      (to.start - from.start) * 8);   // line the source side up
target = (target & ~mask) | (moved & mask);
```

F turn, U's bottom side (start 4) onto R's left side (start 6): rotate by 2 bytes, then mask.

**The reversals are gone.** In the array models, some strips have to be read backwards because rows run left to right on every face. Here both the ring and the turn run clockwise, so the first sticker of a side always lands on the first sticker of the next side. Choosing the right order for the bits removed the most error-prone part of Level 2.

### 3.4 Templates: constants instead of arithmetic

```cpp
template <Face F, int Turns>
void turn(State& faces);

switch (move) {
    case Move::U:  turn<Face::U, 1>(faces_); break;
    case Move::U2: turn<Face::U, 2>(faces_); break;
    ...
```

The face and the number of turns are template parameters, so in an optimised build every mask and rotation distance is a constant. A half turn sends each side two places along instead of one, so it costs the same as a quarter turn.

### 3.5 Checking for solved

`faces_ == kSolvedState` compares six words. A solved face is its colour repeated in every byte, made by multiplying: `colour * 0x0101010101010101`.

## 4. Comparing and hashing

An `unordered_set<Cube>` needs `operator==` and `std::hash`. Each model has a `hash()` member, and a small `std::hash` specialisation calls it.

**Pack first, then mix.** A colour needs 3 bits, so a bitboard byte always has its top half empty. Two faces fit into one word with nothing lost, and 6 words become 3:

```cpp
hashWords(faces_[0] | (faces_[1] << 4U), faces_[2] | (faces_[3] << 4U), faces_[4] | (faces_[5] << 4U));
```

`hashWords` is `mix64(mix64(mix64(a) ^ b) ^ c)`. `mix64` is the output step of Level 2's SplitMix64 generator, now a function of its own. It's a bijection (different inputs always give different outputs) and it spreads every input bit over the whole result.

A shorter hash such as "multiply each word by a constant and add them up" is tempting, but multiplication only carries upwards. Byte 7 of each face could then only affect the top 8 bits of the sum, so many different cubes would collide.

The array models pack 18 stickers of 3 bits into each word and use the same `hashWords`. Packing byte by byte is why they take about 50 ns.

## 5. One contract, tightened

The bitboard can't store an unusual centre, so what should `setColor` do with a white centre on R? If one model accepted it and another didn't, the models wouldn't be interchangeable, and that's the point of the interface (the Liskov substitution principle). So the rule now holds for **all** models:

- `setColor` on a centre only accepts that face's own colour (checked by `assert`, like the row and column ranges).
- `loadFaceletString` rejects a string with a wrong centre and leaves the cube unchanged. This follows from the format: the letter `R` *means* "the colour of R's centre".

## 6. Testing

137 tests (128 GoogleTest + 9 CLI).

| Test | What it shows |
|---|---|
| Every Level 2 model test, for each new model | One line added to `CubeModels`. This includes the 3D-geometry check |
| `ModelAgreement.TenThousandRandomSequences` | 10,000 seeded 25-move sequences: all three models end with the same 54 stickers. A failure prints the seed and the moves |
| `FindsEveryPositionUpToFourMoves` | A small BFS with `unordered_set` finds exactly 18, 243, 3,240 and 43,239 positions at distances 1 to 4. Those are published numbers, so moves, `==` and hash must all be right. All 46,741 positions also get different 64-bit hashes |
| `RubiksCubeBitboard.*` | The bit layout itself: byte order, and a turn being a 16-bit rotation |
| `Facelets.RejectsWrongCentre…` | The new centre rule |

`cubecore` line coverage is 100%.

## 7. Benchmarks, and two surprises

`bench/cube_model_bench.cpp` replaces the Level 1 placeholder. `bench/main.cpp` stamps each report with the build it came from and warns if it isn't an optimised build.

1. **A 1,024-move random sequence isn't random to a modern CPU.** The branch predictor learned it, and the bitboard looked almost twice as fast as it does on moves it can't predict. The benchmark now uses 65,536 moves, and there's a separate one with the moves in order, which is what a search does.
2. **Virtual calls weren't the problem.** Level 2 said templates would avoid slow virtual calls. Measured, the direct call isn't any faster, because the compiler doesn't inline an 18-case `apply`. Templates only pay off once the move is known at compile time and everything inlines (about 20% in a quick experiment). Level 5 can use that.

## 8. Explain it in an interview

> **"What is a bitboard?"**
> It's a way to pack a board into machine words so that moves become bit operations. Each face of my cube is a 64-bit integer with its 8 outer stickers in clockwise order, one byte each. Turning the face is a 16-bit rotate. Moving a side onto a neighbour is a rotate and a mask.

> **"Why 8 bits per sticker, when a colour needs only 3?"**
> With 3 bits a face would take 24 bits, but there's no 24-bit rotate instruction, so each turn would need extra shifts and masks. With 8 bits, the 8 stickers fill a 64-bit word exactly and the hardware rotate wraps in the right place. I do pack tighter in the hash, where size matters and nothing has to rotate.

> **"How much faster is it?"**
> For expanding a search node, copying the cube and applying a move, 2.5 ns against 6 to 7 ns for the array versions on an Apple M5, so 2.4 to 2.7 times. Hashing gains far more, about 40 times, because it works on 6 words instead of 54 bytes.

> **"How big is a state?"**
> 48 bytes of sticker data. The object is 56, because a class with virtual functions has a vtable pointer. A search that stores millions of states can store just the 48-byte array.

> **"How do you know the bit tricks are right?"**
> The readable 3D-array model is the reference. All three models must agree after 10,000 random sequences, and each is also checked against a model built from 3D geometry. A small BFS over each model finds exactly the published number of positions at distances 1 to 4.

> **"Did a benchmark ever mislead you?"**
> Yes. I timed moves with a repeating random sequence of 1,024 moves, and the branch predictor memorised it. A longer sequence cut the bitboard's score almost in half and changed the ranking of the other two. I now measure both a search-like order and an unpredictable one.

## 9. Files in this level

| File | Purpose |
|---|---|
| `cubecore/include/cubecore/model/rubiks_cube_1d_array.hpp`, `src/model/rubiks_cube_1d_array.cpp` | the flat-array model and its cycle tables |
| `cubecore/include/cubecore/model/rubiks_cube_bitboard.hpp`, `src/model/rubiks_cube_bitboard.cpp` | the bitboard model |
| `cubecore/include/cubecore/model/sticker_hash.hpp` | `hashWords`, `hashStickers` |
| `cubecore/include/cubecore/util/split_mix64.hpp` | `mix64` split out of the generator |
| `cubecore/…/rubiks_cube_3d_array.*` | `hash()`, `std::hash` |
| `cubecore/…/rubiks_cube.hpp`, `cubecore/…/facelets.*` | `isCenter` and the centre rule |
| `tests/model/model_agreement_test.cpp` | 10,000 sequences across the three models |
| `tests/model/rubiks_cube_bitboard_test.cpp` | the bit layout |
| `tests/model/rubiks_cube_model_test.cpp`, `facelets_test.cpp` | the new models in the shared suite; hashing, position counts, centre rule |
| `bench/cube_model_bench.cpp`, `bench/main.cpp` | model benchmarks (the placeholder is gone) |
| `docs/BENCHMARKS.md` | results and how to repeat them |
