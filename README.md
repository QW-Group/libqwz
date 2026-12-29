# libqwz

A QWZ decode/encode library.

Ported from the [Go implementation in osm/quake][source].

[source]: https://github.com/osm/quake/tree/master/demo/qwz

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

By default, the maximum size of a decoded QWD or an encoded QWZ is 256 MiB.
The same limit applies to the input QWD. To change it, pass a positive whole
number of MiB to CMake, for example `-DQWZ_OUTPUT_LIMIT_MIB=64`.

## Usage

### Decode QWZ to QWD

```c
qwz_buffer_t qwd;
int status = qwz_decode(data, size, &qwd);

if (status != QWZ_OK) {
    fprintf(stderr, "%s\n", qwz_strerror(status));
    return status;
}

/* Use qwd.data and qwd.size here. */
qwz_free(&qwd);
```

### Encode QWD to QWZ

```c
qwz_buffer_t qwz;
int status = qwz_encode(data, size, &qwz);

if (status != QWZ_OK) {
    fprintf(stderr, "%s\n", qwz_strerror(status));
    return status;
}

/* Use qwz.data and qwz.size here. */
qwz_free(&qwz);
```
