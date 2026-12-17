# Run the examples

[Try the beat in Compiler Explorer](https://godbolt.org/z/vhaMdnPzK) without
installing anything. The editable `example.cpp` is [beat.cpp](beat.cpp); the
**Tree** tab includes the headers and license. This is a snapshot, not a live
checkout. See the [Wiki](https://github.com/incloon/easy_config/wiki) for
English and Chinese guides.

Locally, use GCC 16.1+ with C++26 reflection. From the repository root, run
the first example directly, without CMake or test dependencies:

```sh
g++ -std=c++26 -freflection -Iinclude examples/beat.cpp -o beat
./beat
```

To build all four programs with CMake 3.30+:

```sh
cmake -S . -B build/examples-only -DCMAKE_CXX_COMPILER=g++ -DEZCFG_BUILD_EXAMPLES=ON -DBUILD_TESTING=OFF
cmake --build build/examples-only --parallel 2
```

## 1. Evaluate a drum pattern — [beat.cpp](beat.cpp)

```sh
./build/examples-only/examples/beat
```

The three hits land at ticks 0, 240 and 480. The hi-hat has velocity 60; the
other hits keep the `Hit` default of 100. Change `480 / 2` to `480 / 3` in
the inline pattern and rebuild to move the hi-hat to tick 160.

## 2. Read a file and write a snapshot — [pipeline.cpp](pipeline.cpp)

```sh
./build/examples-only/examples/pipeline examples/pipeline.cfg
```

Edit [pipeline.cfg](pipeline.cfg) and rerun **without rebuilding**. The first
pass computes a 240 by 135 grid and joins two strings into a shader path. The
second uses the default stage and embeds shader text. The program parses its
own serialized output and checks equality before printing it. The snapshot is
another valid input, so try saving it to a different file:

```sh
./build/examples-only/examples/pipeline examples/pipeline.cfg > build/snapshot.cfg
./build/examples-only/examples/pipeline build/snapshot.cfg
```

## 3. Construct immutable tiles — [tiles.cpp](tiles.cpp)

```sh
./build/examples-only/examples/tiles
./build/examples-only/examples/tiles '{32}; {64, 8}; {{8}, {16, 32}}'
```

The first tile uses the constructor's default height. The second has an
explicit argument list, and the last two are elements of a vector. Try these
separately; both deliberately exit with status 1 for different reasons:

```sh
./build/examples-only/examples/tiles '{3}; {64, 8}; {}'   # Tile rejects a non-power of two
./build/examples-only/examples/tiles '{-1}; {64, 8}; {}'  # Parser rejects narrowing to unsigned
```

## 4. Keep the last good configuration — [reload.cpp](reload.cpp)

```sh
./build/examples-only/examples/reload
```

Watch the `Live:` lines. A bad port and a second top-level object both leave
`studio:9000` in use. The last update starts from a fresh `Server`, so the
omitted host returns to `localhost`. Parsing directly into the live object
would allow a rejected input to change it.
